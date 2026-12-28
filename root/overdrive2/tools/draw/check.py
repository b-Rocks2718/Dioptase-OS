"""Compare stored full-screen checksums with the two host paths and Dioptase.

Run from root/overdrive2 via make overdrive2_draw.test. The banded host
also leaves each picture next to the test executable for visual review.
"""

from pathlib import Path
import struct
import subprocess
import sys


FAILURES = ("1 road, 2 tables or Seven, 3 texture, 4 slowdown, 5 parked eye, "
            "6 recovery, 7 pin, 8 short edge, 9 rich screen, 10 empty group, 11 poor screen, "
            "12 long group, 13 vehicle lamp reserve, 14 grazing haze, "
            "15 distant poor mesh, 16 distant lamp, 17 moving eye, 18 hidden screen, "
            "19 grazing sphere, 20 outside right plane, 21 wide lens")

# Order follows check.c. The fixtures are the committed road, DTEX and
# Seven. Review the pictures before accepting any intentional art change.
EXPECTED = {
    "day": "a5696b34",
    "rain, mirror and noise": "e1080f1f",
    "rain and traffic at minimum effort": "e0c4d87d",
    # Flake count alone leaves the sky visible. Only the short ramp
    # replaces the dome, and its colour comes from the night hour.
    "heavy snow with visible sky": "04f19f0c",
    "night whiteout": "d79756a2",
    "lamp cone and dust": "d1a263ed",
    "wet salt and off-axis beam": "2e8e973b",
    "sun path on water": "32c17e35",
}
# The full emulator reads word addresses in its sparse RAM image. Mirror
# check.c's three 16 MiB slots with one page for each size header.
SLOTS = {0x02000000: "test.road", 0x03000000: "pictures.tex", 0x04000000: "seven.fig"}
PAGE = 4096


def host(directory, label, *args):
    """Reject missing pictures and name each changed view separately."""
    result = subprocess.run([directory / "check", *args], capture_output=True, text=True)
    if result.returncode:
        sys.exit(f"draw test {label} failed ({result.returncode}) ({FAILURES})\n"
                 f"{result.stdout}{result.stderr}")
    values = result.stdout.splitlines()
    if len(values) != len(EXPECTED):
        sys.exit(f"draw test {label} expected {len(EXPECTED)} checksums, saw {values}")
    for (view, expected), actual in zip(EXPECTED.items(), values):
        if actual != expected:
            sys.exit(f"draw test {label}, {view} expected {expected}, got {actual} in {directory}")


def machine(directory, emulator):
    """Load the same assets into bare RAM and verify the final r1 at halt."""
    image = directory / "run.hex"
    with image.open("w", encoding="ascii") as out:
        out.write((directory / "check.hex").read_text(encoding="ascii"))
        for address, name in SLOTS.items():
            asset = (Path("data") / name).read_bytes()
            if len(asset) % 4 or not 0 < len(asset) <= 0x1000000 - PAGE:
                sys.exit(f"draw test {name} does not fit the aligned fixture slot ({len(asset)} bytes)")
            out.write(f"\n@{address // 4:x}\n{len(asset):08x}\n@{(address + PAGE) // 4:x}\n")
            out.writelines(f"{word:08x}\n" for word, in struct.iter_unpack("<I", asset))
    total = 0
    for expected in EXPECTED.values():
        total = (total * 31 + int(expected, 16)) & 0x7fffffff
    result = subprocess.run([emulator, "--ram", image, "--cores", "1", "--max-cycles", "250000000"],
                            capture_output=True, text=True)
    if result.returncode or result.stdout.strip() != f"{total:08x}":
        sys.exit(f"draw test Dioptase expected {total:08x} at halt, saw {result.stdout!r} "
                 f"({FAILURES})\n{result.stderr}")
    print(f"OVERDRIVE 2 drawing passed for {len(EXPECTED)} views, direct, banded and Dioptase ({total:08x})")


if __name__ == "__main__":
    build = Path(sys.argv[1])
    host(build, "banded", "bands", build)
    host(build, "direct")
    machine(build, sys.argv[2])
