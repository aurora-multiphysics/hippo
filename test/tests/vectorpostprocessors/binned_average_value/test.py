"""Analytical checks for volume-weighted OpenFOAM field averages."""

import unittest

import numpy as np

DT = 0.01
TOL = {"rtol": 1e-12, "atol": 1e-14}

# In foam/0/U, the first four cells are initialised with U_A and the last four
# with U_B. Their total volumes are 0.016 and 0.024 m^3 respectively.
U_A = np.array([2.0, -1.0, 3.0])
U_B = np.array([-1.0, 2.0, -2.0])
U_AVERAGE = 0.4 * U_A + 0.6 * U_B

SECTION_X = np.array([0.8, 0.4, 0.1])
# In 'tail head' order, tail bin 0 contains only U_B, tail bin 1 contains equal
# volumes of U_A and U_B, and head bin 0 contains only U_A.
SECTION_U = np.array([U_B, (U_A + U_B) / 2, U_A])


class TestFoamBinnedAverageValue(unittest.TestCase):
    """Verify the same field averages in serial and on two MPI ranks."""

    ranks = (0,)

    def read_csv(self, name, step=1, rank=None):
        filename = f"average_{name}_{step:04d}.csv"
        if rank is not None:
            filename += f".{rank}"
        return np.genfromtxt(filename, delimiter=",", names=True, ndmin=1)

    def assert_samples(self, name, step, expected):
        for rank in self.ranks:
            with self.subTest(name=name, step=step, rank=rank):
                samples = self.read_csv(name, step, rank)[name]
                self.assertEqual(samples.shape, (3,))
                np.testing.assert_allclose(samples, expected, **TOL)

    def test_spatial_samples(self):
        # Points are ordered by increasing x, opposite to the source vectors.
        self.assert_samples("sample_temperature", 0, [300.0, 300.0, 300.0])
        for step in (1, 2):
            self.assert_samples("sample_temperature", step, SECTION_X[::-1] * step * DT)
            self.assert_samples("sample_velocity", step, [2.0, -0.5, 1.0])
            self.assert_samples("sample_volume", step, [0.008, 0.016, 0.016])

    def test_constant_scalar(self):
        for name, count in (("temperature", 1), ("temperature_sections", 3)):
            with self.subTest(name=name):
                data = self.read_csv(name, step=0)
                np.testing.assert_allclose(
                    data["average"], np.full(count, 300.0), **TOL
                )

    def test_scalar_average(self):
        # postprocessorTest prescribes T = x*t. The volume-weighted mean x is 0.5
        # for the channel and equals each bin centre where bin and cell faces align.
        for step in (1, 2):
            with self.subTest(step=step):
                time = step * DT
                whole = self.read_csv("temperature", step)
                sections = self.read_csv("temperature_sections", step)

                np.testing.assert_allclose(whole["average"], [0.5 * time], **TOL)
                np.testing.assert_allclose(sections["average"], SECTION_X * time, **TOL)

    def test_vector_components(self):
        for component, expected in (
            ("x", [U_AVERAGE[0]]),
            ("y", [U_AVERAGE[1]]),
            ("z", SECTION_U[:, 2]),
        ):
            with self.subTest(component=component):
                data = self.read_csv(f"velocity_{component}")
                np.testing.assert_allclose(data["average"], expected, **TOL)

    def test_vector_magnitude(self):
        expected = 0.4 * np.linalg.norm(U_A) + 0.6 * np.linalg.norm(U_B)
        np.testing.assert_allclose(self.read_csv("speed")["average"], [expected], **TOL)

    def test_default_component(self):
        default = self.read_csv("speed_default")
        explicit = self.read_csv("speed")
        np.testing.assert_allclose(default["average"], explicit["average"], **TOL)

    def test_normal_projection(self):
        for name, normal in (
            ("velocity_normal", [1, 0, 0]),
            ("velocity_diagonal", [1, 1, 0]),
        ):
            with self.subTest(name=name):
                expected = np.dot(U_AVERAGE, normal) / np.linalg.norm(normal)
                np.testing.assert_allclose(
                    self.read_csv(name)["average"], [expected], **TOL
                )

    def test_multiple_regions(self):
        data = self.read_csv("velocity_sections")
        np.testing.assert_array_equal(data["region"], [0, 0, 1])
        np.testing.assert_array_equal(data["bin"], [0, 1, 0])
        np.testing.assert_allclose(data["x"], SECTION_X, **TOL)
        np.testing.assert_allclose(data["y"], 0.1, **TOL)
        np.testing.assert_allclose(data["z"], 0.1, **TOL)
        # The two tail bins point along -x and the head bin along +x.
        expected = SECTION_U[:, 0] * [-1, -1, 1]
        np.testing.assert_allclose(data["average"], expected, **TOL)

    def test_repeated_execution(self):
        # These variables are not time dependent so shouldn't change between steps
        for name in (
            "velocity_x",
            "velocity_y",
            "velocity_z",
            "speed",
            "speed_default",
            "velocity_normal",
            "velocity_sections",
            "velocity_diagonal",
        ):
            with self.subTest(name=name):
                first = self.read_csv(name, step=1)
                second = self.read_csv(name, step=2)
                np.testing.assert_array_equal(first["average"], second["average"])


class TestParallelFoamBinnedAverageValue(TestFoamBinnedAverageValue):
    """Require independent samples from both ranks, including remote bins."""

    ranks = (0, 1)
