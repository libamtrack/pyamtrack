#include <nanobind/nanobind.h>

#include "energy_loss_distribution.h"

namespace nb = nanobind;

NB_MODULE(straggling, m) {
  m.doc() = "Functions for energy-loss straggling calculations.";

  m.def(
      "energy_loss_distribution",
      &energy_loss_distribution,
      nb::arg("energy_loss_keV"),
      nb::arg("energy_MeV_u"),
      nb::arg("particle"),
      nb::arg("material") = 1,
      nb::arg("slab_thickness_um"),
      R"pbdoc(
      Calculate the probability density of energy loss in a material.

      Parameters
      ----------
      energy_loss_keV : float, int, list, or numpy.ndarray
          Energy loss value(s) in keV.
      energy_MeV_u : float
          Particle kinetic energy per nucleon in MeV/u. Must be greater than 0.
      particle : Ion
          Incident ion.
      material : int or Material, optional
          Material ID or Material object. Defaults to 1 (liquid water).
      slab_thickness_um : float
          Material thickness in micrometers. Must be greater than 0.

      Returns
      -------
      float, list, or numpy.ndarray
          Energy-loss probability density value(s), in 1/keV. The output shape
          follows energy_loss_keV.

      Notes
      -----
      libamtrack selects the Landau, Vavilov, or Gaussian model based on its
      kappa parameter.
      )pbdoc");
}