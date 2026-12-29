"""Prepare the full-height 64-row channel cases for serial and MPI verification."""

from pathlib import Path
import shutil
import sys

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parent))
from channel import generate_case, write_velocity

NY = 64


if __name__ == "__main__":
    cases = ROOT / "cases"
    if cases.exists():
        shutil.rmtree(cases)
    baseline = generate_case(cases / "forward", NY)
    for name, amplitude, wall_speed in (
        ("reverse", -1, 0),
        ("uniform", 0, 1),
        ("accelerating", -1, 2),
    ):
        case = shutil.copytree(baseline, cases / name)
        write_velocity(case, NY, amplitude, wall_speed)

    for name in ("source", "factor"):
        shutil.copytree(baseline, cases / name)

    parallel = shutil.copytree(baseline, cases / "parallel")
    shutil.copyfile(ROOT / "decomposeParDict", parallel / "system/decomposeParDict")
