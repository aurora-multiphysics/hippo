#include "FoamBoxBinning.h"
#include "InputParameters.h"

#include <cmath>

registerMooseObject("hippoApp", FoamBoxBinning);

InputParameters
FoamBoxBinning::validParams()
{
  auto params = FoamBinningBase::validParams();
  params.addClassDescription("Divide an oriented rectangular box into equal streamwise bins.");
  params.addRequiredParam<Point>("origin", "Centre of the upstream face of the box.");
  params.addRequiredParam<RealVectorValue>("normal", "Streamwise direction of the box.");
  params.addParam<RealVectorValue>(
      "up",
      "The projection of 'up' onto the upstream face defines the height direction. "
      "Defaults to global +z. When the absolute z component of the unit normal exceeds 0.99, "
      "the default switches to global +y to avoid a nearly zero projection.");
  params.addRequiredRangeCheckedParam<Real>(
      "length", "length > 0", "Streamwise length in mesh coordinate units.");
  params.addRequiredRangeCheckedParam<Real>(
      "width", "width > 0", "Full width in mesh coordinate units.");
  params.addRequiredRangeCheckedParam<Real>(
      "height", "height > 0", "Full height in mesh coordinate units.");
  return params;
}

FoamBoxBinning::FoamBoxBinning(const InputParameters & params)
  : FoamBinningBase(params),
    _origin(getParam<Point>("origin")),
    _normal(unitVectorParam("normal")),
    _width_direction(computeTransverseDirection()),
    _height_direction(_normal.cross(_width_direction)),
    _width(getParam<Real>("width")),
    _height(getParam<Real>("height")),
    _bin_length(getParam<Real>("length") / _nbins)
{
}

RealVectorValue
FoamBoxBinning::computeTransverseDirection() const
{
  RealVectorValue up(0, 0, 1);
  if (isParamValid("up"))
    up = unitVectorParam("up");
  else if (std::abs(_normal(2)) > 0.99)
    up = RealVectorValue(0, 1, 0);

  const auto width = up.cross(_normal);
  const Real magnitude = width.norm();
  // Both vectors are unit length, so the magnitude is the sine of the angle between them.
  if (magnitude < 1e-8)
    paramError("up",
               "The reference direction must not be parallel or nearly parallel to 'normal'.");
  return width / magnitude;
}

/// Return the zero-based bin index, or std::nullopt if the point falls outside the
/// transverse bounds or the half-open axial interval [0, length).
std::optional<unsigned int>
FoamBoxBinning::bin(const Point & point) const
{
  const auto offset = point - _origin;
  const Real axial = offset * _normal;
  const Real width = offset * _width_direction;
  const Real height = offset * _height_direction;

  if (std::abs(width) > _width / 2 + tolerance || std::abs(height) > _height / 2 + tolerance)
    return std::nullopt;

  // Assign points within tolerance of a division plane to the downstream bin.
  const Real position = (axial + tolerance) / _bin_length;
  if (position >= 0 && position < _nbins)
    return static_cast<unsigned int>(position);
  return std::nullopt;
}

Point
FoamBoxBinning::binCenter(unsigned int bin) const
{
  checkBin(bin);
  return _origin + _normal * ((bin + 0.5) * _bin_length);
}

Real
FoamBoxBinning::binLength(unsigned int bin) const
{
  checkBin(bin);
  return _bin_length;
}
