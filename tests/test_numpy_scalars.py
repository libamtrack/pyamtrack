import numpy as np
import pytest

import pyamtrack
from pyamtrack import converters, proton_models, stopping


NUMPY_SCALARS = [
    np.float16(100),
    np.float32(100),
    np.float64(100),
    np.int16(100),
    np.int32(100),
    np.int64(100),
    np.uint32(100),
]
NUMPY_INT_SCALARS = [np.int32(1), np.int64(1), np.uint64(1)]


@pytest.mark.parametrize("scalar", NUMPY_SCALARS)
@pytest.mark.parametrize("cartesian_product", [False, True])
def test_dose_bortfeld_accepts_numpy_scalar_energy(scalar, cartesian_product):
    expected = proton_models.dose_bortfeld(
        1.0, 1e9, 100.0, cartesian_product=cartesian_product
    )
    result = proton_models.dose_bortfeld(
        1.0, 1e9, scalar, cartesian_product=cartesian_product
    )

    np.testing.assert_allclose(result, expected)


@pytest.mark.parametrize("cartesian_product", [False, True])
def test_dose_bortfeld_accepts_numpy_scalars_in_lists(cartesian_product):
    # A float32 element must keep its value (not be truncated via int).
    energy = np.float32(100.9)
    expected = proton_models.dose_bortfeld(
        1.0, 1e9, [float(energy)], cartesian_product=cartesian_product
    )
    result = proton_models.dose_bortfeld(
        1.0, 1e9, [energy], cartesian_product=cartesian_product
    )

    np.testing.assert_allclose(result, expected)


@pytest.mark.parametrize("cartesian_product", [False, True])
def test_dose_bortfeld_broadcasts_numpy_scalar_against_list(cartesian_product):
    depths = [1.0, 2.0]
    expected = proton_models.dose_bortfeld(
        depths, 1e9, 100.0, cartesian_product=cartesian_product
    )
    result = proton_models.dose_bortfeld(
        depths, 1e9, np.float32(100), cartesian_product=cartesian_product
    )

    np.testing.assert_allclose(result, expected)


@pytest.mark.parametrize("cartesian_product", [False, True])
def test_momentum_from_energy_accepts_numpy_scalar(cartesian_product):
    # Converters do not run validate_numeric_scalar on the energy argument;
    # the wrapper itself must accept NumPy scalars.
    expected = converters.momentum_from_energy(
        100.0, pyamtrack.particles.proton, cartesian_product=cartesian_product
    )
    for energy in (np.float32(100), np.int32(100), [np.float32(100)], [np.int64(100)]):
        result = converters.momentum_from_energy(
            energy, pyamtrack.particles.proton, cartesian_product=cartesian_product
        )
        np.testing.assert_allclose(result, expected)


@pytest.mark.parametrize("material", NUMPY_INT_SCALARS)
@pytest.mark.parametrize("cartesian_product", [False, True])
def test_dose_bortfeld_accepts_numpy_integer_material(material, cartesian_product):
    expected = proton_models.dose_bortfeld(
        1.0, 1e9, 100.0, material=1, cartesian_product=cartesian_product
    )
    result = proton_models.dose_bortfeld(
        1.0, 1e9, 100.0, material=material, cartesian_product=cartesian_product
    )

    np.testing.assert_allclose(result, expected)


def test_electron_range_accepts_numpy_integer_material_and_model():
    expected = stopping.electron_range(100.0, material=1, model=7)
    result = stopping.electron_range(
        100.0, material=np.int64(1), model=np.int64(7)
    )

    assert result == pytest.approx(expected)


def test_mass_stopping_power_accepts_numpy_integer_source():
    kwargs = {
        "particle": pyamtrack.particles.proton,
        "material": pyamtrack.materials.water_liquid,
    }
    expected = stopping.mass_stopping_power(100.0, source=2, **kwargs)
    result = stopping.mass_stopping_power(100.0, source=np.int32(2), **kwargs)

    assert result == pytest.approx(expected)


@pytest.mark.parametrize(
    "eps,error",
    [
        (True, "eps: Expected numeric value, got: bool"),
        (np.bool_(True), "eps: Expected numeric value"),
    ],
)
def test_dose_bortfeld_still_rejects_bool_scalars(eps, error):
    with pytest.raises(TypeError, match=error):
        proton_models.dose_bortfeld(1.0, 1e9, 100.0, eps=eps)


def test_dose_bortfeld_rejects_floating_material_scalar():
    with pytest.raises(TypeError, match="material must be an int, a Material"):
        proton_models.dose_bortfeld(1.0, 1e9, 100.0, material=np.float32(1))
