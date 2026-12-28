#include "FoamBinnedMomentumSource.h"
#include "InputParameters.h"

registerMooseObject("hippoApp", FoamBinnedMomentumSource);

InputParameters
FoamBinnedMomentumSource::validParams()
{
  auto params = FoamBinnedMomentumBase::validParams();
  params.addClassDescription(
      "Compute the volume-weighted streamwise source from effective deviatoric stress (N/m^3), "
      "streamwise velocity (m/s) and density (kg/m^3) in each bin.");
  return params;
}

FoamBinnedMomentumSource::FoamBinnedMomentumSource(const InputParameters & params)
  : FoamBinnedMomentumBase(params),
    _source(declareVector("source")),
    _velocity(declareVector("velocity")),
    _density(declareVector("density"))
{
}

void
FoamBinnedMomentumSource::execute()
{
  computeBinnedMomentum(_source, _velocity, _density);
}
