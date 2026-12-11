[Mesh]
  type = FoamMesh
  case = child_case
  foam_patch = 'left right'
[]

[Problem]
  type = FoamProblem
  solve = true
[]

[Variables]
  [dummy]
    family = MONOMIAL
    order = CONSTANT
  []
[]

[Executioner]
  type = Transient
  dt = 1
  end_time = 3
[]

[FoamVariables]
  # Scalar destination for the incompatible-field-type error case.
  [boundary_only]
    type = FoamScalarVariable
    boundary = 'left right'
  []
  [received]
    type = FoamVectorVariable
    foam_variable = transferVector
    create_aux_variable = false
  []
[]
