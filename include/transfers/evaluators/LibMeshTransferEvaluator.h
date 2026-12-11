#pragma once

#include "MooseTypes.h"
#include "fvCFD_moose.h"
#include <cstddef>
#include <vector>

class FEProblemBase;
namespace libMesh
{
class MeshBase;
}

/// Distributed typed source evaluation, independent of destination geometry and field ownership.
template <typename T>
class LibMeshTransferEvaluator
{
public:
  using PointIndicesByRank = std::vector<std::vector<std::size_t>>;

  virtual ~LibMeshTransferEvaluator() = default;

  /// Group a fixed list of source-frame points by the ranks that can evaluate them.
  virtual PointIndicesByRank groupPointsByRank(const std::vector<Point> & points) const = 0;

  /// Fill the field in place using the rank indices prepared by this evaluator for these points.
  /// This call is collective, including ranks with empty destinations. Global misses are errors.
  virtual void evaluate(const std::vector<Point> & points,
                        const PointIndicesByRank & indices_by_rank,
                        Foam::Field<T> & destination) const = 0;

protected:
  /// Select the source mesh used to locate query points, using the displaced mesh when requested.
  static libMesh::MeshBase & getSourceMesh(FEProblemBase & problem, bool use_displaced);
};

extern template class LibMeshTransferEvaluator<Foam::scalar>;
extern template class LibMeshTransferEvaluator<Foam::vector>;
