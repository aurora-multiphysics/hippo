#include "FoamBinningBase.h"
#include "InputParameters.h"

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
