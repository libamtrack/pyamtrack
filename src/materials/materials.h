#ifndef MATERIALS_H
#define MATERIALS_H

#include <nanobind/nanobind.h>
#include <nanobind/ndarray.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/vector.h>

#include <stdexcept>
#include <string>
#include <vector>

#include "../wrapper/utils.h"

extern "C" {
#include "AT_DataMaterial.h"
}

namespace nb = nanobind;

/**
 * @brief Retrieves the list of material IDs.
 *
 * Example:
 * >>> get_ids()
 * [1, 2, 3, ..., 24]
 *
 * @return std::vector<long> A list of material IDs.
 */
std::vector<long> get_ids();

/**
 * @brief Retrieves the sanitized names of all materials.
 *
 * The sanitized names replace spaces with underscores and remove non-alphanumeric characters.
 *
 * Example:
 * >>> get_names()
 * ['water_liquid', 'aluminum_oxide', 'aluminum', ..., 'lead']
 *
 * @return std::vector<std::string> A list of sanitized material names.
 */
std::vector<std::string> get_names();

/**
 * @brief Retrieves the full names of all materials.
 *
 * Example:
 * >>> get_long_names()
 * ['Water, Liquid', 'Aluminum Oxide', 'Aluminum', ..., 'Lead']
 *
 * @return std::vector<std::string> A list of full material names.
 */
std::vector<std::string> get_long_names();

/**
 * @class Material
 * @brief Represents a material with various physical properties.
 *
 * Example:
 * >>> material = Material(1)
 * >>> material.id
 * 1
 * >>> material.name
 * 'Water, Liquid'
 *
 * Attributes:
 * - id (int): The unique identifier for the material.
 * - density_g_cm3 (float): The density of the material in g/cm³.
 * - I_eV (float): The mean ionization potential in eV.
 * - alpha_g_cm2_MeV (float): Fit parameter for power-law representation of stopping power.
 * - p_MeV (float): Fit parameter for power-law representation of stopping power.
 * - m_g_cm2 (float): Fit parameter for linear representation of fluence changes.
 * - average_A (float): The average mass number of the material.
 * - average_Z (float): The average atomic number of the material.
 * - name (str): The name of the material.
 * - phase (int): The phase of the material (e.g., condensed or gaseous).
 */
class Material {
 public:
  long id;                /**< The unique identifier for the material. */
  double density_g_cm3;   /**< The density of the material in g/cm³. */
  double I_eV;            /**< The mean ionization potential in eV. */
  double alpha_g_cm2_MeV; /**< Fit parameter for power-law representation of stopping power. */
  double p_MeV;           /**< Fit parameter for power-law representation of stopping power. */
  double m_g_cm2;         /**< Fit parameter for linear representation of fluence changes. */
  double average_A;       /**< The average mass number of the material. */
  double average_Z;       /**< The average atomic number of the material. */
  std::string name;       /**< The name of the material. */
  long phase;             /**< The phase of the material (e.g., condensed or gaseous). */

  /**
   * @brief Initializes a Material object.
   *
   * Example:
   * >>> material = Material(1)
   * >>> material.id
   * 1
   * >>> material.name
   * 'Water, Liquid'
   *
   * @param id_or_name The unique identifier or name of the material.
   */
  Material(long id);

  /**
   * @brief Initializes a Material object using its name.
   *
   * Example:
   * >>> material = Material("Water, Liquid")
   * >>> material.id
   * 1
   * >>> material.name
   * 'Water, Liquid'
   *
   * @param name The name of the material.
   * @throws std::invalid_argument if the material name is not found.
   */
  Material(const std::string& name);
};

/**
 * @brief Validates a material argument, recursing into lists and NumPy arrays.
 *
 * This is the single point of material validation: callers must not re-check IDs
 * themselves, so that the accepted set of materials is defined by the libamtrack
 * material table alone. Material 0 ("User defined") is rejected because all of its
 * physical properties are zero.
 *
 * @throws std::invalid_argument (ValueError) if a material ID is not in the material table.
 * @throws nb::type_error if the argument is not an int, Material, list, or NumPy array.
 */
inline void validate_material_scalar(const nb::object& argument, const std::string& argument_name) {
  long id;

  if (nb::isinstance<Material>(argument)) {
    id = nb::cast<Material>(argument).id;
  } else if (PyBool_Check(argument.ptr())) {
    throw nb::type_error(
        (argument_name + " must be an int (not bool), a Material, or a list / NumPy array of either").c_str());
  } else if (nb::isinstance<nb::int_>(argument) || is_numpy_integer_scalar(argument)) {
    const auto parsed_id = try_cast_id(argument);
    if (!parsed_id) {
      throw std::invalid_argument(argument_name + ": invalid material ID: " + nb::str(argument).c_str());
    }
    id = *parsed_id;
  } else {
    throw nb::type_error(
        (argument_name + " must be an int, a Material, or a list / NumPy array of either").c_str());
  }

  if (id < 1 || AT_material_index_from_material_number(id) < 0) {
    throw std::invalid_argument(
        argument_name + ": invalid material ID: " + std::to_string(id));
  }
}

inline nb::object parse_material_argument(const nb::object& argument) {
  if (nb::isinstance<Material>(argument)) {
    return nb::cast<long>(nb::cast<Material>(argument).id);
  }

  if (PyBool_Check(argument.ptr())) {
    throw nb::type_error("material must be an integer (not bool), Material, list, or NumPy array");
  }

  if (nb::isinstance<nb::int_>(argument)) {
    return argument;
  }

  if (is_numpy_integer_scalar(argument)) {
    // Unwrap to a Python int for the downstream wrappers.
    return argument.attr("item")();
  }

  if (nb::isinstance<nb::list>(argument)) {
    nb::list values = nb::cast<nb::list>(argument);
    nb::list parsed_values;
    for (size_t i = 0; i < values.size(); ++i) {
      parsed_values.append(parse_material_argument(values[i]));
    }
    return parsed_values;
  }

  if (is_numpy_array(argument)) {
    // Keep the original array so Cartesian-product evaluation preserves its
    // dimensions. Validation above still checks every element recursively.
    validate_vectorized_argument(argument, validate_material_scalar, "material", true);
    if (nb::cast<size_t>(argument.attr("ndim")) == 0) {
      // A 0-D array is a scalar in array clothing; unwrap it so the
      // element-wise wrapper does not reject it as a non-1-D array.
      // Recurse so a 0-D array of Material objects is converted to its ID.
      return parse_material_argument(argument.attr("item")());
    }
    if (is_object_array(argument)) {
      // Object arrays cannot go through the DLPack-based wrappers
      // downstream; convert elementwise to an ID array of the same shape.
      return parse_array_elements(argument, parse_material_argument);
    }
    // Views such as arr[::2] or transposes are not C-contiguous and are
    // rejected downstream; materialise a dense copy (no-op if already dense).
    return nb::module_::import_("numpy").attr("ascontiguousarray")(argument);
  }

  if (nb::isinstance<nb::ndarray<>>(argument)) {
    nb::object converted_argument = as_numpy_array_if_ndarray_like(argument);
    if (converted_argument.ptr() != argument.ptr()) {
      return parse_material_argument(converted_argument);
    }
  }

  throw nb::type_error("material must be an integer, Material, list, or NumPy array");
}

#endif  // MATERIALS_H
