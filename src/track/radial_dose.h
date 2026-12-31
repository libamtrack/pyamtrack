#ifndef TRACK_RADIAL_DOSE_H
#define TRACK_RADIAL_DOSE_H

#include <nanobind/nanobind.h>

namespace nb = nanobind;

/**
 * @brief Radial dose models, matching the libamtrack RDD model codes
 * (AT_RDD.h).
 *
 * Only the six analytical models are exposed; RDD_Test (1) and
 * RDD_RadicalDiffusion (8) are not. Values accepted by the unified
 * radial_dose(model=...) dispatcher in track_radial.h.
 */
enum class RadialDoseModel : int {
  KatzPoint = 2,
  Geiss = 3,
  KatzSite = 4,
  CucinottaPoint = 5,
  KatzExtendedTarget = 6,
  CucinottaExtendedTarget = 7,
};

/**
 * @brief Radial dose distribution functions (track structure module).
 *
 * One function per libamtrack RDD model, all wrapping AT_D_RDD_Gy
 * (AT_RDD.h) with a fixed model code:
 *   - radial_dose_katz_point: RDD_KatzPoint (r_min_m, d_min_Gy)
 *   - radial_dose_geiss: RDD_Geiss (a0_m)
 *   - radial_dose_katz_site: RDD_KatzSite (a0_m, d_min_Gy)
 *   - radial_dose_cucinotta_point: RDD_CucinottaPoint (r_min_m, d_min_Gy)
 *   - radial_dose_katz_extended_target: RDD_KatzExtTarget (r_min_m, a0_m, d_min_Gy)
 *   - radial_dose_cucinotta_extended_target: RDD_CucinottaExtTarget
 *     (r_min_m, a0_m, d_min_Gy)
 *
 * The unified radial_dose() in track_radial.h dispatches to these models by
 * (model family, target). All functions share one implementation in
 * radial_dose.cpp (parameter handling, radius/configuration broadcasting,
 * stopping-power source resolution, AT_D_RDD_Gy evaluation) behind thin
 * per-model wrappers, in the same way as mass_stopping_power() /
 * stopping_power() in the stopping module share evaluate_stopping_power().
 *
 * Common argument conventions for every function below:
 *   - radius_m is the result axis: scalar input drops the axis, a sequence
 *     appends it as the last dimension.
 *   - energy_MeV_u, particle, material and electron_range_model define
 *     evaluated configurations and follow elementwise / Cartesian-product
 *     broadcasting.
 *   - The model-specific parameters (r_min_m, a0_m, d_min_Gy, as applicable
 *     per function) are explicit arguments whose defaults are the libamtrack
 *     default values. In the unified radial_dose() they default to None,
 *     meaning the selected model's libamtrack default.
 *   - electron_range_model=None selects the family default ("waligorski"
 *     for Katz, "tabata" for Cucinotta, "geiss" for Geiss); the Katz models
 *     accept only "butts_katz", "waligorski" and "edmund".
 *   - stopping_power_source selects the stopping-power data source
 *     ("default", "bethe", "pstar", "icru", or a StoppingPowerSource
 *     value), resolved per configuration against allow_bethe_fallback.
 */

/**
 * @brief Calculate radial dose distribution D(r) in Gy using Katz' point
 * target model.
 *
 * Wraps RDD_KatzPoint via AT_D_RDD_Gy from libamtrack.
 *
 * @param radius_m Distance from the particle path in meters; the result
 * axis (scalar drops the axis, sequence appends it last).
 * @param energy_MeV_u Kinetic energy per nucleon in MeV/u.
 * @param particle Particle (Ion).
 * @param material Material ID or Material object.
 * @param r_min_m Lower cutoff radius in meters. Default: 1e-10.
 * @param d_min_Gy Lower dose cutoff in Gy. Default: 1e-10.
 * @param electron_range_model Electron range model; None selects
 * "waligorski". Katz models only accept "butts_katz", "waligorski" and
 * "edmund".
 * @param stopping_power_source Stopping-power source ("default", "bethe",
 * "pstar" or "icru").
 * @param cartesian_product Combine sequence configuration axes by
 * Cartesian product instead of elementwise broadcasting.
 * @param allow_bethe_fallback Allow the Bethe formula when the selected
 * tabulated source does not cover a configuration.
 * @return Radial dose in Gy, as a float when all inputs are scalar.
 */
