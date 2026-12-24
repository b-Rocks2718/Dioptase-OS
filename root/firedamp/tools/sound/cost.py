"""Summarize a run of tools/sound/cost.sh: what the guest measured itself, and
from the emulator's profile what core 0 and the process of the sound did.

Usage: cost.py run.txt profile.txt

Core 0 is taken to run 100 million ticks a second (a jiffy is 33,333 ticks of
the PIT, and there are 3,000 jiffies to a second), one instruction a tick."""
import re
import sys

TICKS_PER_SECOND = 99_999_000


def guest_lines(path):
    """The guest's own lines about the sound."""
    with open(path, errors="replace") as f:
        return [line.rstrip() for line in f if "firedamp sound" in line]


def core_ticks(report):
    """Core 0's row of the per-core table: ticks, asleep, instructions,
    kernel, user."""
    m = re.search(r"^\s+0\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s*$", report, re.M)
    if not m:
        raise SystemExit("cost.py: no row for core 0 in the profile's per-core table")
    return [int(x) for x in m.groups()]


def user_tables(report):
    """The per-process tables of user functions: {pid: (total, [(count, name)])}."""
    tables = {}
    part = report.split("User-mode functions", 1)
    if len(part) < 2:
        raise SystemExit("cost.py: the profile has no user functions: was --user-symbols given?")
    for block in re.split(r"\n(?=pid 0x)", part[1]):
        head = re.match(r"pid (0x[0-9a-f]+) \((\d+) user instructions\)", block)
        if not head:
            continue
        rows = re.findall(r"^\s+[\d.]+%\s+(\d+)\s+(\S+)\s*$", block, re.M)
        tables[head.group(1)] = (int(head.group(2)), [(int(c), n) for c, n in rows])
    return tables


def main():
    """Print the guest's own lines, then core 0's work in the profile's window
    and the process of the sound's busiest functions."""
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    for line in guest_lines(sys.argv[1]):
        print("guest: " + line)
    report = open(sys.argv[2]).read()
    opened = re.search(r"Window: .*\(opened (\d+) time", report)
    ticks, asleep, instructions, kernel, user = core_ticks(report)
    seconds = ticks / TICKS_PER_SECOND
    print("profile window: %.2f s of core 0 (opened %s times)" % (seconds, opened.group(1) if opened else "?"))
    print("core 0: asleep %.1f%%, kernel %.2f M/s, user %.2f M/s" % (
        100.0 * asleep / ticks, kernel / seconds / 1e6, user / seconds / 1e6))
    tables = user_tables(report)
    # The process of the sound is the one that ran the synthesizer; a table
    # lists only the busiest functions, so any of these will do.
    synthesizer = {"synth_block", "play_music", "play_effects", "play_strand", "play_loops", "play_throats",
                   "mix_smooth", "smooth_pairs", "mix_room", "room_loop", "pole_loop", "voice_block"}
    sound = [pid for pid, (_, rows) in tables.items() if any(n in synthesizer for _, n in rows)]
    if not sound:
        raise SystemExit("cost.py: no process in the profile ran the synthesizer (%s)" % ", ".join(sorted(synthesizer)))
    sound.sort(key=lambda pid: -tables[pid][0])
    total, rows = tables[sound[0]]
    print("process of the sound (pid %s): %.2f M user instructions a second" % (sound[0], total / seconds / 1e6))
    for count, name in rows[:16]:
        print("  %6.3f M/s  %5.1f%%  %s" % (count / seconds / 1e6, 100.0 * count / total, name))


main()
