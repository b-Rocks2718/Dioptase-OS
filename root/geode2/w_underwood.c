/* Underwood: its suns, the door of the Old Tree, the queen of the moths in the crown,
 * and the heart.
 *
 * A sun here wants a living root that touches it, or the dry roots that hang from it.
 *
 * The queen flies round the tree until somebody comes into the crown. She is hungry for
 * light. A small light that lies about is dearer to her than the player's lamp: she
 * settles on it and drinks, and if nobody disturbs her she comes for the player next. If a
 * root shoots through where she sits she is caught, until she tears free; the third time
 * she stays, and is calm. A root that stood there before she came does nothing to her: it
 * has to shoot while she sits. A seed far enough from the bait sleeps until the player's
 * own lamp comes near, so one can also plant first, wait in the dark, and then run towards
 * her.
 *
 * What she has drunk is the light of the crystal in the middle. Every catch gives a third of
 * it back: it flies there, and one of the three stars on each side of the crystal burns, as
 * over the door below. With the third the crystal opens. */
#include "game.h"
#include "air.h"
#include "models.h"
#include "icons.h"

#define FLAG_CALM 1                  /* the queen has been tamed */
#define FLAG_DOOR 2                  /* the tree is open */

/* The crown: its middle, floor and size. */
#define CROWN_X 7897088              /* 120.5 */
#define CROWN_Z 7897088
#define CROWN_FLOOR 80
#define BAIT_REACH 12                /* blocks from the centre of the garden */
#define CROWN_RADIUS 1114112         /* 17 */

#define Q_ROAM 0                     /* round the tree, far out */
#define Q_CIRCLE 1
#define Q_TO_BAIT 2
#define Q_DRINK 3
#define Q_AIM 4                      /* hangs still before a dive */
#define Q_DIVE 5
#define Q_RISE 6
#define Q_CAUGHT 7
#define Q_DUST 8
#define Q_STUNNED 9
#define Q_CALM 10
#define Q_COME 11                    /* down into the crown when somebody enters */

/* The stars on the crystal: this high, and so far from the middle of the crown. */
#define STARS_Y 85
#define STARS_OUT 2
#define GREEN 0                      /* the hue of the crystals here (air_crystal) */

static struct Thing* queen;
#define CATCH_SHIFT 2
#define CATCH_MASK 12
#define FLAG_FIRST_EATER 16
#define FLAG_CROSSING 32
#define FLAG_RETURN 64               /* the portcullis above the yard */
#define FLAG_BARS 128                /* clear of both bits of the catch count */
#define SOUTH_BURROW_Z (98 * FIX_ONE + FIX_HALF)
#define TRAY 20
#define CLEARING 24                 /* low end of a break in the canopy */
#define INSIDE_HER 105000            /* 1.6 blocks */
static int since;
static int caught;                   /* times she has been caught in this fight */
static int dives;                    /* still to come in this attack */
static int fighting;
static int bright_before;            /* how far the crystals were awake when it began */
static int roots_before;             /* pieces of root that stood where she sits before she came */

/* ---- suns and door ---- */

