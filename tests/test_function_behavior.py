import numpy as np
import pytest

import pyamtrack.particles
from pyamtrack.converters import beta_from_energy, energy_from_beta
from pyamtrack.stopping import electron_range

PROTON = pyamtrack.particles.proton


test_cases = [
    (beta_from_energy, {"particle": PROTON}, 0, 1000),
    (energy_from_beta, {"particle": PROTON}, 0, 0.999),
    (electron_range, {"particle": PROTON}, 0, 1000),
]


@pytest.mark.parametrize("beta", [0.0, 0.1, 0.5, 0.999])
def test_energy_from_beta_accepts_valid_beta(beta):
    assert energy_from_beta(beta, particle=PROTON) >= 0.0


@pytest.mark.parametrize("beta", [-1.0, -0.1])
def test_energy_from_beta_rejects_negative_beta(beta):
    with pytest.raises((IndexError, ValueError)):
        energy_from_beta(beta, particle=PROTON)


@pytest.mark.parametrize("beta", [1.0, 1.1])
def test_energy_from_beta_rejects_beta_not_below_one(beta):
    with pytest.raises((IndexError, ValueError)):
        energy_from_beta(beta, particle=PROTON)


def test_energy_from_beta_rejects_array_outside_range():
    with pytest.raises((ValueError, RuntimeError)):
        energy_from_beta([0.1, 1.0], particle=PROTON)
