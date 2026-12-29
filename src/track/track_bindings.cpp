#include <nanobind/nanobind.h>

#include <list>
#include <string>

#include "radial_dose.h"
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

using RadialDoseFunction = nb::object (*)(const nb::object&, const nb::object&, const nb::object&, const nb::object&,
                                          const nb::object&, const nb::object&, const nb::object&, bool, bool);

using TargetDoseFunction = nb::object (*)(const nb::object&, const nb::object&, const nb::object&, const nb::object&,
                                          const nb::object&, const nb::object&, const nb::object&, const nb::object&,
                                          bool, bool, bool);

const char* RADIAL_DOSE_COMMON_PARAMETERS = R"pbdoc(
          radius_m : float, list, or 1-D numpy array
              Radial distance(s) from the ion path in meters. A scalar
              drops the radius axis from the result; a sequence appends it
              as the last axis. Values must be finite and non-negative.
          energy_MeV_u : float, list, or 1-D numpy array
              Kinetic energy per nucleon in MeV/u. Must be positive,
              finite, and < 1e6.
          particle : Ion, list[Ion], or numpy object array of Ion
              The ion (for example pyamtrack.particles.proton). Elementary
              particles and integer codes are rejected.
          material : int, Material, list, or numpy int array, optional
              The material ID or Material object. Default: 1 (liquid water).
)pbdoc";

const char* RADIAL_DOSE_TAIL_PARAMETERS = R"pbdoc(
          source : str or int, optional
              Stopping-power data source ("default", "bethe", "pstar", or
              "icru"; IDs 0-3). Default: "default" (PSTAR when tabulated
              data cover the configuration, Bethe otherwise).
          cartesian_product : bool, optional
              If True, combine all configuration arguments (energy,
              particle, material, electron range model) as a Cartesian
              product. If False (default), evaluate elementwise with
              scalar broadcasting.
          allow_bethe_fallback : bool, optional
              If True, allow the Bethe formula when the selected source
              has no tabular data covering the configuration. Default:
              False. An explicit source="bethe" never requires it.
)pbdoc";

const char* RADIAL_DOSE_ER_PARAMETER = R"pbdoc(
          electron_range_model : str, int, or ElectronRangeModel, optional
              Delta-electron range model used inside the radial dose
              distribution.
)pbdoc";

void def_radial_dose_function(nb::module_& m, const char* name, RadialDoseFunction function, const char* summary,
                              const char* default_er_model) {
  // The composed docstrings must outlive the module definition.
  static std::list<std::string> docstrings;
  docstrings.push_back(std::string(summary) + RADIAL_DOSE_COMMON_PARAMETERS +
                       R"pbdoc(
          rdd_parameters : dict or None, optional
              Model-specific parameters by name (see the model summary);
              omitted keys keep their defaults. Keys that do not belong to
              the model raise ValueError.
)pbdoc" + RADIAL_DOSE_ER_PARAMETER +
                       "              Default: \"" + default_er_model + "\".\n" + RADIAL_DOSE_TAIL_PARAMETERS +
                       R"pbdoc(
          Returns
          -------
          float or numpy.ndarray
              Radial dose in Gy. A float is returned when every argument
              is scalar; otherwise an array shaped
              (*configuration_shape, n_radii).
)pbdoc");
  m.def(name, function, nb::arg("radius_m"), nb::arg("energy_MeV_u"), nb::arg("particle"), nb::arg("material") = 1,
        nb::arg("rdd_parameters") = nb::none(), nb::arg("electron_range_model") = default_er_model,
        nb::arg("source") = "default", nb::arg("cartesian_product") = false, nb::arg("allow_bethe_fallback") = false,
        docstrings.back().c_str());
}

