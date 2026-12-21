[Mesh]
  type = GeneratedMesh
  dim = 3
[]

[Problem]
  solve = false
[]

[Executioner]
  type = Steady
[]

[UserObjects]
  [pipe]
    type = FoamBoxBinning
    origin = '0 0 0'
    normal = '2 0 0'
    length = 0.4
    width = 0.2
    height = 0.4
    nbins = 4
  []
[]
