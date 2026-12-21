#pragma once

#include "FoamBinnedVectorPostprocessor.h"

#include <string>

/// Compute the volume-weighted average of an OpenFOAM scalar field in each bin.
class FoamBinnedAverageValue : public FoamBinnedVectorPostprocessor
{
public:
  static InputParameters validParams();

  FoamBinnedAverageValue(const InputParameters & params);

  void execute() override;

private:
  /// Name of the OpenFOAM scalar volume field.
  const std::string _foam_variable;

  /// Volume-weighted field average in each global bin.
  VectorPostprocessorValue & _average;
};
