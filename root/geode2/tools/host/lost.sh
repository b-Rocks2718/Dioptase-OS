#!/bin/bash
# lost.sh PLAY ROOT DIR: is anything lost, or there twice, when somebody saves, dies, travels or leaves
# at the wrong moment, or when a file of the world is damaged? Each case is a script; at a line "--"
# the program ends, and another one goes on with the same files ("--no FILE": without that one; "--menu
# FILE": the same, and it begins in the menu). By number: 34 stone, 128 planks, 130
# stonebrick, 133 glass, 226 a chest, 1 water. Three at a time; exits with 1 if anything fails.
set -u
PLAY=$1 ROOT=$2 D=$3
mkdir -p "$D"
rm -f "$D/failed"
part(){                              # NAME: play one script in the world of the case; the first one begins it
  local how="" bad
  [ -s "$D/$1/log" ] || how="-sand 7 survival"
  "$PLAY" -root "$ROOT" -save "$D/$1/s" -pics "$D/$1" $how "$D/$1/now.txt" >> "$D/$1/log" 2>&1
  bad=$?
  echo "-- the end" >> "$D/$1/log"
  return $bad
}
try(){                               # NAME, the script on stdin
  local name=$1 good=1 line
  rm -rf -- "${D:?}/$name"
  mkdir -p "$D/$name/s"
  : > "$D/$name/now.txt"
  while IFS= read -r line; do
    case "$line" in
      --) part "$name" || good=0; echo "sandload" > "$D/$name/now.txt" ;;
      "--no "*) part "$name" || good=0; rm -f -- "$D/$name/s/${line#--no }"; echo "sandload" > "$D/$name/now.txt" ;;
      "--menu "*) part "$name" || good=0; rm -f -- "$D/$name/s/${line#--menu }"; : > "$D/$name/now.txt" ;;
      *) printf '%s\n' "$line" >> "$D/$name/now.txt" ;;
    esac
  done
  part "$name" || good=0
  if [ $good = 1 ]; then echo "$name: nothing lost"; else echo "$name: FAILED: $(grep 'is not so\|nothing saved' "$D/$name/log" | head -1)"; touch "$D/failed"; fi
}
layers(){                            # X Z FROM TO: a tile of layers no two of which are alike
  local y
  for y in $(seq "$3" "$4"); do echo "fill $1 $y $2 $(($1 + 29)) $y $(($2 + 29)) $([ $((y % 2)) = 0 ] && echo planks || echo stonebrick)"; done
}
# ---- a save goes on while the world does: tick 18000 is the one it begins in
try dig <<'E1' &
alone 1
fill 130 78 116 139 78 121 stonebrick
block 134 80 119 stone
place 132.5 79 119.5 0
sandset tools 5
hold - 299.91667
expect block 134 80 119 34
hold l .08333
expect block 134 80 119 0
expect pack 34 1
hold - 1
--
expect block 134 80 119 34
expect pack 34 0
E1
try place <<'E1' &
alone 1
fill 130 78 116 139 78 121 stonebrick
block 135 80 119 stonebrick
place 132.5 79 119.5 0
have glass 1
hold - 299.98333
hold p .017
expect block 134 80 119 133
hold - 1
--
expect block 134 80 119 0
expect pack 133 1
E1
# Planks go into a chest a moment after the save began.
try chest <<'E1' &
block 135 59 119 stonebrick
block 135 60 119 chest
place 132.5 59 119.5 0
have planks 12
key e
hold - 299.88333
click 18 163 shift
expect pack 128 0
hold - 1
--
expect pack 128 12
key e
click 201 65 shift
expect pack 128 12
E1
wait
# What one takes out of a chest by hand one has had: the book and the recipes know it (322 a charm).
try known <<'E1' &
block 135 59 119 stonebrick
block 135 60 119 chest
stow 135 60 119 322 1
place 132.5 59 119.5 0
expect had 322 0
key e
click 201 65
click 18 167
expect pack 322 1
expect had 322 1
E1
# What hangs on the pointer is saved, too.
try pointer <<'E1' &
have planks 12
key b
click 18 163
expect pack 128 0
sandsave
hold - 1
--
expect pack 128 12
E1
# ---- more in a tile than there is mostly
{ layers 150 120 10 105; printf 'block 100 60 100 glass\nleave\n--\nexpect block 150 10 120 128\nexpect block 179 105 149 130\nexpect block 100 60 100 133\n'; } | try dense &
{ layers 210 120 33 100; printf 'expect block 239 100 149 128\nplace 95 96 119 0\nhold - 6\nplace 145 96 119 0\nhold - 6\nexpect block 239 100 149 128\n'; } | try stream &
# ---- who dies, and what lies about
try grave <<'E1' &
fill 130 58 116 142 58 121 stonebrick
fill 130 59 116 142 61 121 air
place 138.5 59 119.5 0
have planks 27
hurt 100
hold - 1.92
expect pack 128 0
hold - 3
have glass 3564
place 138.5 59 119.5 0
hold - 1
expect pack 128 0
leave
--
key b
click 18 163
hold - 3
expect pack 128 27
E1
wait
try dying <<'E1' &
goto 1000 1500
have planks 27
hurt 100
leave
--
hold - 5
expect pack 128 0
E1
# A full pack: what still lies there waits for the next time, and does not come into another world.
try drops <<'E1' &
have glass 3564
loot planks 27
hold - 1
leave
sand 7 survival
hold - 2
expect pack 128 0
expect pack 133 0
leave
E1
try waits <<'E1' &
have glass 3564
loot planks 27
hold - 1
leave
--
hold - 1
expect pack 128 0
key b
click 18 163
hold - 2
expect pack 128 27
E1
wait
# It lies there, too, when the game has saved by itself and the power fails; and so does what hung on the
# pointer when there was no room for it, or it is back in the chest.
try lying <<'E1' &
have glass 3564
loot planks 27
sandsave
--
expect goods 128 27
key b
click 18 163
hold - 2
expect pack 128 27
E1
try pointed <<'E1' &
block 135 59 119 stonebrick
block 135 60 119 chest
place 132.5 59 119.5 0
have planks 12
key e
click 18 163 shift
have glass 3564
click 201 65
expect pack 128 0
sandsave
expect goods 128 12
--
expect goods 128 12
E1
# Somebody dies twice before they come back: both graves wait.
try twice <<'E1' &
goto 640 -181
have planks 27
die
have planks 5
goto 800 -181
die
expect pack 128 0
expect goods 128 32
leave
--
tograve
hold - 1
expect pack 128 5
realm 0 640 -181
hold - 1
expect pack 128 32
E1
wait
# ---- what goes with its hold, or under something else
try support <<'E1' &
block 135 59 119 log
block 135 60 119 chest
place 132.5 59 119.5 0
have planks 12
key e
click 18 163 shift
key b
cut 135 59 119
expect block 135 60 119 0
hold - 3
expect pack 128 12
expect pack 226 1
E1
# A door and a bed are one thing each, whichever half one takes, or the block under either.
halves(){                            # the item, and which place at (x, y, 119) is cut
  echo "alone 1"
  echo "sandset tools 5"
  echo "fill 130 58 112 146 58 126 stonebrick"
  echo "fill 130 59 112 146 66 126 air"
  echo "fill 136 59 119 137 59 119 log"
  echo "have $1 1"
  echo "place 134.5 59 119.5 0"
  echo "at 136.5 60 119.5"
  echo "tap p"
  echo "hold - .4"
  echo "expect pack $1 0"
  [ "$4" = open ] && printf 'at 136.5 60.5 119.5\ntap e\nhold - .3\nexpect block 136 60 119 231\n'
  echo "cut $2 $3 119"
  echo "hold - 2"
  echo "expect goods $1 1"
  echo "expect block 136 60 119 0"
  echo "expect block 136 61 119 0"
  echo "expect block 137 60 119 0"
}
halves 229 136 60 shut | try door1 &
halves 229 136 61 shut | try door2 &
halves 229 136 59 shut | try door3 &
halves 229 136 59 open | try door4 &
wait
halves 227 136 60 - | try bed1 &
halves 227 137 60 - | try bed2 &
halves 227 136 59 - | try bed3 &
halves 227 137 59 - | try bed4 &
wait
try lift <<'E1' &
fill 129 78 114 142 78 125 stonebrick
fill 129 79 114 142 92 125 air
block 136 77 119 log
block 136 78 119 chest
place 132.5 79 119.5 0
have 346 1
have planks 12
at 136.5 78.9 119.5
key e
click 36 163 shift
key b
at 135.5 78.95 119.5
tap p
hold - 2
expect block 136 78 119 226
expect pack 346 1
E1
# ---- a raft is what it was after a journey through the gate, by itself and through the file
try raft <<'E1' &
fill 129 78 112 145 82 125 stonebrick
fill 129 83 112 145 88 125 air
fill 133 81 113 144 82 124 water
place 131.5 83 119.5 0
have 343 1
at 135.5 82.5 119.5
tap p
hold - 1
expect bodies 1 4
goto 1500 400
expect bodies 0 1
sandsave
hold - 1
--
expect bodies 0 1
goto 551 -181 83
hold - 2
expect bodies 1 4
expect bodies 1 1
expect block 135 82 119 1
E1
wait
# ---- the short file of a world goes: it is found again, and nothing of it gets into a new one
try summary <<'E1' &
have planks 27
block 100 60 100 glass
leave
--no sand0.sav
expect pack 128 27
expect block 100 60 100 133
E1
try found <<'E1' &
fill 129 78 112 145 82 125 stonebrick
fill 129 83 112 145 88 125 air
fill 133 81 113 144 82 124 water
place 131.5 83 119.5 0
have 343 1
at 135.5 82.5 119.5
tap p
hold - 1
leave
--menu sand0.sav
page 0
click 156 111
click 151 45
click 160 88
key back 6
key 7
click 150 138
slot 1
fill 129 78 112 145 82 125 stonebrick
fill 129 83 112 145 88 125 air
fill 133 81 113 144 82 124 water
place 131.5 83 119.5 0
have 343 1
at 135.5 82.5 119.5
tap p
hold - 1
expect bodies 1 4
leave
--menu none
page 0
click 156 111
click 151 45
expect bodies 1 4
leave
--menu none
page 0
click 156 111
click 53 40
expect bodies 1 4
E1
"$PLAY" -root "$ROOT" -save "$D" -pics "$D" -sand 7 survival - > "$D/cuts.log" 2>&1 <<'E1' && echo "cuts: nothing lost" || { echo "cuts: FAILED"; touch "$D/failed"; } &
keepcut 30 5
keepcut 30 6
E1
wait
[ ! -e "$D/failed" ]
