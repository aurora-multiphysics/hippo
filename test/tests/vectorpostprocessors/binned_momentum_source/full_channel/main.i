[Mesh]
  [channel]
    type = PolyLineMeshGenerator
    points = '0                  0.1 0.05
              0.3333333333333333 0.1 0.05
              0.6666666666666667 0.1 0.05
              1                  0.1 0.05'
  []
[]

[Problem]
  solve = false
[]

[Executioner]
  type = Transient
  num_steps = 1
  dt = 1
[]

[MultiApps]
  [hippo]
    type = TransientMultiApp
    app_type = hippoApp
    input_files = fluid.i
    cli_args = 'Mesh/case=${case_dir};VectorPostprocessors/active=${quantity}'
    execute_on = 'INITIAL TIMESTEP_BEGIN'
  []
[]

[Transfers]
  # The centreline is off the top patch. Use the bins to determine coverage.
  [from_foam]
    type = MultiAppGeneralFieldUserObjectTransfer
    from_multi_app = hippo
    source_user_object = ${quantity}
    variable = ${field}
    use_bounding_boxes = false
    greedy_search = true
    from_app_must_contain_point = false
    error_on_miss = true
  []
[]

[VectorPostprocessors]
  [transferred]
    type = ElementValueSampler
    variable = ${field}
    sort_by = x
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]

[Outputs]
  [csv]
    type = CSV
    file_base = ${case_dir}/parent
    precision = 16
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]
