import numpy as np
import pytest

import pyamtrack
from pyamtrack.converters import beta_from_energy, dose_from_fluence
from pyamtrack.proton_models import Averaging, let_wilkens
from pyamtrack.stopping import StoppingPowerSource, electron_range, stopping_power
from pyamtrack.track import track_width

PROTON = pyamtrack.particles.proton
CARBON = pyamtrack.particles.from_string("12C")
SOURCE_IDS = np.array([[2, 1, 1], [1, 2, 1]])


def object_array(values, shape):
    array = np.empty(len(values), dtype=object)
    for i, value in enumerate(values):
        array[i] = value
    return array.reshape(shape)


SOURCE_NAMES = np.array([["pstar", "bethe", "bethe"], ["bethe", "pstar", "bethe"]])
SOURCE_ENUMS = object_array([StoppingPowerSource(int(i)) for i in SOURCE_IDS.ravel()], SOURCE_IDS.shape)


@pytest.mark.parametrize("sources", [SOURCE_NAMES, SOURCE_NAMES.astype(object), SOURCE_ENUMS])
def test_2d_source_matches_ids(sources):
    kwargs = {"particle": PROTON, "cartesian_product": True, "full_output": True}
    energies = [50.0, 100.0]

    result = stopping_power(energies, source=sources, **kwargs)
    expected = stopping_power(energies, source=SOURCE_IDS, **kwargs)

    assert result.value.shape == result.source_id.shape == (2, 2, 3)
    np.testing.assert_array_equal(result.value, expected.value)
    np.testing.assert_array_equal(result.source_id, np.stack([SOURCE_IDS, SOURCE_IDS]))


def test_transposed_source_names_keep_element_positions():
    result = stopping_power(100.0, PROTON, source=SOURCE_NAMES.T, cartesian_product=True)
    expected = stopping_power(100.0, PROTON, source=SOURCE_IDS, cartesian_product=True)

    np.testing.assert_array_equal(result, expected.T)


def test_2d_materials_match_ids():
    ids = np.array([[1, 2, 3], [3, 2, 1]])
    materials = object_array([pyamtrack.materials.Material(int(i)) for i in ids.ravel()], ids.shape)

    result = electron_range([50.0, 100.0], PROTON, material=materials, cartesian_product=True)

    assert result.shape == (2, 2, 3)
    np.testing.assert_array_equal(result, electron_range([50.0, 100.0], PROTON, material=ids, cartesian_product=True))


def test_2d_particles_match_scalar_calls():
    particles = object_array([PROTON, CARBON, CARBON, PROTON, PROTON, CARBON], (2, 3))

    result = beta_from_energy(100.0, particles, cartesian_product=True)

    expected = [[beta_from_energy(100.0, particle) for particle in row] for row in particles]
    np.testing.assert_allclose(result, expected)


def test_2d_averaging_matches_scalar_calls():
    names = [["dose", "track", "track"], ["track", "dose", "track"]]
    expected = [[let_wilkens(1.0, 150.0, 0.01, averaging=name) for name in row] for row in names]
    enums = object_array([Averaging.DOSE if name == "dose" else Averaging.TRACK for row in names for name in row], (2, 3))

    for averaging in (np.array(names), enums):
        result = let_wilkens(1.0, 150.0, 0.01, averaging=averaging, cartesian_product=True)
        np.testing.assert_allclose(result, expected)


def test_converter_2d_source_matches_ids():
    args = (100.0, PROTON, 1e8, 1)
    result = dose_from_fluence(*args, SOURCE_NAMES, cartesian_product=True)

    np.testing.assert_array_equal(result, dose_from_fluence(*args, SOURCE_IDS, cartesian_product=True))


@pytest.mark.parametrize("cartesian_product", [False, True])
def test_0d_object_and_string_arrays_act_as_scalars(cartesian_product):
    particle = np.empty((), dtype=object)
    particle[()] = PROTON

    result = stopping_power(100.0, particle, source=np.array("pstar"), cartesian_product=cartesian_product)

    np.testing.assert_allclose(result, stopping_power(100.0, PROTON, source="pstar"))


def test_integer_2d_electron_range_models_are_accepted():
    result = electron_range(100.0, PROTON, model=np.array([[7, 7]]), cartesian_product=True)

    np.testing.assert_allclose(result, [[electron_range(100.0, PROTON, model=7)] * 2])


@pytest.mark.parametrize(
    "kwargs",
    [
        {"source": SOURCE_NAMES},
        {"source": SOURCE_IDS},
        {"material": object_array([pyamtrack.materials.water_liquid] * 4, (2, 2))},
        {"particle": object_array([PROTON] * 4, (2, 2))},
    ],
)
def test_elementwise_rejects_2d_arrays(kwargs):
    with pytest.raises(ValueError, match="must be 1-D"):
        stopping_power(100.0, **{"particle": PROTON, **kwargs})


@pytest.mark.parametrize("cartesian_product", [False, True])
@pytest.mark.parametrize(
    "name, value",
    [
        ("energy_MeV", [[100.0, 50.0]]),
        ("energy_MeV", [np.array([100.0, 50.0])]),
        ("particle", [[PROTON, CARBON]]),
        ("material", [[1, 2]]),
        ("source", [["pstar", "bethe"], ["bethe", "pstar"]]),
        ("source", [[2, 1], [1, 2]]),
    ],
)
def test_nested_lists_are_rejected(name, value, cartesian_product):
    kwargs = {"energy_MeV": 100.0, "particle": PROTON, name: value}
    with pytest.raises(TypeError, match=f"{name}: nested lists are not supported"):
        stopping_power(**kwargs, cartesian_product=cartesian_product)


@pytest.mark.parametrize("cartesian_product", [False, True])
def test_nested_model_lists_are_rejected(cartesian_product):
    with pytest.raises(TypeError, match="model: nested lists are not supported"):
        electron_range(100.0, PROTON, model=[["tabata", "geiss"]], cartesian_product=cartesian_product)


@pytest.mark.parametrize("cartesian_product", [False, True])
def test_track_width_nested_model_lists_are_rejected(cartesian_product):
    with pytest.raises(TypeError, match="model: nested lists are not supported"):
        track_width(100.0, PROTON, model=[["tabata", "geiss"]], cartesian_product=cartesian_product)


def test_invalid_element_of_2d_array_names_argument():
    with pytest.raises(ValueError, match="source: Invalid stopping power source string: foo"):
        stopping_power(100.0, PROTON, source=np.array([["pstar", "foo"]]), cartesian_product=True)
