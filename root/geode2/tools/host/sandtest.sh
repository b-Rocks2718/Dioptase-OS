#!/bin/bash
# sandtest.sh PLAY ROOT DIR: what the endless world is tested with on the development machine, three
# at a time: can everything be made; is a window that has wandered like a new one; does a save that is
# cut off lose no more than itself; goes each fight with a guardian as it should, whatever one does in
# it; does a world leave nothing behind in the next one (cross.sh); and is nothing ever lost by saving,
# dying or travelling (lost.sh), whatever one does (goods.py). Exits with 1 if anything fails.
set -u
PLAY=$1 ROOT=$2 D=$3
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$D"
one(){                               # NAME LINES...: a script of its own; good if play ends with 0
  local name=$1
  shift
  mkdir -p "$D/$name"
  printf '%s\n' "$@" > "$D/$name.txt"
  if "$PLAY" -root "$ROOT" -save "$D/$name" -pics "$D/$name" -sand 74 survival "$D/$name.txt" > "$D/$name.log" 2>&1; then echo "$name: good"
  else echo "$name: FAILED, the last line: $(tail -1 "$D/$name.log")"; touch "$D/failed"; fi
}
rm -f "$D/failed"
one recipes "recipes" & one window "wintest 6 7" & one saves "keepcut 40 3" & wait
one green "gtest 0" & one blue "gtest 1" & one white "gtest 2" & wait
one yellow "gtest 3" & one violet "realm 1 0 0" "gtest 4" & one red "realm 1 0 0" "gtest 5" & wait
one opal "realm 1 0 0" "gtest 6" & one black "realm 1 0 0" "gtest 7" & one eclipse "gtest 8" & wait
printf 'geode 0 293 308 24 4\ngwake\nhold - 8\nplayer 14 90 4\ngfgo 12\n' > "$D/fight.txt"
printf 'have log 9\nhour 18\nmob 1 3\nhold wl 4\nhurt 100\nhold - 1.4\n' > "$D/dying.txt"
printf 'realm 1 0 0\nhold wr 3\nkey tab\nhold - .2\n' > "$D/below.txt"
"$HERE/cross.sh" "$PLAY" "$ROOT" "$D/cross" 74 "$D/fight.txt" "$D/dying.txt" "$D/below.txt" || touch "$D/failed"
"$HERE/lost.sh" "$PLAY" "$ROOT" "$D/lost" || touch "$D/failed"
for s in 1 2 3 4 5 6; do             # everything at random, and the goods are counted (goods.py)
  python3 "$HERE/goods.py" $s 60 > "$D/goods$s.txt"
  one goods$s "$(cat "$D/goods$s.txt")" &
  [ $((s % 3)) = 0 ] && wait
done
[ ! -e "$D/failed" ]
