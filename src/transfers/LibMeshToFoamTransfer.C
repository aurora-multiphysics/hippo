#include "LibMeshToFoamTransfer.h"
#include "FoamProblem.h"
#include "MooseAppCoordTransform.h"
#include "MooseError.h"
#include <set>
#include <utility>

template <typename T>
LibMeshToFoamTransfer<T>::LibMeshToFoamTransfer(
    std::unique_ptr<LibMeshTransferEvaluator<T>> evaluator,
    std::optional<std::reference_wrapper<FoamProblem>> local_destination,
    const libMesh::Parallel::Communicator & communicator,
    std::string field_name,
    bool volume,
    std::optional<std::vector<std::string>> boundaries)
  : _evaluator(std::move(evaluator)),
    _local_destination(local_destination),
    _communicator(communicator),
    _field_name(std::move(field_name)),
    _volume(volume),
    _boundaries(std::move(boundaries))
{
}

template <typename T>
void
LibMeshToFoamTransfer<T>::validateVolumeDestination() const
{
  if (!_volume || !_accessor)
    return;

  auto & accessor = _accessor->get();
  if (!accessor.hasInternalField())
    mooseError("volume: Receiving accessor '", _field_name, "' has no internal field.");

  if (accessor.internalField().size() != _local_destination->get().mesh().fvMesh().nCells())
    mooseError("volume: Destination internal field size must match the local OpenFOAM cell count.");
}

template <typename T>
void
LibMeshToFoamTransfer<T>::initialSetup(const MultiAppCoordTransform & source_transform,
                                       const MultiAppCoordTransform & destination_transform)
{
  // Only child-hosting ranks have destination storage to validate.
  if (_local_destination)
    _accessor = std::ref(_local_destination->get().getFieldAccessor<T>(_field_name));
  validateVolumeDestination();

  _volume_points.clear();
  _volume_indices_by_rank.clear();
  _boundary_points.clear();
  _boundary_indices_by_rank.clear();
  std::vector<std::string> local_boundaries;
  if (_accessor)
  {
    // Map destination coordinates through the common frame into the source frame.
    const auto map_point = [&](const Foam::vector & point)
    {
      Point target_point;
      for (unsigned int d = 0; d < Foam::vector::nComponents; ++d)
        target_point(d) = point[d];
      return source_transform.mapBack(destination_transform(target_point));
    };
    const auto & mesh = _local_destination->get().mesh().fvMesh();
    auto & accessor = _accessor->get();

    // Map cell and face centres in destination field order.
    if (_volume)
    {
      const auto & centres = mesh.C().primitiveField();
      _volume_points.reserve(centres.size());
      for (const auto & point : centres)
        _volume_points.push_back(map_point(point));
      _volume_indices_by_rank = _evaluator->groupPointsByRank(_volume_points);
    }

    // Validate each selected patch before mapping its face centres.
    local_boundaries = _boundaries ? *_boundaries : accessor.boundaryNames();
    const auto & patches = mesh.boundary();
    for (const auto & boundary : local_boundaries)
    {
      const auto [entry, inserted] = _boundary_points.try_emplace(boundary);
      if (!inserted)
        mooseError("foam_boundaries: Patch '", boundary, "' is specified more than once.");

      const auto patch_id = patches.findIndex(boundary);
      if (patch_id < 0)
        mooseError("foam_boundaries: Unknown OpenFOAM patch '", boundary, "'.");

      if (!accessor.hasBoundaryField(boundary))
        mooseError("foam_boundaries: Receiving accessor '",
                   _field_name,
                   "' has no boundary field '",
                   boundary,
                   "'.");

      const auto & patch = patches[patch_id];
      if (patch.size() != accessor.boundaryField(boundary).size())
        mooseError("foam_boundaries: Destination field size does not match OpenFOAM patch '",
                   boundary,
                   "'.");

      auto & points = entry->second;
      points.reserve(patch.size());
      for (const auto & point : patch.Cf())
        points.push_back(map_point(point));
    }
  }

  // Every parent rank must evaluate boundaries in the same order.
  if (!_boundaries)
  {
    // Child ranks normally share patch names, even where a patch has no local faces.
    // Parent ranks without the child have no accessor or local boundary names, but must
    // participate in every boundary evaluation. The union gives all parent ranks the same
    // list and also accommodates different boundary selections in partial accessors.
    std::set<std::string> boundaries(local_boundaries.begin(), local_boundaries.end());
    _communicator.set_union(boundaries);
    _boundaries.emplace(boundaries.begin(), boundaries.end());
  }

  // Ranks without destination storage for a boundary use empty point and index lists.
  for (const auto & boundary : *_boundaries)
  {
    const auto & points = _boundary_points[boundary];
    _boundary_indices_by_rank.emplace(boundary, _evaluator->groupPointsByRank(points));
  }
}

template <typename T>
void
LibMeshToFoamTransfer<T>::execute() const
{
  Foam::Field<T> empty_field;
  if (_volume)
  {
    // Ranks without the child still participate with empty volume points and storage.
    auto & field = _accessor ? _accessor->get().internalField() : empty_field;
    _evaluator->evaluate(_volume_points, _volume_indices_by_rank, field);
  }
  for (const auto & boundary : *_boundaries)
  {
    auto & field = _accessor && _accessor->get().hasBoundaryField(boundary)
                       ? _accessor->get().boundaryField(boundary)
                       : empty_field;
    const auto & points = _boundary_points.at(boundary);
    auto & indices = _boundary_indices_by_rank.at(boundary);
    _evaluator->evaluate(points, indices, field);
  }
}

template class LibMeshToFoamTransfer<Foam::scalar>;
template class LibMeshToFoamTransfer<Foam::vector>;
