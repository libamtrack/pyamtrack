#include <nanobind/nanobind.h>
#include <nanobind/stl/string.h>

#include "electron_range.h"
#include "stopping_power.h"

namespace nb = nanobind;

NB_MODULE(stopping, m) {
  m.doc() =
      "Functions for calculating stopping power of ions and protons and range of particles in "
      "materials.";

  nb::enum_<StoppingPowerSource>(m, "StoppingPowerSource")
      .value("DEFAULT", StoppingPowerSource::Default)
      .value("BETHE", StoppingPowerSource::Bethe)
      .value("PSTAR", StoppingPowerSource::PSTAR)
      .value("ICRU", StoppingPowerSource::ICRU)
      .export_values();

  nb::enum_<ElectronRangeModel>(m, "ElectronRangeModel")
      .value("BUTTS_KATZ", ElectronRangeModel::ButtsKatz)
      .value("WALIGORSKI", ElectronRangeModel::Waligorski)
      .value("GEISS", ElectronRangeModel::Geiss)
      .value("SCHOLZ", ElectronRangeModel::Scholz)
      .value("EDMUND", ElectronRangeModel::Edmund)
      .value("TABATA", ElectronRangeModel::Tabata)
      .value("SCHOLZ_NEW", ElectronRangeModel::ScholzNew)
      .export_values();

  nb::module_ models = m.def_submodule("models", "Electron range models");
  for (const auto& [name, model] : ELECTRON_RANGE_MODELS) {
    models.attr(name.c_str()) = nb::int_(static_cast<int>(model));
  }

  m.def("get_models", &get_models, "Returns list of available electron range models");
  m.def("model", &get_model_id, nb::arg("name"), "Returns model ID for given model name");

  m.def("electron_range", &electron_range, nb::arg("energy_MeV"), nb::arg("particle"), nb::arg("material") = 1,
        nb::arg("model") = "tabata", nb::arg("cartesian_product") = false,
        R"pbdoc(
        Calculate electron range in meters using various models.

        Wraps AT_max_electron_range_m from libamtrack.

        This function calculates the maximum electron range in a material using different theoretical
        or empirical models. The range represents the maximum distance that electrons can travel
        in the material before losing all their energy.

        Parameters
        ----------
        energy_MeV : float or array_like
            Total kinetic energy in MeV. Can be a single value, a NumPy array, or a Python list.
            Must be non-negative and finite. The corresponding energy in MeV/u (obtained by
            dividing by the particle's atomic weight) is used internally for the electron-range models.
        particle : Ion, list[Ion], or NumPy object array of Ion
            A pyamtrack.particles.ions.Ion object or a sequence of ions.
            Boolean values and integer particle numbers are not accepted.
            Elementary particles (neutron, electron) are not supported.
        material : int, Material, list[int | Material] or numpy array with int as dtype, optional
            Either a material ID as integer or a Material object. Boolean values are not accepted.
            Defaults to 1 (Liquid water).
        model : str, int, ElectronRangeModel, list[int | str | ElectronRangeModel] or numpy array with int as dtype, optional
            The electron range model to use. Can be specified as a string name, model ID,
            or ElectronRangeModel enum.
            Available models:
            - "butts_katz" (id=2): Butts & Katz model
            - "waligorski" (id=3): Waligorski model
            - "geiss" (id=4): Geiss model
            - "scholz" (id=5): Scholz model
            - "edmund" (id=6): Edmund model
            - "tabata" (id=7): Tabata model (default)
            - "scholz_new" (id=8): Updated Scholz model
        cartesian_product: bool
            Indicates whether to compute cartesian product over passed arguments.

        Returns
        -------
        float or numpy.ndarray
            The calculated electron range(s) in meters. Returns a float when all inputs are scalar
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
  m.def("mass_stopping_power", &mass_stopping_power, nb::arg("energy_MeV"), nb::arg("particle"),
        nb::arg("material") = 1, nb::arg("source") = 0, nb::arg("cartesian_product") = false,
        nb::arg("allow_bethe_fallback") = false, nb::arg("full_output") = false,
        R"pbdoc(
        Calculate mass stopping power in MeV·cm²/g.

        Wraps AT_Mass_Stopping_Power_E_MeV_single from libamtrack.

        Parameters
        ----------
        energy_MeV : float or array_like
            Total kinetic energy in MeV. Must be > 0.
            Can be a float, a Python list, or a NumPy array.
            The corresponding energy in MeV/u is used internally for the stopping-power models.
        particle : Ion, list[Ion], or NumPy object array of Ion
            A pyamtrack.particles.ions.Ion object or a sequence of ions.
            Boolean values and integer particle numbers are not accepted.
            Elementary particles (neutron, electron) are not supported.
        material : int, Material, list[int | Material], or numpy int array, optional
            Any material ID returned by pyamtrack.materials.get_ids(), or a
            pyamtrack.materials.Material object. Boolean values are not accepted.
            Default: 1 (liquid water).
        source : str, int, StoppingPowerSource, or a sequence of them, optional
            Stopping-power data source:
              - "default" : PSTAR when tabulated data cover the material and
                            energy (IDs 1-9), otherwise Bethe (case-insensitive).
              - "bethe"   : analytical Bethe formula (case-insensitive).
              - "pstar"   : NIST PSTAR tables (case-insensitive). Available for
                            material IDs 1-9.
              - "icru"    : ICRU 49/73 tables (case-insensitive). Available for
                            liquid water and aluminum oxide.
            Integer source IDs are also accepted: 0=default, 1=Bethe,
            2=PSTAR, and 3=ICRU.
            The StoppingPowerSource.DEFAULT / BETHE / PSTAR / ICRU enum members
            are accepted as well. Default: "default".
        cartesian_product : bool, optional
            If True, compute all combinations of iterable/array arguments (cartesian product).
            If False, compute elementwise. Default: False.
        allow_bethe_fallback : bool, optional
            If True, allow fallback to the Bethe formula when the requested source has no data for the material.
            If False, Bethe fallback raises ValueError. Explicitly requesting
            "bethe" is not a fallback and is always allowed. Default: False.
        full_output : bool, optional
            If True, return ``(values, source_ids)``. The source IDs are the
            resolved libamtrack sources: Bethe=1, PSTAR=2, and ICRU=3.
            Default: False.

        Returns
        -------
        float or numpy.ndarray
            Mass stopping power in MeV·cm²/g.

        Raises
        ------
        TypeError
            If particle is not an Ion or a sequence of Ions, if material is not
            an int, Material, or a supported sequence, or if either is a bool.
        ValueError
            If energy_MeV is <= 0, source is not a recognized string, integer ID,
            or enum value, a material or particle ID is invalid, Bethe fallback is
            needed but disabled, the requested source has no data for
            the material, or energy_MeV is outside the selected source's
            tabulated range.
      )pbdoc");

  m.def("stopping_power", &stopping_power, nb::arg("energy_MeV"), nb::arg("particle"), nb::arg("material") = 1,
        nb::arg("source") = 0, nb::arg("cartesian_product") = false, nb::arg("allow_bethe_fallback") = false,
        nb::arg("full_output") = false,
        R"pbdoc(
        Calculate density-scaled stopping power in keV/µm.

        Wraps AT_Stopping_Power_E_MeV_single from libamtrack.

        Parameters
        ----------
        energy_MeV : float or array_like
            Total kinetic energy in MeV. Must be > 0.
            Can be a float, a Python list, or a NumPy array.
            The corresponding energy in MeV/u is used internally for the stopping-power models.
        particle : Ion, list[Ion], or NumPy object array of Ion
            A pyamtrack.particles.ions.Ion object or a sequence of ions.
            Boolean values and integer particle numbers are not accepted.
            Elementary particles (neutron, electron) are not supported.
        material : int, Material, list[int | Material], or numpy int array, optional
            Any material ID returned by pyamtrack.materials.get_ids(), or a
            pyamtrack.materials.Material object. Boolean values are not accepted.
            Default: 1 (liquid water).
        source : str, int, StoppingPowerSource, or a sequence of them, optional
            Stopping-power data source:
              - "default" : PSTAR when tabulated data cover the material and
                            energy (IDs 1-9), otherwise Bethe (case-insensitive).
              - "bethe"   : analytical Bethe formula (case-insensitive).
              - "pstar"   : NIST PSTAR tables (case-insensitive). Available for
                            material IDs 1-9.
              - "icru"    : ICRU 49/73 tables (case-insensitive). Available for
                            liquid water and aluminum oxide.
            Integer source IDs are also accepted: 0=default, 1=Bethe,
            2=PSTAR, and 3=ICRU.
            The StoppingPowerSource.DEFAULT / BETHE / PSTAR / ICRU enum members
            are accepted as well. Default: "default".
        cartesian_product : bool, optional
            If True, compute all combinations of iterable/array arguments.
            If False, compute elementwise. Default: False.
        allow_bethe_fallback : bool, optional
            If True, allow fallback to the Bethe formula when the resolved source
            has no tabular data for the material or energy.
            If False, Bethe fallback raises ValueError. Explicitly requesting
            "bethe" is not a fallback and is always allowed. Default: False.
        full_output : bool, optional
            If True, return ``(values, source_ids)``. The source IDs are the
            resolved libamtrack sources: Bethe=1, PSTAR=2, and ICRU=3.
            Default: False.

        Returns
        -------
        float or numpy.ndarray
            Linear stopping power in keV/µm. Returns a float when all inputs are
            scalar and a NumPy array when any input is a list or array.

        Raises
        ------
        TypeError
            If particle is not an Ion or a sequence of Ions, if material is not
            an int, Material, or a supported sequence, or if either is a bool.
        ValueError
            If energy_MeV is <= 0, source is not a recognized string, integer ID,
            or enum value, a material or particle ID is invalid, Bethe fallback is
            needed but disabled, the requested source has no data for
            the material, or energy_MeV is outside the selected source's
            tabulated range.
        )pbdoc");
}
