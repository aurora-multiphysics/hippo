#pragma once

#include "FoamBinningBase.h"

/// A rectangular cross-section swept along a circular arc with equal angular bins.
class FoamArcBinning : public FoamBinningBase
{
public:
  static InputParameters validParams();

  FoamArcBinning(const InputParameters & params);

  /// Each bin includes its upstream face and excludes its downstream face.
  std::optional<unsigned int> bin(const Point & point) const override;

  /// Return the local unit tangent at a point in the arc.
  RealVectorValue direction(const Point & point) const override;
  Point binCenter(unsigned int bin) const override;
  Real binLength(unsigned int bin) const override;

private:
  RealVectorValue computeAxis() const;

  const RealVectorValue _normal;
  const RealVectorValue _axis;
  const RealVectorValue _radial_direction;
  const Real _curvature_radius;
  const Point _center; // Centre of curvature.
  const Real _width;
  const Real _height;
  const Real _angle;
  const Real _bin_angle;
  const Real _bin_length;
};
