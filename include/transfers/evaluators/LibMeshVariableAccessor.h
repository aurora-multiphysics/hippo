#pragma once

#include "MooseTypes.h"
#include "fvCFD_moose.h"

class FEProblemBase;
class MooseVariableFieldBase;
namespace libMesh
{
class System;
class MeshBase;
class Elem;
class Node;
}

/// Borrow a libMesh source variable and reconstruct typed values, without searches or communication.
template <typename T>
class LibMeshVariableAccessor
{
public:
  LibMeshVariableAccessor(libMesh::System & system, unsigned int variable);
  LibMeshVariableAccessor(FEProblemBase & problem, const VariableName & variable);

  libMesh::System & system() const { return _system; }
  unsigned int variable() const { return _variable; }
  libMesh::MeshBase & mesh() const;
  bool isNodal() const;

  /// Read a Lagrange node's components from the current local solution.
  T nodalValue(const libMesh::Node & node) const;
  /// Evaluate the FE field on the supplied geometry, using matching source entity IDs and DOFs.
  T elementValue(const libMesh::Elem & element, const Point & point) const;

private:
  explicit LibMeshVariableAccessor(MooseVariableFieldBase & source);
  libMesh::System & _system;
  const unsigned int _variable;
};

template <>
Foam::scalar LibMeshVariableAccessor<Foam::scalar>::elementValue(const libMesh::Elem & element,
                                                                 const Point & point) const;
template <>
Foam::vector LibMeshVariableAccessor<Foam::vector>::elementValue(const libMesh::Elem & element,
                                                                 const Point & point) const;

extern template class LibMeshVariableAccessor<Foam::scalar>;
extern template class LibMeshVariableAccessor<Foam::vector>;
