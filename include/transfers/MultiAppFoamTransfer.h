#pragma once

#include "InputParameters.h"
#include "MultiAppTransfer.h"
#include <functional>
#include <optional>

class FoamProblem;

class MultiAppFoamTransfer : public MultiAppTransfer
{
public:
  static InputParameters validParams();
  MultiAppFoamTransfer(const InputParameters & params);

protected:
  /// Refresh the single parent/child pairing and transforms for the current transfer direction.
  void prepareApplications();

  /// Child endpoints are absent on parent ranks that do not host the child.
  bool hasActiveFromProblem() const { return _active_from_problem.has_value(); }
  bool hasActiveToProblem() const { return _active_to_problem.has_value(); }

  /// Getter for the active source transform
  const MultiAppCoordTransform & getActiveFromTransform() const { return *_from_transforms[0]; }
  /// Getter for the active destination transform
  const MultiAppCoordTransform & getActiveToTransform() const { return *_to_transforms[0]; }
  /// Map a point in the active destination app frame to the active source app frame
  libMesh::Point mapPointToActiveSourceFrame(const Point & point_in_target_frame) const
  {
    return getActiveFromTransform().mapBack(getActiveToTransform()(point_in_target_frame));
  }
  /// Return the local source problem, error if this rank does not host it.
  FEProblemBase & getActiveFromProblem() const;
  /// Return the local destination problem, error if this rank does not host it.
  FEProblemBase & getActiveToProblem() const;
  /// Casts problem to a FoamProblem with checks
  FoamProblem & foamProblem(FEProblemBase & problem) const;

private:
  // Borrowed local endpoints, refreshed by prepareApplications. An empty optional means absent on
  // this rank.
  std::optional<std::reference_wrapper<FEProblemBase>> _active_from_problem;
  std::optional<std::reference_wrapper<FEProblemBase>> _active_to_problem;
};
