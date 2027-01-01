"""0-D, strided and transposed arrays must behave like their plain equivalents."""

import numpy as np
import pytest

import pyamtrack
from pyamtrack.converters import beta_from_energy, dose_from_fluence, fluence_from_dose
from pyamtrack.stopping import electron_range, mass_stopping_power, stopping_power

PROTON = pyamtrack.particles.proton


def call_stopping_power(**kwargs):
    return stopping_power(**{"energy_MeV": 100.0, "particle": PROTON, **kwargs})


def call_mass_stopping_power(**kwargs):
    return mass_stopping_power(**{"energy_MeV": 100.0, "particle": PROTON, **kwargs})


def call_dose_from_fluence(**kwargs):
    return dose_from_fluence(**{"energy_MeV": 100.0, "particle": PROTON, "fluence_cm2": 1e8, **kwargs})


def call_fluence_from_dose(**kwargs):
    return fluence_from_dose(**{"energy_MeV": 100.0, "particle": PROTON, "dose": 1.0, **kwargs})


def call_beta_from_energy(**kwargs):
    return beta_from_energy(**{"particle": PROTON, **kwargs})


def call_electron_range(**kwargs):
    return electron_range(**{"particle": PROTON, **kwargs})


# Values are 2x3 so that a transpose differs from a plain reshape.
ENERGIES = np.array([[100.5, 50.25, 20.0], [10.0, 70.0, 150.0]])
IDS = np.array([[2, 1, 1], [1, 2, 1]])

CASES = [
    (call_stopping_power, "source", IDS),
    (call_stopping_power, "material", IDS),
    (call_stopping_power, "energy_MeV", ENERGIES),
    (call_mass_stopping_power, "source", IDS),
    (call_dose_from_fluence, "stopping_power_source", IDS),
    (call_dose_from_fluence, "fluence_cm2", ENERGIES),
    (call_fluence_from_dose, "stopping_power_source", IDS),
    (call_fluence_from_dose, "energy_MeV", ENERGIES),
    (call_beta_from_energy, "energy_MeV", ENERGIES),
    (call_electron_range, "energy_MeV", ENERGIES),
]


@pytest.mark.parametrize("cartesian_product", [False, True])
@pytest.mark.parametrize("function, name, values", CASES)
def test_0d_array_acts_as_scalar(function, name, values, cartesian_product):
    scalar = values[0, 0].item()

    result = function(**{name: np.array(scalar)}, cartesian_product=cartesian_product)

    assert np.ndim(result) == 0
    np.testing.assert_allclose(result, function(**{name: scalar}))


@pytest.mark.parametrize("cartesian_product", [False, True])
@pytest.mark.parametrize("function, name, values", CASES)
def test_list_of_0d_arrays_acts_as_list(function, name, values, cartesian_product):
    scalars = values[0].tolist()

    result = function(**{name: [np.array(value) for value in scalars]}, cartesian_product=cartesian_product)

    np.testing.assert_allclose(result, [function(**{name: value}) for value in scalars])


@pytest.mark.parametrize("cartesian_product", [False, True])
@pytest.mark.parametrize("step", [2, -1])
@pytest.mark.parametrize("function, name, values", CASES)
def test_strided_array_matches_scalar_calls(function, name, values, step, cartesian_product):
    view = values.ravel()[::step]

    result = function(**{name: view}, cartesian_product=cartesian_product)

    np.testing.assert_allclose(result, [function(**{name: value}) for value in view.tolist()])


@pytest.mark.parametrize("function, name, values", CASES)
def test_transposed_array_keeps_element_positions(function, name, values):
    result = function(**{name: values.T}, cartesian_product=True)

    expected = [[function(**{name: value}) for value in row] for row in values.T.tolist()]
    np.testing.assert_allclose(result, expected)


def test_0d_source_broadcasts_over_energy_list():
    energies = [100.0, 50.0]

    result = call_stopping_power(energy_MeV=energies, source=np.array(2))

    np.testing.assert_allclose(result, call_stopping_power(energy_MeV=energies, source=2))


def test_0d_source_with_invalid_id_is_rejected():
    with pytest.raises(ValueError, match="source: Invalid stopping power source ID: 7"):
        call_stopping_power(source=np.array(7))
