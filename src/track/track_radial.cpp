#include "track_radial.h"

#include <string>

namespace {

// Skeleton stubs: replace with real implementations designed from scratch
// (see the TODOs in track_radial.h). libamtrack entry points planned for
// the implementation:
//   - track_width:  AT_max_electron_range_m (AT_ElectronRange.h)
//   - radial_dose:  AT_D_RDD_Gy dispatcher (AT_RDD.h)
[[noreturn]] void throw_not_implemented(const char* function_name) {
  PyErr_SetString(
      PyExc_NotImplementedError,
      (std::string("track.") + function_name + " is a skeleton template and is not implemented yet").c_str());
  throw nb::python_error();
}

}  // namespace

nb::object track_width(const nb::object&, const nb::object&, const nb::object&, bool) {
  throw_not_implemented("track_width");
}

nb::object radial_dose(const nb::object&, const nb::object&, const nb::object&, const nb::object&, const nb::object&,
                       const nb::object&, const nb::object&, const nb::object&, const nb::object&, bool, bool) {
  throw_not_implemented("radial_dose");
}
