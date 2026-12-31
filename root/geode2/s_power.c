/* What the hearts of the geodes give (sand.h): the green root and the violet bell, which the
 * player calls; and the gifts of the story's engine that the white and the blue heart are.
 * Lightning and the shade belong to the fight (s_fight.c), fire to whoever would be burnt.
 *
 * The root grows a block at a time from where one stands to where one looks: level it is a
 * bridge, upwards something to climb, downwards a way down. After half a minute it draws back
 * the way it came. It is no change of the world that would be remembered.
 *
 * The bell sends out a ring; whatever is worth something in the rock around answers and is seen
 * through it for a while. */
#include "game.h"
#include "sand.h"
#include "s_mob.h"

#define ROOT_LONG 18                 /* blocks */
#define ROOTS 3                      /* that may stand at the same time */
#define ROOT_CELLS 54                /* ROOTS * ROOT_LONG */
#define ROOT_PACE 2                  /* ticks for a block */
#define ROOT_STANDS 1800             /* ticks until it draws back */
#define ROOT_REST 45                 /* ticks between two of them */
#define STEEP 36000                  /* sine of the angle, 16.16, from which on it is no ramp any more but a ladder */
#define STEEP_DOWN 34000             /* the same for one that leads down */
struct Root {
  int age;                           /* 0: a free place */
  int count;                         /* blocks it is to have, and those that are there */
  int there;
  int back;                          /* 1: it draws back */
};
static struct Root roots[ROOTS];
static int root_cells[ROOT_CELLS];   /* x | z << 8 | y << 16, from the foot on */
static int root_rest;

#define RAMP_FROM 8000               /* 16.16: whoever looks up less than that wants a bridge */
#define RAMP_MORE 6500               /* the height of the eye over sixteen blocks */

/* What a root grows through. */
static int gives_way(int type){ return type == BLOCK_AIR || (g_blocks[type].flags & BF_LIQUID) || type == BLOCK_TUFT || type == BLOCK_FLOWERS || type == BLOCK_WEB; }

/* Call one. */
static void root_call(void){
  int at = 0;
  if (root_rest) return;
  for (int i = 0; i < ROOTS; ++i){
    if (!roots[i].age){
      at = i;
      break;
    }
    if (roots[i].age > roots[at].age) at = i;
  }
  struct Root* r = &roots[at];
  int* cells = root_cells + at * ROOT_LONG;
  /* The oldest one makes room. */
  for (int i = 0; i < r->there && r->age; ++i) if (world_get(cells[i] & 255, cells[i] >> 16, cells[i] >> 8 & 255) == BLOCK_ROOT) set_passing(cells[i] & 255, cells[i] >> 16, cells[i] >> 8 & 255, BLOCK_AIR);
  r->age = 0;
  int x = pl.x >> FIX_SHIFT;
  int y = (pl.y - 200) >> FIX_SHIFT;
  int z = pl.z >> FIX_SHIFT;
  int n = 0;
  if (look_y > STEEP || look_y < -STEEP_DOWN){
    /* Up, or down, right before one: along a wall if there is one. */
    int up = look_y > 0 ? 1 : -1;
    int d = fx_abs(look_x) > fx_abs(look_z) ? (look_x > 0 ? 0 : 1) : (look_z > 0 ? 2 : 3);
    x += dir_x[d];
    z += dir_z[d];
    if (up > 0) y += 1;
    while (n < ROOT_LONG && y > 1 && y < WORLD_H - 3 && gives_way(world_get(x, y, z))){
      cells[n++] = x | z << 8 | y << 16;
      y += up;
    }
  } else {
    /* A bridge, one block wide, in steps along whatever side is due; it follows the slope of
     * the look where that is worth a step. One looks from the head and goes on the feet: a ramp
     * rises by that much more, so that it comes out where one has looked and not below. */
    int fx = pl.x;
    int fz = pl.z;
    int fy = (y << FIX_SHIFT) + FIX_HALF;
    int flat = fx_max(fx_near_hypot(look_x, look_z), 4096);
    int dx = fx_div(look_x, flat) >> 2;
    int dz = fx_div(look_z, flat) >> 2;
    int rise = fx_div(look_y, flat);
    int dy = fx_clamp(rise > RAMP_FROM ? rise + RAMP_MORE : rise, -22000, 44000) >> 2;
    int lx = x;
    int lz = z;
    for (int k = 0; k < ROOT_LONG * 5 && n < ROOT_LONG; ++k){
      fx += dx;
      fz += dz;
      if (k > 3) fy += dy;
      int nx = fx >> FIX_SHIFT;
      int nz = fz >> FIX_SHIFT;
      int ny = fx_clamp(fy >> FIX_SHIFT, 2, WORLD_H - 4);
      if (nx == lx && nz == lz) continue;
      /* Corner to corner nobody can walk: the block beside comes first. */
      if (nx != lx && nz != lz && gives_way(world_get(nx, ny, lz)) && n < ROOT_LONG) cells[n++] = nx | lz << 8 | ny << 16;
      lx = nx;
      lz = nz;
      if (!gives_way(world_get(nx, ny, nz))){
        if (n) break;                /* it has arrived */
        continue;                    /* still the ground one stands on */
      }
      if (n < ROOT_LONG) cells[n++] = nx | nz << 8 | ny << 16;
    }
  }
  if (!n){
    audio_effect(SFX_ROOT_RETRACT, 110);
    return;
  }
  r->age = 1;
  r->count = n;
  r->there = 0;
  r->back = 0;
  root_rest = ROOT_REST;
  audio_effect(SFX_ROOT_GROW, 220);
}

