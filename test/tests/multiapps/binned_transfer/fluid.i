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
  [head]
    type = FoamBoxBinning
    origin = '0 0.1 0.1'
    normal = '1 0 0'
    length = 0.2
    width = 0.2
    height = 0.2
    nbins = 1
  []
  [tail]
    type = FoamBoxBinning
    origin = '1 0.1 0.1'
    normal = '-1 0 0'
    length = 0.8
    width = 0.2
    height = 0.2
    nbins = 2
  []
[]

[VectorPostprocessors]
  [velocity_sections]
    type = FoamBinnedAverageValue
    binning = 'tail head'
    foam_variable = U
    component = normal
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [temperature_sections]
    type = FoamBinnedAverageValue
    binning = 'tail head'
    foam_variable = T
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]
