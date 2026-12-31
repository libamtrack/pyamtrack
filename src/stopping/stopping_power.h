#ifndef STOPPING_POWER_H
#define STOPPING_POWER_H

#include <nanobind/nanobind.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/vector.h>

#include "../materials/materials.h"
#include "../particles/particle_arguments.h"

namespace nb = nanobind;

/**
 * Stopping-power data source, matching libamtrack ids for Bethe / PSTAR / ICRU.
 *
 * Default is resolved per value: PSTAR when tabulated data cover the material
 * and energy (IDs 1-9), otherwise the analytical Bethe formula.
 */
enum class StoppingPowerSource { Default = 0, Bethe = 1, PSTAR = 2, ICRU = 3 };

/**
 * @brief Calculate mass stopping power in MeV*cm2/g.
 *
 * Wraps AT_Mass_Stopping_Power_E_MeV_single from libamtrack.
 *
 * Accepts scalar and sequence inputs. By default, sequence inputs are evaluated
 * elementwise; setting cartesian_product enables Cartesian-product evaluation.
 *
 * @param energy_MeV    Total kinetic energy in MeV. It is converted to MeV/u
 *                      internally for the stopping-power models.
 * @param particle      Particle object.
 * @param material      Material ID or Material object.
 * @param source        StoppingPowerSource enum or case-insensitive name
 *                      ("default", "bethe", "pstar", "icru").
 * @param cartesian_product  Whether to compute cartesian product over arguments.
 * @param allow_bethe_fallback  Whether to allow Bethe fallback when tabular data is requested but not available.
 *                      Explicitly requested Bethe is always allowed.
 * @param full_output  Whether to return a tuple of values and resolved source IDs.
 * @return              Mass stopping power in MeV*cm2/g.
 */
nb::object mass_stopping_power(const nb::object& energy_MeV, const nb::object& particle, const nb::object& material,
                               const nb::object& source, bool cartesian_product, bool allow_bethe_fallback,
                               bool full_output);

/**
 * @brief Calculate stopping power in keV/um.
 *
 * Wraps AT_Stopping_Power_E_MeV_single from libamtrack.
 *
 * @param energy_MeV    Total kinetic energy in MeV. It is converted to MeV/u
 *                      internally for the stopping-power models.
 * @param particle      Particle object.
 * @param material      Material ID or Material object.
 * @param source        StoppingPowerSource enum or case-insensitive name
 *                      ("default", "bethe", "pstar", "icru").
 * @param cartesian_product  Whether to compute cartesian product over arguments.
 * @param allow_bethe_fallback  Whether to allow Bethe fallback when tabular data is requested but not available.
 *                      Explicitly requested Bethe is always allowed.
 * @param full_output  Whether to return a tuple of values and resolved source IDs.
 * @return              Stopping power in keV/um.
 */
nb::object stopping_power(const nb::object& energy_MeV, const nb::object& particle, const nb::object& material,
                          const nb::object& source, bool cartesian_product, bool allow_bethe_fallback,
                          bool full_output);

long parse_stopping_power_source(const nb::object& source, const std::string& argument_name = "source");

// Scalar validator suitable for validate_vectorized_argument: accepts the
// same values as parse_stopping_power_source, reported under argument_name.
void validate_stopping_power_source_scalar(const nb::object& source, const std::string& argument_name);

// Vectorised counterpart of parse_stopping_power_source: lists and NumPy
// arrays are converted elementwise to source IDs (arrays keep their shape for
// Cartesian products; integer-dtype arrays are passed through unchanged);
// scalars become a single ID.
nb::object parse_stopping_power_source_argument(const nb::object& source,
                                                  const std::string& argument_name = "source");

long select_stopping_power_source(long source, long material_no, long particle_no);

#endif  // STOPPING_POWER_H
