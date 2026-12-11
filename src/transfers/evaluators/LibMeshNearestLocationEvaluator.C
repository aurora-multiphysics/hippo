#include "LibMeshNearestLocationEvaluator.h"
#include "FEProblemBase.h"
#include "MooseMesh.h"
#include "MooseError.h"
#include "MooseEnum.h"
#include "libmesh/dof_map.h"
#include "libmesh/elem.h"
#include "libmesh/fe_interface.h"
#include "libmesh/node.h"
#include "libmesh/system.h"
#include "libmesh/variable.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace
{
Real
closestDistanceSquared(const Point & point, const libMesh::BoundingBox & box)
{
  Real distance_squared = 0.;
  for (unsigned int d = 0; d < LIBMESH_DIM; ++d)
  {
    const auto closest_coordinate = std::clamp(point(d), box.min()(d), box.max()(d));
    const auto distance = point(d) - closest_coordinate;
    distance_squared += distance * distance;
  }
  return distance_squared;
}

Real
farthestDistanceSquared(const Point & point, const libMesh::BoundingBox & box)
{
  Real distance_squared = 0.;
  for (unsigned int d = 0; d < LIBMESH_DIM; ++d)
  {
    const auto distance =
        std::max(std::abs(point(d) - box.min()(d)), std::abs(point(d) - box.max()(d)));
    distance_squared += distance * distance;
  }
  return distance_squared;
}
}

/// MOOSE constructor
template <typename T>
LibMeshNearestLocationEvaluator<T>::LibMeshNearestLocationEvaluator(
    LibMeshVariableAccessor<T> source,
    FEProblemBase & problem,
    bool use_displaced,
    const libMesh::Parallel::Communicator & communicator,
    const MooseEnum & source_type,
    unsigned int num_nearest_points)
  : LibMeshNearestLocationEvaluator(source,
                                    getSourceMesh(problem, use_displaced),
                                    communicator,
                                    source_type,
                                    problem.mesh().getMaxLeafSize(),
                                    num_nearest_points)
{
}

/// Convenience constructor to allow testing independent of MOOSE
template <typename T>
LibMeshNearestLocationEvaluator<T>::LibMeshNearestLocationEvaluator(
    LibMeshVariableAccessor<T> source,
    libMesh::MeshBase & geometry_mesh,
    const libMesh::Parallel::Communicator & communicator,
    const MooseEnum & source_type,
    unsigned int max_leaf_size,
    unsigned int num_nearest_points)
  : EvaluatorBase(source, communicator), _num_nearest_points(num_nearest_points)
{
  if (!_num_nearest_points)
    mooseError("num_nearest_points must be greater than zero.");

  if (source_type != "nodes" && source_type != "centroids" && source_type != "variable_default")
    mooseError("Unknown nearest-location source_type: ", source_type, ".");
  _sample_nodes = source_type == "nodes" || (source_type == "variable_default" && source.isNodal());

  if (_sample_nodes)
    collectNodeSamples(geometry_mesh, communicator);
  else
    collectCentroidSamples(geometry_mesh);

  // KDTree retains iterators into _points; never modify its storage after this point.
  if (!_points.empty())
  {
    if (_points.size() > std::numeric_limits<unsigned int>::max())
      mooseError("Too many local samples for the nearest-location KDTree query interface.");
    _tree = std::make_unique<KDTree>(_points, max_leaf_size);
  }

  libMesh::BoundingBox box;
  for (const auto & point : _points)
    box.union_with(point);
  this->gatherSourceBoundingBox(box);
  communicator.allgather(_points.size(), _sample_counts);
}

template <typename T>
void
LibMeshNearestLocationEvaluator<T>::selectSourceRanks(
    const Point & point,
    const std::vector<libMesh::BoundingBox> & boxes,
    std::vector<processor_id_type> & ranks) const
{
  ranks.clear();

  // A box with enough samples gives an upper bound on the global Nth distance.
  // With no such box, an infinite cutoff leaves every populated rank eligible.
  auto cutoff = std::numeric_limits<Real>::infinity();
  for (processor_id_type pid = 0; pid < boxes.size(); ++pid)
    if (_sample_counts[pid] >= _num_nearest_points)
      cutoff = std::min(cutoff, farthestDistanceSquared(point, boxes[pid]));

  const bool has_cutoff = std::isfinite(cutoff);
  for (processor_id_type pid = 0; pid < boxes.size(); ++pid)
  {
    // Keep equal distances so entity ID can still resolve ties.
    if (!_sample_counts[pid] || (has_cutoff && closestDistanceSquared(point, boxes[pid]) > cutoff))
      continue;
    ranks.push_back(pid);
  }
}

