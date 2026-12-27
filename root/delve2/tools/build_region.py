"""Build tools/regions/NAME.py into data/NAME.rgn from any directory.

Each module exports build(r). The text intermediate is retained under
build/host for profiling or independent runs of the C++ compiler.
"""

import argparse
from pathlib import Path
import runpy
import subprocess

from kit import Region
from kit.kinds import header
from kit.inspect_region import Review

ROOT = Path(__file__).resolve().parents[1]


def main():
    """Rebuild a stale compiler, invoke the builder and publish on success."""
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("name")
    cli.add_argument("-map", type=Path)
    cli.add_argument("-fast", action="store_true")
    cli.add_argument("-threads", type=int, choices=range(1, 5), default=3)
    cli.add_argument(
        "-look",
        nargs=6,
        action="append",
        default=[],
        metavar=("X", "Y", "Z", "YAW", "PITCH", "OUT.ppm"),
    )
    args = cli.parse_args()
    if not args.name.isidentifier():
        cli.error("expected a region module name without extension")
    if (ROOT / "things.h").read_text() != header():
        cli.error("things.h and the kind table differ. Run python tools/kit/kinds.py")
    region = Region(args.name)
    script = ROOT / "tools" / "regions" / (args.name + ".py")
    runpy.run_path(str(script))["build"](region)
    work = ROOT / "build" / "host"
    work.mkdir(parents=True, exist_ok=True)
    compiler = work / "mkregion"
    sources = list((ROOT / "tools" / "mkregion").glob("*.h"))
    sources.extend([ROOT / "tools/mkregion/main.cpp", ROOT / "region_format.h", ROOT / "region.h"])
    if not compiler.exists() or any(s.stat().st_mtime > compiler.stat().st_mtime for s in sources):
        subprocess.run([ROOT / "tools/mkregion/build.sh"], check=True)
    text = work / (args.name + ".txt")
    text.write_text(region.text())
    output = work / (args.name + ".rgn")
    cmd = [compiler, text, output, "-threads", str(args.threads)]
    if args.fast:
        cmd.append("-fast")
    for view in args.look:
        cmd.extend(["-look", *view[:-1], Path(view[-1]).resolve()])
    report = work / (args.name + ".nav")
    cmd.extend(["-check", report])
    subprocess.run(cmd, check=True, cwd=ROOT)
    review = Review(region, output, report)
    review.check()
    if args.map:
        review.maps(args.map)
    (ROOT / "data").mkdir(exist_ok=True)
    output.replace(ROOT / "data" / output.name)


if __name__ == "__main__":
    main()
