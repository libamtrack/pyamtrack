#include <nanobind/nanobind.h>

#include "track_radial.h"

namespace nb = nanobind;

// Track structure module — the two functions from the libamtrack
// porting-status documentation ("Track Structure Models") are bound here.
// track_width is implemented; radial_dose is still a skeleton template
// that raises NotImplementedError (see the TODOs in track_radial.h).

NB_MODULE(track, m) {
  m.doc() = "Functions for calculating track structure and radial dose distributions.";

  m.def("track_width", &track_width, nb::arg("energy_MeV"), nb::arg("material") = 1, nb::arg("model") = "tabata",
        nb::arg("cartesian_product") = false,
        R"pbdoc(
          Calculate the maximum delta-electron range (track width) in meters.

          This is the same quantity as pyamtrack.stopping.electron_range,
          exposed here per the Track Structure Models section of the
          libamtrack porting-status documentation.

          Parameters
          ----------
          energy_MeV : float or array_like
              Kinetic energy per nucleon in MeV/u. Can be a single value, a
              Python list, or a NumPy array. Must be non-negative and finite.
          material : int, Material, list[int | Material] or numpy array with int as dtype, optional
              Either a material ID as integer or a Material object. Boolean values are not accepted.
              Defaults to 1 (liquid water).
          model : str, int, ElectronRangeModel, list[int | str | ElectronRangeModel] or numpy array with int as dtype, optional
              The electron range model to use. Can be specified as a string name, model ID,
              or ElectronRangeModel enum. Defaults to "tabata" (id=7). See
              pyamtrack.stopping.electron_range for the available models.
          cartesian_product : bool
              Indicates whether to compute cartesian product over passed arguments.

          Returns
          -------
          float or numpy.ndarray
              The track width(s) in meters. Returns a float when all inputs are scalar
              and a NumPy array when any input is a list or array, including when computing a
              cartesian product.

          Raises
          ------
          TypeError
              If material argument is neither an integer, Material, supported list, or integer NumPy array, is a bool,
              or if model argument is neither a string, integer, ElectronRangeModel,
              list, or integer NumPy array.
          ValueError
              If the input energy is negative or non-finite, or the model/material ID is invalid.
      )pbdoc");

  m.def("radial_dose", &radial_dose, nb::arg("radius_m"), nb::arg("energy_MeV_u"), nb::arg("particle"),
        nb::arg("material") = 1, nb::arg("model") = "katz", nb::arg("target") = "point",
        nb::arg("rdd_parameters") = nb::none(), nb::arg("electron_range_model") = nb::none(),
        nb::arg("source") = "default", nb::arg("cartesian_product") = false, nb::arg("allow_bethe_fallback") = false,
        R"pbdoc(
          Calculate the radial dose distribution D(r) in Gy for a single ion.

          .. note::
             Skeleton template — raises NotImplementedError until the
             track module is designed and implemented from scratch.
      )pbdoc");
}
