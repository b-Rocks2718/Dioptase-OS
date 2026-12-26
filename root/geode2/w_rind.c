/* The Rind: the eight small lamps in the ring (signals 70..77) burn for every heart that
 * shines. In their middle stands the great one, dark, and before it a figure (signal 78)
 * who steps between it and the player, and never touches anybody.
 *
 * Whoever lights it sees what that means before it is done: light climbs a little way up
 * its post, and he bends over it and puts it out. The third time he gives way. He goes to
 * the wall behind (signal 79), waits for whoever follows him, and scratches at it. The
 * lamp is free then: the light climbs, and as long as one stays with it, it catches
 * (ending 1). Whoever digs through the wall has got out (ending 2).
 *
 * After the first ending he is at the wall from the beginning, and a light that is not
 * from a lamp stands there. */
#include "game.h"
#include "models.h"

#define FIG_GUARD 0                  /* between the player and the great lamp */
#define FIG_LEAVE 1                  /* has given way and is on his way to the wall */
#define FIG_SCRATCH 2                /* is there and scratches at it */
#define FIG_WATCH 3                  /* somebody else digs there: he looks */
#define FLAG_YIELDED 1               /* he has given way */

/* His way from the lamp to the wall, in half blocks: round the post, between the small
 * lamps, down the steps in the east. */
#define WAY_POINTS 6
static short way_x[WAY_POINTS] = {351, 361, 375, 394, 412, 441};
static short way_z[WAY_POINTS] = {253, 256, 249, 245, 245, 239};
#define WALK_PACE 3000               /* 2.7 blocks a second */
#define WAIT_FAR (15 << FIX_SHIFT)   /* he stands still when whoever follows is farther back */
#define WAIT_MOST 900                /* ticks: then he goes on alone */

/* It answers to the hand on whichever side one stands: this far from its middle. */
#define FOOT_OUT 229000              /* 3.5 blocks: the edge of the lowest ledge */
/* What he cannot put out: each time a ring of embers stays, one ledge higher. */
#define TRIES 3
#define EMBERS 9
static int ember_out[TRIES] = {205000, 145000, 118000};   /* 16.16 blocks from the middle, */
static int ember_up[TRIES] = {140000, 270000, 400000};    /* and over the floor */

/* The light that climbs up the post when one touches it. */
#define KINDLE_RISE 3200             /* 16.16 blocks a tick */
#define KINDLE_FALL 2400
#define KINDLE_FULL (9 << FIX_SHIFT) /* so high it has to get for the lamp to catch */
#define KINDLE_NEAR (9 << FIX_SHIFT) /* and so near one has to stay until then */
#define NOTE_STEP 73728              /* blocks between two notes: 1.1 */
#define BOW_TICKS 96                 /* he puts it out: four poses */
#define SCRATCH_ROUND 420            /* ticks: strokes at the wall, then a rest */
#define SCRATCH_TICKS 224
#define FLOWERS_SEEN (45 << FIX_SHIFT)

/* The eight heart worlds corresponding to signal 70..77 around the plaza. */
static short heart_worlds[8] = {
  WORLD_UNDERWOOD, WORLD_STILL_SEA, WORLD_DRIFT, WORLD_WORKS,
  WORLD_HUSH, WORLD_EMBER, WORLD_NURSERY, WORLD_OBSIDIAN};

static int lamp_x;                   /* center of the Ninth Lamp */
static int lamp_y;
static int lamp_z;
static int fig_x;
static int fig_y;
static int fig_z;
static int fig_yaw;                  /* 4096 to the turn */
static int fig_state;
static int fig_moves;                /* 1 while walking this tick */
static int fig_timer;
static int fig_bow;                  /* ticks for which he still bends over the light */
static int way_at;                   /* the next point of his way */
static int waited;
static int tries;                    /* how many times the player has lit it */
static int kindle;                   /* how high the light is, 16.16 blocks */
static int kindle_to;
static int lighting;                 /* 1: nobody puts it out this time */
static int wall_x;
static int wall_y;
static int wall_z;
static int ended;

