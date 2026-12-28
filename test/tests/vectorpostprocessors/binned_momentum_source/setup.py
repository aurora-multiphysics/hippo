"""Build the forward channel and copy it for the solver compatibility tests."""

from pathlib import Path
import shutil
from string import Template
import subprocess

import numpy as np

ROOT = Path(__file__).resolve().parent
FOAM = ROOT / "foam"
LENGTH, HEIGHT, WIDTH = 1.0, 0.2, 0.1
NX, NY = 4, 16


def generate_case():
    case = ROOT / "forward"
    if case.exists():
        shutil.rmtree(case)
    shutil.copytree(FOAM, case, ignore=shutil.ignore_patterns("*.in"))

    def render(path, **values):
        template = Template((FOAM / (path + ".in")).read_text())
        (case / path).write_text(template.substitute(values))

    render("system/blockMeshDict", length=LENGTH, height=HEIGHT, width=WIDTH, nx=NX, ny=NY)
    render("constant/physicalProperties", mu=0.01, rho=2.0)

    # blockMesh numbers this single hex block with x varying fastest.
    y = (np.arange(NY) + 0.5) * HEIGHT / NY
    # Fully developed channel flow with a bulk velocity of 1 m/s.
    velocity = np.repeat(6 * y * (HEIGHT - y) / HEIGHT**2, NX)
    render(
        "0/U",
        count=velocity.size,
        velocity="\n".join(f"    ({u:.17g} 0 0)" for u in velocity),
        wall="type noSlip;",
    )
    subprocess.run(["blockMesh"], cwd=case, check=True)
    return case


def set_entry(case, path, key, value):
    # Preserve the Sutherland coefficient beyond foamDictionary's default six digits.
    subprocess.run(
        ["foamDictionary", path, "-entry", key, "-set", value, "-writePrecision", "17"],
        cwd=case,
        check=True,
    )


if __name__ == "__main__":
    forward = generate_case()

    # Give each solver its own copy of the same fields and output directory.
    for name, solver in (
        ("isothermal", "isothermalFluid"),
        ("derived", "postprocessorTest"),
        ("unsupported", "baseTest"),
    ):
        case = ROOT / name
        if case.exists():
            shutil.rmtree(case)
        shutil.copytree(forward, case)
        set_entry(case, "system/controlDict", "solver", solver)

    # Different material laws give the same rho = 2 and mu = 0.01 at T = 300 K.
    for key, value in (
        ("thermoType/equationOfState", "Boussinesq"),
        ("thermoType/transport", "sutherland"),
        ("mixture/equationOfState", "{ rho0 2.5; T0 200; beta 0.002; }"),
        ("mixture/transport", f"{{ As {0.02 / np.sqrt(300):.17g}; Ts 300; }}"),
    ):
        set_entry(ROOT / "isothermal", "constant/physicalProperties", key, value)
