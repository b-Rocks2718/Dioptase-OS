/* Gates from one world to the next (sand.h).
 *
 * A gate is a ring of old stone, five wide and six high, with four sockets, two on each side;
 * the land has some that sleep, and whoever has the stone can build one. Touched, its sockets
 * light up for every heart one has of those it waits for: the four of the Surface, or in the
 * Hollow the four of the Hollow. When all four shine, light stands in the ring, and who stands
 * in the light is taken away. On the other side stands a gate that leads back; it is built when
 * somebody comes through for the first time.
 *
 * Where a gate leads is noted with the place at the middle of its sill (keep.h). */
#include "game.h"
#include "sand.h"

#define NOTE_GATE 6                  /* realm + 1, X, y, Z of where it leads to */
#define STAND_TIME 70                /* ticks in the light until one is taken */
#define SURFACE_HEARTS 15            /* the bits of the four hearts of each world */
#define HOLLOW_HEARTS 240
#define SCALE 4                      /* steps on the Surface for one in the Hollow */

static int inside;                   /* ticks spent in the light */
static int leave_first;              /* 1: one has come out of it and has to step away first */
static struct Where coming;          /* where the gate leads back to that has to stand here; realm -1: none */
static int waking;                   /* 1: one comes to before the gate one has come by */

/* What belongs to the place (u, v) of a gate, u -2 .. 2 across, v 0 .. 5 up: 0 the inside. */
static int part_of_gate(int u, int v){
  if (u > -2 && u < 2 && v > 0 && v < 5) return 0;
  return (u == -2 || u == 2) && (v == 2 || v == 4) ? BLOCK_SOCKET : BLOCK_GATESTONE;
}

static int is_gate(int type){ return type == BLOCK_GATESTONE || type == BLOCK_SOCKET || type == BLOCK_SOCKET_LIT; }

/* Does a whole gate stand with the middle of its sill here, along x (0) or z (1)? */
static int gate_stands(int x, int y, int z, int along){
  for (int v = 0; v < 6; ++v){
    for (int u = -2; u <= 2; ++u){
      int type = world_get(x + (along ? 0 : u), y + v, z + (along ? u : 0));
      int want = part_of_gate(u, v);
      if (!want ? type != BLOCK_AIR && type != BLOCK_VEIL : want == BLOCK_SOCKET ? type != BLOCK_SOCKET && type != BLOCK_SOCKET_LIT : type != BLOCK_GATESTONE) return 0;
    }
  }
  return 1;
}

/* The gate that a block belongs to: the middle of its sill in at[0..2] and its direction in
 * at[3]. 0 if there is no whole one. */
static int find_gate(int x, int y, int z, int* at){
  for (int along = 0; along < 2; ++along){
    for (int v = 0; v < 6; ++v){
      for (int u = -2; u <= 2; ++u){
        int gx = x - (along ? 0 : u);
        int gz = z - (along ? u : 0);
        if (y - v < 1 || !gate_stands(gx, y - v, gz, along)) continue;
        at[0] = gx;
        at[1] = y - v;
        at[2] = gz;
        at[3] = along;
        return 1;
      }
    }
  }
  return 0;
}

/* Fill the ring with light, or take it out. */
static void set_veil(int* at, int type){
  edit_begin();
  for (int v = 1; v < 5; ++v) for (int u = -1; u <= 1; ++u) set_block(at[0] + (at[3] ? 0 : u), at[1] + v, at[2] + (at[3] ? u : 0), type);
  edit_end();
}

/* Light so many sockets. */
static void set_sockets(int* at, int lit){
  static signed char us[4] = {-2, 2, -2, 2};
  static signed char vs[4] = {2, 2, 4, 4};
  for (int i = 0; i < 4; ++i) set_block(at[0] + (at[3] ? 0 : us[i]), at[1] + vs[i], at[2] + (at[3] ? us[i] : 0), i < lit ? BLOCK_SOCKET_LIT : BLOCK_SOCKET);
}

/* Note where a gate leads. */
static void note_way(int* at, struct Where* to){
  unsigned words[4];
  words[0] = (unsigned)(to->realm + 1);
  words[1] = (unsigned)to->X;
  words[2] = (unsigned)to->y;
  words[3] = (unsigned)to->Z;
  keep_note(win_x + at[0], at[1], win_z + at[2], NOTE_GATE, words, 4);
}

