"""Check inferred vector transfers against the three prescribed source components."""

import unittest

import fluidfoam as ff
import numpy as np


def source_value(points, time):
    x, y, z = np.asarray(points).T
    return np.array(
        [1 + 2 * x + y + time, -4 + x - 3 * y + 2 * time, 7 - 2 * x + 5 * z - time]
    )


class TestTransfer(unittest.TestCase):
    def check_values(self, nearest=False):
        # Calculate source node coordinates
        x_nodes = np.linspace(0, 1, 4)
        y_nodes = np.linspace(0, 1, 5)
        z_nodes = np.linspace(0, 1, 4)
        samples = np.array(
            [(x, y, z) for x in x_nodes for y in y_nodes for z in z_nodes]
        )

        for boundary in (None, "left", "right", "bottom", "top", "front", "back"):
            points = np.column_stack(
                ff.readmesh(
                    "child_case", boundary=boundary, precision=17, verbose=False
                )
            )
            # Find closest points on Foam mesh
            if nearest:
                nearest_samples = []
                for point in points:
                    squared_distances = np.sum((samples - point) ** 2, axis=1)
                    nearest_samples.append(samples[np.argmin(squared_distances)])
                points = np.array(nearest_samples)

            for time in (1, 2, 3):
                with self.subTest(boundary=boundary, time=time):
                    actual = np.asarray(
                        ff.readvector(
                            "child_case",
                            time_name=str(time),
                            name="transferVector",
                            boundary=boundary,
                            precision=17,
                            verbose=False,
                        )
                    ).reshape(3, -1)

                    # OpenFOAM may write one uniform vector for all target points.
                    if actual.shape[1] == 1:
                        actual = np.repeat(actual, len(points), axis=1)

                    expected = source_value(points, time)
                    np.testing.assert_allclose(
                        actual,
                        expected,
                        atol=1e-12,
                        rtol=0,
                    )

    def test_shape(self):
        self.check_values()

    def test_nearest(self):
        self.check_values(nearest=True)
