#include "track_radial.h"

#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "../materials/materials.h"
#include "../stopping/electron_range.h"
#include "../wrapper/cartesian_product.h"
#include "../wrapper/multi_argument.h"

extern "C" {
#include "AT_ElectronRange.h"
}

namespace {

// The model validate/parse helpers below mirror validate_model_argument() and
// parse_model_argument() in src/stopping/electron_range.cpp. They are
// duplicated here because each nanobind target is a standalone module and
// does not link against the stopping target.
ElectronRangeModel parse_model_scalar(const nb::object& model) {
  if (PyBool_Check(model.ptr())) {
    throw nb::type_error("model must be an ElectronRangeModel, string, or integer (not bool)");
  }

  if (nb::isinstance<ElectronRangeModel>(model)) {
    return nb::cast<ElectronRangeModel>(model);
  }

  if (nb::isinstance<nb::str>(model)) {
    const std::string name = nb::cast<std::string>(model);
    const auto it = ELECTRON_RANGE_MODELS.find(name);
    if (it == ELECTRON_RANGE_MODELS.end()) {
      throw std::invalid_argument("Unknown model name: " + name);
    }
    return it->second;
  }

  if (nb::isinstance<nb::int_>(model)) {
    const int model_id = nb::cast<int>(model);
    for (const auto& [name, registered_model] : ELECTRON_RANGE_MODELS) {
      if (static_cast<int>(registered_model) == model_id) {
        return registered_model;
      }
    }
    throw std::invalid_argument("Invalid electron range model ID: " + std::to_string(model_id));
  }

  throw nb::type_error("model must be an ElectronRangeModel, string, or integer");
}

void validate_model_argument_local(const nb::object& argument) {
  if (nb::isinstance<nb::list>(argument)) {
    const nb::list values = nb::cast<nb::list>(argument);
    for (size_t i = 0; i < values.size(); ++i) {
      validate_model_argument_local(values[i]);
    }
    return;
  }

  if (nb::isinstance<nb::ndarray<>>(argument)) {
    if (!check_int_dtype(argument)) {
      throw nb::type_error("model NumPy arrays must have an integer dtype");
    }
    validate_model_argument_local(argument.attr("tolist")());
    return;
  }

  parse_model_scalar(argument);
}

nb::object parse_model_argument_local(const nb::object& argument) {
  if (nb::isinstance<nb::list>(argument)) {
    const nb::list values = nb::cast<nb::list>(argument);
    nb::list parsed_values;
    for (size_t i = 0; i < values.size(); ++i) {
      parsed_values.append(parse_model_argument_local(values[i]));
    }
    return parsed_values;
  }

  if (nb::isinstance<nb::ndarray<>>(argument)) {
    if (!check_int_dtype(argument)) {
      throw nb::type_error("model NumPy arrays must have an integer dtype");
    }
    validate_model_argument_local(argument.attr("tolist")());
    return argument;
  }

  return nb::cast(static_cast<int>(parse_model_scalar(argument)));
}

std::string electron_range_model_name(const long electron_range_model) {
  for (const auto& [name, model] : ELECTRON_RANGE_MODELS) {
    if (static_cast<long>(model) == electron_range_model) {
      return name;
    }
  }
  return std::to_string(electron_range_model);
}

bool is_katz_compatible_electron_range_model(const long electron_range_model) {
  return electron_range_model == ER_ButtsKatz || electron_range_model == ER_Waligorski ||
         electron_range_model == ER_Edmund;
}

void validate_katz_compatible_model_scalars(const nb::object& argument, const char* target_name) {
  if (nb::isinstance<nb::list>(argument)) {
    const nb::list values = nb::cast<nb::list>(argument);
    for (size_t i = 0; i < values.size(); ++i) {
      validate_katz_compatible_model_scalars(values[i], target_name);
    }
    return;
  }

  if (nb::isinstance<nb::ndarray<>>(argument)) {
    validate_katz_compatible_model_scalars(argument.attr("tolist")(), target_name);
    return;
  }

  const long electron_range_model = nb::cast<long>(argument);
  if (!is_katz_compatible_electron_range_model(electron_range_model)) {
    throw std::invalid_argument("electron range model '" + electron_range_model_name(electron_range_model) +
                                "' is incompatible with the '" + target_name +
                                "' target; allowed models are 'butts_katz', 'waligorski', and 'edmund'");
  }
}

// Validates the model argument (types, names, and IDs, recursively for
// sequences) and additionally requires every model to be Katz-compatible.
// Returns the parsed model argument for the shared implementation below.
nb::object parse_katz_compatible_model_argument(const nb::object& model, const char* target_name) {
  validate_model_argument_local(model);
  const nb::object parsed_model = parse_model_argument_local(model);
  validate_katz_compatible_model_scalars(parsed_model, target_name);
  return parsed_model;
}

nb::object track_width_impl(const nb::object& energy_MeV, const nb::object& material, const nb::object& parsed_model,
                            const bool cartesian_product) {
  validate_material_argument(material);

  std::vector<nb::object> arguments_vector;
  arguments_vector.push_back(energy_MeV);
  arguments_vector.push_back(parse_material_argument(material));
  arguments_vector.push_back(parsed_model);

  auto scalar_function = [](const std::vector<std::variant<double, int>>& vec) -> double {
    if (vec.size() < 3) {
      throw std::invalid_argument("Input vector must have at least three elements.");
    }
    double energy = variant_cast<double>(vec[0]);
    int material_id = variant_cast<int>(vec[1]);
    int model_id = variant_cast<int>(vec[2]);

    if (!std::isfinite(energy) || energy < 0.0) {
      throw std::invalid_argument("energy_MeV must be non-negative and finite");
    }

    return AT_max_electron_range_m(energy, material_id, model_id);
  };

  if (cartesian_product) return wrap_cartesian_product_function(scalar_function, arguments_vector);
  return wrap_multiargument_function(scalar_function, arguments_vector);
}

nb::object track_width_for_target(const char* target_name, const nb::object& energy_MeV, const nb::object& material,
                                  const nb::object& model, const bool cartesian_product) {
  validate_material_argument(material);
  const nb::object parsed_model = parse_katz_compatible_model_argument(model, target_name);
  return track_width_impl(energy_MeV, material, parsed_model, cartesian_product);
}

}  // namespace

nb::object track_width(const nb::object& energy_MeV, const nb::object& material, const nb::object& model,
                       const bool cartesian_product) {
  validate_material_argument(material);
  validate_model_argument_local(model);
  return track_width_impl(energy_MeV, material, parse_model_argument_local(model), cartesian_product);
}

nb::object point_track_width(const nb::object& energy_MeV, const nb::object& material, const nb::object& model,
                             const bool cartesian_product) {
  return track_width_for_target("point", energy_MeV, material, model, cartesian_product);
}

nb::object site_track_width(const nb::object& energy_MeV, const nb::object& material, const nb::object& model,
                            const bool cartesian_product) {
  return track_width_for_target("site", energy_MeV, material, model, cartesian_product);
}

nb::object extended_track_width(const nb::object& energy_MeV, const nb::object& material, const nb::object& model,
                                const bool cartesian_product) {
  return track_width_for_target("extended", energy_MeV, material, model, cartesian_product);
}
