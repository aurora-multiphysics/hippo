# Box binning

`FoamBoxBinning` divides an oriented rectangular box into equal lengths along a chosen
direction. It provides geometry for other objects to query. It can be used without
an OpenFOAM case and does not read fields or integrate cell values.

## Two consecutive pipe sections

For a straight circular pipe, place the origin on the centreline at the start of the
section and point the normal along the pipe. Set both transverse dimensions to the
pipe diameter. For other cross-sections, choose dimensions and an orientation that
enclose the intended fluid region. The box does not infer the pipe wall from the mesh.

This example divides a pipe of diameter 0.06 into two regions. Each region numbers
its own bins from zero.

```toml
[UserObjects]
  [pipe]
    type = FoamBoxBinning
    origin = '0 0 0'
    normal = '1 0 0'
    length = 0.4
    width = 0.06
    height = 0.06
    nbins = 4
  []
  [extension]
    type = FoamBoxBinning
    origin = '0.4 0 0'
    normal = '1 0 0'
    length = 0.2
    width = 0.06
    height = 0.06
    nbins = 1
  []
[]
```

```text
             pipe                         extension
    +-------+-------+-------+-------+---------------+
    |   0   |   1   |   2   |   3   |       0       |  normal (+x) ->
    +-------+-------+-------+-------+---------------+
   0.0     0.1     0.2     0.3     0.4             0.6
```

The point `(0.3, 0, 0)` belongs to bin 3 of `pipe`. The shared face at
`x = 0.4` belongs only to bin 0 of `extension`. The final face at `x = 0.6`
lies outside both regions.

## Geometry parameters

Use the mesh coordinate units for the origin and all distances.

| Parameter | Meaning |
| --- | --- |
| `origin` | Centre of the upstream face. |
| `normal` | Nonzero vector pointing towards increasing bin indices. Hippo normalises it. |
| `length` | Positive distance from the upstream to the downstream face. |
| `width` | Full positive span along the local width axis. |
| `height` | Full positive span along the local height axis. |
| `nbins` | Positive integer giving the number of equal axial subdivisions. |
| `up` | Optional reference vector whose projection onto the upstream face defines the height axis. |

## Orientation

The normal fixes the streamwise direction. The `up` vector sets the rotation about it.
By default Hippo uses global +z. If the absolute z component of the unit normal exceeds
0.99, Hippo uses global +y to avoid a nearly zero projection. An explicit `up` must be
nonzero. Hippo rejects parallel and nearly parallel vectors in either direction
when the sine of the angle between `up` and `normal` is less than `1e-8`.

For a unit normal $\hat{n}$ and reference vector $u$, the unit width direction is
$\hat{w} = (u \times \hat{n}) / |u \times \hat{n}|$.
The unit height direction is $\hat{h} = \hat{n} \times \hat{w}$.

```text
       Upstream face                    Side view
           height
              ^
      +-------|-------+          +-------+-------+-------+
      |       |       |          |       |       |       |
      |       o-------> width    o------------------------> normal
      |               |          |       |       |       |
      +---------------+          +-------+-------+-------+
           o = origin              <------ length ------>
```

For example, this rectangular box runs diagonally in the xy plane. Its height axis
is global +z and its width axis points along `(-1, 1, 0)`.

```toml
[UserObjects]
  [diagonal]
    type = FoamBoxBinning
    origin = '1 2 3'
    normal = '1 1 0'
    up = '0 0 1'
    length = 2
    width = 0.2
    height = 0.4
    nbins = 8
  []
[]
```

## Point lookup

For a point $p$ and origin $o$, the streamwise distance is
$s = (p-o) \cdot \hat{n}$. Each bin has length $\Delta s = L/N$ for
box length $L$ and bin count $N$. Bin $i$ spans $i\Delta s \leq s < (i+1)\Delta s$.
Its centre is $o + (i+1/2)\Delta s\hat{n}$.

Both transverse faces in each direction are included. To handle round-off,
Hippo allows an extra `1e-12` on each transverse side and adds `1e-12` to $s$
before finding the bin. Points just upstream of a division therefore fall in the
downstream bin. Choose bin lengths much larger than this absolute tolerance.

Other objects can query a `FoamBinningBase` through `numBins()`, `direction(point)`,
`binCenter(i)`, `binLength(i)` and `bin(point)`. The last method returns a
zero-based local index or `std::nullopt` outside the box. Both index-based
methods report an error if the index is at least `numBins()`.

## Checking fluid volumes before coupling

Use `FoamBinnedVolume` to check which OpenFOAM cells the boxes select. For the
two pipe sections above, add the following blocks to the `[UserObjects]` example.
Replace `foam` and `wall` with your case directory and an existing boundary patch.
Generate the OpenFOAM mesh first. With `solve = false`, Hippo still constructs
the solver specified in `controlDict`, so the case must contain its required
fields and dictionaries.

```toml
[Mesh]
  type = FoamMesh
  case = foam
  foam_patch = wall
[]

[Problem]
  type = FoamProblem
  solve = false
[]

[Executioner]
  type = Transient
  dt = 1
  num_steps = 1
[]

[VectorPostprocessors]
  [volume]
    type = FoamBinnedVolume
    binning = 'pipe extension'
    execute_on = INITIAL
  []
[]

[Outputs]
  [csv]
    type = CSV
    file_base = bins
    execute_on = INITIAL
  []
[]
```

The file `bins_volume_0000.csv` contains one row per bin. The first four rows
describe `pipe` and the last row describes `extension`.

| Column | Meaning |
| --- | --- |
| `region` | Zero-based position in the `binning` list. |
| `bin` | Zero-based bin index within that region, increasing along its normal. |
| `x`, `y`, `z` | Coordinates of the geometric bin centre on the box axis. |
| `volume` | Sum of OpenFOAM cell volumes assigned to the bin, in m³ for a mesh in metres. |

The diagnostic searches the entire OpenFOAM volume mesh. The `foam_patch`
selection defines the MOOSE surface mesh and does not restrict this search.
Each cell contributes its **entire volume** to the bin containing its centre.
For example, a cell centred at `x = 0.4` on the pipe axis contributes entirely
to `extension`, even if part of it lies in `pipe`. Hippo computes the assignments
and volumes once during setup. Use this diagnostic with a static mesh.

### Checking coverage

- If the boxes should cover the whole mesh, compare the sum of the `volume`
  column with the total volume from `checkMesh`. Hippo skips cells whose centres
  lie outside every box. A shortfall can indicate a gap or an undersized box.
- For a straight pipe with uniform cross-section, compare each volume with the
  flow area times the bin length. In this example the final bin is twice as long
  as the others. Expect some variation where bin faces cut through cells.
- Within one `FoamBinnedVolume`, each region may appear only once. If two regions
  contain the same cell centre, Hippo reports the point and both names. Geometric
  overlap that contains no cell centres passes this check.
- In parallel, decompose the case for the number of ranks used by Hippo. A bin
  can be empty on individual ranks. If its summed volume is zero across all ranks,
  Hippo reports the region name and local bin index. Check the box position and
  orientation, reduce `nbins`, or refine the mesh.

For a runnable example, see `test/tests/vectorpostprocessors/binned_volume/volume.i`.
Run `./run_tests --re vectorpostprocessors/binned_volume` from the repository root
to generate the channel mesh and check the serial and two-rank results.
