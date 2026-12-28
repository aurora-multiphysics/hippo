!include momentum.i

[VectorPostprocessors]
  [darcy]
    type = FoamBinnedDarcyFrictionFactor
    binning = 'tail head'
    # Wide parallel plates with a gap of 0.2 m.
    hydraulic_diameter = 0.4
    execute_on = INITIAL
  []
  [sample_factor]
    type = SpatialUserObjectVectorPostprocessor
    userobject = darcy
    points = '${sample_points}'
    execute_on = INITIAL
  []
[]
