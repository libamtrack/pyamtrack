#ifndef ENERGY_LOSS_DISTRIBUTION_H
#define ENERGY_LOSS_DISTRIBUTION_H

#include <nanobind/nanobind.h>

namespace nb = nanobind;

nb::object energy_loss_distribution(nb::object energy_loss_keV,
                                    double energy_MeV_u,
                                    nb::object particle,
                                    nb::object material,
                                    double slab_thickness_um);

#endif