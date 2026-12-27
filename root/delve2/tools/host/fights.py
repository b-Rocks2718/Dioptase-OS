"""Run headless fight trials and tabulate a set of their CSV logs.

From root/delve2, run sh tools/host/fight.sh PATH, then python3 tools/host/fights.py
PATH OUTDIR. Preserve OUTDIR for comparison across builds. Individual CSV files are
written as each sample finishes. Pass --report to chart an existing directory.
"""
import argparse
import collections
import csv
import pathlib
import statistics
import subprocess
import tempfile

BOSSES = "bigdog precentor bigfish sun mother".split()
GROUPS = "bin gruel flock writers soldiers pier wreck grove maze table kitchen horse stairs nest sentry keeper clock coral hollow pond nursery".split()
PLAYERS = ["careless", "middling", "careful", "perfect", "sparks"]


def counts(hits):
    """Print real hits in descending order, retaining rare sources."""
    return ", ".join(f"{name} {n}" for name, n in hits.most_common()) or "–"


def tabulate(folder):
    """Summarise by route, separating a wrong finish from death and timeout."""
    print("|Encounter|Route|Player|N|Won|Seconds|Flames|Lost|Fatal hits|All hits|Other route|Left arena|5 min|")
    print("|---|---|---|---:|---:|---:|---:|---:|---|---|---:|---:|---:|")
    for file in sorted(folder.glob("*.csv")):
        rows = list(csv.reader(file.open()))
        name, kind, player, _, members = rows[0][:5]
        route = ("kind" if int(kind) else "force") if name in BOSSES else f"×{members}"
        strikes = collections.Counter()
        ends = collections.Counter(row[5] for row in rows)
        deaths = collections.Counter(row[10] for row in rows if row[5] == "-1")
        for row in rows:
            for pair in row[11].split():
                what, n = pair.split("=")
                strikes[what] += int(n)
        won = [row for row in rows if row[5] == "1"]
        time = statistics.median(int(row[6]) for row in won) / 60 if won else 0
        left = statistics.mean(int(row[7]) for row in won) / 4 if won else 0
        lost = statistics.mean(int(row[8]) for row in rows) / 4
        results = f"{time:.1f}|{left:.1f}" if won else "–|–"
        print(f"|{name}|{route}|{PLAYERS[int(player)]}|{len(rows)}|{len(won)}|{results}|"
              f"{lost:.1f}|{counts(deaths)}|{counts(strikes)}|{ends['-2']}|{ends['-3']}|{ends['0']}|")


def main():
    """Run one game at a time, in an empty save directory outside of the source tree."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", type=pathlib.Path)
    parser.add_argument("folder", type=pathlib.Path)
    parser.add_argument("--count", type=int, default=60)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--players")
    parser.add_argument("--only", nargs="+")
    parser.add_argument("--report", action="store_true")
    parser.add_argument("--beds", action="store_true")
    parser.add_argument("--nightmare", action="store_true",
                        help="replay the four bedside rematches with 76 crystals")
    args = parser.parse_args()
    if args.nightmare and args.beds:
        parser.error("--beds needs an ordinary region")
    if args.players is None:
        args.players = "3210" if args.nightmare else "21034"
    if args.only is None:
        args.only = BOSSES[:4] if args.nightmare else BOSSES + GROUPS
    if args.nightmare and any(name not in BOSSES[:4] for name in args.only):
        parser.error("--nightmare supports bigdog, precentor, bigfish and sun")
    exe = [args.exe.resolve()]
    if args.nightmare:
        exe.append("--nightmare")
    if not args.report:
        args.folder.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=args.folder) as save:
            for name in args.only:
                if args.beds:
                    subprocess.run([args.exe.resolve(), name, save, "2", "0", "1", "-1"], check=True)
                    continue
                for care in args.players:
                    if name in GROUPS and int(care) > 3:
                        continue
                    for kind in range(2 if name in BOSSES and care != "4" else 1):
                        file = args.folder / f"{name}-{kind}-{care}.csv"
                        result = subprocess.check_output([*exe, name, save, care,
                                                          str(kind), str(args.seed), str(args.count)])
                        if len(result.splitlines()) != args.count:
                            raise ValueError(f"Expected {args.count} trials in {file}, got {result[:200]!r}")
                        file.write_bytes(result)
    if not args.beds:
        tabulate(args.folder)


if __name__ == "__main__":
    main()
