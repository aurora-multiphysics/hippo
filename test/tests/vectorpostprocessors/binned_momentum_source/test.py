"""Check the binned momentum source and Darcy factor against the prescribed channel."""

import unittest

import numpy as np
from numpy.testing import assert_allclose

HEIGHT = 0.2  # m
HYDRAULIC_DIAMETER = 2 * HEIGHT
DENSITY = 2.0  # kg/m^3
NY = 16
BULK_VELOCITY = 1.0  # m/s
MU = 0.01  # Pa s at 300 K
TOL = {"rtol": 1e-10, "atol": 1e-12}


def bin_averages(values):
    """Project equal-volume row values into the two reversed tail bins and the head."""
    # The tail spans the middle half of the channel. The head spans all rows.
    tail = -values[NY // 4 : 3 * NY // 4].mean()
    return np.array([tail, tail, values.mean()])


def expected_source():
    # mu * U'' is constant except for the half-cell gradient at each no-slip wall.
    source = np.full(NY, -12 * MU * BULK_VELOCITY / HEIGHT**2)
    source[[0, -1]] *= 0.75
    return bin_averages(source)


def expected_velocity():
    # Sample the parabolic profile at cell centres before averaging.
    y = (np.arange(NY) + 0.5) * HEIGHT / NY
    velocity = 6 * BULK_VELOCITY * y * (HEIGHT - y) / HEIGHT**2
    return bin_averages(velocity)


def expected_friction_factor():
    velocity = expected_velocity()
    return -2 * HYDRAULIC_DIAMETER * expected_source() / (DENSITY * velocity * np.abs(velocity))


class TestFoamBinnedMomentumSource(unittest.TestCase):
    def read_csv(self, case, name, prefix="channel"):
        data = np.genfromtxt(
            f"{case}/{prefix}_{name}_0000.csv", delimiter=",", names=True, ndmin=1
        )
        self.assertEqual(data.shape, (3,))
        return data

    def check_bins(self, data, **quantities):
        expected = {
            "region": [0, 0, 1],
            "bin": [0, 1, 0],
            "x": [0.875, 0.625, 0.25],
            "y": [0.1] * 3,
            "z": [0.05] * 3,
            **quantities,
        }
        for name, values in expected.items():
            with self.subTest(column=name):
                assert_allclose(data[name], values, **TOL)

    def check_case(self, case):
        self.check_bins(
            self.read_csv(case, "momentum"),
            source=expected_source(),
            velocity=expected_velocity(),
            density=[DENSITY] * 3,
        )
        # Physical order is head 0, tail 1, tail 0.
        with self.subTest(column="sample_source"):
            samples = self.read_csv(case, "sample_source")
            assert_allclose(samples["sample_source"], expected_source()[::-1], **TOL)

    def test_fluid(self):
        self.check_case("forward")

    def test_isothermal_fluid(self):
        self.check_case("isothermal")

    def test_derived_fluid(self):
        self.check_case("derived")

    def check_darcy(self, prefix, factors, flags):
        self.check_bins(
            self.read_csv("forward", "darcy", prefix),
            friction_factor=factors,
            fallback_used=flags,
        )
        samples = self.read_csv("forward", "sample_factor", prefix)
        assert_allclose(samples["sample_factor"], factors[::-1], **TOL)

    def test_darcy(self):
        for prefix in ("channel", "standalone"):
            with self.subTest(prefix=prefix):
                self.check_darcy(prefix, expected_friction_factor(), [0, 0, 0])

    def test_mixed_fallback(self):
        # Only the full-height head has a mean speed below 1.1 m/s.
        factors = expected_friction_factor()
        factors[2] = 0.02
        self.check_darcy("fallback", factors, [0, 0, 1])

    def test_zero_fallback(self):
        # A supplied zero is a valid factor and still sets the flag.
        self.check_darcy("zero", np.zeros(3), [1, 1, 1])
