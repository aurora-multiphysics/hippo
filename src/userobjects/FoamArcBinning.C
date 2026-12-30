#include "FoamArcBinning.h"
#include "InputParameters.h"
#include "libmesh/libmesh_common.h"

#include <cmath>

registerMooseObject("hippoApp", FoamArcBinning);

InputParameters
FoamArcBinning::validParams()
{
  auto params = FoamBinningBase::validParams();
  params.addClassDescription("Divide a circular arc with a rectangular cross-section into equal "
                             "angular bins.");
  params.addRequiredParam<Point>("origin", "Centre of the upstream face of the arc.");
  params.addRequiredParam<RealVectorValue>("normal", "Streamwise tangent at the inlet.");
  params.addRequiredParam<RealVectorValue>(
      "axis", "Right-hand rotation axis perpendicular to the inlet tangent.");
  params.addRequiredRangeCheckedParam<Real>(
      "curvature_radius", "curvature_radius > 0", "Centreline radius in mesh coordinate units.");
  params.addRequiredRangeCheckedParam<Real>(
      "angle", "angle > 0 & angle < 360", "Positive sweep about the axis in degrees.");
  params.addRequiredRangeCheckedParam<Real>(
      "width", "width > 0", "Full radial width in mesh coordinate units.");
  params.addRequiredRangeCheckedParam<Real>(
      "height", "height > 0", "Full height parallel to the axis in mesh coordinate units.");
  return params;
}

FoamArcBinning::FoamArcBinning(const InputParameters & params)
  : FoamBinningBase(params),
    _normal(unitVectorParam("normal")),
    _axis(computeAxis()),
    _radial_direction(_normal.cross(_axis)),
    _curvature_radius(getParam<Real>("curvature_radius")),
    _center(getParam<Point>("origin") - _curvature_radius * _radial_direction),
    _width(getParam<Real>("width")),
    _height(getParam<Real>("height")),
    _angle(getParam<Real>("angle") * libMesh::pi / 180.0),
    _bin_angle(_angle / _nbins),
    _bin_length(_curvature_radius * _bin_angle)
{
  if (_curvature_radius <= _width / 2)
    paramError("curvature_radius", "The centreline radius must exceed half the width.");
}

RealVectorValue
FoamArcBinning::computeAxis() const
{
  const auto axis = unitVectorParam("axis");
  const Real projection = axis * _normal;
  if (std::abs(projection) > 1e-8)
    paramError("axis", "The rotation axis must be perpendicular to 'normal'.");

  // Remove any component of the axis parallel to the inlet tangent.
  const auto perpendicular = axis - projection * _normal;
  return perpendicular / perpendicular.norm();
}

std::optional<unsigned int>
FoamArcBinning::bin(const Point & point) const
{
  // Check the perpendicular distance from the plane of curvature.
  const auto offset = point - _center;
  if (std::abs(offset * _axis) > _height / 2 + tolerance)
    return std::nullopt;

  // Project the offset onto the plane of curvature.
  const Real u = offset * _radial_direction;
  const Real v = offset * _normal;
  const Real radius = std::hypot(u, v);

  // Check the radial distance from the centreline.
  if (radius == 0 || std::abs(radius - _curvature_radius) > _width / 2 + tolerance)
    return std::nullopt;

  // Apply the downstream tolerance before wrapping negative angles.
  Real theta = std::atan2(v, u) + tolerance / radius;
  if (theta < 0)
    theta += 2 * libMesh::pi;

  // Check that the angle lies within the arc.
  if (!(theta >= 0 && theta < _angle))
    return std::nullopt;

  // Determine the angular bin index.
  const Real position = theta / _bin_angle;
  if (position >= 0 && position < _nbins)
    return static_cast<unsigned int>(position);
  return std::nullopt;
}

RealVectorValue
FoamArcBinning::direction(const Point & point) const
{
  const auto offset = point - _center;
  // Project the offset onto the plane of curvature to obtain the radial vector.
  const auto radial = offset - (offset * _axis) * _axis;
  return _axis.cross(radial) / radial.norm();
}

Point
FoamArcBinning::binCenter(unsigned int bin) const
{
  checkBin(bin);
  const Real theta = (bin + 0.5) * _bin_angle;
  return _center + _curvature_radius *
                       (std::cos(theta) * _radial_direction + std::sin(theta) * _normal);
}

Real
FoamArcBinning::binLength(unsigned int bin) const
{
  checkBin(bin);
  return _bin_length;
}
