#pragma once

#include "LibMeshCollectiveEvaluator.h"
#include "ShapeEvaluation.h"
#include "libmesh/point_locator_base.h"
#include <memory>
#include <set>

/// Locate containing owned elements and average their reconstructed field values.
template <typename T>
class LibMeshShapeFunctionEvaluator : public LibMeshCollectiveEvaluator<T, ShapeEvaluation<T>>
{
public:
  LibMeshShapeFunctionEvaluator(LibMeshVariableAccessor<T> source,
                                FEProblemBase & problem,
                                bool use_displaced,
                                const libMesh::Parallel::Communicator & communicator,
                                Real bbox_factor = 1. + libMesh::TOLERANCE);

  LibMeshShapeFunctionEvaluator(LibMeshVariableAccessor<T> source,
                                libMesh::MeshBase & geometry,
                                const libMesh::Parallel::Communicator & communicator,
                                Real bbox_factor = 1. + libMesh::TOLERANCE);

protected:
  using EvaluatorBase = LibMeshCollectiveEvaluator<T, ShapeEvaluation<T>>;
  using EvaluatorBase::_source;
  using EvaluatorBase::getSourceMesh;
  std::vector<ShapeEvaluation<T>> evaluateLocal(const Point & point) const override;
  /// Accumulate element sums and counts for the query point.
  void accumulateContribution(std::vector<ShapeEvaluation<T>> & results,
                              const ShapeEvaluation<T> & contribution) const override;
  T finalize(const std::vector<ShapeEvaluation<T>> & results) const override;
  void selectSourceRanks(const Point & point,
                         const std::vector<libMesh::BoundingBox> & boxes,
                         std::vector<processor_id_type> & ranks) const override;

private:
  /// Build the local box, gather all rank boxes, and warn about higher-order geometry.
  void initializeSourceBoundingBox(const libMesh::MeshBase & mesh,
                                   const libMesh::Parallel::Communicator & communicator,
                                   Real bbox_factor);
  /// Query the locator within the source variable's active blocks.
  std::set<const libMesh::Elem *> findCandidateElements(const Point & point) const;

  std::unique_ptr<libMesh::PointLocatorBase> _point_locator;
  const processor_id_type _source_processor_id;
};

extern template class LibMeshShapeFunctionEvaluator<Foam::scalar>;
extern template class LibMeshShapeFunctionEvaluator<Foam::vector>;
