/* The Hush: a lightless hollow where every sound sends out a ring of violet light
 * (rings.c). Steps on resonant floors, handclaps, and bells show the stone shapes;
 * sleeping suns and motes hum their own notes; stone figures creep only in darkness
 * after a ring has first revealed them; the blind Listener patrols the broad aisles
 * around the Choir and Reeds, glides to whatever it hears, and feels for whoever is
 * there: it closes on them if they make a sound; and in the Choir, striking
 * the eight bells in the order of the theme's melody calms the Listener and opens
 * the heart, which returns ordinary light and grants one's own bell (GIFT_BELL). */
#include "game.h"
#include "air.h"
#include "models.h"
#include "icons.h"

void hands_ring(void);
void hush_own_bell(void);

#define FLAG_GATES 1                 /* both Choir gates have opened */
#define FLAG_CALM 2                  /* the Choir melody is complete and the Listener rests */

#define STILL_MAX 8
#define STILL_SPEED 1529             /* 1.4 blocks/s in 16.16 blocks/tick */
#define STILL_RANGE (24 << FIX_SHIFT)

#define L_PATROL 0
#define L_TURN 1
#define L_GLIDE 2
#define L_LISTEN 3
#define L_CALM 4
#define L_REACH 5

#define L_PATROL_SPEED 2840          /* 2.6 blocks/s */
#define L_GLIDE_SPEED 5243           /* 4.8 blocks/s: faster than walk (4.5), slower than run (7.0) */
#define L_QUICKER 240                /* at the last of the eight bells it is nearly as fast as who runs */
#define L_FAR (24 << FIX_SHIFT)      /* to a bell so far away it comes twice as fast */
#define L_WIDE 90000                 /* half of its width: 1.4 blocks */
#define L_TURN_TICKS 42              /* 0.7 s telegraph before gliding */
#define L_LISTEN_TICKS 240           /* 4.0 s listening pause on arrival */
#define L_REACH_FAR (5 << FIX_SHIFT) /* whoever is nearer is felt for */
#define L_REACH_OUT 475000           /* 7 blocks: so far away one is out of its reach; running gets one there in time, walking does not */
#define L_REACH_CALM 20              /* ticks in which the step that was under way does not count */
#define L_REACH_TICKS 150            /* so long it waits for a sound */
#define L_CLOSE_TICKS 26             /* from the sound to the blow */
#define L_LEAVE_TICKS 240            /* then it does not stop for anybody for a while */
#define L_DEAF_TICKS 240             /* after a blow it hears nothing but bells */
#define L_SAY_PAUSE 150              /* ticks between two sounds of its turning */

#define L_NODES 29
#define L_CHOIR 15                   /* the first waypoint behind the gates of the Choir */
#define L_PATROL_LEN 20

#define CHOIR_X (120 << FIX_SHIFT)
#define CHOIR_Z (120 << FIX_SHIFT)

#define SUN_SEEN (50 << FIX_SHIFT)   /* from how far its drops are seen */
/* The first of them hangs over a well. In between a drop falls beside the stone that waits
 * for the bell, all the way down: how deep it is there cannot be seen otherwise. */
#define WELL_SUN 1
#define WELL_ASIDE (4 << FIX_SHIFT)
/* Sun pitches for regions 1, 2, 3 (region 0 is the heart). */
static short sun_pitch[4] = {7, 2, 5, 6};

/* The colours of the eight bells, as they are painted, by pitch. */
static short note_colour[8] = {0xC6A, 0xE97, 0x8A4, 0x7DF, 0x45E, 0xCBF, 0xCC7, 0x6CB};

int hush_colour(int sun){ return note_colour[sun_pitch[sun & 3]]; }

/* Expected bell order around Choir signals 50..57 (clockwise from north). */
static short choir_notes[8] = {3, 0, 6, 1, 5, 2, 7, 4};

/* Waypoints along the 7-wide, 8-high aisles verified clear for the Listener.
 * Nodes 15..28 lie inside the Choir and connect through nodes 1 and 7 once the three
 * suns open the north and south gates: behind each gate two ways past the bell that
 * stands in its axis, and a round of eight between the bells and the crystal. */
static short l_nx[L_NODES] = {
   88, 120, 159,                     /* 0..2: north corridor (z=84) */
   88, 159,                          /* 3..4: Nave north aisle (z=57) */
  159,                               /* 5: east passage mid (z=118) */
  159, 120,  88,                     /* 6..8: south corridor (z=153) */
  159,  98,                          /* 9..10: Reeds north aisle (z=174) */
  159,  98,                          /* 11..12: Reeds middle aisle (z=187) */
  159,  98,                          /* 13..14: Reeds south aisle (z=200) */
  120, 120,                          /* 15: north gate, 16: south gate */
  117, 123, 123, 117,                /* 17..20: past the bells in the gates' axis */
  122, 125, 125, 122, 118, 115, 115, 118 /* 21..28: round the crystal, clockwise from north */
};
static short l_nz[L_NODES] = {
   84,  84,  84,
   57,  57,
  118,
  153, 153, 153,
  174, 174,
  187, 187,
  200, 200,
  106, 134,
  111, 111, 129, 129,
  115, 118, 122, 125, 125, 122, 118, 115
};

/* Adjacency lists per waypoint (-1 ends each row). */
static signed char l_adj[L_NODES][5] = {
  { 1,  3, -1, -1, -1},              /* 0 */
  { 0,  2, 15, -1, -1},              /* 1 (15 only when gates open) */
  { 1,  4,  5, -1, -1},              /* 2 */
  { 0,  4, -1, -1, -1},              /* 3 */
  { 2,  3, -1, -1, -1},              /* 4 */
  { 2,  6, -1, -1, -1},              /* 5 */
  { 5,  7,  9, -1, -1},              /* 6 */
  { 6,  8, 16, -1, -1},              /* 7 (16 only when gates open) */
  { 7, -1, -1, -1, -1},              /* 8 */
  { 6, 10, 11, -1, -1},              /* 9 */
  { 9, 12, -1, -1, -1},              /* 10 */
  { 9, 12, 13, -1, -1},              /* 11 */
  {10, 11, 14, -1, -1},              /* 12 */
  {11, 14, -1, -1, -1},              /* 13 */
  {12, 13, -1, -1, -1},              /* 14 */
  { 1, 17, 18, -1, -1},              /* 15 */
  { 7, 19, 20, -1, -1},              /* 16 */
  {15, 28, -1, -1, -1},              /* 17: north-west */
  {15, 21, -1, -1, -1},              /* 18: north-east */
  {16, 24, -1, -1, -1},              /* 19: south-east */
  {16, 25, -1, -1, -1},              /* 20: south-west */
  {18, 22, 28, -1, -1},              /* 21 */
  {21, 23, -1, -1, -1},              /* 22 */
  {22, 24, -1, -1, -1},              /* 23 */
  {19, 23, 25, -1, -1},              /* 24 */
  {20, 24, 26, -1, -1},              /* 25 */
  {25, 27, -1, -1, -1},              /* 26 */
  {26, 28, -1, -1, -1},              /* 27 */
  {17, 21, 27, -1, -1}               /* 28 */
};

/* Patrol loop threading the east passage, Reeds, south corridor, and north corridor. */
static signed char l_patrol_seq[L_PATROL_LEN] = {
  5, 6, 9, 11, 13, 14, 12, 10, 9, 6, 7, 8, 7, 6, 5, 2, 1, 0, 1, 2
};

/* Per-figure runtime state for the stone still ones. */
struct Still {
  struct Thing* t;
  int home_x;
  int home_y;
  int home_z;
  short home_yaw;
  short shown;                       /* 1 once revealed by at least one ring of light */
  short moved;                       /* 1 if it crept since last shown */
  short has_heard;
  int heard_x;
  int heard_z;
  int freeze_t;                      /* ticks remaining frozen after a ring passes */
  int cool_t;                        /* ticks before chasing again after touching player */
  int scrape_t;                      /* ticks until next faint scrape sound */
};

/* One of the eight Choir bell consoles (signals 50..57). */
struct Console {
  int x;
  int y;
  int z;
  short pitch;
  short flash;                       /* ticks remaining for an echo highlight */
};

/* Delayed answering bell for GIFT_BELL (used in every world). */
#define GIFT_ANSWERS 12
struct GiftAnswer {
  unsigned char x;
  unsigned char y;
  unsigned char z;
  short wait;
};

