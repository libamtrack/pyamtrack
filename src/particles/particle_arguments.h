#ifndef PARTICLE_ARGUMENTS_H
#define PARTICLE_ARGUMENTS_H

#include <nanobind/nanobind.h>
#include <nanobind/ndarray.h>

#include <stdexcept>
#include <string>

#include "../wrapper/utils.h"
#include "particle_to_long.h"
#include "particles.h"

namespace nb = nanobind;

/**
 * @brief Validates a particle argument, recursing into lists and NumPy arrays.
 *
 * Stopping-power calculations require an ion (Z and A). Elementary particles
 * such as neutron and electron are rejected. Integer particle numbers are not
 * accepted.
 *
 * @throws std::invalid_argument (ValueError) if an Ion is missing Z/A.
 * @throws nb::type_error if the argument is not an Ion, list, or NumPy array.
 */
inline void validate_particle_scalar(const nb::object& argument, const std::string& argument_name) {
  if (nb::isinstance<Ion>(argument)) {
    particle_to_internal_no(nb::cast<Ion>(argument));
    return;
  }

  if (nb::isinstance<Particle>(argument)) {
    throw nb::type_error(
        (argument_name +
         " must be an Ion (stopping power requires Z and A); "
         "elementary particles are not supported")
            .c_str());
  }

  throw nb::type_error((argument_name + " must be an Ion, list, or NumPy array of Ions").c_str());
}

/**
 * @brief Convert a particle argument to libamtrack particle number(s).
 *
 * Ion objects become the particle identifier expected by the C backend.
 * Lists and NumPy arrays are converted elementwise; arrays keep their shape.
 */
inline nb::object parse_particle_argument(const nb::object& argument) {
  if (nb::isinstance<Ion>(argument)) {
    return nb::cast(particle_to_internal_no(nb::cast<Ion>(argument)));
  }

  if (nb::isinstance<Particle>(argument)) {
    throw nb::type_error(
        "particle must be an Ion (stopping power requires Z and A); "
        "elementary particles are not supported");
  }

  if (PyBool_Check(argument.ptr())) {
    throw nb::type_error("particle must be an Ion, list, or NumPy array of Ions");
  }

  if (nb::isinstance<nb::list>(argument)) {
    nb::list values = nb::cast<nb::list>(argument);
    nb::list parsed_values;
    for (size_t i = 0; i < values.size(); ++i) {
      parsed_values.append(parse_particle_argument(values[i]));
    }
    return parsed_values;
  }

  if (is_numpy_array(argument)) {
    return parse_array_elements(argument, parse_particle_argument);
  }

  if (nb::isinstance<nb::ndarray<>>(argument)) {
    nb::object converted_argument = as_numpy_array_if_ndarray_like(argument);
    if (converted_argument.ptr() != argument.ptr()) {
      return parse_particle_argument(converted_argument);
    }
  }

  throw nb::type_error("particle must be an Ion, list, or NumPy array of Ions");
}

#endif  // PARTICLE_ARGUMENTS_H
