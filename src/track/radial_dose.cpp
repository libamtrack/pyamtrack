#include "radial_dose.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../materials/materials.h"
#include "../particles/particle_arguments.h"
#include "../stopping/electron_range.h"
#include "../wrapper/utils.h"

extern "C" {
#include "AT_ElectronRange.h"
#include "AT_RDD.h"
#include "AT_StoppingPower.h"
#include "AT_StoppingPowerDataICRU.h"
#include "AT_StoppingPowerDataPSTAR.h"
}

namespace {

// Stopping-power source IDs, matching libamtrack (see stopping_power.h in the
// stopping module; duplicated here because nanobind modules are standalone).
constexpr long kSourceDefault = 0;
constexpr long kSourceBethe = 1;
constexpr long kSourcePSTAR = 2;
constexpr long kSourceICRU = 3;

constexpr int kMaxEnergyMeV_u = 1000000;

struct ParamSpec {
  const char* key;
  double default_value;
  int upstream_index;  // position in the rdd_parameter array expected by libamtrack
};

struct ModelSpec {
  long rdd_model;
  const char* name;
  const char* default_er_name;
  bool is_katz;
  std::vector<ParamSpec> params;
};

enum ModelKind { kKatzPoint, kGeiss, kKatzSite, kCucinottaPoint, kKatzExtended, kCucinottaExtended };

ModelSpec get_model_spec(ModelKind kind) {
  switch (kind) {
    case kKatzPoint:
      return {RDD_KatzPoint, "katz_point", "waligorski", true, {{"r_min_m", 1e-10, 0}, {"d_min_Gy", 1e-10, 1}}};
    case kGeiss:
      return {RDD_Geiss, "geiss", "geiss", false, {{"a0_m", 5e-8, 0}}};
    case kKatzSite:
      return {RDD_KatzSite, "katz_site", "waligorski", true, {{"a0_m", 5e-8, 0}, {"d_min_Gy", 1e-10, 1}}};
    case kCucinottaPoint:
      return {RDD_CucinottaPoint, "cucinotta_point", "tabata", false, {{"r_min_m", 5e-11, 0}, {"d_min_Gy", 1e-10, 1}}};
    case kKatzExtended:
      return {RDD_KatzExtTarget,
              "katz_extended_target",
              "waligorski",
              true,
              {{"r_min_m", 1e-10, 0}, {"a0_m", 1e-8, 1}, {"d_min_Gy", 1e-10, 2}}};
    case kCucinottaExtended:
      return {RDD_CucinottaExtTarget,
              "cucinotta_extended_target",
              "tabata",
              false,
              {{"r_min_m", 5e-11, 0}, {"a0_m", 1e-8, 1}, {"d_min_Gy", 1e-10, 2}}};
  }
  throw std::runtime_error("Unknown radial dose model kind");
}

// --- electron range model parsing (mirrors track_radial.cpp) ---

long parse_er_model_scalar(const nb::object& model) {
  if (PyBool_Check(model.ptr())) {
    throw nb::type_error("electron_range_model must be an ElectronRangeModel, string, or integer (not bool)");
  }
  if (nb::isinstance<ElectronRangeModel>(model)) {
    return static_cast<long>(nb::cast<ElectronRangeModel>(model));
  }
  if (nb::isinstance<nb::str>(model)) {
    const std::string name = nb::cast<std::string>(model);
    const auto it = ELECTRON_RANGE_MODELS.find(name);
    if (it == ELECTRON_RANGE_MODELS.end()) {
      throw std::invalid_argument("Unknown electron range model name: " + name);
    }
    return static_cast<long>(it->second);
  }
  if (nb::isinstance<nb::int_>(model)) {
    const int model_id = nb::cast<int>(model);
    for (const auto& [name, registered] : ELECTRON_RANGE_MODELS) {
      if (static_cast<int>(registered) == model_id) {
        return model_id;
      }
    }
    throw std::invalid_argument("Invalid electron range model ID: " + std::to_string(model_id));
  }
  throw nb::type_error("electron_range_model must be an ElectronRangeModel, string, or integer");
}

std::string er_model_name(long model) {
  for (const auto& [name, registered] : ELECTRON_RANGE_MODELS) {
    if (static_cast<long>(registered) == model) {
      return name;
    }
  }
  return std::to_string(model);
}

bool is_katz_compatible(long model) {
  return model == ER_ButtsKatz || model == ER_Waligorski || model == ER_Edmund;
}

// --- generic sequence / scalar helpers ---

bool is_number_object(const nb::object& obj) {
  if (PyBool_Check(obj.ptr())) {
    return false;
  }
  return nb::isinstance<nb::float_>(obj) || nb::isinstance<nb::int_>(obj) || PyNumber_Check(obj.ptr()) != 0;
}

bool is_none_obj(const nb::object& obj) {
  return obj.ptr() == Py_None;
}

double parse_number_scalar(const nb::object& obj, const char* argument_name) {
  const std::string message = std::string(argument_name) + " must be a number";
  if (!is_number_object(obj)) {
    throw nb::type_error(message.c_str());
  }
  try {
    return nb::cast<double>(obj);
  } catch (const nb::cast_error&) {
    throw nb::type_error(message.c_str());
  }
}

struct SequenceOrScalar {
  std::vector<nb::object> items;
  bool is_sequence = false;
};

// Splits a scalar / list / tuple / 1-D NumPy array argument into elements.
SequenceOrScalar to_sequence_or_scalar(const nb::object& argument, const char* argument_name) {
  SequenceOrScalar result;
  if (nb::isinstance<nb::list>(argument)) {
    const nb::list values = nb::cast<nb::list>(argument);
    result.items.reserve(values.size());
    for (auto item : values) {
      result.items.push_back(nb::cast<nb::object>(item));
    }
    result.is_sequence = true;
    return result;
  }
  if (PyTuple_Check(argument.ptr())) {
    nb::object as_list = nb::module_::import_("builtins").attr("list")(argument);
    return to_sequence_or_scalar(as_list, argument_name);
  }
  if (nb::isinstance<nb::ndarray<>>(argument)) {
    const auto array = nb::cast<nb::ndarray<>>(argument);
    if (array.ndim() > 1) {
      throw std::invalid_argument(std::string(argument_name) + " must be a scalar, list, or 1-D NumPy array");
    }
    nb::object listed = argument.attr("tolist")();
    if (array.ndim() == 0) {
      result.items.push_back(listed);
      result.is_sequence = false;
      return result;
    }
    return to_sequence_or_scalar(listed, argument_name);
  }
  result.items.push_back(argument);
  result.is_sequence = false;
  return result;
}

// --- rdd_parameters parsing ---

std::array<double, 4> parse_rdd_parameters(const nb::object& rdd_parameters, const ModelSpec& spec) {
  std::array<double, 4> parameters{0.0, 0.0, 0.0, 0.0};
  for (const auto& param : spec.params) {
    parameters[param.upstream_index] = param.default_value;
  }
  if (is_none_obj(rdd_parameters)) {
    return parameters;
  }
  if (!nb::isinstance<nb::dict>(rdd_parameters)) {
    throw nb::type_error("rdd_parameters must be a dict of numbers or None");
  }
  const nb::dict values = nb::cast<nb::dict>(rdd_parameters);
  for (auto item : values) {
    const nb::object key_obj = nb::cast<nb::object>(item.first);
    const nb::object value_obj = nb::cast<nb::object>(item.second);
    if (!nb::isinstance<nb::str>(key_obj)) {
      throw nb::type_error("rdd_parameters keys must be strings");
    }
    const std::string key = nb::cast<std::string>(key_obj);
    const ParamSpec* match = nullptr;
    for (const auto& param : spec.params) {
      if (key == param.key) {
        match = &param;
      }
    }
    if (match == nullptr) {
      throw std::invalid_argument("Unknown rdd_parameters key '" + key + "' for model '" + spec.name + "'");
    }
    if (!is_number_object(value_obj)) {
      throw nb::type_error("rdd_parameters values must be numbers");
    }
    double value = 0.0;
    try {
      value = nb::cast<double>(value_obj);
    } catch (const nb::cast_error&) {
      throw nb::type_error("rdd_parameters values must be numbers");
    }
    if (!std::isfinite(value)) {
      throw std::invalid_argument("rdd_parameters['" + key + "'] must be finite");
    }
    if (key == "d_min_Gy") {
      if (value < 0.0) {
        throw std::invalid_argument("rdd_parameters['d_min_Gy'] must be non-negative");
      }
    } else if (value <= 0.0) {
      throw std::invalid_argument("rdd_parameters['" + key + "'] must be positive");
    }
    parameters[match->upstream_index] = value;
  }
  return parameters;
}

// --- radius / shell parsing ---

struct RadiusInput {
  std::vector<double> radii;                      // point doses
  std::vector<std::pair<double, double>> shells;  // shell-averaged doses
  bool single = false;                            // scalar radius or one flat shell
};

double parse_radius_number(const nb::object& obj) {
  double value = parse_number_scalar(obj, "radius_m");
  if (!std::isfinite(value) || value < 0.0) {
    throw std::invalid_argument("radius_m values must be finite and non-negative");
  }
  return value;
}

RadiusInput parse_radius(const nb::object& radius_m, bool shell_averaged) {
  RadiusInput result;
  const SequenceOrScalar seq = to_sequence_or_scalar(radius_m, "radius_m");
  if (shell_averaged) {
    if (!seq.is_sequence) {
      throw std::invalid_argument(
          "radius_m with shell_averaged=True must be [inner_m, outer_m] or a sequence of such pairs");
    }
    if (seq.items.empty()) {
      throw std::invalid_argument("radius_m must not be empty");
    }
    auto make_shell = [](double inner, double outer) {
      if (!(outer > inner)) {
        throw std::invalid_argument("radius_m shell boundaries must satisfy outer_m > inner_m (inner_m=" +
                                    std::to_string(inner) + ", outer_m=" + std::to_string(outer) + ")");
      }
      return std::make_pair(inner, outer);
    };
    if (is_number_object(seq.items.front())) {
      if (seq.items.size() != 2) {
        throw std::invalid_argument(
            "radius_m with shell_averaged=True must be [inner_m, outer_m] or a sequence of such pairs");
      }
      result.shells.push_back(make_shell(parse_radius_number(seq.items[0]), parse_radius_number(seq.items[1])));
      result.single = true;
    } else {
      for (const auto& item : seq.items) {
        const SequenceOrScalar pair = to_sequence_or_scalar(item, "radius_m");
        if (!pair.is_sequence || pair.items.size() != 2) {
          throw std::invalid_argument(
              "radius_m with shell_averaged=True must be [inner_m, outer_m] or a sequence of such pairs");
        }
        result.shells.push_back(make_shell(parse_radius_number(pair.items[0]), parse_radius_number(pair.items[1])));
      }
      result.single = false;
    }
    return result;
  }

  if (!seq.is_sequence) {
    result.radii.push_back(parse_radius_number(seq.items.front()));
    result.single = true;
    return result;
  }
  if (seq.items.empty()) {
    throw std::invalid_argument("radius_m must not be empty");
  }
  result.radii.reserve(seq.items.size());
  for (const auto& item : seq.items) {
    result.radii.push_back(parse_radius_number(item));
  }
  result.single = false;
  return result;
}

// --- stopping-power source handling ---
// Semantics (per energy/particle/material configuration):
//  - "bethe" (explicit) is always usable on its own;
//  - "pstar"/"icru" require tabulated data covering the configuration;
//  - "default" prefers PSTAR when it covers the configuration and needs
//    allow_bethe_fallback=True otherwise. Explicit tabulated sources also
//    fall back to Bethe only with allow_bethe_fallback=True.

long parse_source(const nb::object& source) {
  if (PyBool_Check(source.ptr())) {
    throw nb::type_error("source must be a string or integer (not bool)");
  }
  if (nb::isinstance<nb::str>(source)) {
    std::string name = nb::cast<std::string>(source);
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (name == "default") return kSourceDefault;
    if (name == "bethe") return kSourceBethe;
    if (name == "pstar") return kSourcePSTAR;
    if (name == "icru") return kSourceICRU;
    throw std::invalid_argument("Unknown stopping power source: '" + nb::cast<std::string>(source) + "'");
  }
  try {
    const long source_id = nb::cast<long>(source);
    if (source_id < kSourceDefault || source_id > kSourceICRU) {
      throw std::invalid_argument("Invalid stopping power source ID: " + std::to_string(source_id));
    }
    return source_id;
  } catch (const nb::cast_error&) {
    throw nb::type_error("source must be a string (\"default\", \"bethe\", \"pstar\", \"icru\") or integer ID");
  }
}

std::optional<std::pair<double, double>> tabulated_bounds(long source, long particle_no, long material_no) {
  if (!AT_Stopping_Power_has_data(source, particle_no, material_no)) {
    return std::nullopt;
  }
  double minimum = -1.0;
  double maximum = -1.0;
  if (source == kSourcePSTAR) {
    minimum = AT_PSTAR_E_MeV_u_min(particle_no, material_no);
    maximum = AT_PSTAR_E_MeV_u_max(particle_no, material_no);
  } else if (source == kSourceICRU) {
    minimum = AT_ICRU_E_MeV_u_min(particle_no, material_no);
    maximum = AT_ICRU_E_MeV_u_max(particle_no, material_no);
  }
  if (minimum < 0.0 || maximum < 0.0) {
    return std::nullopt;
  }
  return std::make_pair(minimum, maximum);
}

const char* tabulated_source_name(long source) {
  return source == kSourcePSTAR ? "PSTAR" : "ICRU";
}

long resolve_source(long requested, double energy_MeV_u, long particle_no, long material_no,
                    bool allow_bethe_fallback) {
  if (requested == kSourceBethe) {
    return kSourceBethe;
  }
  if (requested == kSourcePSTAR || requested == kSourceICRU) {
    const auto bounds = tabulated_bounds(requested, particle_no, material_no);
    if (bounds.has_value() && energy_MeV_u >= bounds->first && energy_MeV_u <= bounds->second) {
      return requested;
    }
    if (allow_bethe_fallback) {
      return kSourceBethe;
    }
    if (bounds.has_value()) {
      throw std::invalid_argument("energy_MeV_u=" + std::to_string(energy_MeV_u) + " is outside the " +
                                  tabulated_source_name(requested) + " range [" + std::to_string(bounds->first) + ", " +
                                  std::to_string(bounds->second) + "] MeV/u");
    }
    throw std::invalid_argument(std::string(tabulated_source_name(requested)) +
                                " data is not available for material ID " + std::to_string(material_no) +
                                " and particle " + std::to_string(particle_no));
  }
  // "default": PSTAR when it covers the configuration, Bethe otherwise.
  const auto bounds = tabulated_bounds(kSourcePSTAR, particle_no, material_no);
  if (bounds.has_value() && energy_MeV_u >= bounds->first && energy_MeV_u <= bounds->second) {
    return kSourcePSTAR;
  }
  if (allow_bethe_fallback) {
    return kSourceBethe;
  }
  throw std::invalid_argument("No PSTAR data cover energy_MeV_u=" + std::to_string(energy_MeV_u) +
                              " for this material and particle; Bethe fallback is not allowed "
                              "(set allow_bethe_fallback=True to use the Bethe formula)");
}

// --- configuration (energy, particle, material, electron range model) ---

struct Configuration {
  double energy_MeV_u = 0.0;
  long particle_no = 0;
  long material_no = 1;
  long er_model = 0;
};

// Elementwise / Cartesian-product combination of the four configuration
// arguments. Returns the flat list of configurations in row-major order.
std::vector<Configuration> combine_configurations(const std::vector<double>& energies, bool energies_is_seq,
                                                  const std::vector<long>& particles, bool particles_is_seq,
                                                  const std::vector<long>& materials, bool materials_is_seq,
                                                  const std::vector<long>& er_models, bool er_is_seq,
                                                  bool cartesian_product, std::vector<size_t>& config_shape) {
  const std::vector<size_t> seq_sizes = {energies_is_seq ? energies.size() : 1, particles_is_seq ? particles.size() : 1,
                                         materials_is_seq ? materials.size() : 1, er_is_seq ? er_models.size() : 1};
  const bool any_sequence = energies_is_seq || particles_is_seq || materials_is_seq || er_is_seq;

  auto pick = [](const auto& values, bool is_seq, size_t index) { return values[is_seq ? index : 0]; };

  std::vector<Configuration> configurations;
  if (!cartesian_product) {
    size_t length = 1;
    if (any_sequence) {
      length = energies_is_seq    ? energies.size()
               : particles_is_seq ? particles.size()
               : materials_is_seq ? materials.size()
                                  : er_models.size();
      const std::vector<size_t> lengths = {
          energies_is_seq ? energies.size() : length, particles_is_seq ? particles.size() : length,
          materials_is_seq ? materials.size() : length, er_is_seq ? er_models.size() : length};
      for (size_t len : lengths) {
        if (len != length) {
          throw std::invalid_argument(
              "energy_MeV_u, particle, material and electron_range_model sequences must have matching "
              "lengths in elementwise evaluation (use cartesian_product=True to combine all combinations)");
        }
      }
      config_shape = {length};
    }
    configurations.reserve(length);
    for (size_t i = 0; i < length; ++i) {
      configurations.push_back({pick(energies, energies_is_seq, i), pick(particles, particles_is_seq, i),
                                pick(materials, materials_is_seq, i), pick(er_models, er_is_seq, i)});
    }
    return configurations;
  }

  // Cartesian product: dimensions follow the sequence arguments in the
  // order (energy_MeV_u, particle, material, electron_range_model).
  std::vector<size_t> strides = {1, 1, 1, 1};
  size_t total = 1;
  for (int dim = 3; dim >= 0; --dim) {
    strides[dim] = total;
    total *= seq_sizes[dim];
  }
  const std::vector<bool> flags = {energies_is_seq, particles_is_seq, materials_is_seq, er_is_seq};
  for (int dim = 0; dim < 4; ++dim) {
    if (flags[dim]) {
      config_shape.push_back(seq_sizes[dim]);
    }
  }
  configurations.reserve(total);
  for (size_t flat = 0; flat < total; ++flat) {
    const size_t i0 = flags[0] ? (flat / strides[0]) % seq_sizes[0] : 0;
    const size_t i1 = flags[1] ? (flat / strides[1]) % seq_sizes[1] : 0;
    const size_t i2 = flags[2] ? (flat / strides[2]) % seq_sizes[2] : 0;
    const size_t i3 = flags[3] ? (flat / strides[3]) % seq_sizes[3] : 0;
    configurations.push_back({pick(energies, energies_is_seq, i0), pick(particles, particles_is_seq, i1),
                              pick(materials, materials_is_seq, i2), pick(er_models, er_is_seq, i3)});
  }
  return configurations;
}

// --- core evaluation ---

std::vector<double> evaluate_point_dose(const Configuration& config, const ModelSpec& spec,
                                        const std::array<double, 4>& parameters, long source_no,
                                        const std::vector<double>& radii) {
  std::vector<double> dose(radii.size(), 0.0);
  std::array<double, 4> mutable_parameters = parameters;
  const int status = AT_D_RDD_Gy(static_cast<long>(radii.size()), radii.data(), config.energy_MeV_u, config.particle_no,
                                 config.material_no, spec.rdd_model, mutable_parameters.data(), config.er_model,
                                 source_no, dose.data());
  if (status != 0) {
    throw std::runtime_error("libamtrack AT_D_RDD_Gy failed with status " + std::to_string(status) + " for model '" +
                             spec.name + "'");
  }
  for (double value : dose) {
    if (!std::isfinite(value) || value < 0.0) {
      throw std::runtime_error("libamtrack radial dose calculation failed (non-finite or negative dose) for model '" +
                               std::string(spec.name) + "'");
    }
  }
  return dose;
}

double adaptive_simpson(const std::function<double(double)>& f, double a, double b, double eps, int max_depth) {
  const double m = 0.5 * (a + b);
  const double fa = f(a);
  const double fm = f(m);
  const double fb = f(b);
  const double whole = (b - a) / 6.0 * (fa + 4.0 * fm + fb);
  std::function<double(double, double, double, double, double, double, double, int)> recurse =
      [&](double lo, double hi, double flo, double fmid, double fhi, double whole_seg, double tol, int depth) {
        const double mid = 0.5 * (lo + hi);
        const double lm = 0.5 * (lo + mid);
        const double rm = 0.5 * (mid + hi);
        const double flm = f(lm);
        const double frm = f(rm);
        const double left = (mid - lo) / 6.0 * (flo + 4.0 * flm + fmid);
        const double right = (hi - mid) / 6.0 * (fmid + 4.0 * frm + fhi);
        const double delta = left + right - whole_seg;
        if (depth <= 0 || std::abs(delta) <= 15.0 * tol) {
          return left + right + delta / 15.0;
        }
        return recurse(lo, mid, flo, flm, fmid, left, 0.5 * tol, depth - 1) +
               recurse(mid, hi, fmid, frm, fhi, right, 0.5 * tol, depth - 1);
      };
  return recurse(a, b, fa, fm, fb, whole, eps, max_depth);
}

double evaluate_shell_average(const Configuration& config, const ModelSpec& spec,
                              const std::array<double, 4>& parameters, long source_no, double inner_m, double outer_m) {
  auto integrand = [&](double r) {
    const double dose = evaluate_point_dose(config, spec, parameters, source_no, {r}).front();
    return dose * r;
  };

  // Split at known breakpoints (cut-offs, core boundary, track width) so the
  // adaptive quadrature does not waste evaluations across discontinuities.
  std::vector<double> points = {inner_m, outer_m};
  auto add_breakpoint = [&](double candidate) {
    if (candidate > inner_m && candidate < outer_m && std::isfinite(candidate)) {
      points.push_back(candidate);
    }
  };
  for (const auto& param : spec.params) {
    if (std::string(param.key) != "d_min_Gy") {
      add_breakpoint(parameters[param.upstream_index]);
    }
  }
  const double r_max = AT_max_electron_range_m(config.energy_MeV_u, static_cast<int>(config.material_no),
                                               static_cast<int>(config.er_model));
  add_breakpoint(r_max);
  for (const auto& param : spec.params) {
    if (std::string(param.key) == "a0_m") {
      const double a0 = parameters[param.upstream_index];
      add_breakpoint(0.01 * a0);
      add_breakpoint(100.0 * a0);
      add_breakpoint(r_max + a0);
    }
  }
  std::sort(points.begin(), points.end());
  points.erase(std::unique(points.begin(), points.end()), points.end());

  double f_scale = 0.0;
  for (double point : points) {
    f_scale = std::max(f_scale, std::abs(integrand(point)));
  }
  f_scale = std::max(f_scale, 1e-300);

  double integral = 0.0;
  for (size_t i = 0; i + 1 < points.size(); ++i) {
    const double lo = points[i];
    const double hi = points[i + 1];
    const double eps = 1e-9 * (hi - lo) * f_scale;
    integral += adaptive_simpson(integrand, lo, hi, eps, 20);
  }
  const double average = 2.0 * integral / (outer_m * outer_m - inner_m * inner_m);
  if (!std::isfinite(average) || average < 0.0) {
    throw std::runtime_error("shell-averaged radial dose calculation failed for model '" + std::string(spec.name) +
                             "'");
  }
  return average;
}

nb::object radial_dose_impl(const ModelSpec& spec, const nb::object& radius_m, const nb::object& energy_MeV_u,
                            const nb::object& particle, const nb::object& material, const nb::object& rdd_parameters,
                            const nb::object& electron_range_model, const nb::object& source, bool cartesian_product,
                            bool allow_bethe_fallback, bool shell_averaged) {
  const std::array<double, 4> parameters = parse_rdd_parameters(rdd_parameters, spec);
  const RadiusInput radii = parse_radius(radius_m, shell_averaged);

  validate_particle_argument(particle);
  const SequenceOrScalar particle_seq = to_sequence_or_scalar(parse_particle_argument(particle), "particle");
  std::vector<long> particles;
  particles.reserve(particle_seq.items.size());
  for (const auto& item : particle_seq.items) {
    particles.push_back(nb::cast<long>(item));
  }

  validate_material_argument(material);
  const SequenceOrScalar material_seq = to_sequence_or_scalar(parse_material_argument(material), "material");
  std::vector<long> materials;
  materials.reserve(material_seq.items.size());
  for (const auto& item : material_seq.items) {
    materials.push_back(nb::cast<long>(item));
  }

  const SequenceOrScalar energy_seq = to_sequence_or_scalar(energy_MeV_u, "energy_MeV_u");
  std::vector<double> energies;
  energies.reserve(energy_seq.items.size());
  for (const auto& item : energy_seq.items) {
    energies.push_back(parse_number_scalar(item, "energy_MeV_u"));
  }

  std::vector<long> er_models;
  bool er_is_sequence = false;
  if (is_none_obj(electron_range_model)) {
    er_models.push_back(parse_er_model_scalar(nb::str(spec.default_er_name)));
  } else {
    const SequenceOrScalar er_seq = to_sequence_or_scalar(electron_range_model, "electron_range_model");
    er_is_sequence = er_seq.is_sequence;
    er_models.reserve(er_seq.items.size());
    for (const auto& item : er_seq.items) {
      const long model = parse_er_model_scalar(item);
      if (spec.is_katz && !is_katz_compatible(model)) {
        throw std::invalid_argument("electron range model '" + er_model_name(model) +
                                    "' is incompatible with electron_range_model for the Katz radial dose model '" +
                                    spec.name + "'; allowed models are 'butts_katz', 'waligorski', and 'edmund'");
      }
      er_models.push_back(model);
    }
  }

  const long requested_source = parse_source(source);

  std::vector<size_t> config_shape;
  const std::vector<Configuration> configurations =
      combine_configurations(energies, energy_seq.is_sequence, particles, particle_seq.is_sequence, materials,
                             material_seq.is_sequence, er_models, er_is_sequence, cartesian_product, config_shape);

  const size_t n_points = shell_averaged ? radii.shells.size() : radii.radii.size();
  std::vector<double> results(configurations.size() * n_points, 0.0);

  for (size_t idx = 0; idx < configurations.size(); ++idx) {
    const Configuration& config = configurations[idx];
    if (!std::isfinite(config.energy_MeV_u) || config.energy_MeV_u <= 0.0 || config.energy_MeV_u >= kMaxEnergyMeV_u) {
      throw std::invalid_argument("energy_MeV_u must be positive, finite and < 1e6 MeV/u (got " +
                                  std::to_string(config.energy_MeV_u) + ")");
    }
    const long source_no = resolve_source(requested_source, config.energy_MeV_u, config.particle_no, config.material_no,
                                          allow_bethe_fallback);
    if (shell_averaged) {
      for (size_t s = 0; s < radii.shells.size(); ++s) {
        results[idx * n_points + s] =
            evaluate_shell_average(config, spec, parameters, source_no, radii.shells[s].first, radii.shells[s].second);
      }
    } else {
      const std::vector<double> dose = evaluate_point_dose(config, spec, parameters, source_no, radii.radii);
      std::copy(dose.begin(), dose.end(), results.begin() + static_cast<long>(idx) * static_cast<long>(n_points));
    }
  }

  const bool drop_axis = radii.single;
  if (config_shape.empty() && drop_axis) {
    return nb::cast(results.front());
  }
  std::vector<size_t> shape = config_shape;
  if (!drop_axis) {
    shape.push_back(n_points);
  }
  double* data = new double[std::max<size_t>(results.size(), 1)];
  std::copy(results.begin(), results.end(), data);
  nb::capsule owner(data, [](void* p) noexcept { delete[] static_cast<double*>(p); });
  return nb::ndarray<double, nb::numpy>(data, shape.size(), shape.data(), owner).cast();
}

ModelSpec select_target_model(const char* target, const nb::object& model) {
  if (!nb::isinstance<nb::str>(model)) {
    throw nb::type_error("model must be a track model family name ('katz', 'geiss', or 'cucinotta')");
  }
  std::string family = nb::cast<std::string>(model);
  std::transform(family.begin(), family.end(), family.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

  auto not_implemented = [&](const std::string& fam) -> ModelSpec {
    PyErr_SetString(PyExc_NotImplementedError,
                    ("track model family '" + fam + "' is not implemented for the '" + target + "' target").c_str());
    throw nb::python_error();
  };

  if (std::string(target) == "point") {
    if (family == "katz") return get_model_spec(kKatzPoint);
    if (family == "cucinotta") return get_model_spec(kCucinottaPoint);
    if (family == "geiss") return not_implemented(family);
  } else if (std::string(target) == "site") {
    if (family == "katz") return get_model_spec(kKatzSite);
    if (family == "geiss" || family == "cucinotta") return not_implemented(family);
  } else if (std::string(target) == "extended") {
    if (family == "katz") return get_model_spec(kKatzExtended);
    if (family == "cucinotta") return get_model_spec(kCucinottaExtended);
    if (family == "geiss") return get_model_spec(kGeiss);
  }
  throw std::invalid_argument("Unknown track model family: '" + nb::cast<std::string>(model) +
                              "'; expected 'katz', 'geiss', or 'cucinotta'");
}

nb::object radial_dose_named(ModelKind kind, const nb::object& radius_m, const nb::object& energy_MeV_u,
                             const nb::object& particle, const nb::object& material, const nb::object& rdd_parameters,
                             const nb::object& electron_range_model, const nb::object& source, bool cartesian_product,
                             bool allow_bethe_fallback) {
  return radial_dose_impl(get_model_spec(kind), radius_m, energy_MeV_u, particle, material, rdd_parameters,
                          electron_range_model, source, cartesian_product, allow_bethe_fallback, false);
}

nb::object radial_dose_target(const char* target, const nb::object& radius_m, const nb::object& energy_MeV_u,
                              const nb::object& particle, const nb::object& material, const nb::object& model,
                              const nb::object& rdd_parameters, const nb::object& electron_range_model,
                              const nb::object& source, bool cartesian_product, bool allow_bethe_fallback,
                              bool shell_averaged) {
  const ModelSpec spec = select_target_model(target, model);
  return radial_dose_impl(spec, radius_m, energy_MeV_u, particle, material, rdd_parameters, electron_range_model,
                          source, cartesian_product, allow_bethe_fallback, shell_averaged);
}

}  // namespace

nb::object katz_point(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                      const nb::object& material, const nb::object& rdd_parameters,
                      const nb::object& electron_range_model, const nb::object& source, bool cartesian_product,
                      bool allow_bethe_fallback) {
  return radial_dose_named(kKatzPoint, radius_m, energy_MeV_u, particle, material, rdd_parameters, electron_range_model,
                           source, cartesian_product, allow_bethe_fallback);
}

nb::object geiss(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                 const nb::object& material, const nb::object& rdd_parameters, const nb::object& electron_range_model,
                 const nb::object& source, bool cartesian_product, bool allow_bethe_fallback) {
  return radial_dose_named(kGeiss, radius_m, energy_MeV_u, particle, material, rdd_parameters, electron_range_model,
                           source, cartesian_product, allow_bethe_fallback);
}

nb::object katz_site(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                     const nb::object& material, const nb::object& rdd_parameters,
                     const nb::object& electron_range_model, const nb::object& source, bool cartesian_product,
                     bool allow_bethe_fallback) {
  return radial_dose_named(kKatzSite, radius_m, energy_MeV_u, particle, material, rdd_parameters, electron_range_model,
                           source, cartesian_product, allow_bethe_fallback);
}

nb::object cucinotta_point(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                           const nb::object& material, const nb::object& rdd_parameters,
                           const nb::object& electron_range_model, const nb::object& source, bool cartesian_product,
                           bool allow_bethe_fallback) {
  return radial_dose_named(kCucinottaPoint, radius_m, energy_MeV_u, particle, material, rdd_parameters,
                           electron_range_model, source, cartesian_product, allow_bethe_fallback);
}

nb::object katz_extended_target(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                                const nb::object& material, const nb::object& rdd_parameters,
                                const nb::object& electron_range_model, const nb::object& source,
                                bool cartesian_product, bool allow_bethe_fallback) {
  return radial_dose_named(kKatzExtended, radius_m, energy_MeV_u, particle, material, rdd_parameters,
                           electron_range_model, source, cartesian_product, allow_bethe_fallback);
}

nb::object cucinotta_extended_target(const nb::object& radius_m, const nb::object& energy_MeV_u,
                                     const nb::object& particle, const nb::object& material,
                                     const nb::object& rdd_parameters, const nb::object& electron_range_model,
                                     const nb::object& source, bool cartesian_product, bool allow_bethe_fallback) {
  return radial_dose_named(kCucinottaExtended, radius_m, energy_MeV_u, particle, material, rdd_parameters,
                           electron_range_model, source, cartesian_product, allow_bethe_fallback);
}

nb::object point_target(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                        const nb::object& material, const nb::object& model, const nb::object& rdd_parameters,
                        const nb::object& electron_range_model, const nb::object& source, bool cartesian_product,
                        bool allow_bethe_fallback, bool shell_averaged) {
  return radial_dose_target("point", radius_m, energy_MeV_u, particle, material, model, rdd_parameters,
                            electron_range_model, source, cartesian_product, allow_bethe_fallback, shell_averaged);
}

nb::object site_target(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                       const nb::object& material, const nb::object& model, const nb::object& rdd_parameters,
                       const nb::object& electron_range_model, const nb::object& source, bool cartesian_product,
                       bool allow_bethe_fallback, bool shell_averaged) {
  return radial_dose_target("site", radius_m, energy_MeV_u, particle, material, model, rdd_parameters,
                            electron_range_model, source, cartesian_product, allow_bethe_fallback, shell_averaged);
}

nb::object extended_target(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                           const nb::object& material, const nb::object& model, const nb::object& rdd_parameters,
                           const nb::object& electron_range_model, const nb::object& source, bool cartesian_product,
                           bool allow_bethe_fallback, bool shell_averaged) {
  return radial_dose_target("extended", radius_m, energy_MeV_u, particle, material, model, rdd_parameters,
                            electron_range_model, source, cartesian_product, allow_bethe_fallback, shell_averaged);
}