static struct Still stills[STILL_MAX];
static int still_count;
static struct Thing* listener;
static struct Console consoles[8];
static int console_count;

/* Listener navigation and audio state. */
static int l_patrol_idx;
static int l_patrol_dir;             /* 1, or -1: round the other way */
static int l_goal_x;
static int l_goal_z;
static int l_prio;                   /* 1 step, 2 clap/dig, 3 bell */
static int l_prio_t;                 /* ticks remaining before weaker sounds override */
static int l_echo_t;                 /* ticks until next ambient echo pulse */
static int l_ring_t;                 /* ticks remaining on visible echo halo around body */
static int l_ring_x;
static int l_ring_y;
static int l_ring_z;
static int l_close;                  /* 0: whoever it feels for has been silent; else ticks since the sound */
static int l_leave_t;                /* ticks until it stops for somebody again */
static int l_deaf_t;
static int l_said;                   /* when one last heard it turn */

/* So long after one has been given one's own bell the hand rings it for the first time. */
#define GIFT_RINGS 200               /* ticks */
static int gift_rings;
static int music_wild;               /* 1 while MUSIC_GREAT_HUSH is playing */
static int music_wild_layers;

/* Choir puzzle state. */
static int choir_step;               /* 0..8 bells struck cleanly in melody order */
static int choir_echo_next;          /* next pitch (3..7) to answer, or -1 */
static int choir_echo_t;             /* ticks until next echo bell */
static int gate_wait;

/* Player stillness and movement tracking for sun hums and landing rings. */
static int still_ticks;
static int prev_ground;
static int prev_vy;
static int last_clap;

/* GIFT_BELL state shared across worlds. */
static int last_own_bell;
static struct GiftAnswer gift_answers[GIFT_ANSWERS];
static int gift_answer_count;

/* ---- helpers ---- */

/* True if the three regional suns shine and both Choir gates are open. */
static int gates_open(void){
  return (HERE->flags & FLAG_GATES) || (HERE->suns & 14) == 14;
}

/* Restore MUSIC_HUSH with layers reflecting current lamps, suns, and heart. */
static void restore_hush_music(void){
  int layers = 1;
  int lit = 0;
  for (int i = 1; i < LAMPS_MAX; ++i) lit += HERE->lamps >> i & 1;
  if (lit >= 2) layers |= 2;
  for (int r = 1; r < 4; ++r) if (HERE->suns >> r & 1) layers |= 2 << r;
  if (HERE->suns & 1) layers |= 32;
  audio_music(MUSIC_HUSH);
  audio_layers(layers);
  music_wild = 0;
  music_wild_layers = 0;
}

/* Silence all Hush-specific continuous hums (pitched bells and motes). */
static void clear_hums(void){
  for (int i = HUM_BELL_0; i <= HUM_MOTE; ++i) audio_hum(i, 0);
}

