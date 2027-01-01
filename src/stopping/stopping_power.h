#ifndef STOPPING_POWER_H
#define STOPPING_POWER_H

#include <nanobind/nanobind.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/vector.h>

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <string>

#include "../materials/materials.h"
#include "../particles/particle_arguments.h"
#include "../wrapper/utils.h"

namespace nb = nanobind;

/**
 * Stopping-power data source, matching libamtrack ids for Bethe / PSTAR / ICRU.
 *
 * Default is resolved per value: PSTAR when tabulated data cover the material
 * and energy (IDs 1-9), otherwise the analytical Bethe formula.
 */
enum class StoppingPowerSource { Default = 0, Bethe = 1, PSTAR = 2, ICRU = 3 };

/**
 * @brief Calculate mass stopping power in MeV*cm2/g.
 *
 * Wraps AT_Mass_Stopping_Power_E_MeV_single from libamtrack.
 *
 * Accepts scalar and sequence inputs. By default, sequence inputs are evaluated
 * elementwise; setting cartesian_product enables Cartesian-product evaluation.
 *
 * @param energy_MeV    Total kinetic energy in MeV. It is converted to MeV/u
 *                      internally for the stopping-power models.
 * @param particle      Particle object.
 * @param material      Material ID or Material object.
 * @param source        StoppingPowerSource enum or case-insensitive name
 *                      ("default", "bethe", "pstar", "icru").
 * @param cartesian_product  Whether to compute cartesian product over arguments.
 * @param allow_bethe_fallback  Whether to allow Bethe fallback when tabular data is requested but not available.
 *                      Explicitly requested Bethe is always allowed.
 * @param full_output  Whether to return a tuple of values and resolved source IDs.
 * @return              Mass stopping power in MeV*cm2/g.
 */
nb::object mass_stopping_power(const nb::object& energy_MeV, const nb::object& particle, const nb::object& material,
                               const nb::object& source, bool cartesian_product, bool allow_bethe_fallback,
                               bool full_output);

/**
 * @brief Calculate stopping power in keV/um.
 *
 * Wraps AT_Stopping_Power_E_MeV_single from libamtrack.
 *
 * @param energy_MeV    Total kinetic energy in MeV. It is converted to MeV/u
 *                      internally for the stopping-power models.
 * @param particle      Particle object.
 * @param material      Material ID or Material object.
 * @param source        StoppingPowerSource enum or case-insensitive name
 *                      ("default", "bethe", "pstar", "icru").
 * @param cartesian_product  Whether to compute cartesian product over arguments.
 * @param allow_bethe_fallback  Whether to allow Bethe fallback when tabular data is requested but not available.
 *                      Explicitly requested Bethe is always allowed.
 * @param full_output  Whether to return a tuple of values and resolved source IDs.
 * @return              Stopping power in keV/um.
 */
nb::object stopping_power(const nb::object& energy_MeV, const nb::object& particle, const nb::object& material,
                          const nb::object& source, bool cartesian_product, bool allow_bethe_fallback,
                          bool full_output);

inline long parse_stopping_power_source(const nb::object& source, const std::string& argument_name = "source") {
  if (PyBool_Check(source.ptr())) {
    throw nb::type_error((argument_name + " must be an integer, string, or StoppingPowerSource (not bool)").c_str());
  }

  if (nb::isinstance<nb::int_>(source) || is_numpy_integer_scalar(source)) {
    const auto source_id = try_cast_id(source);
    if (!source_id || *source_id < 0 || *source_id > 3) {
      throw std::invalid_argument(argument_name + ": Invalid stopping power source ID: " + nb::str(source).c_str());
    }
    return *source_id;
  } else if (nb::isinstance<StoppingPowerSource>(source)) {
    return static_cast<long>(nb::cast<StoppingPowerSource>(source));
  } else if (nb::isinstance<std::string>(source)) {
    std::string source_str = nb::cast<std::string>(source);
    std::transform(source_str.begin(), source_str.end(), source_str.begin(),
                   [](unsigned char c) { return std::tolower(c); });

    if (source_str == "default") {
      return static_cast<long>(StoppingPowerSource::Default);
    } else if (source_str == "bethe") {
      return static_cast<long>(StoppingPowerSource::Bethe);
    } else if (source_str == "pstar") {
      return static_cast<long>(StoppingPowerSource::PSTAR);
    } else if (source_str == "icru") {
      return static_cast<long>(StoppingPowerSource::ICRU);
    } else {
      throw std::invalid_argument(argument_name + ": Invalid stopping power source string: " + source_str);
    }
  } else {
    throw nb::type_error(
        (argument_name + ": Invalid stopping power source type. Must be StoppingPowerSource enum, integer, or string.")
            .c_str());
  }
}

// Scalar validator suitable for validate_vectorized_argument: accepts the
// same values as parse_stopping_power_source, reported under argument_name.
inline void validate_stopping_power_source_scalar(const nb::object& source, const std::string& argument_name) {
  // parse_stopping_power_source rejects bools and wrong types itself, so
  // direct callers (dose_from_fluence/fluence_from_dose) get the same errors.
  parse_stopping_power_source(source, argument_name);
}

// Vectorised counterpart of parse_stopping_power_source: lists and NumPy
// arrays are converted elementwise to source IDs (arrays keep their shape for
// Cartesian products; integer-dtype arrays are passed through unchanged);
// scalars become a single ID.
inline nb::object parse_stopping_power_source_argument(const nb::object& source,
                                                       const std::string& argument_name = "source") {
  if (nb::isinstance<nb::list>(source)) {
    const nb::list values = nb::cast<nb::list>(source);
    nb::list parsed_values;
    for (size_t i = 0; i < values.size(); ++i) {
      parsed_values.append(parse_stopping_power_source_argument(values[i], argument_name));
    }
    return parsed_values;
  }

  if (is_numpy_array(source)) {
    if (check_int_dtype(source)) {
      return source;
    }
    return parse_array_elements(source, [&argument_name](const nb::object& value) {
      return parse_stopping_power_source(value, argument_name);
    });
  }

  if (nb::isinstance<nb::ndarray<>>(source)) {
    const nb::object converted_source = as_numpy_array_if_ndarray_like(source);
    if (converted_source.ptr() != source.ptr()) {
      return parse_stopping_power_source_argument(converted_source, argument_name);
    }
  }

  return nb::cast(parse_stopping_power_source(source, argument_name));
}

long select_stopping_power_source(long source, long material_no, long particle_no);

#endif  // STOPPING_POWER_H
