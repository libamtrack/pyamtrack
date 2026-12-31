"""Tests for the track structure module.

`track_width` computes the maximum delta-electron range (exactly like
`stopping.electron_range`). The radial dose functions — one per libamtrack
model (radial_dose_katz_point, radial_dose_geiss, radial_dose_katz_site,
radial_dose_cucinotta_point, radial_dose_katz_extended_target,
radial_dose_cucinotta_extended_target) plus the unified
`radial_dose(model, target)` dispatcher — wrap libamtrack's AT_D_RDD_Gy.
"""

import numpy as np
import pytest

import pyamtrack.materials
import pyamtrack.particles
import pyamtrack.stopping
import pyamtrack.track as track

PROTON = pyamtrack.particles.proton
CARBON = pyamtrack.particles.from_string("12C")
RADII_M = np.logspace(-10, -4, 7)

RADIAL_DOSE_FUNCTIONS = [
    "radial_dose_katz_point",
    "radial_dose_geiss",
    "radial_dose_katz_site",
    "radial_dose_cucinotta_point",
    "radial_dose_katz_extended_target",
    "radial_dose_cucinotta_extended_target",
]
KATZ_FUNCTIONS = [
    "radial_dose_katz_point",
    "radial_dose_katz_site",
    "radial_dose_katz_extended_target",
]
NON_KATZ_FUNCTIONS = [name for name in RADIAL_DOSE_FUNCTIONS if name not in KATZ_FUNCTIONS]

MODEL_PARAMETER_KWARGS = {
    "radial_dose_katz_point": ("r_min_m", "d_min_Gy"),
    "radial_dose_geiss": ("a0_m",),
    "radial_dose_katz_site": ("a0_m", "d_min_Gy"),
    "radial_dose_cucinotta_point": ("r_min_m", "d_min_Gy"),
    "radial_dose_katz_extended_target": ("r_min_m", "a0_m", "d_min_Gy"),
    "radial_dose_cucinotta_extended_target": ("r_min_m", "a0_m", "d_min_Gy"),
}

UNIFIED_COMBOS = [
    ("katz", "point", "radial_dose_katz_point"),
    ("katz", "site", "radial_dose_katz_site"),
    ("katz", "extended", "radial_dose_katz_extended_target"),
    ("cucinotta", "point", "radial_dose_cucinotta_point"),
    ("cucinotta", "extended", "radial_dose_cucinotta_extended_target"),
    ("geiss", "extended", "radial_dose_geiss"),
]


def call_model(name, radius=RADII_M, energy=100.0, particle=PROTON, **kwargs):
    return getattr(track, name)(radius, energy, particle, **kwargs)


def call_unified(model, target, radius=RADII_M, energy=100.0, particle=PROTON, **kwargs):
    return track.radial_dose(radius, energy, particle, model=model, target=target, **kwargs)


def test_track_module_exposes_track_width_and_radial_dose_functions():
    assert callable(track.track_width)
    assert callable(track.radial_dose)
    for name in RADIAL_DOSE_FUNCTIONS:
        assert callable(getattr(track, name)), name


def test_no_legacy_track_functions_are_exposed():
    legacy_names = [
        "point_track_width",
        "site_track_width",
        "extended_track_width",
        "point_target",
        "site_target",
        "extended_target",
        "katz_point",
        "geiss",
        "RadialDoseDistributionModel",
    ]
    for name in legacy_names:
        assert not hasattr(track, name), name


# --- radial dose: per-model functions ---


@pytest.mark.parametrize("name", RADIAL_DOSE_FUNCTIONS)
def test_radial_dose_returns_finite_non_negative_dose_per_radius(name):
    dose = call_model(name)

    assert isinstance(dose, np.ndarray)
    assert dose.shape == RADII_M.shape
    assert np.all(np.isfinite(dose))
    assert np.all(dose >= 0.0)
    assert dose[0] > dose[-1]


def default_model_parameters(name):
    """The literal default values of a per-model function's parameters."""
    defaults = {
        "r_min_m": 5e-11 if "cucinotta" in name else 1e-10,
        "a0_m": 1e-8 if name.endswith("extended_target") else 5e-8,
        "d_min_Gy": 1e-10,
    }
    return {key: defaults[key] for key in MODEL_PARAMETER_KWARGS[name]}


@pytest.mark.parametrize("name", RADIAL_DOSE_FUNCTIONS)
def test_radial_dose_supports_keyword_call(name):
    positional = call_model(name)
    model_parameters = default_model_parameters(name)
    keyword = getattr(track, name)(
        radius_m=RADII_M,
        energy_MeV_u=100.0,
        particle=PROTON,
        material=1,
        **model_parameters,
        electron_range_model=None,
        stopping_power_source="default",
        cartesian_product=False,
        allow_bethe_fallback=False,
    )

    np.testing.assert_array_equal(positional, keyword)