/* Angle (0..4095) from (ax, az) toward (bx, bz). */
static int aim_yaw(int ax, int az, int bx, int bz){
  int dx = bx - ax;
  int dz = bz - az;
  int adx = fx_abs(dx);
  int adz = fx_abs(dz);
  if (adx < 100 && adz < 100) return fig_yaw;
  /* Approximate atan2 in 4096-turn units using octant slope. */
  int major = adx > adz ? adx : adz;
  int minor = adx > adz ? adz : adx;
  int a = (int)((minor * 512) / fx_max(major, 1));
  if (adx >= adz){
    if (dx >= 0) return (dz >= 0 ? a : 4096 - a) & ANGLE_MASK;
    return (dz >= 0 ? 2048 - a : 2048 + a) & ANGLE_MASK;
  }
  if (dz >= 0) return (dx >= 0 ? 1024 - a : 1024 + a) & ANGLE_MASK;
  return (dx >= 0 ? 3072 + a : 3072 - a) & ANGLE_MASK;
}

/* Smoothly rotate fig_yaw toward target. */
static void turn_toward(int want, int rate){
  int diff = ((want - fig_yaw + 2048) & ANGLE_MASK) - 2048;
  if (diff > rate) diff = rate;
  if (diff < -rate) diff = -rate;
  fig_yaw = (fig_yaw + diff) & ANGLE_MASK;
}

/* Move fig smoothly toward (tx, tz) at pace, returning 1 if still moving. */
static int step_to(int tx, int tz, int pace){
  int dx = tx - fig_x;
  int dz = tz - fig_z;
  int d = fx_near_hypot(dx, dz);
  if (d <= pace){
    fig_x = tx;
    fig_z = tz;
    return 0;
  }
  fig_x += fx_div(fx_mul(dx, pace), d);
  fig_z += fx_div(fx_mul(dz, pace), d);
  return 1;
}

/* Put him on the floor where he is now: steps are part of his way. */
static void fig_stand(void){
  int bx = fig_x >> FIX_SHIFT;
  int bz = fig_z >> FIX_SHIFT;
  int y = fig_y >> FIX_SHIFT;
  for (int k = 0; k < 6 && (g_blocks[world_get(bx, y, bz)].flags & BF_SOLID); ++k) y += 1;
  for (int k = 0; k < 6 && !(g_blocks[world_get(bx, y - 1, bz)].flags & BF_SOLID); ++k) y -= 1;
  /* Softly: a figure does not jump from step to step. */
  int by = (y << FIX_SHIFT) - fig_y;
  fig_y += fx_clamp(by, -6000, 6000);
}

/* Light each of the eight ring lamps whose corresponding heart shines. */
static void light_ring_lamps(void){
  for (int i = 0; i < 8; ++i){
    if (!(st.worlds[heart_worlds[i]].suns & 1)) continue;
    struct Thing* s = thing_find(THING_SIGNAL, 70 + i);
    if (!s) continue;
    int bx = s->x >> FIX_SHIFT;
    int by = (s->y >> FIX_SHIFT) + 3;
    int bz = s->z >> FIX_SHIFT;
    set_passing(bx, by, bz, BLOCK_STAR);
    light_add(bx, by, bz, 10, HUE_WARM);
  }
}

/* True if the player is swinging at or has dug into the scratched wall patch. */
static int wall_disturbed(void){
  if (!wall_x) return 0;
  int wx = wall_x >> FIX_SHIFT;
  int wy = wall_y >> FIX_SHIFT;
  int wz = wall_z >> FIX_SHIFT;
  if ((pl.dig || pl.swing == 6) && fx_abs(pl.aim_x - wx) <= 4 && fx_abs(pl.aim_z - wz) <= 4) return 1;
  if (g_ticks % 20 == 0){
    for (int dz = -2; dz <= 2; ++dz){
      for (int dy = -1; dy <= 2; ++dy){
        if (world_get(wx, wy + dy, wz + dz) == BLOCK_AIR) return 1;
      }
    }
  }
  return 0;
}

