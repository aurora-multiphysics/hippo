# Developer Guide

This page contains information to aid in development of Hippo.

## OpenFOAM field access

`FoamFieldAccessor<T>` in `include/base` borrows field storage and exposes
`internalField()` and `boundaryField(patch)` as `Foam::Field<T>&`. Internal and
boundary storage are independently optional; accessing unavailable storage reports
an error. Constructors accept an internal field alone, a boundary-value map with
optional internal storage, or a native `Foam::VolField<T>` exposing both its
internal values and non-processor boundary values. An empty accessor is also valid.
References are fixed at construction, while field values remain writable.

Partial accessors expose only the supplied patches and storage. A boundary
reference can expose native values, gradient arrays, or provider-owned buffers.
The accessor does not convert physical quantities: gradient storage still holds
gradients, and any heat-flux conversion belongs to the provider.

`FoamProblem::getFieldAccessor<T>(name)` resolves an accessor by the exposing
object's qualified name, such as `FoamVariables/T` or `FoamBCs/T`. Lookup uses
the exact registered key, short names are not resolved. `registerField(name, accessor)` takes ownership
of the accessor under the supplied qualified name. Duplicate qualified names
and mismatched field types report errors.

`registerVolFieldVariable<T>(variable, field)` creates a separate accessor under
`FoamVariables/variable`, borrowing the named OpenFOAM volume field. Multiple objects can wrap
the same volume field: their accessor reference maps are separate, but values
remain shared. Native field names are not automatically registered or reserved.
For example, `temperature` may wrap native `T` while a standalone object named
`T` exposes unrelated buffers; transfers select the registered object name.

The existing transfer parameter `foam_variable` accepts any registered object
qualified name, including storage supplied by a BC. BCs and future sources must explicitly
register the storage they expose. Registering an accessor does not automatically
expose existing BC storage.

`FoamScalarVariable` and `FoamVectorVariable` share the templated `FoamVariable<T>`
implementation. Supplying `foam_variable` wraps an existing OpenFOAM volume field;
otherwise `boundary` selects owned patch buffers and `volume = true` allocates
owned internal storage. Allocation parameters cannot be combined with `foam_variable`.
Owned storage uses `initial_condition` (zero by default).

`create_aux_variable` controls boundary-only scalar mirroring. It defaults to true
for wrapped scalar fields and false for owned fields and vectors. Vector mirroring
is rejected. Mirroring is restricted to exposed boundaries present in FoamMesh;
internal storage does not imply volumetric MOOSE mirroring.

Owned buffers register during construction; wrapped fields register during
`initialSetup()`, before INITIAL transfers. Derived variables can update values through the protected
`getFieldAccessor()` method, then call the base `syncVariable()` to mirror them. `FoamWallVariableBase` uses this path to store calculated wall quantities
in owned boundary buffers, then mirror them by default. Disabling mirroring still
updates those buffers during solution synchronization; accessor reads return the
most recently calculated values. Wall variables do not wrap existing fields or
allocate internal storage. OpenFOAM owns wrapped storage; the variable owns allocated buffers. Both
must keep referenced field objects stable for the accessor's lifetime.

## libMesh-to-OpenFOAM source evaluation

`MultiApplibMeshToFoamTransfer` supports parent-to-child transfers with exactly one
child instance in the selected `to_multi_app`. Other directions or instance counts
produce an error. The parent may contain other named MultiApps independently.
The destination must provide a `FoamProblem` and the configured field accessor
and patches. The child instance, its rank allocation, and its field accessor
must remain fixed after setup.

`libmesh_variable` names a single source field. Its MOOSE field type automatically
selects scalar or vector transfer, and the destination accessor must have that
same type. Native vector fields use libMesh vector shape functions for shape and
centroid evaluation, including the physical mappings for Nédélec and Raviart–Thomas
fields. Array variables are rejected. No separate type parameter or
list of scalar component variables is required.

Vector values use x/y/z component order, with absent lower-dimensional components
set to zero. Only sampling coordinates are transformed between app frames,
components must already be expressed in the destination basis. Vector transfers
can target vector `FoamVariable` accessors, vector FoamBC objects are not yet supported.

When `foam_boundaries` is omitted, transfers use all boundaries exposed by the
receiving accessor. An explicit list selects only those patches, and an explicitly
empty list transfers no boundary values. A partial accessor therefore defaults to
its selected patches; a full volume-field accessor excludes processor patches. Default patch names are combined across destination ranks so
all parent ranks participate in the same sequence of collective evaluations.

