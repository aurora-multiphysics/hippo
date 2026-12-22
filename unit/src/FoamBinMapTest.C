#include "HippoObjectUnitTest.h"
#include "FoamBinMap.h"
#include "FoamBoxBinning.h"
#include "MultiAppGeneralFieldTransfer.h"

class FoamBinMapTest : public HippoObjectUnitTest
{
protected:
  const FoamBoxBinning &
  box(const std::string & name, Real origin, Real normal, Real length, unsigned int nbins)
  {
    auto params = _factory.getValidParams("FoamBoxBinning");
    params.set<Point>("origin") = point(origin);
    params.set<RealVectorValue>("normal") = RealVectorValue(normal, 0, 0);
    params.set<Real>("length") = length;
    params.set<Real>("width") = 0.2;
    params.set<Real>("height") = 0.2;
    params.set<unsigned int>("nbins") = nbins;
    return addUserObject<FoamBoxBinning>("FoamBoxBinning", name, params);
  }

  static Point point(Real x) { return Point(x, 0.1, 0.1); }

  // From x = 1 towards -x, two bins of length 0.4 have centres at 0.8 and 0.4.
  const FoamBoxBinning & tail = box("tail", 1, -1, 0.8, 2);

  // From x = 0 towards +x, two bins of length 0.1 have centres at 0.05 and 0.15.
  const FoamBoxBinning & head = box("head", 0, 1, 0.2, 2);

  const FoamBinMap map{{tail, head}};

  // Increasing x: head 0 (global 2) | head 1 (global 3) | tail 1 (global 1) | tail 0 (global 0)
  // Nominal x:    0.0 <= x < 0.1    | 0.1 <= x < 0.2    | 0.2 < x <= 0.6    | 0.6 < x <= 1.0
  VectorPostprocessorValue values{1.0, -0.5, 2.0, 3.0};
};

TEST_F(FoamBinMapTest, GlobalBinOffsets)
{
  const auto & extra = box("extra", 1.2, 1, 0.6, 3);
  const FoamBinMap bins({tail, extra, head});

  // The regions contain 2, 3 and 2 bins. The final offset is the total.
  EXPECT_EQ(bins.numBins(), 7u);
  EXPECT_EQ(bins.binOffsets(), (std::vector<unsigned int>{0, 2, 5, 7}));
}

TEST_F(FoamBinMapTest, SpatialSampling)
{
  // Sample at the bin centres for x = 0.05 and 0.40, and off-centre for x = 0.18 and 0.95.
  EXPECT_EQ(map.bin(point(0.05)), 2u);
  EXPECT_EQ(map.bin(point(0.18)), 3u);
  EXPECT_EQ(map.bin(point(0.40)), 1u);
  EXPECT_EQ(map.bin(point(0.95)), 0u);

  EXPECT_DOUBLE_EQ(map.spatialValue(point(0.05), values, "velocity"), 2.0);
  EXPECT_DOUBLE_EQ(map.spatialValue(point(0.18), values, "velocity"), 3.0);
  EXPECT_DOUBLE_EQ(map.spatialValue(point(0.40), values, "velocity"), -0.5);
  EXPECT_DOUBLE_EQ(map.spatialValue(point(0.95), values, "velocity"), 1.0);
}

TEST_F(FoamBinMapTest, BinBoundaries)
{
  // Each internal boundary belongs to local bin 1, downstream in its own region.
  EXPECT_EQ(map.bin(point(0.1)), 3u);
  EXPECT_DOUBLE_EQ(map.spatialValue(point(0.1), values, "velocity"), 3.0);
  EXPECT_EQ(map.bin(point(0.6)), 1u);
  EXPECT_DOUBLE_EQ(map.spatialValue(point(0.6), values, "velocity"), -0.5);

  // Both regions exclude their downstream face at x = 0.2.
  EXPECT_EQ(map.bin(point(0.2)), std::nullopt);

  // The tail includes its upstream face at x = 1.
  EXPECT_EQ(map.bin(point(1.0)), 0u);
}

TEST_F(FoamBinMapTest, RegionOrdering)
{
  // Putting the head first shifts the tail indices up by two without reversing either region.
  const FoamBinMap reordered({head, tail});
  EXPECT_EQ(reordered.binOffsets(), (std::vector<unsigned int>{0, 2, 4}));
  EXPECT_EQ(reordered.bin(point(0.05)), 0u);
  EXPECT_EQ(reordered.bin(point(0.15)), 1u);
  EXPECT_EQ(reordered.bin(point(0.4)), 3u);
  EXPECT_EQ(reordered.bin(point(0.8)), 2u);
}

TEST_F(FoamBinMapTest, OutsideDomain)
{
  EXPECT_EQ(map.bin(point(1.1)), std::nullopt);
  EXPECT_EQ(map.spatialValue(point(1.1), values, "velocity"), GeneralFieldTransfer::OutOfMeshValue);

  // A point outside every region needs no field data, so an empty vector is valid here.
  EXPECT_EQ(map.spatialValue(point(-0.1), {}, "velocity"), GeneralFieldTransfer::OutOfMeshValue);
}

TEST_F(FoamBinMapTest, OverlappingRegions)
{
  // The tail extends down to x = 0.2 and the other box reaches 0.3, so both contain 0.25.
  const auto & other = box("other", 0, 1, 0.3, 2);
  const FoamBinMap overlapping({tail, other});
  EXPECT_DEATH(overlapping.spatialValue(point(0.25), values, "velocity"),
               "belongs to both binning regions 'tail' and 'other'");
}

TEST_F(FoamBinMapTest, BeforeEvaluation)
{
  EXPECT_DEATH(map.spatialValue(point(0.05), {}, "velocity"),
               "Cannot sample 'velocity'.*before its first successful evaluation");
}

TEST_F(FoamBinMapTest, IncorrectValueCount)
{
  // Global bin 0 is present in both vectors, but the map requires exactly four values.
  EXPECT_DEATH(map.spatialValue(point(0.8), {1.0, -0.5, 2.0}, "velocity"),
               "Cannot sample 'velocity': expected 4 bin values but received 3");
  EXPECT_DEATH(map.spatialValue(point(0.8), {1.0, -0.5, 2.0, 3.0, 4.0}, "velocity"),
               "Cannot sample 'velocity': expected 4 bin values but received 5");
}
