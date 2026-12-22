#include "FoamBinMap.h"
#include "FoamBinningBase.h"
#include "MultiAppGeneralFieldTransfer.h"

#include <utility>

FoamBinMap::FoamBinMap(std::vector<BinningRef> binnings)
  : _binnings(std::move(binnings)), _bin_offsets{0}
{
  for (const auto & binning : _binnings)
    _bin_offsets.push_back(numBins() + binning.get().numBins());
}

std::optional<unsigned int>
FoamBinMap::bin(const Point & point) const
{
  std::optional<unsigned int> global_bin;
  std::optional<BinningRef> match;
  for (std::size_t region = 0; region < _binnings.size(); ++region)
  {
    const auto & binning = _binnings[region].get();
    const auto local_bin = binning.bin(point);
    if (!local_bin)
      continue;

    if (match)
      mooseError("Point ",
                 point,
                 " belongs to both binning regions '",
                 match->get().name(),
                 "' and '",
                 binning.name(),
                 "'.");

    match = _binnings[region];
    global_bin = _bin_offsets[region] + *local_bin;
  }
  return global_bin;
}

Real
FoamBinMap::spatialValue(const Point & point,
                         const VectorPostprocessorValue & values,
                         const std::string & object_name) const
{
  const auto index = bin(point);
  if (!index)
    return GeneralFieldTransfer::OutOfMeshValue;

  if (values.empty())
    mooseError("Cannot sample '",
               object_name,
               "' at ",
               point,
               " before its first successful evaluation. Check the execution schedule.");

  if (values.size() != numBins())
    mooseError("Cannot sample '",
               object_name,
               "': expected ",
               numBins(),
               " bin values but received ",
               values.size(),
               ".");

  return values[*index];
}