template <typename T>
void
LibMeshNearestLocationEvaluator<T>::collectNodeSamples(
    const libMesh::MeshBase & geometry_mesh, const libMesh::Parallel::Communicator & communicator)
{
  const auto & source_mesh = _source.mesh();
  const auto & system = _source.system();
  const auto variable_number = _source.variable();
  const auto & fe_type = system.variable_type(variable_number);

  bool has_p_refinement = false;
  for (const auto * elem : source_mesh.active_local_element_ptr_range())
  {
    if (elem->p_level() > 0)
    {
      has_p_refinement = true;
      break;
    }
  }
  communicator.max(has_p_refinement);
  if (has_p_refinement)
  {
    mooseError("Nearest-location node sampling does not support p-refined source meshes; "
               "use source_type = centroids.");
  }

  const auto continuity = libMesh::FEInterface::get_continuity(fe_type);
  if (continuity == libMesh::DISCONTINUOUS || continuity == libMesh::SIDE_DISCONTINUOUS)
    mooseError("Source variable cannot be sampled at nodes as it is discontinuous.");

  if ((fe_type.family != libMesh::LAGRANGE && fe_type.family != libMesh::LAGRANGE_VEC) ||
      (fe_type.order != libMesh::FIRST && fe_type.order != libMesh::SECOND))
    mooseError(
        "Nearest-location node sampling supports only first- and second-order Lagrange fields.");

  for (const auto * node : source_mesh.local_node_ptr_range())
  {
    const auto n_dofs = node->n_dofs(system.number(), variable_number);
    if (!n_dofs)
      continue;
    if (n_dofs > Foam::pTraits<T>::nComponents)
      mooseError("Source node has more components than the destination field.");

    _points.push_back(geometry_mesh.node_ref(node->id()));
    _sample_ids.push_back(node->id());
  }
}

template <typename T>
void
LibMeshNearestLocationEvaluator<T>::collectCentroidSamples(const libMesh::MeshBase & geometry_mesh)
{
  const auto & system = _source.system();
  const auto variable_number = _source.variable();
  const auto & variable = system.variable(variable_number);
  std::vector<dof_id_type> dofs;
  for (const auto * elem : _source.mesh().active_local_element_ptr_range())
  {
    if (!variable.active_on_subdomain(elem->subdomain_id()))
      continue;
    // Element DOFs alone exclude nodal fields, so inspect all variable DOFs on the element.
    system.get_dof_map().dof_indices(elem, dofs, variable_number);
    if (dofs.empty())
      continue;
    _points.push_back(geometry_mesh.elem_ref(elem->id()).vertex_average());
    _sample_ids.push_back(elem->id());
  }
}

template <typename T>
std::vector<NearestEvaluation<T>>
LibMeshNearestLocationEvaluator<T>::evaluateLocal(const Point & point) const
{
  if (!_tree)
    return {};

  const auto sample_count = static_cast<unsigned int>(_sample_ids.size());
  const auto selected_count = std::min(_num_nearest_points, sample_count);
  auto search_count = selected_count;
  std::vector<std::size_t> indices;
  std::vector<Real> distances;
  // Expand the search until it includes every sample tied at the distance cutoff.
  // The sort below then breaks those ties by entity ID.
  while (true)
  {
    distances.resize(search_count);
    _tree->neighborSearch(point, search_count, indices, distances);

    const Real cutoff_dist_squared = distances[selected_count - 1];
    const bool found_farther_sample = distances.back() > cutoff_dist_squared;
    const bool searched_all_samples = search_count == sample_count;
    if (searched_all_samples || found_farther_sample)
      break;

    // double the search count until the sample count is reached
    search_count = search_count > sample_count / 2 ? sample_count : search_count * 2;
  }

  // Keep squared distances and source sample indices while sorting.
  std::vector<std::pair<Real, std::size_t>> candidates;
  candidates.reserve(indices.size());
  for (std::size_t i = 0; i < indices.size(); ++i)
    candidates.emplace_back(distances[i], indices[i]);

  // Only the first selected_count candidates required
  std::partial_sort(candidates.begin(),
                    candidates.begin() + selected_count,
                    candidates.end(),
                    [this](const auto & a, const auto & b)
                    {
                      return a.first < b.first ||
                             (a.first == b.first && _sample_ids[a.second] < _sample_ids[b.second]);
                    });

  // Create vector with the selected candidates
  std::vector<NearestEvaluation<T>> selected;
  selected.reserve(selected_count);
  for (unsigned int i = 0; i < selected_count; ++i)
  {
    const auto & [distance_squared, sample_index] = candidates[i];
    selected.push_back({sampleValue(sample_index), distance_squared, _sample_ids[sample_index]});
  }
  return selected;
}

template <typename T>
T
LibMeshNearestLocationEvaluator<T>::sampleValue(std::size_t sample_index) const
{
  const auto id = _sample_ids[sample_index];
  if (_sample_nodes)
    return _source.nodalValue(_source.mesh().node_ref(id));

  // The search geometry may be displaced. Read the centroid value at the matching
  // element's vertex average on the original source mesh.
  const auto & elem = _source.mesh().elem_ref(id);
  return _source.elementValue(elem, elem.vertex_average());
}

template <typename T>
void
LibMeshNearestLocationEvaluator<T>::accumulateContribution(
    std::vector<NearestEvaluation<T>> & results, const NearestEvaluation<T> & contribution) const
{
  const auto prefer = [](const NearestEvaluation<T> & a, const NearestEvaluation<T> & b)
  {
    return a.distance_squared < b.distance_squared ||
           (a.distance_squared == b.distance_squared && a.entity_id < b.entity_id);
  };
  const auto position = std::lower_bound(results.begin(), results.end(), contribution, prefer);
  results.insert(position, contribution);
  if (results.size() > _num_nearest_points)
    results.pop_back();
}

template <typename T>
T
LibMeshNearestLocationEvaluator<T>::finalize(
    const std::vector<NearestEvaluation<T>> & results) const
{
  T sum = Foam::pTraits<T>::zero;
  for (const auto & evaluation : results)
    sum += evaluation.value;
  return sum / results.size();
}

template class LibMeshNearestLocationEvaluator<Foam::scalar>;
template class LibMeshNearestLocationEvaluator<Foam::vector>;
