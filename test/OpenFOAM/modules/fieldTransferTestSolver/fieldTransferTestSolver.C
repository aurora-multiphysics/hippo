#include "fieldTransferTestSolver.H"
#include "addToRunTimeSelectionTable.H"

namespace Foam
{
namespace solvers
{
defineTypeNameAndDebug(fieldTransferTestSolver, 0);
addToRunTimeSelectionTable(solver, fieldTransferTestSolver, fvMesh);

fieldTransferTestSolver::fieldTransferTestSolver(fvMesh & mesh)
  : baseTestSolver(mesh),
    _transfer_field(
        IOobject(
            "transferField", mesh.time().name(), mesh, IOobject::MUST_READ, IOobject::AUTO_WRITE),
        mesh),
    _transfer_vector(IOobject("transferVector",
                              mesh.time().name(),
                              mesh,
                              IOobject::READ_IF_PRESENT,
                              IOobject::AUTO_WRITE),
                     mesh,
                     dimensionedVector("zero", dimVelocity, vector::zero))
{
  read();
}
}
}
