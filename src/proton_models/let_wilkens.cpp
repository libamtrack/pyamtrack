#include "let_wilkens.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <string>
#include <vector>

#include "../wrapper/cartesian_product.h"
#include "../wrapper/multi_argument.h"
#include "../wrapper/utils.h"

extern "C" {
#include "AT_ProtonAnalyticalModels.h"
}

int parse_averaging_scalar(const nb::object& averaging) {
  if (nb::isinstance<Averaging>(averaging)) {
    return static_cast<int>(nb::cast<Averaging>(averaging));
  }

  if (nb::isinstance<nb::str>(averaging)) {
    std::string averaging_string = nb::cast<std::string>(averaging);
    std::transform(averaging_string.begin(), averaging_string.end(), averaging_string.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (averaging_string == "dose") {
      return static_cast<int>(Averaging::Dose);
    }
    if (averaging_string == "track") {
      return static_cast<int>(Averaging::Track);
    }
    throw std::invalid_argument("averaging must be \"dose\" or \"track\", got: " + averaging_string);
  }

  throw nb::type_error("averaging must be an Averaging enum value or a string");
}

bool validate_averaging_scalar(const nb::object& averaging) {
  parse_averaging_scalar(averaging);
  return true;
}

nb::object parse_averaging_argument(const nb::object& averaging) {
  if (nb::isinstance<nb::list>(averaging)) {
    nb::list values = nb::cast<nb::list>(averaging);
    nb::list parsed_values;
    for (size_t i = 0; i < values.size(); ++i) {
      parsed_values.append(parse_averaging_argument(values[i]));
    }
    return parsed_values;
  }

  if (nb::isinstance<nb::ndarray<>>(averaging)) {
    if (check_int_dtype(averaging)) {
      return averaging;
    }
    return parse_averaging_argument(averaging.attr("tolist")());
  }

  return nb::cast(parse_averaging_scalar(averaging));
}

nb::object let_wilkens(const nb::object& depth_cm, const nb::object& energy_MeV,
                       const nb::object& energy_spread_fraction, const nb::object& material,
                       const nb::object& averaging, bool cartesian_product) {
  if (!validate_vectorized_argument(depth_cm, validate_numeric_scalar, true) ||
      !validate_vectorized_argument(energy_MeV, validate_numeric_scalar, true) ||
      !validate_vectorized_argument(energy_spread_fraction, validate_numeric_scalar, true)) {
    throw nb::type_error("numeric arguments must be numbers, lists, or NumPy arrays of numbers");
  }
  if (!validate_vectorized_argument(material, validate_material_scalar, true)) {
    throw nb::type_error("material must be an int, a Material, or a list / NumPy array of either");
  }
  if (!validate_vectorized_argument(averaging, validate_averaging_scalar, true)) {
    throw nb::type_error("averaging must be an Averaging enum value, string, or sequence of them");
  }

  std::vector<nb::object> arguments_vector;
  arguments_vector.push_back(depth_cm);
  arguments_vector.push_back(energy_MeV);
  arguments_vector.push_back(energy_spread_fraction);
  arguments_vector.push_back(parse_material_argument(material));
  arguments_vector.push_back(parse_averaging_argument(averaging));

  auto let_wilkens_vector = [](const std::vector<std::variant<double, int>>& vec) -> double {
    if (vec.size() < 5) {
      throw std::invalid_argument("Input vector must have at least five elements.");
    }

    double depth = variant_cast<double>(vec[0]);
    double E = variant_cast<double>(vec[1]);
    double spread_frac = variant_cast<double>(vec[2]);
    int mat_id = variant_cast<int>(vec[3]);
    int averaging_id = variant_cast<int>(vec[4]);
    bool dose_averaged = averaging_id == static_cast<int>(Averaging::Dose);

    if (depth < 0.0)
      throw std::invalid_argument("depth_cm must be >= 0. Negative depth has no physical meaning: got " +
                                  std::to_string(depth));
    if (E < 0.1 || E > 10000.0)
      throw std::invalid_argument("energy_MeV must be in range [0.1, 10000.0], got: " + std::to_string(E));
    if (spread_frac <= 0.0 || spread_frac >= 1.0)
      throw std::invalid_argument("energy_spread_fraction must be in range (0, 1), got: " +
                                  std::to_string(spread_frac));

    const double energy_spread_MeV = spread_frac * E;

    return dose_averaged ? AT_LET_d_Wilkens_keV_um_single(depth, E, energy_spread_MeV, static_cast<long>(mat_id))
                         : AT_LET_t_Wilkens_keV_um_single(depth, E, energy_spread_MeV, static_cast<long>(mat_id));
  };

  if (cartesian_product) return wrap_cartesian_product_function(let_wilkens_vector, arguments_vector);
  return wrap_multiargument_function(let_wilkens_vector, arguments_vector);
}
