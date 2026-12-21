"""Check FoamBinnedVolume on a channel with two axial cell sizes."""

import unittest

import numpy as np

LENGTH = 1.0
SIDE = 0.2
AREA = SIDE**2
FINE_VOLUME = AREA * 0.1
COARSE_VOLUME = AREA * 0.2
TOL = {"rtol": 1e-12, "atol": 1e-14}


class TestFoamBinnedVolume(unittest.TestCase):
    """Verify the same analytical results in serial and parallel."""

    def read_csv(self, name, step=1):
        filename = f"bins_{name}_{step:04d}.csv"
        data = np.genfromtxt(filename, delimiter=",", names=True, ndmin=1)
        columns = ("region", "bin", "x", "y", "z", "volume")
        self.assertCountEqual(data.dtype.names, columns)
        np.testing.assert_allclose(data["y"], SIDE / 2, **TOL)
        np.testing.assert_allclose(data["z"], SIDE / 2, **TOL)
        return data

    def test_uniform_bins(self):
        data = self.read_csv("volume")
        nbins = 5
        dx = LENGTH / nbins
        np.testing.assert_array_equal(data["region"], 0)
        np.testing.assert_array_equal(data["bin"], np.arange(nbins))
        np.testing.assert_allclose(data["x"], (np.arange(nbins) + 0.5) * dx, **TOL)
        np.testing.assert_allclose(data["volume"], AREA * dx, **TOL)

    def test_total_volume(self):
        data = self.read_csv("total")
        np.testing.assert_array_equal(data["region"], [0])
        np.testing.assert_array_equal(data["bin"], [0])
        np.testing.assert_allclose(data["x"], [LENGTH / 2], **TOL)
        np.testing.assert_allclose(data["volume"], [AREA * LENGTH], **TOL)

    def test_conservation(self):
        total = self.read_csv("total")["volume"][0]
        for name in ("volume", "sections"):
            with self.subTest(name=name):
                volume = self.read_csv(name)["volume"]
                np.testing.assert_allclose(volume.sum(), total, **TOL)

    def test_multiple_regions(self):
        data = self.read_csv("sections")
        # Tail comes first in the input. Its first bin includes the cell at x = 0.25.
        np.testing.assert_array_equal(data["region"], [0, 0, 0, 1])
        np.testing.assert_array_equal(data["bin"], [0, 1, 2, 0])
        np.testing.assert_allclose(data["x"], [0.375, 0.625, 0.875, 0.125], **TOL)
        expected = [
            3 * FINE_VOLUME,
            FINE_VOLUME + COARSE_VOLUME,
            COARSE_VOLUME,
            2 * FINE_VOLUME,
        ]
        np.testing.assert_allclose(data["volume"], expected, **TOL)

    def test_reverse_direction(self):
        data = self.read_csv("reverse")
        np.testing.assert_array_equal(data["region"], 0)
        np.testing.assert_array_equal(data["bin"], [0, 1, 2])
        np.testing.assert_allclose(data["x"], [0.875, 0.625, 0.375], **TOL)
        # The downstream face now excludes the fine cell centred at x = 0.25.
        expected = [COARSE_VOLUME, COARSE_VOLUME + FINE_VOLUME, 2 * FINE_VOLUME]
        np.testing.assert_allclose(data["volume"], expected, **TOL)

    def test_repeated_execution(self):
        initial = self.read_csv("volume", step=0)
        final = self.read_csv("volume")
        for column in initial.dtype.names:
            with self.subTest(column=column):
                np.testing.assert_array_equal(initial[column], final[column])
