#pragma once

#include "FoamBinnedMomentumBase.h"

#include <optional>

/// Equivalent Darcy friction factor from the mean streamwise momentum balance in each bin.
class FoamBinnedDarcyFrictionFactor : public FoamBinnedMomentumBase
{
public:
  static InputParameters validParams();

  FoamBinnedDarcyFrictionFactor(const InputParameters & params);

  void execute() override;

protected:
  const VectorPostprocessorValue & spatialValues() const override { return _friction_factor; }

private:
  const Real _hydraulic_diameter;
  const Real _minimum_velocity;
  const std::optional<Real> _fallback_friction_factor;

  VectorPostprocessorValue & _friction_factor;
  VectorPostprocessorValue & _fallback_used;
};
