"""Prepare the 16-row channel, solver compatibility and diagnostic cases."""

from pathlib import Path
import shutil
import subprocess

import numpy as np

from channel import generate_case

ROOT = Path(__file__).resolve().parent


def copy_case(forward, name):
    case = ROOT / name
    if case.exists():
        shutil.rmtree(case)
    return shutil.copytree(forward, case)


def set_entry(case, path, key, value):
    # Preserve the Sutherland coefficient beyond foamDictionary's default six digits.
    subprocess.run(
        ["foamDictionary", path, "-entry", key, "-set", value, "-writePrecision", "17"],
        cwd=case,
        check=True,
    )


if __name__ == "__main__":
    forward = generate_case(ROOT / "forward", 16)

    # Give each solver its own copy of the same fields and output directory.
    for name, solver in (
        ("isothermal", "isothermalFluid"),
        ("derived", "postprocessorTest"),
        ("unsupported", "baseTest"),
    ):
        case = copy_case(forward, name)
        set_entry(case, "system/controlDict", "solver", solver)

    negative = copy_case(forward, "negative")
    set_entry(negative, "constant/physicalProperties", "mixture/equationOfState/rho", "-2")

    # Different material laws give the same rho = 2 and mu = 0.01 at T = 300 K.
    for key, value in (
        ("thermoType/equationOfState", "Boussinesq"),
        ("thermoType/transport", "sutherland"),
        ("mixture/equationOfState", "{ rho0 2.5; T0 200; beta 0.002; }"),
        ("mixture/transport", f"{{ As {0.02 / np.sqrt(300):.17g}; Ts 300; }}"),
    ):
        set_entry(ROOT / "isothermal", "constant/physicalProperties", key, value)
