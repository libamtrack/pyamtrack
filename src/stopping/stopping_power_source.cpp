#include "stopping_power.h"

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

  if (nb::isinstance<long>(source) || is_numpy_integer_scalar(source)) {
    long source_id = nb::cast<long>(source);
    if (source_id < 0 || source_id > 3) {
      throw std::invalid_argument(argument_name + ": Invalid stopping power source ID: " + std::to_string(source_id));
    }
    return source_id;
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



long select_stopping_power_source(long source, long material_no, long particle_no) {
  if (source != static_cast<long>(StoppingPowerSource::Default)) {
    return source;
  }

  if (material_no >= Water_Liquid && material_no <= Copper) {
    return static_cast<long>(StoppingPowerSource::PSTAR);
  }

  return static_cast<long>(StoppingPowerSource::Bethe);
}
