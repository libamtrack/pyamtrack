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

int parse_averaging_scalar(const nb::object& averaging, const std::string& argument_name = "averaging") {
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
    throw std::invalid_argument(argument_name + " must be \"dose\" or \"track\", got: " + averaging_string);
  }

  throw nb::type_error((argument_name + " must be an Averaging enum value or a string").c_str());
}

void validate_averaging_scalar(const nb::object& averaging, const std::string& argument_name) {
  parse_averaging_scalar(averaging, argument_name);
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

  if (is_numpy_array(averaging)) {
    if (check_int_dtype(averaging)) {
      return averaging;
    }
    return parse_averaging_argument(averaging.attr("tolist")());
  }

  if (nb::isinstance<nb::ndarray<>>(averaging)) {
    nb::object converted_averaging = as_numpy_array_if_ndarray_like(averaging);
    if (converted_averaging.ptr() != averaging.ptr()) {
      return parse_averaging_argument(converted_averaging);
    }
  }

  return nb::cast(parse_averaging_scalar(averaging));
}

nb::object let_wilkens(const nb::object& depth_cm, const nb::object& energy_MeV,
                       const nb::object& energy_spread_fraction, const nb::object& material,
                       const nb::object& averaging, bool cartesian_product) {
  validate_vectorized_argument(depth_cm, validate_numeric_scalar, "depth_cm", true);
  validate_vectorized_argument(energy_MeV, validate_numeric_scalar, "energy_MeV", true);
  validate_vectorized_argument(energy_spread_fraction, validate_numeric_scalar, "energy_spread_fraction", true);
  validate_vectorized_argument(material, validate_material_scalar, "material", true);
  validate_vectorized_argument(averaging, validate_averaging_scalar, "averaging", true);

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
