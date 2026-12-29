#include "angle_distribution.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <string>
#include <unordered_map>

#include "../materials/materials.h"
#include "../particles/particle_arguments.h"
#include "../particles/particles.h"
#include "../wrapper/single_argument.h"

extern "C" {
#include "AT_DataMaterial.h"
#include "AT_MultipleCoulombScattering.h"
}

namespace {

std::string element_acronym_from_material(long material_no) {
  char material_name[256] = {};
  AT_material_name_from_number(material_no, material_name);

  static const std::unordered_map<std::string, std::string> elemental_materials = {
      {"Aluminum", "Al"},
      {"Silicon", "Si"},
      {"Copper", "Cu"},
      {"Tungsten", "W"},
      {"Lead", "Pb"},
  };

  const auto element = elemental_materials.find(material_name);
  if (element == elemental_materials.end()) {
    throw std::invalid_argument(
        "scattering.angle_distribution supports only elemental materials "
        "in the libamtrack material table (Aluminum, Silicon, Copper, "
        "Tungsten, Lead).");
  }

  return element->second;
}

}  // namespace

nb::object angle_distribution(nb::object theta_rad,
                              double energy_MeV_u,
                              nb::object particle,
                              nb::object material,
                              double target_thickness_cm) {
  if (!std::isfinite(energy_MeV_u) || energy_MeV_u <= 0.0) {
    throw std::invalid_argument("energy_MeV_u must be finite and greater than 0.");
  }

  if (!std::isfinite(target_thickness_cm) || target_thickness_cm <= 0.0) {
    throw std::invalid_argument("target_thickness_cm must be finite and greater than 0.");
  }

  validate_particle_argument(particle);
  validate_material_argument(material);

  if (!nb::isinstance<Ion>(particle)) {
    throw nb::type_error("particle must be a single Ion.");
  }

  if (nb::isinstance<nb::list>(material) || nb::isinstance<nb::ndarray<>>(material)) {
    throw nb::type_error("material must be a single material ID or Material object.");
  }

  const Ion ion = nb::cast<Ion>(particle);
  const int particle_charge_e = static_cast<int>(ion.Z);
  const long material_no = nb::cast<long>(parse_material_argument(material));
  const std::string element = element_acronym_from_material(material_no);

  char element_acronym[PARTICLE_NAME_NCHAR] = {};
  std::strncpy(element_acronym, element.c_str(), sizeof(element_acronym) - 1);

  const double effective_collisions =
      AT_effective_collision_number_single(energy_MeV_u,
                                           particle_charge_e,
                                           target_thickness_cm,
                                           element_acronym);

  if (!std::isfinite(effective_collisions) || effective_collisions <= 0.0) {
    throw std::invalid_argument(
        "Moliere scattering cannot be applied: the target is too thin "
        "for the number of collisions required by the model.");
  }

  auto distribution_for_angle = [=](double theta) -> double {
    if (!std::isfinite(theta)) {
      throw std::invalid_argument("theta_rad values must be finite.");
    }

    const double density = AT_scattering_angle_distribution_single(
        energy_MeV_u,
        particle_charge_e,
        target_thickness_cm,
        element_acronym,
        theta);

    if (!std::isfinite(density)) {
      throw std::runtime_error("libamtrack returned a non-finite scattering density.");
    }

    return density;
  };

  return wrap_function(distribution_for_angle, theta_rad);
}