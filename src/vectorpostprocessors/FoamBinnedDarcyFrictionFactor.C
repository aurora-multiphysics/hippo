#include "FoamBinnedDarcyFrictionFactor.h"
#include "FoamBinningBase.h"
#include "InputParameters.h"

#include <cmath>

registerMooseObject("hippoApp", FoamBinnedDarcyFrictionFactor);

InputParameters
FoamBinnedDarcyFrictionFactor::validParams()
{
  auto params = FoamBinnedMomentumBase::validParams();
  params.addClassDescription(
      "Compute the equivalent Darcy friction factor from the volume-averaged streamwise "
      "stress contribution, velocity and density in each bin.");
  params.addRequiredRangeCheckedParam<Real>(
      "hydraulic_diameter", "hydraulic_diameter > 0", "Hydraulic diameter for all bins (m).");
  params.addRangeCheckedParam<Real>(
      "minimum_velocity",
      1e-8,
      "minimum_velocity > 0",
      "Minimum streamwise speed (m/s) that must be exceeded to calculate the factor.");
  params.addRangeCheckedParam<Real>(
      "fallback_friction_factor",
      "fallback_friction_factor >= 0",
      "Darcy factor used at or below minimum_velocity. Without a fallback these bins cause an error.");
  return params;
}

FoamBinnedDarcyFrictionFactor::FoamBinnedDarcyFrictionFactor(const InputParameters & params)
  : FoamBinnedMomentumBase(params),
    _hydraulic_diameter(getParam<Real>("hydraulic_diameter")),
    _minimum_velocity(getParam<Real>("minimum_velocity")),
    _fallback_friction_factor(isParamValid("fallback_friction_factor")
                                  ? std::optional<Real>(getParam<Real>("fallback_friction_factor"))
                                  : std::nullopt),
    _friction_factor(declareVector("friction_factor")),
    _fallback_used(declareVector("fallback_used"))
{
}

void
FoamBinnedDarcyFrictionFactor::execute()
{
  VectorPostprocessorValue source, velocity, density;
  computeBinnedMomentum(source, velocity, density);

  VectorPostprocessorValue factors(numBins());
  VectorPostprocessorValue fallback_used(numBins(), 0.0);
  const auto & binnings = _bin_map.binnings();
  const auto & offsets = _bin_map.binOffsets();
  for (std::size_t region = 0; region < binnings.size(); ++region)
  {
    const auto & binning = binnings[region].get();
    for (unsigned int i = offsets[region]; i < offsets[region + 1]; ++i)
    {
      const auto local = i - offsets[region];
      if (density[i] <= 0)
        mooseError("Bin ", local, " in region '", binning.name(), "' requires positive density.");

      const Real speed = std::abs(velocity[i]);
      if (speed <= _minimum_velocity)
      {
        if (!_fallback_friction_factor)
          mooseError("Bin ",
                     local,
                     " in region '",
                     binning.name(),
                     "' has streamwise velocity ",
                     velocity[i],
                     " m/s. Its magnitude must exceed minimum_velocity (",
                     _minimum_velocity,
                     " m/s) unless fallback_friction_factor is supplied.");

        factors[i] = *_fallback_friction_factor;
        fallback_used[i] = 1.0;
        continue;
      }

      // U |U| preserves the factor when the bin direction is reversed.
      factors[i] = -2 * _hydraulic_diameter * source[i] / (density[i] * velocity[i] * speed);
    }
  }

  _friction_factor.swap(factors);
  _fallback_used.swap(fallback_used);
}
