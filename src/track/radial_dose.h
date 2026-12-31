#ifndef TRACK_RADIAL_DOSE_H
#define TRACK_RADIAL_DOSE_H

#include <nanobind/nanobind.h>

namespace nb = nanobind;

/**
 * @brief Radial dose distribution functions (track structure module).
 *
 * One function per libamtrack RDD model, all wrapping the AT_D_RDD_Gy
 * dispatcher (AT_RDD.h) with a fixed model code:
 *   - radial_dose_katz_point: RDD_KatzPoint (r_min_m, d_min_Gy)
 *   - radial_dose_geiss: RDD_Geiss (a0_m)
 *   - radial_dose_katz_site: RDD_KatzSite (a0_m, d_min_Gy)
 *   - radial_dose_cucinotta_point: RDD_CucinottaPoint (r_min_m, d_min_Gy)
 *   - radial_dose_katz_extended_target: RDD_KatzExtTarget (r_min_m, a0_m, d_min_Gy)
 *   - radial_dose_cucinotta_extended_target: RDD_CucinottaExtTarget
 *     (r_min_m, a0_m, d_min_Gy)
 *
 * The unified radial_dose() in track_radial.h dispatches to these models by
 * (model family, target); see select_model() there once implemented.
 *
 * Outline stage: all functions below are templates that raise
 * NotImplementedError. The shared implementation (parameter handling,
 * radius/configuration broadcasting, stopping-power source resolution,
 * AT_D_RDD_Gy evaluation) is to be built once in radial_dose.cpp behind
 * these thin per-model wrappers.
 *
 * Common argument conventions for every function below:
 *   - radius_m is the result axis: scalar input drops the axis, a sequence
 *     appends it as the last dimension.
 *   - energy_MeV_u, particle, material and electron_range_model define
 *     evaluated configurations and follow elementwise / Cartesian-product
 *     broadcasting.
 *   - The model-specific parameters (r_min_m, a0_m, d_min_Gy, as applicable
 *     per function) are explicit keyword arguments; None selects the
 *     libamtrack default for the selected model.
 *   - electron_range_model=None selects the family default ("waligorski"
 *     for Katz, "tabata" for Cucinotta, "geiss" for Geiss); the Katz models
 *     accept only "butts_katz", "waligorski" and "edmund".
 *   - stopping_power_source selects the stopping-power data source
 *     ("default", "bethe", "pstar", "icru", or ID 0-3), resolved per
 *     configuration against allow_bethe_fallback.
 */

/// Katz point target RDD (RDD_KatzPoint). Parameters: r_min_m, d_min_Gy.
/// Template only — raises NotImplementedError until implemented.
nb::object radial_dose_katz_point(const nb::object& radius_m, const nb::object& energy_MeV_u,
                                  const nb::object& particle, const nb::object& material, const nb::object& r_min_m,
                                  const nb::object& d_min_Gy, const nb::object& electron_range_model,
                                  const nb::object& stopping_power_source, bool cartesian_product,
                                  bool allow_bethe_fallback);

/// Geiss RDD (RDD_Geiss). Parameters: a0_m.
/// Template only — raises NotImplementedError until implemented.
nb::object radial_dose_geiss(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                             const nb::object& material, const nb::object& a0_m, const nb::object& electron_range_model,
                             const nb::object& stopping_power_source, bool cartesian_product,
                             bool allow_bethe_fallback);

/// Katz site RDD (RDD_KatzSite, after Edmund et al. 2007).
/// Parameters: a0_m, d_min_Gy.
/// Template only — raises NotImplementedError until implemented.
nb::object radial_dose_katz_site(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                                 const nb::object& material, const nb::object& a0_m, const nb::object& d_min_Gy,
                                 const nb::object& electron_range_model, const nb::object& stopping_power_source,
                                 bool cartesian_product, bool allow_bethe_fallback);

/// Cucinotta point target RDD (RDD_CucinottaPoint).
/// Parameters: r_min_m, d_min_Gy.
/// Template only — raises NotImplementedError until implemented.
nb::object radial_dose_cucinotta_point(const nb::object& radius_m, const nb::object& energy_MeV_u,
                                       const nb::object& particle, const nb::object& material,
                                       const nb::object& r_min_m, const nb::object& d_min_Gy,
                                       const nb::object& electron_range_model, const nb::object& stopping_power_source,
                                       bool cartesian_product, bool allow_bethe_fallback);

/// Katz extended target RDD (RDD_KatzExtTarget).
/// Parameters: r_min_m, a0_m, d_min_Gy.
/// Template only — raises NotImplementedError until implemented.
nb::object radial_dose_katz_extended_target(const nb::object& radius_m, const nb::object& energy_MeV_u,
                                            const nb::object& particle, const nb::object& material,
                                            const nb::object& r_min_m, const nb::object& a0_m,
                                            const nb::object& d_min_Gy, const nb::object& electron_range_model,
                                            const nb::object& stopping_power_source, bool cartesian_product,
                                            bool allow_bethe_fallback);

/// Cucinotta extended target RDD (RDD_CucinottaExtTarget).
/// Parameters: r_min_m, a0_m, d_min_Gy.
/// Template only — raises NotImplementedError until implemented.
nb::object radial_dose_cucinotta_extended_target(const nb::object& radius_m, const nb::object& energy_MeV_u,
                                                 const nb::object& particle, const nb::object& material,
                                                 const nb::object& r_min_m, const nb::object& a0_m,
                                                 const nb::object& d_min_Gy, const nb::object& electron_range_model,
                                                 const nb::object& stopping_power_source, bool cartesian_product,
                                                 bool allow_bethe_fallback);

#endif  // TRACK_RADIAL_DOSE_H
