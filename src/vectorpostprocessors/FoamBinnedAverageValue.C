#include "FoamBinnedAverageValue.h"
#include "InputParameters.h"

#include <volFields.H>

registerMooseObject("hippoApp", FoamBinnedAverageValue);

InputParameters
FoamBinnedAverageValue::validParams()
{
  auto params = FoamBinnedVectorPostprocessor::validParams();
  params.addRequiredParam<std::string>("foam_variable",
                                       "Name of the OpenFOAM scalar volume field to average.");
  params.addClassDescription(
      "Compute the volume-weighted average of an OpenFOAM scalar field in each bin.");
  return params;
}

FoamBinnedAverageValue::FoamBinnedAverageValue(const InputParameters & params)
  : FoamBinnedVectorPostprocessor(params),
    _foam_variable(getParam<std::string>("foam_variable")),
    _average(declareVector("average"))
{
  if (!getFvMesh().foundObject<Foam::volScalarField>(_foam_variable))
    paramError(
        "foam_variable", "No OpenFOAM volScalarField named '", _foam_variable, "' was found.");
}

void
FoamBinnedAverageValue::execute()
{
  const auto & mesh = getFvMesh();
  const auto & field = mesh.lookupObject<Foam::volScalarField>(_foam_variable);
  const auto & volumes = mesh.V();

  _average.assign(numBins(), 0.0);
  for (unsigned int i = 0; i < numBins(); ++i)
    for (const auto cell : _bin_cells[i])
      _average[i] += field[cell] * volumes[cell];

  // Sum the integrals across ranks before dividing by the global bin volumes.
  gatherSum(_average);
  for (unsigned int i = 0; i < numBins(); ++i)
    _average[i] /= _bin_volumes[i];
}
