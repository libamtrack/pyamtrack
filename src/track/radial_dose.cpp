#include "radial_dose.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../materials/materials.h"
#include "../particles/particle_arguments.h"
#include "../stopping/electron_range.h"
#include "../stopping/stopping_power.h"
#include "../wrapper/utils.h"

extern "C" {
#include "AT_ElectronRange.h"
#include "AT_RDD.h"
#include "AT_StoppingPower.h"
#include "AT_StoppingPowerDataICRU.h"
#include "AT_StoppingPowerDataPSTAR.h"
}

namespace {

constexpr int kMaxEnergyMeV_u = 1000000;

struct ModelInfo {
  long rdd_model;
  const char* python_name;
  const char* default_er_name;
  bool is_katz;
};

enum ModelKind { kKatzPoint, kGeiss, kKatzSite, kCucinottaPoint, kKatzExtended, kCucinottaExtended };

// The public RadialDoseModel enum must carry the libamtrack RDD codes.
static_assert(static_cast<int>(RadialDoseModel::KatzPoint) == RDD_KatzPoint);
static_assert(static_cast<int>(RadialDoseModel::Geiss) == RDD_Geiss);
static_assert(static_cast<int>(RadialDoseModel::KatzSite) == RDD_KatzSite);
static_assert(static_cast<int>(RadialDoseModel::CucinottaPoint) == RDD_CucinottaPoint);
static_assert(static_cast<int>(RadialDoseModel::KatzExtendedTarget) == RDD_KatzExtTarget);
static_assert(static_cast<int>(RadialDoseModel::CucinottaExtendedTarget) == RDD_CucinottaExtTarget);

ModelInfo get_model_info(ModelKind kind) {
  switch (kind) {
    case kKatzPoint:
      return {RDD_KatzPoint, "radial_dose_katz_point", "waligorski", true};
    case kGeiss:
      return {RDD_Geiss, "radial_dose_geiss", "geiss", false};
    case kKatzSite:
      return {RDD_KatzSite, "radial_dose_katz_site", "waligorski", true};
    case kCucinottaPoint:
      return {RDD_CucinottaPoint, "radial_dose_cucinotta_point", "tabata", false};
    case kKatzExtended:
      return {RDD_KatzExtTarget, "radial_dose_katz_extended_target", "waligorski", true};
    case kCucinottaExtended:
      return {RDD_CucinottaExtTarget, "radial_dose_cucinotta_extended_target", "tabata", false};
  }
  throw std::runtime_error("Unknown radial dose model kind");
}

// Which explicit model parameters each model uses.
bool uses_r_min_m(ModelKind kind) {
  return kind == kKatzPoint || kind == kCucinottaPoint || kind == kKatzExtended || kind == kCucinottaExtended;
}

bool uses_a0_m(ModelKind kind) {
  return kind == kGeiss || kind == kKatzSite || kind == kKatzExtended || kind == kCucinottaExtended;
}

bool uses_d_min_gy(ModelKind kind) {
  return kind != kGeiss;
}

// The Katz point and extended-target normalizations in libamtrack derive
// solely from AT_RDD_Katz_coeff_Gy_general (beta, effective charge,
// densities, maximum electron range); the LET fetched from the
// stopping-power source is discarded, so tabulated coverage cannot affect
// their results. Every other model uses the LET.
bool uses_stopping_power_source(ModelKind kind) {
  return kind != kKatzPoint && kind != kKatzExtended;
}

// Libamtrack default parameter values, per model (used when a parameter is
// passed as None, and as the literal defaults of the per-model functions).
constexpr double default_r_min_m(ModelKind kind) {
  return (kind == kCucinottaPoint || kind == kCucinottaExtended) ? 5e-11 : 1e-10;
}

constexpr double default_a0_m(ModelKind kind) {
  return (kind == kKatzExtended || kind == kCucinottaExtended) ? 1e-8 : 5e-8;
}

// Build the parameter array expected by libamtrack's AT_D_RDD_Gy for one
// model from its explicit parameters.
std::array<double, 4> model_parameters(ModelKind kind, double r_min_m, double a0_m, double d_min_Gy) {
  switch (kind) {
    case kKatzPoint:
      return {r_min_m, d_min_Gy, 0.0, 0.0};
    case kGeiss:
      return {a0_m, 0.0, 0.0, 0.0};
    case kKatzSite:
      return {a0_m, d_min_Gy, 0.0, 0.0};
    case kCucinottaPoint:
      return {r_min_m, d_min_Gy, 0.0, 0.0};
    case kKatzExtended:
      return {r_min_m, a0_m, d_min_Gy, 0.0};
    case kCucinottaExtended:
      return {r_min_m, a0_m, d_min_Gy, 0.0};
  }
  throw std::runtime_error("Unknown radial dose model kind");
}

// Electron range model parsing/validation is shared with the stopping
// module (electron_range.h, header-inline in the stopping module).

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

// Format a number with %g so small quantities (a0_m, electron ranges) stay
// readable instead of collapsing to 0.000000 as std::to_string would.
std::string format_number_g(double value) {
  char buffer[64];
  std::snprintf(buffer, sizeof(buffer), "%.6g", value);
  return buffer;
}

// --- generic sequence / scalar helpers ---

bool is_number_object(const nb::object& obj) {
  if (PyBool_Check(obj.ptr())) {
    return false;
  }
  return nb::isinstance<nb::float_>(obj) || nb::isinstance<nb::int_>(obj) || is_numpy_scalar(obj) ||
         PyNumber_Check(obj.ptr()) != 0;
}

double parse_number_scalar(const nb::object& obj, const char* argument_name) {
  const std::string message = std::string(argument_name) + " must be a number";
  if (!is_number_object(obj)) {
    throw nb::type_error(message.c_str());
  }
  try {
    return nb::cast<double>(normalize_numpy_scalar(obj));
  } catch (const nb::cast_error&) {
    throw nb::type_error(message.c_str());
  }
}

struct SequenceOrScalar {
  std::vector<nb::object> items;
  bool is_sequence = false;
};

// Splits a scalar / list / tuple / 0-D or 1-D NumPy array argument into elements.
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
  if (is_numpy_array(argument)) {
    const size_t ndim = nb::cast<size_t>(argument.attr("ndim"));
    if (ndim > 1) {
      throw std::invalid_argument(std::string(argument_name) + " must be a scalar, list, or 1-D NumPy array");
    }
    if (ndim == 0) {
      result.items.push_back(argument.attr("item")());
      result.is_sequence = false;
      return result;
    }
    return to_sequence_or_scalar(argument.attr("tolist")(), argument_name);
  }
  result.items.push_back(argument);
  result.is_sequence = false;
  return result;
}

