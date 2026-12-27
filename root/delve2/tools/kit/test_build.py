"""Compile actual builder scenes in scratch space, without replacing game data.
The sampler must remain traversable in both directions. A second scene probes
incomplete portals, omitted bad geometry and solid versus transparent shadows.
"""

from pathlib import Path
import runpy
import struct
import subprocess
import sys

from kit import Region, ADD, CLEAR, WATER, scatter
from kit.inspect_region import Review, UNITS
from kit.kinds import header

ROOT = Path(__file__).resolve().parents[2]


def compile_scene(work, r, extra=""):
    """Use the actual text grammar, checker report and serialized output."""
    source = work / (r.name + ".txt")
    binary = work / (r.name + ".rgn")
    report = work / (r.name + ".nav")
    source.write_text(r.text() + extra)
    result = subprocess.run(
        [ROOT / "build/host/mkregion", source, binary, "-fast", "-check", report],
        check=True,
        text=True,
        stderr=subprocess.PIPE,
    )
    return Review(r, binary, report), result.stderr


def shadows(work, collision="", flags=0):
    """Return all static light words for a room with a thin suspended screen."""
    r = Region("shadow")
    r.box((-2, -2, 0), (2, 2, 4))
    r.block((-1, -1, 1.9), (1, 1, 2), "glass", collision=collision, flags=flags)
    r.lamp((0, 0, 3), (1, 1, 1))
    compile_scene(work, r)
    b = (work / "shadow.rgn").read_bytes()
    h = struct.unpack_from("<60i", b)
    return struct.unpack_from(f"<{h[12]}I", b, h[31])


def rising_panel(work):
    """Only an opted-in moving sheet keeps its stone and light below the floor."""
    r = Region("rising", ambient=(0, 0, 0))
    r.box((-3, -3, 1), (3, 3, 5))
    r.lamp((0, -1, 2), (1, 1, 1))
    with r.at((0, 0, 1)):
        for name, floor in (("clipped", None), ("rising", 0)):
            with r.piece(name, (0, 0, 1), moves=True, rise_from=floor):
                r.poly([(-1, 0, 2), (1, 0, 2), (1, 0, -1), (-1, 0, -1)], "wall")
    compile_scene(work, r)
    data = (work / "rising.rgn").read_bytes()
    h = struct.unpack_from("<42i", data)
    # Read actual face corners. Piece bounds always include the buried part.
    for i, bottom in enumerate((UNITS, 0)):
        first, count = struct.unpack_from("<ii", data, h[30] + i * 52)
        assert count == 1, "the compiler dropped or split a moving sheet"
        face = h[26] + first * 36
        corners, start = struct.unpack_from("<Bi", data, face + 3)
        ids = struct.unpack_from(f"<{corners}H", data, h[24] + start * 2)
        low = min(struct.unpack_from("<h", data, h[23] + v * 8 + 4)[0] for v in ids)
        assert low == bottom, f"sheet {i} ends at {low} units, expected {bottom}"
        if i:
            lux, w, height = struct.unpack_from("<i4xBB", data, face + 12)
            light = struct.unpack_from(f"<{w * height}I", data, h[31] + lux * 4)
            assert all(light), "buried rows of a rising sheet lost the floor light"


def face_order(work):
    """Order opaque panels from the requested local eye, preserving blend order."""
    r = Region("order")
    r.box((-3, -6, 0), (3, 6, 4))
    with r.at((0, -3, 0)), r.piece("layers", (0, 0, 1), near_first=(0, -1, 1)):
        for y, flags in ((4, WATER), (3, 0), (1, ADD), (0, 0)):
            r.poly([(-1, y, 2), (1, y, 2), (1, y, 1), (-1, y, 1)], "wall", flags)
    compile_scene(work, r)
    data = (work / "order.rgn").read_bytes()
    h = struct.unpack_from("<42i", data)
    first, count = struct.unpack_from("<ii", data, h[30])
    ys = [struct.unpack_from("<h", data, h[26] + j * 36 + 30)[0] for j in range(first, first + count)]
    assert ys == [-3 * UNITS, 0, UNITS, -2 * UNITS], f"wrong opaque or blended face order {ys}"


def exercise_regions(work):
    """Test transforms, full-circle reachability and both orientations of map."""
    assert (ROOT / "things.h").read_text() == header(), "regenerate the shared kind table"
    r = Region("sampler")
    runpy.run_path(str(ROOT / "tools/regions/sampler.py"))["build"](r)
    review, diag = compile_scene(work, r)
    assert not diag, diag
    review.check()
    assert len(review.zones) == 8, "a sampler portal stopped separating its rooms"
    assert not review.trapped, "a sampled drop has no return route"
    assert len(review.reached) == len(review.points) > 0, "unreachable sampler destination"
    assert set(review.tags) == set(range(8)), "a portal cannot be traversed"
    review.maps(work / "maps")
    for name in [*r.storeys, *r.sections]:
        assert (work / "maps" / (name + ".png")).is_file(), f"missing map {name}"
    subprocess.run([work / "verify", work / "sampler.txt", work / "sampler.rgn"], check=True)

    r.thing("start", (80, 50, 15), 0, 1)
    assert tuple(r.starts[0]) != (80, 50, 15), "return entry displaced the main spawn"

    r = Region("invalid")
    with r.at((0, 0, 0), 90):
        r.box((-3, -3, 0), (3, 3, 3))
        r.portal([(-1, 0, 0), (-1, 0, 2), (1, 0, 2), (1, 0, 0)], "short")
    review, diag = compile_scene(work, r, "solid add\nend\n")
    assert "omitted empty" in diag and "does not close" in diag, diag
    assert len(review.zones) == 1, "a partial portal divided an open room"

    points = scatter((0, 0), (4, 4), 10, 0.5, seed=17)
    for i, (x, y) in enumerate(points):
        for a, b in points[:i]:
            assert (x - a) ** 2 + (y - b) ** 2 >= 0.25, "scatter violated the requested clearance"

    glass = shadows(work, "glass")
    assert glass == shadows(work, flags=CLEAR), "cutouts blocked a lamp"
    assert sum(glass) > sum(shadows(work)), "transparent and opaque shadows should differ"


if __name__ == "__main__":
    exercise_regions(Path(sys.argv[1]).resolve())
    rising_panel(Path(sys.argv[1]).resolve())
    face_order(Path(sys.argv[1]).resolve())