int gate_use(int x, int y, int z){
  int at[4];
  if (!is_gate(world_get(x, y, z))) return 0;
  if (!find_gate(x, y, z, at)){
    audio_effect(SFX_BELL_0, 90);
    return 1;
  }
  if (world_get(at[0], at[1] + 1, at[2]) == BLOCK_VEIL) return 1;
  /* The hearts one has answer, one after the other. */
  int wants = win_realm == SB_SURFACE ? SURFACE_HEARTS : HOLLOW_HEARTS;
  int have = sb.mode == SB_CREATIVE ? wants : sb.hearts & wants;
  int lit = 0;
  for (int h = 0; h < 8; ++h) lit += have >> h & 1;
  set_sockets(at, lit);
  for (int i = 0; i < 4; ++i) audio_effect(i < lit ? SFX_BELL_3 + i : SFX_BELL_0, i < lit ? 200 : 60);
  for (int i = 0; i < lit * 14; ++i){
    int a = fx_random(&g_seed, ANGLE_COUNT);
    spark_fly(pl.x, pl.y + FIX_ONE, pl.z, (at[0] << FIX_SHIFT) + FIX_HALF + (at[3] ? 0 : fx_cos(a) * 2), (at[1] + 3 << FIX_SHIFT) + fx_sin(a) * 2, (at[2] << FIX_SHIFT) + FIX_HALF + (at[3] ? fx_cos(a) * 2 : 0), 0xEBF, 30 + i);
  }
  if (lit < 4) return 1;
  struct Where to;
  to.realm = win_realm == SB_SURFACE ? SB_HOLLOW : SB_EDGE;
  to.X = to.realm == SB_EDGE ? 0 : (win_x + at[0]) / SCALE;
  to.y = to.realm == SB_HOLLOW ? -1 : 0;                               /* on a ledge with a view */
  to.Z = to.realm == SB_EDGE ? 0 : (win_z + at[2]) / SCALE;
  note_way(at, &to);
  set_veil(at, BLOCK_VEIL);
  chart_gate(win_x + at[0], win_z + at[2]);
  g_quake = 60;
  spark_burst((at[0] << FIX_SHIFT) + FIX_HALF, at[1] + 3 << FIX_SHIFT, (at[2] << FIX_SHIFT) + FIX_HALF, 0xEBF, 110, 9000, 8);
  audio_effect(SFX_GATE_OPEN, 255);
  audio_moment(MOMENT_SAND_GATE, 0);
  return 1;
}

/* One has been taken: on the other side a gate that leads back has to stand. */
static void go_through(int* at){
  unsigned words[KEEP_WORDS];
  if (keep_noted(win_x + at[0], at[1], win_z + at[2], NOTE_GATE, words) < 4) return;
  coming.realm = win_realm;
  coming.X = win_x + at[0];
  coming.y = at[1];
  coming.Z = win_z + at[2];
  audio_effect(SFX_TRAVEL, 220);
  sand_travel((int)words[0] - 1, (int)words[1], (int)words[2], (int)words[3]);
  leave_first = 1;
}

/* For tests: as if one had gone through a gate right here that leads there. */
void gate_try(int realm, int X, int Z){
  coming.realm = win_realm;
  coming.X = win_x + (pl.x >> FIX_SHIFT);
  coming.y = pl.y >> FIX_SHIFT;
  coming.Z = win_z + (pl.z >> FIX_SHIFT);
  sand_travel(realm, X, realm == SB_HOLLOW ? -1 : 0, Z);
}

/* Room for a gate and somebody who comes out of it, on ground: 1 if there is some. */
static int room_at(int x, int y, int z){
  if (x < 6 || z < 6 || x > WORLD_W - 7 || z > WORLD_W - 7) return 0;
  for (int u = -2; u <= 2; ++u) if (!(g_blocks[world_get(x + u, y - 1, z)].flags & BF_SOLID)) return 0;
  for (int v = 0; v < 5; ++v) for (int u = -2; u <= 2; ++u) for (int k = -1; k <= 1; ++k){
    int type = world_get(x + u, y + v, z + k);
    if (type != BLOCK_AIR && !(g_blocks[type].flags & BF_SHAPE)) return 0;
  }
  return 1;
}

/* Somebody comes out of a gate: a step before it, with their back to it. The map knows the gate
 * from now on, and who dies in this world without a bed in it comes to here. */
static void step_out(int* at){
  int ahead = FIX_ONE + FIX_HALF;
  player_place((at[0] << FIX_SHIFT) + FIX_HALF + (at[3] ? ahead : 0), at[1] + 1 << FIX_SHIFT, (at[2] << FIX_SHIFT) + FIX_HALF + (at[3] ? 0 : ahead), at[3] ? 0 : 16384);
  where_is(&sb.gate, pl.x >> FIX_SHIFT, at[1] + 1, pl.z >> FIX_SHIFT);
  chart_gate(win_x + at[0], win_z + at[2]);
  coming.realm = -1;
  sparks_clear();
}

int gate_wakes(struct Where* w){
  if (sb.home.realm == win_realm || sb.gate.realm != win_realm || sb.gate.y <= 0) return 0;
  *w = sb.gate;
  waking = 1;
  return 1;
}

/* Before the gate at which one comes into the Hollow the ground may fall away: a floor with a
 * rail and two lights, wherever there is none. */
