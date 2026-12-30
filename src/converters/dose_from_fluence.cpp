#include "dose_from_fluence.h"

#include "../materials/materials.h"
#include "../particles/particle_arguments.h"
#include "../particles/particles.h"
#include "../wrapper/cartesian_product.h"
#include "../wrapper/multi_argument.h"
#include "../wrapper/utils.h"
#include "../stopping/stopping_power.h"
extern "C" {
#include "AT_PhysicsRoutines.h"
}

nb::object dose_from_fluence(nb::object energy_MeV, nb::object particle, nb::object fluence_cm2, nb::object material,
                             nb::object stopping_power_source, bool cartesian_product) {
  validate_vectorized_argument(energy_MeV, validate_numeric_scalar, "energy_MeV", true);
  validate_vectorized_argument(material, validate_material_scalar, "material", true);
  validate_vectorized_argument(particle, validate_particle_scalar, "particle", true);
  validate_vectorized_argument(fluence_cm2, validate_numeric_scalar, "fluence_cm2", true);
  validate_vectorized_argument(stopping_power_source, validate_stopping_power_source_scalar,
                               "stopping_power_source", true);

  std::vector<nb::object> arguments_vector;

  arguments_vector.push_back(energy_MeV);
  arguments_vector.push_back(parse_particle_argument(particle));
  arguments_vector.push_back(fluence_cm2);
  arguments_vector.push_back(parse_material_argument(material));
  arguments_vector.push_back(parse_stopping_power_source_argument(stopping_power_source, "stopping_power_source"));

  auto dose_from_fluence_vector = [](const std::vector<std::variant<double, int>>& vec) -> double {
    if (vec.size() < 5) {
      throw std::invalid_argument("Input vector must have at least five elements.");
    };

    double energy = variant_cast<double>(vec[0]);
    long particle_no = variant_cast<long>(vec[1]);
    double fluence = variant_cast<double>(vec[2]);
    long material_no = variant_cast<long>(vec[3]);
    long source_no = variant_cast<long>(vec[4]);

    if (source_no == static_cast<long>(StoppingPowerSource::Default)) {
      source_no = select_stopping_power_source(source_no, material_no, particle_no);
    }

    if (source_no < static_cast<long>(StoppingPowerSource::Bethe) ||
        source_no > static_cast<long>(StoppingPowerSource::ICRU)) {
      throw std::invalid_argument("Invalid stopping_power_source.");
    }

    if (energy < 0.0) {
      throw std::invalid_argument(
          "energy_MeV must be greater than or equal to 0.");
    }

    if (fluence < 0.0) {
      throw std::invalid_argument(
          "fluence_cm2 must be greater than or equal to 0.");
    }

    return AT_dose_Gy_from_fluence_cm2_single(AT_E_MeV_u_from_E_MeV(energy, particle_no), particle_no, fluence,
                                              material_no, source_no);
  };

  if (cartesian_product) return wrap_cartesian_product_function(dose_from_fluence_vector, arguments_vector);
  return wrap_multiargument_function(dose_from_fluence_vector, arguments_vector);
}
