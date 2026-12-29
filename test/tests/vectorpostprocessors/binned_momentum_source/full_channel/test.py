"""Verify plane Poiseuille flow, wall forces, two-rank sampling and parent transfers."""

import unittest

import numpy as np
from numpy.testing import assert_allclose

HEIGHT = 0.2  # m
HYDRAULIC_DIAMETER = 2 * HEIGHT
DENSITY = 2.0  # kg/m^3
NY = 64
BULK_VELOCITY = 1.0  # m/s
MU = 0.01  # Pa s at 300 K
TOL = {"rtol": 1e-10, "atol": 1e-12}


# Continuous plane Poiseuille references, independent of the generated fields.
SOURCE = -12 * MU * BULK_VELOCITY / HEIGHT**2
REYNOLDS = DENSITY * BULK_VELOCITY * HYDRAULIC_DIAMETER / MU
DARCY = 96 / REYNOLDS
# The two wall rows recover 3/4 of the source. Midpoint sampling raises the mean speed.
SOURCE_N = SOURCE * (1 - 1 / (2 * NY))
VELOCITY_N = BULK_VELOCITY * (1 + 1 / (2 * NY**2))
DARCY_N = DARCY * (1 - 1 / (2 * NY)) / (1 + 1 / (2 * NY**2)) ** 2


def wall_force(amplitude, wall_speed):
    """Sum the two plate forces from the prescribed half-cell gradients."""
    area = 1.0 * 0.1  # m^2 per plate
    half_cell = HEIGHT / (2 * NY)
    y = np.array([half_cell, HEIGHT - half_cell])
    adjacent = wall_speed + 6 * amplitude * y * (HEIGHT - y) / HEIGHT**2
    return MU * area * np.sum((wall_speed - adjacent) / half_cell)


def read_csv(case, name, prefix="channel", step=0, rank=None):
    filename = f"{case}/{prefix}_{name}_{step:04d}.csv"
    if rank is not None:
        filename += f".{rank}"
    data = np.genfromtxt(filename, delimiter=",", names=True, ndmin=1)
    np.testing.assert_equal(data.shape, (3,))
    return data


class TestFullChannel(unittest.TestCase):
    def check_profile(self, case, amplitude, wall_speed, factor, prefix="channel", fallback=0):
        for step in (0, 1):
            with self.subTest(case=case, step=step, prefix=prefix):
                momentum = read_csv(case, "momentum", prefix, step)
                darcy = read_csv(case, "darcy", prefix, step)
                volumes = read_csv(case, "volume", prefix, step)
                for data in (momentum, darcy, volumes):
                    np.testing.assert_array_equal(data["bin"], [0, 1, 2])
                assert_allclose(momentum["source"], amplitude * SOURCE_N, **TOL)
                assert_allclose(momentum["velocity"], wall_speed + amplitude * VELOCITY_N, **TOL)
                assert_allclose(momentum["density"], DENSITY, **TOL)
                assert_allclose(darcy["friction_factor"], factor, **TOL)
                np.testing.assert_array_equal(darcy["fallback_used"], fallback)
                # The columns split 1-2-1 by centre, so geometric thirds would be incorrect.
                force = np.dot(momentum["source"], volumes["volume"])
                assert_allclose(force, wall_force(amplitude, wall_speed), **TOL)

    def test_forward(self):
        self.check_profile("cases/forward", 1, 0, DARCY_N)
        for name, column, reference in (
            ("momentum", "source", SOURCE),
            ("darcy", "friction_factor", DARCY),
        ):
            initial = read_csv("cases/forward", name)
            repeated = read_csv("cases/forward", name, step=1)
            for field in initial.dtype.names:
                assert_allclose(repeated[field], initial[field], **TOL)
            assert_allclose(initial[column], reference, rtol=0.01, atol=0)

    def test_reverse(self):
        self.check_profile("cases/reverse", -1, 0, DARCY_N)

    def test_accelerating(self):
        # Moving both walls at 2 m/s reverses the curvature but keeps the mean flow positive.
        factor = 2 * HYDRAULIC_DIAMETER * SOURCE_N / (DENSITY * (2 - VELOCITY_N) ** 2)
        self.check_profile("cases/accelerating", -1, 2, factor)

    def test_uniform(self):
        self.check_profile("cases/uniform", 0, 1, 0)
        self.check_profile("cases/uniform", 0, 1, 0.02, prefix="equality", fallback=1)


class TestParallelChannel(unittest.TestCase):
    def test_parallel(self):
        for step in (0, 1):
            for name, sample, column, expected in (
                ("momentum", "sample_source", "source", SOURCE_N),
                ("darcy", "sample_factor", "friction_factor", DARCY_N),
            ):
                with self.subTest(step=step, name=name):
                    serial = read_csv("cases/forward", name, step=step)
                    parallel = read_csv("cases/parallel", name, step=step)
                    for field in serial.dtype.names:
                        assert_allclose(parallel[field], serial[field], **TOL)
                    assert_allclose(parallel[column], expected, **TOL)
                    for rank in (0, 1):
                        samples = read_csv("cases/parallel", sample, step=step, rank=rank)
                        # Sampling returns the stored bin value without further arithmetic.
                        np.testing.assert_array_equal(samples[sample], parallel[column])
                        assert_allclose(samples[sample], serial[column], **TOL)


class TestMomentumTransfer(unittest.TestCase):
    def test_transfers(self):
        for case, field, reference in (
            ("source", "momentum_source_cfd", SOURCE_N),
            ("factor", "friction_factor_cfd", DARCY_N),
        ):
            for step in (0, 1):
                with self.subTest(case=case, step=step):
                    samples = read_csv(f"cases/{case}", "transferred", "parent", step)
                    self.assertCountEqual(samples.dtype.names, ["id", "x", "y", "z", field])
                    assert_allclose(samples["x"], [1 / 6, 1 / 2, 5 / 6], **TOL)
                    assert_allclose(samples["y"], 0.1, **TOL)
                    assert_allclose(samples["z"], 0.05, **TOL)
                    assert_allclose(samples[field], reference, **TOL)