void rind_begin(void){
  ended = 0;
  tries = 0;
  kindle = 0;
  kindle_to = 0;
  lighting = 0;
  fig_bow = 0;
  way_at = 0;
  waited = 0;
  fig_state = FIG_GUARD;
  fig_moves = 0;
  fig_timer = 0;
  lamp_x = (180 << FIX_SHIFT) + FIX_HALF;
  lamp_y = 67 << FIX_SHIFT;
  lamp_z = (120 << FIX_SHIFT) + FIX_HALF;
  struct Thing* h = thing_find(THING_HEART, 0);
  if (h){
    lamp_x = h->x + (4 << FIX_SHIFT) + FIX_HALF;
    lamp_y = h->y;
    lamp_z = h->z;
  }
  struct Thing* guard = thing_find(THING_SIGNAL, 78);
  if (guard){
    fig_x = guard->x;
    fig_y = guard->y;
    fig_z = guard->z;
    fig_yaw = guard->yaw;
  } else {
    fig_x = lamp_x - (7 << FIX_SHIFT);
    fig_y = lamp_y;
    fig_z = lamp_z;
    fig_yaw = 2048;
  }
  struct Thing* patch = thing_find(THING_SIGNAL, 79);
  wall_x = patch ? patch->x : 0;
  wall_y = patch ? patch->y : 0;
  wall_z = patch ? patch->z : 0;
  light_ring_lamps();
  /* Who has given way once is at the wall when one comes back, and so he is after the first
   * ending; if it is open already he looks through. */
  if (wall_x && ((HERE->flags & FLAG_YIELDED) || st.ending == 1)){
    /* What was kindled still glows; but after the first ending only the daylight is to call. */
    if (st.ending != 1) tries = TRIES;
    else if (h) h->state = 1;
    fig_state = FIG_SCRATCH;
    way_at = WAY_POINTS;
    fig_x = way_x[WAY_POINTS - 1] * FIX_HALF;
    fig_z = way_z[WAY_POINTS - 1] * FIX_HALF;
    fig_y = 59 << FIX_SHIFT;
    fig_yaw = 0;
  }
  if (wall_x){
    int wx = wall_x >> FIX_SHIFT;
    int wy = wall_y >> FIX_SHIFT;
    int wz = wall_z >> FIX_SHIFT;
    for (int dz = -2; dz <= 2; ++dz){
      for (int dy = -1; dy <= 2; ++dy) if (world_get(wx, wy + dy, wz + dz) == BLOCK_AIR) fig_state = FIG_WATCH;
    }
  }
  if (st.ending == 1 && wall_x) light_add((wall_x >> FIX_SHIFT) - 3, (wall_y >> FIX_SHIFT) + 1, wall_z >> FIX_SHIFT, 15, HUE_WHITE);
}

/* Its foot comes round with whoever goes round it. */
static void foot_turns(void){
  struct Thing* h = thing_find(THING_HEART, 0);
  int far = fx_near_hypot(pl.x - lamp_x, pl.z - lamp_z);
  if (!h || far < FOOT_OUT) return;
  h->x = lamp_x + fx_div(fx_mul(pl.x - lamp_x, FOOT_OUT), far);
  h->z = lamp_z + fx_div(fx_mul(pl.z - lamp_z, FOOT_OUT), far);
  h->y = lamp_y + FIX_ONE;
}

