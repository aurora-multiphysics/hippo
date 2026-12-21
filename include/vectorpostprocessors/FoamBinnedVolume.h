#pragma once

#include "FoamBinnedVectorPostprocessor.h"

/// Report the total volume of OpenFOAM cells assigned to each bin.
class FoamBinnedVolume : public FoamBinnedVectorPostprocessor
{
public:
  static InputParameters validParams();

  FoamBinnedVolume(const InputParameters & params);

  void execute() override;

private:
  VectorPostprocessorValue & _volume;
};