`volume` defaults to `false`. Setting it to `true` transfers values evaluated at
OpenFOAM cell centres into the receiving accessor's internal field. This field
must exist and have one entry per local cell. Missing storage and size mismatches
are reported collectively, including on parent ranks without a child.

For volume-only transfers, use:

```text
volume = true
foam_boundaries = ''
```

For combined transfers, set `volume = true` and omit `foam_boundaries` to select
all exposed physical boundaries, or provide an explicit boundary list. Volume is
evaluated first, followed by the common boundary order. No boundary-condition
correction is performed after writing. An empty boundary selection with
`volume = false` remains a valid no-op.

Cell and face centres are mapped into the source coordinate frame and grouped by
source rank at setup. The transfer keeps the point list and the indices assigned
to each source rank. Each execution uses those indices to assemble requests and
reads the current source values. Geometry, topology, ownership, and receiving
storage must remain fixed. Shape evaluation requires source elements covering the
target cell centres. A boundary-only source mesh generally cannot provide volume values.
Nearest-location evaluation retains its existing extrapolation behavior. MOOSE
auxiliary mirroring remains boundary-only.

`MultiApplibMeshToFoamTransfer` uses `evaluation_method = shape_function` by default.
Shape evaluation gathers a bounding box from each source rank at setup and sends
each query to all ranks whose boxes contain it. The boxes use all geometry nodes
of the eligible owned elements and include absolute padding for libMesh point
containment. A rank with eligible infinite elements or non-Lagrange maps receives
every query.

Shape evaluation warns when routing uses node boxes for higher-order geometry.
Curved elements can extend beyond the box between nodes. If the box omits a rank,
other ranks may still contribute a value and the transfer can succeed with an
incomplete result. `bbox_factor` adds margin by multiplying the padded box widths.
It defaults to `1 + libMesh::TOLERANCE` and must be at least 1.

To transfer the globally nearest source sample instead, set:

```text
evaluation_method = nearest_location
source_type = centroids
```

`source_type` defaults to `variable_default` for nearest-location evaluation and
cannot be explicitly set for shape-function evaluation. Choose `nodes` for first- or second-order Lagrange nodal
samples (`LAGRANGE` or `LAGRANGE_VEC`), or `centroids` for samples at element vertex averages. All centroid samples use element-local FE evaluation at the vertex average,
including constant fields and p-refined elements. Node sampling rejects p-refined
source meshes; choose `source_type = centroids` for those meshes.
The default `source_type = variable_default` uses nodes for nodal variables and
vertex averages for elemental variables, following MOOSE's variable-based selection. Node sampling, whether explicit or selected by
`variable_default`, rejects discontinuous fields and unsupported nodal FE types.

Nearest-location evaluation averages the globally nearest `num_nearest_points` samples
(default 1), with equal weight regardless of distance. If fewer samples exist globally,
all available samples are averaged. Exact distance ties are resolved by global entity ID.
With stable geometry, field values, and entity IDs, selection and summation order are
independent of source rank ownership. Each rank sends at most N owned samples; ghost
copies do not contribute.

Nearest-location evaluation builds an unscaled box from the owned samples on each rank.
A rank with at least `num_nearest_points` samples gives an upper bound on the
distance to the last selected sample. The evaluator skips empty ranks and ranks
whose boxes are strictly farther away than the smallest such bound. When no
single rank has enough samples to establish a bound, every populated rank is
queried.

This retains MOOSE's fixed-count averaging concept but deliberately differs from its
per-rank averaging and lowest-rank tie-break. MOOSE's optional `search_value_conflicts`
diagnostics are not implemented here. Targets outside the source mesh receive a
nearest-location value; no eligible sample produces an error.

`LibMeshVariableAccessor<T>` borrows the source system and reconstructs scalar or
vector values. `LibMeshTransferEvaluator<T>` provides the transfer-facing interface
and selects the mesh used for source searches. `LibMeshCollectiveEvaluator<T, Evaluation>`
owns the accessor, exchanges the concrete response type through MPI, and writes
finalized values into a supplied `Foam::Field<T>`.

Each shape response carries the local element sum and count for one query point.
The shape evaluator merges sums and counts across ranks and divides once by the
total count. Each nearest response carries a sample value, squared distance, and
entity ID. The nearest evaluator retains the globally closest samples, breaks
distance ties by entity ID, and averages the retained values. Each response type
has its own TIMPI datatype so MPI sends only the fields used by that evaluator.

