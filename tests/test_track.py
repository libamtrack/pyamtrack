"""Template tests for the track structure module.

The module is a clean-slate skeleton: only the two functions from the
libamtrack porting-status documentation are bound (`track_width` and
`radial_dose`), and both raise NotImplementedError. These tests pin that
starting point; replace/extend them as the module is designed and
implemented from scratch.
"""

import pytest

import pyamtrack.particles
import pyamtrack.track as track


def test_track_module_exposes_the_two_template_functions():
    assert callable(track.track_width)
    assert callable(track.radial_dose)


def test_track_width_template_is_not_implemented_yet():
    with pytest.raises(NotImplementedError):
        track.track_width(100.0)


def test_radial_dose_template_is_not_implemented_yet():
    with pytest.raises(NotImplementedError):
        track.radial_dose(1e-8, 100.0, pyamtrack.particles.proton)


def test_no_legacy_track_functions_are_exposed():
    legacy_names = [
        "point_track_width",
        "site_track_width",
        "extended_track_width",
        "point_target",
        "site_target",
        "extended_target",
        "katz_point",
        "katz_site",
        "katz_extended_target",
        "geiss",
        "cucinotta_point",
        "cucinotta_extended_target",
        "RadialDoseDistributionModel",
    ]
    for name in legacy_names:
        assert not hasattr(track, name), name