/* The light at the post climbs, or sinks again. */
static void kindle_tick(void){
  int before = kindle;
  if (kindle < kindle_to){
    kindle = fx_min(kindle + KINDLE_RISE, kindle_to);
    int note = kindle / NOTE_STEP;
    if (note != before / NOTE_STEP) sound_at(SFX_BELL_0 + (note - 1 & 7), lamp_x, lamp_y + kindle, lamp_z, 140);
    if (kindle == kindle_to && !lighting) kindle_to = 0;
  } else if (kindle > 0) kindle = fx_max(kindle - KINDLE_FALL, 0);
  if (!lighting) return;
  if (fx_near_hypot(pl.x - lamp_x, pl.z - lamp_z) > KINDLE_NEAR){
    /* Nobody stays with it: it does not catch. */
    lighting = 0;
    kindle_to = 0;
    sound_at(SFX_LAMP_FADE, lamp_x, lamp_y, lamp_z, 200);
  } else if (kindle >= KINDLE_FULL){
    ended = 1;
    game_ending(1);
  }
}

void rind_tick(void){
  if (ended) return;
  fig_timer += 1;
  fig_moves = 0;

  /* Check whether the player has dug all the way out of the outer tunnel. */
  if (wall_x && pl.x >= (236 << FIX_SHIFT) && fx_abs(pl.z - wall_z) <= (6 << FIX_SHIFT)){
    ended = 1;
    game_ending(2);
    return;
  }
  foot_turns();
  kindle_tick();
  if (ended) return;

  /* Somebody digs at the scratched wall: he stops, and looks. */
  if (fig_state != FIG_WATCH && wall_disturbed()){
    fig_state = FIG_WATCH;
    fig_timer = 0;
  }

  if (fig_state == FIG_WATCH){
    int near = fx_near_hypot(pl.x - fig_x, pl.z - fig_z) < (3 << FIX_SHIFT);
    turn_toward(near ? aim_yaw(fig_x, fig_z, pl.x, pl.z) : aim_yaw(fig_x, fig_z, wall_x, wall_z), 36);
    return;
  }

  /* In guard state he watches the player and steps between them and the lamp. */
  if (fig_state == FIG_GUARD){
    if (fig_bow > 0){
      fig_bow -= 1;
      turn_toward(aim_yaw(fig_x, fig_z, lamp_x, lamp_z), 90);
      if (fig_bow == BOW_TICKS / 3) sound_at(SFX_LAMP_FADE, fig_x, fig_y + FIX_ONE, fig_z, 210);
      return;
    }
    if (tries >= TRIES){
      if (kindle > 0) return;
      fig_state = FIG_LEAVE;
      fig_timer = 0;
      way_at = 0;
      HERE->flags |= FLAG_YIELDED;
      return;
    }
    turn_toward(aim_yaw(fig_x, fig_z, pl.x, pl.z), 42);
    int d_lamp = fx_near_hypot(pl.x - lamp_x, pl.z - lamp_z);
    if (d_lamp < (10 << FIX_SHIFT)){
      /* On the line from the great lamp to the player, two blocks before them or more. */
      int dx = pl.x - lamp_x;
      int dz = pl.z - lamp_z;
      int want_r = d_lamp < (8 << FIX_SHIFT) ? fx_max(4 << FIX_SHIFT, d_lamp - (2 << FIX_SHIFT) - 16000) : (6 << FIX_SHIFT);
      int tx = lamp_x + fx_div(fx_mul(dx, want_r), fx_max(d_lamp, 1));
      int tz = lamp_z + fx_div(fx_mul(dz, want_r), fx_max(d_lamp, 1));
      /* Never step into the player's own space. */
      if (fx_near_hypot(tx - pl.x, tz - pl.z) >= (2 << FIX_SHIFT) + 8000) fig_moves = step_to(tx, tz, 2800);
    } else fig_moves = step_to(lamp_x - (6 << FIX_SHIFT) - FIX_HALF, lamp_z, 1800);
    return;
  }

  if (fig_state == FIG_LEAVE){
    int back = fx_near_hypot(pl.x - fig_x, pl.z - fig_z);
    if (way_at > 1 && back > WAIT_FAR && waited < WAIT_MOST){
      /* Is somebody coming? */
      waited += 1;
      turn_toward(aim_yaw(fig_x, fig_z, pl.x, pl.z), 30);
      return;
    }
    int tx = way_x[way_at] * FIX_HALF;
    int tz = way_z[way_at] * FIX_HALF;
    turn_toward(aim_yaw(fig_x, fig_z, tx, tz), 60);
    fig_moves = step_to(tx, tz, WALK_PACE);
    fig_stand();
    if (!fig_moves && ++way_at == WAY_POINTS){
      fig_state = FIG_SCRATCH;
      fig_timer = 0;
    }
    return;
  }

  /* At the wall: a few strokes, and a look at whoever has come. */
  int near = fx_near_hypot(pl.x - fig_x, pl.z - fig_z) < (7 << FIX_SHIFT);
  if (near && fig_timer % SCRATCH_ROUND >= SCRATCH_TICKS) turn_toward(aim_yaw(fig_x, fig_z, pl.x, pl.z), 40);
  else {
    turn_toward(aim_yaw(fig_x, fig_z, wall_x, wall_z), 40);
    if (fig_timer % SCRATCH_ROUND < SCRATCH_TICKS && fig_timer % 56 == 40){
      sound_at(SFX_DIG_STONE, wall_x, wall_y, wall_z, 170);
      spark_burst(wall_x - FIX_ONE, wall_y + FIX_HALF, wall_z - FIX_HALF, 0x889, 9, 2200, 0);
    }
  }
}

