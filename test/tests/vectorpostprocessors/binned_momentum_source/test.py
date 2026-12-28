"""Check Hippo channel outputs against the analytical bin averages and spatial samples."""

import unittest

import numpy as np
from numpy.testing import assert_allclose

HEIGHT = 0.2  # m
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


class TestFoamBinnedMomentumSource(unittest.TestCase):
    def read_csv(self, case, name):
        data = np.genfromtxt(
            f"{case}/channel_{name}_0000.csv", delimiter=",", names=True, ndmin=1
        )
        self.assertEqual(data.shape, (3,))
        return data

    def check_case(self, case):
        data = self.read_csv(case, "momentum")
        expected = {
            "region": [0, 0, 1],
            "bin": [0, 1, 0],
            "x": [0.875, 0.625, 0.25],
            "y": [0.1] * 3,
            "z": [0.05] * 3,
            "source": expected_source(),
            "velocity": expected_velocity(),
            "density": [2] * 3,
        }
        for name, values in expected.items():
            with self.subTest(column=name):
                assert_allclose(data[name], values, **TOL)

        # Physical order is head 0, tail 1, tail 0.
        with self.subTest(column="sample_source"):
            samples = self.read_csv(case, "sample_source")
            assert_allclose(samples["sample_source"], expected["source"][::-1], **TOL)

    def test_fluid(self):
        self.check_case("forward")

    def test_isothermal_fluid(self):
        self.check_case("isothermal")

    def test_derived_fluid(self):
        self.check_case("derived")
