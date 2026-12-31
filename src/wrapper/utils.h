#ifndef WRAPPER_UTILS_H
#define WRAPPER_UTILS_H

#include <nanobind/stl/string.h>
#include <nanobind/nanobind.h>
#include <nanobind/ndarray.h>

#include <optional>
#include <stdexcept>
#include <string>
#include <variant>

namespace nb = nanobind;

// Check if a given NumPy array has an integer dtype.
// Returns true if the array's dtype is any of the standard integer types (signed or unsigned, 8/16/32/64-bit).
inline bool check_int_dtype(const nb::object& array) {
  return nb::isinstance<nb::ndarray<int8_t>>(array) || nb::isinstance<nb::ndarray<uint8_t>>(array) ||
         nb::isinstance<nb::ndarray<int16_t>>(array) || nb::isinstance<nb::ndarray<uint16_t>>(array) ||
         nb::isinstance<nb::ndarray<int32_t>>(array) || nb::isinstance<nb::ndarray<uint32_t>>(array) ||
         nb::isinstance<nb::ndarray<int64_t>>(array) || nb::isinstance<nb::ndarray<uint64_t>>(array);
}

// Function to check whether given ndarray is C-contiguous (row-major contiguous).
//
// C-contiguous means the array is stored in memory row by row (like in C),
// opposite to to Fortran’s column-major format.
//
// Ndarrays can become non-contiguous, for example after a slicing operation
// like array[::2], where the elements are no longer stored in one continuous block.
//
// To keep track of where each element lives in memory, NumPy uses strides.
// A stride tells you how many steps in memory you must move
// to advance by 1 element along a given axis.
//   - In NumPy’s Python API, strides are expressed in bytes.
//   - In nanobind, strides are expressed in number of elements
//
// Example: for a 2D array of shape (3, 4):
//   stride[1] = 1      -> moving along columns steps through consecutive elements
//   stride[0] = 4      -> moving to the next row skips over 4 elements
//
// For an array to be C-contiguous, the last stride must always be 1,
// and each preceding stride must equal the product of all dimensions after it.
template <typename T>
inline bool is_c_contiguous(const nb::ndarray<T>& arr) {
  if (arr.size() == 0) return true;
  size_t expected_stride = 1;
  for (int i = arr.ndim() - 1; i >= 0; --i) {
    if (arr.stride(i) != expected_stride) return false;
    expected_stride *= arr.shape(i);
  }
  return true;
}

// Safely converts the value stored in a std::variant<double, int> to type T.
// Uses std::visit to handle both double and int cases and casts the value to the requested type.
template <typename T>
T variant_cast(const std::variant<double, int>& v) {
  return std::visit([](auto&& arg) -> T { return static_cast<T>(arg); }, v);
}

inline bool is_object_array(const nb::object& array) {
  return nb::cast<std::string>(
             array.attr("dtype").attr("kind")) == "O";
}

// Python-level NumPy array check. Unlike nb::isinstance<nb::ndarray<>>(),
// which goes through DLPack and therefore rejects object/unicode dtypes
// (DLPack has no codes for them), this recognizes every np.ndarray.
inline bool is_numpy_array(const nb::object& argument) {
  return nb::isinstance(argument, nb::module_::import_("numpy").attr("ndarray"));
}

// Checks for NumPy scalar types. Only np.float64 is also a Python float
// (and no NumPy integer is a Python int), so nb::float_/nb::int_ and
// PyFloat_Check/PyLong_Check miss e.g. np.float32 and np.int64. np.bool_
// is neither np.integer nor np.floating, so it is excluded here.
inline bool is_numpy_integer_scalar(const nb::object& argument) {
  return nb::isinstance(argument, nb::module_::import_("numpy").attr("integer"));
}

inline bool is_numpy_floating_scalar(const nb::object& argument) {
  return nb::isinstance(argument, nb::module_::import_("numpy").attr("floating"));
}

inline bool is_numpy_scalar(const nb::object& argument) {
  return is_numpy_integer_scalar(argument) || is_numpy_floating_scalar(argument);
}

// Converts a NumPy scalar to the equivalent Python int/float via .item();
// every other object is returned unchanged.
inline nb::object normalize_numpy_scalar(const nb::object& argument) {
  return is_numpy_scalar(argument) ? argument.attr("item")() : argument;
}

