import numpy as np
import pytest
import pyamtrack.particles

from pyamtrack.converters import (
    beta_from_energy,
    dose_from_fluence,
    energy_from_beta,
    energy_from_energy_per_amu,
    energy_from_gamma,
    energy_from_momentum,
    energy_per_amu_from_energy,
    fluence_from_dose,
    gamma_from_energy,
    momentum_from_energy,
)
from pyamtrack.stopping import StoppingPowerSource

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

SIMPLE_CONVERTERS = [
    (beta_from_energy, "energy_MeV", 100.0),
    (gamma_from_energy, "energy_MeV", 100.0),
    (momentum_from_energy, "energy_MeV", 100.0),
    (energy_from_beta, "beta", 0.5),
    (energy_from_gamma, "gamma", 1.5),
    (energy_from_momentum, "momentum", 100.0),
    (energy_per_amu_from_energy, "energy_MeV", 100.0),
    (energy_from_energy_per_amu, "energy_MeV_u", 100.0),
]


@pytest.mark.parametrize("func, argument_name, valid", SIMPLE_CONVERTERS)
@pytest.mark.parametrize("cartesian_product", [False, True])
@pytest.mark.parametrize(
    "value, expected_type",
    [("a", "str"), (True, "bool")],
    ids=["str", "bool"],
)
def test_converters_reject_non_numeric_scalar(func, argument_name, valid, value, expected_type, cartesian_product):
    with pytest.raises(TypeError, match=f"{argument_name}: Expected numeric value, got: {expected_type}"):
        func(value, PROTON, cartesian_product=cartesian_product)


@pytest.mark.parametrize("func, argument_name, valid", SIMPLE_CONVERTERS)
@pytest.mark.parametrize("cartesian_product", [False, True])
def test_converters_reject_non_numeric_list_element(func, argument_name, valid, cartesian_product):
    with pytest.raises(TypeError, match=f"{argument_name}: Expected numeric value, got: str"):
        func([valid, "a"], PROTON, cartesian_product=cartesian_product)


@pytest.mark.parametrize(
    "func, args, match",
    [
        (dose_from_fluence, ("a", PROTON, 1e9), "energy_MeV: Expected numeric value, got: str"),
        (dose_from_fluence, (100.0, PROTON, True), "fluence_cm2: Expected numeric value, got: bool"),
        (fluence_from_dose, ("a", PROTON, 1.0), "energy_MeV: Expected numeric value, got: str"),
        (fluence_from_dose, (100.0, PROTON, "a"), "dose: Expected numeric value, got: str"),
    ],
)
@pytest.mark.parametrize("cartesian_product", [False, True])
def test_dose_fluence_reject_non_numeric_inputs(func, args, match, cartesian_product):
    with pytest.raises(TypeError, match=match):
        func(*args, material=1, cartesian_product=cartesian_product)


DOSE_FLUENCE = [
    (dose_from_fluence, (100.0, PROTON, 1e9)),
    (fluence_from_dose, (100.0, PROTON, 1.0)),
]

VECTOR_SOURCES = [
    [2, 2],
    ["pstar", "pstar"],
    [StoppingPowerSource.PSTAR, 2],
    np.full(2, 2, dtype=np.int64),
    np.full(2, 2, dtype=np.int32),
    np.array(["pstar", "pstar"]),
    np.array([2, 2], dtype=object),
]


@pytest.mark.parametrize("func, args", DOSE_FLUENCE)
@pytest.mark.parametrize("source", VECTOR_SOURCES)
def test_dose_fluence_accept_vector_source(func, args, source):
    expected = func(*args, material=1, stopping_power_source=2)
    result = func(*args, material=1, stopping_power_source=source)

    np.testing.assert_allclose(result, [expected, expected])


@pytest.mark.parametrize("func, args", DOSE_FLUENCE)
def test_dose_fluence_vector_source_matches_per_element_calls(func, args):
    energies = [100.0, 150.0]
    result = func(energies, args[1], args[2], material=1, stopping_power_source=[2, 2])

    expected = [func(energy, args[1], args[2], material=1, stopping_power_source=2) for energy in energies]
    np.testing.assert_allclose(result, expected)


def test_dose_from_fluence_vector_source_cartesian_product():
    result = dose_from_fluence(
        [100.0, 150.0], PROTON, 1e9, material=1, stopping_power_source=[2, 1], cartesian_product=True
    )

    expected = np.array(
        [
            [dose_from_fluence(energy, PROTON, 1e9, material=1, stopping_power_source=source) for source in [2, 1]]
            for energy in [100.0, 150.0]
        ]
    )
    np.testing.assert_allclose(result, expected)


@pytest.mark.parametrize("func, args", DOSE_FLUENCE)
@pytest.mark.parametrize(
    "source, error_type, match",
    [
        ([2, 4], ValueError, "stopping_power_source: Invalid stopping power source ID: 4"),
        ([2, "invalid"], ValueError, "stopping_power_source: Invalid stopping power source string: invalid"),
        (
            [2, True],
            TypeError,
            r"stopping_power_source must be an integer, string, or StoppingPowerSource \(not bool\)",
        ),
        ([2, 2.0], TypeError, "stopping_power_source: Invalid stopping power source type"),
        (np.array([2, 99]), ValueError, "stopping_power_source: Invalid stopping power source ID: 99"),
    ],
)
def test_dose_fluence_rejects_invalid_vector_source_elements(func, args, source, error_type, match):
    with pytest.raises(error_type, match=match):
        func(*args, material=1, stopping_power_source=source)


def test_dose_from_fluence_rejects_incompatible_vector_source_length():
    with pytest.raises(ValueError, match="Incompatible lists/arrays size"):
        dose_from_fluence([100.0, 150.0], PROTON, 1e9, material=1, stopping_power_source=[2])
