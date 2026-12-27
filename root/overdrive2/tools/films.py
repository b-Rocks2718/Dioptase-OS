#!/usr/bin/env python3
"""Build OVERDRIVE 2 wall-projected 8mm films (data/film1.flm .. film7.flm) and inspection strips.

Usage:
  python3 tools/films.py [1 4 ...]                Build listed film numbers (or all)
  python3 tools/films.py --strip N OUT.png        Build film N and write strip + 40x22 sheet
  python3 tools/films.py --gif N OUT.gif          Build film N and write 12 fps GIF
"""

import argparse
import importlib.util
import os
import sys

TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))
GAME_DIR = os.path.dirname(TOOLS_DIR)
FILMS_DIR = os.path.join(TOOLS_DIR, "films")
DATA_DIR = os.path.join(GAME_DIR, "data")

if FILMS_DIR not in sys.path:
  sys.path.insert(0, FILMS_DIR)

from _cine import render_film_strip, render_film_gif


def _load_film_module(num):
  """Dynamically load tools/films/film<num>.py."""
  path = os.path.join(FILMS_DIR, f"film{num}.py")
  if not os.path.exists(path):
    raise FileNotFoundError(f"Film script not found: {path}")
  spec = importlib.util.spec_from_file_location(f"overdrive2_film_{num}", path)
  mod = importlib.util.module_from_spec(spec)
  spec.loader.exec_module(mod)
  return mod


def _discover_films():
  """Return sorted available film numbers in tools/films/."""
  nums = []
  if not os.path.isdir(FILMS_DIR):
    return nums
  for fn in sorted(os.listdir(FILMS_DIR)):
    if fn.startswith("film") and fn.endswith(".py"):
      mid = fn[4:-3]
      if mid.isdigit():
        nums.append(int(mid))
  return sorted(nums)


def build_film(num):
  """Generate data/film<num>.flm and return its path."""
  mod = _load_film_module(num)
  os.makedirs(DATA_DIR, exist_ok=True)
  out_path = os.path.join(DATA_DIR, f"film{num}.flm")
  info = mod.build(out_path)
  print(
      f"built film{num}.flm  frames={info['frames']:3d}  ticks={info['ticks']}  "
      f"dur={info['seconds']:4.1f}s  bytes={info['bytes']:7d}"
  )
  return out_path


def main():
  """CLI entry point for baking films, contact strips, and preview GIFs."""
  parser = argparse.ArgumentParser(description="Build OVERDRIVE 2 8mm wall films.")
  parser.add_argument("nums", nargs="*", type=int, help="Film numbers to build (default: all)")
  parser.add_argument("--strip", nargs=2, metavar=("N", "OUT.png"),
                      help="Render contact strip + 40x22 row for film N")
  parser.add_argument("--gif", nargs=2, metavar=("N", "OUT.gif"),
                      help="Render 12 fps animated GIF for film N")
  parser.add_argument("--no-build", action="store_true",
                      help="Use existing data/filmN.flm without rebuilding")
  args = parser.parse_args()

  if args.strip:
    num = int(args.strip[0])
    out_png = args.strip[1]
    flm_path = os.path.join(DATA_DIR, f"film{num}.flm")
    if not args.no_build or not os.path.exists(flm_path):
      flm_path = build_film(num)
    render_film_strip(flm_path, out_png)
    print(f"strip -> {out_png}")
    return

  if args.gif:
    num = int(args.gif[0])
    out_gif = args.gif[1]
    flm_path = os.path.join(DATA_DIR, f"film{num}.flm")
    if not args.no_build or not os.path.exists(flm_path):
      flm_path = build_film(num)
    render_film_gif(flm_path, out_gif)
    print(f"gif   -> {out_gif}")
    return

  nums = args.nums if args.nums else _discover_films()
  for n in nums:
    build_film(n)


if __name__ == "__main__":
  main()
