#include "FoamBinnedMomentumBase.h"
#include "FoamBinningBase.h"

#include <compressibleMomentumTransportModel.H>
#include <fvcDiv.H>
#include <surfaceFields.H>
#include <volFields.H>

void
FoamBinnedMomentumBase::computeBinnedMomentum(VectorPostprocessorValue & source,
                                             VectorPostprocessorValue & velocity,
                                             VectorPostprocessorValue & density)
{
  const auto & mesh = getFvMesh();
  using Model = Foam::compressible::momentumTransportModel;
  const auto & key = Foam::momentumTransportModel::typeName;
  if (!mesh.foundObject<Model>(key))
    mooseError("Expected OpenFOAM compressible::momentumTransportModel '", key, "'.");
  const auto & model = mesh.lookupObject<Model>(key);
  const auto & U = model.U();
  const auto & rho = model.rho();

  // devTau already includes the effective stress coefficient. Reconstruct the
  // right-hand-side force on the whole mesh before selecting cells for each bin.
  const auto stress_source = -Foam::fvc::div(mesh.magSf() * model.devTau());
  if (stress_source().dimensions() != Foam::dimForce / Foam::dimVolume)
    mooseError("Expected OpenFOAM momentum source in N/m^3.");

  const auto & volumes = mesh.V();
  const auto & centres = mesh.C();
  const auto & binnings = _bin_map.binnings();
  const auto & offsets = _bin_map.binOffsets();
  VectorPostprocessorValue forces(numBins(), 0.0);
  VectorPostprocessorValue velocities(numBins(), 0.0);
  VectorPostprocessorValue masses(numBins(), 0.0);

  for (std::size_t region = 0; region < binnings.size(); ++region)
  {
    const auto & binning = binnings[region].get();
    for (unsigned int i = offsets[region]; i < offsets[region + 1]; ++i)
      for (const auto cell : _bin_cells[i])
      {
        const auto & c = centres[cell];
        const auto direction = binning.direction(Point(c.x(), c.y(), c.z()));
        const auto project = [&](const Foam::vector & v)
        { return RealVectorValue(v.x(), v.y(), v.z()) * direction; };

        forces[i] += volumes[cell] * project(stress_source()[cell]);
        velocities[i] += volumes[cell] * project(U[cell]);
        masses[i] += volumes[cell] * rho[cell];
      }
  }

  gatherSum(forces);
  gatherSum(velocities);
  gatherSum(masses);
  for (unsigned int i = 0; i < numBins(); ++i)
  {
    forces[i] /= _bin_volumes[i];
    velocities[i] /= _bin_volumes[i];
    masses[i] /= _bin_volumes[i];
  }

  source.swap(forces);
  velocity.swap(velocities);
  density.swap(masses);
}
