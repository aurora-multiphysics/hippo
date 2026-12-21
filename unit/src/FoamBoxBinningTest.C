#include "HippoObjectUnitTest.h"
#include "FoamBoxBinning.h"

#include <cmath>

class FoamBoxBinningTest : public HippoObjectUnitTest
{
protected:
  InputParameters boxParams() const
  {
    auto params = _factory.getValidParams("FoamBoxBinning");
    params.set<Point>("origin") = Point(0, 0, 0);
    params.set<RealVectorValue>("normal") = RealVectorValue(1, 0, 0);
    params.set<Real>("length") = 1.0;
    params.set<Real>("width") = 0.2;
    params.set<Real>("height") = 0.4;
    params.set<unsigned int>("nbins") = 10;
    return params;
  }

  const FoamBoxBinning & createBox(InputParameters & params, const std::string & name = "box")
  {
    return addUserObject<FoamBoxBinning>("FoamBoxBinning", name, params);
  }
};

TEST_F(FoamBoxBinningTest, BinGeometry)
{
  auto params = boxParams();
  const auto & box = createBox(params);

  ASSERT_EQ(box.numBins(), 10u);
  for (unsigned int i = 0; i < box.numBins(); ++i)
  {
    const auto center = box.binCenter(i);
    EXPECT_DOUBLE_EQ(box.binLength(i), 0.1);
    EXPECT_NEAR(center(0), 0.05 + i * 0.1, 1e-12);
    EXPECT_DOUBLE_EQ(center(1), 0);
    EXPECT_DOUBLE_EQ(center(2), 0);
    EXPECT_EQ(box.bin(center), i);
  }
}

TEST_F(FoamBoxBinningTest, AxialBoundaries)
{
  auto params = boxParams();
  const auto & box = createBox(params);

  EXPECT_EQ(box.bin(Point(-0.01, 0, 0)), std::nullopt);
  EXPECT_EQ(box.bin(Point(0, 0, 0)), 0u);
  // Test the binning discriminates the upstream tolerance
  EXPECT_EQ(box.bin(Point(0.3 - 2e-12, 0, 0)), 2u);
  EXPECT_EQ(box.bin(Point(0.3 - 5e-13, 0, 0)), 3u);
  EXPECT_EQ(box.bin(Point(0.3, 0, 0)), 3u);
  // Test the binning doesn't include the downstream end
  EXPECT_EQ(box.bin(Point(0.99, 0, 0)), 9u);
  EXPECT_EQ(box.bin(Point(1, 0, 0)), std::nullopt);
}

TEST_F(FoamBoxBinningTest, TransverseBoundaries)
{
  auto params = boxParams();
  const auto & box = createBox(params);

  EXPECT_EQ(box.bin(Point(0.15, 0.1, 0.2)), 1u);
  EXPECT_EQ(box.bin(Point(0.15, -0.1, -0.2)), 1u);
  EXPECT_EQ(box.bin(Point(0.15, 0.1 + 5e-13, 0)), 1u);
  EXPECT_EQ(box.bin(Point(0.15, 0.1 + 2e-12, 0)), std::nullopt);
  EXPECT_EQ(box.bin(Point(0.15, 0, -0.21)), std::nullopt);
}

TEST_F(FoamBoxBinningTest, AdjacentBoxes)
{
  auto params = boxParams();
  const auto & pipe = createBox(params, "pipe");
  auto extension_params = boxParams();
  extension_params.set<Point>("origin") = Point(1, 0, 0);
  extension_params.set<unsigned int>("nbins") = 1;
  const auto & extension = createBox(extension_params, "extension");

  const Point face(1, 0, 0);
  EXPECT_EQ(pipe.bin(face), std::nullopt);
  EXPECT_EQ(extension.bin(face), 0u);
  EXPECT_EQ(extension.bin(Point(1.99, 0, 0)), 0u);
  EXPECT_DOUBLE_EQ(extension.binCenter(0)(0), 1.5);
  EXPECT_DOUBLE_EQ(extension.binLength(0), 1.0);
}

// Check boxes oriented in all directions and with different signs
TEST_F(FoamBoxBinningTest, CartesianDirections)
{
  for (unsigned int axis = 0; axis < 3; ++axis)
    for (const int sign : {-1, 1})
    {
      const auto name = "box_" + std::to_string(axis) + (sign > 0 ? "p" : "m");
      SCOPED_TRACE(name);
      auto params = boxParams();
      RealVectorValue normal(0, 0, 0);
      normal(axis) = sign;
      params.set<RealVectorValue>("normal") = normal;
      const auto & box = createBox(params, name);

      // The default height is along z, except for vertical boxes where it is along y.
      Point point(0, 0, 0);
      point(axis) = sign * 0.15;
      EXPECT_EQ(box.bin(point), 1u);
      EXPECT_DOUBLE_EQ(box.direction(point)(axis), sign);
      point(axis == 2 ? 1 : 2) = 0.15;
      EXPECT_EQ(box.bin(point), 1u);
      point(axis == 0 ? 1 : 0) = 0.15;
      EXPECT_EQ(box.bin(point), std::nullopt);
    }
}

