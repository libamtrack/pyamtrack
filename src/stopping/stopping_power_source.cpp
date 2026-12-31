#include "stopping_power.h"

#include "../wrapper/utils.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <string>

extern "C" {
#include "AT_StoppingPower.h"
}


long parse_stopping_power_source(const nb::object& source, const std::string& argument_name) {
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
    throw nb::type_error((argument_name +
                          ": Invalid stopping power source type. Must be StoppingPowerSource enum, integer, or string.")
                             .c_str());
  }
}



void validate_stopping_power_source_scalar(const nb::object& source, const std::string& argument_name) {
  // parse_stopping_power_source rejects bools and wrong types itself, so
  // direct callers (dose_from_fluence/fluence_from_dose) get the same errors.
  parse_stopping_power_source(source, argument_name);
}

nb::object parse_stopping_power_source_argument(const nb::object& source, const std::string& argument_name) {
  if (nb::isinstance<nb::list>(source)) {
    nb::list values = nb::cast<nb::list>(source);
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
    nb::object converted_source = as_numpy_array_if_ndarray_like(source);
    if (converted_source.ptr() != source.ptr()) {
      return parse_stopping_power_source_argument(converted_source, argument_name);
    }
  }

  return nb::cast(parse_stopping_power_source(source, argument_name));
}

long select_stopping_power_source(long source, long material_no, long particle_no) {
  if (source != static_cast<long>(StoppingPowerSource::Default)) {
    return source;
  }

  if (material_no >= Water_Liquid && material_no <= Copper) {
    return static_cast<long>(StoppingPowerSource::PSTAR);
  }

  return static_cast<long>(StoppingPowerSource::Bethe);
}
