#ifndef ANGLE_DISTRIBUTION_H
#define ANGLE_DISTRIBUTION_H

#include <nanobind/nanobind.h>

namespace nb = nanobind;

nb::object angle_distribution(nb::object theta_rad,
                              double energy_MeV_u,
                              nb::object particle,
                              nb::object material,
                              double target_thickness_cm);

#endif