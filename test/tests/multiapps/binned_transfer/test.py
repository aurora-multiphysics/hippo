"""Check the fields received by the one-dimensional parent in physical order."""

import unittest

import numpy as np

TOL = {"rtol": 1e-12, "atol": 1e-14}


class TestBinnedTransfer(unittest.TestCase):
    def test_transferred_fields(self):
        x = np.array([0.1, 0.4, 0.8])
        for step, time in enumerate((0.0, 0.01, 0.02)):
            with self.subTest(time=time):
                samples = np.genfromtxt(
                    f"main_transferred_{step:04d}.csv", delimiter=",", names=True, ndmin=1
                )
                self.assertEqual(samples.shape, (3,))
                np.testing.assert_allclose(samples["x"], x, **TOL)
                np.testing.assert_allclose(samples["y"], 0.1, **TOL)
                np.testing.assert_allclose(samples["z"], 0.1, **TOL)

                # The tail points along -x. Its first sample averages equal volumes
                # with x velocities 2 and -1, and its second contains only -1.
                np.testing.assert_allclose(samples["velocity_cfd"], [2, -0.5, 1], **TOL)
                # The child starts from 0/T and prescribes T = x*t only after stepping.
                temperature = 300.0 if step == 0 else x * time
                np.testing.assert_allclose(samples["temperature_cfd"], temperature, **TOL)