// Converts a Python or NumPy number to the variant passed to the wrapped
// functions. Integers that do not fit in int (e.g. fluences above 2.1e9) are
// stored as double. Throws std::invalid_argument (ValueError) for integers
// beyond the double range and nb::cast_error for non-numeric values.
inline std::variant<double, int> to_numeric_variant(const nb::object& value) {
  // Test for Python ints first: the NumPy check imports numpy on every call,
  // and this function runs for each element.
  const bool is_python_int = PyLong_Check(value.ptr());
  if (PyFloat_Check(value.ptr()) || (!is_python_int && is_numpy_floating_scalar(value))) {
    return nb::cast<double>(value);
  }

  int int_value = 0;
  if (nb::try_cast<int>(value, int_value)) {
    return int_value;
  }

  nb::object integer = nb::steal(PyNumber_Index(value.ptr()));
  if (!integer.is_valid()) {
    PyErr_Clear();
    throw nb::cast_error();
  }
  const double double_value = PyLong_AsDouble(integer.ptr());
  if (PyErr_Occurred()) {
    PyErr_Clear();
    throw std::invalid_argument("Integer value is too large to be represented as a float");
  }
  return double_value;
}

// Converts an integer ID to long. Returns std::nullopt when it does not fit, so
// that callers can report it as an invalid ID (ValueError) in their own words.
inline std::optional<long> try_cast_id(const nb::object& value) {
  long id = 0;
  if (nb::try_cast<long>(value, id)) {
    return id;
  }
  return std::nullopt;
}

// Converts objects nanobind can read as arrays (nb::ndarray<>) but that are
// not np.ndarrays to a NumPy array: buffer-protocol objects (array.array,
// memoryview) via np.asarray, DLPack objects (tensors, objects exposing only
// __dlpack__) via np.from_dlpack. Returns the argument unchanged when it is
// not ndarray-like or conversion fails, so callers fall through to the scalar
// validators / parsers and raise their usual TypeError. Callers must compare
// ptr() against the original argument before recursing on the result.
inline nb::object as_numpy_array_if_ndarray_like(const nb::object& argument) {
  if (is_numpy_array(argument) || !nb::isinstance<nb::ndarray<>>(argument)) {
    return argument;
  }
  nb::object numpy = nb::module_::import_("numpy");
  if (nb::hasattr(argument, "__dlpack__")) {
    try {
      return numpy.attr("from_dlpack")(argument);
    } catch (const nb::python_error&) {
      return argument;
    }
  }
  try {
    return numpy.attr("asarray")(argument);
  } catch (const nb::python_error&) {
    return argument;
  }
}

// Prepares an array argument for the wrappers, which read the data buffer
// directly: 0-D arrays are unwrapped to scalars, strided views and transposes
// are copied to a C-contiguous array (dense arrays are not copied). Everything
// that is not array-like is returned unchanged.
inline nb::object normalize_array_layout(const nb::object& argument) {
  // Plain Python numbers are never array-like; skip the costly array checks.
  if (PyFloat_Check(argument.ptr()) || PyLong_Check(argument.ptr())) return argument;

  const nb::object array = as_numpy_array_if_ndarray_like(argument);
  if (!is_numpy_array(array)) return array;
  // Must come first: ascontiguousarray turns 0-D arrays into 1-D ones.
  if (nb::cast<size_t>(array.attr("ndim")) == 0) return array.attr("item")();
  return nb::module_::import_("numpy").attr("ascontiguousarray")(array);
}

// Rejects a list element that is itself a sequence. Lists are flat sequences of
// values; multidimensional input must be a NumPy array.
inline void reject_nested_sequence(const nb::object& item, const std::string& argument_name) {
  if (PyFloat_Check(item.ptr()) || PyLong_Check(item.ptr())) return;

  bool is_nested = nb::isinstance<nb::list>(item);
  if (!is_nested) {
    const nb::object array = as_numpy_array_if_ndarray_like(item);
    is_nested = is_numpy_array(array) && nb::cast<size_t>(array.attr("ndim")) > 0;
  }
  if (is_nested) {
    throw nb::type_error((argument_name + ": nested lists are not supported; use a NumPy array").c_str());
  }
}

