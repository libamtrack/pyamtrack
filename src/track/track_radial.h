#ifndef TRACK_RADIAL_H
#define TRACK_RADIAL_H

#include <nanobind/nanobind.h>

namespace nb = nanobind;

// Track structure module — the two functions listed in the libamtrack
// porting-status documentation ("Track Structure Models").
//
// track_width is implemented (it wraps AT_max_electron_range_m directly).
// radial_dose is still a skeleton template: its declaration below is a
// template currently raising NotImplementedError (see track_radial.cpp).
//
// TODO(design): finalize the radial_dose signature before implementing:
//   - how the radial dose model family and target are selected
//     (e.g. model="katz"/"geiss"/"cucinotta", target="point"/"site"/"extended"),
//   - how model-specific parameters (r_min_m, a0_m, d_min_Gy) are passed,
//   - which electron range models each family accepts,
//   - stopping-power source handling and broadcasting rules.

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
 * Template only — not implemented yet.
 */
nb::object radial_dose(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                       const nb::object& material, const nb::object& model, const nb::object& target,
                       const nb::object& rdd_parameters, const nb::object& electron_range_model,
                       const nb::object& source, bool cartesian_product, bool allow_bethe_fallback);

#endif  // TRACK_RADIAL_H
