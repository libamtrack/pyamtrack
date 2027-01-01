"""Integers beyond the C int / long ranges must work as quantities and fail cleanly as IDs."""

import numpy as np
import pytest

import pyamtrack.particles
from pyamtrack.converters import dose_from_fluence
from pyamtrack.proton_models import dose_bortfeld
from pyamtrack.stopping import electron_range, mass_stopping_power
from pyamtrack.track import track_width

PROTON = pyamtrack.particles.proton
LARGE = 3_000_000_000  # above the 32-bit int maximum
LARGE_INPUTS = [
    LARGE,
    np.int64(LARGE),
    np.uint64(LARGE),
    [LARGE],
    [np.int64(LARGE)],
    np.array([LARGE], dtype=np.int64),
    np.array([LARGE], dtype=np.uint64),
    np.array([LARGE], dtype=object),
]
OVERSIZED_IDS = [LARGE, 2**32 + 1, np.uint64(2**64 - 1), 2**70, -(2**70)]


def dose_for_fluence(fluence, cartesian_product=False):
    return dose_from_fluence(100.0, PROTON, fluence, cartesian_product=cartesian_product)


def bortfeld_for_fluence(fluence, cartesian_product=False):
    return dose_bortfeld(10.0, fluence, 150.0, cartesian_product=cartesian_product)


@pytest.mark.parametrize("function", [dose_for_fluence, bortfeld_for_fluence])
@pytest.mark.parametrize("cartesian_product", [False, True])
@pytest.mark.parametrize("fluence", LARGE_INPUTS, ids=repr)
def test_large_integer_fluence_matches_float(function, cartesian_product, fluence):
    expected = function(float(LARGE))

    np.testing.assert_allclose(function(fluence, cartesian_product), expected, rtol=1e-12)


@pytest.mark.parametrize("cartesian_product", [False, True])
def test_uint64_array_above_int64_range_does_not_wrap(cartesian_product):
    value = 2**64 - 1
    fluence = np.array([value], dtype=np.uint64)

    result = dose_for_fluence(fluence, cartesian_product)

    np.testing.assert_allclose(result, dose_for_fluence(float(value)), rtol=1e-12)


@pytest.mark.parametrize("cartesian_product", [False, True])
@pytest.mark.parametrize("fluence", [10**400, [10**400]], ids=["scalar", "list"])
def test_integer_beyond_float_range_raises_value_error(cartesian_product, fluence):
    with pytest.raises(ValueError, match="too large"):
        dose_for_fluence(fluence, cartesian_product)


def test_broadcast_integer_beyond_float_range_raises_value_error():
    with pytest.raises(ValueError, match="too large"):
        dose_from_fluence([100.0, 150.0], PROTON, 10**400)


@pytest.mark.parametrize("wrap", [lambda v: v, lambda v: [v]], ids=["scalar", "list"])
@pytest.mark.parametrize("value", OVERSIZED_IDS, ids=repr)
def test_oversized_ids_raise_value_error(value, wrap):
    with pytest.raises(ValueError, match=f"invalid material ID: {int(value)}"):
        electron_range(1.0, PROTON, material=wrap(value))

    with pytest.raises(ValueError, match=f"Invalid stopping power source ID: {int(value)}"):
        mass_stopping_power(100.0, PROTON, source=wrap(value))

    with pytest.raises(ValueError, match=f"Invalid electron range model ID: {int(value)}"):
        electron_range(1.0, PROTON, model=wrap(value))


@pytest.mark.parametrize("wrap", [lambda v: v, lambda v: [v]], ids=["scalar", "list"])
@pytest.mark.parametrize("value", OVERSIZED_IDS, ids=repr)
def test_track_width_oversized_model_ids_raise_value_error(value, wrap):
    with pytest.raises(ValueError, match=f"Invalid electron range model ID: {int(value)}"):
        track_width(1.0, PROTON, model=wrap(value))


def test_oversized_ids_in_uint64_array_raise_value_error():
    values = np.array([2**64 - 1], dtype=np.uint64)

    with pytest.raises(ValueError, match="invalid material ID"):
        electron_range(1.0, PROTON, material=values)

    with pytest.raises(ValueError, match="Invalid stopping power source ID"):
        mass_stopping_power(100.0, PROTON, source=values)

    with pytest.raises(ValueError, match="Invalid electron range model ID"):
        electron_range(1.0, PROTON, model=values)