/* Is somebody where a block of root wants to be? */
static int in_it(int cell){
  int x = (cell & 255) << FIX_SHIFT;
  int z = (cell >> 8 & 255) << FIX_SHIFT;
  int y = (cell >> 16) << FIX_SHIFT;
  return pl.x + BODY_HALF > x && pl.x - BODY_HALF < x + FIX_ONE && pl.z + BODY_HALF > z && pl.z - BODY_HALF < z + FIX_ONE && pl.y + BODY_HEIGHT > y && pl.y + 9000 < y + FIX_ONE;
}

static void roots_tick(void){
  if (root_rest > 0) root_rest -= 1;
  for (int i = 0; i < ROOTS; ++i){
    struct Root* r = &roots[i];
    if (!r->age) continue;
    int* cells = root_cells + i * ROOT_LONG;
    r->age += 1;
    if (r->age % ROOT_PACE) continue;
    if (!r->back && r->there < r->count){
      int c = cells[r->there];
      if (gives_way(world_get(c & 255, c >> 16, c >> 8 & 255)) && !in_it(c)){
        set_passing(c & 255, c >> 16, c >> 8 & 255, BLOCK_ROOT);
        spark(((c & 255) << FIX_SHIFT) + FIX_HALF, ((c >> 16) << FIX_SHIFT) + FIX_ONE, ((c >> 8 & 255) << FIX_SHIFT) + FIX_HALF, 0, 700, 0, 0x6EB, 22, 5);
        r->there += 1;
      } else if (r->age > 90) r->count = r->there;
      continue;
    }
    if (!r->back && r->age > ROOT_STANDS){
      r->back = 1;
      audio_effect(SFX_ROOT_RETRACT, 120);
    }
    if (!r->back) continue;
    r->there -= 1;
    if (r->there < 0){
      r->age = 0;
      continue;
    }
    int c = cells[r->there];
    if (world_get(c & 255, c >> 16, c >> 8 & 255) == BLOCK_ROOT) set_passing(c & 255, c >> 16, c >> 8 & 255, BLOCK_AIR);
  }
}

/* ---- the bell ---- */

#define BELL_REACH 20                /* blocks to every side */
#define BELL_SHOWS 480               /* ticks that one sees it */
#define BELL_REST 300
#define ANSWERS 72
struct Answer {
  int x;                             /* 16.16 */
  int y;
  int z;
  short colour;
  short far;                         /* blocks from where the bell was rung: when the ring gets there */
};
static struct Answer answers[ANSWERS];
static int answer_count;
static int bell_age;                 /* ticks since it was rung, 0: it was not */
static int bell_rest;

/* The colour in which a block answers the bell, or 0. */
static int answer_of(int type){
  if (type == BLOCK_COAL_ORE) return 0x777;
  if (type == BLOCK_COPPER_ORE) return 0x38F;
  if (type == BLOCK_IRON_ORE) return 0xCDF;
  if (type == BLOCK_LUMEN_ORE) return 0xFC7;
  if (type == BLOCK_STAR_ORE) return 0xFFE;
  if (type == BLOCK_DEWSTONE) return 0xFE8;
  if (type == BLOCK_CHEST) return 0x4CF;
  if (type == BLOCK_NEST) return 0xF4A;
  if (type == BLOCK_HEARTSTONE) return 0xFFF;
  return 0;
}

