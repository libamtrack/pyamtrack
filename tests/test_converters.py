import numpy as np
import pytest
import pyamtrack.particles

from pyamtrack.converters import (
    beta_from_energy,
    dose_from_fluence,
    energy_from_beta,
    energy_from_momentum,
    fluence_from_dose,
    momentum_from_energy,
)

PROTON = pyamtrack.particles.proton
CARBON = pyamtrack.particles.from_string("12C")


def test_dose_fluence_round_trip_default_source():
    fluence = 1e9
    dose = dose_from_fluence(100.0, PROTON, fluence, material=1, stopping_power_source=0)
    result = fluence_from_dose(100.0, PROTON, dose, material=1, stopping_power_source=0)

    assert result == pytest.approx(fluence, rel=1e-6)


@pytest.mark.parametrize("func, args", [
    (dose_from_fluence, (100.0, PROTON, 1e9)),
    (fluence_from_dose, (100.0, PROTON, 1.0)),
])
@pytest.mark.parametrize("source", [-1, 4])
def test_dose_fluence_rejects_invalid_source(func, args, source):
    with pytest.raises(ValueError):
        func(*args, material=1, stopping_power_source=source)


@pytest.mark.parametrize("func, args", [
    (dose_from_fluence, (100.0, PROTON, 1e9)),
    (fluence_from_dose, (100.0, PROTON, 1.0)),
])
@pytest.mark.parametrize("source", [2.0, True])
def test_dose_fluence_rejects_wrong_source_types(func, args, source):
    with pytest.raises(TypeError, match="stopping_power_source"):
        func(*args, material=1, stopping_power_source=source)

def test_beta_from_energy_accepts_energy_array_with_scalar_particle():
    energies = np.array([10.0, 100.0, 200.0])

    result = beta_from_energy(energies, particle=PROTON)

    expected = np.array([
        beta_from_energy(energy, particle=PROTON)
        for energy in energies
    ])

    assert result.shape == energies.shape
    np.testing.assert_allclose(result, expected)


def test_energy_from_beta_accepts_beta_array_with_scalar_particle():
    betas = np.array([0.1, 0.5, 0.8])

    result = energy_from_beta(betas, particle=PROTON)

    expected = np.array([
        energy_from_beta(beta, particle=PROTON)
        for beta in betas
    ])

    assert result.shape == betas.shape
    np.testing.assert_allclose(result, expected)


def test_beta_from_energy_cartesian_product():
    energies = np.array([10.0, 100.0])
    particles = [PROTON, CARBON]

    result = beta_from_energy(
        energies,
        particle=particles,
        cartesian_product=True,
    )

    expected = np.array([
        [
            beta_from_energy(energy, particle=particle)
            for particle in particles
        ]
        for energy in energies
    ])

    assert result.shape == expected.shape
    np.testing.assert_allclose(result, expected)

@pytest.mark.xfail(
    reason="Upstream libamtrack momentum conversion uses inconsistent mass constants: https://github.com/libamtrack/library/issues/314",
    strict=True,
)
@pytest.mark.parametrize("energy, particle", [(100.0, PROTON), (1200.0, CARBON)])
def test_momentum_energy_round_trip(energy, particle):
    momentum = momentum_from_energy(energy, particle)
    recovered_energy = energy_from_momentum(momentum, particle)

    assert recovered_energy == pytest.approx(energy, rel=1e-6)