/* Open the north (z=95) and south (z=145) Choir gates cleanly. */
static void open_gates(int quietly){
  edit_begin();
  for (int g = 0; g < 2; ++g){
    int z = g ? 145 : 95;
    for (int y = 34; y <= 45; ++y){
      for (int x = 115; x <= 125; ++x){
        int type = world_get(x, y, z);
        if (type != BLOCK_GATE && type != BLOCK_STAR && type != BLOCK_STAR_OUT) continue;
        set_passing(x, y, z, BLOCK_AIR);
        if (!quietly && (x + y) % 3 == 0){
          spark_burst((x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + FIX_HALF, (z << FIX_SHIFT) + FIX_HALF, 0xF8D, 4, 3200, 4);
        }
      }
    }
  }
  edit_end();
  if (!quietly){
    g_quake = 70;
    sound_at(SFX_GATE_OPEN, 120 << FIX_SHIFT, 36 << FIX_SHIFT, 145 << FIX_SHIFT, 255);
    sound_at(SFX_GATE_OPEN, 120 << FIX_SHIFT, 36 << FIX_SHIFT, 95 << FIX_SHIFT, 255);
  }
}

/* The panes before the one who sits in the crystal are gone once the melody is whole. */
static void open_panes(int quietly){
  for (int z = 118; z <= 122; z += 4){
    for (int y = 34; y <= 40; ++y){
      if (world_get(120, y, z) != BLOCK_GLASS) continue;
      set_block(120, y, z, BLOCK_AIR);
      if (!quietly) spark_burst((120 << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + FIX_HALF, (z << FIX_SHIFT) + FIX_HALF, 0xFDF, 26, 4200, 6);
    }
  }
  if (!quietly) sound_at(SFX_PANES_FALL, CHOIR_X, 35 << FIX_SHIFT, CHOIR_Z, 255);
}

/* Turn an angle towards target by at most step (4096 to the turn). */
static short turn_toward(short cur, int want, int step){
  int by = ((want - cur + 2048) & ANGLE_MASK) - 2048;
  return (short)((cur + fx_clamp(by, -step, step)) & ANGLE_MASK);
}

/* True if the point (x, z) in fixed-point lies inside the Choir chamber. */
static int in_choir(int x, int z){
  return fx_near_hypot(x - CHOIR_X, z - CHOIR_Z) < (24 << FIX_SHIFT);
}

/* ---- still ones ---- */

/* Notify stone figures whose territory covers a sound so they move toward it in the dark. */
static void stills_hear(int x, int y, int z, int reach_blocks){
  int reach = reach_blocks << FIX_SHIFT;
  for (int i = 0; i < still_count; ++i){
    struct Still* s = &stills[i];
    if (!s->t) continue;
    if (fx_abs(y - s->t->y) > (12 << FIX_SHIFT)) continue;
    if (fx_near_hypot(x - s->t->x, z - s->t->z) > reach) continue;
    if (fx_near_hypot(x - s->home_x, z - s->home_z) > STILL_RANGE) continue;
    s->heard_x = x;
    s->heard_z = z;
    s->has_heard = 1;
  }
}

/* Return all still ones to their niches when the player's lamp goes out. */
static void stills_reset(void){
  for (int i = 0; i < still_count; ++i){
    struct Still* s = &stills[i];
    if (!s->t) continue;
    s->t->x = s->home_x;
    s->t->y = s->home_y;
    s->t->z = s->home_z;
    s->t->yaw = s->home_yaw;
    s->has_heard = 0;
    s->moved = 0;
    s->freeze_t = 0;
    s->cool_t = 60;
  }
}

/* Check whether a still one has solid footing and clear headroom at (nx, y, nz). */
static int still_fits(int nx, int y, int nz){
  if (!body_fits(nx, y, nz, 18000, 114000)) return 0;
  int bx = nx >> FIX_SHIFT;
  int by = (y - 4000) >> FIX_SHIFT;
  int bz = nz >> FIX_SHIFT;
  return (g_blocks[world_get(bx, by, bz)].flags & BF_SOLID) != 0;
}

/* Update all stone figures: freeze under rings, creep unseen toward last sound. */
static void stills_tick(void){
  if (pl.lost){
    stills_reset();
    return;
  }
  /* Pick at most one figure per passage to advance so two never crowd the player. */
  int mover = -1;
  int best_d = 999 << FIX_SHIFT;
  for (int i = 0; i < still_count; ++i){
    struct Still* s = &stills[i];
    struct Thing* t = s->t;
    if (!t) continue;
    if (s->freeze_t > 0) s->freeze_t -= 1;
    if (s->cool_t > 0) s->cool_t -= 1;
    int lit = ring_light(t->x, t->y + FIX_ONE, t->z);
    if (lit >= 40){
      if (!s->shown){
        s->shown = 1;
      } else if (s->moved && s->freeze_t < 60){
        t->pose = (short)((t->pose + 1 + fx_random(&g_seed, POSES_STILL_ONE - 1)) % POSES_STILL_ONE);
        s->moved = 0;
      }
      s->freeze_t = 120;
      continue;
    }
    if (!s->shown || s->freeze_t > 0 || s->cool_t > 0 || !s->has_heard) continue;
    if (day_at(t->x >> FIX_SHIFT, t->z >> FIX_SHIFT) >= 60) continue;
    int d = fx_near_hypot(t->x - pl.x, t->z - pl.z);
    if (d < best_d){
      best_d = d;
      mover = i;
    }
  }

  for (int i = 0; i < still_count; ++i){
    struct Still* s = &stills[i];
    struct Thing* t = s->t;
    if (!t || !s->shown || s->freeze_t > 0 || s->cool_t > 0 || !s->has_heard) continue;
    if (ring_light(t->x, t->y + FIX_ONE, t->z) >= 40) continue;
    if (day_at(t->x >> FIX_SHIFT, t->z >> FIX_SHIFT) >= 60) continue;
    /* Never two at once in the same passage: allow distant ones only if > 20 blocks apart. */
    if (mover >= 0 && i != mover){
      struct Thing* m = stills[mover].t;
      if (m && fx_near_hypot(t->x - m->x, t->z - m->z) < (24 << FIX_SHIFT)) continue;
    }
    int dx = s->heard_x - t->x;
    int dz = s->heard_z - t->z;
    int far = fx_near_hypot(dx, dz);
    if (far < FIX_HALF){
      s->has_heard = 0;
      continue;
    }
    int step_x = fx_mul(fx_div(dx, far), STILL_SPEED);
    int step_z = fx_mul(fx_div(dz, far), STILL_SPEED);
    int moved = 0;
    if (fx_near_hypot(t->x + step_x - s->home_x, t->z - s->home_z) <= STILL_RANGE && still_fits(t->x + step_x, t->y, t->z)){
      t->x += step_x;
      moved = 1;
    }
    if (fx_near_hypot(t->x - s->home_x, t->z + step_z - s->home_z) <= STILL_RANGE && still_fits(t->x, t->y, t->z + step_z)){
      t->z += step_z;
      moved = 1;
    }
    if (!moved){
      s->has_heard = 0;
      continue;
    }
    s->moved = 1;
    t->yaw = turn_toward(t->yaw, fx_atan2(dz, dx), 96);
    if (s->scrape_t > 0) s->scrape_t -= 1;
    else {
      sound_at(SFX_STILL_MOVE, t->x, t->y, t->z, 85);
      s->scrape_t = 95 + fx_random(&g_seed, 60);
    }
    /* Contact costs 3 blocks of lamp, pushes the player, and sends the figure home. */
    if (fx_near_hypot(t->x - pl.x, t->z - pl.z) < 78000 && fx_abs(t->y - pl.y) < (2 << FIX_SHIFT) && pl.hurt == 0){
      player_hurt(FIX_ONE * 3, t->x, t->z, 11000);
      sound_at(SFX_STILL_MOVE, t->x, t->y, t->z, 200);
      t->x = s->home_x;
      t->y = s->home_y;
      t->z = s->home_z;
      t->yaw = s->home_yaw;
      s->has_heard = 0;
      s->moved = 0;
      s->cool_t = 180;
    }
  }
}

/* ---- the Listener ---- */

/* Ways are measured in quarters of a block. WAY_NONE: there is none. */
#define WAY_NONE 9999
static short l_way[L_NODES][L_NODES];
static int l_to_x;                   /* where it is heading now on its way to l_end */
static int l_to_z;
static int l_end_x;
static int l_end_z;
static int l_to_t;                   /* ticks until the way is looked at again */

/* Work out the shortest ways between all waypoints. Those in the Choir can be reached only
 * while its gates are open. */
static void ways_make(int open){
  for (int i = 0; i < L_NODES; ++i) for (int j = 0; j < L_NODES; ++j) l_way[i][j] = i == j ? 0 : WAY_NONE;
  for (int i = 0; i < L_NODES; ++i){
    for (int k = 0; k < 5 && l_adj[i][k] >= 0; ++k){
      int j = l_adj[i][k];
      if (!open && (i >= L_CHOIR || j >= L_CHOIR)) continue;
      l_way[i][j] = (short)(fx_near_hypot(l_nx[i] - l_nx[j], l_nz[i] - l_nz[j]) * 4);
    }
  }
  for (int k = 0; k < L_NODES; ++k){
    for (int i = 0; i < L_NODES; ++i){
      for (int j = 0; j < L_NODES; ++j) if (l_way[i][k] + l_way[k][j] < l_way[i][j]) l_way[i][j] = (short)(l_way[i][k] + l_way[k][j]);
    }
  }
}

/* Could something three blocks wide and four high go straight from (x0, z0) to so many
 * blocks before (x1, z1)? */
static int clear_line(int x0, int z0, int x1, int z1, int before){
  int dx = x1 - x0;
  int dz = z1 - z0;
  int far = fx_near_hypot(dx, dz);
  int steps = (far >> FIX_SHIFT) + 1;
  /* So far to either side, in two steps. */
  int sx = far < FIX_ONE ? 0 : fx_mul(fx_div(-dz, far), L_WIDE / 2);
  int sz = far < FIX_ONE ? 0 : fx_mul(fx_div(dx, far), L_WIDE / 2);
  for (int i = 1; i <= steps - before; ++i){
    int x = x0 + dx / steps * i;
    int z = z0 + dz / steps * i;
    for (int side = -2; side <= 2; ++side){
      int bx = (x + sx * side) >> FIX_SHIFT;
      int bz = (z + sz * side) >> FIX_SHIFT;
      if (g_blocks[world_get(bx, 35, bz)].flags & BF_SOLID) return 0;
      if (g_blocks[world_get(bx, 38, bz)].flags & BF_SOLID) return 0;
    }
  }
  return 1;
}

/* What it goes to may stand in a wall, or close to one: it does not need to get nearer than this. */
#define L_BEFORE 2                   /* blocks */
/* The waypoint over which the way from (x, z) to waypoint `to` is the shortest, among those
 * to which it can go straight from here. With to = -1: the nearest one to (x, z), among
 * those from which it can go straight there. */
static int node_for(int x, int z, int to){
  unsigned tried = 0;
  int first = 0;
  for (int n = 0; n < L_NODES; ++n){
    int best = -1;
    int best_d = WAY_NONE;
    for (int i = 0; i < L_NODES; ++i){
      if (tried >> i & 1 || l_way[i][0] >= WAY_NONE) continue;
      int d = fx_near_hypot((l_nx[i] << FIX_SHIFT) + FIX_HALF - x, (l_nz[i] << FIX_SHIFT) + FIX_HALF - z) >> (FIX_SHIFT - 2);
      if (to >= 0){
        if (d < 6 && i != to) continue;                                /* it is there already */
        d += l_way[i][to];
      }
      if (d < best_d){
        best_d = d;
        best = i;
      }
    }
    if (best < 0) break;
    if (n == 0) first = best;
    int nx = (l_nx[best] << FIX_SHIFT) + FIX_HALF;
    int nz = (l_nz[best] << FIX_SHIFT) + FIX_HALF;
    if (to < 0 ? clear_line(nx, nz, x, z, L_BEFORE) : clear_line(x, z, nx, nz, 0)) return best;
    tried |= 1u << best;
  }
  return first;
}

/* Find out where it has to go now (l_to_x, l_to_z) to get to a place. */
#define WAY_PACE 12                  /* ticks */
static void listener_way(int x, int z){
  if (x == l_end_x && z == l_end_z && l_to_t > 0){
    l_to_t -= 1;
    return;
  }
  l_end_x = x;
  l_end_z = z;
  l_to_t = WAY_PACE;
  l_to_x = x;
  l_to_z = z;
  if (clear_line(listener->x, listener->z, x, z, L_BEFORE)) return;
  int to = node_for(x, z, -1);
  int by = node_for(listener->x, listener->z, to);
  if (by == to && fx_near_hypot((l_nx[to] << FIX_SHIFT) + FIX_HALF - listener->x, (l_nz[to] << FIX_SHIFT) + FIX_HALF - listener->z) < FIX_ONE) return;
  l_to_x = (l_nx[by] << FIX_SHIFT) + FIX_HALF;
  l_to_z = (l_nz[by] << FIX_SHIFT) + FIX_HALF;
}

/* It calls, and light of its own colour runs out from it over the walls: who has it
 * behind them sees the floor before them grow bright. */
static void listener_pulse(int loud){
  if (!listener) return;
  int lx = listener->x;
  int ly = listener->y + (2 << FIX_SHIFT);
  int lz = listener->z;
  if (fx_near_hypot(lx - pl.x, lz - pl.z) < (36 << FIX_SHIFT)){
    sound_at(listener->state == L_REACH ? SFX_LISTENER_HEART : SFX_LISTENER_ECHO, lx, ly, lz, loud);
    ring_rose(lx >> FIX_SHIFT, ly >> FIX_SHIFT, lz >> FIX_SHIFT);
  }
  l_ring_x = lx;
  l_ring_y = ly;
  l_ring_z = lz;
  l_ring_t = 32;
}

/* A burning lamp hums, and covers the steps of whoever is in its light. */
#define SHELTER (6 << FIX_SHIFT)
/* Return 1 if (x, z) lies within SHELTER blocks of any burning lamp post, masking non-bell sounds from the Listener. */
static int sheltered(int x, int z){
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (t->kind == THING_LAMP && t->state && fx_near_hypot(t->x - x, t->z - z) < SHELTER) return 1;
  }
  return 0;
}

/* Alert the Listener to a sound at (x, y, z) audible up to reach_blocks.
 * Priority: 1 steps, 2 clap/dig, 3 bell (lures away from weaker sounds). */
static void listener_hear(int x, int y, int z, int reach_blocks, int prio, int force){
  if (!listener || listener->state == L_CALM || pl.lost) return;
  if (l_deaf_t > 0 && prio < 3) return;
  /* It has somebody before it: what sounds there makes it close, what sounds elsewhere
   * calls it away. */
  if (listener->state == L_REACH && fx_near_hypot(x - pl.x, z - pl.z) < (4 << FIX_SHIFT)){
    if (l_close || listener->timer < L_REACH_CALM) return;
    l_close = 1;
    sound_at(SFX_LISTENER_CLOSE, listener->x, listener->y + (2 << FIX_SHIFT), listener->z, 255);
    return;
  }
  if (fx_abs(y - listener->y) > (18 << FIX_SHIFT) && !force) return;
  int far = fx_near_hypot(x - listener->x, z - listener->z);
  if (!force && far > (reach_blocks << FIX_SHIFT)) return;
  if (!force && l_prio_t > 0 && prio < l_prio) return;
  /* Ignore sounds inside the Choir while its gates are still shut. Nor does it come in for
   * steps before a bell has been struck: one may look around there first. */
  if (in_choir(x, z) && (!gates_open() || (prio < 3 && choir_step == 0 && !in_choir(listener->x, listener->z)))) return;
  if (prio < 3 && sheltered(x, z)) return;
  int same = fx_near_hypot(x - l_goal_x, z - l_goal_z) < (4 << FIX_SHIFT);
  l_goal_x = x;
  l_goal_z = z;
  l_prio = prio;
  l_prio_t = prio >= 3 ? 210 : prio == 2 ? 90 : 30;
  if (listener->state == L_PATROL || listener->state == L_LISTEN || listener->state == L_REACH){
    listener->state = L_TURN;
    listener->timer = 0;
    if (g_ticks - l_said > L_SAY_PAUSE) sound_at(SFX_LISTENER_TURN, listener->x, listener->y + (2 << FIX_SHIFT), listener->z, 210);
    l_said = g_ticks;
    listener_pulse(165);
  } else if (listener->state == L_GLIDE && !same && g_ticks - l_said > L_SAY_PAUSE){
    sound_at(SFX_LISTENER_TURN, listener->x, listener->y + (2 << FIX_SHIFT), listener->z, 170);
    l_said = g_ticks;
  }
}

/* Move the Listener along a step toward (tx, tz) at speed, sliding cleanly past walls. */
static void listener_move(int tx, int tz, int speed){
  int dx = tx - listener->x;
  int dz = tz - listener->z;
  int far = fx_near_hypot(dx, dz);
  if (far < 512) return;
  int step = fx_min(speed, far);
  int sx = fx_mul(fx_div(dx, far), step);
  int sz = fx_mul(fx_div(dz, far), step);
  int nx = listener->x + sx;
  int nz = listener->z + sz;
  /* Keep clearance from walls, one block over the ground and higher. */
  if (body_fits(nx, listener->y + FIX_ONE, listener->z, L_WIDE, 5 << FIX_SHIFT)) listener->x = nx;
  if (body_fits(listener->x, listener->y + FIX_ONE, nz, L_WIDE, 5 << FIX_SHIFT)) listener->z = nz;
  listener->yaw = turn_toward(listener->yaw, fx_atan2(dz, dx), 72);
}

/* It stands over somebody who is so far away, and feels for them. Nobody is struck who
 * keeps still, or treads carefully; whoever is heard has half a second to get away. */
static void listener_reach(int far){
  listener->pose = (short)(POSE_LISTENER_LISTEN + (listener->timer / 20) % POSES_LISTENER_LISTEN);
  listener->yaw = turn_toward(listener->yaw, fx_atan2(pl.z - listener->z, pl.x - listener->x), 96);
  if (l_close && ++l_close > L_CLOSE_TICKS){
    listener->state = L_LISTEN;
    listener->timer = 0;
    if (far > L_REACH_OUT) return;
    player_hurt(FIX_ONE * 5, listener->x, listener->z, 18000);
    sound_at(SFX_LISTENER_TURN, listener->x, listener->y + (2 << FIX_SHIFT), listener->z, 255);
    l_leave_t = L_LEAVE_TICKS;
    l_deaf_t = L_DEAF_TICKS;
    l_prio = 0;
    l_prio_t = 0;
  } else if (!l_close && (far > L_REACH_OUT || listener->timer > L_REACH_TICKS)){
    /* Nothing there: it goes back the way it came, and not through them. */
    listener_pulse(120);
    listener->state = L_PATROL;
    listener->timer = 0;
    l_leave_t = L_LEAVE_TICKS;
    l_patrol_dir = -l_patrol_dir;
    l_patrol_idx = (l_patrol_idx + l_patrol_dir + L_PATROL_LEN) % L_PATROL_LEN;
  }
}

/* Advance the Listener's patrol, chase, listening pause, music, and reach. */
static void listener_tick(void){
  if (!listener) return;
  if (l_prio_t > 0) l_prio_t -= 1;
  if (l_ring_t > 0) l_ring_t -= 1;
  if (l_leave_t > 0) l_leave_t -= 1;
  if (l_deaf_t > 0) l_deaf_t -= 1;

  if (listener->state == L_CALM){
    int rx = (125 << FIX_SHIFT) + FIX_HALF;
    int rz = CHOIR_Z + FIX_HALF;
    if (fx_near_hypot(listener->x - rx, listener->z - rz) > FIX_ONE){
      listener_way(rx, rz);
      listener_move(l_to_x, l_to_z, L_PATROL_SPEED);
      listener->pose = (short)(POSE_LISTENER_GLIDE + (g_ticks / 12) % POSES_LISTENER_GLIDE);
    } else {
      listener->yaw = turn_toward(listener->yaw, 1024, 24);
      listener->pose = (short)(POSE_LISTENER_CALM + (g_ticks / 48) % POSES_LISTENER_CALM);
    }
    if (music_wild) restore_hush_music();
    return;
  }

  /* If the player lost their lamp, return to patrol so they are never ambushed on wake. */
  if (pl.lost && listener->state != L_PATROL){
    listener->state = L_PATROL;
    listener->timer = 0;
    l_prio = 0;
    l_prio_t = 0;
  }

  /* Periodic soft echo pulse so the Listener is heard before it is seen. */
  if (l_echo_t > 0) l_echo_t -= 1;
  else {
    listener_pulse(155);
    l_echo_t = listener->state == L_REACH ? 34 : listener->state == L_GLIDE ? 78 : 112;
  }

  /* Music: MUSIC_GREAT_HUSH while hunting nearby or inside the Choir; MUSIC_HUSH otherwise. */
  int pl_far = fx_near_hypot(listener->x - pl.x, listener->z - pl.z);
  int hunting = (listener->state == L_TURN || listener->state == L_GLIDE || listener->state == L_LISTEN || listener->state == L_REACH) &&
                (pl_far < (46 << FIX_SHIFT) || (in_choir(pl.x, pl.z) && in_choir(listener->x, listener->z)));
  if (hunting){
    int want_layers = listener->state == L_GLIDE || (listener->state == L_REACH && l_close) ? 3 : 1;
    if (!music_wild){
      audio_music(MUSIC_GREAT_HUSH);
      audio_layers(want_layers);
      music_wild = 1;
      music_wild_layers = want_layers;
    } else if (want_layers != music_wild_layers){
      audio_layers(want_layers);
      music_wild_layers = want_layers;
    }
  } else if (music_wild){
    restore_hush_music();
  }

  if (listener->state == L_PATROL){
    int target = l_patrol_seq[l_patrol_idx];
    int tx = (l_nx[target] << FIX_SHIFT) + FIX_HALF;
    int tz = (l_nz[target] << FIX_SHIFT) + FIX_HALF;
    if (fx_near_hypot(listener->x - tx, listener->z - tz) < (3 << FIX_SHIFT)){
      l_patrol_idx = (l_patrol_idx + l_patrol_dir + L_PATROL_LEN) % L_PATROL_LEN;
    } else {
      listener_way(tx, tz);
      listener_move(l_to_x, l_to_z, L_PATROL_SPEED);
    }
    listener->pose = (short)(POSE_LISTENER_GLIDE + (g_ticks / 11) % POSES_LISTENER_GLIDE);
  } else if (listener->state == L_TURN){
    listener_way(l_goal_x, l_goal_z);
    listener->yaw = turn_toward(listener->yaw, fx_atan2(l_to_z - listener->z, l_to_x - listener->x), 96);
    listener->pose = (short)(POSE_LISTENER_TURN + (listener->timer / 16) % POSES_LISTENER_TURN);
    if (listener->timer >= L_TURN_TICKS){
      listener->state = L_GLIDE;
      listener->timer = 0;
    }
  } else if (listener->state == L_GLIDE){
    int prev_x = listener->x;
    int prev_z = listener->z;
    listener_way(l_goal_x, l_goal_z);
    int hurry = l_prio >= 3 && fx_near_hypot(listener->x - l_goal_x, listener->z - l_goal_z) > L_FAR;
    /* With every bell that is struck in its turn it grows quicker. */
    int speed = L_GLIDE_SPEED + choir_step * L_QUICKER;
    listener_move(l_to_x, l_to_z, hurry ? speed * 2 : speed);
    listener->pose = (short)(POSE_LISTENER_GLIDE + (g_ticks / 7) % POSES_LISTENER_GLIDE);
    int arrived = fx_near_hypot(listener->x - l_goal_x, listener->z - l_goal_z) < (2 << FIX_SHIFT) + FIX_HALF;
    int stuck = listener->timer > 30 && fx_abs(listener->x - prev_x) + fx_abs(listener->z - prev_z) < 400;
    if (arrived || stuck || listener->timer > 900){
      /* Where it cannot get to it does not try again at once. */
      if (!arrived) l_deaf_t = L_DEAF_TICKS;
      listener->state = L_LISTEN;
      listener->timer = 0;
      l_prio = 0;
      l_prio_t = 0;
      listener_pulse(170);
    }
  } else if (listener->state == L_LISTEN){
    listener->pose = (short)(POSE_LISTENER_LISTEN + (listener->timer / 24) % POSES_LISTENER_LISTEN);
    listener->yaw = (short)((listener->yaw + (fx_sin(listener->timer * 32) >> 12)) & ANGLE_MASK);
    if (listener->timer >= (choir_step ? L_LISTEN_TICKS / 2 : L_LISTEN_TICKS)){
      /* Resume patrol from whichever patrol waypoint is nearest. */
      int best = 0;
      int best_d = 999999;
      int lx = listener->x >> FIX_SHIFT;
      int lz = listener->z >> FIX_SHIFT;
      for (int i = 0; i < L_PATROL_LEN; ++i){
        int n = l_patrol_seq[i];
        int d = fx_abs(lx - l_nx[n]) + fx_abs(lz - l_nz[n]);
        if (d < best_d){
          best_d = d;
          best = i;
        }
      }
      l_patrol_idx = best;
      listener->state = L_PATROL;
      listener->timer = 0;
    }
  }

  /* Whoever stands in its way stops it. */
  int far = pl.lost || fx_abs(pl.y - listener->y) > (3 << FIX_SHIFT) ? 99 << FIX_SHIFT : fx_near_hypot(pl.x - listener->x, pl.z - listener->z);
  if (listener->state == L_REACH) listener_reach(far);
  else if (far < L_REACH_FAR && !l_leave_t && !sheltered(pl.x, pl.z)){
    listener->state = L_REACH;
    listener->timer = 0;
    l_close = 0;
    l_echo_t = 34;
    listener_pulse(255);
  }
}

/* ---- Choir ---- */

/* Find the Choir console matching pitch (0..7), or NULL. */
static struct Console* console_of_pitch(int pitch){
  for (int i = 0; i < console_count; ++i) if (consoles[i].pitch == pitch) return &consoles[i];
  return NULL;
}

/* Lights fly from a place to the bell whose turn it is, and it sounds: so the one who
 * sits there answers whoever asks, and so does a bell that was struck out of turn. */
static void bell_wanted(int x, int y, int z){
  struct Console* c = console_of_pitch(choir_step);
  if (!c) return;
  int to_x = (c->x << FIX_SHIFT) + FIX_HALF;
  int to_y = (c->y << FIX_SHIFT) + FIX_HALF;
  int to_z = (c->z << FIX_SHIFT) + FIX_HALF;
  int far = fx_near_hypot(to_x - x, to_z - z) >> FIX_SHIFT;
  for (int i = 0; i < 5; ++i) spark_fly(x, y, z, to_x, to_y + FIX_HALF, to_z, i & 1 ? 0xFFF : note_colour[c->pitch], 34 + far * 3 + i * 9);
  sound_at(SFX_BELL_0 + c->pitch, to_x, to_y, to_z, 110);
  c->flash = 60;
}

/* Handle a bell struck on one of the eight Choir consoles. */
static void choir_bell(int pitch, int x, int y, int z){
  if (!gates_open() || (HERE->flags & FLAG_CALM)) return;
  int hit = -1;
  for (int i = 0; i < console_count; ++i){
    if (consoles[i].x == x && consoles[i].y == y && consoles[i].z == z){
      hit = i;
      break;
    }
  }
  if (hit < 0) return;

  /* The Listener enters the Choir on the first stroke and chases every struck bell. */
  listener_hear((x << FIX_SHIFT) + FIX_HALF, y << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF, 140, 3, 1);

  if (pitch == choir_step){
    choir_step += 1;
    consoles[hit].flash = 50;
    spark_burst((x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + FIX_ONE, (z << FIX_SHIFT) + FIX_HALF, 0x5DF, 24, 4200, 6);
    if (choir_step == 3){
      /* Three right strokes: the hall echoes the rest of the melody one bell at a time. */
      choir_echo_next = 3;
      choir_echo_t = 54;
    } else if (choir_step >= 8){
      /* All eight have sounded: the Listener lies down calm beside the heart. */
      choir_echo_next = -1;
      HERE->flags |= FLAG_CALM;
      open_panes(0);
      if (listener){
        listener->state = L_CALM;
        listener->timer = 0;
      }
      g_quake = 45;
      restore_hush_music();
      save_write();
    }
  } else {
    /* Wrong bell: all fall silent with a soft falling chord. */
    choir_step = 0;
    choir_echo_next = -1;
    audio_effect(SFX_CHOIR_FAIL, 195);
    for (int i = 0; i < 8; ++i) audio_hum(HUM_BELL_0 + i, 0);
    bell_wanted((x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + FIX_ONE, (z << FIX_SHIFT) + FIX_HALF);
  }
}

/* Advance the Choir's helpful echo sequence and console flash timers. */
static void choir_tick(void){
  for (int i = 0; i < console_count; ++i) if (consoles[i].flash > 0) consoles[i].flash -= 1;
  if (choir_echo_next < 0) return;
  if (choir_echo_next < choir_step) choir_echo_next = choir_step;
  if (choir_echo_next >= 8){
    choir_echo_next = -1;
    return;
  }
  if (choir_echo_t > 0){
    choir_echo_t -= 1;
    return;
  }
  struct Console* c = console_of_pitch(choir_echo_next);
  if (c){
    int fx = (c->x << FIX_SHIFT) + FIX_HALF;
    int fy = (c->y << FIX_SHIFT) + FIX_HALF;
    int fz = (c->z << FIX_SHIFT) + FIX_HALF;
    sound_at(SFX_BELL_0 + c->pitch, fx, fy, fz, 175);
    ring_from(c->x, c->y, c->z);
    spark_burst(fx, fy + FIX_HALF, fz, 0xEFF, 16, 3600, 6);
    c->flash = 45;
  }
  choir_echo_next += 1;
  choir_echo_t = 48;
}

/* ---- hums and lamp recovery ---- */

/* Update pitched hums for sleeping suns, lit Choir bells, and nearby motes,
 * and restore pl.lamp within 5 blocks of any touched lamp post. */
static void hums_and_lamps_tick(void){
  int moving = fx_abs(pl.vx) + fx_abs(pl.vz) > 400 || !pl.ground;
  still_ticks = moving ? 0 : fx_min(still_ticks + 1, 120);

  int bell_hum[8];
  for (int i = 0; i < 8; ++i) bell_hum[i] = 0;

  /* Sleeping suns hum their exact note softly when standing still within 14 blocks. */
  if (still_ticks >= 18){
    int ramp = fx_min((still_ticks - 18) * 6, 256);
    for (int r = 1; r < 4; ++r){
      if (HERE->suns >> r & 1) continue;
      struct Thing* sun = thing_find(THING_SUN, r);
      if (!sun) continue;
      int far = fx_near_hypot(fx_near_hypot(sun->x - pl.x, sun->z - pl.z), sun->y - pl.y - FIX_ONE) >> FIX_SHIFT;
      if (far >= 14) continue;
      int level = (14 - far) * 195 / 14 * ramp >> 8;
      int p = sun_pitch[r];
      if (level > bell_hum[p]) bell_hum[p] = level;
    }
  }

  /* Lit Choir bells keep humming softly while the player is in the Choir. */
  if (choir_step > 0 && !(HERE->suns & 1) && in_choir(pl.x, pl.z)){
    for (int p = 0; p < choir_step && p < 8; ++p){
      if (145 > bell_hum[p]) bell_hum[p] = 145;
    }
  }
  for (int i = 0; i < 8; ++i) audio_hum(HUM_BELL_0 + i, bell_hum[i]);

  /* Nearest uncollected mote hums softly within 14 blocks; touched lamps restore pl.lamp. */
  int best_mote = 14 << FIX_SHIFT;
  int full = lamp_full();
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (!t->kind) continue;
    if (t->kind == THING_MOTE){
      int d = fx_near_hypot(fx_near_hypot(t->x - pl.x, t->z - pl.z), t->y - pl.y - FIX_ONE);
      if (d < best_mote) best_mote = d;
    } else if (t->kind == THING_LAMP && t->state && !pl.lost && pl.lamp < full){
      int d = fx_near_hypot(fx_near_hypot(t->x - pl.x, t->z - pl.z), t->y - pl.y);
      if (d <= (5 << FIX_SHIFT)) pl.lamp = fx_min(pl.lamp + 2600, full);
    }
  }
  int mote_near = best_mote < (14 << FIX_SHIFT) ? ((14 << FIX_SHIFT) - best_mote) * 185 / (14 << FIX_SHIFT) : 0;
  audio_hum(HUM_MOTE, mote_near);
}

/* ---- world entry points ---- */

void hush_begin(void){
  still_count = 0;
  console_count = 0;
  listener = NULL;
  l_patrol_idx = 0;
  l_patrol_dir = 1;
  l_prio = 0;
  l_prio_t = 0;
  l_echo_t = 90;
  l_ring_t = 0;
  l_close = 0;
  l_leave_t = 0;
  l_deaf_t = 0;
  l_said = g_ticks - L_SAY_PAUSE;
  gift_rings = 0;
  music_wild = 0;
  music_wild_layers = 0;
  choir_step = (HERE->flags & FLAG_CALM) ? 8 : 0;
  choir_echo_next = -1;
  choir_echo_t = 0;
  gate_wait = 0;
  still_ticks = 0;
  prev_ground = 1;
  prev_vy = 0;
  last_clap = -60;
  clear_hums();

  rings_dark(!(HERE->suns & 1));

  /* Spawn the stone still ones (creature kind 6) and the Listener (creature kind 8). */
  for (int i = 0; i < g_mark_count; ++i){
    struct Mark* m = &g_marks[i];
    if (m->kind == MARK_CREATURE && m->p[0] == 6 && still_count < STILL_MAX){
      struct Thing* t = thing_new(THING_STILL, m->x, m->y, m->z);
      if (!t) continue;
      t->model = MODEL_STILL_ONE;
      t->pose = 0;
      t->yaw = (short)m->yaw;
      struct Still* s = &stills[still_count++];
      s->t = t;
      s->home_x = m->x;
      s->home_y = m->y;
      s->home_z = m->z;
      s->home_yaw = (short)m->yaw;
      s->shown = 0;
      s->moved = 0;
      s->has_heard = 0;
      s->freeze_t = 0;
      s->cool_t = 0;
      s->scrape_t = 60;
    } else if (m->kind == MARK_CREATURE && m->p[0] == 8 && !listener){
      listener = thing_new(THING_LISTENER, m->x, m->y, m->z);
      if (!listener) continue;
      listener->model = MODEL_LISTENER;
      listener->yaw = (short)m->yaw;
      listener->state = (HERE->flags & FLAG_CALM) ? L_CALM : L_PATROL;
      if (listener->state == L_CALM){
        listener->x = (125 << FIX_SHIFT) + FIX_HALF;
        listener->y = 34 << FIX_SHIFT;
        listener->z = CHOIR_Z + FIX_HALF;
        listener->yaw = 1024;
        listener->pose = POSE_LISTENER_CALM;
      }
    }
  }

  /* Record the eight Choir consoles (signals 50..57). */
  for (int i = 0; i < 8; ++i){
    struct Mark* m = mark_find(MARK_SIGNAL, 50 + i);
    if (!m) continue;
    struct Console* c = &consoles[console_count++];
    c->x = m->x >> FIX_SHIFT;
    c->y = m->y >> FIX_SHIFT;
    c->z = m->z >> FIX_SHIFT;
    int block = world_get(c->x, c->y, c->z);
    c->pitch = (short)((block >= BLOCK_BELL0 && block <= BLOCK_BELL7) ? block - BLOCK_BELL0 : choir_notes[i]);
    c->flash = 0;
  }

  /* Seat the Singer prop inside the heart crystal. */
  for (int i = 0; i < thing_count; ++i){
    if (things[i].kind == THING_PROP && things[i].model == MODEL_SINGER) things[i].pose = POSE_SINGER_SIT;
  }

  if (gates_open()) open_gates(1);
  ways_make(gates_open());
  l_to_t = 0;
  if (HERE->flags & FLAG_CALM) open_panes(1);
}

/* Restore normal light and silence Hush hums when entering any other world. */
void hush_leave(void){
  if (rings_only()) rings_dark(0);
  clear_hums();
}

void hush_tick(void){
  /* Open both Choir gates once all three regional suns shine. */
  if ((HERE->suns & 14) == 14 && !(HERE->flags & FLAG_GATES)){
    gate_wait += 1;
    if (gate_wait > 180){
      gate_wait = 0;
      HERE->flags |= FLAG_GATES;
      open_gates(0);
      ways_make(1);
      save_write();
    }
  }

  /* Even from afar one sees where a sun hangs, in the colour of the bell it waits for. */
  for (int r = 1; r < 4; ++r){
    struct Thing* sun = HERE->suns >> r & 1 ? NULL : thing_find(THING_SUN, r);
    if (sun && fx_near_hypot(sun->x - pl.x, sun->z - pl.z) < SUN_SEEN) note_drips(sun, sun_pitch[r], r == WELL_SUN ? WELL_ASIDE : 0);
  }

  /* Landing on a resonant floor sends a small ring and alerts nearby ears. */
  if (!prev_ground && pl.ground && prev_vy < -9000){
    int under = world_get(pl.x >> FIX_SHIFT, (pl.y - 4000) >> FIX_SHIFT, pl.z >> FIX_SHIFT);
    if (under != BLOCK_FELT && under != BLOCK_ASH){
      int resonant = under == BLOCK_NIGHTGLASS || under == BLOCK_IVORY || under == BLOCK_OLD_TILE || under == BLOCK_REED;
      ring_here(resonant ? 7 : 4);
      stills_hear(pl.x, pl.y, pl.z, resonant ? 16 : 10);
      listener_hear(pl.x, pl.y, pl.z, resonant ? 18 : 10, 1, 0);
    }
  }
  prev_ground = pl.ground;
  prev_vy = pl.vy;

  if (gift_rings > 0 && --gift_rings == 0) hush_own_bell();
  hums_and_lamps_tick();
  stills_tick();
  listener_tick();
  choir_tick();
}

void hush_lamp(struct Thing* lamp){
  if (!lamp) return;
  ring_here(14);
}

void hush_bell(int pitch, int x, int y, int z){
  if (pitch < 0 || pitch > 7) return;
  ring_from(x, y, z);
  int fx = (x << FIX_SHIFT) + FIX_HALF;
  int fy = (y << FIX_SHIFT) + FIX_HALF;
  int fz = (z << FIX_SHIFT) + FIX_HALF;

  /* Check if this bell wakes any of the three sleeping suns within 16 blocks. */
  for (int r = 1; r < 4; ++r){
    if ((HERE->suns >> r & 1) || pitch != sun_pitch[r]) continue;
    struct Thing* sun = thing_find(THING_SUN, r);
    if (!sun) continue;
    int dx = x - (sun->x >> FIX_SHIFT);
    int dy = y - (sun->y >> FIX_SHIFT);
    int dz = z - (sun->z >> FIX_SHIFT);
    if (dx * dx + dy * dy + dz * dz <= 16 * 16) realm_sun(r);
  }

  stills_hear(fx, fy, fz, 24);
  listener_hear(fx, fy, fz, 70, 3, 0);
  choir_bell(pitch, x, y, z);
}

/* Steps, building, and digging: silent on felt and ash; clear on glass, ivory, tile, and reed. */
void hush_noise(int x, int y, int z, int loud){
  if (loud > 250) return;            /* bells are handled directly in hush_bell */
  int near_pl = fx_near_hypot(x - pl.x, z - pl.z) <= (6 << FIX_SHIFT) && fx_abs(y - pl.y) <= (6 << FIX_SHIFT);
  if (near_pl && (loud == 30 || loud == 60)){
    int under = world_get(pl.x >> FIX_SHIFT, (pl.y - 4000) >> FIX_SHIFT, pl.z >> FIX_SHIFT);
    if (under == BLOCK_FELT || under == BLOCK_ASH) return;
    int resonant = under == BLOCK_NIGHTGLASS || under == BLOCK_IVORY || under == BLOCK_OLD_TILE || under == BLOCK_REED;
    int run = loud >= 60;
    ring_here(resonant ? (run ? 8 : 5) : (run ? 5 : 3));
    stills_hear(x, y, z, resonant ? (run ? 18 : 12) : (run ? 10 : 7));
    listener_hear(x, y, z, resonant ? (run ? 22 : 14) : (run ? 12 : 8), 1, 0);
    return;
  }
  if (near_pl) ring_here(loud >= 180 ? 14 : loud >= 100 ? 10 : 7);
  stills_hear(x, y, z, loud >= 180 ? 22 : 16);
  listener_hear(x, y, z, loud >= 180 ? 45 : loud >= 100 ? 30 : 22, 2, 0);
}

/* A blow of the pick glances off the Listener, and it hears it. 1 if it was in reach. */
int hush_struck(void){
  if (!listener || listener->state == L_CALM) return 0;
  int dx = listener->x - pl.x;
  int dy = listener->y + (2 << FIX_SHIFT) - pl.y - EYE_HEIGHT;
  int dz = listener->z - pl.z;
  int ahead = fx_mul(dx, look_x) + fx_mul(dy, look_y) + fx_mul(dz, look_z);
  int off = fx_near_hypot(fx_near_hypot(dx - fx_mul(look_x, ahead), dz - fx_mul(look_z, ahead)), dy - fx_mul(look_y, ahead));
  if (ahead < 0 || ahead > (6 << FIX_SHIFT) || off > (5 << FIX_SHIFT) / 2) return 0;
  spark_burst(pl.x + look_x * 2, pl.y + EYE_HEIGHT + look_y * 2, pl.z + look_z * 2, 0xFFF, 24, 4600, 6);
  audio_effect(SFX_LISTENER_GLANCE, 235);
  noise(pl.x, pl.y, pl.z, 200);
  return 1;
}

/* E without a target before GIFT_BELL: a dry handclap lighting 16 blocks and heard from 40. */
void hush_call(void){
  if (g_ticks - last_clap < 36) return;
  last_clap = g_ticks;
  audio_effect(SFX_CLAP, 225);
  ring_here(16);
  stills_hear(pl.x, pl.y, pl.z, 24);
  listener_hear(pl.x, pl.y, pl.z, 40, 2, 0);
}

void hush_heart(void){
  struct Thing* heart = thing_find(THING_HEART, 0);
  if (HERE->suns & 1) return;
  if ((HERE->suns & 14) != 14 || !(HERE->flags & FLAG_CALM)){
    if (heart) spark_burst(heart->x, heart->y + FIX_ONE * 2, heart->z, 0xF6B, 14, 2400, 4);
    audio_effect(SFX_LAMP_FADE, 160);
    if (heart && gates_open()) bell_wanted(heart->x, heart->y + FIX_ONE * 2, heart->z);
    return;
  }
  st.gifts |= GIFT_BELL;
  clear_hums();
  rings_dark(0);
  air_world(WORLD_HUSH);
  realm_sun(0);
  game_gift(ICON_BELL, 420);
  gift_rings = GIFT_RINGS;
  /* Whoever has stood nearly inside the one they woke stands back a little. */
  if (heart){
    int dx = pl.x - heart->x;
    int dz = pl.z - heart->z;
    int far = fx_max(fx_near_hypot(dx, dz), 1024);
    if (far < (2 << FIX_SHIFT)){
      pl.vx += fx_mul(fx_div(dx, far), 14000);
      pl.vz += fx_mul(fx_div(dz, far), 14000);
    }
  }
}

/* ---- drawing: Listener halo and Choir visual order ---- */

/* Emit one glowing spot if the frame still has room. */
static void put_spot(struct Frame* f, int x, int y, int z, int size, int colour, int glow){
  if (f->spots >= SPOTS_MAX) return;
  struct Spot* s = &f->spot[f->spots++];
  s->x = x;
  s->y = y;
  s->z = z;
  s->size = (short)size;
  s->colour = (short)colour;
  s->glow = (short)glow;
  s->over = 0;
}

/* Over a bell hang as many pearls as its place in the melody: up to four side by side
 * along (tx, tz), the rest above them. */
void pearls_draw(struct Frame* f, int x, int y, int z, int tx, int tz, int count, int size, int colour, int glow){
  for (int k = 0; k < count; ++k){
    int in_row = k < 4 ? fx_min(count, 4) : count - 4;
    int off = (k % 4 * 2 - (in_row - 1)) * 12500;
    int up = 34000 + k / 4 * 26000 + (fx_sin(g_ticks * 28 + count * 310 + k * 210) >> 5);
    put_spot(f, x + fx_mul(tx, off), y + up, z + fx_mul(tz, off), size, colour, glow);
  }
}

/* While it feels for somebody a ring of its light lies round them, wide as long as they
 * are silent. When it closes there is still time to run. */
#define HOLD_DOTS 26
#define HOLD_WIDE (3 << FIX_SHIFT)
/* Draw the violet warning ring around the player while the Listener is in L_REACH, shrinking it as l_close counts down. */
static void hold_draw(struct Frame* f){
  int rad = HOLD_WIDE - l_close * (HOLD_WIDE - FIX_ONE) / L_CLOSE_TICKS;
  for (int i = 0; i < HOLD_DOTS; ++i){
    int a = i * (ANGLE_MASK + 1) / HOLD_DOTS + g_ticks * 9 & ANGLE_MASK;
    int y = pl.y + FIX_ONE + (fx_sin(a * 3 + g_ticks * 40 & ANGLE_MASK) >> 3);
    put_spot(f, pl.x + fx_mul(fx_cos(a), rad), y, pl.z + fx_mul(fx_sin(a), rad), l_close ? 13 : 8, l_close ? 0xF9F : 0xA6C, l_close ? 6 : 4);
  }
}

/* Where the pale line on the floor turns, glints in it (signals of this number). */
#define GLINT 90
#define GLINT_FAR (36 << FIX_SHIFT)
/* Draw faint floor glints at signal 90 marks along the guide line while the Hush is in rings-only darkness. */
static void glints_draw(struct Frame* f){
  if (!rings_only()) return;
  for (int i = 0; i < g_mark_count; ++i){
    struct Mark* m = &g_marks[i];
    if (m->kind != MARK_SIGNAL || m->p[0] != GLINT || fx_near_hypot(m->x - pl.x, m->z - pl.z) > GLINT_FAR) continue;
    int beat = fx_sin(g_ticks * 14 + i * 700 & ANGLE_MASK) >> 15;
    for (int k = 0; k < 3; ++k) put_spot(f, m->x + ((k * 5 + i * 3) % 7 - 3) * 6000, m->y + 1500, m->z + ((k * 3 + i) % 7 - 3) * 6000, 6 + beat, 0xDDF, 5 + beat);
  }
}

/* While it glides to a sound, specks of its light run ahead of it over the floor, to the
 * place where it has heard it: one sees from where it comes, and that it is not oneself
 * it follows. */
#define TRACK_DOTS 14
/* Draw moving specks from the Listener to its current waypoint and a ring at l_goal while it glides toward a heard sound. */
static void track_draw(struct Frame* f){
  int dx = l_to_x - listener->x;
  int dz = l_to_z - listener->z;
  int y = listener->y + 9000;
  for (int i = 0; i < TRACK_DOTS; ++i){
    int t = ((g_ticks * 5 + i * 256 / TRACK_DOTS) & 255) << 8;
    put_spot(f, listener->x + fx_mul(dx, t), y, listener->z + fx_mul(dz, t), 6, 0xB7E, 4);
  }
  int rad = FIX_ONE + (fx_sin(g_ticks * 60 & ANGLE_MASK) >> 2);
  for (int i = 0; i < 10; ++i){
    int a = i * (ANGLE_MASK + 1) / 10;
    put_spot(f, l_goal_x + fx_mul(fx_cos(a), rad), y, l_goal_z + fx_mul(fx_sin(a), rad), 7, 0xB7E, 4);
  }
}

void hush_draw(struct Frame* f){
  glints_draw(f);
  /* Faint body glow and expanding 10-block echo halo around the Listener. */
  if (listener){
    int lx = listener->x;
    int ly = listener->y + (2 << FIX_SHIFT);
    int lz = listener->z;
    if (listener->state == L_CALM){
      put_spot(f, lx, ly, lz, 42, 0xF8D, 3);
    } else if (fx_near_hypot(lx - pl.x, lz - pl.z) < (44 << FIX_SHIFT)){
      int pulse = 26 + (fx_sin(g_ticks * 44) >> 13);
      put_spot(f, lx, ly, lz, pulse, listener->state == L_GLIDE ? 0xF9F : 0xD6C, 4);
      if (listener->state == L_REACH) hold_draw(f);
      if (listener->state == L_GLIDE) track_draw(f);
      if (l_ring_t > 0){
        int age = 32 - l_ring_t;
        int rad = (age * 10 << FIX_SHIFT) / 32;
        int col = age < 14 ? 0xF9F : 0xA5A;
        int sz = age < 16 ? 18 : 10;
        for (int i = 0; i < 16; ++i){
          int a = (i * 256 + age * 8) & ANGLE_MASK;
          put_spot(f, l_ring_x + fx_mul(fx_cos(a), rad), l_ring_y, l_ring_z + fx_mul(fx_sin(a), rad), sz, col, 4);
        }
      }
    }
  }

  /* Choir visual clue: 1..8 floating pearls above each console in melody order,
   * arranged tangent to the ring so they read clearly without sound. */
  if (in_choir(pl.x, pl.z) || fx_near_hypot(pl.x - CHOIR_X, pl.z - CHOIR_Z) < (30 << FIX_SHIFT)){
    for (int i = 0; i < console_count; ++i){
      struct Console* c = &consoles[i];
      int cx = (c->x << FIX_SHIFT) + FIX_HALF;
      int cy = (c->y << FIX_SHIFT) + FIX_ONE;
      int cz = (c->z << FIX_SHIFT) + FIX_HALF;
      int lit = c->pitch < choir_step;
      int count = c->pitch + 1;      /* 1..8 dots showing melody position */
      /* Tangent vector perpendicular to the radial line from Choir center. */
      int rx = cx - CHOIR_X;
      int rz = cz - CHOIR_Z;
      int rlen = fx_max(fx_near_hypot(rx, rz), 1);
      int tx = fx_div(-rz, rlen);
      int tz = fx_div(rx, rlen);
      int col = c->flash > 0 ? 0xEFF : lit ? 0x5DF : 0xE7C;
      int glow = c->flash > 0 ? 7 : lit ? 6 : 3;
      int sz = c->flash > 0 ? 11 : lit ? 9 : 6;
      if (lit || c->flash > 0) put_spot(f, cx, cy - FIX_HALF, cz, c->flash > 0 ? 34 : 24, col, glow);
      pearls_draw(f, cx, cy, cz, tx, tz, count, sz, col, glow);
    }
  }
}

/* ---- one's own bell (GIFT_BELL), usable in every world ---- */

/* Ring the player's own bell (pitch 7) anywhere: answers matching bells after
 * 0.5 s, banishes dimlings within 8 blocks, and works inside the Hush too. */
void hush_own_bell(void){
  if (g_ticks - last_own_bell < 45) return;
  last_own_bell = g_ticks;
  hands_ring();
  audio_effect(SFX_BELL_7, 235);
  spark_burst(pl.x, pl.y + EYE_HEIGHT - 12000, pl.z, 0xF8D, 18, 3800, 5);
  noise(pl.x, pl.y + FIX_ONE, pl.z, 255);

  /* Queue any placed bell7 within 16 blocks to answer half a second later. */
  int px = pl.x >> FIX_SHIFT;
  int py = (pl.y + FIX_ONE) >> FIX_SHIFT;
  int pz = pl.z >> FIX_SHIFT;
  int y0 = fx_max(py - 16, 1);
  int y1 = fx_min(py + 16, WORLD_H - 1);
  int z0 = fx_max(pz - 16, 0);
  int z1 = fx_min(pz + 16, WORLD_W - 1);
  int x0 = fx_max(px - 16, 0);
  int x1 = fx_min(px + 16, WORLD_W - 1);
  for (int bz = z0; bz <= z1 && gift_answer_count < GIFT_ANSWERS; ++bz){
    for (int bx = x0; bx <= x1 && gift_answer_count < GIFT_ANSWERS; ++bx){
      int dx = bx - px;
      int dz = bz - pz;
      int h2 = dx * dx + dz * dz;
      if (h2 > 16 * 16) continue;
      unsigned char* col = g_vox + (CELL(bx, bz) << COLUMN_SHIFT);
      for (int by = y0; by <= y1 && gift_answer_count < GIFT_ANSWERS; ++by){
        if (col[by] != BLOCK_BELL7) continue;
        int dy = by - py;
        if (h2 + dy * dy > 16 * 16) continue;
        struct GiftAnswer* a = &gift_answers[gift_answer_count++];
        a->x = (unsigned char)bx;
        a->y = (unsigned char)by;
        a->z = (unsigned char)bz;
        a->wait = 30;
      }
    }
  }

  /* Dimlings within 8 blocks flee (DIM_FLEE = 6 in thing.c). */
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (t->kind != THING_DIMLING || t->state == 5) continue;
    int dx = t->x - pl.x;
    int dy = t->y - pl.y - FIX_ONE;
    int dz = t->z - pl.z;
    int far = fx_near_hypot(fx_near_hypot(dx, dz), dy);
    if (far > (8 << FIX_SHIFT)) continue;
    int safe = fx_max(far, 1024);
    t->state = 6;
    t->timer = 0;
    t->a = t->x + fx_mul(fx_div(dx, safe), 16 << FIX_SHIFT);
    t->b = t->y + (3 << FIX_SHIFT);
    t->c = t->z + fx_mul(fx_div(dz, safe), 16 << FIX_SHIFT);
    sound_at(SFX_DIMLING_CHIRP, t->x, t->y, t->z, 190);
  }

  if (st.free) free_own_bell();
  if (st.world == WORLD_HUSH){
    ring_here(24);
    for (int i = 0; i < still_count; ++i){
      struct Still* s = &stills[i];
      if (!s->t) continue;
      if (fx_near_hypot(s->t->x - pl.x, s->t->z - pl.z) <= (24 << FIX_SHIFT)){
        s->shown = 1;
        s->freeze_t = 120;
      }
    }
    listener_hear(pl.x, pl.y, pl.z, 70, 3, 0);
  }
}

/* Advance delayed answering bells queued by GIFT_BELL in any world. */
void hush_gift_tick(void){
  for (int i = 0; i < gift_answer_count; ++i){
    gift_answers[i].wait -= 1;
    if (gift_answers[i].wait > 0) continue;
    int x = gift_answers[i].x;
    int y = gift_answers[i].y;
    int z = gift_answers[i].z;
    gift_answers[i] = gift_answers[--gift_answer_count];
    i -= 1;
    if (world_get(x, y, z) == BLOCK_BELL7) bell_ring(x, y, z);
  }
}