`LibMeshToFoamTransfer<T>` owns the evaluator and the destination-side operation.
Its collective setup resolves the borrowed accessor, validates storage, and caches
cell and face centres mapped into the source frame. It retains the common boundary
evaluation order and executes directly into internal and boundary fields, using
empty fields on ranks without local destinations. Coordinate transforms are used
during setup only, their references are not retained.

`MultiAppFoamTransfer` prepares the single parent/child application pairing and
provides local endpoint availability and transforms. `MultiApplibMeshToFoamTransfer`
provides the MOOSE parameters, selects scalar or vector types from the source
variable, constructs the evaluator and typed transfer, and invokes setup and
execution through a non-templated interface. It currently supports only
parent-to-child transfers.

The evaluator builds its source KD-tree once and reads the current solution only
for the selected local samples in each query. These
reads are local; the source solution must already be synchronized before transfer
evaluation. Source geometry, topology, ownership, variable support,
destination geometry, and app transforms must remain fixed. Displaced sample
positions are supported when fixed; moving-mesh cache invalidation is not implemented.

## Evaluator unit tests

The evaluator tests construct real libMesh meshes and equation systems; no OpenFOAM
case or MOOSE input file is needed. Both evaluators accept typed source
readers and expose direct libMesh constructors for these fixtures. Source readers
handle variable lookup, while evaluators retain displaced-mesh selection. Test
buffers are passed directly to evaluation calls.

After building the unit executable, run from the repository root:

```bash
./unit/run_tests --gtest_filter='LibMeshEvaluatorTest.*'
mpiexec -n 2 ./unit/run_tests --gtest_filter='LibMeshEvaluatorMPITest.*'
```

`METHOD` selects the executable variant and defaults to `opt`. The runner forwards
GoogleTest arguments; with no arguments it runs all tests. MPI evaluator tests skip
unless there are exactly two ranks. Serial fixtures use a self communicator, so
they remain independent when the complete executable runs under MPI.

Coverage includes an interior sampling line crossing element and partition
interfaces, discontinuous averages, source-block restrictions, nearest-location
ties, solution updates, fixed displaced geometry, and collective error handling.
MPI fixtures explicitly assign ownership and repeat cases with swapped ownership.
Tests can include `MPITestFlags.h` and put a run restriction first in the test body:

- `REQUIRE_MPI()` skips single-rank runs.
- `REQUIRE_MPI_RANKS(2)` requires exactly two ranks (used by the MPI evaluator cases).
- `SKIP_WITH_MPI()` skips runs with more than one rank.
- No flag runs in either mode.

These checks use the world communicator, regardless of the communicator used by
an individual fixture. They report GoogleTest skips and must precede collective
work. Flags do not launch MPI; use `mpiexec` to select the number of processes.

Builds and test runs are intentionally left to the developer for this change.

## Documentation

The project uses the MOOSE docs system to generate its HTML documentation.
The HTML artifacts are generated and deployed within Hippo's CI.
The CI pipeline is run on any pull request
and also on a push to `main` (i.e., a merged pull request).
The documentation pages are always built,
however they are only deployed on a push to `main`.

## Apptainer

The [Apptainer](https://apptainer.org/docs/user/main/) containers are used to test Hippo within the CI pipeline.
There are two containers
- **Development container:** this contains all of Hippo's dependencies but not Hippo itself.
The definition file can be found [here](https://github.com/aurora-multiphysics/hippo/apptainer/hippo-dev.def).
- **Release container:** used to build and test Hippo within the CI environment.
The definition file can be found [here](https://github.com/aurora-multiphysics/hippo/apptainer/hippo-release.def).

The development container is created on
[workflow dispatch](https://github.com/aurora-multiphysics/hippo/actions/workflows/deploy-apptainer-dev.yaml)
and stored under
[UKAEA's Quay.io organisation](https://quay.io/repository/ukaea/hippo)
with name `hippo:dev-` followed by the first 10 characters of the Git revision that created it.
Once the image has been built and pushed to Quay.io,
a developer should open a PR that updates `.github/workflows/ci.yml`
A [robot account](https://docs.quay.io/glossary/robot-accounts.html)
has been set up with write permissions for the Hippo repository.
This robot account is used to authenticate between Quay and GitHub.
Contact UKAEA's Quay.io admins (or the RSE team) for support with this account.
