#include <nanobind/nanobind.h>

#include "radial_dose.h"
#include "track_radial.h"

namespace nb = nanobind;

// Track structure module — the two functions from the libamtrack
// porting-status documentation ("Track Structure Models") are bound here:
// track_width (implemented) and radial_dose (unified dispatcher), plus one
// function per libamtrack RDD model (see radial_dose.h). The radial dose
// functions are skeleton templates that raise NotImplementedError until
// the shared implementation lands behind them.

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

  // Per-model radial dose functions (outline stage: all raise
  // NotImplementedError until the shared implementation lands).
  m.def("radial_dose_katz_point", &radial_dose_katz_point, nb::arg("radius_m"), nb::arg("energy_MeV_u"),
        nb::arg("particle"), nb::arg("material") = 1, nb::arg("r_min_m") = nb::none(), nb::arg("d_min_Gy") = nb::none(),
        nb::arg("electron_range_model") = nb::none(), nb::arg("stopping_power_source") = "default",
        nb::arg("cartesian_product") = false, nb::arg("allow_bethe_fallback") = false,
        R"pbdoc(
          Calculate the radial dose distribution D(r) in Gy for a single ion
          with Katz' point target model (libamtrack RDD_KatzPoint).

          Parameters
          ----------
          radius_m : float, list[float] or 1-D numpy array
              Radial distance(s) from the ion path in meters. A sequence
              forms the last axis of the result; a scalar drops that axis.
          energy_MeV_u : float or array_like
              Kinetic energy per nucleon in MeV/u.
          particle : Ion, list[Ion], or NumPy object array of Ion
              The ion. Elementary particles are not supported.
          material : int, Material, list[int | Material], or numpy int array, optional
              Either a material ID or a Material object. Defaults to 1 (liquid water).
          r_min_m : float or None, optional
              Lower integration limit in meters. ``None`` (default) uses
              the libamtrack default of 1e-10.
          d_min_Gy : float or None, optional
              Lower dose cut-off in Gy. ``None`` (default) uses the
              libamtrack default of 1e-10.
          electron_range_model : str, int, ElectronRangeModel, sequence thereof, or None, optional
              Delta-electron range model. ``None`` selects "waligorski".
              Only "butts_katz", "waligorski" and "edmund" are accepted.
          stopping_power_source : str or int, optional
              Stopping-power data source: "default", "bethe", "pstar" or
              "icru" (case-insensitive), or IDs 0-3. Default: "default".
          cartesian_product : bool, optional
              If True, combine all combinations of the sequence configuration
              arguments. Default: False (elementwise with scalar broadcasting).
          allow_bethe_fallback : bool, optional
              If True, fall back to the Bethe formula when the requested
              stopping-power source has no data for a configuration. Default: False.

          Returns
          -------
          float or numpy.ndarray
              Radial dose in Gy, with configuration dimensions first and the
              radius axis last (dropped for a scalar radius).

          .. note::
             Skeleton template — raises NotImplementedError until implemented.
      )pbdoc");

  m.def("radial_dose_geiss", &radial_dose_geiss, nb::arg("radius_m"), nb::arg("energy_MeV_u"), nb::arg("particle"),
        nb::arg("material") = 1, nb::arg("a0_m") = nb::none(), nb::arg("electron_range_model") = nb::none(),
        nb::arg("stopping_power_source") = "default", nb::arg("cartesian_product") = false,
        nb::arg("allow_bethe_fallback") = false,
        R"pbdoc(
          Calculate the radial dose distribution D(r) in Gy for a single ion
          with Geiss' model (libamtrack RDD_Geiss).

          Parameters are as for radial_dose_katz_point(), except:
          ``a0_m`` is the only model parameter (``None`` uses the
          libamtrack default of 5e-8), and
          electron_range_model=None selects "geiss" (all electron range
          models are accepted).

          Returns
          -------
          float or numpy.ndarray
              Radial dose in Gy, with configuration dimensions first and the
              radius axis last (dropped for a scalar radius).

          .. note::
             Skeleton template — raises NotImplementedError until implemented.
      )pbdoc");

  m.def("radial_dose_katz_site", &radial_dose_katz_site, nb::arg("radius_m"), nb::arg("energy_MeV_u"),
        nb::arg("particle"), nb::arg("material") = 1, nb::arg("a0_m") = nb::none(), nb::arg("d_min_Gy") = nb::none(),
        nb::arg("electron_range_model") = nb::none(), nb::arg("stopping_power_source") = "default",
        nb::arg("cartesian_product") = false, nb::arg("allow_bethe_fallback") = false,
        R"pbdoc(
          Calculate the radial dose distribution D(r) in Gy for a single ion
          with the Katz site model (libamtrack RDD_KatzSite, after
          Edmund et al. 2007).

          Parameters are as for radial_dose_katz_point(), except:
          ``a0_m`` (``None`` uses the libamtrack default of 5e-8) and
          ``d_min_Gy`` (``None`` uses 1e-10) are its model parameters
          (there is no ``r_min_m``); the dose is finite at
          r = 0, and electron_range_model=None selects "waligorski" (only
          "butts_katz", "waligorski" and "edmund" are accepted).

          Returns
          -------
          float or numpy.ndarray
              Radial dose in Gy, with configuration dimensions first and the
              radius axis last (dropped for a scalar radius).

          .. note::
             Skeleton template — raises NotImplementedError until implemented.
      )pbdoc");

  m.def("radial_dose_cucinotta_point", &radial_dose_cucinotta_point, nb::arg("radius_m"), nb::arg("energy_MeV_u"),
        nb::arg("particle"), nb::arg("material") = 1, nb::arg("r_min_m") = nb::none(), nb::arg("d_min_Gy") = nb::none(),
        nb::arg("electron_range_model") = nb::none(), nb::arg("stopping_power_source") = "default",
        nb::arg("cartesian_product") = false, nb::arg("allow_bethe_fallback") = false,
        R"pbdoc(
          Calculate the radial dose distribution D(r) in Gy for a single ion
          with Cucinotta's point target model (libamtrack RDD_CucinottaPoint).

          Parameters are as for radial_dose_katz_point(), except:
          ``r_min_m`` defaults (``None``) to the libamtrack default of
          5e-11 and ``d_min_Gy`` to 1e-10, electron_range_model=None selects
          "tabata", and all electron range models are accepted.

          Returns
          -------
          float or numpy.ndarray
              Radial dose in Gy, with configuration dimensions first and the
              radius axis last (dropped for a scalar radius).

          .. note::
             Skeleton template — raises NotImplementedError until implemented.
      )pbdoc");

  m.def("radial_dose_katz_extended_target", &radial_dose_katz_extended_target, nb::arg("radius_m"),
        nb::arg("energy_MeV_u"), nb::arg("particle"), nb::arg("material") = 1, nb::arg("r_min_m") = nb::none(),
        nb::arg("a0_m") = nb::none(), nb::arg("d_min_Gy") = nb::none(), nb::arg("electron_range_model") = nb::none(),
        nb::arg("stopping_power_source") = "default", nb::arg("cartesian_product") = false,
        nb::arg("allow_bethe_fallback") = false,
        R"pbdoc(
          Calculate the radial dose distribution D(r) in Gy for a single ion
          with Katz' extended target model (libamtrack RDD_KatzExtTarget).

          Parameters are as for radial_dose_katz_point(), except:
          ``r_min_m`` (``None`` uses the libamtrack default of 1e-10),
          ``a0_m`` (``None`` uses 1e-8) and ``d_min_Gy`` (``None`` uses
          1e-10) are its model parameters, and
          electron_range_model=None selects "waligorski" (only
          "butts_katz", "waligorski" and "edmund" are accepted).

          Returns
          -------
          float or numpy.ndarray
              Radial dose in Gy, with configuration dimensions first and the
              radius axis last (dropped for a scalar radius).

          .. note::
             Skeleton template — raises NotImplementedError until implemented.
      )pbdoc");

  m.def("radial_dose_cucinotta_extended_target", &radial_dose_cucinotta_extended_target, nb::arg("radius_m"),
        nb::arg("energy_MeV_u"), nb::arg("particle"), nb::arg("material") = 1, nb::arg("r_min_m") = nb::none(),
        nb::arg("a0_m") = nb::none(), nb::arg("d_min_Gy") = nb::none(), nb::arg("electron_range_model") = nb::none(),
        nb::arg("stopping_power_source") = "default", nb::arg("cartesian_product") = false,
        nb::arg("allow_bethe_fallback") = false,
        R"pbdoc(
          Calculate the radial dose distribution D(r) in Gy for a single ion
          with Cucinotta's extended target model
          (libamtrack RDD_CucinottaExtTarget).

          Parameters are as for radial_dose_katz_point(), except:
          ``r_min_m`` (``None`` uses the libamtrack default of 5e-11),
          ``a0_m`` (``None`` uses 1e-8) and ``d_min_Gy`` (``None`` uses
          1e-10) are its model parameters,
          electron_range_model=None selects "tabata", and all electron
          range models are accepted.

          Returns
          -------
          float or numpy.ndarray
              Radial dose in Gy, with configuration dimensions first and the
              radius axis last (dropped for a scalar radius).

          .. note::
             Skeleton template — raises NotImplementedError until implemented.
      )pbdoc");

  m.def("radial_dose", &radial_dose, nb::arg("radius_m"), nb::arg("energy_MeV_u"), nb::arg("particle"),
        nb::arg("material") = 1, nb::arg("model") = "katz", nb::arg("target") = "point",
        nb::arg("r_min_m") = nb::none(), nb::arg("a0_m") = nb::none(), nb::arg("d_min_Gy") = nb::none(),
        nb::arg("electron_range_model") = nb::none(), nb::arg("stopping_power_source") = "default",
        nb::arg("cartesian_product") = false, nb::arg("allow_bethe_fallback") = false,
        R"pbdoc(
          Calculate the radial dose distribution D(r) in Gy for a single ion.

          Unified dispatcher over the per-model radial dose functions,
          selecting the libamtrack RDD model by family and target:

          - ``"katz"`` + ``"point"``: radial_dose_katz_point
          - ``"katz"`` + ``"site"``: radial_dose_katz_site
          - ``"katz"`` + ``"extended"``: radial_dose_katz_extended_target
          - ``"cucinotta"`` + ``"point"``: radial_dose_cucinotta_point
          - ``"cucinotta"`` + ``"extended"``:
            radial_dose_cucinotta_extended_target
          - ``"geiss"`` + ``"extended"``: radial_dose_geiss

          Other combinations raise NotImplementedError; unknown model or
          target names raise ValueError. All other parameters (radius_m,
          energy_MeV_u, particle, material, r_min_m, a0_m, d_min_Gy,
          electron_range_model, stopping_power_source, cartesian_product,
          allow_bethe_fallback) are as documented for the per-model
          functions. Model parameters that the selected model does not
          use must be left at ``None``.

          .. note::
             Skeleton template — raises NotImplementedError until implemented.
      )pbdoc");
}
