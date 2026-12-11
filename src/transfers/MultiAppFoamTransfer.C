#include "FEProblemBase.h"
#include "MultiAppFoamTransfer.h"
#include "FoamProblem.h"
#include "MooseError.h"
#include "MultiApp.h"
#include <functional>

InputParameters
MultiAppFoamTransfer::validParams()
{
  return MultiAppTransfer::validParams();
}

MultiAppFoamTransfer::MultiAppFoamTransfer(const InputParameters & params)
  : MultiAppTransfer(params)
{
}

void
MultiAppFoamTransfer::prepareApplications()
{
  _active_from_problem.reset();
  _active_to_problem.reset();
  getAppInfo();

  if (_current_direction != TO_MULTIAPP && _current_direction != FROM_MULTIAPP)
    mooseError("OpenFOAM transfers support only parent-to-child or child-to-parent transfers.");

  const bool to_child = _current_direction == TO_MULTIAPP;
  const auto multi_app = to_child ? getToMultiApp() : getFromMultiApp();
  if (multi_app->numGlobalApps() != 1)
    paramError(to_child ? "to_multi_app" : "from_multi_app",
               "OpenFOAM transfers require exactly one child instance in the selected MultiApp; "
               "received ",
               multi_app->numGlobalApps(),
               ".");

  auto & parent = multi_app->problemBase();
  std::optional<std::reference_wrapper<FEProblemBase>> child;
  if (multi_app->hasLocalApp(0))
    child = multi_app->appProblemBase(0);
  _active_from_problem = to_child ? parent : child;
  _active_to_problem = to_child ? child : parent;
}

FEProblemBase &
MultiAppFoamTransfer::getActiveFromProblem() const
{
  if (!hasActiveFromProblem())
    mooseError("The active source application is not local to this rank.");
  return _active_from_problem->get();
}

FEProblemBase &
MultiAppFoamTransfer::getActiveToProblem() const
{
  if (!hasActiveToProblem())
    mooseError("The active destination application is not local to this rank.");
  return _active_to_problem->get();
}

FoamProblem &
MultiAppFoamTransfer::foamProblem(FEProblemBase & problem) const
{
  auto * foam_problem = dynamic_cast<FoamProblem *>(&problem);
  if (!foam_problem)
    mooseError("Expected a FoamProblem at the OpenFOAM transfer endpoint.");

  return *foam_problem;
}
