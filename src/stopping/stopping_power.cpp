#include "stopping_power.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

#include "../wrapper/cartesian_product.h"
#include "../wrapper/multi_argument.h"
#include "../wrapper/utils.h"

extern "C" {
#include "AT_StoppingPower.h"
#include "AT_StoppingPowerDataICRU.h"
#include "AT_StoppingPowerDataPSTAR.h"

extern AT_stopping_power_ICRU_table_struct AT_stopping_power_ICRU_table[2];
extern PSTAR_data_struct PSTAR_data;
}

using StoppingPowerFunction = double (*)(const long, const double, const long, const long);

namespace {

bool validate_stopping_power_source_scalar(const nb::object& source) {
  if (PyBool_Check(source.ptr())) {
    throw nb::type_error("source must be an integer, string, or StoppingPowerSource (not bool)");
  }

  parse_stopping_power_source(source);
  return true;
}

nb::object parse_stopping_power_source_argument(const nb::object& source) {
  if (nb::isinstance<nb::list>(source)) {
    nb::list values = nb::cast<nb::list>(source);
    nb::list parsed_values;
    for (size_t i = 0; i < values.size(); ++i) {
      parsed_values.append(parse_stopping_power_source_argument(values[i]));
    }
    return parsed_values;
  }

  if (nb::isinstance<nb::ndarray<>>(source)) {
    if (check_int_dtype(source)) {
      return source;
    }
    return parse_stopping_power_source_argument(source.attr("tolist")());
  }

  return nb::cast(parse_stopping_power_source(source));
}

struct StoppingPowerEnergyBounds {
  double minimum;
  double maximum;
};

const char* stopping_power_source_name(long source) {
  switch (source) {
    case static_cast<long>(StoppingPowerSource::Bethe):
      return "Bethe";
    case static_cast<long>(StoppingPowerSource::PSTAR):
      return "PSTAR";
    case static_cast<long>(StoppingPowerSource::ICRU):
      return "ICRU";
    default:
      return "unknown";
  }
}

std::optional<StoppingPowerEnergyBounds> get_stopping_power_energy_bounds(long source, long material_no,
                                                                          long particle_no) {
  switch (source) {
    case static_cast<long>(StoppingPowerSource::Bethe):
      return std::nullopt;

    case static_cast<long>(StoppingPowerSource::PSTAR): {
      if (material_no < 0 || material_no >= N_PSTAR_MATERIALS ||
          PSTAR_data.stopping_power_source_data[material_no] == nullptr) {
        throw std::invalid_argument("PSTAR data is not available for material ID " + std::to_string(material_no));
      }
      const auto* table = PSTAR_data.stopping_power_source_data[material_no];
      return StoppingPowerEnergyBounds{table->energy_and_stopping_power[0][0],
                                       table->energy_and_stopping_power[N_PSTAR_DATAPOINTS - 1][0]};
    }

    case static_cast<long>(StoppingPowerSource::ICRU): {
      if (material_no != Water_Liquid && material_no != Aluminum_Oxide) {
        throw std::invalid_argument("ICRU data is not available for material ID " + std::to_string(material_no));
      }

      const auto& table = AT_stopping_power_ICRU_table[material_no - 1];
      const long atomic_number = AT_Z_from_particle_no_single(particle_no);
      if (atomic_number > 18) {
        throw std::invalid_argument("ICRU data is not available for particles with atomic number above 18");
      }

      double maximum = table.energy_and_stopping_power[0][table.number_of_data_points - 1];
      if (atomic_number == 2) {
        maximum = 250.0;
      }
      return StoppingPowerEnergyBounds{table.energy_and_stopping_power[0][0], maximum};
    }

    default:
      throw std::invalid_argument("Invalid resolved stopping power source ID: " + std::to_string(source));
  }
}

void validate_stopping_power_energy(double energy_MeV, long source, long material_no, long particle_no) {
  const auto bounds = get_stopping_power_energy_bounds(source, material_no, particle_no);
  if (!bounds.has_value()) {
    return;
  }

  const double energy_MeV_u = AT_E_MeV_u_from_E_MeV(energy_MeV, particle_no);
  if (energy_MeV_u < bounds->minimum || energy_MeV_u > bounds->maximum) {
    throw std::invalid_argument("energy_MeV=" + std::to_string(energy_MeV) +
                                " (energy_MeV_u=" + std::to_string(energy_MeV_u) + ") is outside the " +
                                stopping_power_source_name(source) + " range [" + std::to_string(bounds->minimum) +
                                ", " + std::to_string(bounds->maximum) + "] MeV/u");
  }
}

long resolve_stopping_power_source(long requested_source, double energy_MeV_u, long material_no, long particle_no) {
  const long selected_source = select_stopping_power_source(requested_source, material_no, particle_no);
  if (requested_source == static_cast<long>(StoppingPowerSource::Default) &&
      selected_source == static_cast<long>(StoppingPowerSource::PSTAR)) {
    const auto bounds = get_stopping_power_energy_bounds(selected_source, material_no, particle_no);
    if (bounds.has_value() && (energy_MeV_u < bounds->minimum || energy_MeV_u > bounds->maximum)) {
      return static_cast<long>(StoppingPowerSource::Bethe);
    }
  }
  return selected_source;
}

nb::object make_source_metadata(const nb::object& values, const std::vector<long>& source_ids) {
  if (!nb::isinstance<nb::ndarray<>>(values)) {
    if (source_ids.size() != 1) {
      throw std::runtime_error("Internal error: scalar stopping-power result has unexpected metadata size.");
    }
    return nb::cast(source_ids.front());
  }

  auto values_array = nb::cast<nb::ndarray<>>(values);
  if (values_array.size() != source_ids.size()) {
    throw std::runtime_error("Internal error: stopping-power metadata size does not match the result.");
  }

  auto* metadata = new long[source_ids.size()];
  std::copy(source_ids.begin(), source_ids.end(), metadata);
  nb::capsule owner(metadata, [](void* pointer) noexcept { delete[] static_cast<long*>(pointer); });

  std::vector<size_t> shape;
  shape.reserve(values_array.ndim());
  for (size_t i = 0; i < values_array.ndim(); ++i) {
    shape.push_back(values_array.shape(i));
  }

  return nb::ndarray<long, nb::numpy>(metadata, shape.size(), shape.data(), owner).cast();
}

nb::object make_full_output_result(const nb::object& values, const nb::object& source_metadata) {
  nb::object named_tuple_factory = nb::module_::import_("collections").attr("namedtuple");
  nb::object result_type = named_tuple_factory("StoppingPowerResult", nb::make_tuple("value", "source_id"));
  return result_type(values, source_metadata);
}

// shared code between mass_stopping_power and stopping_power to avoid duplication
double stopping_power_scalar(bool allow_bethe_fallback, bool full_output,
                             StoppingPowerFunction stopping_power_function, std::vector<long>& resolved_sources,
                             const std::vector<std::variant<double, int>>& values) {
  if (values.size() < 4) {
    throw std::invalid_argument("Stopping-power input must contain energy, particle, material, and source.");
  }

  double energy_MeV = variant_cast<double>(values[0]);
  long particle_no = variant_cast<long>(values[1]);
  long material_no = variant_cast<long>(values[2]);
  long source = variant_cast<long>(values[3]);

  if (!std::isfinite(energy_MeV) || energy_MeV <= 0.0) {
    throw std::invalid_argument("energy_MeV must be > 0 and finite");
  }

  const double energy_MeV_u = AT_E_MeV_u_from_E_MeV(energy_MeV, particle_no);
  source = resolve_stopping_power_source(source, energy_MeV_u, material_no, particle_no);
  if (source == static_cast<long>(StoppingPowerSource::Bethe) && !allow_bethe_fallback) {
    throw std::invalid_argument("Bethe fallback is not allowed, but the selected source has no tabular data for the material and energy");
  }
  auto energy_scalar_validator = [&source, &material_no, &particle_no](const nb::object& value) -> bool {
    if (!validate_numeric_scalar(value)) {
      return false;
    }
    validate_stopping_power_energy(nb::cast<double>(value), source, material_no, particle_no);
    return true;
  };
  if (!validate_vectorized_argument(nb::cast(energy_MeV), energy_scalar_validator)) {
    throw nb::type_error("energy_MeV must be a number");
  }

  double result = stopping_power_function(source, energy_MeV, particle_no, material_no);
  
  if (!std::isfinite(result) || result < 0.0) {
    bool can_fallback_to_bethe = allow_bethe_fallback && source != static_cast<long>(StoppingPowerSource::Bethe);
    
    if(!can_fallback_to_bethe) {
      throw std::invalid_argument("Stopping-power calculation failed for the selected source and material");
    }
    
    source = static_cast<long>(StoppingPowerSource::Bethe);
    double fallback_result = stopping_power_function(source, energy_MeV, particle_no, material_no);
    
    if (!std::isfinite(fallback_result) || fallback_result < 0.0) {
      throw std::invalid_argument("Stopping-power calculation failed for the selected source and material");
    }
    result = fallback_result;
  }
  if (full_output) {
    resolved_sources.push_back(source);
  }
  return result;
}

// wrapper function to evaluate stopping power using the provided stopping_power_function
// shared code between mass_stopping_power and stopping_power to avoid duplication
nb::object evaluate_stopping_power(const nb::object& energy_MeV, const nb::object& particle,
                                   const nb::object& material, const nb::object& source, bool cartesian_product,
                                   bool allow_bethe_fallback, bool full_output,
                                   StoppingPowerFunction stopping_power_function) {
  if (!validate_vectorized_argument(energy_MeV, validate_numeric_scalar, true)) {
    throw nb::type_error("energy_MeV must be a number, list, or NumPy array of numbers");
  }
  if (!validate_vectorized_argument(particle, validate_particle_scalar, true)) {
    throw nb::type_error("particle must be an Ion, list, or NumPy array of Ions");
  }
  if (!validate_vectorized_argument(material, validate_material_scalar, true)) {
    throw nb::type_error("material must be an int, a Material, or a list / NumPy array of either");
  }
  if (!validate_vectorized_argument(source, validate_stopping_power_source_scalar, true)) {
    throw nb::type_error("source must be an integer, string, or StoppingPowerSource, or a sequence of them");
  }

  std::vector<long> resolved_sources;

  std::vector<nb::object> arguments_vector;
  arguments_vector.push_back(energy_MeV);
  arguments_vector.push_back(parse_particle_argument(particle));
  arguments_vector.push_back(parse_material_argument(material));
  arguments_vector.push_back(parse_stopping_power_source_argument(source));

  MultiargumentFunc scalar_function =
      std::bind(stopping_power_scalar, allow_bethe_fallback, full_output, stopping_power_function,
                std::ref(resolved_sources), std::placeholders::_1);

  nb::object values;
  if (cartesian_product) {
    values = wrap_cartesian_product_function(scalar_function, arguments_vector);
  } else {
    values = wrap_multiargument_function(scalar_function, arguments_vector);
  }

  if (!full_output) {
    return values;
  }
  return make_full_output_result(values, make_source_metadata(values, resolved_sources));
}

}  // namespace

