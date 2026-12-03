#include "electron_range.h"

#include <algorithm>
#include <stdexcept>  // For std::runtime_error
#include <string>     // For std::string
#include <vector>     // For std::vector

#include "../wrapper/cartesian_product.h"
#include "../wrapper/multi_argument.h"
#include "../wrapper/utils.h"

extern "C" {
#include "AT_ElectronRange.h"  // Contains AT_max_electron_range_m definition
}
std::vector<std::string> get_models() {
  std::vector<std::string> names;
  for (const auto& [name, id] : STOPPING_MODELS) {
    names.push_back(name);
  }
  return names;
}

int get_model_id(const std::string& model_name) {
  auto it = STOPPING_MODELS.find(model_name);
  if (it == STOPPING_MODELS.end()) {
    throw std::runtime_error("Unknown model name: " + model_name);
  }
  return it->second;
}

int process_model(const nb::object& model) {
  int model_id = 0;
  if (nb::isinstance<nb::str>(model)) {
    std::string model_name = nb::cast<std::string>(model);
    try {
      model_id = get_model_id(model_name);
    } catch (const std::runtime_error& e) {
      throw nb::value_error(e.what());
    }
  } else if (nb::isinstance<nb::int_>(model)) {
    model_id = nb::cast<int>(model);
  } else {
    throw nb::type_error("Model argument must be either an integer or a string");
  }
  return model_id;
}

bool validate_model_scalar(const nb::object& model) {
  if (PyBool_Check(model.ptr())) {
    throw nb::type_error("model must be an integer or a string (not bool)");
  }

  const int model_id = process_model(model);
  const bool supported = std::any_of(
      STOPPING_MODELS.begin(), STOPPING_MODELS.end(),
      [model_id](const auto& entry) { return entry.second == model_id; });
  if (!supported) {
    const std::string message = "Unknown model ID: " + std::to_string(model_id);
    throw nb::value_error(message.c_str());
  }
  return true;
}

nb::object parse_model_argument(const nb::object& model) {
  if (nb::isinstance<nb::list>(model)) {
    nb::list values = nb::cast<nb::list>(model);
    nb::list parsed_values;
    for (size_t i = 0; i < values.size(); ++i) {
      parsed_values.append(parse_model_argument(values[i]));
    }
    return parsed_values;
  }

  if (nb::isinstance<nb::ndarray<>>(model)) {
    if (check_int_dtype(model)) {
      return model;
    }
    return parse_model_argument(model.attr("tolist")());
  }

  return nb::cast(process_model(model));
}

nb::object electron_range(const nb::object& energy_MeV, const nb::object& material, const nb::object& model,
                          const bool cartesian_product) {
  if (!validate_vectorized_argument(energy_MeV, validate_numeric_scalar, true)) {
    throw nb::type_error("energy_MeV must be a number, list, or NumPy array of numbers");
  }
  if (!validate_vectorized_argument(material, validate_material_scalar, true)) {
    throw nb::type_error("material must be an int, a Material, or a list / NumPy array of either");
  }
  if (!validate_vectorized_argument(model, validate_model_scalar, true)) {
    throw nb::type_error("model must be an integer or string, list, or NumPy array of either");
  }

  std::vector<nb::object> arguments_vector;
  arguments_vector.push_back(energy_MeV);
  if (cartesian_product && nb::isinstance<nb::ndarray<>>(material) && check_int_dtype(material)) {
    arguments_vector.push_back(material);
  } else {
    arguments_vector.push_back(parse_material_argument(material));
  }
  arguments_vector.push_back(parse_model_argument(model));
  auto electron_range_vector = [](const std::vector<std::variant<double, int>>& vec) -> double {
    if (vec.size() < 3) {
      throw std::invalid_argument("Input vector must have at least three elements.");
    }
    double energy = variant_cast<double>(vec[0]);
    int mat_id = variant_cast<int>(vec[1]);
    int model_id = variant_cast<int>(vec[2]);

    return AT_max_electron_range_m(energy, mat_id, model_id);
  };
  if (cartesian_product) return wrap_cartesian_product_function(electron_range_vector, arguments_vector);
  return wrap_multiargument_function(electron_range_vector, arguments_vector);
}
