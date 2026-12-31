#include "radial_dose.h"

#include <string>

namespace {

// Outline-stage stubs: replace with thin wrappers over the shared
// radial-dose implementation (one ModelSpec per function, all evaluating
// through the libamtrack AT_D_RDD_Gy dispatcher in AT_RDD.h).
[[noreturn]] void throw_not_implemented(const char* function_name) {
  PyErr_SetString(
      PyExc_NotImplementedError,
      (std::string("track.") + function_name + " is a skeleton template and is not implemented yet").c_str());
  throw nb::python_error();
}

}  // namespace

nb::object radial_dose_katz_point(const nb::object&, const nb::object&, const nb::object&, const nb::object&,
                                  const nb::object&, const nb::object&, const nb::object&, const nb::object&, bool,
                                  bool) {
  throw_not_implemented("radial_dose_katz_point");
}

nb::object radial_dose_geiss(const nb::object&, const nb::object&, const nb::object&, const nb::object&,
                             const nb::object&, const nb::object&, const nb::object&, bool, bool) {
  throw_not_implemented("radial_dose_geiss");
}

nb::object radial_dose_katz_site(const nb::object&, const nb::object&, const nb::object&, const nb::object&,
                                 const nb::object&, const nb::object&, const nb::object&, const nb::object&, bool,
                                 bool) {
  throw_not_implemented("radial_dose_katz_site");
}

nb::object radial_dose_cucinotta_point(const nb::object&, const nb::object&, const nb::object&, const nb::object&,
                                       const nb::object&, const nb::object&, const nb::object&, const nb::object&, bool,
                                       bool) {
  throw_not_implemented("radial_dose_cucinotta_point");
}

nb::object radial_dose_katz_extended_target(const nb::object&, const nb::object&, const nb::object&, const nb::object&,
                                            const nb::object&, const nb::object&, const nb::object&, const nb::object&,
                                            const nb::object&, bool, bool) {
  throw_not_implemented("radial_dose_katz_extended_target");
}

nb::object radial_dose_cucinotta_extended_target(const nb::object&, const nb::object&, const nb::object&,
                                                 const nb::object&, const nb::object&, const nb::object&,
                                                 const nb::object&, const nb::object&, const nb::object&, bool, bool) {
  throw_not_implemented("radial_dose_cucinotta_extended_target");
}
