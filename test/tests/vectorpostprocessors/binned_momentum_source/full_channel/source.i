case_dir = cases/source
quantity = momentum
field = momentum_source_cfd

!include main.i

[AuxVariables]
  [momentum_source_cfd]
    family = MONOMIAL
    order = CONSTANT
  []
[]
