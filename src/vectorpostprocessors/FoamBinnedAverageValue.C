#include "FoamBinnedAverageValue.h"
#include "FoamBinningBase.h"
#include "InputParameters.h"

#include <volFields.H>

registerMooseObject("hippoApp", FoamBinnedAverageValue);

InputParameters
FoamBinnedAverageValue::validParams()
{
  auto params = FoamBinnedVectorPostprocessor::validParams();
  params.addRequiredParam<std::string>(
      "foam_variable", "Name of the OpenFOAM scalar or vector volume field to average.");
  params.addParam<MooseEnum>(
      "component",
      MooseEnum(getComponentOptions(), "magnitude"),
      "Vector component to average. 'normal' projects onto the local streamwise direction "
      "of the binning region at each cell centre.");
  params.addClassDescription(
      "Compute the volume-weighted average of an OpenFOAM field in each bin.");
  return params;
}

FoamBinnedAverageValue::FoamBinnedAverageValue(const InputParameters & params)
  : FoamBinnedVectorPostprocessor(params),
    _foam_variable(getParam<std::string>("foam_variable")),
    _is_vector(getFvMesh().foundObject<Foam::volVectorField>(_foam_variable)),
    _component(getParam<MooseEnum>("component").getEnum<Component>()),
    _average(declareVector("average"))
{
  if (!_is_vector && !getFvMesh().foundObject<Foam::volScalarField>(_foam_variable))
    paramError("foam_variable",
               "No OpenFOAM volScalarField or volVectorField named '",
               _foam_variable,
               "' was found.");

  if (!_is_vector && params.isParamSetByUser("component"))
    paramError("component", "Field '", _foam_variable, "' is a scalar field.");
}

void
FoamBinnedAverageValue::execute()
{
  const auto & mesh = getFvMesh();
  const auto & volumes = mesh.V();

  VectorPostprocessorValue integrals(numBins(), 0.0);
  if (!_is_vector)
  {
    const auto & field = mesh.lookupObject<Foam::volScalarField>(_foam_variable);
    for (unsigned int i = 0; i < numBins(); ++i)
      for (const auto cell : _bin_cells[i])
        integrals[i] += field[cell] * volumes[cell];
  }
  else
  {
    const auto & field = mesh.lookupObject<Foam::volVectorField>(_foam_variable);
    const auto & centres = mesh.C();

    const auto value = [&](Foam::label cell, const FoamBinningBase & binning) -> Real
    {
      const auto & v = field[cell];
      switch (_component)
      {
        case Component::x:
          return v.x();
        case Component::y:
          return v.y();
        case Component::z:
          return v.z();
        case Component::normal:
        {
          const auto & c = centres[cell];
          const auto direction = binning.direction(Point(c.x(), c.y(), c.z()));
          return RealVectorValue(v.x(), v.y(), v.z()) * direction;
        }
        case Component::magnitude:
          return Foam::mag(v);
      }
      mooseError("Unhandled vector component.");
    };

    const auto & binnings = _bin_map.binnings();
    const auto & offsets = _bin_map.binOffsets();
    for (std::size_t region = 0; region < binnings.size(); ++region)
    {
      const auto & binning = binnings[region].get();
      for (unsigned int i = offsets[region]; i < offsets[region + 1]; ++i)
        for (const auto cell : _bin_cells[i])
          integrals[i] += value(cell, binning) * volumes[cell];
    }
  }

  // Sum the integrals across ranks before dividing by the global bin volumes.
  gatherSum(integrals);
  for (unsigned int i = 0; i < numBins(); ++i)
    integrals[i] /= _bin_volumes[i];

  // Publish only the completed averages to spatial and reporter consumers.
  _average.swap(integrals);
}
