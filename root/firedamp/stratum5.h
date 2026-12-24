#ifndef FIREDAMP_STRATUM5_H
#define FIREDAMP_STRATUM5_H

#include "beast.h"
#include "hero.h"

#define S5_CELL 256                 /* game positions per cell */
#define S5_SHIFT 8
#define S5_ARM 38                   /* damage from a powered machine to a wandering automaton */
#define S5_LINE 41                  /* the signals of the three lines, one after the other: metal runs from their lamp to the gate */

/* Foundry colours shared by the moving scenery and the machines that walk. */
#define S5_RED (SKIN_BEASTS + 0)
#define S5_OXIDE (SKIN_BEASTS + 1)
#define S5_CREAM (SKIN_BEASTS + 2)
#define S5_RUBBER (SKIN_BEASTS + 3)
#define S5_STEEL (SKIN_BEASTS + 4)
#define S5_BLUE (SKIN_BEASTS + 5)
#define S5_TEAL (SKIN_BEASTS + 6)
#define S5_BRASS (SKIN_BEASTS + 7)

/* The far view, the paint on the edges and the metal that runs, stratum5_look.c. It sends the signals of the lines.
 * s5_look_lever says how much of the metal has left the pipe between a lever and what it works, 0..256. */
void s5_look_dress(void);
void s5_look_enter(void);
void s5_look_tick(void);
void s5_look_lever(int signal, int part);

/* What hint `n` of the foundry asks for has been done: it goes soon if it is there, and does not come any more. */
#define S5_HINT_KETTLE 1
void s5_hint_over(int n);

/* Register the four kinds that work the line and find their current artwork. */
void s5_workers_init(void);
void s5_workers_dress(void);

/* Install the Foreman's kind and find its current artwork. */
void s5_fore_init(void);
void s5_fore_dress(void);

/* Unbind a carried player on a rest or upon entering the foundry. */
void s5_workers_reset(void);
void s5_fore_reset(void);

/* The foundry's carriers can consume movement while leaving the weapon live. */
void s5_workers_steer(struct Pad* pad);
void s5_fore_steer(struct Pad* pad);

/* The bell that ends his last shift, which E rings beside him: for riddle in strata.h. */
char* s5_fore_bell(int now, int* x, int* y);

/* Set the resting location used when returning to the hall. */
void s5_fore_home(int x, int y);

/* Leave the defeated Foreman in the hall after the encounter releases the camera. */
void s5_fore_after(void);

/* Move a captured Wick without resetting its flame, abilities or pose trail. */
void s5_carry(int x, int y);

/* A socket that accepts deliveries from a Warden, in cells. */
int s5_furnace(int x, int y);

/* The two machines of the last hall that can fell its Foreman. */
#define S5_PRESS 0
#define S5_LADLE 1

/* Where one of them strikes and where its lever stands, columns in cells. Returns whether it is wound up, or -1 if there is
 * no such machine. */
int s5_machine(int which, int* strikes, int* lever);

/* Ticks from the pull until it strikes. */
int s5_machine_falls(int which);

/* It is on its way down to that column: he looks up, and holds a hand over himself if it was the last one that hit him.
 * s5_fore_blow: it is there, half as wide as that. Returns 0 if he is somewhere else, 1 if he has parried it, 2 if it has
 * hit him. s5_fore_top: how high he is there, cells above the rails, for what stops on top of him; 0 if he is not. */
void s5_fore_sees(int which, int x);
int s5_fore_blow(int which, int x, int half_width);
int s5_fore_top(int x, int half_width);

/* Does he stand under that machine now, and would it hit him, if somebody pulled its lever? */
int s5_fore_under(int which);

/* What can hurt Wick now in the Foreman's hall, as somebody sees it who looks at the picture: for the players of tools/host.
 * S5_FALLS comes down on column `x`, S5_RUNS runs along the floor, is at `x` now and goes `way` (-1 or 1), and S5_STAYS comes
 * down there and goes on for a while. Cells; it hurts so far to each side, begins to in `left` ticks, and one could see it
 * coming `age` ticks ago. Writes down at most S5_DANGERS, and returns how many. */
#define S5_FALLS 1
#define S5_RUNS 2
#define S5_STAYS 3
#define S5_DANGERS 6
struct Danger5 {
  int kind;
  int x;
  int half;
  int way;
  int fast;                          /* 1/256 cells in a tick, of what runs */
  int left;
  int age;
};
int s5_fore_dangers(struct Danger5* d);

/* What strikes from above, drawn once more in front of him, who is so big that he would hide it. */
void s5_machines_over(void);

/* Strike the machinery in a die's swept area with a clocked, non-flame blow: all but `skip`, and the Foreman, who has
 * s5_fore_blow. */
void s5_crush(int x, int y, int half_width, int height, int points, struct Beast* skip);

#endif