void def_target_dose_function(nb::module_& m, const char* name, TargetDoseFunction function, const char* summary,
                              const char* families) {
  static std::list<std::string> docstrings;
  docstrings.push_back(std::string(summary) + RADIAL_DOSE_COMMON_PARAMETERS +
                       R"pbdoc(
          model : str
              Track model family: )pbdoc" +
                       families +
                       R"pbdoc(.
          rdd_parameters : dict or None, optional
              Model-specific parameters by name; omitted keys keep the
              selected model's defaults. Keys that do not belong to the
              model raise ValueError.
          electron_range_model : str, int, ElectronRangeModel, or None, optional
              Delta-electron range model. Default: None, i.e. the selected
              model's own default.
)pbdoc" + RADIAL_DOSE_TAIL_PARAMETERS +
                       R"pbdoc(
          shell_averaged : bool, optional
              If True, radius_m holds shell boundaries ([inner_m, outer_m]
              or a sequence of pairs) and the result is the area-averaged
              dose over each shell instead of the dose at radii. Default:
              False.

          Returns
          -------
          float or numpy.ndarray
              Radial dose in Gy (see the named radial dose functions for
              result shapes).
)pbdoc");
  m.def(name, function, nb::arg("radius_m"), nb::arg("energy_MeV_u"), nb::arg("particle"), nb::arg("material") = 1,
        nb::arg("model"), nb::arg("rdd_parameters") = nb::none(), nb::arg("electron_range_model") = nb::none(),
        nb::arg("source") = "default", nb::arg("cartesian_product") = false, nb::arg("allow_bethe_fallback") = false,
        nb::arg("shell_averaged") = false, docstrings.back().c_str());
}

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

  def_radial_dose_function(m, "katz_point", &katz_point,
                           R"pbdoc(
          Calculate the radial dose distribution for the Katz point target.

          rdd_parameters keys: "r_min_m" (default 1e-10 m) and "d_min_Gy"
          (default 1e-10 Gy). Only Katz-compatible electron range models
          ("butts_katz", "waligorski", "edmund") are accepted.
)pbdoc",
                           "waligorski");

  def_radial_dose_function(m, "geiss", &geiss,
                           R"pbdoc(
          Calculate the radial dose distribution using Geiss' model: a
          constant-dose core of radius a0_m with a 1/r^2 tail, LET-normalized.

          rdd_parameters keys: "a0_m" (default 5e-8 m).
)pbdoc",
                           "geiss");

  def_radial_dose_function(m, "katz_site", &katz_site,
                           R"pbdoc(
          Calculate the radial dose distribution for the Katz site target:
          the point-target Katz dose outside a0_m and a constant,
          LET-normalized plateau inside it.

          rdd_parameters keys: "a0_m" (default 5e-8 m) and "d_min_Gy"
          (default 1e-10 Gy). Only Katz-compatible electron range models
          ("butts_katz", "waligorski", "edmund") are accepted.
)pbdoc",
                           "waligorski");

  def_radial_dose_function(m, "cucinotta_point", &cucinotta_point,
                           R"pbdoc(
          Calculate the radial dose distribution for the Cucinotta point
          target (delta-electron plus excitation components).

          rdd_parameters keys: "r_min_m" (default 5e-11 m) and "d_min_Gy"
          (default 1e-10 Gy).
)pbdoc",
                           "tabata");

  def_radial_dose_function(m, "katz_extended_target", &katz_extended_target,
                           R"pbdoc(
          Calculate the radial dose distribution averaged over a finite
          circular target of radius a0_m, using the Katz point dose.

          rdd_parameters keys: "r_min_m" (default 1e-10 m), "a0_m"
          (default 1e-8 m), and "d_min_Gy" (default 1e-10 Gy). Only
          Katz-compatible electron range models ("butts_katz",
          "waligorski", "edmund") are accepted.
)pbdoc",
                           "waligorski");

  def_radial_dose_function(m, "cucinotta_extended_target", &cucinotta_extended_target,
                           R"pbdoc(
          Calculate the radial dose distribution averaged over a finite
          circular target of radius a0_m, using the Cucinotta point dose.

          rdd_parameters keys: "r_min_m" (default 5e-11 m), "a0_m"
          (default 1e-8 m), and "d_min_Gy" (default 1e-10 Gy).
)pbdoc",
                           "tabata");

  def_target_dose_function(m, "point_target", &point_target,
                           R"pbdoc(
          Calculate the radial dose distribution for a point target,
          selecting the model family with `model`.
)pbdoc",
                           "\"katz\" or \"cucinotta\" (\"geiss\" is not implemented for the point target)");

  def_target_dose_function(m, "site_target", &site_target,
                           R"pbdoc(
          Calculate the radial dose distribution for a site target,
          selecting the model family with `model`.
)pbdoc",
                           "\"katz\" only (\"geiss\" and \"cucinotta\" are not implemented for the site target)");

  def_target_dose_function(m, "extended_target", &extended_target,
                           R"pbdoc(
          Calculate the radial dose distribution for an extended target,
          selecting the model family with `model`. The "geiss" family maps
          to the simplified Geiss radial dose model.
)pbdoc",
                           "\"katz\", \"cucinotta\", or \"geiss\"");
}
