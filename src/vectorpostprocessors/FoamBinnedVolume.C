#include "FoamBinnedVolume.h"
#include "InputParameters.h"

registerMooseObject("hippoApp", FoamBinnedVolume);

InputParameters
FoamBinnedVolume::validParams()
{
  auto params = FoamBinnedVectorPostprocessor::validParams();
  params.addClassDescription("Sum the volumes of OpenFOAM cells whose centres lie in each bin.");
  return params;
}

FoamBinnedVolume::FoamBinnedVolume(const InputParameters & params)
  : FoamBinnedVectorPostprocessor(params), _volume(declareVector("volume"))
{
}

void
FoamBinnedVolume::execute()
{
  _volume = _bin_volumes;
}
