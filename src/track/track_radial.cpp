#include "track_radial.h"

#include <cmath>
#include <stdexcept>
#include <vector>

#include "../materials/materials.h"
#include "../stopping/electron_range.h"
#include "../wrapper/cartesian_product.h"
#include "../wrapper/multi_argument.h"
#include "../wrapper/utils.h"

extern "C" {
#include "AT_ElectronRange.h"  // AT_max_electron_range_m
}

// The electron-range model validate/parse helpers are shared with the
// stopping module (electron_range.h, header-inline in the stopping module). radial_dose() is defined in
// radial_dose.cpp, together with the per-model radial dose functions and
// their shared implementation.

nb::object track_width(const nb::object& energy_MeV, const nb::object& material, const nb::object& model,
                       bool cartesian_product) {
  validate_vectorized_argument(energy_MeV, validate_numeric_scalar, "energy_MeV", true);
  validate_vectorized_argument(material, validate_material_scalar, "material", true);
  validate_model_argument(model, "model");

  std::vector<nb::object> arguments_vector;
  arguments_vector.push_back(energy_MeV);
  arguments_vector.push_back(parse_material_argument(material));
  arguments_vector.push_back(parse_model_argument(model, "model"));

  auto track_width_vector = [](const std::vector<std::variant<double, int>>& vec) -> double {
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

  if (cartesian_product) return wrap_cartesian_product_function(track_width_vector, arguments_vector);
  return wrap_multiargument_function(track_width_vector, arguments_vector);
}
