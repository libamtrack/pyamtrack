"""Tests for the track structure module.

`track_width` computes the maximum delta-electron range (exactly like
`stopping.electron_range`). The radial dose functions — one per libamtrack
model (radial_dose_katz_point, radial_dose_geiss, radial_dose_katz_site,
radial_dose_cucinotta_point, radial_dose_katz_extended_target,
radial_dose_cucinotta_extended_target) plus the unified
`radial_dose(model=...)` dispatcher — wrap libamtrack's AT_D_RDD_Gy.
The unified dispatcher additionally supports shell-averaged dose
(`inner_radius_m=...`) for KATZ_POINT, GEISS and CUCINOTTA_POINT via
libamtrack's shell-averaged kernels.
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
# Models whose dose actually depends on the stopping-power source passed to
# libamtrack. radial_dose_katz_point and radial_dose_katz_extended_target are
# the opposite: their libamtrack normalization uses no LET, so every source
# gives identical results and no tabulated coverage may be demanded of them.
STOPPING_POWER_SENSITIVE_FUNCTIONS = [
    "radial_dose_geiss",
    "radial_dose_katz_site",
    "radial_dose_cucinotta_point",
    "radial_dose_cucinotta_extended_target",
]
STOPPING_POWER_INSENSITIVE_FUNCTIONS = [
    "radial_dose_katz_point",
    "radial_dose_katz_extended_target",
]

MODEL_PARAMETER_KWARGS = {
    "radial_dose_katz_point": ("r_min_m", "d_min_Gy"),
    "radial_dose_geiss": ("a0_m",),
    "radial_dose_katz_site": ("a0_m", "d_min_Gy"),
    "radial_dose_cucinotta_point": ("r_min_m", "d_min_Gy"),
    "radial_dose_katz_extended_target": ("r_min_m", "a0_m", "d_min_Gy"),
    "radial_dose_cucinotta_extended_target": ("r_min_m", "a0_m", "d_min_Gy"),
}

UNIFIED_COMBOS = [
    (track.RadialDoseModel.KATZ_POINT, "radial_dose_katz_point"),
    (track.RadialDoseModel.KATZ_SITE, "radial_dose_katz_site"),
    (track.RadialDoseModel.KATZ_EXTENDED_TARGET, "radial_dose_katz_extended_target"),
    (track.RadialDoseModel.CUCINOTTA_POINT, "radial_dose_cucinotta_point"),
    (track.RadialDoseModel.CUCINOTTA_EXTENDED_TARGET, "radial_dose_cucinotta_extended_target"),
    (track.RadialDoseModel.GEISS, "radial_dose_geiss"),
]


def call_model(name, radius=RADII_M, energy=100.0, particle=PROTON, **kwargs):
    return getattr(track, name)(radius, energy, particle, **kwargs)


def call_unified(model, radius=RADII_M, energy=100.0, particle=PROTON, **kwargs):
    return track.radial_dose(radius, energy, particle, model=model, **kwargs)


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


def test_radius_tuple_is_rejected():
    # Only scalar, list and 1-D NumPy array radii are documented/accepted.
    with pytest.raises(TypeError, match="radius_m"):
        call_model("radial_dose_katz_point", radius=(1e-9, 1e-8))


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
    dose = call_model("radial_dose_katz_point", energy=energies, particle=particles, cartesian_product=True)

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


@pytest.mark.parametrize("name,parameters", MODEL_PARAMETER_KWARGS.items())
def test_per_model_parameters_reject_none(name, parameters):
    # The per-model defaults are literal numbers; None (which selects the
    # libamtrack default only in the unified radial_dose) raises TypeError.
    for parameter in parameters:
        with pytest.raises(TypeError):
            call_model(name, **{parameter: None})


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


@pytest.mark.parametrize(
    "name", [name for name, parameters in MODEL_PARAMETER_KWARGS.items() if "d_min_Gy" in parameters]
)
def test_d_min_gy_is_a_dose_floor_not_a_cutoff_to_zero(name):
    # libamtrack applies GSL_MAX(D, d_min_Gy) to positive doses: a dose below
    # the floor is raised to d_min_Gy, never reported as 0.
    unfloored = call_model(name, radius=1e-6, d_min_Gy=0.0)
    assert 0.0 < unfloored < 1.0

    assert call_model(name, radius=1e-6, d_min_Gy=1.0) == 1.0
    assert call_model(name, radius=1e-6) == pytest.approx(unfloored)

    # A computed dose of exactly 0 (beyond the track width) is not floored.
    assert call_model(name, radius=1e-3, d_min_Gy=1.0) == 0.0


def test_d_min_gy_floor_applies_through_unified_radial_dose():
    assert call_unified(track.RadialDoseModel.KATZ_POINT, radius=1e-6, d_min_Gy=1.0) == 1.0


@pytest.mark.parametrize("energy", [0.0, -1.0, np.nan, np.inf, 1e6])
def test_invalid_energies_are_rejected(energy):
    with pytest.raises(ValueError, match="energy_MeV_u"):
        call_model("radial_dose_katz_point", energy=energy, stopping_power_source="bethe")


def test_radial_dose_katz_site_rejects_a0_not_below_electron_range():
    # The waligorski electron range in water at 0.1 MeV/u is ~1.17e-8 m,
    # below the default a0_m=5e-8 m: the outer shell [a0_m, r_max] is empty.
    with pytest.raises(ValueError, match="must exceed a0_m") as excinfo:
        call_model("radial_dose_katz_site", radius=1e-9, energy=0.1, allow_bethe_fallback=True)

    message = str(excinfo.value)
    assert "energy_MeV_u=0.1" in message
    assert "a0_m=5e-08" in message
    assert "1.16663e-08" in message


def test_radial_dose_katz_site_a0_below_electron_range_succeeds_at_low_energy():
    dose = call_model("radial_dose_katz_site", radius=1e-9, energy=0.1, a0_m=1e-8, allow_bethe_fallback=True)
    assert np.isfinite(dose)
    assert dose > 0.0

    # Still above the ~1.17e-8 m range, so still rejected.
    with pytest.raises(ValueError, match="must exceed a0_m"):
        call_model("radial_dose_katz_site", radius=1e-9, energy=0.1, a0_m=2e-8, allow_bethe_fallback=True)


def test_radial_dose_katz_site_low_energy_failure_names_offending_configuration():
    with pytest.raises(ValueError, match="must exceed a0_m") as excinfo:
        call_model("radial_dose_katz_site", radius=1e-9, energy=[1.0, 0.1], allow_bethe_fallback=True)

    assert "energy_MeV_u=0.1" in str(excinfo.value)


def test_radial_dose_katz_site_electron_range_check_applies_through_unified_radial_dose():
    with pytest.raises(ValueError, match="must exceed a0_m"):
        call_unified(track.RadialDoseModel.KATZ_SITE, radius=1e-9, energy=0.1, allow_bethe_fallback=True)


@pytest.mark.parametrize(
    "name",
    ["radial_dose_geiss", "radial_dose_katz_extended_target", "radial_dose_cucinotta_extended_target"],
)
def test_other_a0_models_are_not_affected_by_katz_site_range_check(name):
    dose = call_model(name, radius=1e-9, energy=0.1, allow_bethe_fallback=True)

    assert np.isfinite(dose)


@pytest.mark.parametrize("name", STOPPING_POWER_SENSITIVE_FUNCTIONS)
def test_pstar_and_bethe_differ_for_stopping_power_sensitive_models(name):
    # Premise of the stopping-power-source tests below: on these models the
    # selected source reaches libamtrack, so PSTAR and Bethe doses differ
    # (they are identical for radial_dose_katz_point / katz_extended_target).
    bethe = call_model(name, stopping_power_source="bethe")
    pstar = call_model(name, stopping_power_source="pstar")

    assert not np.array_equal(pstar, bethe)

    # "default" prefers PSTAR when it covers the configuration.
    np.testing.assert_array_equal(call_model(name, stopping_power_source="default"), pstar)

    # ICRU (available for water / proton) is a third, distinct dose.
    icru = call_model(name, stopping_power_source="icru")
    assert not np.array_equal(icru, bethe)
    assert not np.array_equal(icru, pstar)


@pytest.mark.parametrize("name", STOPPING_POWER_SENSITIVE_FUNCTIONS)
def test_pstar_rejects_energy_outside_table_range(name):
    with pytest.raises(ValueError, match="outside the PSTAR range"):
        call_model(name, energy=20000.0, stopping_power_source="pstar")


@pytest.mark.parametrize("name", STOPPING_POWER_SENSITIVE_FUNCTIONS)
def test_default_source_requires_bethe_fallback_outside_pstar_range(name):
    with pytest.raises(ValueError, match="Bethe fallback"):
        call_model(name, energy=20000.0)

    np.testing.assert_array_equal(
        call_model(name, energy=20000.0, allow_bethe_fallback=True),
        call_model(name, energy=20000.0, stopping_power_source="bethe"),
    )


@pytest.mark.parametrize("name", STOPPING_POWER_SENSITIVE_FUNCTIONS)
def test_icru_rejects_unsupported_material(name):
    with pytest.raises(ValueError, match="ICRU"):
        call_model(name, material=24, stopping_power_source="icru")


@pytest.mark.parametrize("name", STOPPING_POWER_INSENSITIVE_FUNCTIONS)
@pytest.mark.parametrize("source", ["bethe", "pstar", "icru", "default"])
def test_stopping_power_insensitive_models_ignore_source_when_covered(name, source):
    np.testing.assert_array_equal(
        call_model(name, stopping_power_source=source),
        call_model(name, stopping_power_source="bethe"),
    )


@pytest.mark.parametrize("name", STOPPING_POWER_INSENSITIVE_FUNCTIONS)
@pytest.mark.parametrize("source", ["pstar", "icru", "default"])
def test_stopping_power_insensitive_models_do_not_require_tabulated_coverage(name, source):
    # 20000 MeV/u is outside the PSTAR range for proton/water (~9922 MeV/u);
    # the dose cannot depend on the source, so this must succeed (and match
    # the explicit Bethe result) instead of raising "No PSTAR data…".
    np.testing.assert_array_equal(
        call_model(name, energy=20000.0, stopping_power_source=source),
        call_model(name, energy=20000.0, stopping_power_source="bethe"),
    )


@pytest.mark.parametrize("name", STOPPING_POWER_INSENSITIVE_FUNCTIONS)
def test_stopping_power_insensitive_models_do_not_require_icru_for_material(name):
    # Material 24 has no ICRU data (see the sensitive-model test above).
    np.testing.assert_array_equal(
        call_model(name, material=24, stopping_power_source="icru"),
        call_model(name, material=24, stopping_power_source="bethe"),
    )


@pytest.mark.parametrize("name", STOPPING_POWER_INSENSITIVE_FUNCTIONS)
@pytest.mark.parametrize(
    ("source", "error"),
    [("bogus", ValueError), (True, TypeError), (None, TypeError)],
)
def test_stopping_power_insensitive_models_still_validate_source(name, source, error):
    # Skipping coverage resolution must not silently accept invalid values.
    with pytest.raises(error):
        call_model(name, stopping_power_source=source)


@pytest.mark.parametrize(
    "model",
    [track.RadialDoseModel.KATZ_POINT, track.RadialDoseModel.KATZ_EXTENDED_TARGET],
)
def test_unified_stopping_power_insensitive_models_do_not_require_coverage(model):
    np.testing.assert_array_equal(
        call_unified(model, energy=20000.0),
        call_unified(model, energy=20000.0, stopping_power_source="bethe"),
    )


@pytest.mark.parametrize(
    "model",
    [
        track.RadialDoseModel.GEISS,
        track.RadialDoseModel.KATZ_SITE,
        track.RadialDoseModel.CUCINOTTA_POINT,
        track.RadialDoseModel.CUCINOTTA_EXTENDED_TARGET,
    ],
)
def test_unified_stopping_power_sensitive_models_still_require_coverage(model):
    with pytest.raises(ValueError, match="Bethe fallback"):
        call_unified(model, energy=20000.0)


@pytest.mark.parametrize("particle", [1001, pyamtrack.particles.from_string("electron"), True])
def test_non_ion_particles_are_rejected(particle):
    with pytest.raises(TypeError):
        call_model("radial_dose_katz_point", particle=particle)


@pytest.mark.parametrize("material", [0, 999, True])
def test_invalid_materials_are_rejected(material):
    with pytest.raises((TypeError, ValueError)):
        call_model("radial_dose_katz_point", material=material)


# --- radial dose: unified radial_dose(model=...) ---


@pytest.mark.parametrize("model,name", UNIFIED_COMBOS)
def test_radial_dose_dispatches_to_the_per_model_functions(model, name):
    np.testing.assert_allclose(
        call_unified(model),
        call_model(name),
    )


def test_radial_dose_defaults_to_katz_point():
    np.testing.assert_array_equal(
        track.radial_dose(RADII_M, 100.0, PROTON),
        call_model("radial_dose_katz_point"),
    )


def test_radial_dose_model_must_be_a_radial_dose_model():
    for bad_model in ["katz", 2, None, True]:
        with pytest.raises(TypeError):
            track.radial_dose(RADII_M, 100.0, PROTON, model=bad_model)


def test_radial_dose_trailing_arguments_are_keyword_only():
    with pytest.raises(TypeError):
        track.radial_dose(RADII_M, 100.0, PROTON, 1)  # material is keyword-only now
    with pytest.raises(TypeError):
        track.radial_dose(RADII_M, 100.0, PROTON, 1, track.RadialDoseModel.GEISS)
    with pytest.raises(TypeError):
        track.radial_dose(RADII_M, 100.0, PROTON, target="point")  # no target argument anymore


def test_radial_dose_rejects_parameters_the_selected_model_does_not_use():
    with pytest.raises(ValueError, match="a0_m"):
        call_unified(track.RadialDoseModel.KATZ_POINT, a0_m=1e-8)
    with pytest.raises(ValueError, match="r_min_m"):
        call_unified(track.RadialDoseModel.GEISS, r_min_m=1e-10)


# --- track_width ---


def test_track_width_uses_electron_range_models():
    for model in ["tabata", "waligorski", pyamtrack.stopping.ElectronRangeModel.GEISS]:
        assert track.track_width(100.0, PROTON, 1, model) == pytest.approx(
            pyamtrack.stopping.electron_range(100.0, PROTON, 1, model)
        )


def test_track_width_defaults_to_tabata():
    assert track.track_width(100.0, PROTON) == pytest.approx(
        pyamtrack.stopping.electron_range(100.0, PROTON, 1, "tabata")
    )


def test_track_width_energy_is_total_mev_converted_to_mev_u_via_particle():
    # The same MeV/u (hence the same track width) is reached with total
    # energies proportional to the particles' atomic weights.
    carbon_energy_MeV = 100.0 * CARBON.atomic_weight / PROTON.atomic_weight

    assert track.track_width(carbon_energy_MeV, CARBON) == pytest.approx(track.track_width(100.0, PROTON))
    # 100 MeV total for carbon is only ~8.3 MeV/u, so its width is far
    # smaller than for a 100 MeV proton.
    assert track.track_width(100.0, CARBON) < track.track_width(100.0, PROTON)


def test_track_width_rejects_invalid_models():
    with pytest.raises(ValueError):
        track.track_width(100.0, PROTON, 1, "unknown")
    with pytest.raises((TypeError, ValueError)):
        track.track_width(100.0, PROTON, 1, True)
    with pytest.raises((TypeError, ValueError)):
        track.track_width(100.0, PROTON, 1, 99)


@pytest.mark.parametrize("particle", [1001, pyamtrack.particles.from_string("electron"), True])
def test_track_width_rejects_non_ion_particles(particle):
    with pytest.raises(TypeError, match="particle"):
        track.track_width(100.0, particle=particle)


def test_track_width_supports_keyword_call_and_material_object():
    np.testing.assert_array_equal(
        track.track_width(100.0, PROTON, pyamtrack.materials.water_liquid, "waligorski"),
        track.track_width(energy_MeV=100.0, particle=PROTON, material=1, model="waligorski"),
    )
    assert isinstance(track.track_width(100.0, PROTON, 1, "waligorski"), float)


def test_track_width_accepts_sequences_and_cartesian_product():
    energies = [10.0, 100.0]
    particles = [PROTON, CARBON]
    models = ["waligorski", "edmund"]

    np.testing.assert_allclose(
        track.track_width(energies, particles, 1, models),
        pyamtrack.stopping.electron_range(energies, particles, 1, models),
    )
    assert track.track_width(100.0, PROTON, 1, np.array([3, 6])).shape == (2,)

    cartesian = track.track_width(energies, PROTON, 1, models, cartesian_product=True)
    assert cartesian.shape == (2, 2)
    np.testing.assert_allclose(
        cartesian,
        pyamtrack.stopping.electron_range(energies, PROTON, 1, models, cartesian_product=True),
    )

    particle_cartesian = track.track_width([100.0, 100.0], particles, cartesian_product=True)
    assert particle_cartesian.shape == (2, 2)


@pytest.mark.parametrize("energy", [-1.0, np.nan, np.inf])
def test_track_width_rejects_invalid_energies(energy):
    with pytest.raises(ValueError, match="energy_MeV"):
        track.track_width(energy, PROTON, 1, "waligorski")


@pytest.mark.parametrize("material", [0, 999, True])
def test_track_width_rejects_invalid_materials(material):
    with pytest.raises((TypeError, ValueError)):
        track.track_width(100.0, PROTON, material, "waligorski")


@pytest.mark.parametrize("name", STOPPING_POWER_SENSITIVE_FUNCTIONS)
@pytest.mark.parametrize(
    "enum_member,source_name",
    [
        (pyamtrack.stopping.StoppingPowerSource.BETHE, "bethe"),
        (pyamtrack.stopping.StoppingPowerSource.PSTAR, "pstar"),
        (pyamtrack.stopping.StoppingPowerSource.ICRU, "icru"),
        (pyamtrack.stopping.StoppingPowerSource.DEFAULT, "default"),
    ],
)
def test_stopping_power_source_enum_is_accepted(name, enum_member, source_name):
    actual = call_model(name, stopping_power_source=enum_member)
    np.testing.assert_array_equal(actual, call_model(name, stopping_power_source=source_name))

    # The enum must actually select that source, not merely be accepted and
    # ignored: on a stopping-power-sensitive model it differs from another
    # source's dose (PSTAR for BETHE, Bethe for the rest).
    other_source = "pstar" if source_name == "bethe" else "bethe"
    assert not np.array_equal(actual, call_model(name, stopping_power_source=other_source))


def test_radial_dose_model_enum_members_and_values():
    values = {member.name: member.value for member in track.RadialDoseModel}
    assert values == {
        "KATZ_POINT": 2,
        "GEISS": 3,
        "KATZ_SITE": 4,
        "CUCINOTTA_POINT": 5,
        "KATZ_EXTENDED_TARGET": 6,
        "CUCINOTTA_EXTENDED_TARGET": 7,
    }
    # members are exposed only through the enum class, not duplicated at module level
    assert not hasattr(track, "KATZ_POINT")
    assert not hasattr(track, "GEISS")


@pytest.mark.parametrize("enum_member,function_name", UNIFIED_COMBOS)
def test_radial_dose_accepts_radial_dose_model_enum(enum_member, function_name):
    np.testing.assert_array_equal(
        track.radial_dose(RADII_M, 100.0, PROTON, model=enum_member),
        call_model(function_name),
    )


# --- radial dose: shell-averaged dose (unified dispatcher only) ---


def call_shell_averaged(model, radius, inner_radius_m, energy=100.0, particle=PROTON, **kwargs):
    return track.radial_dose(
        radius,
        energy,
        particle,
        model=model,
        inner_radius_m=inner_radius_m,
        **kwargs,
    )


def numeric_shell_average(point_dose, inner_radius_m, outer_radius_m):
    radii = np.logspace(np.log10(inner_radius_m), np.log10(outer_radius_m), 20001)
    dose = point_dose(radii)
    return 2.0 * np.trapezoid(dose * radii, radii) / (outer_radius_m**2 - inner_radius_m**2)


@pytest.mark.parametrize("electron_range_model", ["butts_katz", "waligorski", "edmund"])
@pytest.mark.parametrize(
    "inner_radius_m,outer_radius_m",
    [(1e-8, 1e-7), (1e-9, 3e-7), (5e-7, 9e-7)],
)
def test_shell_averaged_katz_point_matches_numerical_integration(electron_range_model, inner_radius_m, outer_radius_m):
    # d_min_Gy=0 so both sides are the unfloored analytic dose.
    expected = numeric_shell_average(
        lambda radii: call_model(
            "radial_dose_katz_point", radius=radii, d_min_Gy=0.0, electron_range_model=electron_range_model
        ),
        inner_radius_m,
        outer_radius_m,
    )
    actual = call_shell_averaged(
        track.RadialDoseModel.KATZ_POINT,
        outer_radius_m,
        inner_radius_m,
        d_min_Gy=0.0,
        electron_range_model=electron_range_model,
    )

    assert actual == pytest.approx(expected, rel=1e-4)


@pytest.mark.parametrize(
    "inner_radius_m,outer_radius_m",
    [(1e-8, 1e-7), (1e-9, 1e-7), (1e-7, 5e-7)],
)
def test_shell_averaged_geiss_matches_numerical_integration(inner_radius_m, outer_radius_m):
    expected = numeric_shell_average(
        lambda radii: call_model("radial_dose_geiss", radius=radii),
        inner_radius_m,
        outer_radius_m,
    )
    actual = call_shell_averaged(track.RadialDoseModel.GEISS, outer_radius_m, inner_radius_m)

    assert actual == pytest.approx(expected, rel=1e-4)


@pytest.mark.parametrize(
    "inner_radius_m,outer_radius_m",
    [(1e-8, 1e-7), (1e-9, 3e-7), (5e-7, 9e-7)],
)
def test_shell_averaged_cucinotta_point_matches_numerical_integration(inner_radius_m, outer_radius_m):
    # d_min_Gy=0 so both sides are the unfloored analytic dose.
    expected = numeric_shell_average(
        lambda radii: call_model("radial_dose_cucinotta_point", radius=radii, d_min_Gy=0.0),
        inner_radius_m,
        outer_radius_m,
    )
    actual = call_shell_averaged(track.RadialDoseModel.CUCINOTTA_POINT, outer_radius_m, inner_radius_m, d_min_Gy=0.0)

    assert actual == pytest.approx(expected, rel=1e-4)


@pytest.mark.parametrize(
    "model,function_name,extra_kwargs",
    [
        (track.RadialDoseModel.KATZ_POINT, "radial_dose_katz_point", {"d_min_Gy": 0.0}),
        (track.RadialDoseModel.GEISS, "radial_dose_geiss", {}),
        (track.RadialDoseModel.CUCINOTTA_POINT, "radial_dose_cucinotta_point", {"d_min_Gy": 0.0}),
    ],
)
def test_shell_averaged_thin_shell_recovers_point_dose(model, function_name, extra_kwargs):
    inner_radius_m = 1e-7
    actual = call_shell_averaged(model, 1.0001e-7, inner_radius_m, **extra_kwargs)
    expected = call_model(function_name, radius=inner_radius_m, **extra_kwargs)

    assert actual == pytest.approx(expected, rel=2e-3)


def test_shell_averaged_scalar_outer_radius_returns_float():
    dose = call_shell_averaged(track.RadialDoseModel.GEISS, 2e-7, 1e-8)

    assert isinstance(dose, float)
    assert np.isfinite(dose) and dose > 0.0


def test_shell_averaged_broadcasts_like_point_dose():
    outer_radii = [2e-7, 5e-7]
    energies = [50.0, 100.0]
    dose = call_shell_averaged(track.RadialDoseModel.KATZ_POINT, outer_radii, 1e-8, energy=energies, d_min_Gy=0.0)

    assert dose.shape == (2, 2)
    for i, energy in enumerate(energies):
        for j, outer_radius_m in enumerate(outer_radii):
            assert dose[i, j] == pytest.approx(
                call_shell_averaged(
                    track.RadialDoseModel.KATZ_POINT, outer_radius_m, 1e-8, energy=energy, d_min_Gy=0.0
                ),
                rel=1e-12,
            )


def test_shell_averaged_defaults_to_point_dose():
    # inner_radius_m=None (the default) selects point dose.
    np.testing.assert_array_equal(
        call_unified(track.RadialDoseModel.KATZ_POINT, inner_radius_m=None),
        call_model("radial_dose_katz_point"),
    )


@pytest.mark.parametrize(
    "model",
    [
        track.RadialDoseModel.KATZ_SITE,
        track.RadialDoseModel.KATZ_EXTENDED_TARGET,
        track.RadialDoseModel.CUCINOTTA_EXTENDED_TARGET,
    ],
)
def test_shell_averaged_rejects_models_without_shell_kernel(model):
    with pytest.raises(NotImplementedError, match="shell-averaged radial dose is not implemented"):
        call_shell_averaged(model, 1e-7, 1e-8)


@pytest.mark.parametrize("inner_radius_m", [0.0, -1e-8])
def test_shell_averaged_inner_radius_must_be_positive(inner_radius_m):
    with pytest.raises(ValueError, match="inner_radius_m must be positive"):
        call_shell_averaged(track.RadialDoseModel.KATZ_POINT, 1e-7, inner_radius_m)


@pytest.mark.parametrize("inner_radius_m", ["not-a-number", True])
def test_shell_averaged_inner_radius_must_be_numeric(inner_radius_m):
    with pytest.raises(TypeError, match="inner_radius_m"):
        call_shell_averaged(track.RadialDoseModel.KATZ_POINT, 1e-7, inner_radius_m)


@pytest.mark.parametrize("inner_radius_m", [1e-7, 2e-7])
def test_shell_averaged_inner_radius_must_be_below_outer_radius(inner_radius_m):
    with pytest.raises(ValueError, match="must be below every radius_m"):
        call_shell_averaged(track.RadialDoseModel.KATZ_POINT, 1e-7, inner_radius_m)


def test_shell_averaged_outer_radius_beyond_track_width_is_rejected():
    with pytest.raises(ValueError, match="exceeds the maximum electron range"):
        call_shell_averaged(track.RadialDoseModel.KATZ_POINT, 1e-2, 1e-8)


def test_shell_averaged_inner_radius_beyond_track_width_is_rejected():
    with pytest.raises(ValueError, match="at or beyond the maximum electron range"):
        call_shell_averaged(track.RadialDoseModel.GEISS, 2e-7, 1e-7, energy=0.1)


@pytest.mark.parametrize(
    "model",
    [track.RadialDoseModel.KATZ_POINT, track.RadialDoseModel.CUCINOTTA_POINT],
)
def test_shell_averaged_inner_radius_below_r_min_is_rejected(model):
    with pytest.raises(ValueError, match="below r_min_m"):
        call_shell_averaged(model, 1e-7, 1e-11)


@pytest.mark.parametrize(
    "model",
    [track.RadialDoseModel.KATZ_POINT, track.RadialDoseModel.CUCINOTTA_POINT],
)
def test_shell_averaged_applies_d_min_floor(model):
    dose = call_shell_averaged(model, 9e-7, 8e-7, d_min_Gy=1.0)

    assert dose == 1.0


def test_shell_averaged_katz_point_does_not_require_tabulated_stopping_power():
    # Like the point dose, the shell-averaged Katz dose is LET-independent:
    # an uncovered tabulated source is validated but not demanded.
    dose = call_shell_averaged(
        track.RadialDoseModel.KATZ_POINT,
        1e-8,
        1e-9,
        energy=20000.0,
        stopping_power_source="pstar",
    )

    assert np.isfinite(dose) and dose > 0.0


def test_shell_averaged_geiss_depends_on_stopping_power_source():
    # The Geiss normalization is LET-derived, so the source matters here.
    bethe = call_shell_averaged(track.RadialDoseModel.GEISS, 1e-7, 1e-8, stopping_power_source="bethe")
    pstar = call_shell_averaged(track.RadialDoseModel.GEISS, 1e-7, 1e-8, stopping_power_source="pstar")

    assert bethe != pytest.approx(pstar)


def test_per_model_functions_do_not_support_shell_averaging():
    with pytest.raises(TypeError):
        track.radial_dose_katz_point(1e-7, 100.0, PROTON, inner_radius_m=1e-8)
