#include <nanobind/nanobind.h>

#include "angle_distribution.h"

namespace nb = nanobind;

NB_MODULE(scattering, m) {
  m.doc() = "Functions for particle scattering calculations.";

  m.def(
      "angle_distribution",
      &angle_distribution,
      nb::arg("theta_rad"),
      nb::arg("energy_MeV_u"),
      nb::arg("particle"),
      nb::arg("material"),
      nb::arg("target_thickness_cm"),
      R"pbdoc(
      Calculate the particle scattering angle distribution using Moliere theory.

      Parameters
      ----------
      theta_rad : float, int, list, or numpy.ndarray
          Polar scattering angle value(s) in radians.
      energy_MeV_u : float
          Particle kinetic energy per nucleon in MeV/u. Must be greater than 0.
      particle : Ion
          Incident ion. Its atomic number is used as the particle charge.
      material : int or Material
          Elemental material ID or Material object. The current implementation
          supports Aluminum, Silicon, Copper, Tungsten, and Lead.
      target_thickness_cm : float
          Target thickness in centimeters. Must be greater than 0.

      Returns
      -------
      float, list, or numpy.ndarray
          Scattering distribution value(s). The output shape follows theta_rad.

      Raises
      ------
      ValueError
          If the material is not one of the supported elements or the target
          is too thin for the Moliere model.
      )pbdoc");
}