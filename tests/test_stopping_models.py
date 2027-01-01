import numpy as np
import pytest

import pyamtrack.materials
import pyamtrack.particles
import pyamtrack.stopping as stopping

PROTON = pyamtrack.particles.proton
CARBON = pyamtrack.particles.from_string("12C")


@pytest.fixture
def energy_MeV():
    """Fixture providing the total kinetic energy in MeV for tests."""
    return 100.0


@pytest.fixture
def models():
    """Fixture providing all available models."""
    return stopping.get_models()


def test_available_models(models):
    """Test that all expected models are available."""
    expected_models = {
        "butts_katz",
        "waligorski",
        "geiss",
        "scholz",
        "edmund",
        "tabata",
        "scholz_new",
    }
    assert set(models) == expected_models


def test_model_id_mapping():
    """Test that model names map to correct IDs."""
    assert stopping.model("butts_katz") == 2
    assert stopping.model("tabata") == 7
    assert stopping.model("scholz_new") == 8


def test_model_constants_are_available():
    """Test that model IDs are exposed through the models submodule."""
    for model_name in stopping.get_models():
        assert getattr(stopping.models, model_name) == stopping.model(model_name)


def test_invalid_model(energy_MeV):
    """Test handling of invalid model names."""
    with pytest.raises(ValueError, match="model: Unknown model name: invalid_model"):
        stopping.electron_range(energy_MeV, particle=PROTON, model="invalid_model")
    with pytest.raises(TypeError):
        stopping.electron_range(energy_MeV, particle=PROTON, model=None)


@pytest.mark.parametrize(
    "model_name",
    ["butts_katz", "waligorski", "geiss", "scholz", "edmund", "tabata", "scholz_new"],
)
def test_model_output_validity(energy_MeV, model_name):
    """Test that each model produces physically meaningful results."""
    range_m = stopping.electron_range(energy_MeV, particle=PROTON, model=model_name)
    assert range_m > 0, f"{model_name} model returned negative range"
    assert range_m < 1000, f"{model_name} model returned unreasonably large range"


def test_model_consistency(energy_MeV):
    """Test that models can be specified by both name and ID."""
    range_by_name = stopping.electron_range(energy_MeV, particle=PROTON, model="tabata")
    range_by_id = stopping.electron_range(energy_MeV, particle=PROTON, model=7)
    assert range_by_name == range_by_id


def test_model_enum_is_accepted(energy_MeV):
    range_by_name = stopping.electron_range(energy_MeV, particle=PROTON, model="tabata")
    range_by_enum = stopping.electron_range(energy_MeV, particle=PROTON, model=stopping.ElectronRangeModel.TABATA)
    assert range_by_enum == range_by_name


def test_model_names_are_case_insensitive(energy_MeV):
    expected = stopping.electron_range(energy_MeV, particle=PROTON, model="tabata")

    assert stopping.electron_range(energy_MeV, particle=PROTON, model="TABATA") == expected
    assert stopping.electron_range(energy_MeV, particle=PROTON, model="Tabata") == expected
    assert stopping.model("TABATA") == stopping.model("tabata")

    values = stopping.electron_range([100.0, 100.0], particle=PROTON, model=["TABATA", 7])
    np.testing.assert_allclose(values, expected)


@pytest.mark.parametrize("model_id", [-1, 0, 1, 9, 99])
def test_invalid_model_ids_are_rejected(energy_MeV, model_id):
    with pytest.raises(ValueError, match="Invalid electron range model ID"):
        stopping.electron_range(energy_MeV, particle=PROTON, model=model_id)


def test_boolean_model_is_rejected(energy_MeV):
    with pytest.raises(TypeError):
        stopping.electron_range(energy_MeV, particle=PROTON, model=True)


@pytest.mark.parametrize("material", [0, 999, -1])
def test_invalid_material_ids_are_rejected(energy_MeV, material):
    with pytest.raises(ValueError, match="invalid material ID"):
        stopping.electron_range(energy_MeV, particle=PROTON, material=material)


@pytest.mark.parametrize("energy", [-1.0, float("nan"), float("inf"), float("-inf")])
def test_invalid_energies_are_rejected(energy):
    with pytest.raises(ValueError, match="energy_MeV"):
        stopping.electron_range(energy, particle=PROTON)


@pytest.mark.parametrize(
    "energy,kwargs",
    [
        ([1.0, -1.0], {}),
        (np.array([1.0, -1.0]), {}),
        (np.array([1.0, np.nan]), {}),
        ([1.0, -1.0], {"cartesian_product": True}),
    ],
    ids=["list-negative", "array-negative", "array-nan", "cartesian-list-negative"],
)
def test_invalid_energies_in_sequences_are_rejected(energy, kwargs):
    with pytest.raises(ValueError, match="energy_MeV"):
        stopping.electron_range(energy, particle=PROTON, **kwargs)


