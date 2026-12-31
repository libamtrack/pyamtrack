#include "track_radial.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "../materials/materials.h"
#include "../stopping/electron_range.h"
#include "../wrapper/cartesian_product.h"
#include "../wrapper/multi_argument.h"
#include "../wrapper/utils.h"

extern "C" {
#include "AT_ElectronRange.h"  // AT_max_electron_range_m
}

namespace {

// The model validate/parse helpers below mirror validate_model_argument() and
// parse_model_argument() in src/stopping/electron_range.cpp. They are
// duplicated here because each nanobind target is a standalone module and
// does not link against the stopping target.
ElectronRangeModel parse_model_scalar(const nb::object& model, const std::string& argument_name) {
  if (PyBool_Check(model.ptr())) {
    throw nb::type_error((argument_name + " must be an ElectronRangeModel, string, or integer (not bool)").c_str());
  }

  if (nb::isinstance<ElectronRangeModel>(model)) {
    return nb::cast<ElectronRangeModel>(model);
  }

  if (nb::isinstance<nb::str>(model)) {
    const std::string name = nb::cast<std::string>(model);
    std::string normalized_name = name;
    std::transform(normalized_name.begin(), normalized_name.end(), normalized_name.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    const auto it = ELECTRON_RANGE_MODELS.find(normalized_name);
    if (it == ELECTRON_RANGE_MODELS.end()) {
      throw std::invalid_argument(argument_name + ": Unknown model name: " + name);
    }
    return it->second;
  }

  if (nb::isinstance<nb::int_>(model) || is_numpy_integer_scalar(model)) {
    const int model_id = nb::cast<int>(model);
    for (const auto& [name, registered_model] : ELECTRON_RANGE_MODELS) {
      if (static_cast<int>(registered_model) == model_id) {
        return registered_model;
      }
    }
    throw std::invalid_argument(argument_name + ": Invalid electron range model ID: " + std::to_string(model_id));
  }

  throw nb::type_error((argument_name + " must be an ElectronRangeModel, string, or integer").c_str());
}

void validate_model_argument_local(const nb::object& argument, const std::string& argument_name) {
  if (nb::isinstance<nb::list>(argument)) {
    const nb::list values = nb::cast<nb::list>(argument);
    for (size_t i = 0; i < values.size(); ++i) {
      validate_model_argument_local(values[i], argument_name);
    }
    return;
  }

  if (is_numpy_array(argument)) {
    if (!check_int_dtype(argument)) {
      throw nb::type_error((argument_name + " NumPy arrays must have an integer dtype").c_str());
    }
    validate_model_argument_local(argument.attr("tolist")(), argument_name);
    return;
  }

  parse_model_scalar(argument, argument_name);
}

nb::object parse_model_argument_local(const nb::object& argument, const std::string& argument_name) {
  if (nb::isinstance<nb::list>(argument)) {
    nb::list values = nb::cast<nb::list>(argument);
    nb::list parsed_values;
    for (size_t i = 0; i < values.size(); ++i) {
      parsed_values.append(parse_model_argument_local(values[i], argument_name));
    }
    return parsed_values;
  }

  if (is_numpy_array(argument)) {
    if (!check_int_dtype(argument)) {
      throw nb::type_error((argument_name + " NumPy arrays must have an integer dtype").c_str());
    }
    validate_model_argument_local(argument.attr("tolist")(), argument_name);
    return argument;
  }

  return nb::cast(static_cast<int>(parse_model_scalar(argument, argument_name)));
}

// Skeleton stub: replace with a real implementation designed from scratch
// (see the TODOs in track_radial.h). libamtrack entry point planned for
// the implementation:
//   - radial_dose:  AT_D_RDD_Gy dispatcher (AT_RDD.h)
[[noreturn]] void throw_not_implemented(const char* function_name) {
  PyErr_SetString(
      PyExc_NotImplementedError,
      (std::string("track.") + function_name + " is a skeleton template and is not implemented yet").c_str());
  throw nb::python_error();
}

}  // namespace

nb::object track_width(const nb::object& energy_MeV, const nb::object& material, const nb::object& model,
                       bool cartesian_product) {
  validate_vectorized_argument(energy_MeV, validate_numeric_scalar, "energy_MeV", true);
  validate_vectorized_argument(material, validate_material_scalar, "material", true);
  validate_model_argument_local(model, "model");

  std::vector<nb::object> arguments_vector;
  arguments_vector.push_back(energy_MeV);
  arguments_vector.push_back(parse_material_argument(material));
  arguments_vector.push_back(parse_model_argument_local(model, "model"));

  auto track_width_vector = [](const std::vector<std::variant<double, int>>& vec) -> double {
    if (vec.size() < 3) {
      throw std::invalid_argument("Input vector must have at least three elements.");
    }
    double energy = variant_cast<double>(vec[0]);
    int mat_id = variant_cast<int>(vec[1]);
    int model_id = variant_cast<int>(vec[2]);

    if (!std::isfinite(energy) || energy < 0.0) {
      throw std::invalid_argument("energy_MeV must be non-negative and finite");
    }

    return AT_max_electron_range_m(energy, mat_id, model_id);
  };

  if (cartesian_product) return wrap_cartesian_product_function(track_width_vector, arguments_vector);
  return wrap_multiargument_function(track_width_vector, arguments_vector);
}

nb::object radial_dose(const nb::object&, const nb::object&, const nb::object&, const nb::object&, const nb::object&,
                       const nb::object&, const nb::object&, const nb::object&, const nb::object&, const nb::object&,
                       const nb::object&, bool, bool) {
  throw_not_implemented("radial_dose");
}
