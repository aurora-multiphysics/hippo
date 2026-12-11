#pragma once

#include "LibMeshCollectiveEvaluator.h"
#include "KDTree.h"
#include "NearestEvaluation.h"
#include <cstddef>
#include <memory>

class FEProblemBase;
class MooseEnum;
namespace libMesh
{
class Elem;
class MeshBase;
}

/// Fixed-count nearest sampling of owned nodes or element vertex averages on a fixed mesh.
template <typename T>
class LibMeshNearestLocationEvaluator : public LibMeshCollectiveEvaluator<T, NearestEvaluation<T>>
{
public:
  /// Source geometry, topology, ownership, and variable support must remain fixed.
  /// The source problem, solution, and communicator must outlive this evaluator.
  LibMeshNearestLocationEvaluator(LibMeshVariableAccessor<T> source,
                                  FEProblemBase & problem,
                                  bool use_displaced,
                                  const libMesh::Parallel::Communicator & communicator,
                                  const MooseEnum & source_type,
                                  unsigned int num_nearest_points = 1);

  /// Direct libMesh entry point, the source reader supplies variable_default semantics.
  /// Geometry must share source entity IDs/topology. All dependencies must outlive this object.
  LibMeshNearestLocationEvaluator(LibMeshVariableAccessor<T> source,
                                  libMesh::MeshBase & geometry,
                                  const libMesh::Parallel::Communicator & communicator,
                                  const MooseEnum & source_type,
                                  unsigned int max_leaf_size,
                                  unsigned int num_nearest_points = 1);

protected:
  using EvaluatorBase = LibMeshCollectiveEvaluator<T, NearestEvaluation<T>>;
  using EvaluatorBase::_source;
  using EvaluatorBase::getSourceMesh;
  std::vector<NearestEvaluation<T>> evaluateLocal(const Point & point) const override;
  void accumulateContribution(std::vector<NearestEvaluation<T>> & results,
                              const NearestEvaluation<T> & contribution) const override;
  T finalize(const std::vector<NearestEvaluation<T>> & results) const override;
  void selectSourceRanks(const Point & point,
                         const std::vector<libMesh::BoundingBox> & boxes,
                         std::vector<processor_id_type> & ranks) const override;

private:
  void collectNodeSamples(const libMesh::MeshBase & geometry_mesh,
                          const libMesh::Parallel::Communicator & communicator);
  void collectCentroidSamples(const libMesh::MeshBase & geometry_mesh);

  /// Read a selected local sample without synchronizing the solution.
  T sampleValue(std::size_t sample_index) const;

  const unsigned int _num_nearest_points;
  bool _sample_nodes = false;
  std::vector<dof_id_type> _sample_ids;
  std::vector<Point> _points;
  std::vector<std::size_t> _sample_counts;
  // Declared last so the tree is destroyed before the points it references.
  std::unique_ptr<KDTree> _tree;
};

extern template class LibMeshNearestLocationEvaluator<Foam::scalar>;
extern template class LibMeshNearestLocationEvaluator<Foam::vector>;