nb::object radial_dose_katz_point(const nb::object& radius_m, const nb::object& energy_MeV_u,
                                  const nb::object& particle, const nb::object& material, const nb::object& r_min_m,
                                  const nb::object& d_min_Gy, const nb::object& electron_range_model,
                                  const nb::object& stopping_power_source, bool cartesian_product,
                                  bool allow_bethe_fallback);

/**
 * @brief Calculate radial dose distribution D(r) in Gy using Geiss' model.
 *
 * Wraps RDD_Geiss via AT_D_RDD_Gy from libamtrack. In the unified
 * radial_dose() dispatcher this model is only available for
 * target="extended".
 *
 * @param radius_m Distance from the particle path in meters; the result
 * axis (scalar drops the axis, sequence appends it last).
 * @param energy_MeV_u Kinetic energy per nucleon in MeV/u.
 * @param particle Particle (Ion).
 * @param material Material ID or Material object.
 * @param a0_m Core radius parameter in meters. Default: 5e-8.
 * @param electron_range_model Electron range model; None selects "geiss".
 * @param stopping_power_source Stopping-power source ("default", "bethe",
 * "pstar" or "icru").
 * @param cartesian_product Combine sequence configuration axes by
 * Cartesian product instead of elementwise broadcasting.
 * @param allow_bethe_fallback Allow the Bethe formula when the selected
 * tabulated source does not cover a configuration.
 * @return Radial dose in Gy, as a float when all inputs are scalar.
 */
nb::object radial_dose_geiss(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                             const nb::object& material, const nb::object& a0_m, const nb::object& electron_range_model,
                             const nb::object& stopping_power_source, bool cartesian_product,
                             bool allow_bethe_fallback);

/**
 * @brief Calculate radial dose distribution averaged over a spherical
 * site using Katz' model.
 *
 * Wraps RDD_KatzSite via AT_D_RDD_Gy from libamtrack.
 *
 * @param radius_m Site radius in meters; the result axis (scalar drops
 * the axis, sequence appends it last).
 * @param energy_MeV_u Kinetic energy per nucleon in MeV/u.
 * @param particle Particle (Ion).
 * @param material Material ID or Material object.
 * @param a0_m Site radius parameter in meters. Default: 5e-8.
 * @param d_min_Gy Lower dose cutoff in Gy. Default: 1e-10.
 * @param electron_range_model Electron range model; None selects
 * "waligorski". Katz models only accept "butts_katz", "waligorski" and
 * "edmund".
 * @param stopping_power_source Stopping-power source ("default", "bethe",
 * "pstar" or "icru").
 * @param cartesian_product Combine sequence configuration axes by
 * Cartesian product instead of elementwise broadcasting.
 * @param allow_bethe_fallback Allow the Bethe formula when the selected
 * tabulated source does not cover a configuration.
 * @return Site-averaged radial dose in Gy, as a float when all inputs are
 * scalar.
 */
nb::object radial_dose_katz_site(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                                 const nb::object& material, const nb::object& a0_m, const nb::object& d_min_Gy,
                                 const nb::object& electron_range_model, const nb::object& stopping_power_source,
                                 bool cartesian_product, bool allow_bethe_fallback);

/**
 * @brief Calculate radial dose distribution D(r) in Gy using Cucinotta's
 * point target model.
 *
 * Wraps RDD_CucinottaPoint via AT_D_RDD_Gy from libamtrack.
 *
 * @param radius_m Distance from the particle path in meters; the result
 * axis (scalar drops the axis, sequence appends it last).
 * @param energy_MeV_u Kinetic energy per nucleon in MeV/u.
 * @param particle Particle (Ion).
 * @param material Material ID or Material object.
 * @param r_min_m Lower cutoff radius in meters. Default: 5e-11.
 * @param d_min_Gy Lower dose cutoff in Gy. Default: 1e-10.
 * @param electron_range_model Electron range model; None selects "tabata".
 * @param stopping_power_source Stopping-power source ("default", "bethe",
 * "pstar" or "icru").
 * @param cartesian_product Combine sequence configuration axes by
 * Cartesian product instead of elementwise broadcasting.
 * @param allow_bethe_fallback Allow the Bethe formula when the selected
 * tabulated source does not cover a configuration.
 * @return Radial dose in Gy, as a float when all inputs are scalar.
 */
