#!/usr/bin/env python3
"""Record the complete guest tours and verify the batch before replacing any file.

Run tools/record.py after a change to play, maps or tours. Compare existing files
with make host-replay. From the OS directory, make delve2_guest.test runs the
shorter selection and make delve2_guest.test DELVE2_ALL=1 checks all seven.
"""

from pathlib import Path
import struct
import subprocess
import tempfile

GAME = Path(__file__).resolve().parents[1]
HOST = GAME / "build/host"
RECORDS = GAME.parents[1] / "tests/delve2_guest.dir/records"
TOURS = ("home", "mine", "halls", "sea", "wood", "house", "small")


def record(directory, region):
    """Give each script fresh save slots and collect the actual controls of every beat."""
    work = directory / region
    work.mkdir()
    path = directory / (region + ".rep")
    start = ["-new"] if region == "home" else ["-region", region]
    script = GAME / "tools/tours" / (region + ".txt")
    subprocess.run([HOST / "play", "-save", work, "-pics", work, *start, "-record", path,
                    script], check=True, cwd=GAME)
    size = path.stat().st_size
    if size >= 100000:
        raise SystemExit(f"{region} recording is {size} bytes, expected less than 100 KB")
    beats, = struct.unpack_from("<I", path.read_bytes(), 4)
    print(f"{region} recorded {beats} beats in {size} bytes", flush=True)
    return path


def main():
    """Replay in guest order so state left by an earlier tour is also tested."""
    subprocess.run(["make", "build/host/play"], cwd=GAME, check=True)
    with tempfile.TemporaryDirectory(dir=HOST) as directory:
        paths = [record(Path(directory), region) for region in TOURS]
        subprocess.run([HOST / "play", "-replay", *paths], check=True, cwd=GAME)
        RECORDS.mkdir(parents=True, exist_ok=True)
        for path in paths:
            path.replace(RECORDS / path.name)


if __name__ == "__main__":
    main()
