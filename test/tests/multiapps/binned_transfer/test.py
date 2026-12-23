"""Check the fields received by the one-dimensional parent in physical order."""

import unittest

import numpy as np

TOL = {"rtol": 1e-12, "atol": 1e-14}


class TestBinnedTransfer(unittest.TestCase):
    def check_fields(self, prefix, offset=0.0, fallback=None):
        local_x = np.array([0.1, 0.4, 0.8])
        # The tail points along -x. Its first sample averages equal volumes
        # with x velocities 2 and -1, and its second contains only -1.
        velocity = np.array([2.0, -0.5, 1.0])
        x = local_x + offset
        if fallback is not None:
            x = np.append(x, 1.1 + offset)
            velocity = np.append(velocity, fallback[0])

        for step, time in enumerate((0.0, 0.01, 0.02)):
            with self.subTest(time=time):
                samples = np.genfromtxt(
                    f"{prefix}_transferred_{step:04d}.csv", delimiter=",", names=True, ndmin=1
                )
                self.assertEqual(samples.shape, x.shape)
                np.testing.assert_allclose(samples["x"], x, **TOL)
                np.testing.assert_allclose(samples["y"], 0.1, **TOL)
                np.testing.assert_allclose(samples["z"], 0.1, **TOL)
                np.testing.assert_allclose(samples["velocity_cfd"], velocity, **TOL)

                # The child starts from 0/T and then prescribes T = x*t in its own frame.
                temperature = np.full_like(local_x, 300.0) if step == 0 else local_x * time
                if fallback is not None:
                    temperature = np.append(temperature, fallback[1])
                np.testing.assert_allclose(samples["temperature_cfd"], temperature, **TOL)

    def test_serial(self):
        self.check_fields("main")

    def test_parallel(self):
        self.check_fields("parallel")

    def test_extrapolation(self):
        self.check_fields("extrapolation", fallback=(-99, -999))

    def test_translated(self):
        self.check_fields("translated", offset=2.0)
