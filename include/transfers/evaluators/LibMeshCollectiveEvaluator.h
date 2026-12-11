#pragma once

#include "LibMeshTransferEvaluator.h"
#include "LibMeshVariableAccessor.h"
#include "libmesh/bounding_box.h"
#include "libmesh/parallel.h"
#include <utility>

/// Exchange query points and typed evaluations across MPI ranks, then write the destination field.
/// Derived evaluators define how to sample locally, merge replies, and finalize each value.
template <typename T, typename Evaluation>
class LibMeshCollectiveEvaluator : public LibMeshTransferEvaluator<T>
{
public:
  using PointIndicesByRank = typename LibMeshTransferEvaluator<T>::PointIndicesByRank;

  PointIndicesByRank groupPointsByRank(const std::vector<Point> & points) const override;
  void evaluate(const std::vector<Point> & points,
                const PointIndicesByRank & indices_by_rank,
                Foam::Field<T> & destination) const override;

protected:
  /// The source system and communicator must outlive this evaluator.
  LibMeshCollectiveEvaluator(LibMeshVariableAccessor<T> source,
                             const libMesh::Parallel::Communicator & communicator)
    : _source(std::move(source)), _communicator(communicator)
  {
  }

  /// Return an empty list for a local miss.
  virtual std::vector<Evaluation> evaluateLocal(const Point & point) const = 0;
  /// Merge a received evaluation into the results for its query point.
  virtual void accumulateContribution(std::vector<Evaluation> & results,
                                      const Evaluation & contribution) const = 0;
  /// Combine the retained evaluations for a point with at least one result.
  virtual T finalize(const std::vector<Evaluation> & results) const = 0;

  /// Gather local bounding boxes so every rank has each rank's bounding box.
  void gatherSourceBoundingBox(const libMesh::BoundingBox & local_box);

  /// Replace the contents of ranks with the source ranks that may contribute to this point.
  virtual void selectSourceRanks(const Point & point,
                                 const std::vector<libMesh::BoundingBox> & boxes,
                                 std::vector<processor_id_type> & ranks) const = 0;

  LibMeshVariableAccessor<T> _source;

private:
  const libMesh::Parallel::Communicator & _communicator;
  /// One source bounding box per rank, gathered before evaluation.
  std::vector<libMesh::BoundingBox> _source_bounding_boxes;
};
