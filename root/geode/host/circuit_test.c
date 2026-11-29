/*
 * Host tests for the circuit rules in ../circuit.c: small circuits are built
 * in the empty air over a generated world, stepped, and their lamps read
 * back. circuit.c reads the world, and talks to the rest of the game only
 * through the three calls stubbed here.
 *
 * Each test exists because the behavior is a rule a builder relies on:
 * power spreads along wires, an inverter answers one step late (which is
 * what makes the clock and the latch work), and its underside is an input
 * only.
 */
#include <stdio.h>

#include "../game.h"

static int ignited;                 /* blast_ignite calls since the last reset */
static int failures;

/* The game's block edit, without the save and render-worker logs it also
 * writes to. */
void edit_set(int x, int y, int z, int type){
  world_set(x, y, z, type);
  circuit_changed(x, y, z, type);
}

/* Lamps ask for relighting; these tests read lamp states, not light. */
void edit_relight(int x0, int z0, int x1, int z1){
  (void)x0;
  (void)z0;
  (void)x1;
  (void)z1;
}

/* Counts the charges circuits set off rather than blowing anything up. */
void blast_ignite(int x, int y, int z){
  (void)x;
  (void)y;
  (void)z;
  ignited += 1;
}

/* Advance the circuits `count` steps. */
static void steps(int count){
  for (int i = 0; i < count; ++i) circuit_tick();
}

/* Whether the lamp at (x, y, z) is lit. */
static int lit(int x, int y, int z){
  return world_get(x, y, z) == BLOCK_LAMP_ON;
}

/* Count and report a failed expectation; `what` states the rule tested. */
static void expect(int condition, const char* what){
  if (condition) return;
  failures += 1;
  printf("circuits: FAILED: %s\n", what);
}

/* A row of wire from (x0, y, z) to (x1, y, z). */
static void wire_x(int x0, int x1, int y, int z){
  for (int x = x0; x <= x1; ++x) edit_set(x, y, z, BLOCK_WIRE);
}

