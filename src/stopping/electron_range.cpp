#include "electron_range.h"

#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "../wrapper/cartesian_product.h"
#include "../wrapper/multi_argument.h"
#include "../wrapper/utils.h"

extern "C" {
#include "AT_ElectronRange.h"  // Contains AT_max_electron_range_m definition
}
std::vector<std::string> get_models() {
  std::vector<std::string> names;
  for (const auto& [name, model] : ELECTRON_RANGE_MODELS) {
    names.push_back(name);
  }
  return names;
}

nb::object electron_range(const nb::object& energy_MeV, const nb::object& material, const nb::object& model,
                          const bool cartesian_product) {
  validate_vectorized_argument(energy_MeV, validate_numeric_scalar, "energy_MeV", true);
  validate_vectorized_argument(material, validate_material_scalar, "material", true);
  validate_model_argument(model, "model");

  std::vector<nb::object> arguments_vector;
  arguments_vector.push_back(energy_MeV);
  arguments_vector.push_back(parse_material_argument(material));
  arguments_vector.push_back(parse_model_argument(model));

  auto electron_range_vector = [](const std::vector<std::variant<double, int>>& vec) -> double {
    if (vec.size() < 3) {
      throw std::invalid_argument("Input vector must have at least three elements.");
    }
    double energy = variant_cast<double>(vec[0]);
    int mat_id = variant_cast<int>(vec[1]);
    int model_id = variant_cast<int>(vec[2]);

    if (!std::isfinite(energy) || energy < 0.0) {
      throw std::invalid_argument("energy_MeV must be non-negative and finite");
    }

    return AT_max_electron_range_m(energy, mat_id, model_id);
  };

  if (cartesian_product) return wrap_cartesian_product_function(electron_range_vector, arguments_vector);
  return wrap_multiargument_function(electron_range_vector, arguments_vector);
}
