[Mesh]
  [channel]
    type = PolyLineMeshGenerator
    points = '0.0 0.1 0.1
              0.2 0.1 0.1
              0.6 0.1 0.1
              1.0 0.1 0.1'
  []
[]

[Problem]
  solve = false
[]

[AuxVariables]
  [velocity_cfd]
    family = MONOMIAL
    order = CONSTANT
  []
  [temperature_cfd]
    family = MONOMIAL
    order = CONSTANT
  []
[]

[Executioner]
  type = Transient
  dt = 0.01
  end_time = 0.02
[]

[MultiApps]
  [hippo]
    type = TransientMultiApp
    app_type = hippoApp
    input_files = fluid.i
    execute_on = 'INITIAL TIMESTEP_BEGIN'
  []
[]

[Transfers]
  # FoamMesh represents the top patch at z = 0.2. The centreline at z = 0.1
  # lies outside that surface, so let the bins determine coverage.
  [velocity_from_foam]
    type = MultiAppGeneralFieldUserObjectTransfer
    from_multi_app = hippo
    source_user_object = velocity_sections
    variable = velocity_cfd
    use_bounding_boxes = false
    greedy_search = true
    from_app_must_contain_point = false
    error_on_miss = true
  []
  [temperature_from_foam]
    type = MultiAppGeneralFieldUserObjectTransfer
    from_multi_app = hippo
    source_user_object = temperature_sections
    variable = temperature_cfd
    use_bounding_boxes = false
    greedy_search = true
    from_app_must_contain_point = false
    error_on_miss = true
  []
[]

[VectorPostprocessors]
  [transferred]
    type = ElementValueSampler
    variable = 'velocity_cfd temperature_cfd'
    sort_by = x
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]

[Outputs]
  [csv]
    type = CSV
    file_base = main
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]