static void balcony(int* at){
  for (int k = 2; k < 9; ++k) for (int u = -3; u <= 3; ++u){
    int x = at[0] + u;
    int z = at[2] + k;
    if (world_get(x, at[1], z) == BLOCK_AIR) set_block(x, at[1], z, BLOCK_HOLLOWBRICK);
    for (int v = 1; v < 5; ++v) if (g_blocks[world_get(x, at[1] + v, z)].flags & BF_SOLID) set_block(x, at[1] + v, z, BLOCK_AIR);
    if (k < 8 || world_get(x, at[1] - 1, z) != BLOCK_AIR) continue;
    set_block(x, at[1] + 1, z, fx_abs(u) == 3 ? BLOCK_OLD_PILLAR : BLOCK_HOLLOWBRICK);
    if (fx_abs(u) == 3) set_block(x, at[1] + 2, z, BLOCK_LANTERN);
  }
}

void gate_arrive(void){
  int comes_to = waking;
  waking = 0;
  inside = 0;
  if (coming.realm < 0 && !comes_to) return;
  int px = pl.x >> FIX_SHIFT;
  int pz = pl.z >> FIX_SHIFT;
  int py = pl.y >> FIX_SHIFT;
  int at[4];
  /* Is there one already, close by, with light in it? */
  for (int z = pz - 12; z <= pz + 12; ++z) for (int x = px - 12; x <= px + 12; ++x) for (int y = py - 6; y <= py + 8; ++y){
    if (world_get(x, y, z) != BLOCK_VEIL || !find_gate(x - 2, y, z, at) && !find_gate(x, y - 1, z, at)) continue;
    step_out(at);
    return;
  }
  /* If somebody has torn the gate down one comes to where it was. */
  if (comes_to) return;
  /* The nearest place with room; if there is none, one is made. */
  int best_x = px;
  int best_y = py;
  int best_z = pz;
  int found = 0;
  for (int ring = 0; ring <= 14 && !found; ++ring){
    for (int z = pz - ring; z <= pz + ring && !found; ++z){
      for (int x = px - ring; x <= px + ring && !found; ++x){
        if (fx_max(fx_abs(x - px), fx_abs(z - pz)) != ring) continue;
        for (int y = py - 5; y <= py + 6 && !found; ++y){
          if (!room_at(x, y, z)) continue;
          best_x = x;
          best_y = y;
          best_z = z;
          found = 1;
        }
      }
    }
  }
  at[0] = best_x;
  at[1] = best_y - 1;
  at[2] = best_z;
  at[3] = 0;
  edit_begin();
  for (int u = -2; u <= 2; ++u){
    for (int k = -1; k <= 1; ++k){
      set_block(at[0] + u, at[1], at[2] + k, k ? world_get(at[0] + u, at[1], at[2] + k) == BLOCK_AIR || !found ? BLOCK_OLD_SLAB : world_get(at[0] + u, at[1], at[2] + k) : BLOCK_GATESTONE);
      for (int v = 1; v < 6; ++v) set_block(at[0] + u, at[1] + v, at[2] + k, k ? BLOCK_AIR : part_of_gate(u, v));
    }
  }
  if (win_realm == SB_HOLLOW) balcony(at);
  edit_end();
  set_sockets(at, 4);
  set_veil(at, BLOCK_VEIL);
  note_way(at, &coming);
  step_out(at);
}

void gate_tick(void){
  int x = pl.x >> FIX_SHIFT;
  int y = (pl.y + FIX_ONE / 2) >> FIX_SHIFT;
  int z = pl.z >> FIX_SHIFT;
  if (world_get(x, y, z) != BLOCK_VEIL){
    if (inside > 0) inside -= 2;
    if (inside < 0) inside = 0;
    if (world_get(x + 1, y, z) != BLOCK_VEIL && world_get(x - 1, y, z) != BLOCK_VEIL) leave_first = 0;
    return;
  }
  if (leave_first || pl.lost) return;
  inside += 1;
  if (inside % 9 == 1) audio_effect(SFX_DROP_0 + inside / 18 % 4, 120 + inside);
  for (int k = 0; k < 3; ++k) spark(pl.x + fx_random(&g_seed, FIX_ONE * 3) - FIX_ONE * 3 / 2, pl.y + fx_random(&g_seed, FIX_ONE * 2), pl.z + fx_random(&g_seed, FIX_ONE * 3) - FIX_ONE * 3 / 2, 0, 1500, 0, 0xEBF, 30, 6);
  if (inside < STAND_TIME) return;
  int at[4];
  for (int dy = 1; dy < 5; ++dy){
    for (int u = -1; u <= 1; ++u){
      if (world_get(x + u, y - dy, z) == BLOCK_GATESTONE && find_gate(x + u, y - dy, z, at)){
        inside = 0;
        go_through(at);
        return;
      }
    }
  }
  /* No gate: then it is the light in the hall of a geode. */
  inside = 0;
  leave_first = heart_lifts(x, y, z);
}

/* How white the picture is while one stands in the light, 0 .. 16. */
int gate_white(void){ return inside * 13 / STAND_TIME; }

void gate_clear(void){
  waking = 0;
  inside = 0;
  leave_first = 1;
  coming.realm = -1;
}
