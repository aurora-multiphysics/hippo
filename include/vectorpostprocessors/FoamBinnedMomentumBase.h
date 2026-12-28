#pragma once

#include "FoamBinnedVectorPostprocessor.h"

/// Shared momentum transport calculation for binned OpenFOAM quantities.
class FoamBinnedMomentumBase : public FoamBinnedVectorPostprocessor
{
public:
  using FoamBinnedVectorPostprocessor::FoamBinnedVectorPostprocessor;

protected:
  /// Publish the three volume averages in global bin order after all reductions complete.
  void computeBinnedMomentum(VectorPostprocessorValue & source,
                             VectorPostprocessorValue & velocity,
                             VectorPostprocessorValue & density);
};