/* One glowing spot, if the frame still has room. */
static void put_spot(struct Frame* f, int x, int y, int z, int size, int colour, int glow){
  if (f->spots >= SPOTS_MAX) return;
  struct Spot* s = &f->spot[f->spots];
  f->spots += 1;
  s->x = x;
  s->y = y;
  s->z = z;
  s->size = (short)size;
  s->colour = (short)colour;
  s->glow = (short)glow;
  s->over = 0;
}

void rind_draw(struct Frame* f){
  if (f->models < DRAWN_MODELS){
    struct ModelDraw* m = &f->model[f->models];
    f->models += 1;
    m->model = MODEL_EIGHTH;
    int stroke = fig_state == FIG_SCRATCH && fig_timer % SCRATCH_ROUND < SCRATCH_TICKS;
    if (fig_bow > 0){
      m->pose = (short)(POSE_EIGHTH_BOW_LAMP + fx_min((BOW_TICKS - fig_bow) * POSES_EIGHTH_BOW_LAMP / BOW_TICKS, POSES_EIGHTH_BOW_LAMP - 1));
    } else if (fig_moves){
      m->pose = (short)(POSE_EIGHTH_WALK + (g_ticks / 8) % POSES_EIGHTH_WALK);
    } else if (stroke){
      m->pose = (short)(POSE_EIGHTH_BOW_LAMP + (fig_timer % 56) / 14);
    } else if (fig_state == FIG_SCRATCH || fig_state == FIG_LEAVE){
      m->pose = (short)(POSE_EIGHTH_HOLD_FLOWER + (g_ticks / 40) % POSES_EIGHTH_HOLD_FLOWER);
    } else if (fig_state == FIG_WATCH){
      m->pose = (short)(POSE_EIGHTH_LOOK_BACK + fx_min(fig_timer / 24, POSES_EIGHTH_LOOK_BACK - 1));
    } else {
      m->pose = (short)(POSE_EIGHTH_STAND + (g_ticks / 32) % POSES_EIGHTH_STAND);
    }
    m->x = fig_x;
    m->y = fig_y;
    m->z = fig_z;
    m->yaw = (short)fig_yaw;
    m->hue = HUE_OWN;
    m->bright = 24;
  }
  /* What burns at the post goes round it upwards. */
  for (int y = 0; y < kindle; y += 26000){
    int a = y / 24 + g_ticks * 12 & ANGLE_MASK;
    int wide = y < (4 << FIX_SHIFT) ? 230000 : 125000;
    put_spot(f, lamp_x + fx_mul(fx_cos(a), wide), lamp_y + FIX_HALF + y, lamp_z + fx_mul(fx_sin(a), wide), 17, 0x7CF, 6);
    put_spot(f, lamp_x - fx_mul(fx_cos(a), wide), lamp_y + FIX_HALF + y, lamp_z - fx_mul(fx_sin(a), wide), 17, 0x5AF, 5);
  }
  /* The embers of the lights he has put out, as soon as the light has been so high. */
  for (int i = 0; i < tries; ++i){
    if (kindle_to > 0 && kindle < ember_up[i]) break;
    int beat = 11 + (fx_sin(g_ticks * 20 + i * 900) >> 14);
    for (int k = 0; k < EMBERS; ++k){
      int a = k * ANGLE_COUNT / EMBERS + i * 230;
      put_spot(f, lamp_x + fx_mul(fx_cos(a), ember_out[i]), lamp_y + ember_up[i], lamp_z + fx_mul(fx_sin(a), ember_out[i]), beat, 0x39F, 4);
    }
  }
  /* White flowers are the only pale things here: each keeps a little of the light. */
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (t->kind == THING_FLOWER && fx_near_hypot(t->x - pl.x, t->z - pl.z) < FLOWERS_SEEN) put_spot(f, t->x, t->y + 14000, t->z, 9, 0xFFE, 3);
  }
  /* After the first ending: daylight, through a crack no wider than a hand. It stands
   * against the wall, so that he is dark before it. */
  if (st.ending == 1 && fig_state != FIG_WATCH && !ending_running()){
    int far = fx_min(fx_near_hypot(pl.x - wall_x, pl.z - wall_z) >> FIX_SHIFT, 50);
    int face = wall_x - FIX_HALF - 38000;
    for (int k = 0; k < 16; ++k) put_spot(f, face, wall_y + FIX_HALF + k * 120000, wall_z, fx_max(30 + far * 3 / 2 - k * 3, 10), 0xFED, k < 5 ? 5 : k < 11 ? 4 : 2);
    for (int k = 0; k < 7; ++k) put_spot(f, face - k * 26000, wall_y + 100000 - k * 26000, wall_z + 40000 + k * 9000, 7 + k * 2, 0xFFE, 4);
  }
  /* Quiet warm sparks over whichever of the eight ring lamps are burning. */
  if (g_ticks % 16 == 0){
    int idx = (g_ticks / 16) & 7;
    if (st.worlds[heart_worlds[idx]].suns & 1){
      struct Thing* s = thing_find(THING_SIGNAL, 70 + idx);
      if (s) spark(s->x, s->y + (3 << FIX_SHIFT) + FIX_HALF, s->z, 0, 320, 0, 0x7CF, 50, 4);
    }
  }
}

void rind_heart(void){
  if (ended || lighting || fig_bow > 0 || kindle > 0) return;
  /* From the lamp in one's hand it goes over to the great one. */
  struct Thing* h = thing_find(THING_HEART, 0);
  if (h) for (int i = 0; i < 6; ++i) spark_fly(pl.x + (look_x >> 1), pl.y + FIX_ONE, pl.z + (look_z >> 1), h->x, h->y + 50000 + i * 14000, h->z, 0x7CF, 20 + i * 6);
  if (fig_state == FIG_GUARD){
    /* It kindles, and twice he puts it out again. */
    tries += 1;
    kindle_to = (1 + tries * 2) * FIX_ONE;
    if (tries < TRIES) fig_bow = BOW_TICKS;
    return;
  }
  lighting = 1;
  kindle_to = KINDLE_FULL;
}
