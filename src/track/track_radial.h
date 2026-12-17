#ifndef TRACK_RADIAL_H
#define TRACK_RADIAL_H

#include <nanobind/nanobind.h>

namespace nb = nanobind;

// TODO: The radial-dose functions (point_target, site_target, extended_target,
// katz_point, geiss, katz_site, cucinotta_point, katz_extended_target,
// cucinotta_extended_target) are temporarily not declared or bound while the
// track-width functions below are implemented. Re-add their declarations here
// and bindings in track_bindings.cpp when their implementation lands.

/**
 * @brief Calculate the maximum delta-electron range (track width) in meters.
 *
 * @param energy_MeV        Kinetic energy per nucleon in MeV/u (scalar, list, or NumPy array).
 * @param material          Material ID or Material object (scalar or sequence).
 * @param model             Electron range model (ElectronRangeModel, name, or ID; scalar or sequence).
 * @param cartesian_product Whether energy/material/model are combined as a Cartesian product.
 */
nb::object track_width(const nb::object& energy_MeV, const nb::object& material, const nb::object& model,
                       bool cartesian_product);

/**
 * @brief Track width for the point target.
 *
 * Same signature and semantics as track_width(), except that `model` has no
 * default and must be a Katz-compatible electron range model
 * ("butts_katz", "waligorski", or "edmund"). The track width itself does not
 * depend on the target; incompatible models raise a ValueError.
 */
nb::object point_track_width(const nb::object& energy_MeV, const nb::object& material, const nb::object& model,
                             bool cartesian_product);

/**
 * @brief Track width for the site target.
 *
 * Same signature and semantics as point_track_width().
 */
nb::object site_track_width(const nb::object& energy_MeV, const nb::object& material, const nb::object& model,
                            bool cartesian_product);

/**
 * @brief Track width for the extended target.
 *
 * Same signature and semantics as point_track_width().
 */
nb::object extended_track_width(const nb::object& energy_MeV, const nb::object& material, const nb::object& model,
                                bool cartesian_product);

#endif  // TRACK_RADIAL_H
