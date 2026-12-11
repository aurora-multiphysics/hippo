#include "LibMeshVariableAccessor.h"
#include "FEProblemBase.h"
#include "MooseVariableFieldBase.h"
#include "SystemBase.h"
#include "libmesh/system.h"
#include "libmesh/fe_interface.h"
#include "libmesh/fe_base.h"
#include "libmesh/fe_map.h"
#include "libmesh/dof_map.h"
#include "libmesh/numeric_vector.h"
#include "libmesh/elem.h"
#include "libmesh/node.h"
#include "libmesh/mesh_base.h"
#include <type_traits>

template <typename T>
LibMeshVariableAccessor<T>::LibMeshVariableAccessor(libMesh::System & system, unsigned int variable)
  : _system(system), _variable(variable)
{
  const auto expected =
      std::is_same_v<T, Foam::scalar> ? libMesh::TYPE_SCALAR : libMesh::TYPE_VECTOR;
  if (libMesh::FEInterface::field_type(system.variable_type(variable)) != expected)
    mooseError("Source field type does not match the source reader value type.");
}

template <typename T>
LibMeshVariableAccessor<T>::LibMeshVariableAccessor(FEProblemBase & problem,
                                                    const VariableName & variable)
  : LibMeshVariableAccessor(problem.getVariable(
        0, variable, Moose::VarKindType::VAR_ANY, Moose::VarFieldType::VAR_FIELD_ANY))
{
}

template <typename T>
LibMeshVariableAccessor<T>::LibMeshVariableAccessor(MooseVariableFieldBase & source)
  : LibMeshVariableAccessor(source.sys().system(), source.number())
{
  const auto expected = std::is_same_v<T, Foam::scalar> ? Moose::VarFieldType::VAR_FIELD_STANDARD
                                                        : Moose::VarFieldType::VAR_FIELD_VECTOR;
  if (source.fieldType() != expected)
    mooseError("Source field type does not match the source reader value type.");
}

template <>
Foam::scalar
LibMeshVariableAccessor<Foam::scalar>::elementValue(const libMesh::Elem & element,
                                                    const Point & point) const
{
  return _system.point_value(_variable, point, element);
}

template <>
Foam::vector
LibMeshVariableAccessor<Foam::vector>::elementValue(const libMesh::Elem & element,
                                                    const Point & point) const
{
  // Locate the evaluation point in the element's reference coordinates.
  const std::vector<Point> reference_points{
      libMesh::FEMap::inverse_map(element.dim(), &element, point)};

  // Create a vector FE evaluator for the source variable's family and order.
  // reinit below evaluates its shape functions on the supplied mesh element.
  auto fe = libMesh::FEVectorBase::build(element.dim(), _system.variable_type(_variable));

  // Request shape values before reinit, which computes their physical-space mapping,
  // including the transformations required by H(curl) and H(div) elements.
  const auto & shape_values = fe->get_phi();
  fe->reinit(&element, &reference_points);

  // The supplied element may belong to MOOSE's displaced mesh, while _system stores the
  // solution on the undisplaced source mesh. Use the matching source element for DOF indices,
  // keeping the supplied element's geometry and Jacobian for the shape values above.
  const auto * source_element = _system.get_mesh().elem_ptr(element.id());
  std::vector<dof_id_type> dof_indices;
  _system.get_dof_map().dof_indices(source_element, dof_indices, _variable);

  // Each solution coefficient multiplies a vector shape function at our single query point.
  Foam::vector value = Foam::vector::zero;
  for (std::size_t i = 0; i < dof_indices.size(); ++i)
  {
    const auto coefficient = (*_system.current_local_solution)(dof_indices[i]);
    const auto & shape_at_point = shape_values[i][0];
    for (unsigned int component = 0; component < element.dim(); ++component)
      value[component] += coefficient * shape_at_point(component);
  }
  return value;
}

template <typename T>
libMesh::MeshBase &
LibMeshVariableAccessor<T>::mesh() const
{
  return _system.get_mesh();
}

template <typename T>
bool
LibMeshVariableAccessor<T>::isNodal() const
{
  const auto continuity = libMesh::FEInterface::get_continuity(_system.variable_type(_variable));
  return continuity == libMesh::C_ZERO || continuity == libMesh::C_ONE;
}

template <typename T>
T
LibMeshVariableAccessor<T>::nodalValue(const libMesh::Node & node) const
{
  const auto count = node.n_dofs(_system.number(), _variable);
  if (count > Foam::pTraits<T>::nComponents)
    mooseError("Source node has more components than the destination field.");
  T value = Foam::pTraits<T>::zero;
  for (unsigned int i = 0; i < count; ++i)
    Foam::setComponent(value, i) =
        (*_system.current_local_solution)(node.dof_number(_system.number(), _variable, i));
  return value;
}

template class LibMeshVariableAccessor<Foam::scalar>;
template class LibMeshVariableAccessor<Foam::vector>;
