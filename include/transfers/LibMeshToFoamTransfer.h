#pragma once

#include "FoamFieldAccessor.h"
#include "LibMeshTransferEvaluator.h"
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class FoamProblem;
class MultiAppCoordTransform;

/// Non-templated interface used by the MOOSE-facing transfer after value-type selection.
class LibMeshToFoamTransferBase
{
public:
  virtual ~LibMeshToFoamTransferBase() = default;
  /// Collectively validate storage, map destination points, and prepare their request routing.
  virtual void initialSetup(const MultiAppCoordTransform & source_transform,
                            const MultiAppCoordTransform & destination_transform) = 0;
  virtual void execute() const = 0;
};

/// Own destination mapping and evaluation into borrowed OpenFOAM storage.
template <typename T>
class LibMeshToFoamTransfer : public LibMeshToFoamTransferBase
{
public:
  /// The destination, its storage, and communicator must outlive this transfer.
  /// An absent local destination means this rank does not host the child.
  /// Omitted boundaries use accessor defaults.
  LibMeshToFoamTransfer(std::unique_ptr<LibMeshTransferEvaluator<T>> evaluator,
                        std::optional<std::reference_wrapper<FoamProblem>> local_destination,
                        const libMesh::Parallel::Communicator & communicator,
                        std::string field_name,
                        bool volume,
                        std::optional<std::vector<std::string>> boundaries);

  void initialSetup(const MultiAppCoordTransform & source_transform,
                    const MultiAppCoordTransform & destination_transform) override;
  /// All parent ranks participate, including those without local destination storage.
  void execute() const override;

private:
  using PointIndicesByRank = typename LibMeshTransferEvaluator<T>::PointIndicesByRank;

  void validateVolumeDestination() const;

  std::unique_ptr<LibMeshTransferEvaluator<T>> _evaluator;
  /// Local OpenFOAM destination, absent on parent ranks that do not host the child.
  /// The MultiApp validates its type before constructing this transfer.
  std::optional<std::reference_wrapper<FoamProblem>> _local_destination;
  std::optional<std::reference_wrapper<FoamFieldAccessor<T>>> _accessor;
  const libMesh::Parallel::Communicator & _communicator;
  const std::string _field_name;
  const bool _volume;
  /// Input selection, resolved during setup to the common boundary evaluation order.
  /// An engaged empty list explicitly disables boundary transfers.
  std::optional<std::vector<std::string>> _boundaries;
  std::vector<Point> _volume_points;
  PointIndicesByRank _volume_indices_by_rank;
  std::map<std::string, std::vector<Point>> _boundary_points;
  std::map<std::string, PointIndicesByRank> _boundary_indices_by_rank;
};

extern template class LibMeshToFoamTransfer<Foam::scalar>;
extern template class LibMeshToFoamTransfer<Foam::vector>;
