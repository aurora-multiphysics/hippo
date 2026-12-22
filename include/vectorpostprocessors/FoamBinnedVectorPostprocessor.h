#pragma once

#include "GeneralVectorPostprocessor.h"
#include "HippoInterface.h"

#include <functional>
#include <optional>
#include <vector>

class FoamBinningBase;

/// Common geometry and global indexing for spatially binned OpenFOAM quantities.
class FoamBinnedVectorPostprocessor : public GeneralVectorPostprocessor, protected HippoInterface
{
public:
  static InputParameters validParams();

  FoamBinnedVectorPostprocessor(const InputParameters & params);

  void initialSetup() override;
  void initialize() override;
  void execute() override = 0;
  void finalize() override {}

  /// Sample the most recently evaluated quantity, returning the transfer sentinel outside all bins.
  Real spatialValue(const Point & point) const override;

protected:
  /// Primary globally reduced quantity in global bin order.
  virtual const VectorPostprocessorValue & spatialValues() const = 0;

  /// Total number of bins across all regions.
  unsigned int numBins() const { return _bin_offsets.back(); }

  /// Return the unique global bin index or std::nullopt outside all regions.
  std::optional<unsigned int> bin(const Point & point) const;

  /// Binning UserObjects in input order, owned by the problem.
  std::vector<std::reference_wrapper<const FoamBinningBase>> _binnings;

  /// First global index of each region, followed by the total number of bins.
  std::vector<unsigned int> _bin_offsets;

  /// Locally owned OpenFOAM cell indices grouped by global bin.
  std::vector<std::vector<Foam::label>> _bin_cells;

  /// Fluid volumes summed across the application communicator, indexed by global bin.
  std::vector<Real> _bin_volumes;

private:
  void buildCellAddressing();
  void computeBinVolumes();

  VectorPostprocessorValue & _region;
  VectorPostprocessorValue & _bin;
  VectorPostprocessorValue & _x;
  VectorPostprocessorValue & _y;
  VectorPostprocessorValue & _z;
};
