"""Tests for the track structure module.

`track_width` is implemented (it computes the maximum delta-electron range,
exactly like `stopping.electron_range`); `radial_dose` is still a skeleton
template raising NotImplementedError.
"""

import numpy as np
import pytest

import pyamtrack.materials
import pyamtrack.particles
import pyamtrack.stopping
import pyamtrack.track as track


def test_track_module_exposes_the_two_template_functions():
    assert callable(track.track_width)
    assert callable(track.radial_dose)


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


# --- track_width ---


def test_track_width_uses_electron_range_models():
    for model in ["tabata", "waligorski", pyamtrack.stopping.ElectronRangeModel.GEISS]:
        assert track.track_width(100.0, 1, model) == pytest.approx(pyamtrack.stopping.electron_range(100.0, 1, model))


def test_track_width_defaults_to_tabata():
    assert track.track_width(100.0) == pytest.approx(pyamtrack.stopping.electron_range(100.0, 1, "tabata"))


def test_track_width_rejects_invalid_models():
    with pytest.raises(ValueError):
        track.track_width(100.0, 1, "unknown")
    with pytest.raises((TypeError, ValueError)):
        track.track_width(100.0, 1, True)
    with pytest.raises((TypeError, ValueError)):
        track.track_width(100.0, 1, 99)


def test_track_width_supports_keyword_call_and_material_object():
    np.testing.assert_array_equal(
        track.track_width(100.0, pyamtrack.materials.water_liquid, "waligorski"),
        track.track_width(energy_MeV=100.0, material=1, model="waligorski"),
    )
    assert isinstance(track.track_width(100.0, 1, "waligorski"), float)


def test_track_width_accepts_sequences_and_cartesian_product():
    energies = [10.0, 100.0]
    models = ["waligorski", "edmund"]

    np.testing.assert_allclose(
        track.track_width(energies, 1, models),
        pyamtrack.stopping.electron_range(energies, 1, models),
    )
    assert track.track_width(100.0, 1, np.array([3, 6])).shape == (2,)

    cartesian = track.track_width(energies, 1, models, cartesian_product=True)
    assert cartesian.shape == (2, 2)
    np.testing.assert_allclose(
        cartesian,
        pyamtrack.stopping.electron_range(energies, 1, models, cartesian_product=True),
    )


@pytest.mark.parametrize("energy", [-1.0, np.nan, np.inf])
def test_track_width_rejects_invalid_energies(energy):
    with pytest.raises(ValueError, match="energy_MeV"):
        track.track_width(energy, 1, "waligorski")


@pytest.mark.parametrize("material", [0, 999, True])
def test_track_width_rejects_invalid_materials(material):
    with pytest.raises((TypeError, ValueError)):
        track.track_width(100.0, material, "waligorski")
