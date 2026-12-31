"""Tests for the track structure module.

`track_width` is implemented (it computes the maximum delta-electron range,
exactly like `stopping.electron_range`). The radial dose functions — one per
libamtrack model (radial_dose_katz_point, radial_dose_geiss, radial_dose_katz_site, radial_dose_cucinotta_point,
radial_dose_katz_extended_target, radial_dose_cucinotta_extended_target) plus the unified
`radial_dose(model, target)` dispatcher — are outline-stage skeletons that
raise NotImplementedError.
"""

import numpy as np
import pytest

import pyamtrack.materials
import pyamtrack.particles
import pyamtrack.stopping
import pyamtrack.track as track


RADIAL_DOSE_FUNCTIONS = [
    "radial_dose_katz_point",
    "radial_dose_geiss",
    "radial_dose_katz_site",
    "radial_dose_cucinotta_point",
    "radial_dose_katz_extended_target",
    "radial_dose_cucinotta_extended_target",
]


def test_track_module_exposes_track_width_and_radial_dose_functions():
    assert callable(track.track_width)
    assert callable(track.radial_dose)
    for name in RADIAL_DOSE_FUNCTIONS:
        assert callable(getattr(track, name)), name


def test_radial_dose_template_is_not_implemented_yet():
    with pytest.raises(NotImplementedError):
        track.radial_dose(1e-8, 100.0, pyamtrack.particles.proton)


@pytest.mark.parametrize("name", RADIAL_DOSE_FUNCTIONS)
def test_per_model_radial_dose_templates_are_not_implemented_yet(name):
    with pytest.raises(NotImplementedError):
        getattr(track, name)(1e-8, 100.0, pyamtrack.particles.proton)


MODEL_PARAMETER_KWARGS = {
    "radial_dose_katz_point": ("r_min_m", "d_min_Gy"),
    "radial_dose_geiss": ("a0_m",),
    "radial_dose_katz_site": ("a0_m", "d_min_Gy"),
    "radial_dose_cucinotta_point": ("r_min_m", "d_min_Gy"),
    "radial_dose_katz_extended_target": ("r_min_m", "a0_m", "d_min_Gy"),
    "radial_dose_cucinotta_extended_target": ("r_min_m", "a0_m", "d_min_Gy"),
}


@pytest.mark.parametrize("name", RADIAL_DOSE_FUNCTIONS)
def test_per_model_radial_dose_templates_accept_the_outline_keyword_signature(name):
    # Pins the binding argument names/defaults: a keyword call (rather than
    # TypeError) must reach the NotImplementedError stub.
    model_parameters = {parameter: None for parameter in MODEL_PARAMETER_KWARGS[name]}
    with pytest.raises(NotImplementedError):
        getattr(track, name)(
            radius_m=1e-8,
            energy_MeV_u=100.0,
            particle=pyamtrack.particles.proton,
            material=1,
            **model_parameters,
            electron_range_model=None,
            stopping_power_source="default",
            cartesian_product=False,
            allow_bethe_fallback=False,
        )


def test_no_legacy_track_functions_are_exposed():
    legacy_names = [
        "point_track_width",
        "site_track_width",
        "extended_track_width",
        "point_target",
        "site_target",
        "extended_target",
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
