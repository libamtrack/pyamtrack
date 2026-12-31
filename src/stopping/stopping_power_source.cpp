#include "stopping_power.h"

extern "C" {
#include "AT_StoppingPower.h"
}

long select_stopping_power_source(long source, long material_no, long particle_no) {
  if (source != static_cast<long>(StoppingPowerSource::Default)) {
    return source;
  }

  if (material_no >= Water_Liquid && material_no <= Copper) {
    return static_cast<long>(StoppingPowerSource::PSTAR);
  }

  return static_cast<long>(StoppingPowerSource::Bethe);
}
