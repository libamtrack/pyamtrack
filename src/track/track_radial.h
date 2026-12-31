#ifndef TRACK_RADIAL_H
#define TRACK_RADIAL_H

#include <nanobind/nanobind.h>

namespace nb = nanobind;

// Track structure module — the two functions listed in the libamtrack
// porting-status documentation ("Track Structure Models").
//
// track_width is implemented (it wraps AT_max_electron_range_m directly).
//
// radial_dose is the unified dispatcher over the per-model functions
// declared in radial_dose.h (radial_dose_katz_point, radial_dose_geiss, radial_dose_katz_site,
// radial_dose_cucinotta_point, radial_dose_katz_extended_target, radial_dose_cucinotta_extended_target). Design, as
// decided:
//   - model family: "katz" / "geiss" / "cucinotta" (case-insensitive),
//     target: "point" / "site" / "extended" (case-insensitive);
//   - katz: point/site/extended, cucinotta: point/extended,
//     geiss: extended only — other combinations raise NotImplementedError,
//     unknown family/target names raise ValueError;
//   - model-specific parameters are explicit keyword arguments (r_min_m,
//     a0_m, d_min_Gy as applicable per model; None means the libamtrack
//     default, and parameters the selected model does not use must be
//     left at None);
//   - the Katz models accept only the electron range models "butts_katz",
//     "waligorski" and "edmund" (electron_range_model=None selects the
//     family default);
//   - energy/particle/material/electron_range_model configurations follow
//     elementwise or Cartesian-product broadcasting, with radius_m as the
//     trailing result axis; stopping_power_source selects the
//     stopping-power data source per configuration (with
//     allow_bethe_fallback).
//
// Outline stage: radial_dose and the per-model functions are templates
// currently raising NotImplementedError (see track_radial.cpp and
// radial_dose.cpp); the shared implementation is built behind them next.

/**
 * @brief Maximum delta-electron range (track width) in meters.
 *
 * Wraps AT_max_electron_range_m (AT_ElectronRange.h) — the same libamtrack
 * call as stopping.electron_range — exposed under the track module per the
 * libamtrack porting-status documentation ("Track Structure Models").
 *
 * @param energy_MeV        Kinetic energy per nucleon in MeV/u (scalar, list, or NumPy array).
 * @param material          Material ID or Material object (scalar or sequence).
 * @param model             Electron range model (ElectronRangeModel, name, or ID; scalar or sequence).
 * @param cartesian_product Whether energy/material/model are combined as a Cartesian product.
 */
nb::object track_width(const nb::object& energy_MeV, const nb::object& material, const nb::object& model,
                       bool cartesian_product);

/**
 * @brief Radial dose distribution D(r) in Gy for a single ion.
 *
 * Unified dispatcher over the per-model functions in radial_dose.h:
 * (model="katz", target="point"/"site"/"extended"),
 * (model="cucinotta", target="point"/"extended") and
 * (model="geiss", target="extended") select the corresponding libamtrack
 * RDD model in AT_D_RDD_Gy (AT_RDD.h).
 *
 * Template only — not implemented yet.
 */
nb::object radial_dose(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                       const nb::object& material, const nb::object& model, const nb::object& target,
                       const nb::object& r_min_m, const nb::object& a0_m, const nb::object& d_min_Gy,
                       const nb::object& electron_range_model, const nb::object& stopping_power_source,
                       bool cartesian_product, bool allow_bethe_fallback);

#endif  // TRACK_RADIAL_H
