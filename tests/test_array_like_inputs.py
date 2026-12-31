import array

import numpy as np
import pytest

import pyamtrack
from pyamtrack.converters import beta_from_energy
from pyamtrack.stopping import electron_range, mass_stopping_power


class DlpackOnly:
    """Array-like object exposing only __dlpack__ (no buffer, no __array__)."""

    def __init__(self, values):
        self._array = np.asarray(values)

    def __dlpack__(self, **kwargs):
        return self._array.__dlpack__(**kwargs)


class BrokenDlpack:
    def __dlpack__(self, **kwargs):
        raise RuntimeError("broken")


ARRAY_LIKE_ENERGIES = [
    array.array("d", [100.0, 200.0]),
    array.array("f", [100.0, 200.0]),
    array.array("i", [100, 200]),
    DlpackOnly([100, 200]),
    memoryview(array.array("d", [100.0, 200.0])),
    memoryview(np.array([100.0, 200.0])),
    DlpackOnly([100.0, 200.0]),
]


@pytest.mark.parametrize("cartesian_product", [False, True])
@pytest.mark.parametrize("energies", ARRAY_LIKE_ENERGIES)
def test_beta_from_energy_accepts_array_like_energies(energies, cartesian_product):
    expected = beta_from_energy(
        [100.0, 200.0],
        particle=pyamtrack.particles.proton,
        cartesian_product=cartesian_product,
    )
    result = beta_from_energy(
        energies,
        particle=pyamtrack.particles.proton,
        cartesian_product=cartesian_product,
    )

    np.testing.assert_allclose(result, expected)


@pytest.mark.parametrize("cartesian_product", [False, True])
@pytest.mark.parametrize(
    "material",
    [
        array.array("l", [1, 2]),
        memoryview(array.array("l", [1, 2])),
        DlpackOnly([1, 2]),
    ],
)
def test_electron_range_accepts_array_like_material(material, cartesian_product):
    expected = electron_range(
        100.0, material=[1, 2], cartesian_product=cartesian_product
    )
    result = electron_range(
        100.0, material=material, cartesian_product=cartesian_product
    )

    np.testing.assert_allclose(result, expected)


def test_electron_range_rejects_invalid_array_like_material_id():
    with pytest.raises(ValueError, match="material: invalid material ID: 999"):
        electron_range(100.0, material=array.array("l", [1, 999]))


def test_beta_from_energy_rejects_broken_dlpack():
    with pytest.raises(TypeError, match="energy_MeV: Expected numeric value"):
        beta_from_energy(BrokenDlpack(), particle=pyamtrack.particles.proton)


@pytest.mark.parametrize("cartesian_product", [False, True])
def test_electron_range_accepts_array_like_model(cartesian_product):
    expected = electron_range(
        100.0, model=[7, 7], cartesian_product=cartesian_product
    )
    result = electron_range(
        100.0,
        model=array.array("i", [7, 7]),
        cartesian_product=cartesian_product,
    )

    np.testing.assert_allclose(result, expected)


@pytest.mark.parametrize("cartesian_product", [False, True])
def test_mass_stopping_power_accepts_array_like_source(cartesian_product):
    kwargs = {
        "particle": pyamtrack.particles.proton,
        "material": pyamtrack.materials.water_liquid,
        "cartesian_product": cartesian_product,
    }
    expected = mass_stopping_power(100.0, source=[2, 2], **kwargs)
    result = mass_stopping_power(
        100.0, source=array.array("l", [2, 2]), **kwargs
    )

    np.testing.assert_allclose(result, expected)


def test_beta_from_energy_rejects_non_ion_array_like_particle():
    with pytest.raises(TypeError, match="particle must be an Ion"):
        beta_from_energy(100.0, particle=array.array("l", [1, 2]))


def test_beta_from_energy_still_rejects_string_energy():
    with pytest.raises(
        TypeError, match="energy_MeV: Expected numeric value, got: str"
    ):
        beta_from_energy("100", particle=pyamtrack.particles.proton)


@pytest.mark.parametrize("dtype", [np.int32, np.int64, np.uint8, np.float32, np.float64])
@pytest.mark.parametrize("step", [1, 2])
def test_elementwise_energy_array_dtypes_match_list_input(dtype, step):
    energies = np.arange(10, 210, 5, dtype=dtype)[::step]

    result = pyamtrack.stopping.electron_range(energies, 1)

    expected = pyamtrack.stopping.electron_range([float(energy) for energy in energies], 1)
    np.testing.assert_array_equal(result, expected)


@pytest.mark.parametrize("dtype", [np.int32, np.int64, np.uint8])
def test_elementwise_integer_id_arrays_match_list_input(dtype):
    energies = np.linspace(10.0, 200.0, 6)
    materials = [1, 2, 3, 1, 2, 3]
    sources = [1, 2, 1, 2, 1, 2]

    result = pyamtrack.stopping.stopping_power(
        energies,
        pyamtrack.particles.proton,
        material=np.array(materials, dtype=dtype),
        source=np.array(sources, dtype=dtype),
        allow_bethe_fallback=True,
    )

    expected = pyamtrack.stopping.stopping_power(
        energies,
        pyamtrack.particles.proton,
        material=materials,
        source=sources,
        allow_bethe_fallback=True,
    )
    np.testing.assert_array_equal(result, expected)
