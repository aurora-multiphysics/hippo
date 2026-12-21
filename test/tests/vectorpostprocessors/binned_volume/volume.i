[Mesh]
  type = FoamMesh
  case = foam
  foam_patch = top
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

[UserObjects]
  # Each 0.2 m bin contains 0.2^3 = 0.008 m^3 of fluid, even with an oversized box.
  # The first three bins each contain two cells and the last two each contain one.
  [channel]
    type = FoamBoxBinning
    origin = '0 0.1 0.1'
    normal = '1 0 0'
    length = 1
    width = 0.4
    height = 0.4
    nbins = 5
  []
  [whole]
    type = FoamBoxBinning
    origin = '0 0.1 0.1'
    normal = '1 0 0'
    length = 1
    width = 0.2
    height = 0.2
    nbins = 1
  []
  # The cell centred at x = 0.25 belongs to tail, even though it straddles the interface.
  [head]
    type = FoamBoxBinning
    origin = '0 0.1 0.1'
    normal = '1 0 0'
    length = 0.25
    width = 0.2
    height = 0.2
    nbins = 1
  []
  [tail]
    type = FoamBoxBinning
    origin = '0.25 0.1 0.1'
    normal = '1 0 0'
    length = 0.75
    width = 0.2
    height = 0.2
    nbins = 3
  []
  # Reversing the tail excludes the centre at x = 0.25 (now the downstream face).
  [backwards]
    type = FoamBoxBinning
    origin = '1 0.1 0.1'
    normal = '-1 0 0'
    length = 0.75
    width = 0.2
    height = 0.2
    nbins = 3
  []
[]

[VectorPostprocessors]
  [volume]
    type = FoamBinnedVolume
    binning = channel
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [total]
    type = FoamBinnedVolume
    binning = whole
  []
  # Input order puts tail first. Its first bin spans the MPI split at x = 0.4
  # and contains the cells centred at x = 0.25, 0.35 and 0.45.
  [sections]
    type = FoamBinnedVolume
    binning = 'tail head'
  []
  [reverse]
    type = FoamBinnedVolume
    binning = backwards
  []
[]

[Outputs]
  [csv]
    type = CSV
    file_base = bins
  []
[]
