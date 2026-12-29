"""Generate prescribed OpenFOAM channels from the shared foam templates."""

from pathlib import Path
import shutil
from string import Template
import subprocess

import numpy as np

FOAM = Path(__file__).resolve().parent / "foam"
LENGTH, HEIGHT, WIDTH = 1.0, 0.2, 0.1
NX = 4


def write_file_with_substitution(case, path, **values):
    template = Template((FOAM / (path + ".in")).read_text())
    (case / path).write_text(template.substitute(values))


def write_velocity(case, ny, amplitude=1, wall_speed=0):
    # blockMesh numbers this single hex block with x varying fastest.
    y = (np.arange(ny) + 0.5) * HEIGHT / ny
    velocity = np.repeat(wall_speed + amplitude * 6 * y * (HEIGHT - y) / HEIGHT**2, NX)
    write_file_with_substitution(
        case,
        "0/U",
        count=velocity.size,
        velocity="\n".join(f"    ({u:.17g} 0 0)" for u in velocity),
        wall=f"type fixedValue; value uniform ({wall_speed} 0 0);" if wall_speed else "type noSlip;",
    )


def generate_case(case, ny):
    if case.exists():
        shutil.rmtree(case)
    shutil.copytree(FOAM, case, ignore=shutil.ignore_patterns("*.in"))
    write_file_with_substitution(
        case, "system/blockMeshDict", length=LENGTH, height=HEIGHT, width=WIDTH, nx=NX, ny=ny
    )
    write_file_with_substitution(case, "constant/physicalProperties", mu=0.01, rho=2.0)
    write_velocity(case, ny)
    subprocess.run(["blockMesh"], cwd=case, check=True)
    return case
