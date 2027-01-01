#include <nanobind/nanobind.h>

#include "radial_dose.h"
#include "track_width.h"

namespace nb = nanobind;

// Track structure module — the two functions from the libamtrack
// porting-status documentation ("Track Structure Models") are bound here:
// track_width (wraps AT_max_electron_range_m) and radial_dose (unified
// dispatcher over the per-model radial dose functions in radial_dose.h,
// which wrap the libamtrack AT_D_RDD_Gy dispatcher).

NB_MODULE(track, m) {
  m.doc() = "Functions for calculating track structure and radial dose distributions.";

  nb::enum_<RadialDoseModel>(m, "RadialDoseModel")
      .value("KATZ_POINT", RadialDoseModel::KatzPoint)
      .value("GEISS", RadialDoseModel::Geiss)
      .value("KATZ_SITE", RadialDoseModel::KatzSite)
      .value("CUCINOTTA_POINT", RadialDoseModel::CucinottaPoint)
      .value("KATZ_EXTENDED_TARGET", RadialDoseModel::KatzExtendedTarget)
      .value("CUCINOTTA_EXTENDED_TARGET", RadialDoseModel::CucinottaExtendedTarget);

  m.def("track_width", &track_width, nb::arg("energy_MeV"), nb::arg("particle"), nb::arg("material") = 1,
        nb::arg("model") = "tabata", nb::arg("cartesian_product") = false,
        R"pbdoc(
          Calculate the maximum delta-electron range (track width) in meters.

          Wraps AT_max_electron_range_m from libamtrack. This is the same
          quantity as pyamtrack.stopping.electron_range, exposed here per
          the Track Structure Models section of the libamtrack
          porting-status documentation.

          Parameters
          ----------
          energy_MeV : float or array_like
              Total kinetic energy in MeV. Can be a single value, a Python
              list, or a NumPy array. Must be non-negative and finite. The
              corresponding energy in MeV/u (obtained by dividing by the
              particle's atomic weight) is used internally for the
              electron-range models.
          particle : Ion, list[Ion], or NumPy object array of Ion
              A pyamtrack.particles.ions.Ion object or a sequence of ions.
              Boolean values and integer particle numbers are not accepted.
              Elementary particles (neutron, electron) are not supported.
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
              If particle is not an Ion or a sequence of Ions, if material argument is neither an integer, Material,
              supported list, or integer NumPy array, is a bool,
              or if model argument is neither a string, integer, ElectronRangeModel,
              list, or integer NumPy array.
          ValueError
              If the input energy is negative or non-finite, or the model/material ID is invalid.
      )pbdoc");

  // Per-model radial dose functions (six analytical models, point dose).
  // Parameters common to all of them: radius_m is the result axis (scalar
  // radius drops the axis), energy_MeV_u / particle / material /
  // electron_range_model are broadcast configuration axes (elementwise by
  // default, Cartesian product when cartesian_product=True).

  m.def(
      "radial_dose_katz_point",
      [](const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
         const nb::object& material, const nb::object& r_min_m, const nb::object& d_min_Gy,
         const nb::object& electron_range_model, const nb::object& stopping_power_source, bool cartesian_product,
         bool allow_bethe_fallback) {
        return radial_dose_katz_point(radius_m, energy_MeV_u, particle, material, r_min_m, d_min_Gy,
                                      electron_range_model, stopping_power_source, cartesian_product,
                                      allow_bethe_fallback);
      },
      nb::arg("radius_m"), nb::arg("energy_MeV_u"), nb::arg("particle"), nb::arg("material") = 1,
      nb::arg("r_min_m") = 1e-10, nb::arg("d_min_Gy") = 1e-10, nb::arg("electron_range_model") = nb::none(),
      nb::arg("stopping_power_source") = nb::str("default"), nb::arg("cartesian_product") = false,
      nb::arg("allow_bethe_fallback") = false,
      "Calculate radial dose distribution D(r) in Gy using Katz' point target model.\n"
      "\n"
      "Wraps RDD_KatzPoint via AT_D_RDD_Gy from libamtrack.\n"
      "\n"
      "Parameters\n"
      "----------\n"
      "radius_m : float or array_like of float\n"
      "    Distance from the particle path in meters. Scalar or 1-D sequence (list or 1-D NumPy array).\n"
      "    Must be finite and >= 0. Below r_min_m the dose is 0. This is the result axis: scalar radius drops\n"
      "    the axis, sequence radius appends it as the last axis.\n"
      "energy_MeV_u : float or array_like of float\n"
      "    Kinetic energy per nucleon in MeV/u. Scalar or broadcastable sequence; must be > 0 and finite.\n"
      "particle : Ion or array_like of Ion\n"
      "    Particle. Scalar or broadcastable sequence.\n"
      "material : int, Material or array_like\n"
      "    Material ID or Material object. Scalar or broadcastable sequence. Default: 1 (water).\n"
      "r_min_m : float\n"
      "    Lower cutoff radius in meters. Must be > 0 and finite. Default: 1e-10.\n"
      "d_min_Gy : float\n"
      "    Lower dose floor in Gy; positive doses below it are raised to d_min_Gy (a computed dose of exactly 0\n"
      "    stays 0). Must be >= 0 and finite. Default: 1e-10.\n"
      "electron_range_model : str, int or ElectronRangeModel, optional\n"
      "    Electron range model. None (default) selects the Katz default \"waligorski\". The Katz models only\n"
      "    accept \"butts_katz\" (2), \"waligorski\" (3) and \"edmund\" (6).\n"
      "stopping_power_source : str or StoppingPowerSource\n"
      "    Stopping-power source: \"default\", \"bethe\", \"pstar\" or \"icru\" (case-insensitive), or a\n"
      "    StoppingPowerSource value. Validated, but without effect for this model: the dose does not depend\n"
      "    on the stopping power, so no tabulated coverage is required for any energy or material.\n"
      "    Default: \"default\".\n"
      "cartesian_product : bool\n"
      "    If True, sequence configuration axes are combined by Cartesian product instead of elementwise\n"
      "    broadcasting. Default: False.\n"
      "allow_bethe_fallback : bool\n"
      "    Has no effect for this model (see stopping_power_source). Default: False.\n"
      "\n"
      "Returns\n"
      "-------\n"
      "float or ndarray of float\n"
      "    Radial dose in Gy. Scalar float when radius_m and all configuration arguments are scalar; otherwise\n"
      "    an array with configuration axes leading and radius_m last.\n"
      "\n"
      "Raises\n"
      "------\n"
      "TypeError\n"
      "    If particle is not an Ion (or sequence of Ions), if material, electron_range_model or\n"
      "    stopping_power_source has an unsupported type, or if radius_m / a model parameter is not numeric.\n"
      "ValueError\n"
      "    If radius_m is negative or non-finite, energy_MeV_u is not positive and finite, r_min_m is not > 0,\n"
      "    d_min_Gy is not >= 0, electron_range_model is incompatible with the Katz models, a material ID is\n"
      "    invalid, or stopping_power_source is not a recognized source.");

  m.def(
      "radial_dose_geiss",
      [](const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
         const nb::object& material, const nb::object& a0_m, const nb::object& electron_range_model,
         const nb::object& stopping_power_source, bool cartesian_product, bool allow_bethe_fallback) {
        return radial_dose_geiss(radius_m, energy_MeV_u, particle, material, a0_m, electron_range_model,
                                 stopping_power_source, cartesian_product, allow_bethe_fallback);
      },
      nb::arg("radius_m"), nb::arg("energy_MeV_u"), nb::arg("particle"), nb::arg("material") = 1,
      nb::arg("a0_m") = 5e-8, nb::arg("electron_range_model") = nb::none(),
      nb::arg("stopping_power_source") = nb::str("default"), nb::arg("cartesian_product") = false,
      nb::arg("allow_bethe_fallback") = false,
      "Calculate radial dose distribution D(r) in Gy using Geiss' model.\n"
      "\n"
      "Wraps RDD_Geiss via AT_D_RDD_Gy from libamtrack. In the unified radial_dose() dispatcher this model\n"
      "is selected with model=RadialDoseModel.GEISS.\n"
      "\n"
      "Parameters\n"
      "----------\n"
      "radius_m : float or array_like of float\n"
      "    Distance from the particle path in meters. Scalar or 1-D sequence (list or 1-D NumPy array).\n"
      "    Must be finite and >= 0. This is the result axis: scalar radius drops the axis, sequence radius\n"
      "    appends it as the last axis.\n"
      "energy_MeV_u : float or array_like of float\n"
      "    Kinetic energy per nucleon in MeV/u. Scalar or broadcastable sequence; must be > 0 and finite.\n"
      "particle : Ion or array_like of Ion\n"
      "    Particle. Scalar or broadcastable sequence.\n"
      "material : int, Material or array_like\n"
      "    Material ID or Material object. Scalar or broadcastable sequence. Default: 1 (water).\n"
      "a0_m : float\n"
      "    Core radius parameter in meters. Must be > 0 and finite. Default: 5e-8.\n"
      "electron_range_model : str, int or ElectronRangeModel, optional\n"
      "    Electron range model. None (default) selects the Geiss default \"geiss\".\n"
      "stopping_power_source : str or StoppingPowerSource\n"
      "    Stopping-power source: \"default\", \"bethe\", \"pstar\" or \"icru\" (case-insensitive), or a\n"
      "    StoppingPowerSource value. Default: \"default\" (PSTAR when it covers the configuration, Bethe\n"
      "    otherwise, which requires allow_bethe_fallback=True).\n"
      "cartesian_product : bool\n"
      "    If True, sequence configuration axes are combined by Cartesian product instead of elementwise\n"
      "    broadcasting. Default: False.\n"
      "allow_bethe_fallback : bool\n"
      "    Allow falling back to the Bethe formula when the selected tabulated source (or the default PSTAR)\n"
      "    does not cover a configuration. Default: False.\n"
      "\n"
      "Returns\n"
      "-------\n"
      "float or ndarray of float\n"
      "    Radial dose in Gy. Scalar float when radius_m and all configuration arguments are scalar; otherwise\n"
      "    an array with configuration axes leading and radius_m last.\n"
      "\n"
      "Raises\n"
      "------\n"
      "TypeError\n"
      "    If particle is not an Ion (or sequence of Ions), if material, electron_range_model or\n"
      "    stopping_power_source has an unsupported type, or if radius_m / a model parameter is not numeric.\n"
      "ValueError\n"
      "    If radius_m is negative or non-finite, energy_MeV_u is not positive and finite, a0_m is not > 0,\n"
      "    a material ID is invalid, or the stopping-power source does not cover a configuration (and Bethe\n"
      "    fallback is not allowed).");

  m.def(
      "radial_dose_katz_site",
      [](const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
         const nb::object& material, const nb::object& a0_m, const nb::object& d_min_Gy,
         const nb::object& electron_range_model, const nb::object& stopping_power_source, bool cartesian_product,
         bool allow_bethe_fallback) {
        return radial_dose_katz_site(radius_m, energy_MeV_u, particle, material, a0_m, d_min_Gy, electron_range_model,
                                     stopping_power_source, cartesian_product, allow_bethe_fallback);
      },
      nb::arg("radius_m"), nb::arg("energy_MeV_u"), nb::arg("particle"), nb::arg("material") = 1,
      nb::arg("a0_m") = 5e-8, nb::arg("d_min_Gy") = 1e-10, nb::arg("electron_range_model") = nb::none(),
      nb::arg("stopping_power_source") = nb::str("default"), nb::arg("cartesian_product") = false,
      nb::arg("allow_bethe_fallback") = false,
      "Calculate radial dose distribution averaged over a spherical site using Katz' model.\n"
      "\n"
      "Wraps RDD_KatzSite via AT_D_RDD_Gy from libamtrack.\n"
      "\n"
      "Parameters\n"
      "----------\n"
      "radius_m : float or array_like of float\n"
      "    Distance from the particle path in meters. Scalar or 1-D sequence (list or 1-D NumPy array). Must\n"
      "    be finite and >= 0. This is the result axis: scalar radius drops the axis, sequence radius appends\n"
      "    it as the last axis.\n"
      "energy_MeV_u : float or array_like of float\n"
      "    Kinetic energy per nucleon in MeV/u. Scalar or broadcastable sequence; must be > 0 and finite.\n"
      "particle : Ion or array_like of Ion\n"
      "    Particle. Scalar or broadcastable sequence.\n"
      "material : int, Material or array_like\n"
      "    Material ID or Material object. Scalar or broadcastable sequence. Default: 1 (water).\n"
      "a0_m : float\n"
      "    Site radius parameter in meters. Must be > 0 and finite, and below the maximum electron range\n"
      "    for the configuration (which depends on energy_MeV_u, material and electron_range_model);\n"
      "    otherwise the outer shell [a0_m, r_max] is empty. Default: 5e-8.\n"
      "d_min_Gy : float\n"
      "    Lower dose floor in Gy; positive doses below it are raised to d_min_Gy (a computed dose of exactly 0\n"
      "    stays 0). Must be >= 0 and finite. Default: 1e-10.\n"
      "electron_range_model : str, int or ElectronRangeModel, optional\n"
      "    Electron range model. None (default) selects the Katz default \"waligorski\". The Katz models only\n"
      "    accept \"butts_katz\" (2), \"waligorski\" (3) and \"edmund\" (6).\n"
      "stopping_power_source : str or StoppingPowerSource\n"
      "    Stopping-power source: \"default\", \"bethe\", \"pstar\" or \"icru\" (case-insensitive), or a\n"
      "    StoppingPowerSource value. Default: \"default\" (PSTAR when it covers the configuration, Bethe\n"
      "    otherwise, which requires allow_bethe_fallback=True).\n"
      "cartesian_product : bool\n"
      "    If True, sequence configuration axes are combined by Cartesian product instead of elementwise\n"
      "    broadcasting. Default: False.\n"
      "allow_bethe_fallback : bool\n"
      "    Allow falling back to the Bethe formula when the selected tabulated source (or the default PSTAR)\n"
      "    does not cover a configuration. Default: False.\n"
      "\n"
      "Returns\n"
      "-------\n"
      "float or ndarray of float\n"
      "    Site-averaged radial dose in Gy. Scalar float when radius_m and all configuration arguments are\n"
      "    scalar; otherwise an array with configuration axes leading and radius_m last.\n"
      "\n"
      "Raises\n"
      "------\n"
      "TypeError\n"
      "    If particle is not an Ion (or sequence of Ions), if material, electron_range_model or\n"
      "    stopping_power_source has an unsupported type, or if radius_m / a model parameter is not numeric.\n"
      "ValueError\n"
      "    If radius_m is negative or non-finite, energy_MeV_u is not positive and finite, a0_m is not > 0,\n"
      "    a0_m is not below the maximum electron range for a configuration, d_min_Gy is not >= 0,\n"
      "    electron_range_model is incompatible with the Katz models, a material ID is\n"
      "    invalid, or the stopping-power source does not cover a configuration (and Bethe fallback is not\n"
      "    allowed).");

  m.def(
      "radial_dose_cucinotta_point",
      [](const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
         const nb::object& material, const nb::object& r_min_m, const nb::object& d_min_Gy,
         const nb::object& electron_range_model, const nb::object& stopping_power_source, bool cartesian_product,
         bool allow_bethe_fallback) {
        return radial_dose_cucinotta_point(radius_m, energy_MeV_u, particle, material, r_min_m, d_min_Gy,
                                           electron_range_model, stopping_power_source, cartesian_product,
                                           allow_bethe_fallback);
      },
      nb::arg("radius_m"), nb::arg("energy_MeV_u"), nb::arg("particle"), nb::arg("material") = 1,
      nb::arg("r_min_m") = 5e-11, nb::arg("d_min_Gy") = 1e-10, nb::arg("electron_range_model") = nb::none(),
      nb::arg("stopping_power_source") = nb::str("default"), nb::arg("cartesian_product") = false,
      nb::arg("allow_bethe_fallback") = false,
      "Calculate radial dose distribution D(r) in Gy using Cucinotta's point target model.\n"
      "\n"
      "Wraps RDD_CucinottaPoint via AT_D_RDD_Gy from libamtrack.\n"
      "\n"
      "Parameters\n"
      "----------\n"
      "radius_m : float or array_like of float\n"
      "    Distance from the particle path in meters. Scalar or 1-D sequence (list or 1-D NumPy array).\n"
      "    Must be finite and >= 0. Below r_min_m the dose is 0. This is the result axis: scalar radius drops\n"
      "    the axis, sequence radius appends it as the last axis.\n"
      "energy_MeV_u : float or array_like of float\n"
      "    Kinetic energy per nucleon in MeV/u. Scalar or broadcastable sequence; must be > 0 and finite.\n"
      "particle : Ion or array_like of Ion\n"
      "    Particle. Scalar or broadcastable sequence.\n"
      "material : int, Material or array_like\n"
      "    Material ID or Material object. Scalar or broadcastable sequence. Default: 1 (water).\n"
      "r_min_m : float\n"
      "    Lower cutoff radius in meters. Must be > 0 and finite. Default: 5e-11.\n"
      "d_min_Gy : float\n"
      "    Lower dose floor in Gy; positive doses below it are raised to d_min_Gy (a computed dose of exactly 0\n"
      "    stays 0). Must be >= 0 and finite. Default: 1e-10.\n"
      "electron_range_model : str, int or ElectronRangeModel, optional\n"
      "    Electron range model. None (default) selects the Cucinotta default \"tabata\".\n"
      "stopping_power_source : str or StoppingPowerSource\n"
      "    Stopping-power source: \"default\", \"bethe\", \"pstar\" or \"icru\" (case-insensitive), or a\n"
      "    StoppingPowerSource value. Default: \"default\" (PSTAR when it covers the configuration, Bethe\n"
      "    otherwise, which requires allow_bethe_fallback=True).\n"
      "cartesian_product : bool\n"
      "    If True, sequence configuration axes are combined by Cartesian product instead of elementwise\n"
      "    broadcasting. Default: False.\n"
      "allow_bethe_fallback : bool\n"
      "    Allow falling back to the Bethe formula when the selected tabulated source (or the default PSTAR)\n"
      "    does not cover a configuration. Default: False.\n"
      "\n"
      "Returns\n"
      "-------\n"
      "float or ndarray of float\n"
      "    Radial dose in Gy. Scalar float when radius_m and all configuration arguments are scalar; otherwise\n"
      "    an array with configuration axes leading and radius_m last.\n"
      "\n"
      "Raises\n"
      "------\n"
      "TypeError\n"
      "    If particle is not an Ion (or sequence of Ions), if material, electron_range_model or\n"
      "    stopping_power_source has an unsupported type, or if radius_m / a model parameter is not numeric.\n"
      "ValueError\n"
      "    If radius_m is negative or non-finite, energy_MeV_u is not positive and finite, r_min_m is not > 0,\n"
      "    d_min_Gy is not >= 0, a material ID is invalid, or the stopping-power source does not cover a\n"
      "    configuration (and Bethe fallback is not allowed).");

  m.def(
      "radial_dose_katz_extended_target",
      [](const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
         const nb::object& material, const nb::object& r_min_m, const nb::object& a0_m, const nb::object& d_min_Gy,
         const nb::object& electron_range_model, const nb::object& stopping_power_source, bool cartesian_product,
         bool allow_bethe_fallback) {
        return radial_dose_katz_extended_target(radius_m, energy_MeV_u, particle, material, r_min_m, a0_m, d_min_Gy,
                                                electron_range_model, stopping_power_source, cartesian_product,
                                                allow_bethe_fallback);
      },
      nb::arg("radius_m"), nb::arg("energy_MeV_u"), nb::arg("particle"), nb::arg("material") = 1,
      nb::arg("r_min_m") = 1e-10, nb::arg("a0_m") = 1e-8, nb::arg("d_min_Gy") = 1e-10,
      nb::arg("electron_range_model") = nb::none(), nb::arg("stopping_power_source") = nb::str("default"),
      nb::arg("cartesian_product") = false, nb::arg("allow_bethe_fallback") = false,
      "Calculate radial dose distribution D(r) in Gy using Katz' extended target model.\n"
      "\n"
      "Wraps RDD_KatzExtTarget via AT_D_RDD_Gy from libamtrack.\n"
      "\n"
      "Parameters\n"
      "----------\n"
      "radius_m : float or array_like of float\n"
      "    Distance from the particle path in meters. Scalar or 1-D sequence (list or 1-D NumPy array).\n"
      "    Must be finite and >= 0. Below r_min_m the dose is 0. This is the result axis: scalar radius drops\n"
      "    the axis, sequence radius appends it as the last axis.\n"
      "energy_MeV_u : float or array_like of float\n"
      "    Kinetic energy per nucleon in MeV/u. Scalar or broadcastable sequence; must be > 0 and finite.\n"
      "particle : Ion or array_like of Ion\n"
      "    Particle. Scalar or broadcastable sequence.\n"
      "material : int, Material or array_like\n"
      "    Material ID or Material object. Scalar or broadcastable sequence. Default: 1 (water).\n"
      "r_min_m : float\n"
      "    Lower cutoff radius in meters. Must be > 0 and finite. Default: 1e-10.\n"
      "a0_m : float\n"
      "    Core radius parameter in meters. Must be > 0 and finite. Default: 1e-8.\n"
      "d_min_Gy : float\n"
      "    Lower dose floor in Gy; positive doses below it are raised to d_min_Gy (a computed dose of exactly 0\n"
      "    stays 0). Must be >= 0 and finite. Default: 1e-10.\n"
      "electron_range_model : str, int or ElectronRangeModel, optional\n"
      "    Electron range model. None (default) selects the Katz default \"waligorski\". The Katz models only\n"
      "    accept \"butts_katz\" (2), \"waligorski\" (3) and \"edmund\" (6).\n"
      "stopping_power_source : str or StoppingPowerSource\n"
      "    Stopping-power source: \"default\", \"bethe\", \"pstar\" or \"icru\" (case-insensitive), or a\n"
      "    StoppingPowerSource value. Validated, but without effect for this model: the dose does not depend\n"
      "    on the stopping power, so no tabulated coverage is required for any energy or material.\n"
      "    Default: \"default\".\n"
      "cartesian_product : bool\n"
      "    If True, sequence configuration axes are combined by Cartesian product instead of elementwise\n"
      "    broadcasting. Default: False.\n"
      "allow_bethe_fallback : bool\n"
      "    Has no effect for this model (see stopping_power_source). Default: False.\n"
      "\n"
      "Returns\n"
      "-------\n"
      "float or ndarray of float\n"
      "    Radial dose in Gy. Scalar float when radius_m and all configuration arguments are scalar; otherwise\n"
      "    an array with configuration axes leading and radius_m last.\n"
      "\n"
      "Raises\n"
      "------\n"
      "TypeError\n"
      "    If particle is not an Ion (or sequence of Ions), if material, electron_range_model or\n"
      "    stopping_power_source has an unsupported type, or if radius_m / a model parameter is not numeric.\n"
      "ValueError\n"
      "    If radius_m is negative or non-finite, energy_MeV_u is not positive and finite, r_min_m or a0_m is\n"
      "    not > 0, d_min_Gy is not >= 0, electron_range_model is incompatible with the Katz models, a\n"
      "    material ID is invalid, or stopping_power_source is not a recognized source.");

  m.def(
      "radial_dose_cucinotta_extended_target",
      [](const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
         const nb::object& material, const nb::object& r_min_m, const nb::object& a0_m, const nb::object& d_min_Gy,
         const nb::object& electron_range_model, const nb::object& stopping_power_source, bool cartesian_product,
         bool allow_bethe_fallback) {
        return radial_dose_cucinotta_extended_target(radius_m, energy_MeV_u, particle, material, r_min_m, a0_m,
                                                     d_min_Gy, electron_range_model, stopping_power_source,
                                                     cartesian_product, allow_bethe_fallback);
      },
      nb::arg("radius_m"), nb::arg("energy_MeV_u"), nb::arg("particle"), nb::arg("material") = 1,
      nb::arg("r_min_m") = 5e-11, nb::arg("a0_m") = 1e-8, nb::arg("d_min_Gy") = 1e-10,
      nb::arg("electron_range_model") = nb::none(), nb::arg("stopping_power_source") = nb::str("default"),
      nb::arg("cartesian_product") = false, nb::arg("allow_bethe_fallback") = false,
      "Calculate radial dose distribution D(r) in Gy using Cucinotta's extended target model.\n"
      "\n"
      "Wraps RDD_CucinottaExtTarget via AT_D_RDD_Gy from libamtrack.\n"
      "\n"
      "Parameters\n"
      "----------\n"
      "radius_m : float or array_like of float\n"
      "    Distance from the particle path in meters. Scalar or 1-D sequence (list or 1-D NumPy array).\n"
      "    Must be finite and >= 0. Below r_min_m the dose is 0. This is the result axis: scalar radius drops\n"
      "    the axis, sequence radius appends it as the last axis.\n"
      "energy_MeV_u : float or array_like of float\n"
      "    Kinetic energy per nucleon in MeV/u. Scalar or broadcastable sequence; must be > 0 and finite.\n"
      "particle : Ion or array_like of Ion\n"
      "    Particle. Scalar or broadcastable sequence.\n"
      "material : int, Material or array_like\n"
      "    Material ID or Material object. Scalar or broadcastable sequence. Default: 1 (water).\n"
      "r_min_m : float\n"
      "    Lower cutoff radius in meters. Must be > 0 and finite. Default: 5e-11.\n"
      "a0_m : float\n"
      "    Core radius parameter in meters. Must be > 0 and finite. Default: 1e-8.\n"
      "d_min_Gy : float\n"
      "    Lower dose floor in Gy; positive doses below it are raised to d_min_Gy (a computed dose of exactly 0\n"
      "    stays 0). Must be >= 0 and finite. Default: 1e-10.\n"
      "electron_range_model : str, int or ElectronRangeModel, optional\n"
      "    Electron range model. None (default) selects the Cucinotta default \"tabata\".\n"
      "stopping_power_source : str or StoppingPowerSource\n"
      "    Stopping-power source: \"default\", \"bethe\", \"pstar\" or \"icru\" (case-insensitive), or a\n"
      "    StoppingPowerSource value. Default: \"default\" (PSTAR when it covers the configuration, Bethe\n"
      "    otherwise, which requires allow_bethe_fallback=True).\n"
      "cartesian_product : bool\n"
      "    If True, sequence configuration axes are combined by Cartesian product instead of elementwise\n"
      "    broadcasting. Default: False.\n"
      "allow_bethe_fallback : bool\n"
      "    Allow falling back to the Bethe formula when the selected tabulated source (or the default PSTAR)\n"
      "    does not cover a configuration. Default: False.\n"
      "\n"
      "Returns\n"
      "-------\n"
      "float or ndarray of float\n"
      "    Radial dose in Gy. Scalar float when radius_m and all configuration arguments are scalar; otherwise\n"
      "    an array with configuration axes leading and radius_m last.\n"
      "\n"
      "Raises\n"
      "------\n"
      "TypeError\n"
      "    If particle is not an Ion (or sequence of Ions), if material, electron_range_model or\n"
      "    stopping_power_source has an unsupported type, or if radius_m / a model parameter is not numeric.\n"
      "ValueError\n"
      "    If radius_m is negative or non-finite, energy_MeV_u is not positive and finite, r_min_m or a0_m is\n"
      "    not > 0, d_min_Gy is not >= 0, a material ID is invalid, or the stopping-power source does not cover\n"
      "    a configuration (and Bethe fallback is not allowed).");

  // Unified dispatcher.
  m.def(
      "radial_dose",
      [](const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
         const nb::object& material, const nb::object& model, const nb::object& r_min_m, const nb::object& a0_m,
         const nb::object& d_min_Gy, const nb::object& inner_radius_m, const nb::object& electron_range_model,
         const nb::object& stopping_power_source, bool cartesian_product, bool allow_bethe_fallback) {
        return radial_dose(radius_m, energy_MeV_u, particle, material, model, r_min_m, a0_m, d_min_Gy, inner_radius_m,
                           electron_range_model, stopping_power_source, cartesian_product, allow_bethe_fallback);
      },
      nb::arg("radius_m"), nb::arg("energy_MeV_u"), nb::arg("particle"), nb::kw_only(), nb::arg("material") = 1,
      nb::arg("model") = nb::cast(RadialDoseModel::KatzPoint), nb::arg("r_min_m") = nb::none(),
      nb::arg("a0_m") = nb::none(), nb::arg("d_min_Gy") = nb::none(), nb::arg("inner_radius_m") = nb::none(),
      nb::arg("electron_range_model") = nb::none(), nb::arg("stopping_power_source") = nb::str("default"),
      nb::arg("cartesian_product") = false, nb::arg("allow_bethe_fallback") = false,
      "Calculate radial dose distribution D(r) in Gy using the selected analytical model.\n"
      "\n"
      "Dispatches to one of the per-model functions radial_dose_katz_*, radial_dose_geiss and\n"
      "radial_dose_cucinotta_* (all via AT_D_RDD_Gy from libamtrack). With inner_radius_m given it instead\n"
      "evaluates the libamtrack shell-averaged kernels (KATZ_POINT, GEISS and CUCINOTTA_POINT).\n"
      "\n"
      "Parameters\n"
      "----------\n"
      "radius_m : float or array_like of float\n"
      "    Distance from the particle path in meters. Scalar or 1-D sequence (list or 1-D NumPy array).\n"
      "    Must be finite and >= 0. This is the result axis: scalar radius drops the axis, sequence radius\n"
      "    appends it as the last axis.\n"
      "energy_MeV_u : float or array_like of float\n"
      "    Kinetic energy per nucleon in MeV/u. Scalar or broadcastable sequence; must be > 0 and finite.\n"
      "particle : Ion or array_like of Ion\n"
      "    Particle. Scalar or broadcastable sequence.\n"
      "material : int, Material or array_like\n"
      "    Material ID or Material object. Scalar or broadcastable sequence. Default: 1 (water).\n"
      "model : RadialDoseModel\n"
      "    Radial dose model: KATZ_POINT, GEISS, KATZ_SITE, CUCINOTTA_POINT, KATZ_EXTENDED_TARGET or\n"
      "    CUCINOTTA_EXTENDED_TARGET. The enum value fully determines the model and target; strings and\n"
      "    integers are rejected. Default: RadialDoseModel.KATZ_POINT.\n"
      "r_min_m : float, optional\n"
      "    Lower cutoff radius in meters. Must be > 0 and finite when given. None (default) selects the\n"
      "    selected model's libamtrack default (1e-10 for Katz, 5e-11 for Cucinotta). Only used by the\n"
      "    point and extended models.\n"
      "a0_m : float, optional\n"
      "    Core/site radius parameter in meters. Must be > 0 and finite when given. None (default) selects\n"
      "    the selected model's libamtrack default (5e-8, or 1e-8 for the extended models). Only used by the\n"
      "    Geiss, site and extended models.\n"
      "d_min_Gy : float, optional\n"
      "    Lower dose floor in Gy; positive doses below it are raised to d_min_Gy (a computed dose of exactly 0\n"
      "    stays 0). Must be >= 0 and finite when given. None\n"
      "    (default) selects the libamtrack default 1e-10. Not used by the Geiss model.\n"
      "inner_radius_m : float, optional\n"
      "    Inner radius of the averaged shell in meters. When given, the dose averaged over the shell\n"
      "    [inner_radius_m, radius_m] is returned instead of the point dose at radius_m (radius_m is then the\n"
      "    outer radius). Only supported for model=RadialDoseModel.KATZ_POINT, model=RadialDoseModel.GEISS and\n"
      "    model=RadialDoseModel.CUCINOTTA_POINT; other models raise NotImplementedError. This averaging is\n"
      "    available only in this unified function, not in the per-model radial_dose_* functions. Must be > 0\n"
      "    and finite, below every radius_m (outer radius), and within the maximum electron range for every\n"
      "    configuration; for KATZ_POINT and CUCINOTTA_POINT it must also be at least r_min_m. None (default)\n"
      "    selects point dose.\n"
      "electron_range_model : str, int or ElectronRangeModel, optional\n"
      "    Electron range model. None (default) selects the selected model's default (Katz: \"waligorski\",\n"
      "    Cucinotta: \"tabata\", Geiss: \"geiss\"). The Katz models only accept \"butts_katz\" (2),\n"
      "    \"waligorski\" (3) and \"edmund\" (6).\n"
      "stopping_power_source : str or StoppingPowerSource\n"
      "    Stopping-power source: \"default\", \"bethe\", \"pstar\" or \"icru\" (case-insensitive), or a\n"
      "    StoppingPowerSource value. Default: \"default\" (PSTAR when it covers the configuration, Bethe\n"
      "    otherwise, which requires allow_bethe_fallback=True). For the KATZ_POINT and\n"
      "    KATZ_EXTENDED_TARGET models this argument is validated but has no effect (their doses do not\n"
      "    depend on the stopping power, so no tabulated coverage is required).\n"
      "cartesian_product : bool\n"
      "    If True, sequence configuration axes are combined by Cartesian product instead of elementwise\n"
      "    broadcasting. Default: False.\n"
      "allow_bethe_fallback : bool\n"
      "    Allow falling back to the Bethe formula when the selected tabulated source (or the default PSTAR)\n"
      "    does not cover a configuration. Has no effect for the KATZ_POINT and KATZ_EXTENDED_TARGET\n"
      "    models. Default: False.\n"
      "\n"
      "Returns\n"
      "-------\n"
      "float or ndarray of float\n"
      "    Radial dose in Gy (shell-averaged dose when inner_radius_m is given). Scalar float when radius_m and\n"
      "    configuration arguments are scalar; otherwise an array with configuration axes leading and radius_m\n"
      "    last.\n"
      "\n"
      "Raises\n"
      "------\n"
      "TypeError\n"
      "    If particle is not an Ion (or sequence of Ions), if material, electron_range_model, stopping_power_\n"
      "    source or model has an unsupported type (model must be a RadialDoseModel), or if radius_m / a model\n"
      "    parameter is not numeric.\n"
      "ValueError\n"
      "    If radius_m is negative or non-finite, energy_MeV_u is not positive and finite, a given model\n"
      "    parameter is invalid, a0_m is not below the maximum electron range for a Katz site configuration,\n"
      "    electron_range_model is incompatible with the Katz models, a material ID is\n"
      "    invalid, a model parameter not used by the selected model is given, a shell-averaged configuration\n"
      "    is invalid (inner_radius_m not below an outer radius_m, an outer radius_m beyond the maximum\n"
      "    electron range, or inner_radius_m below r_min_m for KATZ_POINT/CUCINOTTA_POINT), or the\n"
      "    stopping-power source does not cover a configuration for a stopping-power-dependent model (and\n"
      "    Bethe fallback is not allowed).\n"
      "NotImplementedError\n"
      "    If inner_radius_m is given with a model other than KATZ_POINT, GEISS or CUCINOTTA_POINT.\n");
}