// Converts each element of a NumPy array to an integer ID with parse_scalar.
// The result is a C-contiguous int64 array of the same shape, so Cartesian
// products keep the dimensions of object and string arrays. A 0-D array
// becomes a single ID.
template <typename ScalarParserFunc>
inline nb::object parse_array_elements(const nb::object& array, const ScalarParserFunc& parse_scalar) {
  if (nb::cast<size_t>(array.attr("ndim")) == 0) {
    return nb::cast(parse_scalar(array.attr("item")()));
  }

  const nb::list values = nb::cast<nb::list>(array.attr("ravel")().attr("tolist")());
  nb::list ids;
  for (size_t i = 0; i < values.size(); ++i) {
    ids.append(parse_scalar(values[i]));
  }
  return nb::module_::import_("numpy").attr("array")(ids, "int64").attr("reshape")(array.attr("shape"));
}

template <typename ScalarValidatorFunc>
inline void validate_vectorized_argument(const nb::object& argument, const ScalarValidatorFunc& validate_scalar,
                                         const std::string& argument_name, bool check_all_values = false) {
  // Plain Python numbers are never array-like; skip the costly array checks.
  if (PyFloat_Check(argument.ptr()) || PyLong_Check(argument.ptr())) {
    validate_scalar(argument, argument_name);
    return;
  }

  // Buffer-protocol / DLPack objects (array.array, memoryview, tensors) are
  // readable as arrays by nanobind but are not np.ndarrays; convert first so
  // they take the ndarray path below instead of falling through to the
  // scalar validator. Unconverted objects keep the existing behaviour.
  nb::object array_argument = as_numpy_array_if_ndarray_like(argument);
  if (array_argument.ptr() != argument.ptr()) {
    validate_vectorized_argument(array_argument, validate_scalar, argument_name, check_all_values);
    return;
  }

  if (nb::isinstance<nb::list>(argument)) {
    auto list_values = nb::cast<nb::list>(argument);

    for (size_t i = 0; i < list_values.size(); i++) {
      nb::object item = nb::cast(list_values[i]);
      reject_nested_sequence(item, argument_name);
      validate_vectorized_argument(item, validate_scalar, argument_name, check_all_values);
    }
    return;
  }

  if (is_numpy_array(argument)) {
    // ndim/size via Python attributes: nb::cast<nb::ndarray<>>() would go
    // through DLPack and fail for object/unicode dtypes.
    const size_t ndim = nb::cast<size_t>(argument.attr("ndim"));
    const size_t size = nb::cast<size_t>(argument.attr("size"));

    if (ndim == 0) {
      validate_scalar(argument.attr("tolist")(), argument_name);
      return;
    }

    if (size == 0) return;

    auto array_values = nb::cast<nb::list>(argument.attr("ravel")().attr("tolist")());

    // Numpy array can only have elements of the same type.
    // The exception is ndarray of type object. Such ndarray can have elements of different types
    // Type upscaling validation should be managed in scalar function
    if (ndim != 1 || is_object_array(argument) || check_all_values == true) {
      validate_vectorized_argument(array_values, validate_scalar, argument_name);
    } else {
      validate_scalar(array_values[0], argument_name);
    }
    return;
  }

  validate_scalar(argument, argument_name);
}

inline std::string python_type_name(const nb::object& argument) {
  return nb::cast<std::string>(argument.attr("__class__").attr("__name__"));
}

inline void validate_numeric_scalar(const nb::object& argument, const std::string& argument_name) {
  // bool is a subtype for int in python but it should not be treated as corrent value in this case
  if (PyBool_Check(argument.ptr())) {
    throw nb::type_error((argument_name + ": Expected numeric value, got: bool").c_str());
  }

  if (nb::isinstance<nb::int_>(argument) || nb::isinstance<nb::float_>(argument)) {
    return;
  }

  if (is_numpy_scalar(argument)) {
    return;
  }

  throw nb::type_error((argument_name + ": Expected numeric value, got: " + python_type_name(argument)).c_str());
}

// Validates a numeric argument (scalar, list or array). Arrays with an integer
// or floating dtype are accepted without inspecting their elements, since the
// dtype already guarantees numeric values; other dtypes (bool, complex, object,
// string, ...) are checked element by element. Only the type is validated, so
// arguments whose values matter (material, particle, source IDs) must use
// validate_vectorized_argument with their own scalar validator.
inline void validate_numeric_argument(const nb::object& argument, const std::string& argument_name) {
  nb::object array = as_numpy_array_if_ndarray_like(argument);
  if (is_numpy_array(array)) {
    const auto kind = nb::cast<std::string>(array.attr("dtype").attr("kind"));
    if (kind == "i" || kind == "u" || kind == "f") return;
  }
  validate_vectorized_argument(array, validate_numeric_scalar, argument_name, true);
}

#endif
