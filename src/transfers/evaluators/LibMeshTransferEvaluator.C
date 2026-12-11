#include "LibMeshTransferEvaluator.h"
#include "FEProblemBase.h"
#include "DisplacedProblem.h"
#include "MooseError.h"
#include "libmesh/equation_systems.h"

template <typename T>
libMesh::MeshBase &
LibMeshTransferEvaluator<T>::getSourceMesh(FEProblemBase & problem, bool use_displaced)
{
  if (use_displaced && !problem.getDisplacedProblem())
    mooseError("No displaced problem to provide displaced source geometry.");
  auto & equations = use_displaced ? problem.getDisplacedProblem()->es() : problem.es();
  return equations.get_mesh();
}

template class LibMeshTransferEvaluator<Foam::scalar>;
template class LibMeshTransferEvaluator<Foam::vector>;
