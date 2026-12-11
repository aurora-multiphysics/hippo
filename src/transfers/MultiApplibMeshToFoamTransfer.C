#include "fvCFD_moose.h"
#include "MultiApplibMeshToFoamTransfer.h"
#include "FoamProblem.h"
#include "LibMeshShapeFunctionEvaluator.h"
#include "LibMeshNearestLocationEvaluator.h"
#include "MooseEnum.h"
#include "MooseError.h"
#include "Registry.h"
#include "MooseVariableFieldBase.h"
#include <functional>
#include <memory>
#include <optional>
#include <utility>

registerMooseObject("hippoApp", MultiApplibMeshToFoamTransfer);

InputParameters
MultiApplibMeshToFoamTransfer::validParams()
{
  InputParameters params = MultiAppFoamTransfer::validParams();
  params.addParam<std::vector<std::string>>(
      "foam_boundaries",
      std::vector<std::string>{},
      "Destination patches. If omitted, use all boundaries exposed by the receiving accessor. "
      "An explicitly empty list transfers no boundary values.");
  params.addParam<bool>(
      "volume", false, "Transfer values at cell centres into the receiving internal field.");
  params.addRequiredParam<VariableName>(
      "foam_variable", "Registered destination object name (variable, BC, or other field owner)");
  params.addRequiredParam<VariableName>(
      "libmesh_variable",
      "Source libMesh scalar or vector field, which determines the destination type");
  params.addParam<MooseEnum>("evaluation_method",
                             MooseEnum("shape_function nearest_location", "shape_function"),
                             "Source field evaluation method.");
  params.addRangeCheckedParam<Real>(
      "bbox_factor",
      1. + libMesh::TOLERANCE,
      "bbox_factor >= 1",
      "Width multiplier for the source rank bounding boxes used by shape_function. "
      "Larger values can increase the number of ranks queried. "
      "Parameter ignored when using nearest_location");
  params.addParam<MooseEnum>(
      "source_type",
      MooseEnum("nodes centroids variable_default", "variable_default"),
      "Sampling for nearest_location: nodes, centroids (vertex averages), or "
      "variable_default (nodes for nodal variables, centroids otherwise). "
      "Source geometry and destination mappings are cached and must remain fixed.");
  params.addRangeCheckedParam<unsigned int>(
      "num_nearest_points",
      1,
      "num_nearest_points > 0",
      "Number of globally nearest samples to average equally. Distance ties are resolved by "
      "global entity ID, independently of source rank ownership.");
  return params;
}

MultiApplibMeshToFoamTransfer::MultiApplibMeshToFoamTransfer(const InputParameters & params)
  : MultiAppFoamTransfer(params),
    _foam_var_name(getParam<VariableName>("foam_variable")),
    _libmesh_var_name(getParam<VariableName>("libmesh_variable"))
{
  if (getParam<MooseEnum>("evaluation_method") != "nearest_location" &&
      isParamSetByUser("source_type"))
    paramError("source_type", "Only valid with evaluation_method = nearest_location.");
  if (getParam<MooseEnum>("evaluation_method") != "nearest_location" &&
      isParamSetByUser("num_nearest_points"))
    paramError("num_nearest_points", "Only valid with evaluation_method = nearest_location.");
}

void
MultiApplibMeshToFoamTransfer::execute()
{
  prepareApplications();

  if (_current_direction != TO_MULTIAPP)
    mooseError("MultiApplibMeshToFoamTransfer currently supports only parent-to-child transfers.");

  if (!_transfer)
  {
    const auto & source = getActiveFromProblem().getVariable(
        0, _libmesh_var_name, Moose::VarKindType::VAR_ANY, Moose::VarFieldType::VAR_FIELD_ANY);
    if (source.fieldType() == Moose::VarFieldType::VAR_FIELD_VECTOR)
      _transfer = initializeTransfer<Foam::vector>();
    else if (source.fieldType() == Moose::VarFieldType::VAR_FIELD_STANDARD)
      _transfer = initializeTransfer<Foam::scalar>();
    else
      paramError("libmesh_variable", "Transfers support scalar and vector fields only.");
  }

  _transfer->execute();
}

template <typename T>
std::unique_ptr<LibMeshToFoamTransferBase>
MultiApplibMeshToFoamTransfer::initializeTransfer()
{
  LibMeshVariableAccessor<T> source(getActiveFromProblem(), _libmesh_var_name);
  std::unique_ptr<LibMeshTransferEvaluator<T>> evaluator;
  if (getParam<MooseEnum>("evaluation_method") == "nearest_location")
    evaluator = std::make_unique<LibMeshNearestLocationEvaluator<T>>(
        source,
        getActiveFromProblem(),
        _displaced_source_mesh,
        comm(),
        getParam<MooseEnum>("source_type"),
        getParam<unsigned int>("num_nearest_points"));
  else
    evaluator = std::make_unique<LibMeshShapeFunctionEvaluator<T>>(source,
                                                                   getActiveFromProblem(),
                                                                   _displaced_source_mesh,
                                                                   comm(),
                                                                   getParam<Real>("bbox_factor"));

  std::optional<std::reference_wrapper<FoamProblem>> local_destination;
  if (hasActiveToProblem())
    local_destination = std::ref(foamProblem(getActiveToProblem()));

  std::optional<std::vector<std::string>> boundaries;
  if (isParamSetByUser("foam_boundaries"))
    boundaries = getParam<std::vector<std::string>>("foam_boundaries");

  auto transfer = std::make_unique<LibMeshToFoamTransfer<T>>(std::move(evaluator),
                                                             local_destination,
                                                             comm(),
                                                             _foam_var_name,
                                                             getParam<bool>("volume"),
                                                             std::move(boundaries));
  transfer->initialSetup(getActiveFromTransform(), getActiveToTransform());
  return transfer;
}
