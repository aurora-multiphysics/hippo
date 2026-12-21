#pragma once

#include "FoamBinningBase.h"

#include <string>

/// An oriented rectangular box split into equal bins along its normal.
class FoamBoxBinning : public FoamBinningBase
{
public:
  static InputParameters validParams();

  FoamBoxBinning(const InputParameters & params);

  /// Return the zero-based local bin index, or std::nullopt if the point lies outside the box.
  /// Each bin includes its upstream face and excludes its downstream face.
  std::optional<unsigned int> bin(const Point & point) const override;

  RealVectorValue direction(const Point & /*point*/) const override { return _normal; }
  Point binCenter(unsigned int bin) const override;
  Real binLength(unsigned int bin) const override;

private:
  RealVectorValue unitVectorParam(const std::string & name) const;
  RealVectorValue computeTransverseDirection() const;
  void checkBin(unsigned int bin) const;

  const Point _origin;
  const RealVectorValue _normal;
  const RealVectorValue _width_direction;
  const RealVectorValue _height_direction;
  const Real _length;
  const Real _width;
  const Real _height;
  const Real _bin_length;
};
