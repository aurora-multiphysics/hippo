#pragma once

#include "FoamBinnedVectorPostprocessor.h"
#include "MooseEnum.h"

#include <string>

/// Compute the volume-weighted average of an OpenFOAM field in each bin.
class FoamBinnedAverageValue : public FoamBinnedVectorPostprocessor
{
public:
  static InputParameters validParams();

  FoamBinnedAverageValue(const InputParameters & params);

  void execute() override;

protected:
  const VectorPostprocessorValue & spatialValues() const override { return _average; }

private:
  /// Define the Component enum and generate getComponentOptions() for the MOOSE input parameter.
  CreateMooseEnumClass(Component, x, y, z, normal, magnitude);

  /// Name of the OpenFOAM volume field.
  const std::string _foam_variable;

  /// Whether the field contains vectors.
  const bool _is_vector;

  /// Scalar quantity extracted from each vector before averaging.
  const Component _component;

  /// Volume-weighted field average in each global bin.
  VectorPostprocessorValue & _average;
};