nb::object radial_dose_cucinotta_point(const nb::object& radius_m, const nb::object& energy_MeV_u,
                                       const nb::object& particle, const nb::object& material,
                                       const nb::object& r_min_m, const nb::object& d_min_Gy,
                                       const nb::object& electron_range_model, const nb::object& stopping_power_source,
                                       bool cartesian_product, bool allow_bethe_fallback);

/**
 * @brief Calculate radial dose distribution D(r) in Gy using Katz'
 * extended target model.
 *
 * Wraps RDD_KatzExtTarget via AT_D_RDD_Gy from libamtrack.
 *
 * @param radius_m Distance from the particle path in meters; the result
 * axis (scalar drops the axis, sequence appends it last).
 * @param energy_MeV_u Kinetic energy per nucleon in MeV/u.
 * @param particle Particle (Ion).
 * @param material Material ID or Material object.
 * @param r_min_m Lower cutoff radius in meters. Default: 1e-10.
 * @param a0_m Core radius parameter in meters. Default: 1e-8.
 * @param d_min_Gy Lower dose cutoff in Gy. Default: 1e-10.
 * @param electron_range_model Electron range model; None selects
 * "waligorski". Katz models only accept "butts_katz", "waligorski" and
 * "edmund".
 * @param stopping_power_source Stopping-power source ("default", "bethe",
 * "pstar" or "icru").
 * @param cartesian_product Combine sequence configuration axes by
 * Cartesian product instead of elementwise broadcasting.
 * @param allow_bethe_fallback Allow the Bethe formula when the selected
 * tabulated source does not cover a configuration.
 * @return Radial dose in Gy, as a float when all inputs are scalar.
 */
nb::object radial_dose_katz_extended_target(const nb::object& radius_m, const nb::object& energy_MeV_u,
                                            const nb::object& particle, const nb::object& material,
                                            const nb::object& r_min_m, const nb::object& a0_m,
                                            const nb::object& d_min_Gy, const nb::object& electron_range_model,
                                            const nb::object& stopping_power_source, bool cartesian_product,
                                            bool allow_bethe_fallback);

/**
 * @brief Calculate radial dose distribution D(r) in Gy using Cucinotta's
 * extended target model.
 *
 * Wraps RDD_CucinottaExtTarget via AT_D_RDD_Gy from libamtrack.
 *
 * @param radius_m Distance from the particle path in meters; the result
 * axis (scalar drops the axis, sequence appends it last).
 * @param energy_MeV_u Kinetic energy per nucleon in MeV/u.
 * @param particle Particle (Ion).
 * @param material Material ID or Material object.
 * @param r_min_m Lower cutoff radius in meters. Default: 5e-11.
 * @param a0_m Core radius parameter in meters. Default: 1e-8.
 * @param d_min_Gy Lower dose cutoff in Gy. Default: 1e-10.
 * @param electron_range_model Electron range model; None selects "tabata".
 * @param stopping_power_source Stopping-power source ("default", "bethe",
 * "pstar" or "icru").
 * @param cartesian_product Combine sequence configuration axes by
 * Cartesian product instead of elementwise broadcasting.
 * @param allow_bethe_fallback Allow the Bethe formula when the selected
 * tabulated source does not cover a configuration.
 * @return Radial dose in Gy, as a float when all inputs are scalar.
 */
nb::object radial_dose_cucinotta_extended_target(const nb::object& radius_m, const nb::object& energy_MeV_u,
                                                 const nb::object& particle, const nb::object& material,
                                                 const nb::object& r_min_m, const nb::object& a0_m,
                                                 const nb::object& d_min_Gy, const nb::object& electron_range_model,
                                                 const nb::object& stopping_power_source, bool cartesian_product,
                                                 bool allow_bethe_fallback);

#endif  // TRACK_RADIAL_DOSE_H