static void bell_call(void){
  int px = pl.x >> FIX_SHIFT;
  int py = pl.y >> FIX_SHIFT;
  int pz = pl.z >> FIX_SHIFT;
  if (bell_rest) return;
  bell_rest = BELL_REST;
  bell_age = 1;
  answer_count = 0;
  audio_effect(SFX_BELL_4, 230);
  hands_ring();
  noise(pl.x, pl.y, pl.z, 255);
  secret_call();
  /* From near to far, so that the nearest are there if there are too many. */
  for (int ring = 1; ring <= BELL_REACH && answer_count < ANSWERS; ++ring){
    for (int z = fx_max(pz - ring, 0); z <= fx_min(pz + ring, WORLD_W - 1); ++z){
      int side = fx_abs(z - pz) == ring;
      for (int x = px - ring; x <= px + ring; x += side ? 1 : ring * 2){
        if (x < 0 || x >= WORLD_W) continue;
        unsigned char* col = g_vox + (CELL(x, z) << COLUMN_SHIFT);
        for (int y = fx_max(py - BELL_REACH, 2); y <= fx_min(py + BELL_REACH, WORLD_H - 2) && answer_count < ANSWERS; ++y){
          int colour = answer_of(col[y]);
          if (!colour) continue;
          struct Answer* a = &answers[answer_count++];
          a->x = (x << FIX_SHIFT) + FIX_HALF;
          a->y = (y << FIX_SHIFT) + FIX_HALF;
          a->z = (z << FIX_SHIFT) + FIX_HALF;
          a->colour = (short)colour;
          a->far = (short)ring;
        }
      }
    }
  }
}

int bell_shows(void){ return bell_age > 14; }

/* ---- together ---- */

void power_tick(struct Input* in){
  /* The engine knows two of them by the names they have in the story. */
  st.gifts = GIFT_WARMTH | (power(HEART_WHITE) ? GIFT_KITE : 0) | (power(HEART_BLUE) || charm_worn(CHARM_TIDE) ? GIFT_BREATH : 0);
  if (!pl.lost){
    if ((in->pressed & IN_ROOT) && power(HEART_GREEN)) root_call();
    if ((in->pressed & IN_BELL) && power(HEART_VIOLET)) bell_call();
  }
  roots_tick();
  if (bell_rest > 0) bell_rest -= 1;
  if (bell_age && ++bell_age > BELL_SHOWS) bell_age = 0;
}

void power_draw(struct Frame* f){
  if (!bell_age) return;
  if (bell_age < 40){
    /* The ring itself. */
    for (int i = 0; i < 40 && f->spots < SPOTS_MAX; ++i){
      int a = i * (ANGLE_COUNT / 40);
      struct Spot* s = &f->spot[f->spots++];
      s->x = pl.x + fx_cos(a) / 2 * bell_age;
      s->y = pl.y + FIX_ONE;
      s->z = pl.z + fx_sin(a) / 2 * bell_age;
      s->size = 8;
      s->colour = 0xF8B;
      s->glow = (short)fx_max(7 - bell_age / 6, 1);
      s->over = 0;
    }
  }
  /* Whoever lives near is seen through the rock as well, and where they go. */
  for (int i = 0; i < MOBS && f->spots < SPOTS_MAX - 60; ++i){
    struct Mob* m = &mobs[i];
    int far = m->kind ? mob_far3(m) >> FIX_SHIFT : 99;
    if (far > BELL_REACH || bell_age < far * 2 || m->state == MS_DIES) continue;
    int peace = mob_kinds[m->kind].flags & MF_PEACE;
    mob_spot(f, m->x, m->y + mob_kinds[m->kind].height / 2, m->z, 9 + (fx_sin((g_ticks * 50 + i * 400) & ANGLE_MASK) >> 14), peace ? 0x9E9 : 0x44F, fx_clamp((BELL_SHOWS - bell_age) / 20, 1, 6));
    f->spot[f->spots - 1].over = 1;
  }
  for (int i = 0; i < answer_count && f->spots < SPOTS_MAX - 60; ++i){
    struct Answer* a = &answers[i];
    int age = bell_age - a->far * 2;
    if (age < 0) continue;
    int left = BELL_SHOWS - bell_age;
    struct Spot* s = &f->spot[f->spots++];
    s->x = a->x;
    s->y = a->y;
    s->z = a->z;
    s->size = (short)(age < 12 ? 22 - age : 10);
    s->colour = a->colour;
    s->glow = (short)fx_clamp(left / 20, 1, 6);
    s->over = 1;
  }
}

void power_shift(int dx, int dz){
  /* What of a root is no longer in the window is forgotten; the land will not remember it. */
  for (int i = 0; i < ROOTS; ++i){
    if (!roots[i].age) continue;
    int* cells = root_cells + i * ROOT_LONG;
    for (int k = 0; k < roots[i].count; ++k){
      int x = (cells[k] & 255) - dx;
      int z = (cells[k] >> 8 & 255) - dz;
      if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W){
        roots[i].count = k;
        roots[i].there = fx_min(roots[i].there, k);
        break;
      }
      cells[k] = x | z << 8 | (cells[k] >> 16) << 16;
    }
    if (!roots[i].count) roots[i].age = 0;
  }
  for (int i = 0; i < answer_count; ++i){
    answers[i].x -= dx << FIX_SHIFT;
    answers[i].z -= dz << FIX_SHIFT;
  }
}

void power_clear(void){
  for (int i = 0; i < ROOTS; ++i) roots[i].age = 0;
  bell_age = 0;
}
