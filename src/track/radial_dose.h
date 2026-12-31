#ifndef RADIAL_DOSE_H
#define RADIAL_DOSE_H

#include <nanobind/nanobind.h>

namespace nb = nanobind;

/**
 * @brief Radial dose models, matching the libamtrack RDD model codes
 * (AT_RDD.h).
 *
 * Only the six analytical models are exposed; RDD_Test (1) and
 * RDD_RadicalDiffusion (8) are not. Values accepted by the unified
 * radial_dose(model=...) dispatcher declared below.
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
 * The unified radial_dose() declared below dispatches to these models by
 * its RadialDoseModel value. All functions share one implementation in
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
 *     Exception: radial_dose_katz_point and
 *     radial_dose_katz_extended_target do not depend on the stopping
 *     power in libamtrack (their normalization uses no LET), so no
 *     tabulated coverage is required for them: stopping_power_source is
 *     only validated and allow_bethe_fallback has no effect.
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
 * @param d_min_Gy Lower dose floor in Gy; positive doses below it are
 * raised to d_min_Gy (a computed dose of exactly 0 stays 0). Default: 1e-10.
 * @param electron_range_model Electron range model; None selects
 * "waligorski". Katz models only accept "butts_katz", "waligorski" and
 * "edmund".
 * @param stopping_power_source Stopping-power source ("default", "bethe",
 * "pstar" or "icru"). Validated, but without effect for this model: the
 * dose does not depend on the stopping power, so no tabulated coverage
 * is required.
 * @param cartesian_product Combine sequence configuration axes by
 * Cartesian product instead of elementwise broadcasting.
 * @param allow_bethe_fallback Allow the Bethe formula when the selected
 * tabulated source does not cover a configuration. No effect for this
 * model.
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
 * radial_dose() dispatcher this model is selected with
 * model=RadialDoseModel::Geiss.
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
 * @param radius_m Distance from the particle path in meters; the result
 * axis (scalar drops the axis, sequence appends it last).
 * @param energy_MeV_u Kinetic energy per nucleon in MeV/u.
 * @param particle Particle (Ion).
 * @param material Material ID or Material object.
 * @param a0_m Site radius parameter in meters. Default: 5e-8. Must be
 * below the maximum electron range for the configuration (energy,
 * material and electron_range_model dependent); otherwise the outer
 * shell [a0_m, r_max] is empty and a ValueError is raised.
 * @param d_min_Gy Lower dose floor in Gy; positive doses below it are
 * raised to d_min_Gy (a computed dose of exactly 0 stays 0). Default: 1e-10.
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
 * @param d_min_Gy Lower dose floor in Gy; positive doses below it are
 * raised to d_min_Gy (a computed dose of exactly 0 stays 0). Default: 1e-10.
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
 * @param d_min_Gy Lower dose floor in Gy; positive doses below it are
 * raised to d_min_Gy (a computed dose of exactly 0 stays 0). Default: 1e-10.
 * @param electron_range_model Electron range model; None selects
 * "waligorski". Katz models only accept "butts_katz", "waligorski" and
 * "edmund".
 * @param stopping_power_source Stopping-power source ("default", "bethe",
 * "pstar" or "icru"). Validated, but without effect for this model: the
 * dose does not depend on the stopping power, so no tabulated coverage
 * is required.
 * @param cartesian_product Combine sequence configuration axes by
 * Cartesian product instead of elementwise broadcasting.
 * @param allow_bethe_fallback Allow the Bethe formula when the selected
 * tabulated source does not cover a configuration. No effect for this
 * model.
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
 * @param d_min_Gy Lower dose floor in Gy; positive doses below it are
 * raised to d_min_Gy (a computed dose of exactly 0 stays 0). Default: 1e-10.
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

/**
 * @brief Radial dose distribution D(r) in Gy for a single ion.
 *
 * Unified dispatcher over the per-model functions above: the
 * RadialDoseModel value passed as model selects the corresponding
 * libamtrack RDD model in AT_D_RDD_Gy (AT_RDD.h). The enum fully
 * determines the target, so there is no target argument. As decided:
 *   - model is a RadialDoseModel enum value (default KATZ_POINT);
 *     string/int models are rejected with TypeError;
 *   - model-specific parameters are explicit keyword arguments (r_min_m,
 *     a0_m, d_min_Gy as applicable per model; None means the libamtrack
 *     default, and parameters the selected model does not use must be
 *     left at None);
 *   - the Katz models accept only the electron range models "butts_katz",
 *     "waligorski" and "edmund" (electron_range_model=None selects the
 *     family default);
 *   - energy/particle/material/electron_range_model configurations follow
 *     elementwise or Cartesian-product broadcasting, with radius_m as the
 *     trailing result axis; stopping_power_source selects the
 *     stopping-power data source per configuration (with
 *     allow_bethe_fallback), except for KATZ_POINT and
 *     KATZ_EXTENDED_TARGET, whose doses do not depend on the stopping
 *     power: for them the source is only validated (no tabulated
 *     coverage required) and allow_bethe_fallback has no effect.
 *   - giving inner_radius_m (only in this unified dispatcher, not in
 *     the per-model functions) returns the dose averaged over the shell
 *     [inner_radius_m, radius_m] instead of the point dose at radius_m;
 *     radius_m is then the outer radius. Only KATZ_POINT, GEISS and
 *     CUCINOTTA_POINT support shell averaging (libamtrack provides
 *     shell-averaged kernels for them); the other models raise
 *     NotImplementedError.
 *
 * @param radius_m Distance from the particle path in meters; the result
 * axis (scalar drops the axis, sequence appends it last).
 * @param energy_MeV_u Kinetic energy per nucleon in MeV/u.
 * @param particle Particle (Ion).
 * @param material Material ID or Material object.
 * @param model Radial dose model (RadialDoseModel enum value; strings
 * and integers are rejected). Default: RadialDoseModel::KatzPoint.
 * @param r_min_m Lower cutoff radius in meters; None selects the
 * selected model's libamtrack default.
 * @param a0_m Core/site radius parameter in meters; None selects the
 * selected model's libamtrack default.
 * @param d_min_Gy Lower dose floor in Gy; positive doses below it are
 * raised to d_min_Gy (a computed dose of exactly 0 stays 0); None selects
 * 1e-10.
 * @param inner_radius_m Inner radius of the averaged shell in meters;
 * when given, the dose averaged over [inner_radius_m, radius_m]
 * (radius_m is the outer radius) is returned instead of the point dose.
 * None (default) selects point dose. When given it must be positive,
 * below every radius_m (outer radius) and within the maximum electron
 * range for every configuration; for KATZ_POINT and CUCINOTTA_POINT it
 * must also be at least r_min_m.
 * @param electron_range_model Electron range model; None selects the
 * selected model's default.
 * @param stopping_power_source Stopping-power source ("default", "bethe",
 * "pstar" or "icru"). Validated, but without effect for the KATZ_POINT
 * and KATZ_EXTENDED_TARGET models (no tabulated coverage required).
 * @param cartesian_product Combine sequence configuration axes by
 * Cartesian product instead of elementwise broadcasting.
 * @param allow_bethe_fallback Allow the Bethe formula when the selected
 * tabulated source does not cover a configuration. No effect for the
 * KATZ_POINT and KATZ_EXTENDED_TARGET models.
 * @return Radial dose in Gy, as a float when all inputs are scalar.
 * @throws nb::type_error On unsupported argument types.
 * @throws std::invalid_argument On invalid values.
 * @throws nb::python_error NotImplementedError when inner_radius_m is
 * given for a model without a shell-averaged kernel.
 */
nb::object radial_dose(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                       const nb::object& material, const nb::object& model, const nb::object& r_min_m,
                       const nb::object& a0_m, const nb::object& d_min_Gy, const nb::object& inner_radius_m,
                       const nb::object& electron_range_model, const nb::object& stopping_power_source,
                       bool cartesian_product, bool allow_bethe_fallback);

#endif  // RADIAL_DOSE_H
