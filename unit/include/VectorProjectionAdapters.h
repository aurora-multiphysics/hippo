#pragma once

#include "MooseError.h"
#include "MooseTypes.h"
#include "fvCFD_moose.h"
#include "libmesh/fem_context.h"
#include "libmesh/fem_function_base.h"
#include "libmesh/generic_projector.h"
#include "libmesh/vector_value.h"
#include <functional>
#include <memory>
#include <vector>

namespace EvaluatorTest
{
/// Adapt a callable returning a Foam vector for projection of a single libMesh vector variable.
class VectorFunction : public libMesh::FEMFunctionBase<libMesh::VectorValue<libMesh::Number>>
{
public:
  /// Copy the callable and retain the number of physical components used by the test mesh.
  VectorFunction(const std::function<Foam::vector(const Point &)> & source_value,
                 unsigned int dimension)
    : _function(source_value), _dimension(dimension)
  {
  }

  /// libMesh clones the function when creating projection workers.
  std::unique_ptr<libMesh::FEMFunctionBase<libMesh::VectorValue<libMesh::Number>>>
  clone() const override
  {
    return std::make_unique<VectorFunction>(*this);
  }

  /// Copy the test function's Foam vector into a libMesh vector, leaving unused components zero.
  libMesh::VectorValue<libMesh::Number>
  operator()(const libMesh::FEMContext &, const Point & point, Real = 0.) override
  {
    const auto source_value = _function(point);
    libMesh::VectorValue<libMesh::Number> value;
    for (unsigned int component = 0; component < _dimension; ++component)
      value(component) = source_value[component];
    return value;
  }

  /// Return one vector-valued entry for the test system's single variable.
  void operator()(const libMesh::FEMContext & context,
                  const Point & point,
                  Real time,
                  libMesh::DenseVector<libMesh::VectorValue<libMesh::Number>> & output) override
  {
    output(0) = (*this)(context, point, time);
  }

private:
  std::function<Foam::vector(const Point &)> _function;
  const unsigned int _dimension;
};

/// Adapt the projection interface to scalar DOF coefficients for a vector-valued function.
/// GenericProjector compiles its old-DOF paths even though is_grid_projection() returns false.
/// FEMFunctionWrapper declares vector outputs for those paths, so provide the required signatures.
class VectorProjectionValues
  : public libMesh::FEMFunctionWrapper<libMesh::VectorValue<libMesh::Number>>
{
public:
  using libMesh::FEMFunctionWrapper<libMesh::VectorValue<libMesh::Number>>::FEMFunctionWrapper;

  /// Node DOF copying is unsupported, these tests project an analytical function.
  void eval_old_dofs(const libMesh::Elem &,
                     unsigned int,
                     unsigned int,
                     std::vector<dof_id_type> &,
                     std::vector<libMesh::Number> &)
  {
    mooseError("Test function projection must not copy old DOFs.");
  }

  /// Element DOF copying is likewise unused, fail explicitly if the projector requests it.
  void eval_old_dofs(const libMesh::Elem &,
                     const libMesh::FEType &,
                     unsigned int,
                     unsigned int,
                     std::vector<dof_id_type> &,
                     std::vector<libMesh::Number> &)
  {
    mooseError("Test function projection must not copy old DOFs.");
  }
};

} // namespace EvaluatorTest