def test_mixed_model_sequences_are_normalized():
    values = stopping.electron_range([100.0, 100.0], particle=PROTON, model=["tabata", 7])
    expected = stopping.electron_range(100.0, particle=PROTON, model="tabata")
    assert values.shape == (2,)
    np.testing.assert_allclose(values, expected)


def test_integer_model_arrays_are_supported():
    values = stopping.electron_range(100.0, particle=PROTON, model=np.array([2, 7], dtype=np.int64))
    expected = np.array(
        [
            stopping.electron_range(100.0, particle=PROTON, model="butts_katz"),
            stopping.electron_range(100.0, particle=PROTON, model="tabata"),
        ]
    )
    np.testing.assert_allclose(values, expected)


def test_model_relative_ranges(energy_MeV, models):
    """Test relative behavior of different models.

    While models may give different results, they should all be within
    reasonable physical bounds of each other for the same input."""
    ranges = [stopping.electron_range(energy_MeV, particle=PROTON, model=m) for m in models]
    max_range = max(ranges)
    min_range = min(ranges)

    # Check that ranges from different models don't differ by more than a factor of 25
    # Models can legitimately differ by larger factors due to different theoretical approaches
    assert max_range / min_range < 25, "Models differ too drastically"


def test_energy_scaling():
    """Test that range increases with energy across all models."""
    energies = np.array([10.0, 100.0])
    for model in stopping.get_models():
        ranges = stopping.electron_range(energies, particle=PROTON, model=model)
        assert ranges[1] > ranges[0], f"{model} model doesn't show expected energy scaling"


def test_material_independence(energy_MeV, models):
    """Test that models work with different materials."""
    materials = [1, pyamtrack.materials.water_liquid, pyamtrack.materials.air]

    for model in models:
        ranges = [stopping.electron_range(energy_MeV, particle=PROTON, material=m, model=model) for m in materials]
        assert all(r > 0 for r in ranges), f"{model} failed with some material"


def test_electron_range_validates_vectorized_materials_and_models():
    materials = np.array([1, 2])
    models = np.array([7, 8])

    values = stopping.electron_range(100.0, particle=PROTON, material=materials, model=models)
    expected = np.array(
        [
            stopping.electron_range(100.0, particle=PROTON, material=int(material), model=int(model))
            for material, model in zip(materials, models)
        ]
    )

    np.testing.assert_allclose(values, expected)


def test_electron_range_rejects_invalid_vectorized_model():
    with pytest.raises(ValueError, match="model: Invalid electron range model ID: 999"):
        stopping.electron_range(100.0, particle=PROTON, model=np.array([7, 999]))


def test_string_model_arrays_are_rejected_with_dtype_error():
    with pytest.raises(TypeError, match="model NumPy arrays must have an integer dtype"):
        stopping.electron_range(100.0, particle=PROTON, model=np.array(["tabata", "scholz"]))


def test_electron_range_rejects_invalid_vectorized_material():
    with pytest.raises(ValueError, match="material: invalid material ID: 999"):
        stopping.electron_range(100.0, particle=PROTON, material=np.array([1, 999]))


def test_energy_is_total_mev_converted_to_mev_u_via_particle():
    # The same MeV/u (hence the same velocity and electron range) is reached
    # with total energies proportional to the particles' atomic weights.
    proton_energy_MeV = 100.0
    carbon_energy_MeV = proton_energy_MeV * CARBON.atomic_weight / PROTON.atomic_weight

    assert stopping.electron_range(carbon_energy_MeV, particle=CARBON) == pytest.approx(
        stopping.electron_range(proton_energy_MeV, particle=PROTON)
    )
    # 100 MeV total for carbon is only ~8.3 MeV/u, so its range is far smaller
    # than for a 100 MeV proton.
    assert stopping.electron_range(100.0, particle=CARBON) < stopping.electron_range(100.0, particle=PROTON)


def test_particle_sequences_and_cartesian_product():
    values = stopping.electron_range([100.0, 100.0], particle=[PROTON, CARBON])
    expected = np.array(
        [
            stopping.electron_range(100.0, particle=PROTON),
            stopping.electron_range(100.0, particle=CARBON),
        ]
    )
    np.testing.assert_allclose(values, expected)

    cartesian = stopping.electron_range([100.0, 200.0], particle=[PROTON, CARBON], cartesian_product=True)
    assert cartesian.shape == (2, 2)
    np.testing.assert_allclose(
        cartesian,
        np.array(
            [
                [stopping.electron_range(energy, particle=particle) for particle in (PROTON, CARBON)]
                for energy in (100.0, 200.0)
            ]
        ),
    )


@pytest.mark.parametrize(
    "particle",
    [1001, pyamtrack.particles.from_string("electron"), pyamtrack.particles.from_string("neutron"), True],
)
def test_non_ion_particles_are_rejected(particle):
    with pytest.raises(TypeError, match="particle"):
        stopping.electron_range(100.0, particle=particle)


def test_keyword_call():
    assert stopping.electron_range(energy_MeV=100.0, particle=PROTON, material=1, model="tabata") == pytest.approx(
        stopping.electron_range(100.0, PROTON)
    )
