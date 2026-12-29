#ifndef TRACK_RADIAL_DOSE_H
#define TRACK_RADIAL_DOSE_H

#include <nanobind/nanobind.h>

namespace nb = nanobind;

/**
 * @brief Radial dose distribution functions (track structure module).
 *
 * These functions wrap the libamtrack AT_D_RDD_Gy dispatcher
 * (AT_RDD.h) and its model families: Katz point/site/extended target,
 * Geiss, and Cucinotta point/extended target.
 *
 * radius_m is the result axis: scalar input drops the axis, a sequence
 * appends it as the last dimension. energy_MeV_u, particle, material and
 * electron_range_model define evaluated configurations and follow the
 * usual elementwise / Cartesian-product broadcasting; with
 * shell_averaged (target functions only) radius_m holds shell boundaries
 * instead of radii.
 */

nb::object katz_point(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                      const nb::object& material, const nb::object& rdd_parameters,
                      const nb::object& electron_range_model, const nb::object& source, bool cartesian_product,
                      bool allow_bethe_fallback);

nb::object geiss(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                 const nb::object& material, const nb::object& rdd_parameters, const nb::object& electron_range_model,
                 const nb::object& source, bool cartesian_product, bool allow_bethe_fallback);

nb::object katz_site(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                     const nb::object& material, const nb::object& rdd_parameters,
                     const nb::object& electron_range_model, const nb::object& source, bool cartesian_product,
                     bool allow_bethe_fallback);

nb::object cucinotta_point(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                           const nb::object& material, const nb::object& rdd_parameters,
                           const nb::object& electron_range_model, const nb::object& source, bool cartesian_product,
                           bool allow_bethe_fallback);

nb::object katz_extended_target(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                                const nb::object& material, const nb::object& rdd_parameters,
                                const nb::object& electron_range_model, const nb::object& source,
                                bool cartesian_product, bool allow_bethe_fallback);

nb::object cucinotta_extended_target(const nb::object& radius_m, const nb::object& energy_MeV_u,
                                     const nb::object& particle, const nb::object& material,
                                     const nb::object& rdd_parameters, const nb::object& electron_range_model,
                                     const nb::object& source, bool cartesian_product, bool allow_bethe_fallback);

nb::object point_target(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                        const nb::object& material, const nb::object& model, const nb::object& rdd_parameters,
                        const nb::object& electron_range_model, const nb::object& source, bool cartesian_product,
                        bool allow_bethe_fallback, bool shell_averaged);

nb::object site_target(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                       const nb::object& material, const nb::object& model, const nb::object& rdd_parameters,
                       const nb::object& electron_range_model, const nb::object& source, bool cartesian_product,
                       bool allow_bethe_fallback, bool shell_averaged);

nb::object extended_target(const nb::object& radius_m, const nb::object& energy_MeV_u, const nb::object& particle,
                           const nb::object& material, const nb::object& model, const nb::object& rdd_parameters,
                           const nb::object& electron_range_model, const nb::object& source, bool cartesian_product,
                           bool allow_bethe_fallback, bool shell_averaged);

#endif  // TRACK_RADIAL_DOSE_H
