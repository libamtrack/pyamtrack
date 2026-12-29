#ifndef TRACK_RADIAL_H
#define TRACK_RADIAL_H

#include <nanobind/nanobind.h>

namespace nb = nanobind;

// Track structure module — clean-slate skeleton.
//
// This module is intentionally empty of implementation: the declarations
// and bindings below are templates for the two functions listed in the
// libamtrack porting-status documentation ("Track Structure Models").
// The API design (argument names, model/target selection, parameter
// handling, broadcasting) is to be decided and implemented from scratch
// on top of these templates; both functions currently raise
// NotImplementedError (see track_radial.cpp).
//
// TODO(design): finalize the signatures below before implementing:
//   - how the radial dose model family and target are selected
//     (e.g. model="katz"/"geiss"/"cucinotta", target="point"/"site"/"extended"),
//   - how model-specific parameters (r_min_m, a0_m, d_min_Gy) are passed,
//   - which electron range models each family accepts,
//   - stopping-power source handling and broadcasting rules.

/**
 * @brief Maximum delta-electron range (track width) in meters.
 *
 * Template only — not implemented yet.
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