/* The door in the trunk: everything the eight have put into the opening goes. */
static void open_door(int quietly){
  for (int y = 28; y < 35; ++y){
    for (int x = 118; x < 123; ++x){
      int type = world_get(x, y, 125);
      if (type != BLOCK_OLD_CARVED && type != BLOCK_OLD_WINDOW) continue;
      set_block(x, y, 125, BLOCK_AIR);
      if (!quietly) spark_burst((x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + FIX_HALF, (125 << FIX_SHIFT) + FIX_HALF, 0x9AB, 8, 3000, 0);
    }
  }
  if (!quietly){
    g_quake = 90;
    sound_at(SFX_GATE_OPEN, 120 << FIX_SHIFT, 30 << FIX_SHIFT, 125 << FIX_SHIFT, 255);
  }
}

/* The first wall has a way back. Each clack lifts one exposed row.
 * Ignore missing bars and anything the player has built in their place.
 * The flag belongs to the latch, so even a mid-lift save restores the
 * whole opening without spending any of the player's edit slots. */
#define RETURN_ROWS 5
#define RETURN_PACE 24
static int lifting;

/* Remove one row from the bottom, scattering dust from the two guides. */
static void lift_row(int row, int quiet){
  int y = 58+row;
  edit_begin();
  for (int x = 80; x <= 86; ++x){
    if (world_get(x,y,176) == BLOCK_GRATING) set_passing(x,y,176,BLOCK_AIR);
  }
  edit_end();
  if (quiet) return;
  for (int x = 80; x <= 86; x += 6)
    spark_burst(x*FIX_ONE+FIX_HALF,y*FIX_ONE+FIX_HALF,176*FIX_ONE,0xFB6,7,2400,3);
  sound_at(SFX_WHEEL_TURN,83*FIX_ONE,y*FIX_ONE,176*FIX_ONE,180);
}

/* Only the stair behind the parapet can trip the latch. In particular,
 * neither climbing the planting ring nor standing on the lintel counts. */
static void return_tick(void){
  if (!(HERE->flags & FLAG_RETURN)){
    int x = pl.x >> FIX_SHIFT;
    int z = pl.z >> FIX_SHIFT;
    if (x < 78 || x > 87 || z < 168 || z > 175 || pl.y < 51*FIX_ONE || pl.y >= 64*FIX_ONE) return;
    HERE->flags |= FLAG_RETURN;
    lifting = RETURN_ROWS*RETURN_PACE;
    sound_at(SFX_GATE_OPEN,83*FIX_ONE,60*FIX_ONE,176*FIX_ONE,240);
    save_write();
  }
  if (lifting && --lifting % RETURN_PACE == 0)
    lift_row(RETURN_ROWS-1-lifting/RETURN_PACE,0);
}

/* The bars in both ways out of the glasshouse, the north door and the western arch: its first
 * sun lights the stars in them, and a moment later they are gone. */
#define BARS_WAIT 200                /* ticks */
#define GATES 2
static unsigned char gate_x[GATES] = {91, 83};                       /* where the star is, one block over the middle of the sill */
static unsigned char gate_z[GATES] = {152, 159};
static unsigned char gate_wide[GATES] = {2, 1};                      /* so many bars to either side of it */
#define GATE_Y 53
static int bars_since;

/* Take away what is left of the bars, the carved frames and the stars; quietly when a saved world is restored. */
static void open_bars(int quietly){
  for (int i = 0; i < GATES; ++i){
    for (int y = GATE_Y - 3; y < GATE_Y + 3; ++y) for (int k = -gate_wide[i]; k <= gate_wide[i]; ++k){
      int x = gate_x[i] + (i ? 0 : k);
      int z = gate_z[i] + (i ? k : 0);
      int type = world_get(x, y, z);
      if (type != BLOCK_GRATING && type != BLOCK_OLD_CARVED && type != BLOCK_STAR && type != BLOCK_STAR_OUT) continue;
      set_block(x, y, z, BLOCK_AIR);
      if (!quietly) spark_burst((x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + FIX_HALF, (z << FIX_SHIFT) + FIX_HALF, 0x9F9, 5, 2600, 5);
    }
    if (!quietly) sound_at(SFX_GATE_OPEN, gate_x[i] << FIX_SHIFT, GATE_Y << FIX_SHIFT, gate_z[i] << FIX_SHIFT, 230);
  }
}

/* After the first sun has woken: the stars burn, and when BARS_WAIT is over the bars go. */
static void bars_tick(void){
  if (!(HERE->suns & 2) || (HERE->flags & FLAG_BARS)) return;
  bars_since += 1;
  for (int i = 0; i < GATES && bars_since == BARS_WAIT / 2; ++i){
    int x = gate_x[i];
    int z = gate_z[i];
    if (world_get(x, GATE_Y, z) != BLOCK_STAR_OUT) continue;
    set_block(x, GATE_Y, z, BLOCK_STAR);
    spark_burst((x << FIX_SHIFT) + FIX_HALF, (GATE_Y << FIX_SHIFT) + FIX_HALF, (z << FIX_SHIFT) + FIX_HALF, 0x9F9, 26, 3800, 6);
    sound_at(SFX_BRITTLE_SING_1, x << FIX_SHIFT, GATE_Y << FIX_SHIFT, z << FIX_SHIFT, 230);
  }
  if (bars_since < BARS_WAIT) return;
  HERE->flags |= FLAG_BARS;
  open_bars(0);
}

/* Each bud in garden.sun is green. Loose crystals carried here and
 * replacement branches do not conduct from the hanging tree. */
static int sun_block(int x, int y, int z, int branch){
  int type = world_get(x, y, z);
  return type == BLOCK_STAR || ((type == BLOCK_CRYSTAL_GREEN || (branch && type == BLOCK_DEADWOOD)) && !edit_made(x,y,z));
}

/* The straight shoot can lift its rider. An instant sideways branch
 * must wait for room instead of trapping somebody inside solid root. */
static int bend_clear(int x, int y, int z){
  if (world_get(x,y,z) != BLOCK_AIR) return 0;
  int bx = x * FIX_ONE;
  int by = y * FIX_ONE;
  int bz = z * FIX_ONE;
  return pl.x + BODY_HALF <= bx || pl.x - BODY_HALF >= bx + FIX_ONE ||
         pl.z + BODY_HALF <= bz || pl.z - BODY_HALF >= bz + FIX_ONE ||
         pl.y + BODY_HEIGHT <= by || pl.y >= by + FIX_ONE;
}

/* A root that has been planted a little beside the right place, and comes up beside the sun,
 * bends over to it: a few more pieces of it, through free air, up to the nearest crystal.
 * Returns 1 if it gets there. */
#define FEELS 3                      /* blocks to either side */
#define FEELS_MOST 5                 /* pieces that it is long at the most */
static int root_bends(int x, int y, int z){
  int best = FEELS_MOST + 1;
  int to[3] = {0, 0, 0};
  for (int dy = -FEELS; dy <= FEELS; ++dy){
    for (int dz = -FEELS; dz <= FEELS; ++dz){
      for (int dx = -FEELS; dx <= FEELS; ++dx){
        int far = fx_abs(dx) + fx_abs(dy) + fx_abs(dz);
        if (far >= best || !sun_block(x + dx, y + dy, z + dz, 0)) continue;
        best = far;
        to[0] = x + dx;
        to[1] = y + dy;
        to[2] = z + dz;
      }
    }
  }
  if (best > FEELS_MOST) return 0;
  /* Plan the whole bend before growing it. A wall at the last step
   * must not leave a stub that blocks the next straight shoot. */
  int path[FEELS_MOST];
  int start_x = x;
  int start_y = y;
  int start_z = z;
  for (int step = 1; step < best; ++step){
    int d = to[1] != y ? (to[1] > y ? 4 : 5) : -1;
    for (int k = 0; k < 3; ++k){
      if (d >= 0 && bend_clear(x + dir_x[d], y + dir_y[d], z + dir_z[d])) break;
      d = k == 0 && to[0] != x ? (to[0] > x ? 0 : 1) : k == 1 && to[2] != z ? (to[2] > z ? 2 : 3) : -1;
    }
    if (d < 0) return 0;
    path[step] = d;
    x += dir_x[d];
    y += dir_y[d];
    z += dir_z[d];
  }
  x = start_x;
  y = start_y;
  z = start_z;
  for (int step = 1; step < best; ++step){
    int d = path[step];
    x += dir_x[d];
    y += dir_y[d];
    z += dir_z[d];
    set_passing(x, y, z, BLOCK_ROOT);
  }
  return 1;
}

/* A new shoot can wake a sun even after the original star was dug up. */
void underwood_root(int x, int y, int z){
  for (int r = 1; r < 4; ++r){
    if (HERE->suns >> r & 1) continue;
    struct Thing* sun = thing_find(THING_SUN, r);
    if (!sun) continue;
    int dx = x - (sun->x >> FIX_SHIFT);
    int dy = y - (sun->y >> FIX_SHIFT);
    int dz = z - (sun->z >> FIX_SHIFT);
    if (fx_abs(dx) > 8 || fx_abs(dy) > 8 || fx_abs(dz) > 8) continue;
    /* A dug-out star still has a sun mark and can receive a root. */
    if (fx_abs(dx) + fx_abs(dy) + fx_abs(dz) <= 1){
      realm_sun(r);
      return;
    }
    for (int i = 0; i < 6; ++i){
      if (!sun_block(x + dir_x[i], y + dir_y[i], z + dir_z[i], 1)) continue;
      realm_sun(r);
      return;
    }
    if (root_bends(x, y, z)){
      realm_sun(r);
      return;
    }
  }
}

/* The stump on the crown of the great stem stands farther below its sun than any root is
 * long, and from beside it one does not see that. This one goes on until it is there. */
#define STUMP_X 62
#define STUMP_Y 65
#define STUMP_Z 60
#define STUMP_NEAR 4                 /* blocks */
int underwood_root_longs(int x, int y, int z){
  return !(HERE->suns & 4) && fx_abs(x - STUMP_X) <= STUMP_NEAR && fx_abs(y - STUMP_Y) <= 1 && fx_abs(z - STUMP_Z) <= STUMP_NEAR;
}

/* ---- the queen ---- */

/* Restart the pose timer when changing attacks. */
static void queen_goes(int state){
  queen->state = (short)state;
  queen->timer = 0;
}

/* Towards a point, so fast at most; turning slowly. */
static void queen_flies(int x, int y, int z, int most, int ease){
  int dx = x - queen->x;
  int dy = y - queen->y;
  int dz = z - queen->z;
  int far = fx_max(fx_near_hypot(fx_near_hypot(dx, dz), dy), 1);
  int speed = fx_min(most, far >> 4);
  queen->vx += (fx_mul(fx_div(dx, far), speed) - queen->vx) >> ease;
  queen->vy += (fx_mul(fx_div(dy, far), speed) - queen->vy) >> ease;
  queen->vz += (fx_mul(fx_div(dz, far), speed) - queen->vz) >> ease;
  queen->x += queen->vx;
  queen->y += queen->vy;
  queen->z += queen->vz;
}

/* Turn towards a heading by at most so much. */
static void queen_turns(int yaw, int most){
  int by = ((yaw - queen->yaw + 2048) & ANGLE_MASK) - 2048;
  queen->yaw = (short)((queen->yaw + fx_clamp(by, -most, most)) & ANGLE_MASK);
}

/* Measure the gap to the middle of the player for contact damage. */
static int queen_far(void){
  return fx_near_hypot(fx_near_hypot(queen->x - pl.x, queen->z - pl.z), queen->y - pl.y - FIX_ONE);
}

/* Three free cells above the cap let her settle without clipping a roof. */
static int landing_clear(int x, int y, int z){
  if (y < CROWN_FLOOR - 1 || y > CROWN_FLOOR + 8) return 0;
  if (x == 124 && z == 121) return 0;   /* the lamp beside the heart */
  for (int h = 1; h < 4; ++h) if (world_get(x, y + h, z) != BLOCK_AIR) return 0;
  return 1;
}

/* Only search the garden by hand when the closest light is buried.
 * Use the same spherical reach as light_nearest. All columns lie within
 * the crown, well inside the map, and the ten heights are contiguous. */
static int other_bait(int* at){
  int best = BAIT_REACH * BAIT_REACH + 1;
  for (int dx = -BAIT_REACH; dx <= BAIT_REACH; ++dx){
    int x = (CROWN_X >> FIX_SHIFT) + dx;
    for (int dz = -BAIT_REACH; dz <= BAIT_REACH; ++dz){
      int z = (CROWN_Z >> FIX_SHIFT) + dz;
      int across = dx * dx + dz * dz;
      if (across >= best) continue;
      for (int y = CROWN_FLOOR - 1; y <= CROWN_FLOOR + 8; ++y){
        if (VOX(x, y, z) != BLOCK_GLOWCAP) continue;
        int dy = y - (CROWN_FLOOR + 1);
        int far = across + dy * dy;
        if (far >= best || !landing_clear(x, y, z)) continue;
        best = far;
        at[0] = x;
        at[1] = y;
        at[2] = z;
      }
    }
  }
  return best <= BAIT_REACH * BAIT_REACH;
}

/* Aim for the nearest exposed glowcap and remember its landing height. */
static int find_bait(void){
  int at[3];
  if (!light_nearest(BLOCK_GLOWCAP, 120, CROWN_FLOOR + 1, 120, BAIT_REACH, at)) return 0;
  if (!landing_clear(at[0], at[1], at[2]) && !other_bait(at)) return 0;
  queen->a = (at[0] << FIX_SHIFT) + FIX_HALF;
  queen->b = (at[1] + 1) << FIX_SHIFT;
  queen->c = (at[2] << FIX_SHIFT) + FIX_HALF;
  return 1;
}

/* How many pieces of root are there where she sits, or is going to? */
static int roots_at(int bx, int by, int bz){
  int roots = 0;
  for (int y = by - 1; y <= by + 2; ++y){
    for (int z = bz - 1; z <= bz + 1; ++z) for (int x = bx - 1; x <= bx + 1; ++x) roots += world_get(x, y, z) == BLOCK_ROOT;
  }
  return roots;
}

/* Has one shot up there since she has chosen the place? One that draws back meanwhile makes
 * room for the next. */
static int root_shoots(int bx, int by, int bz){
  int roots = roots_at(bx, by, bz);
  if (roots > roots_before) return 1;
  roots_before = roots;
  return 0;
}

/* The place of the light that she has chosen. */
static int shot_at_bait(void){ return root_shoots(queen->a >> FIX_SHIFT, queen->b >> FIX_SHIFT, queen->c >> FIX_SHIFT); }

/* Her dust falls on what is under her. */
static void queen_dust(int count){
  for (int i = 0; i < count; ++i){
    int a = fx_random(&g_seed, ANGLE_COUNT);
    int r = fx_random(&g_seed, 3 << FIX_SHIFT);
    spark(queen->x + fx_mul(fx_cos(a), r), queen->y, queen->z + fx_mul(fx_sin(a), r), queen->vx >> 1, -500, queen->vz >> 1, 0x7CD, 60 + fx_random(&g_seed, 40), 2);
  }
}

/* One star of the crystal, if nobody has taken it out. */
static void crown_star(int x, int z, int type){
  int now = world_get(x, STARS_Y, z);
  if ((now == BLOCK_STAR || now == BLOCK_STAR_OUT) && now != type) set_passing(x, STARS_Y, z, type);
}

/* So many of the three stars burn on each of the four sides. They are no changes of the
 * world: the number of catches is what the file remembers. */
static void crown_stars(int burning){
  int x = CROWN_X >> FIX_SHIFT;
  int z = CROWN_Z >> FIX_SHIFT;
  edit_begin();
  for (int i = 0; i < 3; ++i){
    int type = i < burning ? BLOCK_STAR : BLOCK_STAR_OUT;
    crown_star(x - 1 + i, z - STARS_OUT, type);
    crown_star(x - 1 + i, z + STARS_OUT, type);
    crown_star(x - STARS_OUT, z - 1 + i, type);
    crown_star(x + STARS_OUT, z - 1 + i, type);
  }
  edit_end();
}

/* The two windows of the crystal go, and whoever stands before one can walk in. */
static void crown_opens(int quietly){
  int x = CROWN_X >> FIX_SHIFT;
  for (int side = -STARS_OUT; side <= STARS_OUT; side += 2 * STARS_OUT){
    int z = (CROWN_Z >> FIX_SHIFT) + side;
    for (int y = CROWN_FLOOR; y < CROWN_FLOOR + 4; ++y){
      if (world_get(x, y, z) != BLOCK_GLASS) continue;
      set_passing(x, y, z, BLOCK_AIR);
      if (!quietly) spark_burst(CROWN_X, (y << FIX_SHIFT) + FIX_HALF, (z << FIX_SHIFT) + FIX_HALF, 0xCFC, 9, 2600, 5);
    }
  }
}

/* The light of a catch has come home: the next star burns, and the whole garden is a little
 * brighter for it. */
static void crown_answers(void){
  int y = (STARS_Y << FIX_SHIFT) + FIX_HALF;
  crown_stars(caught);
  air_crystal(GREEN, 100 + caught * 52);
  for (int i = 0; i < 4; ++i) spark_burst(CROWN_X + dir_x[i] * 3 * FIX_ONE, y, CROWN_Z + dir_z[i] * 3 * FIX_ONE, 0x9FE, 22, 4200, 6);
  sound_at(SFX_CALL_LAND, CROWN_X, y, CROWN_Z, 255);
  audio_effect(SFX_BELL_1 + caught * 2, 230);
  g_quake = fx_max(g_quake, 24);
}

/* The way home at the rim of the crown is no place to stumble into while she is fought. */
static void crown_way(int state){
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (t->kind == THING_EXIT && t->number == WORLD_ISLAND && t->y > (CROWN_FLOOR - 2) << FIX_SHIFT) t->state = (short)state;
  }
}

/* She gives all that is left at once: the crystal stands open, every cap of the garden shines
 * again, and so does the player's lamp. */
static void crown_wakes(void){
  int x = CROWN_X >> FIX_SHIFT;
  int z = CROWN_Z >> FIX_SHIFT;
  int r = CROWN_RADIUS >> FIX_SHIFT;
  crown_opens(0);
  air_crystal(GREEN, 256);
  for (int dz = -r; dz <= r; ++dz){
    for (int dx = -r; dx <= r; ++dx){
      for (int y = CROWN_FLOOR - 1; y <= CROWN_FLOOR + 2; ++y){
        if (world_get(x + dx, y, z + dz) == BLOCK_GLOWCAP_OUT) set_passing(x + dx, y, z + dz, BLOCK_GLOWCAP);
      }
    }
  }
  pl.lamp = lamp_full();
  for (int i = 0; i < 48; ++i){
    int a = i * (ANGLE_COUNT / 48);
    spark(CROWN_X + 3 * fx_cos(a), (CROWN_FLOOR + 1) << FIX_SHIFT, CROWN_Z + 3 * fx_sin(a), fx_cos(a) >> 3, 1500, fx_sin(a) >> 3, 0xBFE, 110, 7);
  }
  audio_moment(MOMENT_FOUND, WORLD_UNDERWOOD);
  g_quake = 60;
}

/* Save the final binding after the release animation. */
static void queen_calm(void){
  HERE->flags |= FLAG_CALM;
  fighting = 0;
  crown_way(EXIT_LEFT);
  queen_goes(Q_CALM);
  /* Dismiss only her own brood. A rider left on the lamp kept
   * drinking throughout the quiet that follows the third catch. */
  for (int i = 0; i < thing_count; ++i){
    struct Thing* d = &things[i];
    if (d->kind != THING_DIMLING || d->mark != queen->mark) continue;
    spark_burst(d->x,d->y,d->z,0xCE6,10,2600,4);
    d->kind = 0;
  }
  audio_music(MUSIC_UNDERWOOD);
  audio_layers(31);
  crown_wakes();
  sound_at(SFX_MOTH_CALL, queen->x, queen->y, queen->z, 255);
  save_write();
}

/* Resume the saved number of catches with a fresh approach. */
static void fight_begins(void){
  fighting = 1;
  crown_way(EXIT_SHUT);
  caught = (HERE->flags & CATCH_MASK) >> CATCH_SHIFT;
  dives = 0;
  queen_goes(caught == 3 ? Q_CAUGHT : Q_COME);
  audio_music(MUSIC_GREAT_UNDERWOOD);
  audio_layers(1);
  sound_at(SFX_MOTH_CALL, queen->x, queen->y, queen->z, 255);
  /* What the crystal had left goes up to her, and it is dark. */
  bright_before = g_lighting->crystal[GREEN];
  air_crystal(GREEN, 48 + caught * 52);
  for (int i = 0; i < 28; ++i){
    int a = i * (ANGLE_COUNT / 28);
    spark_fly(CROWN_X + 3 * fx_cos(a), ((STARS_Y - i % 5) << FIX_SHIFT) + FIX_HALF, CROWN_Z + 3 * fx_sin(a), queen->x, queen->y, queen->z, 0x9FE, 60 + i * 3);
  }
  g_quake = 40;
}

/* The dust of her wings sticks to the lamp of whoever she has struck, and runs off it, and as
 * long as it does the lamp does not fill again. */
#define DUSTED 420                   /* ticks */
static void dust_runs_off(void){
  if (!pl.burnt || g_ticks % 5) return;
  int x = pl.x + look_x + (look_z >> 1) + fx_random(&g_seed, 24000) - 12000;
  int z = pl.z + look_z - (look_x >> 1) + fx_random(&g_seed, 24000) - 12000;
  spark(x, pl.y + pl.eye - 30000, z, 0, -700, 0, 0x5CF, 34, 3);
}

/* What next, after she has flown round for a while. */
static void queen_chooses(void){
  if (find_bait()){
    roots_before = roots_at(queen->a >> FIX_SHIFT, queen->b >> FIX_SHIFT, queen->c >> FIX_SHIFT);
    /* In silence: her call says that she comes for the player, and nothing else. */
    queen_goes(Q_TO_BAIT);
  } else if (caught > 0 && fx_random(&g_seed, 3) == 0) queen_goes(Q_DUST);
  else {
    dives = 2 + caught;
    queen_goes(Q_AIM);
  }
}

/* Remember a completed catch before the next attack. The drink empties
 * the cap immediately, so loading cannot count the same light twice. */
static void bind_queen(void){
  caught += 1;
  HERE->flags = (HERE->flags & ~CATCH_MASK) | (caught << CATCH_SHIFT);
  int x = queen->a >> FIX_SHIFT;
  int y = (queen->b >> FIX_SHIFT) - 1;
  int z = queen->c >> FIX_SHIFT;
  if (world_get(x, y, z) == BLOCK_GLOWCAP) set_block(x, y, z, BLOCK_GLOWCAP_OUT);
  queen_goes(Q_CAUGHT);
  /* This is how long the great light flies (spark_call). */
  queen->d = 90 + 3 * (fx_near_hypot(fx_near_hypot(CROWN_X - queen->x, CROWN_Z - queen->z), ((STARS_Y + 2) << FIX_SHIFT) - queen->y) >> FIX_SHIFT);
  spark_call(queen->x, queen->y + FIX_ONE, queen->z, CROWN_X, (STARS_Y + 2) << FIX_SHIFT, CROWN_Z, 0x9FE);
  g_quake = 90;
  spark_burst(queen->x, queen->y + FIX_ONE, queen->z, 0xCFF, 70, 11000, 8);
  sound_at(SFX_MOTH_CALL, queen->x, queen->y, queen->z, 255);
  audio_effect(SFX_BREAK_CRYSTAL, 220);
  audio_layers(3);
  save_write();
}

/* Each attack has a distinct wind-up, followed by a committed movement. */
static void queen_tick(void){
  int t = queen->timer;
  /* The two escapes speed up the wingbeat as well as the attacks. */
  int beat = fighting ? 7-fx_min(2,caught) : 7;
  int in_crown = fx_near_hypot(pl.x - CROWN_X, pl.z - CROWN_Z) < CROWN_RADIUS && pl.y > (CROWN_FLOOR - 1) << FIX_SHIFT;
  queen->pose = (short)(POSE_MOTH_QUEEN_FLY + (g_ticks / beat) % POSES_MOTH_QUEEN_FLY);
  /* For the moment in which she strikes one's eyes are inside her: one sees past her then. */
  queen->model = (short)(queen_far() < INSIDE_HER ? -1 : MODEL_MOTH_QUEEN);
  if (queen->state != Q_CALM && queen->state != Q_DRINK && queen->state != Q_CAUGHT && g_ticks % (beat * POSES_MOTH_QUEEN_FLY) == 0){
    sound_at(SFX_MOTH_WING, queen->x, queen->y, queen->z, 220);
  }
  if (fighting) dust_runs_off();
  /* Whoever goes out, or down, has given up for now. */
  if (fighting && (pl.lost || pl.y < (CROWN_FLOOR - 8) << FIX_SHIFT)){
    fighting = 0;
    crown_way(EXIT_LEFT);
    if (pl.lost) HERE->lamp = 11;
    air_crystal(GREEN, bright_before);
    queen_goes(Q_ROAM);
    audio_music(MUSIC_UNDERWOOD);
    audio_layers(31);
  }
  if (queen->state == Q_ROAM){
    int a = g_ticks * 2 & ANGLE_MASK;
    int far = HERE->suns >> 1 & HERE->suns >> 2 & HERE->suns >> 3 & 1 ? 26 : 38;
    queen_flies(CROWN_X + fx_cos(a) * far, (92 << FIX_SHIFT) + fx_sin(a * 3) * 4, CROWN_Z + fx_sin(a) * far, 9000, 4);
    queen_turns((a + 1024) & ANGLE_MASK, 24);
    if (in_crown && !pl.lost && (HERE->suns & 14) == 14) fight_begins();
    return;
  }
  if (queen->state == Q_COME){
    queen_flies(CROWN_X, (CROWN_FLOOR + 14) << FIX_SHIFT, CROWN_Z, 12000, 4);
    queen_turns(fx_atan2(pl.z - queen->z, pl.x - queen->x), 40);
    if (t > 135) queen_goes(Q_CIRCLE);
    return;
  }
  if (queen->state == Q_CIRCLE){
    int a = (g_ticks * 9 + 700) & ANGLE_MASK;
    queen_flies(CROWN_X + fx_cos(a) * 12, ((CROWN_FLOOR + 9) << FIX_SHIFT) + fx_sin(a * 2) * 2, CROWN_Z + fx_sin(a) * 12, 13000, 3);
    queen_turns((a + 1024) & ANGLE_MASK, 60);
    if (g_ticks % 5 == 0) queen_dust(1);
    if (t > 170 - caught * 30) queen_chooses();
    return;
  }
  if (queen->state == Q_TO_BAIT){
    int above = t < 40 ? FIX_ONE * 5 : 0;
    if (world_get(queen->a >> FIX_SHIFT, (queen->b >> FIX_SHIFT) - 1, queen->c >> FIX_SHIFT) != BLOCK_GLOWCAP){
      queen_goes(Q_CIRCLE);
      return;
    }
    queen_flies(queen->a, queen->b + above, queen->c, 9000, 3);
    queen_turns(fx_atan2(queen->c - queen->z, queen->a - queen->x), 50);
    queen->pose = (short)(POSE_MOTH_QUEEN_LAND + (t / 9) % POSES_MOTH_QUEEN_LAND);
    if (t > 40 && fx_near_hypot(fx_near_hypot(queen->x - queen->a, queen->z - queen->c), queen->y - queen->b) < FIX_ONE / 2){
      queen->x = queen->a;
      queen->y = queen->b;
      queen->z = queen->c;
      queen->vx = 0;
      queen->vy = 0;
      queen->vz = 0;
      queen_goes(Q_DRINK);
    }
    if (t > 400) queen_goes(Q_CIRCLE);
    return;
  }
  if (queen->state == Q_DRINK){
    queen->pose = (short)(POSE_MOTH_QUEEN_EAT_LIGHT + (t / 20) % POSES_MOTH_QUEEN_EAT_LIGHT);
    if (t % 70 == 1) sound_at(SFX_QUEEN_DRINK, queen->x, queen->y, queen->z, 255);
    if (t % 6 == 0) spark(queen->x + fx_random(&g_seed, FIX_ONE) - FIX_HALF, queen->y, queen->z + fx_random(&g_seed, FIX_ONE) - FIX_HALF, 0, 900, 0, 0xDF8, 40, 4);
    if (world_get(queen->a >> FIX_SHIFT, (queen->b >> FIX_SHIFT) - 1, queen->c >> FIX_SHIFT) != BLOCK_GLOWCAP){
      queen_goes(Q_RISE);
      return;
    }
    if (t > 12 && shot_at_bait()){
      bind_queen();
      return;
    }
    if (t > 330 - caught * 60){
      /* Nobody has disturbed her. She is stronger for it, and wants the other light. */
      dives = 3 + caught;
      sim_eat(queen->a >> FIX_SHIFT, (queen->b >> FIX_SHIFT) - 1, queen->c >> FIX_SHIFT);
      if (world_get(queen->a >> FIX_SHIFT, (queen->b >> FIX_SHIFT) - 1, queen->c >> FIX_SHIFT) == BLOCK_LANTERN) set_block(queen->a >> FIX_SHIFT, (queen->b >> FIX_SHIFT) - 1, queen->c >> FIX_SHIFT, BLOCK_AIR);
      queen_goes(Q_RISE);
    }
    return;
  }
  if (queen->state == Q_CAUGHT){
    queen->pose = (short)(POSE_MOTH_QUEEN_WOUNDED + (t / 8) % POSES_MOTH_QUEEN_WOUNDED);
    if (t % 5 == 0) queen_dust(2);
    /* The light she loses goes back to where she has it from: a great one, and a swarm of
     * small ones after it. */
    if (t < 60 && t % 2 == 0){
      int from_x = queen->x + fx_random(&g_seed, 2 * FIX_ONE) - FIX_ONE;
      int from_z = queen->z + fx_random(&g_seed, 2 * FIX_ONE) - FIX_ONE;
      spark_fly(from_x, queen->y + FIX_ONE, from_z, CROWN_X, (STARS_Y + 2) << FIX_SHIFT, CROWN_Z, 0x9FE, queen->d - (t >> 1));
    }
    if (t == queen->d) crown_answers();
    if (caught >= 3){
      if (t > 150) queen_calm();
      return;
    }
    if (t % 40 == 20) sound_at(SFX_MOTH_WING, queen->x, queen->y, queen->z, 255);
    if (t < 260) return;
    /* She tears free, and whatever holds her breaks. */
    for (int y = -2; y < 4; ++y){
      for (int z = -3; z <= 3; ++z){
        for (int x = -3; x <= 3; ++x){
          int bx = (queen->x >> FIX_SHIFT) + x;
          int by = (queen->y >> FIX_SHIFT) + y;
          int bz = (queen->z >> FIX_SHIFT) + z;
          int type = world_get(bx, by, bz);
          if (type == BLOCK_ROOT) set_passing(bx, by, bz, BLOCK_AIR);
        }
      }
    }
    sim_eat(queen->a >> FIX_SHIFT, (queen->b >> FIX_SHIFT) - 1, queen->c >> FIX_SHIFT);
    spark_burst(queen->x, queen->y + FIX_ONE, queen->z, 0x7CD, 60, 9000, 5);
    if (queen_far() < 4 << FIX_SHIFT) player_hurt(FIX_ONE * 2, queen->x, queen->z, 12000);
    queen_goes(Q_RISE);
    /* And her cry calls the small ones. */
    for (int i = 0; i < 1 + caught; ++i){
      int a = i * 1365 + 300;
      struct Thing* d = thing_new(THING_DIMLING, CROWN_X + fx_cos(a) * 15, (CROWN_FLOOR + 3) << FIX_SHIFT, CROWN_Z + fx_sin(a) * 15);
      if (!d) continue;
      d->model = MODEL_DIMLING;
      d->mark = queen->mark;
      d->b = -1;
      d->d = fx_random(&g_seed, 4096);
    }
    return;
  }
  if (queen->state == Q_AIM){
    queen_flies(CROWN_X + ((queen->x - CROWN_X) >> 1), (CROWN_FLOOR + 8) << FIX_SHIFT, CROWN_Z + ((queen->z - CROWN_Z) >> 1), 5000, 3);
    queen_turns(fx_atan2(pl.z - queen->z, pl.x - queen->x), 90);
    queen->pose = (short)(POSE_MOTH_QUEEN_TURN + (t / 10) % POSES_MOTH_QUEEN_TURN);
    if (t == 1) sound_at(SFX_MOTH_CALL, queen->x, queen->y, queen->z, 180);
    if (t < 46) return;
    /* At where the player is about to be. */
    int dx = pl.x + pl.vx * 14 - queen->x;
    int dy = pl.y + 30000 - queen->y;
    int dz = pl.z + pl.vz * 14 - queen->z;
    int far = fx_max(fx_hypot(fx_hypot(dx, dz), dy), 1);
    queen->vx = fx_mul(fx_div(dx, far), 15500);
    queen->vy = fx_mul(fx_div(dy, far), 15500);
    queen->vz = fx_mul(fx_div(dz, far), 15500);
    queen_goes(Q_DIVE);
    sound_at(SFX_MOTH_WING, queen->x, queen->y, queen->z, 255);
    return;
  }
  if (queen->state == Q_DIVE){
    queen->x += queen->vx;
    queen->y += queen->vy;
    queen->z += queen->vz;
    queen->yaw = (short)fx_atan2(queen->vz, queen->vx);
    if (g_ticks % 3 == 0) queen_dust(1);
    if (queen_far() < 130000 && pl.hurt == 0 && !pl.safe){
      player_hurt(FIX_ONE * 7 / 2, queen->x - queen->vx * 8, queen->z - queen->vz * 8, 14000);
      pl.burnt = DUSTED;
    }
    int ahead_x = (queen->x + queen->vx * 5) >> FIX_SHIFT;
    int ahead_z = (queen->z + queen->vz * 5) >> FIX_SHIFT;
    int y = queen->y >> FIX_SHIFT;
    if (g_blocks[world_get(ahead_x, y, ahead_z)].flags & BF_SOLID){
      /* Into a stump. */
      queen_goes(Q_STUNNED);
      roots_before = roots_at(queen->x >> FIX_SHIFT, CROWN_FLOOR, queen->z >> FIX_SHIFT);
      g_quake = 30;
      queen_dust(14);
      sound_at(SFX_MOTH_DUST, queen->x, queen->y, queen->z, 255);
      return;
    }
    if (queen->y < (CROWN_FLOOR << FIX_SHIFT) + 30000 || t > 80) queen_goes(Q_RISE);
    return;
  }
  if (queen->state == Q_STUNNED){
    queen->pose = (short)(POSE_MOTH_QUEEN_WOUNDED + (t / 14) % POSES_MOTH_QUEEN_WOUNDED);
    if (queen->y > (CROWN_FLOOR << FIX_SHIFT) + 20000) queen->y -= 3000;
    if (root_shoots(queen->x >> FIX_SHIFT, CROWN_FLOOR, queen->z >> FIX_SHIFT)){
      queen->a = queen->x;
      queen->b = queen->y;
      queen->c = queen->z;
      bind_queen();
      return;
    }
    if (t > 120) queen_goes(Q_RISE);
    return;
  }
  if (queen->state == Q_RISE){
    queen_flies(queen->x + queen->vx * 10, (CROWN_FLOOR + 9) << FIX_SHIFT, queen->z + queen->vz * 10, 12000, 3);
    /* Not out of the crown. */
    queen->x = fx_clamp(queen->x, CROWN_X - CROWN_RADIUS, CROWN_X + CROWN_RADIUS);
    queen->z = fx_clamp(queen->z, CROWN_Z - CROWN_RADIUS, CROWN_Z + CROWN_RADIUS);
    if (t < 50) return;
    dives -= 1;
    queen_goes(dives > 0 ? Q_AIM : Q_CIRCLE);
    return;
  }
  if (queen->state == Q_DUST){
    queen_flies(pl.x, (CROWN_FLOOR + 10) << FIX_SHIFT, pl.z, 4200, 3);
    queen_turns(fx_atan2(pl.z - queen->z, pl.x - queen->x), 30);
    if (t == 1) sound_at(SFX_MOTH_DUST, queen->x, queen->y, queen->z, 255);
    if (t > 50){
      if (t % 60 == 51) sound_at(SFX_MOTH_DUST, queen->x, queen->y, queen->z, 255);
      if (t % 2) queen_dust(3);
      if (fx_near_hypot(pl.x - queen->x, pl.z - queen->z) < FIX_ONE * 7 / 2) player_hurt(900, 0, 0, 0);
    }
    if (t > 330) queen_goes(Q_CIRCLE);
    return;
  }
  /* Calm: down to a place beside the heart, and there she folds her wings. */
  int rest_x = CROWN_X + (9 << FIX_SHIFT);
  int rest_z = CROWN_Z + (3 << FIX_SHIFT);
  if (fx_near_hypot(queen->x - rest_x, queen->z - rest_z) > FIX_ONE || queen->y > (CROWN_FLOOR << FIX_SHIFT) + 20000){
    queen_flies(rest_x, CROWN_FLOOR << FIX_SHIFT, rest_z, 5000, 4);
    queen_turns(2048, 20);
  } else {
    queen->y = CROWN_FLOOR << FIX_SHIFT;
    queen->pose = (short)(POSE_MOTH_QUEEN_REST + (g_ticks / 70) % POSES_MOTH_QUEEN_REST);
  }
}

/* ---- begin, tick, heart ---- */

/* A block of the crown's garden, if nothing stands there. */
static void put_free(int x, int y, int z, int type){
  if (world_get(x, y, z) == BLOCK_AIR && (g_blocks[world_get(x, y - 1, z)].flags & BF_SOLID)) set_passing(x, y, z, type);
}

/* What one needs up here grows here. */
static void crown_garden(void){
  put_free(108, CROWN_FLOOR, 127, BLOCK_GLOWCAP);
  for (int x = 114; x <= 117; ++x) put_free(x, 80, 131, BLOCK_GLOWCAP);
  put_free(133, CROWN_FLOOR, 113, BLOCK_GLOWCAP);
  put_free(125, CROWN_FLOOR, 134, BLOCK_GLOWCAP);
  put_free(114, CROWN_FLOOR, 106, BLOCK_GLOWCAP);
}

/* The original bridge, the shed and the distant trays replenish even
 * after a player spent the last seed or took it into a different world. */
static void nurseries(void){
  sim_pod(54, 57, 189, 0);
  for (int x = 95; x <= 96; ++x) sim_pod(x, 51, 164, 5);
  for (int x = 71; x <= 73; ++x) sim_pod(x, 59, 193, 5);
  for (int i = 0; i < g_mark_count; ++i){
    struct Mark* m = &g_marks[i];
    if (m->kind != MARK_SIGNAL || m->p[0] != TRAY) continue;
    for (int dx = -1; dx <= 2; ++dx) for (int dz = -1; dz <= 0; ++dz)
      sim_pod((m->x >> FIX_SHIFT) + dx, m->y >> FIX_SHIFT, (m->z >> FIX_SHIFT) + dz, 5);
  }
}

/* A reload resumes the last completed binding and any opened gate. */
void underwood_begin(void){
  since = 0;
  caught = 0;
  nurseries();
  /* Before the first crossing it sleeps behind the south partition.
   * Once it has crossed, the ordinary mark is its burrow on reload. */
  struct Thing* g = thing_find(THING_GNAWER, 2);
  if (g && !(HERE->flags & FLAG_CROSSING)) g->z = SOUTH_BURROW_Z;
  fighting = 0;
  queen = NULL;
  for (int i = 0; i < g_mark_count; ++i){
    struct Mark* m = &g_marks[i];
    if (m->kind == MARK_SIGNAL && m->p[0] == CLEARING){
      light_add(m->x >> FIX_SHIFT,(m->y >> FIX_SHIFT)+5,m->z >> FIX_SHIFT,12,HUE_SUN);
    }
    if (m->kind != MARK_CREATURE || m->p[0] != 3) continue;
    queen = thing_new(THING_QUEEN, m->x, m->y, m->z);
    if (queen) queen->mark = m;
    if (!queen) break;
    queen->model = MODEL_MOTH_QUEEN;
    queen->state = HERE->flags & FLAG_CALM ? Q_CALM : Q_ROAM;
  }
  if ((HERE->suns & 14) == 14) open_door(1);
  lifting = 0;
  if (HERE->flags & FLAG_RETURN) for (int i = 0; i < RETURN_ROWS; ++i) lift_row(i,1);
  bars_since = 0;
  if (HERE->flags & FLAG_BARS) open_bars(1);
  if (!(HERE->flags & FLAG_CALM)) crown_garden();
  else crown_opens(1);
  crown_stars((HERE->flags & CATCH_MASK) >> CATCH_SHIFT);
  /* The one who sleeps in the heart sits. */
  for (int i = 0; i < thing_count; ++i){
    if (things[i].kind == THING_PROP && things[i].model == MODEL_GARDENER) things[i].pose = POSE_GARDENER_SIT;
  }
}

/* A single dimling has time to find the glowcap before the walker
 * closes to striking distance. Nearby light offers a second defence. */
static void first_eater(void){
  if (HERE->flags & FLAG_FIRST_EATER) return;
  int x = pl.x >> FIX_SHIFT;
  int z = pl.z >> FIX_SHIFT;
  if (x < 83 || x > 86 || z < 125 || z > 132 || pl.y >= 34 * FIX_ONE) return;
  struct Thing* d = thing_new(THING_DIMLING, 78 * FIX_ONE + FIX_HALF, 33 * FIX_ONE, 128 * FIX_ONE + FIX_HALF);
  if (!d) return;
  d->model = MODEL_DIMLING;
  HERE->flags |= FLAG_FIRST_EATER;
}

/* A knock in the far wall brings the sleeping digger across the lit
 * transverse hall. The ordinary noise response does all the digging. */
static void crossing(void){
  if (HERE->flags & FLAG_CROSSING) return;
  int x = pl.x >> FIX_SHIFT;
  int z = pl.z >> FIX_SHIFT;
  if (x < 146 || x > 163 || z < 85 || z > 95 || pl.y < 33 * FIX_ONE || pl.y >= 41 * FIX_ONE) return;
  struct Thing* g = thing_find(THING_GNAWER, 2);
  if (!g) return;
  HERE->flags |= FLAG_CROSSING;
  /* A player who already called it elsewhere has met it on their terms. */
  if (g->state || g->z != SOUTH_BURROW_Z || g->x != g->mark->x) return;
  noise(g->x, 36 * FIX_ONE, 85 * FIX_ONE, 200);
}

/* Replenish the beds and give the door time to announce its opening. */
void underwood_tick(void){
  if (g_ticks % (12 * TICKS) == 0) nurseries();
  first_eater();
  crossing();
  return_tick();
  bars_tick();
  if (queen) queen_tick();
  if ((HERE->suns & 14) == 14 && !(HERE->flags & FLAG_DOOR)){
    /* A little after the third sun, so that one sees it. */
    since += 1;
    if (since > 420){
      since = 0;
      HERE->flags |= FLAG_DOOR;
      open_door(0);
    }
  }
  if (fighting && g_ticks % 900 == 0) crown_garden();
}

/* Whoever touches the crystal at one of its sides is led round to the nearer window. */
#define AISLE 60000                  /* the way in is one block wide: so far to either side of its middle */
static int before_the_window(void){
  int aside = fx_abs(pl.x - CROWN_X);
  if (aside < AISLE || (aside < STARS_OUT * FIX_ONE && fx_abs(pl.z - CROWN_Z) < STARS_OUT * FIX_ONE)) return 1;
  int out = pl.z > CROWN_Z ? 4 * FIX_ONE : -4 * FIX_ONE;
  for (int i = 0; i < 7; ++i) spark_fly(pl.x, pl.y + FIX_ONE, pl.z, CROWN_X, (CROWN_FLOOR << FIX_SHIFT) + 80000, CROWN_Z + out, 0xBFD, 50 + i * 9);
  audio_effect(SFX_DROP_RISE, 150);
  return 0;
}

/* Save the upgraded pick together with the final sun. */
void underwood_heart(void){
  struct Thing* heart = thing_find(THING_HEART, 0);
  if (HERE->suns & 1) return;
  if ((HERE->suns & 14) != 14 || !(HERE->flags & FLAG_CALM)){
    if (heart) spark_burst(heart->x, heart->y + FIX_ONE * 3, heart->z, 0x4A3, 12, 2000, 3);
    audio_effect(SFX_LAMP_FADE, 160);
    return;
  }
  /* The one who gives the pick is to be seen face to face. */
  if (!before_the_window()) return;
  st.pick = fx_max(st.pick, 2);
  game_gift(ICON_PICK2, 420);
  realm_sun(0);
}

/* Slow flecks on a slant in the breaks above the stream. Keep the
 * gaps between pools of sunlight dark and let the branches occlude them. */
static void pollen(struct Frame* f){
  if (pl.y > 52*FIX_ONE || pl.x > 108*FIX_ONE || pl.z > 138*FIX_ONE) return;
  for (int i = 0; i < g_mark_count; ++i){
    struct Mark* m = &g_marks[i];
    if (m->kind != MARK_SIGNAL || m->p[0] != CLEARING) continue;
    if (fx_abs(pl.x-m->x) > 30*FIX_ONE || fx_abs(pl.z-m->z) > 30*FIX_ONE) continue;
    for (int j = 0; j < 24 && f->spots < SPOTS_MAX; ++j){
      int t = (j*47 + i*17 - g_ticks) & 1023;
      int a = g_ticks*5 + j*1733;
      struct Spot* s = &f->spot[f->spots++];
      s->x = m->x + fx_cos(a)*2 + t*180;
      s->y = m->y + t*870;
      s->z = m->z + fx_sin(a);
      s->size = (short)(3+j%4);
      s->colour = (short)(j%3 ? 0x9EF : 0xFFF);
      s->glow = 3;
      s->over = 0;
    }
  }
}

/* Centres of the two luminous forewing patches in models/moth_queen.py.
 * In half voxels (eighths of a block), each triple is left, up, forward.
 * The banked poses need different heights on the two sides. */
static short wing_eyes[POSES_MOTH_QUEEN][2][3] = {
  {{16,32,6},{-16,32,6}}, {{20,29,5},{-20,29,5}},   /* fly */
  {{20,23,5},{-20,23,5}}, {{18,15,5},{-18,15,5}},
  {{20,18,5},{-20,18,5}}, {{19,26,6},{-19,26,6}},
  {{17,34,2},{-17,34,2}}, {{19,22,4},{-19,22,4}}, {{20,19,5},{-20,19,5}},  /* land */
  {{20,21,7},{-20,21,7}}, {{18,21,8},{-18,21,8}}, {{20,19,7},{-20,19,7}},  /* drink */
  {{13,38,4},{-19,15,5}}, {{7,42,4},{-16,11,6}},  {{17,32,4},{-21,18,5}},  /* turn */
  {{21,10,5},{-19,15,5}}, {{21,10,5},{-19,14,6}},   /* wounded */
  {{8,36,-4},{-8,36,-4}}, {{8,35,-2},{-8,35,-2}}    /* rest */
};

/* Every star that burns on the crystal has a halo, before the face that it is in. */
static void star_halos(struct Frame* f){
  int burning = (HERE->flags & CATCH_MASK) >> CATCH_SHIFT;
  /* The newest one waits for its light. */
  if (queen && queen->state == Q_CAUGHT && queen->timer < queen->d) burning -= 1;
  for (int i = 0; i < burning; ++i){
    int along = (i - 1) << FIX_SHIFT;
    for (int side = 0; side < 4 && f->spots < SPOTS_MAX; ++side){
      struct Spot* s = &f->spot[f->spots++];
      s->x = CROWN_X + (dir_x[side] ? dir_x[side] * (STARS_OUT * FIX_ONE + 36000) : along);
      s->y = (STARS_Y << FIX_SHIFT) + FIX_HALF;
      s->z = CROWN_Z + (dir_z[side] ? dir_z[side] * (STARS_OUT * FIX_ONE + 36000) : along);
      s->size = (short)(26 + (fx_sin((g_ticks * 30 + i * 900) & ANGLE_MASK) >> 14));
      s->colour = 0xEFD;
      s->glow = 5;
      s->over = 0;
    }
  }
}

/* The flash of a catch, and the pair of wing lights in line with her current pose. */
#define FLASH 26                     /* ticks */
void underwood_draw(struct Frame* f){
  pollen(f);
  if (pl.y > (CROWN_FLOOR - 12) << FIX_SHIFT) star_halos(f);
  if (!queen || queen->pose < 0 || queen->pose >= POSES_MOTH_QUEEN || f->spots + 2 > SPOTS_MAX) return;
  /* The eyes on her wings shine: two rings that move in the dark. */
  if (queen->state == Q_CAUGHT && queen->timer < FLASH && f->spots + 3 <= SPOTS_MAX){
    /* The moment itself is a flash that nothing hides. */
    struct Spot* s = &f->spot[f->spots++];
    s->x = queen->x;
    s->y = queen->y + FIX_ONE;
    s->z = queen->z;
    s->size = (short)(40 + (FLASH - queen->timer) * 9);
    s->colour = 0xDFF;
    s->glow = (short)fx_max(1, 8 - queen->timer * 8 / FLASH);
    s->over = 1;
  }
  int stage = fighting ? fx_min(2,caught) : 0;
  int sn = fx_sin(queen->yaw);
  int cs = fx_cos(queen->yaw);
  for (int i = 0; i < 2; ++i){
    short* eye = wing_eyes[queen->pose][i];
    struct Spot* s = &f->spot[f->spots++];
    s->x = queen->x + ((sn*eye[0] + cs*eye[2]) >> 3);
    s->y = queen->y + eye[1]*(FIX_ONE/8);
    s->z = queen->z + ((sn*eye[2] - cs*eye[0]) >> 3);
    s->size = (short)(30+stage*10);
    /* Spots are BGR. The cool wing lights turn gold, then orange. */
    s->colour = (short)(queen->state == Q_CAUGHT ? 0x45F : stage == 2 ? 0x27F : stage ? 0x4DF : 0xCE6);
    s->glow = (short)(4+stage*2);
    s->over = 0;
  }
}