def test_katz_point_dose_falls_with_inverse_square_radius_near_the_path():
    dose = call_model("radial_dose_katz_point", radius=[1e-9, 1e-8])

    assert dose[0] / dose[1] == pytest.approx(100.0, rel=1e-3)


@pytest.mark.parametrize("name", RADIAL_DOSE_FUNCTIONS)
def test_scalar_radius_and_configuration_return_float(name):
    dose = call_model(name, radius=1e-8)

    assert isinstance(dose, float)
    assert dose == pytest.approx(call_model(name, radius=[1e-8])[0])


def test_radius_list_and_numpy_array_are_equivalent():
    np.testing.assert_array_equal(
        call_model("radial_dose_katz_point", radius=list(RADII_M)),
        call_model("radial_dose_katz_point"),
    )


def test_scalar_radius_drops_radius_axis_for_vector_configurations():
    dose = call_model("radial_dose_katz_point", radius=1e-8, energy=[10.0, 100.0])

    assert dose.shape == (2,)


def test_elementwise_configurations_add_leading_axis():
    energies = [10.0, 100.0]
    particles = [PROTON, CARBON]
    dose = call_model("radial_dose_katz_point", energy=energies, particle=particles)

    assert dose.shape == (2, RADII_M.size)
    for i, (energy, particle) in enumerate(zip(energies, particles)):
        np.testing.assert_allclose(dose[i], call_model("radial_dose_katz_point", energy=energy, particle=particle))


def test_elementwise_configurations_require_matching_lengths():
    with pytest.raises(ValueError):
        call_model("radial_dose_katz_point", energy=[10.0, 100.0], particle=[PROTON, CARBON, PROTON])


def test_cartesian_product_combines_configuration_arguments():
    energies = np.array([10.0, 100.0, 200.0])
    particles = [PROTON, CARBON]
    dose = call_model(
        "radial_dose_katz_point", energy=energies, particle=particles, cartesian_product=True
    )

    assert dose.shape == (3, 2, RADII_M.size)
    for i, energy in enumerate(energies):
        for j, particle in enumerate(particles):
            np.testing.assert_allclose(
                dose[i, j], call_model("radial_dose_katz_point", energy=energy, particle=particle)
            )


def test_material_object_matches_material_id():
    np.testing.assert_array_equal(
        call_model("radial_dose_geiss", material=pyamtrack.materials.water_liquid),
        call_model("radial_dose_geiss", material=1),
    )


@pytest.mark.parametrize("name", RADIAL_DOSE_FUNCTIONS)
def test_explicit_default_parameters_match_omitted_parameters(name):
    parameters = default_model_parameters(name)

    np.testing.assert_array_equal(
        call_model(name, **parameters),
        call_model(name),
    )


def test_model_parameters_change_the_result():
    default = call_model("radial_dose_geiss")
    wider_core = call_model("radial_dose_geiss", a0_m=1e-7)

    assert not np.allclose(default, wider_core)


@pytest.mark.parametrize(
    "parameters",
    [
        {"r_min_m": 0.0},
        {"r_min_m": -1e-10},
        {"r_min_m": np.nan},
        {"d_min_Gy": -1.0},
        {"a0_m": 0.0},
    ],
)
def test_model_parameters_reject_invalid_values(parameters):
    (parameter,) = parameters
    with pytest.raises(ValueError, match=parameter):
        call_model("radial_dose_katz_extended_target", **parameters)


def test_model_parameters_must_be_numbers():
    with pytest.raises(TypeError, match="r_min_m"):
        call_model("radial_dose_katz_point", r_min_m="small")


@pytest.mark.parametrize("name", KATZ_FUNCTIONS)
@pytest.mark.parametrize("er_model", ["tabata", "geiss", "scholz", pyamtrack.stopping.ElectronRangeModel.TABATA])
def test_katz_models_reject_incompatible_electron_range_models(name, er_model):
    with pytest.raises(ValueError, match="incompatible with electron_range_model"):
        call_model(name, electron_range_model=er_model)


@pytest.mark.parametrize("name", KATZ_FUNCTIONS)
@pytest.mark.parametrize("er_model", ["butts_katz", "waligorski", "edmund", 2])
def test_katz_models_accept_compatible_electron_range_models(name, er_model):
    dose = call_model(name, electron_range_model=er_model)

    assert np.all(np.isfinite(dose))
    assert np.any(dose > 0.0)


