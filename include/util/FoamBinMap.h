#pragma once

#include "MooseTypes.h"
#include "libmesh/point.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

class FoamBinningBase;

/// Map points to global bins in input order. The regions must outlive the map.
class FoamBinMap
{
public:
  using BinningRef = std::reference_wrapper<const FoamBinningBase>;

  explicit FoamBinMap(std::vector<BinningRef> binnings);

  unsigned int numBins() const { return _bin_offsets.back(); }

  /// Return the unique global bin index or std::nullopt outside all regions.
  std::optional<unsigned int> bin(const Point & point) const;

  /// Sample a globally reduced vector, returning the transfer sentinel outside all bins.
  Real spatialValue(const Point & point,
                    const VectorPostprocessorValue & values,
                    const std::string & object_name) const;

  const std::vector<BinningRef> & binnings() const { return _binnings; }

  /// First global index of each region, followed by the total number of bins.
  const std::vector<unsigned int> & binOffsets() const { return _bin_offsets; }

private:
  std::vector<BinningRef> _binnings;
  std::vector<unsigned int> _bin_offsets;
};