nb::object mass_stopping_power(const nb::object& energy_MeV, const nb::object& particle, const nb::object& material,
                               const nb::object& source, bool cartesian_product, bool allow_bethe_fallback,
                               bool full_output) {
  return evaluate_stopping_power(energy_MeV, particle, material, source, cartesian_product, allow_bethe_fallback,
                                 full_output, AT_Mass_Stopping_Power_E_MeV_single);
}

nb::object stopping_power(const nb::object& energy_MeV, const nb::object& particle, const nb::object& material,
                          const nb::object& source, bool cartesian_product, bool allow_bethe_fallback,
                          bool full_output) {
  return evaluate_stopping_power(energy_MeV, particle, material, source, cartesian_product, allow_bethe_fallback,
                                 full_output, AT_Stopping_Power_E_MeV_single);
}

long parse_stopping_power_source(const nb::object& source) {
  if (nb::isinstance<long>(source)) {
    long source_id = nb::cast<long>(source);
    if (source_id < 0 || source_id > 3) {
      throw std::invalid_argument("Invalid stopping power source ID: " + std::to_string(source_id));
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
      throw std::invalid_argument("Invalid stopping power source string: " + source_str);
    }
  } else {
    throw std::invalid_argument("Invalid stopping power source type. Must be StoppingPowerSource enum or string.");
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
