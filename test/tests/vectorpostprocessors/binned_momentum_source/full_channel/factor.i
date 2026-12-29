case_dir = cases/factor
quantity = darcy
field = friction_factor_cfd

!include main.i

[AuxVariables]
  [friction_factor_cfd]
    family = MONOMIAL
    order = CONSTANT
  []
[]
