#!/bin/sh
# Writes tests/geode2_sand.ok anew: the sums over the sandbox's land as the development machine
# works them out, and what else tests/geode2_sand.dir says when all is well. To be run when the
# land has changed on purpose; the test then shows whether the other machine makes the same.
set -e
cd "$(dirname "$0")/.."
make host > /dev/null
{
  echo "sandsum 7" | build/host/play -sand 7 - | sed -n 's/^sandsum: \(.*\) \(.*\) \(.*\)$/*** geode2 sandbox: blocks \1 light \2 words \3/p'
  echo "*** geode2 sandbox: a world comes back as it was saved"
  echo "*** geode2 sandbox: a window that has moved is like a new one"
  echo "*** geode2 sandbox: assembly and C draw the same views"
  echo "***PASS geode2 sandbox"
} > ../../tests/geode2_sand.ok
cat ../../tests/geode2_sand.ok
