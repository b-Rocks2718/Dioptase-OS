#!/bin/sh
# From root/delve2, build the headless trials with the damage referee and shared host audio listener.
set -eu
set -- "${1:?supply an output filename}" $(ls *.c | grep -v -x -e main.c -e play.c -e menu.c -e crew.c -e screen.c -e plat.c -e input.c -e audio.c -e synth.c -e mix.c -e bench.c -e span_c.c)
CHECKS=-Wl,--wrap=player_hurt,--wrap=beast_strikes \
  sh tools/host/build.sh "$@" tools/host/stand_in.c tools/host/plat_host.c tools/host/fight.c
