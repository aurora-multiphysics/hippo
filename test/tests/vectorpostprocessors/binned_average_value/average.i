# Bin centres in physical order (head 0, tail 1, tail 0).
sample_points = '0.1 0.1 0.1
                 0.4 0.1 0.1
                 0.8 0.1 0.1'

[Mesh]
  type = FoamMesh
  case = foam
  foam_patch = top
[]

[Variables]
  [dummy]
    family = MONOMIAL
    order = CONSTANT
    initial_condition = 999
  []
[]

[Problem]
  type = FoamProblem
[]

[Executioner]
  type = Transient
  end_time = 0.02
  [TimeSteppers]
    [foam]
      type = FoamTimeStepper
    []
  []
[]

[UserObjects]
  [whole]
    type = FoamBoxBinning
    origin = '0 0.1 0.1'
    normal = '1 0 0'
    length = 1
    width = 0.2
    height = 0.2
    nbins = 1
  []
  [head]
    type = FoamBoxBinning
    origin = '0 0.1 0.1'
    normal = '1 0 0'
    length = 0.2
    width = 0.2
    height = 0.2
    nbins = 1
  []
  # Bin 1 spans the MPI split at x = 0.4. Bin 0 lies entirely on rank 1.
  [tail]
    type = FoamBoxBinning
    origin = '1 0.1 0.1'
    normal = '-1 0 0'
    length = 0.8
    width = 0.2
    height = 0.2
    nbins = 2
  []
  # Enclose all eight centres while projecting onto the diagonal.
  [diagonal]
    type = FoamBoxBinning
    origin = '0 0.1 0.1'
    normal = '1 1 0'
    length = 1
    width = 2
    height = 0.2
    nbins = 1
  []
[]

[VectorPostprocessors]
  [temperature]
    type = FoamBinnedAverageValue
    binning = whole
    foam_variable = T
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [temperature_sections]
    type = FoamBinnedAverageValue
    binning = 'tail head'
    foam_variable = T
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [velocity_x]
    type = FoamBinnedAverageValue
    binning = whole
    foam_variable = U
    component = x
  []
  [velocity_y]
    type = FoamBinnedAverageValue
    binning = whole
    foam_variable = U
    component = y
  []
  # The whole-channel z average is zero. Each section has a nonzero average.
  [velocity_z]
    type = FoamBinnedAverageValue
    binning = 'tail head'
    foam_variable = U
    component = z
  []
  [speed]
    type = FoamBinnedAverageValue
    binning = whole
    foam_variable = U
    component = magnitude
  []
  [speed_default]
    type = FoamBinnedAverageValue
    binning = whole
    foam_variable = U
  []
  [velocity_normal]
    type = FoamBinnedAverageValue
    binning = whole
    foam_variable = U
    component = normal
  []
  [velocity_sections]
    type = FoamBinnedAverageValue
    binning = 'tail head'
    foam_variable = U
    component = normal
  []
  [velocity_diagonal]
    type = FoamBinnedAverageValue
    binning = diagonal
    foam_variable = U
    component = normal
  []
  [volume_sections]
    type = FoamBinnedVolume
    binning = 'tail head'
    execute_on = TIMESTEP_END
  []

  # Write each rank's samples separately, including bins with no cells on that rank.
  [sample_temperature]
    type = SpatialUserObjectVectorPostprocessor
    userobject = temperature_sections
    points = '${sample_points}'
    execute_on = 'INITIAL TIMESTEP_END'
    parallel_type = DISTRIBUTED
  []
  [sample_velocity]
    type = SpatialUserObjectVectorPostprocessor
    userobject = velocity_sections
    points = '${sample_points}'
    execute_on = TIMESTEP_END
    parallel_type = DISTRIBUTED
  []
  [sample_volume]
    type = SpatialUserObjectVectorPostprocessor
    userobject = volume_sections
    points = '${sample_points}'
    execute_on = TIMESTEP_END
    parallel_type = DISTRIBUTED
  []
[]

[Outputs]
  [csv]
    type = CSV
    file_base = average
  []
[]
