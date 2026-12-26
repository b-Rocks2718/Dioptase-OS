/* cross: walk through every gate of the game, from both sides.
 *
 *   cross [-v] [NAME ...]
 *
 * For each gate of each region (or of those named) the region behind it is read
 * into the next slot and the two gates are joined, as stream.c does it. Somebody
 * who has just come in by the gate turns round and leaves by it, and has to
 * arrive on the other side, upright, and get a metre and a half on from there: the
 * balcony of the hall has its rail not much farther from the gate.
 * All that can be remembered is set, so that no door is locked. Reports each gate
 * that leads nowhere, does not fit or does not let anybody through.
 *
 * Then the recorded solution of each region is played once more for each of its
 * gates, with the region behind it read and running, as it is in the game: it has
 * to be solved in the same tick as when it is alone. What a region does must not
 * reach through a gate. The exit status is 0 if there was no trouble. */
#include "host.h"
#include "../../fx.h"
#include "../../plat.h"
#include "../../level.h"
#include "../../clefts.h"
#include "../../world.h"
#include "../../regions.h"
#include "stage.h"

static int verbose;

/* regions.c puts paths together with this one of hud.c. */
char* hud_put(char* to, char* s){
  while (*s) *to++ = *s++;
  *to = 0;
  return to;
}

/* Read a region into a slot, with its machines. */
static int put(int slot, int region){
  char path[64] = "";
  region_path(path, region, ".lvl");
  world_close(slot);
  if (level_read(slot, region, path)) return -1;
  cleft_windows(slot);
  world_open(slot);
  world_settle(slot, 150);
  return 0;
}

/* The gate of a loaded region that has a number, or 0. */
static struct Thing* gate_of(int slot, int number){
  for (int i = 0; i < worlds[slot].nthings; i++){
    struct Thing* t = &worlds[slot].thing[i];
    if (t->type == ENT_GATE && t->def->p[0] == number) return t;
  }
  return 0;
}

/* How far somebody is from the middle of a gate's sill. */
static double far_from(struct Thing* t){
  double d = 0;
  for (int a = 0; a < 3; a++){
    double x = (you[0].pos[a] - t->pos[a]) / 65536.0;
    if (a == t->def->dir >> 1) d = x < 0 ? -x : x;
  }
  return d;
}

/* Go out by gate `number` of the region in slot 0. Returns what went wrong. */
static const char* go(int number, struct Thing* from, struct Thing* to){
  struct Input in = {0, 0, 0};
  world_enter_by(0, number);
  tools = 3;
  for (int i = 0; i < 60; i++) world_tick(&in);            /* the doors open */
  int back = (you[0].yaw + 32768) & 65535;
  you[0].yaw = back;
  in.buttons = IN_FORWARD;
  int crossed = 0;
  for (int i = 0; i < 400; i++){
    world_tick(&in);
    if (you[0].dead) return "died on the way";
    if (!crossed && SLOT_OF(you[0].pos[0]) == 1) crossed = 1;
    if (crossed && far_from(to) > 1.5) return you[0].size == to->size ? 0 : "arrived in another size";
  }
  if (crossed) return "arrived, but got no further than the sill";
  return far_from(from) > 1.0 ? "did not reach the gate" : "reached the gate, but it did not let them through";
}

/* A recording: how many pairs, the pairs (see tape_tick in game.c), and what the
 * end of it looked like. */
#define TAPE_INTS 65536
static int tape[TAPE_INTS];
/* An open gate draws in who falls towards it, so that they can arrive a little
 * earlier or later than when it is shut. The controls held last are held for this
 * long after the end of the recording, and a difference below it is none. */
#define TOLERANCE 60

/* Play the recording of region r with the region behind gate g beside it, or
 * alone if there is no such gate (g < 0). Returns the tick in which r was solved,
 * -1 if it was not. */
