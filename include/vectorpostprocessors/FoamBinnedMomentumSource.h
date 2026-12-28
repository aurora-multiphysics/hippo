#pragma once

#include "FoamBinnedMomentumBase.h"

/// Signed streamwise force per unit volume from the model's effective deviatoric stress.
class FoamBinnedMomentumSource : public FoamBinnedMomentumBase
{
public:
  static InputParameters validParams();

  FoamBinnedMomentumSource(const InputParameters & params);

  void execute() override;

protected:
  const VectorPostprocessorValue & spatialValues() const override { return _source; }

private:
  VectorPostprocessorValue & _source;
  VectorPostprocessorValue & _velocity;
  VectorPostprocessorValue & _density;
};
