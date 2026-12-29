sample_points = '0.1666666666666667 0.1 0.05
                 0.5                0.1 0.05
                 0.8333333333333333 0.1 0.05'

[Mesh]
  type = FoamMesh
  case = cases/forward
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
  [channel]
    type = FoamBoxBinning
    origin = '0 0.1 0.05'
    normal = '1 0 0'
    length = 1
    width = 0.2
    height = 0.1
    nbins = 3
  []
[]

[VectorPostprocessors]
  [momentum]
    type = FoamBinnedMomentumSource
    binning = channel
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [darcy]
    type = FoamBinnedDarcyFrictionFactor
    binning = channel
    hydraulic_diameter = 0.4
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [volume]
    type = FoamBinnedVolume
    binning = channel
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [sample_source]
    type = SpatialUserObjectVectorPostprocessor
    userobject = momentum
    points = '${sample_points}'
    parallel_type = DISTRIBUTED
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [sample_factor]
    type = SpatialUserObjectVectorPostprocessor
    userobject = darcy
    points = '${sample_points}'
    parallel_type = DISTRIBUTED
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]

[Outputs]
  [csv]
    type = CSV
    file_base = cases/forward/channel
    precision = 16
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]
