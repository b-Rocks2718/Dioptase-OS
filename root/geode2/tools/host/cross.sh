#!/bin/bash
# cross.sh PLAY ROOT DIR SEED FIRST...: does anything of one world stay behind when somebody leaves it
# and begins another in the same program? PLAY plays each script FIRST in the world SEED, leaves, and
# then a little of a second world; and once only the second one. What is told of the second world
# (where one stands, health, pack, creatures and what they do, hearts, the guardian's bar) has to be
# the same; motes in the air and the pointer may differ, and with them the dice.
set -u
PLAY=$1 ROOT=$2 D=$3 SEED=$4
shift 4
mkdir -p "$D"
cat > "$D/second.txt" <<'S'
leave
clock 1000000
sand 9001 survival
alone 1
hold - 1
sandtell
shot now1
face 0 -30
hold wl 3
hold w 1
sandtell
have 1 5
have 293 1
key m
hold - .4
key m
key n
hold - .9
shot now2
key n
hour 17
goto 400 300
hold wr 4
hold wrj 2
sandtell
shot now3
hurt 100
hold - 3.5
sandtell
gateway 1 0 0
hold - 2
hold w 1
sandtell
shot now4
sandsave
sandload
hold - 1
sandtell
S
run(){                               # NAME SCRIPT
  mkdir -p "$D/$1/s"
  { [ -n "$2" ] && cat "$2"; cat "$D/second.txt"; } > "$D/$1.txt"
  timeout 110 nice -n 15 "$PLAY" -root "$ROOT" -save "$D/$1/s" -pics "$D/$1" -sand "$SEED" survival "$D/$1.txt" > "$D/$1.log" 2>&1
  [ $? = 124 ] && echo "  $1: no end in time"
  # Only what is told after the second world has begun: its lines are the last ones.
  grep "^world\|^pack" "$D/$1.log" | tail -12 > "$D/$1.told"
}
run alone ""
bad=0
for f in "$@"; do
  n=$(basename "$f" .txt)
  run "$n" "$f"
  if cmp -s "$D/alone.told" "$D/$n.told"; then echo "$n: nothing stays behind"; else echo "$n: NOT THE SAME"; diff "$D/alone.told" "$D/$n.told" | head -6; bad=1; fi
done
exit $bad
