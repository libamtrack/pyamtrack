#ifndef WRAPPER_MULTI_ARGUMENT_H
#define WRAPPER_MULTI_ARGUMENT_H

#include <nanobind/nanobind.h>

#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "types.h"
#include "utils.h"

namespace nb = nanobind;

/**
 * Prepares a 1-D NumPy array filled with copies of a scalar value.
 * @param scalar  A Python scalar (int or float) to be broadcasted.
 * @param shape   The size of the resulting 1-D NumPy array.
 * @return        A 1-D nb::ndarray<double> where all elements are equal to `scalar`.
 */
inline nb::object prepare_array_argument(const nb::object& scalar, std::size_t shape) {
  const double value = variant_cast<double>(to_numeric_variant(scalar));
  double* results = new double[shape];
  for (std::size_t i = 0; i < shape; i++) {
    results[i] = value;
  }

  nb::capsule owner(results, [](void* p) noexcept { delete[] (double*)p; });
  auto result_array = nb::ndarray<double, nb::numpy>(results, {shape}, owner).cast();
  return result_array;
}

/**
 * Wraps a multi-argument function to support vectorized or scalar inputs.
 * The function returns either a single scalar (if all inputs were scalars) or a
 * 1-D NumPy array of results corresponding to each set of arguments.
 *
 * @param func   The multi-argument function to wrap. Accepts a vector of
 *               std::variant<double, int> and returns a double.
 * @param input  Vector of nb::object representing the arguments (scalars, lists, or 1-D arrays).
 * @return       Either a scalar nb::object (if all inputs are scalars) or a 1-D
 *               nb::ndarray<double> containing results of `func` applied element-wise.
 *
 * @throws nb::type_error  If any input is not a float, int, list, or 1-D NumPy array.
 * @throws nb::value_error If lists/arrays have incompatible lengths.
 * @throws std::invalid_argument (ValueError) Propagated unchanged from the wrapped function.
 * @throws std::runtime_error For other errors during processing of 1-D arrays.
 */
inline nb::object wrap_multiargument_function(const MultiargumentFunc& func, const std::vector<nb::object>& input_in) {
  // NumPy arrays with object/unicode dtypes are invisible to the
  // DLPack-based nb::ndarray checks below; normalize them to lists
  // (tolist() also unwraps 0-D arrays to scalars).
  std::vector<nb::object> normalized_input;
  normalized_input.reserve(input_in.size());
  for (const auto& raw_argument : input_in) {
    // nanobind converts dtypes (e.g. int to double) for NumPy arrays but not
    // for plain buffers such as array.array('i'). 0-D arrays become scalars.
    const nb::object argument = normalize_array_layout(raw_argument);
    if (is_numpy_array(argument) && !nb::isinstance<nb::ndarray<>>(argument)) {
      normalized_input.push_back(argument.attr("tolist")());
    } else {
      // NumPy scalars (e.g. np.float32) are not Python float/int; unwrap
      // them to plain Python scalars so the checks below accept them.
      normalized_input.push_back(normalize_numpy_scalar(argument));
    }
  }
  const std::vector<nb::object>& input = normalized_input;

  // Check for scalar types (float or int)
  bool scalars_only = true;
  size_t input_length = 0;  // length of input if it is not a scalar
  for (const auto& argument : input) {
    if (nb::isinstance<nb::list>(argument)) {
      auto list = nb::cast<nb::list>(argument);
      input_length = nb::len(list);
      scalars_only = false;
      break;
    } else if (nb::isinstance<nb::ndarray<>>(argument)) {
      auto array = nb::cast<nb::ndarray<>>(argument);
      input_length = array.size();
      scalars_only = false;
      break;
    } else if (!nb::isinstance<nb::float_>(argument) && !nb::isinstance<nb::int_>(argument) &&
               !is_numpy_scalar(argument)) {
      // Handle unsupported types
      throw nb::type_error("Input must be a float, int, list, or 0-D/1-D NumPy array.");
    }
  }
  if (scalars_only) {
    // there is no array or list argument
    std::vector<std::variant<double, int>> input_casted;
    input_casted.reserve(input.size());
    for (const auto& argument : input) {
      input_casted.push_back(to_numeric_variant(argument));
    }
    double result = func(input_casted);
    return nb::cast(result);
  }
  // Check for Python list and / or arrays
  else {
    // there is at least one list or array argument. input_length is length of the first one, others should have the
    // same shape.
    // Arrays are converted to double once here: casting inside the element loop would copy the whole array for every
    // element whenever its dtype is not float64.
    using DoubleArray = nb::ndarray<const double, nb::shape<-1>>;
    std::vector<std::variant<nb::list, DoubleArray>> arguments;
    arguments.reserve(input.size());
    for (const auto& input_element : input) {
      if (nb::isinstance<nb::float_>(input_element) || nb::isinstance<nb::int_>(input_element) ||
          is_numpy_scalar(input_element))
        arguments.emplace_back(nb::cast<DoubleArray>(prepare_array_argument(input_element, input_length)));
      else if (nb::isinstance<nb::list>(input_element)) {
        auto list = nb::cast<nb::list>(input_element);
        if (nb::len(list) != input_length) throw nb::value_error("Incompatible lists/arrays size");
        arguments.emplace_back(std::move(list));
      } else if (nb::isinstance<nb::ndarray<>>(input_element)) {
        // First, cast to a generic ndarray to check ndim and size
        auto array_generic = nb::cast<nb::ndarray<>>(input_element);
        if (array_generic.ndim() != 1) throw nb::value_error("Input NumPy array must be 1-D.");

        // Now safely cast to the required type
        auto array = nb::cast<DoubleArray>(input_element);
        if (array.size() != input_length) throw nb::value_error("Incompatible lists/arrays size");
        arguments.emplace_back(std::move(array));
      } else {
        // Handle unsupported types
        throw nb::type_error("Input must be a float, int, list, or 0-D/1-D NumPy array.");
      }
    }

    double* results = new double[input_length];
    // Owns the buffer from here on, so it is freed if an element raises.
    nb::capsule owner(results, [](void* p) noexcept { delete[] (double*)p; });
    try {
      for (size_t i = 0; i < input_length; i++) {
        std::vector<std::variant<double, int>> arguments_vector;
        arguments_vector.reserve(arguments.size());
        for (const auto& argument : arguments) {
          if (const auto* list = std::get_if<nb::list>(&argument)) {
            // List elements are not normalized above, so they may still be
            // 0-D arrays (unwrapped here) or NumPy scalars (handled by
            // to_numeric_variant).
            const nb::object item = normalize_array_layout((*list)[i]);
            arguments_vector.push_back(to_numeric_variant(item));
          } else {
            arguments_vector.emplace_back(std::get<DoubleArray>(argument)(i));
          }
        }
        results[i] = func(arguments_vector);
      }
    } catch (const nb::cast_error& e) {
      throw nb::type_error("1-D NumPy array dtype cannot be cast to double or input is not suitable.");
    } catch (const std::invalid_argument&) {
      throw;  // Let validation errors surface as ValueError, as in the scalar/Cartesian paths.
    } catch (const std::exception& e) {
      throw std::runtime_error("Error processing 1-D NumPy array: " + std::string(e.what()));
    }

    auto result_array = nb::ndarray<double, nb::numpy>(results, {input_length}, owner).cast();
    return result_array;
  }
}

#endif