TEST_F(FoamBoxBinningTest, ExplicitUpOverridesDefault)
{
  auto params = boxParams();
  const auto & default_box = createBox(params, "default_box");
  auto rotated_params = boxParams();
  rotated_params.set<RealVectorValue>("up") = RealVectorValue(0, 1, 0);
  const auto & rotated_box = createBox(rotated_params, "rotated_box");

  // An offset of 0.15 fits within the half-height (0.2) but exceeds the half-width (0.1).
  const Point along_y(0.15, 0.15, 0);
  const Point along_z(0.15, 0, 0.15);
  EXPECT_EQ(default_box.bin(along_y), std::nullopt);
  EXPECT_EQ(default_box.bin(along_z), 1u);
  EXPECT_EQ(rotated_box.bin(along_y), 1u);
  EXPECT_EQ(rotated_box.bin(along_z), std::nullopt);
}

TEST_F(FoamBoxBinningTest, TranslatedRotatedBox)
{
  auto params = boxParams();
  params.set<Point>("origin") = Point(1, 2, 3);
  params.set<RealVectorValue>("normal") = RealVectorValue(1, 2, 2);
  params.set<RealVectorValue>("up") = RealVectorValue(1, 4, 0);
  params.set<Real>("length") = 6;
  params.set<Real>("width") = 2;
  params.set<Real>("height") = 6;
  params.set<unsigned int>("nbins") = 2;
  const auto & box = createBox(params);

  const Point face(2, 4, 5);
  // magnitude of (1 2 2) is 3
  EXPECT_NEAR((box.direction(face) - RealVectorValue(1, 2, 2) / 3.0).norm(), 0, 1e-12);
  // (1 2 3) + 0.5*0.5*6*(1 2 2)/3 = (1.5 3 4)
  EXPECT_NEAR((box.binCenter(0) - Point(1.5, 3, 4)).norm(), 0, 1e-12);
  EXPECT_EQ(box.bin(face), 1u);
  // (1 2 3) + 6*(1 2 2)/3 = (3 6 7) -> the end point
  EXPECT_EQ(box.bin(Point(3, 6, 7)), std::nullopt);

  // Projecting up onto the face gives up - (up . n) / (n . n) * n = (0, 2, -2).
  // Move along the unit height vector to the half-height (3) and just beyond it.
  const auto h = RealVectorValue(0, 1, -1) / std::sqrt(2.0);
  EXPECT_EQ(box.bin(face + h * 3.0), 1u);
  EXPECT_EQ(box.bin(face + h * 3.1), std::nullopt);

  // The width direction follows up x n = (8, -2, -2).
  // Move along the unit width vector to the half-width (1) and just beyond it.
  const auto w = RealVectorValue(4, -1, -1) / std::sqrt(18.0);
  EXPECT_EQ(box.bin(face + w * 1.0), 1u);
  EXPECT_EQ(box.bin(face + w * 1.1), std::nullopt);
}

TEST_F(FoamBoxBinningTest, InvalidDirections)
{
  auto params = boxParams();

  params.set<RealVectorValue>("normal") = RealVectorValue(0, 0, 0);
  EXPECT_DEATH(createBox(params), "finite, nonzero magnitude");

  params.set<RealVectorValue>("normal") = RealVectorValue(1, 0, 0);
  params.set<RealVectorValue>("up") = RealVectorValue(0, 0, 0);
  EXPECT_DEATH(createBox(params), "finite, nonzero magnitude");

  params.set<RealVectorValue>("up") = RealVectorValue(-1, 0, 0);
  EXPECT_DEATH(createBox(params), "must not be parallel");

  params.set<RealVectorValue>("normal") = RealVectorValue(1, 2, 3);
  params.set<RealVectorValue>("up") = RealVectorValue(1, 2 + 9e-15, 3);
  EXPECT_DEATH(createBox(params), "nearly parallel");
}

TEST_F(FoamBoxBinningTest, InvalidIndex)
{
  auto params = boxParams();
  const auto & box = createBox(params);
  EXPECT_DEATH(box.binCenter(box.numBins()), "Bin index 10 is outside the valid range");
  EXPECT_DEATH(box.binLength(box.numBins()), "Bin index 10 is outside the valid range");
}
