#include "FoamBinningBase.h"
#include "InputParameters.h"

#include <cmath>

InputParameters
FoamBinningBase::validParams()
{
  auto params = GeneralUserObject::validParams();
  params.addRequiredRangeCheckedParam<unsigned int>(
      "nbins", "nbins > 0", "Number of streamwise bins in this region.");
  return params;
}

FoamBinningBase::FoamBinningBase(const InputParameters & params)
  : GeneralUserObject(params), _nbins(getParam<unsigned int>("nbins"))
{
}

RealVectorValue
FoamBinningBase::unitVectorParam(const std::string & name) const
{
  const auto & vector = getParam<RealVectorValue>(name);
  const Real magnitude = std::hypot(vector(0), vector(1), vector(2));
  if (!std::isfinite(magnitude) || magnitude == 0)
    paramError(name, "The direction must have finite, nonzero magnitude.");
  return vector / magnitude;
}

void
FoamBinningBase::checkBin(unsigned int bin) const
{
  if (bin >= _nbins)
    mooseError("Bin index ", bin, " is outside the valid range [0, ", _nbins, ").");
}
