#ifndef ELECTRON_RANGE_H
#define ELECTRON_RANGE_H

#include <nanobind/nanobind.h>
#include <nanobind/stl/map.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/vector.h>

#include <algorithm>
#include <cctype>
#include <map>
#include <stdexcept>
#include <string>

#include "../materials/materials.h"
#include "../wrapper/utils.h"

namespace nb = nanobind;

enum class ElectronRangeModel : int {
  ButtsKatz = 2,
  Waligorski = 3,
  Geiss = 4,
  Scholz = 5,
  Edmund = 6,
  Tabata = 7,
  ScholzNew = 8,
};

/**
 * @brief Available electron range calculation models and their corresponding IDs.
 *
 * This map serves as the single source of truth for all supported models.
 * The string key is the model name used in Python, and the enum value carries
 * the corresponding model ID used in the underlying C/C++ implementation.
 */
inline const std::map<std::string, ElectronRangeModel> ELECTRON_RANGE_MODELS = {
    {"butts_katz", ElectronRangeModel::ButtsKatz}, {"waligorski", ElectronRangeModel::Waligorski},
    {"geiss", ElectronRangeModel::Geiss},          {"scholz", ElectronRangeModel::Scholz},
    {"edmund", ElectronRangeModel::Edmund},        {"tabata", ElectronRangeModel::Tabata},
    {"scholz_new", ElectronRangeModel::ScholzNew},
};

/**
 * @brief Get a list of all available electron range calculation models.
 *
 * @return std::vector<std::string> Vector containing the names of all available models.
 */
std::vector<std::string> get_models();

/**
 * @brief Convert a model name to its corresponding typed model.
 *
 * @param model_name The name of the model as a string.
 * @return ElectronRangeModel The selected model.
 * @throws std::invalid_argument If the model name is not found.
 */
inline ElectronRangeModel parse_model_name(const std::string& model_name, const std::string& argument_name = "model") {
  std::string normalized_name = model_name;
  std::transform(normalized_name.begin(), normalized_name.end(), normalized_name.begin(),
                 [](unsigned char c) { return std::tolower(c); });
  const auto it = ELECTRON_RANGE_MODELS.find(normalized_name);
  if (it == ELECTRON_RANGE_MODELS.end()) {
    throw std::invalid_argument(argument_name + ": Unknown model name: " + model_name);
  }
  return it->second;
}

/**
 * @brief Convert a model name to its corresponding numerical ID.
 *
 * This preserves the existing Python model(name) API.
 */
inline int get_model_id(const std::string& model_name) {
  return static_cast<int>(parse_model_name(model_name));
}

/**
 * @brief Validate and normalize a scalar, list, or integer NumPy-array model argument.
 */
inline ElectronRangeModel parse_model_scalar(const nb::object& model, const std::string& argument_name) {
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

inline void validate_model_argument(const nb::object& argument, const std::string& argument_name = "model") {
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
    const nb::object converted_argument = as_numpy_array_if_ndarray_like(argument);
    if (converted_argument.ptr() != argument.ptr()) {
      validate_model_argument(converted_argument, argument_name);
      return;
    }
  }

  parse_model_scalar(argument, argument_name);
}

inline nb::object parse_model_argument(const nb::object& argument, const std::string& argument_name = "model") {
  if (nb::isinstance<nb::list>(argument)) {
    const nb::list values = nb::cast<nb::list>(argument);
    nb::list parsed_values;
    for (size_t i = 0; i < values.size(); ++i) {
      parsed_values.append(parse_model_argument(values[i], argument_name));
    }
    return parsed_values;
  }

  if (is_numpy_array(argument)) {
    if (!check_int_dtype(argument)) {
      throw nb::type_error((argument_name + " NumPy arrays must have an integer dtype").c_str());
    }
    validate_model_argument(argument.attr("ravel")().attr("tolist")(), argument_name);
    return argument;
  }

  if (nb::isinstance<nb::ndarray<>>(argument)) {
    const nb::object converted_argument = as_numpy_array_if_ndarray_like(argument);
    if (converted_argument.ptr() != argument.ptr()) {
      return parse_model_argument(converted_argument, argument_name);
    }
  }

  return nb::cast(static_cast<int>(parse_model_scalar(argument, argument_name)));
}

/**
 * @brief Calculate the maximum electron range in a material.
 *
 * This function calculates the maximum distance that electrons can travel
 * in a material before losing all their energy, using various theoretical
 * or empirical models.
 *
 * @param energy_MeV Total kinetic energy in MeV. It is converted to MeV/u
 *                   internally (using the particle) for the electron-range
 *                   models. Can be a single value, NumPy array, or Python list.
 * @param particle   Ion object (or sequence of Ions).
 * @param material Either a material ID (int) or a Material object. Boolean values are not accepted.
 *                 Defaults to 1 (Liquid water).
 * @param model The electron range model to use. Can be specified as a string name, model ID,
 *              or ElectronRangeModel enum. Defaults to "tabata" (ID=7).
 * @param cartesian_product Parameter that tells whether to compute the cartesian product (all possible combinations) of
 * the preceding parameters
 * @return nb::object The calculated electron range(s) in meters. Returns a float when all inputs are
 *                   scalar, or a NumPy array when any input is a list or array.
 * @throws nb::type_error If particle is not an Ion, or if material or model has an unsupported type,
 *                        or if either is a bool.
 * @throws std::invalid_argument If the energy is negative/non-finite, or the model/material ID is invalid.
 */
nb::object electron_range(const nb::object& energy_MeV, const nb::object& particle,
                          const nb::object& material = nb::int_(1), const nb::object& model = nb::str("tabata"),
                          bool cartesian_product = false);

#endif  // ELECTRON_RANGE_H
