sample_points = '0.25  0.1 0.05
                 0.625 0.1 0.05
                 0.875 0.1 0.05'

[Mesh]
  type = FoamMesh
  case = forward
  foam_patch = top
[]

[Problem]
  type = FoamProblem
  solve = false
[]

[Executioner]
  type = Transient
  num_steps = 1
  dt = 1
[]

[UserObjects]
  # Reverse the streamwise direction and include only the middle eight rows.
  [tail]
    type = FoamBoxBinning
    origin = '1 0.1 0.05'
    normal = '-1 0 0'
    length = 0.5
    width = 0.1
    height = 0.1
    nbins = 2
  []
  [head]
    type = FoamBoxBinning
    origin = '0 0.1 0.05'
    normal = '1 0 0'
    length = 0.5
    width = 0.2
    height = 0.1
    nbins = 1
  []
[]

[VectorPostprocessors]
  [momentum]
    type = FoamBinnedMomentumSource
    binning = 'tail head'
    execute_on = INITIAL
  []
  [sample_source]
    type = SpatialUserObjectVectorPostprocessor
    userobject = momentum
    points = '${sample_points}'
    execute_on = INITIAL
  []
[]

[Outputs]
  [csv]
    type = CSV
    file_base = forward/channel
    precision = 16
    execute_on = INITIAL
  []
[]
