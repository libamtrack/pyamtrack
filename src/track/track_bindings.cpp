#include <nanobind/nanobind.h>

#include "track_radial.h"

namespace nb = nanobind;

// Track structure module — clean-slate skeleton.
//
// Only the two functions from the libamtrack porting-status documentation
// are bound, as templates that raise NotImplementedError. The final API
// design (and whether additional convenience functions are added later)
// is intentionally left open; see the TODOs in track_radial.h.

NB_MODULE(track, m) {
  m.doc() = "Functions for calculating track structure and radial dose distributions (skeleton).";

  m.def("track_width", &track_width, nb::arg("energy_MeV"), nb::arg("material") = 1, nb::arg("model") = "tabata",
        nb::arg("cartesian_product") = false,
        R"pbdoc(
          Calculate the maximum delta-electron range (track width) in meters.

          .. note::
             Skeleton template — raises NotImplementedError until the
             track module is designed and implemented from scratch.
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
