#ifndef TOWER_H
#define TOWER_H
#include "game.h"

/* The Strider: a fortress carried on six jointed legs across the Flats.
 * These entry points let the Flats region keep it walking and leaving
 * footprints even outside a fight. */

/* Warning and hazard kinds reported by tower_state for test players. */
#define TOWER_WARN_NONE 0
#define TOWER_WARN_SMASH 1
#define TOWER_WARN_SWEEP 2
#define TOWER_WARN_THROW 3
#define TOWER_HAZARD_WAVE 4
#define TOWER_HAZARD_BALL 5

/* Reset the Strider to its patrol route when a land opens. */
void tower_open(void);
/* Reposition the Strider explicitly (16.16 m, 65536 turn) and reset its legs there. */
void tower_place(int x, int y, int yaw);
/* Set the active fight stage cleanly when restoring a mission checkpoint (0..2). */
void tower_set_stage(int stage);
/* Advance locomotion, leg placement, footprints, dam-breaking, and fight state. */
void tower_world_beat(void);
/* Current Strider position and heading (16.16 m, 65536 turn). */
void tower_where(int* x, int* y, int* z, int* yaw);
/* Exposed soft hind target position (16.16 m) when tripped or fleeing. */
void tower_soft_where(int* x, int* y, int* z);
/* Giant right claw shoulder joint world position (16.16 m), open during Stage 2 attacks. */
void tower_claw_joint_where(int* x, int* y, int* z);
/* Front leg knee joint world position (16.16 m, side 0 left / 1 right), shootable in Stage 1. */
void tower_leg_joint_where(int side, int* x, int* y, int* z);
/* Where its cannon i (0..3) sits on the wall of the fortress. */
void tower_gun_where(int i, int* out);
/* While this is set its shields hold: neither joints nor water open it (the cannons feed them). */
extern int tower_guarded;
/* Current fight status (1 fighting, 2 over), stage 0..2, open beats, and active warning. */
int tower_state(int* stage, int* open, int* warn_kind, int* warn_left);
/* Nonzero if the Strider moved peacefully into its dug-out western cylinder. */
int tower_settled(void);
/* Active shockwave or mud ball location and radius (16.16 m), 0 if none. */
int tower_threat_where(int* x, int* y, int* z, int* radius);
/* World position of the western half-buried larger cylinder (16.16 m). */
void tower_shell_pos(int* x, int* y);

#endif
