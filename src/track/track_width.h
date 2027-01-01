#ifndef TRACK_WIDTH_H
#define TRACK_WIDTH_H

#include <nanobind/nanobind.h>

namespace nb = nanobind;

/**
 * @brief Maximum delta-electron range (track width) in meters.
 *
 * Wraps AT_max_electron_range_m (AT_ElectronRange.h) — the same libamtrack
 * call as stopping.electron_range — exposed under the track module per the
 * libamtrack porting-status documentation ("Track Structure Models").
 * The total kinetic energy in MeV is converted to MeV/u internally
 * (using the particle) before the libamtrack call.
 *
 * @param energy_MeV        Total kinetic energy in MeV (scalar, list, or NumPy array).
 * @param particle          Ion object (or sequence of Ions).
 * @param material          Material ID or Material object (scalar or sequence).
 * @param model             Electron range model (ElectronRangeModel, name, or ID; scalar or sequence).
 * @param cartesian_product Whether energy/particle/material/model are combined as a Cartesian product.
 * @return Maximum electron range in meters, as a float when all inputs
 * are scalar.
 * @throws nb::type_error On unsupported argument types (e.g. particle is
 * not an Ion).
 * @throws std::invalid_argument On invalid values (e.g. unknown model
 * name, non-positive energy, unknown material ID).
 */
nb::object track_width(const nb::object& energy_MeV, const nb::object& particle, const nb::object& material,
                       const nb::object& model, bool cartesian_product);

#endif  // TRACK_WIDTH_H
