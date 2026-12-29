sample_points = '0.1666666666666667 0.1 0.05
                 0.5                0.1 0.05
                 0.8333333333333333 0.1 0.05'

!include fluid.i

[VectorPostprocessors]
  # Only the two-rank test needs direct samples of locally owned and remote bins.
  active = 'momentum darcy volume'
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
