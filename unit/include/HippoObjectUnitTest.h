#pragma once

#include "MooseObjectUnitTest.h"

/// Fixture for Hippo objects that can run with a standard MOOSE FEProblem.
class HippoObjectUnitTest : public MooseObjectUnitTest
{
public:
  HippoObjectUnitTest() : MooseObjectUnitTest("hippoApp") {}

protected:
  /// The problem owns the object for the lifetime of the test.
  template <typename T>
  const T &
  addUserObject(const std::string & type, const std::string & name, InputParameters & params)
  {
    _fe_problem->addUserObject(type, name, params);
    return _fe_problem->getUserObject<T>(name);
  }
};