/* Run every test; prints a line per failure and returns how many failed. */
int circuit_tests(void){
  int y = 60;                       /* above every generated column */
  circuit_reset();

  /* Switch, wire, lamp. */
  edit_set(10, y, 10, BLOCK_SWITCH);
  wire_x(11, 13, y, 10);
  edit_set(14, y, 10, BLOCK_LAMP);
  steps(2);
  expect(!lit(14, y, 10), "a lamp on an unpowered wire is dark");
  expect(circuit_toggle(10, y, 10) == 1, "a switch can be flipped");
  steps(1);
  expect(lit(14, y, 10), "a lamp lights the step its wire gains power");
  expect(world_get(12, y, 10) == BLOCK_WIRE_ON, "a powered wire shows as on");
  edit_set(12, y, 10, BLOCK_AIR);
  steps(1);
  expect(!lit(14, y, 10), "cutting the wire puts the lamp out");
  expect(world_get(13, y, 10) == BLOCK_WIRE, "wire past the cut loses power");
  expect(circuit_toggle(12, y, 10) == 0, "only a switch can be flipped");

  /* The starter beacon: a lamp standing on a switch. */
  edit_set(10, y, 20, BLOCK_SWITCH);
  edit_set(10, y + 1, 20, BLOCK_LAMP);
  circuit_toggle(10, y, 20);
  steps(1);
  expect(lit(10, y + 1, 20), "a lamp touching a switch that is on is lit");

  /* NOT: an inverter over the input wire, a lamp on its output wire. */
  edit_set(19, y, 30, BLOCK_SWITCH);
  edit_set(20, y, 30, BLOCK_WIRE);
  edit_set(20, y + 1, 30, BLOCK_INVERTER);
  edit_set(21, y + 1, 30, BLOCK_WIRE);
  edit_set(22, y + 1, 30, BLOCK_LAMP);
  steps(3);
  expect(lit(22, y + 1, 30), "an inverter over a dead wire is on");
  expect(world_get(20, y, 30) == BLOCK_WIRE, "an inverter does not power the wire under it");
  circuit_toggle(19, y, 30);
  steps(1);
  expect(lit(22, y + 1, 30), "an inverter answers one step after its input");
  steps(1);
  expect(!lit(22, y + 1, 30), "an inverter over a powered wire turns off");

  /* NOR: a second switch on the same input wire. */
  circuit_toggle(19, y, 30);
  edit_set(20, y, 31, BLOCK_SWITCH);
  steps(3);
  expect(lit(22, y + 1, 30), "NOR is on with both inputs off");
  circuit_toggle(20, y, 31);
  steps(2);
  expect(!lit(22, y + 1, 30), "NOR is off with one input on");

  /* Clock: the inverter's output wire leads back under it. */
  edit_set(30, y, 40, BLOCK_WIRE);
  edit_set(30, y + 1, 40, BLOCK_INVERTER);
  edit_set(31, y + 1, 40, BLOCK_WIRE);
  edit_set(31, y, 40, BLOCK_WIRE);
  edit_set(32, y + 1, 40, BLOCK_LAMP);
  steps(4);
  int phase = lit(32, y + 1, 40);
  int toggles = 0;
  for (int i = 0; i < 6; ++i){
    steps(1);
    if (lit(32, y + 1, 40) != phase) toggles += 1;
    phase = lit(32, y + 1, 40);
  }
  expect(toggles == 6, "an inverter fed from its own output blinks every step");

  /* Latch: A = NOR(set, B), B = NOR(reset, A); the lamp shows A. */
  int z = 50;
  edit_set(40, y, z, BLOCK_WIRE);               /* A's input */
  edit_set(40, y + 1, z, BLOCK_INVERTER);       /* A */
  edit_set(44, y, z, BLOCK_WIRE);               /* B's input */
  edit_set(44, y + 1, z, BLOCK_INVERTER);       /* B */
  edit_set(41, y + 1, z, BLOCK_WIRE);           /* A's output, down and across to B's input */
  edit_set(42, y + 1, z, BLOCK_WIRE);
  edit_set(42, y, z, BLOCK_WIRE);
  edit_set(43, y, z, BLOCK_WIRE);
  edit_set(44, y + 1, z + 1, BLOCK_WIRE);       /* B's output, around to A's input */
  edit_set(44, y + 1, z + 2, BLOCK_WIRE);
  edit_set(44, y, z + 2, BLOCK_WIRE);
  wire_x(40, 43, y, z + 2);
  edit_set(40, y, z + 1, BLOCK_WIRE);
  edit_set(39, y, z, BLOCK_SWITCH);             /* set: turns A off */
  edit_set(45, y, z, BLOCK_SWITCH);             /* reset: turns B off, so A on */
  edit_set(41, y + 2, z, BLOCK_LAMP);
  circuit_toggle(39, y, z);
  steps(5);
  circuit_toggle(39, y, z);
  steps(6);
  int held_off = 1;
  for (int i = 0; i < 4; ++i){
    steps(1);
    if (lit(41, y + 2, z)) held_off = 0;
  }
  expect(held_off, "the latch holds A off after the set input is released");
  circuit_toggle(45, y, z);
  steps(5);
  circuit_toggle(45, y, z);
  steps(6);
  int held_on = 1;
  for (int i = 0; i < 4; ++i){
    steps(1);
    if (!lit(41, y + 2, z)) held_on = 0;
  }
  expect(held_on, "the latch holds A on after the reset input is released");

  /* A powered wire lights the fuse of a blast charge beside it. */
  edit_set(60, y, 10, BLOCK_SWITCH);
  edit_set(61, y, 10, BLOCK_WIRE);
  edit_set(62, y, 10, BLOCK_BLAST);
  ignited = 0;
  steps(2);
  expect(ignited == 0, "a dead wire leaves a blast charge alone");
  circuit_toggle(60, y, 10);
  steps(1);
  expect(ignited > 0, "a powered wire lights a blast charge beside it");

  /* A loaded world's parts are found by scanning it. */
  circuit_scan();
  steps(2);
  expect(lit(10, y + 1, 20), "circuits survive a rescan of the world");

  printf("circuits: %d failed\n", failures);
  return failures;
}
