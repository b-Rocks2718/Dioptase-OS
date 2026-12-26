"""Rebuild the short input recordings for the GEODE 2 guest test.

Take the interesting few seconds of a tour, with any necessary placement
and equipment before tick zero. Only ordinary controls go into the runs.
Check the actions on the host and play back each file before replacing any.
"""

from pathlib import Path
import struct
import subprocess
import tempfile

GAME = Path(__file__).resolve().parents[1]
HOST = GAME / "build/host"
RECORDS = GAME.parents[1] / "tests/geode2_guest.dir/records"
TICKS = 60  # game.h


def excerpt(world, first, last):
    """Keep both endpoints so a changed tour cannot silently lose its assertion."""
    path = GAME / "tools/tours" / (world + ".txt")
    lines = path.read_text().splitlines()
    try:
        begin = lines.index(first) if first else 0
        end = lines.index(last, begin)
    except ValueError as error:
        raise SystemExit(f"{path}: cannot find recording boundary, {error}") from error
    return "\n".join(lines[begin:end + 1]) + "\n"


def scripts():
    """Use nearby starts where the full journey would dominate the machine test."""
    # Grow a root beside the path, let a dimling drain the cap, then strike it.
    yield "underwood", """give seed 1
place 85.5 31 129.5 180
at 84.5 29.98 128.5
tap p
face 180 0
hold - 2.6
expect block 84 32 128 149
hold w 1.4
hold - 3
expect block 78 31 128 179
expect heard 44
hold l .28
hold - .3
expect heard 45
"""
    yield "works", ("set pick 2\nplace 114.5 30 207.5 270\n" +
                    excerpt("works", "at 116.5 31.5 205.5", "expect sun 1"))
    yield "ember", ("""give ember 1
place 105.5 51 113.5 270
at 106.5 50.98 114.5
tap p
expect block 106 51 114 158
""" + excerpt("ember", "go 105 111.5 3", "expect near 105 64 107 4"))
    yield "hush", excerpt("hush", None, "expect lamp 1") + "expect heard 61\n"
    # Drop onto the whale at its initial position and check the ride has
    # carried us west even though we never pressed a movement key.
    yield "drift", """place 122.5 73 195.5 180
hold - 2
expect whale
expect ground
expect near 120 66 195.5 1
"""
    yield "still_sea", ("set pick 2\ngive spring 1\nplace 85.5 59 121.5 270\n" +
                        excerpt("still_sea", "at 86.5 57.99 120.5", "expect block 86 58 120 152") +
                        "hold - 2\nexpect block 85 58 120 1\n")


def record(directory, world, script):
    """Require the end marker since play ends a recording at the first test edit."""
    path = directory / (world + ".rep")
    play = [HOST / "play", "-save", directory, "-pics", directory]
    result = subprocess.run(play + ["-world", world, "-record", path, "-"], cwd=GAME,
                            input=script + "ready\n", text=True, stdout=subprocess.PIPE)
    if result.returncode or "ready" not in result.stdout.splitlines():
        reason = f"player exited with {result.returncode}" if result.returncode else "recording ended before ready"
        raise SystemExit(f"{world}: {reason}, expected the whole clip to pass\n"
                         f"{script}\n{result.stdout}")
    result = subprocess.run(play + ["-replay", path], cwd=GAME, text=True, stdout=subprocess.PIPE)
    if result.returncode:
        raise SystemExit(f"{world}: host playback failed, exit {result.returncode}\n{result.stdout}")
    data = path.read_bytes()
    ticks, = struct.unpack_from("<I", data, 4)  # REP2 header, replay.h
    print(f"{world}: {ticks} ticks ({ticks / TICKS:.2f} s), {len(data)} bytes")
    return path


def main():
    """Stage the complete set beside the host executable with private saves."""
    subprocess.run(["make", "build/host/play"], cwd=GAME, check=True)
    with tempfile.TemporaryDirectory(dir=HOST) as directory:
        paths = [record(Path(directory), world, script) for world, script in scripts()]
        RECORDS.mkdir(parents=True, exist_ok=True)
        for path in paths:
            path.replace(RECORDS / path.name)


if __name__ == "__main__":
    main()
