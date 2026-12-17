#include <nanobind/nanobind.h>

#include <list>
#include <string>

#include "track_radial.h"

namespace nb = nanobind;

namespace {

using TrackWidthFunction = nb::object (*)(const nb::object&, const nb::object&, const nb::object&, bool);

const char* TRACK_WIDTH_COMMON_PARAMETERS = R"pbdoc(
          Parameters
          ----------
          energy_MeV : float or array_like
              Kinetic energy per nucleon of the ion in MeV/u. Must be
              non-negative and finite.
          material : int, Material, list[int | Material], or numpy int array
              The material ID or Material object. Default: 1 (liquid water).
          cartesian_product : bool, optional
              If True, compute all combinations of iterable/array arguments.
              If False, compute elementwise. Default: False.

          Returns
          -------
          float or numpy.ndarray
              The maximum track width in meters.
)pbdoc";

const char* TRACK_WIDTH_MODEL_PARAMETER = R"pbdoc(
          model : str, int, ElectronRangeModel, list, or numpy int array
              The electron range model. Available models:
              "butts_katz" (id=2), "waligorski" (id=3), "geiss" (id=4),
              "scholz" (id=5), "edmund" (id=6), "tabata" (id=7), and
              "scholz_new" (id=8).
)pbdoc";

const char* TRACK_WIDTH_KATZ_MODEL_PARAMETER = R"pbdoc(
          model : str, int, ElectronRangeModel, list, or numpy int array
              The electron range model. Required (no default). Only the
              Katz-compatible models "butts_katz" (id=2), "waligorski"
              (id=3), and "edmund" (id=6) are accepted; any other model,
              including a single incompatible element of a list or array,
              raises ValueError.
)pbdoc";

void def_track_width_target(nb::module_& m, const char* name, TrackWidthFunction function, const char* summary) {
  // The composed docstrings must outlive the module definition.
  static std::list<std::string> docstrings;
  docstrings.push_back(std::string(summary) +
                       R"pbdoc(
              The track width does not depend on the target, so this
              function returns the same values as the other per-target
              track-width functions and as track.track_width for the same
              energy, material, and model.
)pbdoc" + TRACK_WIDTH_COMMON_PARAMETERS +
                       TRACK_WIDTH_KATZ_MODEL_PARAMETER);

  m.def(name, function, nb::arg("energy_MeV"), nb::arg("material") = 1, nb::arg("model"),
        nb::arg("cartesian_product") = false, docstrings.back().c_str());
}

}  // namespace

// TODO: The radial-dose functions (point_target, site_target,
// extended_target, katz_point, geiss, katz_site, cucinotta_point,
// katz_extended_target, cucinotta_extended_target) are temporarily not bound
// while the track-width functions are implemented. Re-add their bindings
// (see git history) when their implementation lands.

NB_MODULE(track, m) {
  m.doc() = "Functions for calculating track structure and radial dose distributions.";

  m.def("track_width", &track_width, nb::arg("energy_MeV"), nb::arg("material") = 1, nb::arg("model") = "tabata",
        nb::arg("cartesian_product") = false,
        R"pbdoc(
          Calculate the maximum delta-electron range (track width) in meters.

          Parameters
          ----------
          energy_MeV : float or array_like
              Kinetic energy per nucleon of the ion in MeV/u.
          material : int, Material, list[int | Material], or numpy int array
              The material ID or Material object. Default: 1 (liquid water).
          model : str, int, or ElectronRangeModel, optional
              The electron range model. Default: "tabata".
          cartesian_product : bool, optional
              If True, compute all combinations of iterable/array arguments.
              If False, compute elementwise. Default: False.

          Returns
          -------
          float or numpy.ndarray
              The maximum track width in meters.
      )pbdoc");

  def_track_width_target(m, "point_track_width", &point_track_width,
                         R"pbdoc(
          Calculate the maximum delta-electron range (track width) in meters
          for the point target.
)pbdoc");

  def_track_width_target(m, "site_track_width", &site_track_width,
                         R"pbdoc(
          Calculate the maximum delta-electron range (track width) in meters
          for the site target.
)pbdoc");

  def_track_width_target(m, "extended_track_width", &extended_track_width,
                         R"pbdoc(
          Calculate the maximum delta-electron range (track width) in meters
          for the extended target.
)pbdoc");
}
