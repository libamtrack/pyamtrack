#include "electron_range.h"

#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "../particles/particle_arguments.h"
#include "../wrapper/cartesian_product.h"
#include "../wrapper/multi_argument.h"
#include "../wrapper/utils.h"

extern "C" {
#include "AT_ElectronRange.h"    // Contains AT_max_electron_range_m definition
#include "AT_PhysicsRoutines.h"  // AT_E_MeV_u_from_E_MeV
}
std::vector<std::string> get_models() {
  std::vector<std::string> names;
  for (const auto& [name, model] : ELECTRON_RANGE_MODELS) {
    names.push_back(name);
  }
  return names;
}

ElectronRangeModel parse_model_name(const std::string& model_name, const std::string& argument_name) {
  std::string normalized_name = model_name;
  std::transform(normalized_name.begin(), normalized_name.end(), normalized_name.begin(),
                 [](unsigned char c) { return std::tolower(c); });
  auto it = ELECTRON_RANGE_MODELS.find(normalized_name);
  if (it == ELECTRON_RANGE_MODELS.end()) {
    throw std::invalid_argument(argument_name + ": Unknown model name: " + model_name);
  }
  return it->second;
}

int get_model_id(const std::string& model_name) {
  return static_cast<int>(parse_model_name(model_name));
}

namespace {

ElectronRangeModel parse_model_scalar(const nb::object& model, const std::string& argument_name) {
  if (PyBool_Check(model.ptr())) {
    throw nb::type_error((argument_name + " must be an ElectronRangeModel, string, or integer (not bool)").c_str());
  }

  if (nb::isinstance<ElectronRangeModel>(model)) {
    return nb::cast<ElectronRangeModel>(model);
  }

  if (nb::isinstance<nb::str>(model)) {
    return parse_model_name(nb::cast<std::string>(model), argument_name);
  }

  if (nb::isinstance<nb::int_>(model) || is_numpy_integer_scalar(model)) {
    const auto model_id = try_cast_id(model);
    for (const auto& [name, registered_model] : ELECTRON_RANGE_MODELS) {
      if (model_id && static_cast<long>(registered_model) == *model_id) {
        return registered_model;
      }
    }
    throw std::invalid_argument(argument_name + ": Invalid electron range model ID: " + nb::str(model).c_str());
  }

  throw nb::type_error((argument_name + " must be an ElectronRangeModel, string, or integer").c_str());
}

}  // namespace

void validate_model_argument(const nb::object& argument, const std::string& argument_name) {
  if (nb::isinstance<nb::list>(argument)) {
    const nb::list values = nb::cast<nb::list>(argument);
    for (size_t i = 0; i < values.size(); ++i) {
      const nb::object item = values[i];
      reject_nested_sequence(item, argument_name);
      validate_model_argument(item, argument_name);
    }
    return;
  }

  if (is_numpy_array(argument)) {
    if (!check_int_dtype(argument)) {
      throw nb::type_error((argument_name + " NumPy arrays must have an integer dtype").c_str());
    }
    validate_model_argument(argument.attr("ravel")().attr("tolist")(), argument_name);
    return;
  }

  if (nb::isinstance<nb::ndarray<>>(argument)) {
    nb::object converted_argument = as_numpy_array_if_ndarray_like(argument);
    if (converted_argument.ptr() != argument.ptr()) {
      validate_model_argument(converted_argument, argument_name);
      return;
    }
  }

  parse_model_scalar(argument, argument_name);
}

nb::object parse_model_argument(const nb::object& model, const std::string& argument_name) {
  if (nb::isinstance<nb::list>(model)) {
    nb::list values = nb::cast<nb::list>(model);
    nb::list parsed_values;
    for (size_t i = 0; i < values.size(); ++i) {
      parsed_values.append(parse_model_argument(values[i], argument_name));
    }
    return parsed_values;
  }

  if (is_numpy_array(model)) {
    if (!check_int_dtype(model)) {
      throw nb::type_error((argument_name + " NumPy arrays must have an integer dtype").c_str());
    }
    validate_model_argument(model.attr("ravel")().attr("tolist")(), argument_name);
    return model;
  }

  if (nb::isinstance<nb::ndarray<>>(model)) {
    nb::object converted_model = as_numpy_array_if_ndarray_like(model);
    if (converted_model.ptr() != model.ptr()) {
      return parse_model_argument(converted_model, argument_name);
    }
  }

  return nb::cast(static_cast<int>(parse_model_scalar(model, argument_name)));
}

nb::object electron_range(const nb::object& energy_MeV, const nb::object& material, const nb::object& model,
                          const bool cartesian_product) {
  validate_numeric_argument(energy_MeV, "energy_MeV");
  validate_vectorized_argument(material, validate_material_scalar, "material", true);
  validate_model_argument(model, "model");

  std::vector<nb::object> arguments_vector;
  arguments_vector.push_back(energy_MeV);
  arguments_vector.push_back(parse_particle_argument(particle));
  arguments_vector.push_back(parse_material_argument(material));
  arguments_vector.push_back(parse_model_argument(model));

  auto electron_range_vector = [](const std::vector<std::variant<double, int>>& vec) -> double {
    if (vec.size() < 4) {
      throw std::invalid_argument("Input vector must have at least four elements.");
    }
    double energy_MeV = variant_cast<double>(vec[0]);
    long particle_no = static_cast<long>(variant_cast<int>(vec[1]));
    int mat_id = variant_cast<int>(vec[2]);
    int model_id = variant_cast<int>(vec[3]);

    if (!std::isfinite(energy_MeV) || energy_MeV < 0.0) {
      throw std::invalid_argument("energy_MeV must be non-negative and finite");
    }

    const double energy_MeV_u = AT_E_MeV_u_from_E_MeV(energy_MeV, particle_no);
    return AT_max_electron_range_m(energy_MeV_u, mat_id, model_id);
  };

  if (cartesian_product) return wrap_cartesian_product_function(electron_range_vector, arguments_vector);
  return wrap_multiargument_function(electron_range_vector, arguments_vector);
}