static int solved_at(int r, int g){
  char path[64] = "";
  struct Input in = {0, 0, 0};
  for (int i = 0; i < MAX_REGIONS; i++) world_memory[i] = 0;
  world_new();
  world_alone = 1;
  if (put(0, r)) return -1;
  struct Thing* a = gate_of(0, g);
  if (a && a->def->p[1] < region_count) put(1, a->def->p[1]);
  /* The region itself begins afresh, as in rehearse() of game.c. */
  world_close(0);
  cleft_windows(0);
  world_open(0);
  a = gate_of(0, g);
  struct Thing* b = a ? gate_of(1, a->def->p[2]) : 0;
  if (a && b) cleft_join(a->end, b->end);
  world_enter(0);
  region_path(path, r, ".dem");
  if (plat_read_file(path, (char*)tape, sizeof(tape)) < 12) return -1;
  int tick = 0;
  for (int i = 0; i <= tape[0]; i++){
    int ticks = TOLERANCE;
    if (i < tape[0]){
      ticks = tape[1+2*i] >> 16;
      in.buttons = tape[1+2*i] & 65535;
      in.turn = tape[2+2*i] << 16 >> 16;
      in.look = tape[2+2*i] >> 16;
    }
    for (int n = 0; n < ticks; n++){
      world_tick(&in);
      if (worlds[0].done) return tick;
      if (you[0].dead || SLOT_OF(you[0].pos[0]) != 0) return -1;
      tick++;
    }
  }
  return -1;
}

/* Whether the solution of a region works beside each of its neighbours. Returns
 * how many of them are in its way. */
static int with_neighbours(int r, int* played){
  int wrong = 0;
  int alone = solved_at(r, -1);
  if (alone < 0) return 0;                       /* a hall: there is nothing to solve */
  for (int g = 0; g < 16; g++){
    put(0, r);
    struct Thing* a = gate_of(0, g);
    if (!a || a->def->p[1] >= region_count) continue;
    const char* other = region_list[a->def->p[1]].name;
    int now = solved_at(r, g);
    (*played)++;
    if (now < 0 || now - alone >= TOLERANCE || alone - now >= TOLERANCE){
      printf("cross: %s with %s behind gate %d: solved at tick %d instead of %d\n", region_list[r].name, other, g, now, alone);
      wrong++;
    }
    world_close(1);
  }
  return wrong;
}

/* Walk through every gate of every region, or of those named, and say where
 * somebody does not arrive; then play their solutions beside their neighbours. */
int main(int argc, char** argv){
  int names = 0, tried = 0, wrong = 0, played = 0;
  if (argc > 1 && !strcmp(argv[1], "-v")) verbose = 1;
  for (int i = 1 + verbose; i < argc; i++) names++;
  if (level_init()) return 1;
  for (int r = 0; r < region_count; r++){
    int wanted = !names;
    for (int i = 1 + verbose; i < argc; i++) wanted |= !strcmp(argv[i], region_list[r].name);
    if (!wanted) continue;
    for (int g = 0; g < 16; g++){
      const char* what = 0;
      for (int i = 0; i < MAX_REGIONS; i++) world_memory[i] = 255;
      world_new();
      world_alone = 0;
      if (put(0, r)){
        printf("cross: cannot read %s\n", region_list[r].name);
        wrong++;
        break;
      }
      struct Thing* a = gate_of(0, g);
      if (!a) continue;
      int other = a->def->p[1];
      struct Thing* b = 0;
      tried++;
      if (other >= region_count) what = "leads nowhere";
      else if (put(1, other)) what = "leads to a region that cannot be read";
      else if (!(b = gate_of(1, a->def->p[2]))) what = "there is no such gate behind it";
      else if (b->def->p[1] != r || b->def->p[2] != g) what = "the one behind it leads somewhere else";
      else {
        cleft_join(a->end, b->end);
        what = go(g, a, b);
      }
      if (what || verbose){
        printf("cross: %s:%d -> %s:%d: %s", region_list[r].name, g, other < region_count ? region_list[other].name : "nowhere", a->def->p[2], what ? what : "well");
        if (what) printf(" (at %.1f %.1f %.1f)", (you[0].pos[0] & 0xFFFFFF) / 65536.0, you[0].pos[1] / 65536.0, you[0].pos[2] / 65536.0);
        printf("\n");
      }
      wrong += what != 0;
      world_close(1);
    }
    wrong += with_neighbours(r, &played);
  }
  printf("cross: %d gates tried, %d solutions played beside a neighbour, %d trouble%s\n", tried, played, wrong, wrong == 1 ? "" : "s");
  return wrong != 0;
}