@pytest.mark.parametrize("name", NON_KATZ_FUNCTIONS)
def test_non_katz_models_accept_other_electron_range_models(name):
    dose = call_model(name, electron_range_model="scholz")

    assert np.all(np.isfinite(dose))


@pytest.mark.parametrize("er_model", ["unknown", 1, 99, True])
def test_invalid_electron_range_models_are_rejected(er_model):
    with pytest.raises((TypeError, ValueError)):
        call_model("radial_dose_geiss", electron_range_model=er_model)


@pytest.mark.parametrize("radius", [-1e-9, np.nan, np.inf])
def test_invalid_radii_are_rejected(radius):
    with pytest.raises(ValueError, match="radius_m"):
        call_model("radial_dose_katz_point", radius=[1e-9, radius])


def test_multidimensional_radius_array_is_rejected():
    with pytest.raises(ValueError, match="radius_m"):
        call_model("radial_dose_katz_point", radius=RADII_M.reshape(1, -1))


def test_radius_below_r_min_returns_zero_dose():
    assert call_model("radial_dose_katz_point", radius=1e-12) == 0.0


@pytest.mark.parametrize("energy", [0.0, -1.0, np.nan, np.inf, 1e6])
def test_invalid_energies_are_rejected(energy):
    with pytest.raises(ValueError, match="energy_MeV_u"):
        call_model("radial_dose_katz_point", energy=energy, stopping_power_source="bethe")


def test_pstar_rejects_energy_outside_table_range():
    with pytest.raises(ValueError, match="outside the PSTAR range"):
        call_model("radial_dose_katz_point", energy=20000.0, stopping_power_source="pstar")


def test_default_source_requires_bethe_fallback_outside_pstar_range():
    with pytest.raises(ValueError, match="Bethe fallback"):
        call_model("radial_dose_katz_point", energy=20000.0)

    np.testing.assert_allclose(
        call_model("radial_dose_katz_point", energy=20000.0, allow_bethe_fallback=True),
        call_model("radial_dose_katz_point", energy=20000.0, stopping_power_source="bethe"),
    )


def test_icru_rejects_unsupported_material():
    with pytest.raises(ValueError, match="ICRU"):
        call_model("radial_dose_katz_point", material=24, stopping_power_source="icru")


@pytest.mark.parametrize("particle", [1001, pyamtrack.particles.from_string("electron"), True])
def test_non_ion_particles_are_rejected(particle):
    with pytest.raises(TypeError):
        call_model("radial_dose_katz_point", particle=particle)


@pytest.mark.parametrize("material", [0, 999, True])
def test_invalid_materials_are_rejected(material):
    with pytest.raises((TypeError, ValueError)):
        call_model("radial_dose_katz_point", material=material)


# --- radial dose: unified radial_dose(model, target) ---


@pytest.mark.parametrize("model,target,name", UNIFIED_COMBOS)
def test_radial_dose_dispatches_to_the_per_model_functions(model, target, name):
    np.testing.assert_allclose(
        call_unified(model, target),
        call_model(name),
    )


def test_radial_dose_defaults_to_katz_point():
    np.testing.assert_array_equal(
        track.radial_dose(RADII_M, 100.0, PROTON),
        call_model("radial_dose_katz_point"),
    )


def test_radial_dose_model_and_target_names_are_case_insensitive():
    np.testing.assert_array_equal(
        call_unified("Katz", "POINT"),
        call_model("radial_dose_katz_point"),
    )


def test_radial_dose_rejects_unknown_model_and_target():
    with pytest.raises(ValueError, match="Unknown track model family"):
        call_unified("unknown", "point")
    with pytest.raises(ValueError, match="Unknown track target"):
        call_unified("katz", "unknown")
    with pytest.raises(TypeError):
        track.radial_dose(RADII_M, 100.0, PROTON, model=2)


@pytest.mark.parametrize("model,target", [("geiss", "point"), ("geiss", "site"), ("cucinotta", "site")])
def test_radial_dose_rejects_unimplemented_model_target_combinations(model, target):
    with pytest.raises(NotImplementedError):
        call_unified(model, target)


def test_radial_dose_rejects_parameters_the_selected_model_does_not_use():
    with pytest.raises(ValueError, match="a0_m"):
        call_unified("katz", "point", a0_m=1e-8)
    with pytest.raises(ValueError, match="r_min_m"):
        call_unified("geiss", "extended", r_min_m=1e-10)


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


def test_stopping_power_source_enum_is_accepted():
    expected = call_model("radial_dose_katz_point", stopping_power_source="bethe")
    actual = call_model(
        "radial_dose_katz_point",
        stopping_power_source=pyamtrack.stopping.StoppingPowerSource.BETHE,
    )
    np.testing.assert_array_equal(actual, expected)
