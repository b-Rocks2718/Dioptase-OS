#!/bin/sh
# Exercise the generated files on disk, including the threaded light baker.
# Pass an existing scratch directory. PY must be a Python with numpy and Pillow.
set -eu
cd "$(dirname "$0")/../.."
work=${1:?provide an absolute scratch directory}
tools/mkregion/build.sh
"${PY:-python3}" tools/mkregion/fixtures.py "$work"
"${CXX:-c++}" -std=c++17 -O2 -Wall -Wextra tools/mkregion/verify.cpp -o "$work/verify"
for i in a b c; do
    input="$work/test_$i.txt"
    out="$work/full_$i.rgn"
    build/host/mkregion "$input" "$out" -threads 3 -look 0 -5 1.6 90 0 "$work/full_$i.ppm"
    "$work/verify" "$input" "$out"
    build/host/mkregion "$input" "$work/$i.rgn" -fast
    "$work/verify" "$input" "$work/$i.rgn"
done
build/host/mkregion "$work/test_a.txt" "$work/single.rgn"
cmp "$work/full_a.rgn" "$work/single.rgn"

PYTHONPATH=tools "${PY:-python3}" tools/kit/test_build.py "$work"
