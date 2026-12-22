#include "FoamBinnedVectorPostprocessor.h"
#include "FoamBinningBase.h"
#include "InputParameters.h"
#include "MultiAppGeneralFieldTransfer.h"

#include <volFields.H>

#include <set>

InputParameters
FoamBinnedVectorPostprocessor::validParams()
{
  auto params = GeneralVectorPostprocessor::validParams();
  params.addRequiredParam<std::vector<UserObjectName>>(
      "binning", "Geometric binning UserObjects in region order.");
  // Geometry and reduced quantities are already replicated on every rank.
  params.set<bool>("_auto_broadcast") = false;
  return params;
}

FoamBinnedVectorPostprocessor::FoamBinnedVectorPostprocessor(const InputParameters & params)
  : GeneralVectorPostprocessor(params),
    HippoInterface(this),
    _bin_offsets{0},
    _region(declareVector("region")),
    _bin(declareVector("bin")),
    _x(declareVector("x")),
    _y(declareVector("y")),
    _z(declareVector("z"))
{
  const auto & names = getParam<std::vector<UserObjectName>>("binning");
  if (names.empty())
    paramError("binning", "Provide at least one binning UserObject.");

  std::set<UserObjectName> seen;
  for (const auto & name : names)
  {
    if (!seen.insert(name).second)
      paramError("binning", "Binning UserObject '", name, "' is listed more than once.");

    const auto & binning = getUserObjectByName<FoamBinningBase>(name);
    _binnings.emplace_back(binning);
    _bin_offsets.push_back(numBins() + binning.numBins());
  }
}

std::optional<unsigned int>
FoamBinnedVectorPostprocessor::bin(const Point & point) const
{
  std::optional<unsigned int> global_bin;
  std::optional<std::reference_wrapper<const FoamBinningBase>> match;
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
FoamBinnedVectorPostprocessor::spatialValue(const Point & point) const
{
  const auto index = bin(point);
  if (!index)
    return GeneralFieldTransfer::OutOfMeshValue;

  const auto & values = spatialValues();
  if (values.size() != numBins())
    mooseError("Cannot sample '",
               name(),
               "' at ",
               point,
               " before its first successful evaluation. Check the execution schedule.");

  return values[*index];
}

void
FoamBinnedVectorPostprocessor::initialSetup()
{
  GeneralVectorPostprocessor::initialSetup();
  // The cell addressing and volumes are constant for the lifetime of a static mesh.
  buildCellAddressing();
  computeBinVolumes();
}

void
FoamBinnedVectorPostprocessor::buildCellAddressing()
{
  _bin_cells.assign(numBins(), {});
  const auto & mesh = getFvMesh();
  const auto & centers = mesh.C();

  for (Foam::label cell = 0; cell < mesh.nCells(); ++cell)
  {
    const auto & center = centers[cell];
    const Point point(center.x(), center.y(), center.z());

    if (const auto index = bin(point))
      _bin_cells[*index].push_back(cell);
  }
}

void
FoamBinnedVectorPostprocessor::computeBinVolumes()
{
  _bin_volumes.assign(numBins(), 0.0);
  const auto & volumes = getFvMesh().V();
  for (unsigned int global = 0; global < numBins(); ++global)
    for (const auto cell : _bin_cells[global])
      _bin_volumes[global] += volumes[cell];

  // A bin may be empty on any individual rank.
  gatherSum(_bin_volumes);
  for (std::size_t region = 0; region < _binnings.size(); ++region)
    for (unsigned int local = 0; local < _binnings[region].get().numBins(); ++local)
      if (_bin_volumes[_bin_offsets[region] + local] <= 0)
        mooseError("Bin ",
                   local,
                   " in region '",
                   _binnings[region].get().name(),
                   "' has no positive fluid volume. Check the bin dimensions and mesh resolution.");
}

void
FoamBinnedVectorPostprocessor::initialize()
{
  _region.resize(numBins());
  _bin.resize(numBins());
  _x.resize(numBins());
  _y.resize(numBins());
  _z.resize(numBins());

  for (std::size_t region = 0; region < _binnings.size(); ++region)
  {
    const auto & binning = _binnings[region].get();
    for (unsigned int local = 0; local < binning.numBins(); ++local)
    {
      const auto global = _bin_offsets[region] + local;
      const auto center = binning.binCenter(local);
      _region[global] = region;
      _bin[global] = local;
      _x[global] = center(0);
      _y[global] = center(1);
      _z[global] = center(2);
    }
  }
}
