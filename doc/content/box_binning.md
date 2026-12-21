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