// --- model parameter parsing (explicit r_min_m / a0_m / d_min_Gy arguments) ---

double parse_model_parameter(const nb::object& value, const char* key, double default_value) {
  if (value.ptr() == Py_None) {
    return default_value;
  }
  validate_numeric_scalar(value, key);
  const double parsed = parse_number_scalar(value, key);
  if (!std::isfinite(parsed)) {
    throw std::invalid_argument(std::string(key) + " must be finite");
  }
  if (std::string(key) == "d_min_Gy") {
    if (parsed < 0.0) {
      throw std::invalid_argument("d_min_Gy must be non-negative");
    }
  } else if (parsed <= 0.0) {
    throw std::invalid_argument(std::string(key) + " must be positive");
  }
  return parsed;
}

// --- radius parsing ---

struct RadiusInput {
  std::vector<double> radii;
  bool single = false;  // scalar radius
};

double parse_radius_number(const nb::object& obj) {
  double value = parse_number_scalar(obj, "radius_m");
  if (!std::isfinite(value) || value < 0.0) {
    throw std::invalid_argument("radius_m values must be finite and non-negative");
  }
  return value;
}

RadiusInput parse_radius(const nb::object& radius_m) {
  RadiusInput result;
  const SequenceOrScalar seq = to_sequence_or_scalar(radius_m, "radius_m");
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
// Parsing of the stopping_power_source argument itself is shared with the
// stopping module (parse_stopping_power_source in stopping_power.h,
// header-inline in the stopping module), and is applied for every model.
// Only the per-configuration resolution against the tabulated data (below)
// is radial-dose specific, and only for models that use the LET (see
// uses_stopping_power_source):
//  - "bethe" (explicit) is always usable on its own;
//  - "pstar"/"icru" require tabulated data covering the configuration;
//  - "default" prefers PSTAR when it covers the configuration and needs
//    allow_bethe_fallback=True otherwise. Explicit tabulated sources also
//    fall back to Bethe only with allow_bethe_fallback=True.

struct StoppingPowerEnergyBounds {
  double minimum;
  double maximum;
};

const char* stopping_power_source_name(long source) {
  switch (source) {
    case static_cast<long>(StoppingPowerSource::Bethe):
      return "Bethe";
    case static_cast<long>(StoppingPowerSource::PSTAR):
      return "PSTAR";
    case static_cast<long>(StoppingPowerSource::ICRU):
      return "ICRU";
    default:
      return "unknown";
  }
}

std::optional<StoppingPowerEnergyBounds> get_stopping_power_energy_bounds(long source, long material_no,
                                                                          long particle_no) {
  switch (source) {
    case static_cast<long>(StoppingPowerSource::PSTAR): {
      if (!AT_Stopping_Power_has_data(source, particle_no, material_no)) {
        return std::nullopt;
      }
      const double minimum = AT_PSTAR_E_MeV_u_min(particle_no, material_no);
      const double maximum = AT_PSTAR_E_MeV_u_max(particle_no, material_no);
      if (minimum < 0.0 || maximum < 0.0) {
        return std::nullopt;
      }
      return StoppingPowerEnergyBounds{minimum, maximum};
    }
    case static_cast<long>(StoppingPowerSource::ICRU): {
      if (!AT_Stopping_Power_has_data(source, particle_no, material_no)) {
        return std::nullopt;
      }
      const double minimum = AT_ICRU_E_MeV_u_min(particle_no, material_no);
      const double maximum = AT_ICRU_E_MeV_u_max(particle_no, material_no);
      if (minimum < 0.0 || maximum < 0.0) {
        return std::nullopt;
      }
      return StoppingPowerEnergyBounds{minimum, maximum};
    }
    default:
      return std::nullopt;
  }
}

long resolve_stopping_power_source(long requested_source, double energy_MeV_u, long material_no, long particle_no,
                                   bool allow_bethe_fallback) {
  if (requested_source == static_cast<long>(StoppingPowerSource::Bethe)) {
    return requested_source;
  }
  if (requested_source == static_cast<long>(StoppingPowerSource::PSTAR) ||
      requested_source == static_cast<long>(StoppingPowerSource::ICRU)) {
    const auto bounds = get_stopping_power_energy_bounds(requested_source, material_no, particle_no);
    if (bounds.has_value() && energy_MeV_u >= bounds->minimum && energy_MeV_u <= bounds->maximum) {
      return requested_source;
    }
    if (allow_bethe_fallback) {
      return static_cast<long>(StoppingPowerSource::Bethe);
    }
    if (bounds.has_value()) {
      throw std::invalid_argument("energy_MeV_u=" + std::to_string(energy_MeV_u) + " is outside the " +
                                  stopping_power_source_name(requested_source) + " range [" +
                                  std::to_string(bounds->minimum) + ", " + std::to_string(bounds->maximum) + "] MeV/u");
    }
    throw std::invalid_argument(std::string(stopping_power_source_name(requested_source)) +
                                " data is not available for material ID " + std::to_string(material_no) +
                                " and particle " + std::to_string(particle_no));
  }
  // "default": PSTAR when it covers the configuration, Bethe otherwise.
  const auto bounds =
      get_stopping_power_energy_bounds(static_cast<long>(StoppingPowerSource::PSTAR), material_no, particle_no);
  if (bounds.has_value() && energy_MeV_u >= bounds->minimum && energy_MeV_u <= bounds->maximum) {
    return static_cast<long>(StoppingPowerSource::PSTAR);
  }
  if (allow_bethe_fallback) {
    return static_cast<long>(StoppingPowerSource::Bethe);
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

std::string describe_configuration(const Configuration& config) {
  return "energy_MeV_u=" + format_number_g(config.energy_MeV_u) +
         " MeV/u, particle_no=" + std::to_string(config.particle_no) +
         ", material_no=" + std::to_string(config.material_no) + ", electron_range_model='" +
         er_model_name(config.er_model) + "'";
}

// The Katz site model averages the dose over the outer shell [a0_m, r_max].
// libamtrack clamps a0_m to r_max when r_max <= a0_m, leaving an empty shell
// whose average is 0/0 (NaN), so reject such configurations up front instead
// of surfacing a non-finite dose from AT_D_RDD_Gy.
void validate_katz_site_a0(const Configuration& config, double a0_m) {
  const double r_max_m = AT_max_electron_range_m(config.energy_MeV_u, static_cast<int>(config.material_no),
                                                 static_cast<int>(config.er_model));
  if (!(r_max_m > a0_m)) {
    throw std::invalid_argument("energy_MeV_u=" + format_number_g(config.energy_MeV_u) +
                                " MeV/u is too low for radial_dose_katz_site with a0_m=" + format_number_g(a0_m) +
                                " m: the maximum electron range is " + format_number_g(r_max_m) + " m (" +
                                describe_configuration(config) + "), which must exceed a0_m; reduce a0_m below " +
                                format_number_g(r_max_m) + " m or increase energy_MeV_u");
  }
}

std::vector<double> evaluate_point_dose(const Configuration& config, const ModelInfo& spec,
                                        const std::array<double, 4>& parameters, long source_no,
                                        const std::vector<double>& radii) {
  std::vector<double> dose(radii.size(), 0.0);
  std::array<double, 4> mutable_parameters = parameters;
  const int status = AT_D_RDD_Gy(static_cast<long>(radii.size()), radii.data(), config.energy_MeV_u, config.particle_no,
                                 config.material_no, spec.rdd_model, mutable_parameters.data(), config.er_model,
                                 source_no, dose.data());
  if (status != 0) {
    throw std::runtime_error("libamtrack AT_D_RDD_Gy failed with status " + std::to_string(status) + " for model '" +
                             spec.python_name + "' (" + describe_configuration(config) + ")");
  }
  for (double value : dose) {
    if (!std::isfinite(value) || value < 0.0) {
      throw std::runtime_error("libamtrack radial dose calculation failed (non-finite or negative dose) for model '" +
                               std::string(spec.python_name) + "' (" + describe_configuration(config) + ")");
    }
  }
  return dose;
}

nb::object radial_dose_impl(ModelKind kind, const nb::object& radius_m, const nb::object& energy_MeV_u,
                            const nb::object& particle, const nb::object& material, double r_min_m, double a0_m,
                            double d_min_Gy, const nb::object& electron_range_model,
                            const nb::object& stopping_power_source, bool cartesian_product,
                            bool allow_bethe_fallback) {
  const ModelInfo info = get_model_info(kind);
  const std::array<double, 4> parameters = model_parameters(kind, r_min_m, a0_m, d_min_Gy);
  validate_vectorized_argument(radius_m, validate_numeric_scalar, "radius_m", true);
  const RadiusInput radii = parse_radius(radius_m);

  validate_vectorized_argument(particle, validate_particle_scalar, "particle", true);
  const SequenceOrScalar particle_seq = to_sequence_or_scalar(parse_particle_argument(particle), "particle");
  std::vector<long> particles;
  particles.reserve(particle_seq.items.size());
  for (const auto& item : particle_seq.items) {
    particles.push_back(nb::cast<long>(item));
  }

  validate_vectorized_argument(material, validate_material_scalar, "material", true);
  const SequenceOrScalar material_seq = to_sequence_or_scalar(parse_material_argument(material), "material");
  std::vector<long> materials;
  materials.reserve(material_seq.items.size());
  for (const auto& item : material_seq.items) {
    materials.push_back(nb::cast<long>(item));
  }

  validate_vectorized_argument(energy_MeV_u, validate_numeric_scalar, "energy_MeV_u", true);
  const SequenceOrScalar energy_seq = to_sequence_or_scalar(energy_MeV_u, "energy_MeV_u");
  std::vector<double> energies;
  energies.reserve(energy_seq.items.size());
  for (const auto& item : energy_seq.items) {
    energies.push_back(parse_number_scalar(item, "energy_MeV_u"));
  }

  std::vector<long> er_models;
  bool er_is_sequence = false;
  if (electron_range_model.ptr() == Py_None) {
    er_models.push_back(static_cast<long>(parse_model_name(info.default_er_name, "electron_range_model")));
  } else {
    validate_model_argument(electron_range_model, "electron_range_model");
    const SequenceOrScalar er_seq = to_sequence_or_scalar(
        parse_model_argument(electron_range_model, "electron_range_model"), "electron_range_model");
    er_is_sequence = er_seq.is_sequence;
    er_models.reserve(er_seq.items.size());
    for (const auto& item : er_seq.items) {
      const long model = nb::cast<long>(item);
      if (info.is_katz && !is_katz_compatible(model)) {
        throw std::invalid_argument("electron range model '" + er_model_name(model) +
                                    "' is incompatible with electron_range_model for the Katz radial dose model '" +
                                    info.python_name +
                                    "'; allowed models are 'butts_katz', 'waligorski', and 'edmund'");
      }
      er_models.push_back(model);
    }
  }

  const long requested_source = parse_stopping_power_source(stopping_power_source, "stopping_power_source");

  std::vector<size_t> config_shape;
  const std::vector<Configuration> configurations =
      combine_configurations(energies, energy_seq.is_sequence, particles, particle_seq.is_sequence, materials,
                             material_seq.is_sequence, er_models, er_is_sequence, cartesian_product, config_shape);

  const size_t n_points = radii.radii.size();
  std::vector<double> results(configurations.size() * n_points, 0.0);

  for (size_t idx = 0; idx < configurations.size(); ++idx) {
    const Configuration& config = configurations[idx];
    if (!std::isfinite(config.energy_MeV_u) || config.energy_MeV_u <= 0.0 || config.energy_MeV_u >= kMaxEnergyMeV_u) {
      throw std::invalid_argument("energy_MeV_u must be positive, finite and < 1e6 MeV/u (got " +
                                  std::to_string(config.energy_MeV_u) + ")");
    }
    // For stopping-power-independent models the requested source was
    // already validated by parse_stopping_power_source above; coverage
    // resolution is skipped and Bethe is passed to AT_D_RDD_Gy (which
    // always queries a source, but discards the LET for these models).
    const long source_no =
        uses_stopping_power_source(kind)
            ? resolve_stopping_power_source(requested_source, config.energy_MeV_u, config.material_no,
                                            config.particle_no, allow_bethe_fallback)
            : static_cast<long>(StoppingPowerSource::Bethe);
    if (kind == kKatzSite) {
      validate_katz_site_a0(config, a0_m);
    }
    const std::vector<double> dose = evaluate_point_dose(config, info, parameters, source_no, radii.radii);
    std::copy(dose.begin(), dose.end(), results.begin() + static_cast<long>(idx) * static_cast<long>(n_points));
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

std::string parse_selector(const nb::object& argument, const char* argument_name) {
  if (!nb::isinstance<nb::str>(argument)) {
    throw nb::type_error((std::string(argument_name) + " must be a string").c_str());
  }
  std::string value = nb::cast<std::string>(argument);
  std::transform(value.begin(), value.end(), value.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return value;
}

const char* family_of_kind(ModelKind kind) {
  switch (kind) {
    case kGeiss:
      return "geiss";
    case kCucinottaPoint:
    case kCucinottaExtended:
      return "cucinotta";
    default:
      return "katz";
  }
}

const char* target_of_kind(ModelKind kind) {
  switch (kind) {
    case kKatzSite:
      return "site";
    case kGeiss:
    case kKatzExtended:
    case kCucinottaExtended:
      return "extended";
    default:
      return "point";
  }
}

ModelKind kind_of_radial_dose_model(RadialDoseModel model) {
  switch (model) {
    case RadialDoseModel::KatzPoint:
      return kKatzPoint;
    case RadialDoseModel::Geiss:
      return kGeiss;
    case RadialDoseModel::KatzSite:
      return kKatzSite;
    case RadialDoseModel::CucinottaPoint:
      return kCucinottaPoint;
    case RadialDoseModel::KatzExtendedTarget:
      return kKatzExtended;
    case RadialDoseModel::CucinottaExtendedTarget:
      return kCucinottaExtended;
  }
  throw std::invalid_argument("Unknown RadialDoseModel value");
}

const char* radial_dose_model_name(RadialDoseModel model) {
  switch (model) {
    case RadialDoseModel::KatzPoint:
      return "KATZ_POINT";
    case RadialDoseModel::Geiss:
      return "GEISS";
    case RadialDoseModel::KatzSite:
      return "KATZ_SITE";
    case RadialDoseModel::CucinottaPoint:
      return "CUCINOTTA_POINT";
    case RadialDoseModel::KatzExtendedTarget:
      return "KATZ_EXTENDED_TARGET";
    case RadialDoseModel::CucinottaExtendedTarget:
      return "CUCINOTTA_EXTENDED_TARGET";
  }
  return "unknown";
}

ModelKind select_model_kind(const nb::object& model, const nb::object& r_min_m, const nb::object& a0_m,
                            const nb::object& d_min_Gy) {
  if (!nb::isinstance<RadialDoseModel>(model)) {
    throw nb::type_error("model must be a RadialDoseModel (e.g. RadialDoseModel.KATZ_POINT)");
  }
  const ModelKind kind = kind_of_radial_dose_model(nb::cast<RadialDoseModel>(model));
  const std::string family = family_of_kind(kind);
  const std::string target_name = target_of_kind(kind);

  // Parameters the selected model does not use must be left at None.
  const ModelInfo info = get_model_info(kind);
  if (!uses_r_min_m(kind) && r_min_m.ptr() != Py_None) {
    throw std::invalid_argument("r_min_m is not used by the '" + family + "' model with target '" + target_name +
                                "' (" + std::string(info.python_name) + "); leave it at None");
  }
  if (!uses_a0_m(kind) && a0_m.ptr() != Py_None) {
    throw std::invalid_argument("a0_m is not used by the '" + family + "' model with target '" + target_name + "' (" +
                                std::string(info.python_name) + "); leave it at None");
  }
  if (!uses_d_min_gy(kind) && d_min_Gy.ptr() != Py_None) {
    throw std::invalid_argument("d_min_Gy is not used by the '" + family + "' model with target '" + target_name +
                                "' (" + std::string(info.python_name) + "); leave it at None");
  }
  return kind;
}

}  // namespace

nb::object radial_dose_katz_point(const nb::object& radius_m, const nb::object& energy_MeV_u,
                                  const nb::object& particle, const nb::object& material, const nb::object& r_min_m,
                                  const nb::object& d_min_Gy, const nb::object& electron_range_model,
                                  const nb::object& stopping_power_source, bool cartesian_product,
                                  bool allow_bethe_fallback) {
  const double r_min = parse_model_parameter(r_min_m, "r_min_m", 1e-10);
  const double d_min = parse_model_parameter(d_min_Gy, "d_min_Gy", 1e-10);
  return radial_dose_impl(kKatzPoint, radius_m, energy_MeV_u, particle, material, r_min, 0.0, d_min,
                          electron_range_model, stopping_power_source, cartesian_product, allow_bethe_fallback);
}

nb::object radial_dose_geiss(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                             const nb::object& material, const nb::object& a0_m, const nb::object& electron_range_model,
                             const nb::object& stopping_power_source, bool cartesian_product,
                             bool allow_bethe_fallback) {
  const double a0 = parse_model_parameter(a0_m, "a0_m", 5e-8);
  return radial_dose_impl(kGeiss, radius_m, energy_MeV_u, particle, material, 0.0, a0, 0.0, electron_range_model,
                          stopping_power_source, cartesian_product, allow_bethe_fallback);
}

nb::object radial_dose_katz_site(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                                 const nb::object& material, const nb::object& a0_m, const nb::object& d_min_Gy,
                                 const nb::object& electron_range_model, const nb::object& stopping_power_source,
                                 bool cartesian_product, bool allow_bethe_fallback) {
  const double a0 = parse_model_parameter(a0_m, "a0_m", 5e-8);
  const double d_min = parse_model_parameter(d_min_Gy, "d_min_Gy", 1e-10);
  return radial_dose_impl(kKatzSite, radius_m, energy_MeV_u, particle, material, 0.0, a0, d_min, electron_range_model,
                          stopping_power_source, cartesian_product, allow_bethe_fallback);
}

nb::object radial_dose_cucinotta_point(const nb::object& radius_m, const nb::object& energy_MeV_u,
                                       const nb::object& particle, const nb::object& material,
                                       const nb::object& r_min_m, const nb::object& d_min_Gy,
                                       const nb::object& electron_range_model, const nb::object& stopping_power_source,
                                       bool cartesian_product, bool allow_bethe_fallback) {
  const double r_min = parse_model_parameter(r_min_m, "r_min_m", 5e-11);
  const double d_min = parse_model_parameter(d_min_Gy, "d_min_Gy", 1e-10);
  return radial_dose_impl(kCucinottaPoint, radius_m, energy_MeV_u, particle, material, r_min, 0.0, d_min,
                          electron_range_model, stopping_power_source, cartesian_product, allow_bethe_fallback);
}

nb::object radial_dose_katz_extended_target(const nb::object& radius_m, const nb::object& energy_MeV_u,
                                            const nb::object& particle, const nb::object& material,
                                            const nb::object& r_min_m, const nb::object& a0_m,
                                            const nb::object& d_min_Gy, const nb::object& electron_range_model,
                                            const nb::object& stopping_power_source, bool cartesian_product,
                                            bool allow_bethe_fallback) {
  const double r_min = parse_model_parameter(r_min_m, "r_min_m", 1e-10);
  const double a0 = parse_model_parameter(a0_m, "a0_m", 1e-8);
  const double d_min = parse_model_parameter(d_min_Gy, "d_min_Gy", 1e-10);
  return radial_dose_impl(kKatzExtended, radius_m, energy_MeV_u, particle, material, r_min, a0, d_min,
                          electron_range_model, stopping_power_source, cartesian_product, allow_bethe_fallback);
}

nb::object radial_dose_cucinotta_extended_target(const nb::object& radius_m, const nb::object& energy_MeV_u,
                                                 const nb::object& particle, const nb::object& material,
                                                 const nb::object& r_min_m, const nb::object& a0_m,
                                                 const nb::object& d_min_Gy, const nb::object& electron_range_model,
                                                 const nb::object& stopping_power_source, bool cartesian_product,
                                                 bool allow_bethe_fallback) {
  const double r_min = parse_model_parameter(r_min_m, "r_min_m", 5e-11);
  const double a0 = parse_model_parameter(a0_m, "a0_m", 1e-8);
  const double d_min = parse_model_parameter(d_min_Gy, "d_min_Gy", 1e-10);
  return radial_dose_impl(kCucinottaExtended, radius_m, energy_MeV_u, particle, material, r_min, a0, d_min,
                          electron_range_model, stopping_power_source, cartesian_product, allow_bethe_fallback);
}

nb::object radial_dose(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                       const nb::object& material, const nb::object& model, const nb::object& r_min_m,
                       const nb::object& a0_m, const nb::object& d_min_Gy, const nb::object& electron_range_model,
                       const nb::object& stopping_power_source, bool cartesian_product, bool allow_bethe_fallback) {
  const ModelKind kind = select_model_kind(model, r_min_m, a0_m, d_min_Gy);
  // None means the selected model's libamtrack default value.
  const double r_min = parse_model_parameter(r_min_m, "r_min_m", default_r_min_m(kind));
  const double a0 = parse_model_parameter(a0_m, "a0_m", default_a0_m(kind));
  const double d_min = parse_model_parameter(d_min_Gy, "d_min_Gy", 1e-10);
  return radial_dose_impl(kind, radius_m, energy_MeV_u, particle, material, r_min, a0, d_min, electron_range_model,
                          stopping_power_source, cartesian_product, allow_bethe_fallback);
}
