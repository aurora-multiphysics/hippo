#pragma once

#include "InputParameters.h"
#include "MultiAppFoamTransfer.h"
#include "LibMeshToFoamTransfer.h"
#include <memory>

class MultiApplibMeshToFoamTransfer : public MultiAppFoamTransfer
{
public:
  static InputParameters validParams();

  MultiApplibMeshToFoamTransfer(const InputParameters & params);

  void execute() override;

private:
  template <typename T>
  std::unique_ptr<LibMeshToFoamTransferBase> initializeTransfer();

  std::unique_ptr<LibMeshToFoamTransferBase> _transfer;
  /// Registered destination object name
  const VariableName & _foam_var_name;
  /// Source libMesh variable name
  const VariableName & _libmesh_var_name;
};
