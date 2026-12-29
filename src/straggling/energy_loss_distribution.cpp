#include "energy_loss_distribution.h"

#include <cmath>
#include <stdexcept>

#include "../materials/materials.h"
#include "../particles/particle_arguments.h"
#include "../particles/particle_to_long.h"
#include "../particles/particles.h"
#include "../wrapper/single_argument.h"

extern "C" {
#include "AT_EnergyLoss.h"
}

nb::object energy_loss_distribution(nb::object energy_loss_keV,
                                    double energy_MeV_u,
                                    nb::object particle,
                                    nb::object material,
                                    double slab_thickness_um) {
  if (energy_MeV_u <= 0.0) {
    throw std::invalid_argument("energy_MeV_u must be greater than 0.");
  }

  if (slab_thickness_um <= 0.0) {
    throw std::invalid_argument("slab_thickness_um must be greater than 0.");
  }

  validate_particle_argument(particle);
  validate_material_argument(material);

  if (!nb::isinstance<Ion>(particle)) {
    throw nb::type_error("particle must be a single Ion.");
  }

  if (nb::isinstance<nb::list>(material) || nb::isinstance<nb::ndarray<>>(material)) {
    throw nb::type_error("material must be a single material ID or Material object.");
  }

  const long particle_no = particle_to_internal_no(nb::cast<Ion>(particle));
  const long material_no = nb::cast<long>(parse_material_argument(material));

  auto distribution_for_energy_loss = [=](double loss_keV) -> double {
    if (!std::isfinite(loss_keV) || loss_keV < 0.0) {
      throw std::invalid_argument("energy_loss_keV values must be finite and non-negative.");
    }

    double density = 0.0;
    AT_energy_loss_distribution(1,
                                &loss_keV,
                                energy_MeV_u,
                                particle_no,
                                material_no,
                                slab_thickness_um,
                                &density);

    if (!std::isfinite(density)) {
      throw std::runtime_error("libamtrack returned a non-finite energy-loss density.");
    }

    return density;
  };

  return wrap_function(distribution_for_energy_loss, energy_loss_keV);
}