#pragma once

#include "FoamBinnedMomentumBase.h"

/// Signed streamwise force per unit volume from the model's effective deviatoric stress.
class FoamBinnedMomentumSource : public FoamBinnedMomentumBase
{
public:
  static InputParameters validParams();

  FoamBinnedMomentumSource(const InputParameters & params);

  void execute() override;

  const VectorPostprocessorValue & source() const { return _source; }
  const VectorPostprocessorValue & velocity() const { return _velocity; }
  const VectorPostprocessorValue & density() const { return _density; }

protected:
  const VectorPostprocessorValue & spatialValues() const override { return _source; }

private:
  VectorPostprocessorValue & _source;
  VectorPostprocessorValue & _velocity;
  VectorPostprocessorValue & _density;
};
