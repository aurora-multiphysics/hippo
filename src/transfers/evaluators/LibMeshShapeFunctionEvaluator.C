#include "LibMeshShapeFunctionEvaluator.h"
#include "MooseError.h"
#include "libmesh/elem.h"
#include "libmesh/system.h"
#include "libmesh/mesh_base.h"
#include "libmesh/variable.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
/// Compute source box padding for point containment, with extra allowance for higher-order
/// geometry, TRI3, and TET4.
Real
computePadding(const libMesh::Elem & elem)
{
  const auto type = elem.type();
  if (type == libMesh::NODEELEM)
    return libMesh::TOLERANCE; // Point elements use an absolute tolerance.

  auto padding = libMesh::TOLERANCE * elem.hmax();
  if (elem.default_order() > libMesh::FIRST)
    return padding * (elem.dim() + 2);

  // Tri3 and Tet4 allow each barycentric coordinate to fall below zero by the tolerance.
  if (type == libMesh::TET4 || type == libMesh::TRI3)
    padding *= elem.dim();

  if (type == libMesh::TRI3 && LIBMESH_DIM == 3)
  {
    // Match the perpendicular tolerance in Tri3::contains_point().
    const auto edge1 = elem.point(1) - elem.point(0);
    const auto edge2 = elem.point(2) - elem.point(0);
    const auto normal_size = edge1.cross(edge2).norm();
    if (normal_size == 0.)
      return std::numeric_limits<Real>::infinity();
    padding += libMesh::TOLERANCE * std::max(edge1.norm_sq(), edge2.norm_sq()) / normal_size;
  }

  return padding;
}
}

template <typename T>
LibMeshShapeFunctionEvaluator<T>::LibMeshShapeFunctionEvaluator(
    LibMeshVariableAccessor<T> source,
    FEProblemBase & problem,
    bool use_displaced,
    const libMesh::Parallel::Communicator & communicator,
    Real bbox_factor)
  : LibMeshShapeFunctionEvaluator(
        source, getSourceMesh(problem, use_displaced), communicator, bbox_factor)
{
}

template <typename T>
LibMeshShapeFunctionEvaluator<T>::LibMeshShapeFunctionEvaluator(
    LibMeshVariableAccessor<T> source,
    libMesh::MeshBase & geometry,
    const libMesh::Parallel::Communicator & communicator,
    Real bbox_factor)
  : EvaluatorBase(source, communicator),
    _point_locator(geometry.sub_point_locator()),
    _source_processor_id(source.system().get_mesh().processor_id())
{
  if (!std::isfinite(bbox_factor) || bbox_factor < 1.)
    mooseError("bbox_factor must be finite and at least 1.");

  _point_locator->enable_out_of_mesh_mode();
  initializeSourceBoundingBox(geometry, communicator, bbox_factor);
}

template <typename T>
void
LibMeshShapeFunctionEvaluator<T>::initializeSourceBoundingBox(
    const libMesh::MeshBase & mesh,
    const libMesh::Parallel::Communicator & communicator,
    Real bbox_factor)
{
  libMesh::BoundingBox box;
  bool use_unbounded_box = false;
  bool uses_higher_order_node_box = false;
  const auto & source_blocks = _source.system().variable(_source.variable()).active_subdomains();
  for (const auto * elem : mesh.active_pid_element_ptr_range(_source_processor_id))
  {
    if (!source_blocks.empty() && !source_blocks.count(elem->subdomain_id()))
      continue;

    if (elem->infinite() || elem->mapping_type() != libMesh::LAGRANGE_MAP)
    {
      use_unbounded_box = true;
      break;
    }

    const auto padding = computePadding(*elem);
    if (!std::isfinite(padding))
    {
      use_unbounded_box = true;
      break;
    }

    libMesh::BoundingBox element_box;
    for (const auto & node : elem->node_ref_range())
      element_box.union_with(node);
    for (unsigned int d = 0; d < LIBMESH_DIM; ++d)
    {
      element_box.min()(d) -= padding;
      element_box.max()(d) += padding;
    }
    box.union_with(element_box);
    uses_higher_order_node_box =
        uses_higher_order_node_box || elem->default_order() > libMesh::FIRST;
  }

  if (use_unbounded_box)
  {
    uses_higher_order_node_box = false;
    const auto infinity = std::numeric_limits<Real>::infinity();
    for (unsigned int d = 0; d < LIBMESH_DIM; ++d)
    {
      box.min()(d) = -infinity;
      box.max()(d) = infinity;
    }
  }
  else
  {
    // libMesh adds factor * width to each side, giving a new width of width * (1 + 2 * factor).
    box.scale((bbox_factor - 1.) / 2.);
  }

  this->gatherSourceBoundingBox(box);

  communicator.max(uses_higher_order_node_box);
  if (uses_higher_order_node_box && communicator.rank() == 0)
    mooseWarning("Shape transfer may miss contributions from curved elements that extend beyond "
                 "their node boxes. Increase bbox_factor to add margin.");
}

template <typename T>
void
LibMeshShapeFunctionEvaluator<T>::selectSourceRanks(const Point & point,
                                                    const std::vector<libMesh::BoundingBox> & boxes,
                                                    std::vector<processor_id_type> & ranks) const
{
  ranks.clear();
  for (processor_id_type pid = 0; pid < boxes.size(); ++pid)
    if (boxes[pid].contains_point(point))
      ranks.push_back(pid);
}

template <typename T>
std::vector<ShapeEvaluation<T>>
LibMeshShapeFunctionEvaluator<T>::evaluateLocal(const Point & point) const
{
  ShapeEvaluation<T> local_contribution;
  for (const auto * elem : findCandidateElements(point))
  {
    // Only the owning rank contributes, so ghost elements are not counted twice.
    if (!elem || elem->processor_id() != _source_processor_id)
      continue;
    if (!elem->contains_point(point))
      continue;

    // At an interface, C^0 fields agree across elements, while discontinuous fields
    // can have a different value in each element. Keep the sum and count so every containing
    // element has equal weight in the average across ranks.
    local_contribution.sum += _source.elementValue(*elem, point);
    ++local_contribution.count;
  }
  if (local_contribution.count == 0)
    return {};
  return {local_contribution};
}

template <typename T>
void
LibMeshShapeFunctionEvaluator<T>::accumulateContribution(
    std::vector<ShapeEvaluation<T>> & results, const ShapeEvaluation<T> & contribution) const
{
  if (results.empty())
    results.emplace_back();
  auto & result = results.front();
  result.sum += contribution.sum;
  result.count += contribution.count;
}

template <typename T>
T
LibMeshShapeFunctionEvaluator<T>::finalize(const std::vector<ShapeEvaluation<T>> & results) const
{
  const auto & result = results.front();
  return result.sum / result.count;
}

template <typename T>
std::set<const libMesh::Elem *>
LibMeshShapeFunctionEvaluator<T>::findCandidateElements(const Point & point) const
{
  // An empty block restriction means the source variable is defined on every block.
  const auto & source_blocks = _source.system().variable(_source.variable()).active_subdomains();
  std::set<const libMesh::Elem *> candidate_elements;
  (*_point_locator)(point, candidate_elements, source_blocks.empty() ? nullptr : &source_blocks);
  return candidate_elements;
}

template class LibMeshShapeFunctionEvaluator<Foam::scalar>;
template class LibMeshShapeFunctionEvaluator<Foam::vector>;
