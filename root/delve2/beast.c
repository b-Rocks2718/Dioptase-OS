/* Creatures: what they have in common. Noticing, going, turning, being struck, what signs do
 * to them, writing signs themselves, falling to pieces. What each kind wants, and how it
 * strikes, is in the files b_*.c; beast_think and beast_answers send it there. */
#include "game.h"
#include "body.h"
#include "figure.h"

struct Beast beasts[BEASTS_MAX];

/* fig, hp, radius, height, step, flies, speed, sees, heavy, great */
struct BeastKind g_beast[BEAST_KINDS] = {
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {FIG_DOG, 6, 100, 240, 134, 0, 6000, M(16), 1, 0},
  {FIG_PORRIDGE, 5, 100, 150, 60, 0, 1500, M(10), 0, 0},
  {FIG_BIRD, 2, 70, 90, 0, 1, 5200, M(18), 0, 0},
  {FIG_MOON, 9, 150, 340, 0, 1, 1800, M(22), 1, 0},
  {FIG_FISH, 4, 90, 150, 0, 1, 5600, M(15), 0, 0},
  {FIG_SOLDIER, 16, 110, 590, 60, 0, 2300, M(18), 3, 0},
  {FIG_HORSE, 18, 200, 500, 100, 0, 9000, M(24), 3, 0},
  {FIG_TREE, 24, 130, 1500, 0, 0, 0, M(9), 3, 0},
  {FIG_GUEST, 14, 90, 560, 60, 0, 5000, M(30), 3, 0},
  {FIG_GOWN, 12, 100, 600, 100, 1, 3000, M(14), 1, 0},
  {FIG_ANSWERER, 10, 90, 510, 100, 0, 1900, M(22), 1, 0},
  {FIG_BIGDOG, 90, 360, 900, 200, 0, 8000, M(60), 3, 1},
  {FIG_PRECENTOR, 90, 220, 1150, 60, 0, 1500, M(60), 3, 1},
  {FIG_BIGFISH, 100, 600, 900, 0, 1, 7000, M(90), 3, 1},
  {FIG_SUN, 100, 620, 1280, 0, 1, 5000, M(90), 3, 1},
  {FIG_MOTHER, 120, 300, 1500, 100, 0, 1900, M(60), 3, 1},
  {FIG_GOODDOG, 99, 90, 240, 134, 0, 6200, M(30), 1, 0},
  {FIG_VERGER, 99, 110, 560, 100, 0, 1300, M(12), 3, 0},
  {FIG_LAMPLIGHTER, 99, 80, 410, 100, 0, 1100, M(12), 3, 0},
};

int beast_number(struct Beast* b){
  for (int i = 0; i < BEASTS_MAX; ++i) if (&beasts[i] == b) return i;
  return -1;
}

/* Material chips, deflected-blow rings, crack embers, and returning end-glints.
 * All cosmetic FX use their own PRNG (hit_seed), never g_seed, so combat simulations
 * and recordings stay bit-identical seed for seed. */
static unsigned hit_seed = 0x7E31A5C9u;

/* Advance the cosmetic hit-FX PRNG (never g_seed) and return an integer in [0, n - 1]. */
static int hrand(int n){
  hit_seed = hit_seed * 1664525u + 1013904223u;
  return n > 0 ? (int)((hit_seed >> 16) % (unsigned)n) : 0;
}

/* Per-creature cosmetic hit/wound/end state (parallel to beasts[], zero gameplay effect). */
struct HitFX {
  short hit_flash;                   /* ticks of bright flash ONLY on accepted blows */
  short recoil;                      /* ticks of visual recoil jerk away from blow */
  short recoil_yaw;                  /* direction pushed toward (65536 = turn) */
  short crack_ring;                  /* ticks of fracture flash on 2/3 or 1/3 crossing */
  unsigned char stage_was;           /* 0 unhurt, 1 <=2/3 hp, 2 <=1/3 hp */
  unsigned char dead_burst;          /* 1 once death rubble has scattered */
};
static struct HitFX hitfx[BEASTS_MAX];

#define CHIPS 64
#define CHIP_LIFE 420
#define CHIP_DEAD_LIFE 720
/* One flying material chip or drifting crack ember in the circular chips[] pool. */
struct Chip {
  int x;
  int y;
  int z;
  int floor;
  int vx;
  int vy;
  int vz;
  short left;
  short size;
  short colour;
  short glow;                        /* 0 opaque dust/rubble chunk, 1 glowing crack ember */
};
static struct Chip chips[CHIPS];
static int chip_next;

#define DEFLECTS 12
/* One brief impact ring marking an armoured or deflected blow. */
struct Deflect {
  int x;
  int y;
  int z;
  short left;
  short whole;
  short colour;
  short size;
};
static struct Deflect deflects[DEFLECTS];

#define GLINTS 8
/* A crystal glint (kill) or warm gold glint (calm) arcing back to the player to say "over". */
struct Glint {
  int sx;
  int sy;
  int sz;
  short age;
  short whole;
  short colour;
  short spare;
};
static struct Glint glints[GLINTS];

/* Material chunk colours (0x0BGR): stone, oat-porridge, slate, porcelain, shell, wood, cloth, crystal. */
static int beast_chip_colour(int kind){
  static short tint[BEAST_KINDS] = {
    0, 0x9AA, 0x8CE, 0x988, 0xEDC, 0xDC8, 0x9AA, 0x57A, 0x468,
    0xCDE, 0xB9B, 0xA86, 0x89A, 0xB89, 0xEC7, 0x5FE, 0x9AE,
    0x9AA, 0x9AA, 0x9AA
  };
  return kind > 0 && kind < BEAST_KINDS ? tint[kind] : 0x9AA;
}

/* Core crack glow colour (0x0BGR) shown when wounded at <=2/3 and <=1/3 strength. */
static int beast_crack_colour(int kind){
  static short glow[BEAST_KINDS] = {
    0, 0x39F, 0x4BF, 0x6BF, 0xFD8, 0xEC7, 0x49F, 0x38E, 0x3AF,
    0x8DF, 0xB7E, 0x9BF, 0x4FE, 0xD7F, 0xFE6, 0x4FE, 0x8AE,
    0x39F, 0x39F, 0x39F
  };
  return kind > 0 && kind < BEAST_KINDS ? glow[kind] : 0x39F;
}

extern int g_sound_at[3];
extern int g_sound_has;

/* Play a creature's hurt sound with the same 3D distance/pan attenuation as sound_at(),
 * without altering the voluntary-action hearing cues tracked by combat trials. */
static void hurt_sound(int effect, int x, int y, int z, int loud){
  int far = fx_near_hypot(fx_near_hypot(x - pl.m.x, y - pl.m.y), z - pl.m.z) >> 14;
  if (!effect || far > 150) return;
  g_sound_at[0] = x;
  g_sound_at[1] = y;
  g_sound_at[2] = z;
  g_sound_has = 1;
  audio_effect(effect, loud * (150 - far) / 150 * (150 - far) / 150);
  g_sound_has = 0;
}

/* Kind-specific hurt sound when a creature does not already play one inside *_armour(). */
static int beast_hurt_sfx(struct Beast* b){
  switch (b->kind){
  case BEAST_DOG:      return SFX_DOG_WHINE;
  case BEAST_PORRIDGE: return SFX_PORRIDGE_SPLASH;
  case BEAST_BIRD:     return SFX_BIRD_HURT;
  case BEAST_FISH:     return SFX_FISH_HURT;
  case BEAST_TREE:     return SFX_TREE_HURT;
  case BEAST_GUEST:    return SFX_GUEST_SCRAPE;
  case BEAST_GOWN:     return SFX_GOWN_CLOTH;
  case BEAST_ANSWERER: return SFX_ORDER_HURT;
  case BEAST_HORSE:    return SFX_HORSE_HURT;
  default:             return 0;     /* armoured kinds already play SFX_*_HURT in *_armour */
  }
}

/* Queue a short-lived impact ring for a deflected or absorbed blow, reusing the oldest slot if full. */
static void deflect_add(int x, int y, int z, int colour, int size, int life){
  int slot = 0;
  for (int i = 0; i < DEFLECTS; ++i){
    if (!deflects[i].left){ slot = i; break; }
    if (deflects[i].left < deflects[slot].left) slot = i;
  }
  deflects[slot].x = x;
  deflects[slot].y = y;
  deflects[slot].z = z;
  deflects[slot].left = (short)life;
  deflects[slot].whole = (short)life;
  deflects[slot].colour = (short)colour;
  deflects[slot].size = (short)size;
}

/* Launch an arcing completion glint from (x, y, z) toward the player on defeat or calm. */
static void glint_add(int x, int y, int z, int colour, int life){
  int slot = 0;
  for (int i = 0; i < GLINTS; ++i){
    if (!glints[i].whole){ slot = i; break; }
    if (glints[i].age > glints[slot].age) slot = i;
  }
  glints[slot].sx = x;
  glints[slot].sy = y;
  glints[slot].sz = z;
  glints[slot].age = 0;
  glints[slot].whole = (short)life;
  glints[slot].colour = (short)colour;
}

/* A colour in the light that falls on a place (a luxel), and so many sixteenths of that: no two
 * chips are alike. */
static int chip_lit(int colour, unsigned lux, int part){
  int out = 0;
  for (int k = 0; k < 3; ++k){
    int light = fx_min((int)(lux >> (1 + 10 * k) & 511) + 40, 330);
    out |= fx_min((colour >> (4 * k) & 15) * light * part >> 12, 15) << (4 * k);
  }
  return out;
}

/* Throw material fragments outward from an impact or death collapse. */
static void chip_off(struct Beast* b, int x, int y, int z, int count, int life, int big){
  int yaw = fx_atan2(y - b->m.y, x - b->m.x);
  int radius = FROM_UNITS(b->m.radius * b->scale >> 8);
  int h = FROM_UNITS(b->m.height * b->scale >> 8);
  int col = beast_chip_colour(b->kind);
  unsigned lux = draw_light_at(b->m.x, b->m.y, b->m.z, b->zone);
  for (int i = 0; i < count; ++i){
    int spread = count > 5 ? (i * (65536 / count) + hrand(4096)) : (yaw + (i & 1 ? 6800 : -6800) + hrand(6400) - 3200);
    int a = spread & ANGLE_MASK;
    int spd = (big ? 2100 : 1550) + hrand(big ? 1600 : 1200);
    struct Chip* c = &chips[chip_next];
    chip_next = (chip_next + 1) % CHIPS;
    c->x = b->m.x + BYDIR(radius * (count > 5 ? 6 : 9) / 10, fx_cos(a));
    c->y = b->m.y + BYDIR(radius * (count > 5 ? 6 : 9) / 10, fx_sin(a));
    c->z = b->m.z + fx_clamp(z - b->m.z, h / 4, fx_max(h, CM(40)));
    c->vx = BYDIR(spd, fx_cos(a));
    c->vy = BYDIR(spd, fx_sin(a));
    c->vz = (big ? 3200 : 2500) + hrand(1800);
    c->floor = clip_floor(c->x + c->vx * 16, c->y + c->vy * 16, c->z + CM(30), 12 * 256);
    c->left = (short)(c->floor == CLIP_NONE ? 40 : life);
    c->size = (short)((big ? 9 : 6) + hrand(big ? 14 : 9));
    c->colour = (short)chip_lit(col, lux, 10 + hrand(7));
    c->glow = 0;
  }
}

/* Spawn a single drifting glowing spark/ember from a wounded creature's fracture (or calm aura). */
static void ember_add(int x, int y, int z, int vz, int size, int life, int colour){
  struct Chip* c = &chips[chip_next];
  chip_next = (chip_next + 1) % CHIPS;
  c->x = x;
  c->y = y;
  c->z = z;
  c->floor = -0x3FFFFFFF;
  c->vx = hrand(500) - 250;
  c->vy = hrand(500) - 250;
  c->vz = vz;
  c->left = (short)life;
  c->size = (short)size;
  c->colour = (short)colour;
  c->glow = 1;
}

/* Rest on the ground without adding bodies to the collision pass. */
static void chips_tick(void){
  for (int i = 0; i < CHIPS; ++i){
    struct Chip* c = &chips[i];
    if (!c->left) continue;
    --c->left;
    if (c->glow){
      c->x += c->vx;
      c->y += c->vy;
      c->z += c->vz;
      continue;
    }
    if (c->z <= c->floor + CM(5)) continue;
    c->x += c->vx;
    c->y += c->vy;
    c->vz -= GRAVITY;
    c->z = fx_max(c->floor + CM(5), c->z + c->vz);
  }
  for (int i = 0; i < DEFLECTS; ++i){
    if (deflects[i].left) deflects[i].left -= 1;
  }
  for (int i = 0; i < GLINTS; ++i){
    if (!glints[i].whole) continue;
    if (++glints[i].age >= glints[i].whole) glints[i].whole = 0;
  }
}

/* Region coordinates are local, including any chips left by a fight. */
void beasts_clear(void){
  chip_next = 0;
  for (int i = 0; i < CHIPS; ++i) chips[i].left = 0;
  for (int i = 0; i < DEFLECTS; ++i) deflects[i].left = 0;
  for (int i = 0; i < GLINTS; ++i) glints[i].whole = 0;
  for (int i = 0; i < BEASTS_MAX; ++i){
    hitfx[i].hit_flash = 0;
    hitfx[i].recoil = 0;
    hitfx[i].crack_ring = 0;
    hitfx[i].stage_was = 0;
    hitfx[i].dead_burst = 0;
  }
  /* Soldier and guard share animation and tag numbers. Switch both drawing
   * and tag lookup together, and put the ordinary model back on exit. */
  g_beast[BEAST_SOLDIER].fig = st.region == REGION_HALLS ? FIG_GUARD : FIG_SOLDIER;
  for (int i = 0; i < BEASTS_MAX; ++i) beasts[i].kind = BEAST_NONE;
}

/* Allocate and initialize a creature of `kind` in beasts[], clearing its parallel hitFX slot; returns NULL if full. */
struct Beast* beast_new(int kind, int x, int y, int z, int yaw, int thing){
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    struct BeastKind* k = &g_beast[kind];
    if (b->kind) continue;
    int* a = (int*)b;
    for (int j = 0; j < (int)(sizeof(struct Beast) / 4); ++j) a[j] = 0;
    b->kind = (short)kind;
    b->m.x = b->px = b->home_x = x;
    b->m.y = b->py = b->home_y = y;
    b->m.z = b->pz = b->home_z = z + 600;
    b->m.radius = k->radius;
    b->m.height = k->height;
    b->m.step = k->step;
    b->yaw = yaw & ANGLE_MASK;
    b->thing = (short)thing;
    b->hp = b->hp_most = k->hp;
    b->scale = 256;
    b->sign = SIGN_NONE;
    b->sign2 = SIGN_NONE;
    b->seen_ago = 100000;
    b->anim_rate = 16;
    b->zone = (short)region_zone(x, y, z + 40000, -1, 0);
    hitfx[i].hit_flash = 0;
    hitfx[i].recoil = 0;
    hitfx[i].crack_ring = 0;
    hitfx[i].stage_was = 0;
    hitfx[i].dead_burst = 0;
    beast_begin(b);
    return b;
  }
  return NULL;
}

/* Return the first active creature of `kind` in beasts[], or NULL if none exists. */
struct Beast* beast_find(int kind){
  for (int i = 0; i < BEASTS_MAX; ++i) if (beasts[i].kind == kind) return &beasts[i];
  return NULL;
}

void beast_mood(struct Beast* b, int mood){
  b->mood = (short)mood;
  b->timer = 0;
}

void beast_anim(struct Beast* b, int anim, int rate){
  if (b->anim != anim){
    b->anim = (short)anim;
    b->anim_at = 0;
  }
  b->anim_rate = (short)rate;
}

int beast_anim_over(struct Beast* b){
  struct FigAnim* a = figure_anim(g_beast[b->kind].fig, b->anim);
  return !a || b->anim_at >= a->count * a->ticks * 16;
}

int beast_event(struct Beast* b, int k){
  struct FigAnim* a = figure_anim(g_beast[b->kind].fig, b->anim);
  if (!a || a->event[k] < 0) return 0;
  int at = a->event[k] * a->ticks * 16;
  int now = b->anim_at;
  int whole = a->count * a->ticks * 16;
  if ((a->flags & ANIM_LOOP) && whole) now %= whole;
  return now >= at && now < at + b->anim_rate;
}

int beast_far(struct Beast* b){ return fx_near_hypot(fx_hypot(pl.m.x - b->m.x, pl.m.y - b->m.y), (pl.m.z - b->m.z) / 2); }

int beast_angle(struct Beast* b){ return fx_turn(b->yaw, fx_atan2(pl.m.y - b->m.y, pl.m.x - b->m.x)); }

void beast_turn(struct Beast* b, int yaw, int most){
  if (b->slowed || b->aged) most = most / 2;
  b->yaw = (b->yaw + fx_clamp(fx_turn(b->yaw, yaw), -most, most)) & ANGLE_MASK;
}

void beast_face(struct Beast* b, int most){ beast_turn(b, fx_atan2(pl.m.y - b->m.y, pl.m.x - b->m.x), most); }

/* Seconds without a look at the player after which one forgets them. */
int beast_notices(struct Beast* b){
  int eye[3];
  int at[3];
  struct BeastKind* k = &g_beast[b->kind];
  b->seen_ago += 1;
  b->sees = 0;
  if (!player_noticed() || b->blind) return 0;
  int far = beast_far(b);
  int reach = k->sees;
  /* The light one carries is seen, and in the dark one is not. */
  if (pl.crouch) reach = reach * 2 / 3;
  if (pl.glow) reach = reach * 3 / 2;
  if (b->mood == MOOD_HUNT || b->mood == MOOD_WIND) reach = reach * 3 / 2;
  if (far > reach) return 0;
  if (b->mood == MOOD_REST && fx_abs(beast_angle(b)) > 14500 && far > M(4)) return 0;
  if ((g_ticks + b->thing) % 5 && b->seen_ago < 5){
    /* As a moment ago. */
    b->sees = 1;
    return 1;
  }
  eye[0] = b->m.x;
  eye[1] = b->m.y;
  eye[2] = b->m.z + FROM_UNITS(b->m.height) * 3 / 4;
  at[0] = pl.m.x;
  at[1] = pl.m.y;
  at[2] = player_z(pl.eye - 9000);
  if (!clip_sees(eye, at)) return 0;
  b->sees = 1;
  b->seen_ago = 0;
  b->seen_x = pl.m.x;
  b->seen_y = pl.m.y;
  b->seen_z = pl.m.z;
  return 1;
}

void beast_stop(struct Beast* b){
  b->m.vx = b->m.vx * 3 / 4;
  b->m.vy = b->m.vy * 3 / 4;
  if (g_beast[b->kind].flies) b->m.vz = b->m.vz * 7 / 8;
}

/* A speed towards a place, straight. */
static void head_for(struct Beast* b, int x, int y, int z, int speed){
  int dx = x - b->m.x;
  int dy = y - b->m.y;
  int far = fx_max(fx_hypot(dx, dy), 1);
  if (b->slowed || b->aged) speed = speed * 3 / 5;
  if (b->frozen) speed = 0;
  int vx = fx_mul(fx_div(dx, far), speed);
  int vy = fx_mul(fx_div(dy, far), speed);
  if (far < speed * 3){
    vx = dx / 4;
    vy = dy / 4;
  }
  int how = b->m.ground || g_beast[b->kind].flies ? 6 : 24;
  b->m.vx += (vx - b->m.vx) / how;
  b->m.vy += (vy - b->m.vy) / how;
  if (g_beast[b->kind].flies) b->m.vz += (fx_clamp((z - b->m.z) / 12, -speed, speed) - b->m.vz) / 8;
}

void beast_go(struct Beast* b, int x, int y, int z, int speed){
  /* Towards the player round corners by the net; else straight. Those that fly take the net
   * only when a wall is between. */
  int to_player = fx_near_hypot(x - pl.m.x, y - pl.m.y) < M(2);
  if (to_player && !b->sees){
    int node = way_node(b->m.x, b->m.y, b->m.z);
    int nx;
    int ny;
    int nz;
    if (way_to_player(node, &nx, &ny, &nz)){
      /* One place further, so that it does not wait for each. */
      int next = way_node(nx, ny, nz);
      int x2;
      int y2;
      int z2;
      if (way_to_player(next, &x2, &y2, &z2)){
        nx = (nx + x2) / 2;
        ny = (ny + y2) / 2;
      }
      x = nx;
      y = ny;
      z = nz + (g_beast[b->kind].flies ? CM(120) : 0);
    }
  }
  head_for(b, x, y, z, speed);
  if (b->m.ground && b->m.wall && g_beast[b->kind].step > 80 && !g_beast[b->kind].flies && fx_near_hypot(b->m.vx, b->m.vy) < speed / 3 && b->mood == MOOD_HUNT && (g_ticks & 31) == 0){
    /* Something low is in the way: a leap. */
    b->m.vz = 6400;
    b->m.ground = 0;
  }
}

int beast_strikes(struct Beast* b, int reach, int half_angle, int quarters, int push){
  int far = fx_hypot(pl.m.x - b->m.x, pl.m.y - b->m.y) - FROM_UNITS(b->m.radius * b->scale >> 8);
  int up = player_low() - b->m.z;
  if (far > reach || fx_abs(beast_angle(b)) > half_angle) return 0;
  if (up > FROM_UNITS(b->m.height * b->scale >> 8) + CM(20) || up < -CM(150)) return 0;
  if (pl.burning) b->burning = 120;
  return player_hurt(b->aged ? (quarters + 1) / 2 : quarters, b->m.x, b->m.y, push);
}

void beast_spot(struct Beast* b, int tag, int* at, int* dir){
  int p[3];
  int d[3];
  struct FigAnim* a = figure_anim(g_beast[b->kind].fig, b->anim);
  int pose = a ? a->frame + fx_min(b->anim_at / (a->ticks * 16), a->count - 1) : 0;
  if (a && (a->flags & ANIM_LOOP)) pose = a->frame + b->anim_at / (a->ticks * 16) % a->count;
  figure_spot(g_beast[b->kind].fig, pose, tag, p, d);
  int c = fx_cos(b->yaw);
  int s = fx_sin(b->yaw);
  for (int i = 0; i < 3; ++i) p[i] = FROM_UNITS(p[i] * b->scale >> 8);
  at[0] = b->m.x + BYDIR(p[0], c) - BYDIR(p[1], s);
  at[1] = b->m.y + BYDIR(p[0], s) + BYDIR(p[1], c);
  at[2] = b->m.z + p[2];
  dir[0] = (d[0] * c - d[1] * s) >> 14;
  dir[1] = (d[0] * s + d[1] * c) >> 14;
  dir[2] = d[2];
}

/* ---- Harm ---- */

void beast_kill(struct Beast* b){
  if (b->mood == MOOD_DEAD) return;
  int idx = beast_number(b);
  beast_mood(b, MOOD_DEAD);
  b->sign = SIGN_NONE;
  b->hp = 0;
  b->frozen = 0;
  b->stunned = 0;
  b->asleep = 0;
  /* Unmistakable defeated break: scatter a lasting pile of material chunks and send a crystal glint home. */
  if (idx >= 0 && !hitfx[idx].dead_burst){
    int mid = b->m.z + FROM_UNITS(b->m.height * b->scale >> 9);
    hitfx[idx].dead_burst = 1;
    chip_off(b, b->m.x, b->m.y, mid, g_beast[b->kind].great ? 14 : 10, CHIP_DEAD_LIFE, 1);
    deflect_add(b->m.x, b->m.y, mid, beast_crack_colour(b->kind), g_beast[b->kind].great ? 160 : 90, 22);
    glint_add(b->m.x, b->m.y, mid, 0x9FE, 48);
  }
  if (b->thing >= 0 && g_region.things[b->thing].kind == THING_BEAST){
    if (g_region.things[b->thing].p[5]) thing_state(b->thing, 1);
    tell_all(g_region.things[b->thing].target, 1);
  }
  realm_beast(b, BEAST_DIED);
}

void beast_calm(struct Beast* b){
  if (b->mood == MOOD_CALM || b->mood == MOOD_DEAD) return;
  int mid = b->m.z + FROM_UNITS(b->m.height * b->scale >> 9);
  beast_mood(b, MOOD_CALM);
  b->sign = SIGN_NONE;
  b->burning = 0;
  b->asleep = 0;
  st.kind |= 1 << b->kind;
  audio_moment(MOMENT_KIND, 0);
  ring_burst(b->m.x, b->m.y, mid, 0x4CF, 420);
  /* Warm golden glint drifting back to the player says "settled in peace". */
  glint_add(b->m.x, b->m.y, mid, 0x4CF, 58);
  if (b->thing >= 0 && g_region.things[b->thing].kind == THING_BEAST){
    if (g_region.things[b->thing].p[5]) thing_state(b->thing, 2);
    tell_all(g_region.things[b->thing].target, 1);
  }
  realm_beast(b, BEAST_CALMED);
}

int g_hit_felt;

void beast_hurt(struct Beast* b, int blows, int x, int y, int z){
  /* The companion's mind reverses this effect, then shakes itself.
   * It never loses health, even when another blow lands mid-shake. */
  if (b->kind == BEAST_GOODDOG && !b->burst && !b->p[5]){
    b->burst = 1;
    sound_at(SFX_DOG_WHINE, b->m.x, b->m.y, b->m.z, 195);
  }
  if (b->mood == MOOD_DEAD || b->kind >= BEAST_GOODDOG) return;
  if (b->mood == MOOD_CALM){
    /* Calm creatures shrug off stray blows with a soft dry ring, no flash, no jerk. */
    deflect_add(x, y, z, 0x79A, 38, 12);
    sound_at(SFX_SPARK_STONE, x, y, z, 95);
    return;
  }
  int idx = beast_number(b);
  /* A blow at somebody frozen, asleep or lying open counts more. */
  int most = b->frozen ? 3 : b->asleep ? 3 : b->opened || b->stunned ? 2 : 1;
  blows *= most;
  g_hit_felt = 0;
  blows = beast_armour(b, blows, x, y, z);
  if (b->frozen && blows > 2 && !g_beast[b->kind].great){
    b->frozen = 0;
    sound_at(SFX_ICE_SHATTER, b->m.x, b->m.y, b->m.z, 220);
    dust_burst(b->m.x, b->m.y, b->m.z + 50000, 0xFEB, 26, 4200);
  }
  if (b->asleep) b->asleep = 0;
  b->flash = 8;
  if (blows <= 0 && !g_hit_felt){
    /* Rejected blow: dry grey deflect ring + 2 dry sparks + dull clink; NO white flash, NO jerk! */
    deflect_add(x, y, z, 0x89A, 46, 12);
    for (int q = 0; q < 2; ++q) ember_add(x, y, z, 500 + hrand(500), 10, 10, 0xABC);
    sound_at(SFX_SPARK_STONE, b->m.x, b->m.y, b->m.z, 130);
    return;
  }
  /* Accepted blow: material chips fly off, body visually jerks away, own hurt sound! */
  chip_off(b, x, y, z, blows >= 3 ? 4 : 3, CHIP_LIFE, blows >= 3);
  int hsfx = beast_hurt_sfx(b);
  if (hsfx) hurt_sound(hsfx, b->m.x, b->m.y, b->m.z + CM(60), 185);
  if (blows > 0) b->hp -= blows;
  if (idx >= 0){
    hitfx[idx].hit_flash = 8;
    hitfx[idx].recoil = 10;
    hitfx[idx].recoil_yaw = (short)fx_atan2(b->m.y - y, b->m.x - x);
    /* Threshold crossing at <= 2/3 and <= 1/3 strength: unmistakable crack burst! */
    if (b->hp > 0 && b->hp_most >= 2){
      int stage = b->hp * 3 <= b->hp_most || b->hp == 1 ? 2 :
                  b->hp * 3 <= b->hp_most * 2 ? 1 : 0;
      if (stage > hitfx[idx].stage_was){
        int mid = b->m.z + FROM_UNITS(b->m.height * b->scale >> 9);
        hitfx[idx].stage_was = (unsigned char)stage;
        hitfx[idx].crack_ring = 18;
        chip_off(b, x, y, mid, stage == 2 ? 6 : 4, CHIP_LIFE + 180, 1);
        deflect_add(b->m.x, b->m.y, mid, beast_crack_colour(b->kind), g_beast[b->kind].great ? 140 : 72, 18);
      }
    }
  }
  /* Whoever is struck knows from where. */
  b->seen_x = pl.m.x;
  b->seen_y = pl.m.y;
  b->seen_z = pl.m.z;
  b->seen_ago = 0;
  if (b->mood == MOOD_REST || b->mood == MOOD_LOOK) beast_mood(b, MOOD_HUNT);
  if (b->hp <= 0) beast_kill(b);
}

/* ---- Signs ---- */

/* Throw it: away from a place, or towards it. */
static void throw_it(struct Beast* b, int x, int y, int speed, int up){
  int a = fx_atan2(b->m.y - y, b->m.x - x);
  if (g_beast[b->kind].heavy >= 3){
    speed /= 6;
    up = 0;
  } else if (g_beast[b->kind].heavy == 2){
    speed /= 2;
    up /= 2;
  }
  b->m.vx += BYDIR(speed, fx_cos(a));
  b->m.vy += BYDIR(speed, fx_sin(a));
  if (up){
    b->m.vz = up;
    b->m.ground = 0;
  }
}

/* What a creature of the Order was writing is said back to it. */
static int answered(struct Beast* b, int sign){
  int hit = 0;
  if (b->sign != SIGN_NONE && b->mood == MOOD_WRITE && (b->sign ^ 1) == sign){
    b->sign = SIGN_NONE;
    hit = 1;
  }
  if (b->sign2 != SIGN_NONE && b->mood == MOOD_WRITE && (b->sign2 ^ 1) == sign){
    b->sign2 = SIGN_NONE;
    hit = 1;
  }
  if (!hit) return 0;
  st.flags |= SAVED_BACK;
  audio_moment(MOMENT_BREAK_SIGN, 0);
  flare(b->m.x, b->m.y, b->m.z + FROM_UNITS(b->m.height) / 2, M(10), g_sign[sign].r, g_sign[sign].g, g_sign[sign].b, 60, b->zone);
  ring_burst(b->m.x, b->m.y, b->m.z + FROM_UNITS(b->m.height) * 2 / 3, g_sign[sign].colour, 500);
  pl.breath = breath_most();
  if (b->sign == SIGN_NONE && b->sign2 == SIGN_NONE) beast_silenced(b, sign);
  return 1;
}

int beast_sign(struct Beast* b, int sign, int by, int x, int y, int z){
  if (b->mood == MOOD_DEAD){
    /* The dead get up and fight for whoever woke them. */
    if (sign == SIGN_WAKE && b->kind < BEAST_BIGDOG && b->burst == 0){
      b->hp = b->hp_most;
      b->p[7] = 1200;
      beast_mood(b, MOOD_ALLY);
      sound_at(SFX_WAKE_RING, b->m.x, b->m.y, b->m.z, 200);
      return 1;
    }
    return 0;
  }
  if (by == BY_PLAYER && answered(b, sign)) return 1;
  int own = beast_answers(b, sign, by);
  if (own >= 0) return own;
  if (b->mood == MOOD_CALM || b->kind >= BEAST_GOODDOG) return 0;
  int great = g_beast[b->kind].great;
  int part = great ? 4 : 1;          /* on the great ones all this lasts a quarter of the time */
  if (b->mood == MOOD_REST && sign != SIGN_SLEEP && sign != SIGN_DARK) beast_mood(b, MOOD_LOOK);
  switch (sign){
  case SIGN_LIGHT:
    b->blind = 0;
    b->stunned = (short)(20 / part);
    break;
  case SIGN_DARK:
    b->blind = (short)(420 / part);
    b->seen_ago = 100000;
    if (b->mood == MOOD_HUNT) beast_mood(b, MOOD_LOOK);
    break;
  case SIGN_FIRE:
    if (b->frozen) b->frozen = 0;
    beast_hurt(b, 3, x, y, z);
    b->burning = 200;
    break;
  case SIGN_COLD:
    if (b->burning) b->burning = 0;
    b->frozen = (short)(260 / part);
    b->m.vx = 0;
    b->m.vy = 0;
    sound_at(SFX_COLD_FREEZE, b->m.x, b->m.y, b->m.z, 200);
    break;
  case SIGN_PUSH:
    throw_it(b, x, y, 13000, 4200);
    b->stunned = (short)(50 / part);
    beast_hurt(b, 1, x, y, z);
    break;
  case SIGN_PULL:
    throw_it(b, x, y, -13000, 3800);
    b->stunned = (short)(40 / part);
    break;
  case SIGN_OPEN:
    b->opened = (short)(360 / part);
    beast_hurt(b, 1, x, y, z);
    break;
  case SIGN_CLOSE:
    b->bound = (short)(300 / part);
    b->sign = SIGN_NONE;
    b->sign2 = SIGN_NONE;
    if (b->mood == MOOD_WRITE || b->mood == MOOD_WIND) beast_mood(b, MOOD_AFTER);
    break;
  case SIGN_RISE:
    if (g_beast[b->kind].heavy < 3) b->lifted = 200;
    else b->stunned = (short)(30 / part);
    break;
  case SIGN_FALL:
    if (b->lifted || g_beast[b->kind].flies || !b->m.ground){
      b->lifted = 0;
      b->m.vz = -22000;
      b->pinned = (short)(200 / part);
    } else b->pinned = (short)(150 / part);
    break;
  case SIGN_WAKE:
    b->asleep = 0;
    b->stunned = 0;
    b->slowed = 0;
    break;
  case SIGN_SLEEP:
    b->asleep = (short)(600 / part);
    b->sign = SIGN_NONE;
    if (b->mood > MOOD_HUNT && b->mood < MOOD_CALM) beast_mood(b, MOOD_HUNT);
    sound_at(SFX_SLEEP_HUSH, b->m.x, b->m.y, b->m.z, 160);
    break;
  case SIGN_AFTER:
    b->aged = (short)(720 / part);
    beast_hurt(b, b->burning ? 5 : 2, x, y, z);
    break;
  case SIGN_BEFORE:
    /* Back to where it came from, and what it knew then. */
    if (great) return 0;
    spark_burst(b->m.x, b->m.y, b->m.z + 50000, 0xDD2, 24, 3600, 5);
    b->m.x = b->px = b->home_x;
    b->m.y = b->py = b->home_y;
    b->m.z = b->pz = b->home_z;
    b->m.vx = 0;
    b->m.vy = 0;
    b->m.vz = 0;
    b->seen_ago = 100000;
    beast_mood(b, MOOD_REST);
    sound_at(SFX_BEFORE_MEND, b->m.x, b->m.y, b->m.z, 170);
    break;
  default:
    return 0;
  }
  return 1;
}

int beast_great(struct Beast* b, int great, int x, int y, int z){
  int part = g_beast[b->kind].great ? 3 : 1;
  if (great == GREAT_FLASH){
    int eye[3];
    int at[3];
    eye[0] = b->m.x;
    eye[1] = b->m.y;
    eye[2] = b->m.z + FROM_UNITS(b->m.height) * 3 / 4;
    at[0] = x;
    at[1] = y;
    at[2] = z;
    if (!clip_sees(eye, at)) return 0;
    b->blind = (short)(500 / part);
    b->stunned = (short)(130 / part);
  } else if (great == GREAT_SHATTER) beast_hurt(b, 10, x, y, z);
  else if (great == GREAT_BITE) beast_hurt(b, 15, x, y, z);
  else if (great == GREAT_STEAM) b->stunned = (short)(60 / part);
  else if (great == GREAT_DREAM) b->asleep = (short)(900 / part);
  else if (great == GREAT_QUAKE && (b->m.ground || !g_beast[b->kind].flies)){
    if (g_beast[b->kind].heavy < 3){
      b->m.vz = 9000;
      b->m.ground = 0;
    }
    b->stunned = (short)(120 / part);
    beast_hurt(b, 5, x, y, z);
  }
  return 1;
}

/* ---- Writing ---- */

void beast_write(struct Beast* b, int sign, int stroke_time){
  beast_mood(b, MOOD_WRITE);
  b->sign = (short)sign;
  b->sign2 = SIGN_NONE;
  b->written = 0;
  b->stroke_time = (short)stroke_time;
}

int beast_writing_over(struct Beast* b){
  int strokes = b->sign == SIGN_NONE ? 0 : g_sign[b->sign].strokes;
  if (b->sign2 != SIGN_NONE) strokes = fx_max(strokes, g_sign[b->sign2].strokes);
  return b->written >= strokes * b->stroke_time;
}

/* A tick of writing: each stroke is heard as it begins. When two signs are
 * written together, the second hand speaks half a stroke later in WHO_VERGER
 * so both shapes stay readable by ear even with one's back turned. Distant
 * non-great writers in other rooms stay silent so they never drown nearby cues. */
static void writes(struct Beast* b){
  int great = g_beast[b->kind].great;
  int audible = great || (beast_far(b) < M(22) && fx_abs(pl.m.z - b->m.z) < M(5));
  int step = fx_max(b->stroke_time, 2);
  int rem = b->written % step;
  int k = b->written / step;
  if (audible){
    if (rem == 0 && b->sign != SIGN_NONE && k < g_sign[b->sign].strokes)
      audio_stroke(great ? WHO_GREAT : WHO_ORDER, g_sign[b->sign].stroke[k]);
    if (rem == step / 2 && b->sign2 != SIGN_NONE && k < g_sign[b->sign2].strokes)
      audio_stroke(WHO_VERGER, g_sign[b->sign2].stroke[k]);
  }
  b->written += 1;
  hum_at(HUM_WRITING, b->m.x, b->m.y, b->m.z, 170);
  if (beast_writing_over(b) && beast_far(b) < M(16)){
    if (b->sign != SIGN_NONE) sign_meet(b->sign);
    if (b->sign2 != SIGN_NONE) sign_meet(b->sign2);
  }
}

/* ---- Every tick ---- */

int beast_awake(struct Beast* b){ return !b->frozen && !b->asleep && !b->lifted && !b->pinned && !b->stunned; }

/* What signs have done wears off, one tick at a time. */
static void wear(struct Beast* b){
  if (b->frozen) b->frozen -= 1;
  if (b->asleep && b->asleep < 20000) b->asleep -= 1;
  if (b->bound) b->bound -= 1;
  if (b->pinned) b->pinned -= 1;
  if (b->blind) b->blind -= 1;
  if (b->opened) b->opened -= 1;
  if (b->aged) b->aged -= 1;
  if (b->stunned) b->stunned -= 1;
  if (b->slowed) b->slowed -= 1;
  if (b->flash) b->flash -= 1;
  if (b->wait) b->wait -= 1;
  if (b->burning){
    b->burning -= 1;
    hum_at(HUM_FIRE, b->m.x, b->m.y, b->m.z, 140);
    if (b->burning % 45 == 0) beast_hurt(b, 1, b->m.x, b->m.y, b->m.z);
    if (b->burning % 4 == 0) spark_new(b->m.x + (g_ticks * 7919 & 0x7FFF) - 16384, b->m.y + (g_ticks * 104729 & 0x7FFF) - 16384, b->m.z + (g_ticks * 611 & 0xFFFF), 0, 0, 1400, 22, 18, 0x17F, SPARK_FLOAT);
  }
  /* Somebody deep asleep wakes when one comes close without treading softly. */
  if (b->asleep >= 20000 && player_noticed() && !g_beast[b->kind].great && beast_far(b) < (pl.crouch ? CM(120) : M(5)) && fx_near_hypot(pl.m.vx, pl.m.vy) > 900) b->asleep = 0;
}

/* Two of them do not stand in one place. */
static void apart(struct Beast* b, int i){
  for (int k = i + 1; k < BEASTS_MAX; ++k){
    struct Beast* o = &beasts[k];
    if (!o->kind || o->mood == MOOD_DEAD || fx_abs(o->m.z - b->m.z) > M(2)) continue;
    int dx = o->m.x - b->m.x;
    int dy = o->m.y - b->m.y;
    int r = FROM_UNITS(b->m.radius + o->m.radius);
    int far = fx_near_hypot(dx, dy);
    if (far >= r || far == 0) continue;
    int push = (r - far) / 12;
    int ux = fx_mul(fx_div(dx, far), push);
    int uy = fx_mul(fx_div(dy, far), push);
    if (g_beast[b->kind].heavy < 3){
      b->m.vx -= ux;
      b->m.vy -= uy;
    }
    if (g_beast[o->kind].heavy < 3){
      o->m.vx += ux;
      o->m.vy += uy;
    }
  }
}

/* Step hit-FX debris and every active creature: status timers, AI minds, physics, and wound embers. */
void beasts_tick(void){
  chips_tick();
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    struct BeastKind* k = &g_beast[b->kind];
    if (!b->kind) continue;
    b->px = b->m.x;
    b->py = b->m.y;
    b->pz = b->m.z;
    b->timer += 1;
    /* Those far away do nothing while they rest. */
    if (hitfx[i].hit_flash > 0) hitfx[i].hit_flash -= 1;
    if (hitfx[i].recoil > 0) hitfx[i].recoil -= 1;
    if (hitfx[i].crack_ring > 0) hitfx[i].crack_ring -= 1;
    /* Emit occasional crack embers from wounded enemies, or gentle warm motes from calmed ones. */
    if (b->kind <= BEAST_MOTHER && beast_far(b) < M(26)){
      int mid = b->m.z + FROM_UNITS(k->height * b->scale >> 9);
      if (b->mood == MOOD_CALM){
        if ((g_ticks + i * 7) % 44 == 0){
          ember_add(b->m.x + hrand(CM(70)) - CM(35), b->m.y + hrand(CM(70)) - CM(35), mid, 620, 12, 34, 0x4BE);
        }
      } else if (b->mood < MOOD_CALM && b->hp > 0 && b->hp_most >= 2){
        int stage = b->hp * 3 <= b->hp_most || b->hp == 1 ? 2 :
                    b->hp * 3 <= b->hp_most * 2 ? 1 : 0;
        int period = stage == 2 ? 22 : stage == 1 ? 46 : 0;
        if (period && (g_ticks + i * 11) % period == 0){
          int r = FROM_UNITS(k->radius * b->scale >> 9);
          ember_add(b->m.x + hrand(r * 2 + 1) - r, b->m.y + hrand(r * 2 + 1) - r, mid,
                    stage == 2 ? -350 : 350, stage == 2 ? 13 : 9, 26, beast_crack_colour(b->kind));
        }
      }
    }
    if (b->mood == MOOD_REST && !k->great && fx_near_hypot(pl.m.x - b->m.x, pl.m.y - b->m.y) > M(45)){
      b->anim_at += b->anim_rate;
      continue;
    }
    wear(b);
    if (b->burst && b->kind != BEAST_GOODDOG){
      if (++b->burst > 60) b->kind = BEAST_NONE;
      continue;
    }
    int awake = beast_awake(b);
    /* Whoever was struck down while stunned or frozen falls over like any other. */
    if (awake || b->mood == MOOD_DEAD) b->anim_at += b->aged ? b->anim_rate * 3 / 4 : b->anim_rate;
    else if (b->asleep) b->anim_at += 8;
    if (b->lifted){
      b->lifted -= 1;
      b->m.vz += ((b->m.z < b->home_z + M(3) ? 1500 : 0) - b->m.vz) / 8;
      b->m.vx = b->m.vx * 31 / 32;
      b->m.vy = b->m.vy * 31 / 32;
      b->m.ground = 0;
      if (b->lifted == 0) b->p[6] = b->m.z;                            /* how deep it will fall */
    } else if (!k->flies || b->pinned || b->mood == MOOD_DEAD) b->m.vz = fx_max(b->m.vz - GRAVITY, -40000);
    if (b->mood == MOOD_WRITE && awake && !b->bound) writes(b);
    if (awake || b->mood == MOOD_DEAD) beast_think(b);
    else if (b->m.ground){
      b->m.vx = b->m.vx * 7 / 8;
      b->m.vy = b->m.vy * 7 / 8;
    } else if (k->flies && !b->pinned && !b->lifted){
      b->m.vx = b->m.vx * 15 / 16;
      b->m.vy = b->m.vy * 15 / 16;
      b->m.vz = b->m.vz * 15 / 16;
    }
    if (b->kind == BEAST_NONE) continue;
    if (b->mood != MOOD_DEAD) apart(b, i);
    /* A wall of light stops them. */
    if (runes_bar(b->m.x, b->m.y, b->m.x + b->m.vx * 4, b->m.y + b->m.vy * 4, b->m.z)){
      b->m.vx = -b->m.vx / 2;
      b->m.vy = -b->m.vy / 2;
    }
    int down = b->m.vz;
    int before = b->m.ground;
    if (b->m.vx || b->m.vy || b->m.vz || !b->m.ground) beast_moves(b);
    if (!before && b->m.ground && down < -9000 && b->mood != MOOD_DEAD){
      /* A deep fall hurts. */
      if (!k->great) beast_hurt(b, -down / 7000, b->m.x, b->m.y, b->m.z);
      dust_burst(b->m.x, b->m.y, b->m.z, 0x567, 10, 2400);
      sound_at(SFX_FALL_SHOCK, b->m.x, b->m.y, b->m.z, 150);
    }
    if (b->m.z < -30000000) b->kind = BEAST_NONE;
    if ((g_ticks + i) % 4 == 0){
      int zone = region_zone(b->m.x, b->m.y, b->m.z + 40000, b->zone, 0);
      if (zone >= 0) b->zone = (short)zone;
    }
  }
}

/* The usual way to move; great ones that go through walls have their own (beast_think sets
 * MOVES_FREE). */
void beast_moves(struct Beast* b){
  if (b->m.mind == MOVES_FREE){
    b->m.x += b->m.vx;
    b->m.y += b->m.vy;
    b->m.z += b->m.vz;
    b->m.ground = 0;
    return;
  }
  mover_tick(&b->m);
}

struct Beast* beast_aimed(int* from, int* dir, int reach, int width){
  struct Beast* best = NULL;
  int nearest = reach;
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->mood == MOOD_DEAD || b->burst) continue;
    int dx = b->m.x - from[0];
    int dy = b->m.y - from[1];
    int dz = b->m.z + FROM_UNITS(b->m.height) / 2 - from[2];
    int along = BYDIR(dx, dir[0]) + BYDIR(dy, dir[1]) + BYDIR(dz, dir[2]);
    if (along <= 0 || along > nearest) continue;
    int far = fx_hypot3(dx, dy, dz);
    if (far - along > along / width) continue;
    nearest = along;
    best = b;
  }
  return best;
}

/* ---- Drawing ---- */

/* Its place in this picture, between two ticks. */
extern int g_between;                /* 0 .. 65536: how far the picture is from the last tick to this */

void beasts_draw(struct Frame* f){
  /* Material rubble chunks & wounded/calm drifting embers. */
  for (int i = 0; i < CHIPS; ++i){
    struct Chip* c = &chips[i];
    if (!c->left) continue;
    int sz = c->left < 20 ? c->size * c->left / 20 : c->size;
    if (sz < 2) sz = 2;
    glow_add(f, c->x, c->y, c->z, sz, c->colour, c->glow ? GLOW_ROUND : GLOW_DUST, 0);
  }
  /* Deflected-blow dry rings & threshold fracture flashes. */
  for (int i = 0; i < DEFLECTS; ++i){
    struct Deflect* df = &deflects[i];
    if (!df->left) continue;
    int t = df->whole - df->left;
    int sz = df->size + t * 8;
    int col = dimmed_colour(df->colour, fx_clamp(df->left * 16 / fx_max(df->whole, 1), 2, 15));
    glow_add(f, df->x, df->y, df->z, sz, col, GLOW_RING, 0);
  }
  /* Returning glints from defeated or calmed creatures arcing home to the player ("over"). */
  for (int i = 0; i < GLINTS; ++i){
    struct Glint* g = &glints[i];
    if (!g->whole) continue;
    int p = g->age * 65536 / g->whole;
    int ease = fx_mul(p, p);
    int tx = pl.m.x + BYDIR(CM(35), fx_cos(pl.yaw));
    int ty = pl.m.y + BYDIR(CM(35), fx_sin(pl.yaw));
    int tz = player_z(pl.eye - CM(22));
    int arc = fx_mul(p, 65536 - p) * 28;
    int gx = g->sx + fx_mul(tx - g->sx, ease);
    int gy = g->sy + fx_mul(ty - g->sy, ease);
    int gz = g->sz + fx_mul(tz - g->sz, ease) + arc;
    int fade = g->age > g->whole - 10 ? (g->whole - g->age) * 16 / 10 : 16;
    glow_add(f, gx, gy, gz, 26 + (fade >> 1), dimmed_colour(g->colour, fx_clamp(fade, 3, 16)), GLOW_ROUND, 0);
    glow_add(f, gx, gy, gz, 11, dimmed_colour(0xFFF, fx_clamp(fade, 3, 16)), GLOW_ROUND, 0);
  }
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    struct BeastKind* k = &g_beast[b->kind];
    if (!b->kind) continue;
    int x = b->px + fx_mul(b->m.x - b->px, g_between);
    int y = b->py + fx_mul(b->m.y - b->py, g_between);
    int z = b->pz + fx_mul(b->m.z - b->pz, g_between);
    int shake = b->frozen && b->frozen < 40 ? ((g_ticks * 7919 & 255) - 128) * 10 : 0;

    /* Compute wound tier (0 unhurt, 1 <=2/3 hp, 2 <=1/3 hp) purely for body readability. */
    int stage = 0;
    if (b->kind <= BEAST_MOTHER && b->mood < MOOD_CALM && b->hp > 0 && b->hp_most >= 2){
      if (b->hp * 3 <= b->hp_most || b->hp == 1) stage = 2;
      else if (b->hp * 3 <= b->hp_most * 2) stage = 1;
    }

    /* Visual recoil jerk away from an accepted blow (never alters physics coordinates). */
    int rx = 0;
    int ry = 0;
    int rtip = 0;
    int rlean = 0;
    if (hitfx[i].recoil > 0){
      int amt = hitfx[i].recoil * (k->heavy >= 3 ? CM(5) : CM(13)) / 10;
      rx = BYDIR(amt, fx_cos(hitfx[i].recoil_yaw));
      ry = BYDIR(amt, fx_sin(hitfx[i].recoil_yaw));
      int kick = hitfx[i].recoil * (k->heavy >= 3 ? 160 : 320);
      int rel = fx_turn(b->yaw, hitfx[i].recoil_yaw);
      rtip = -((fx_cos(rel) * kick) >> 14);
      rlean = (fx_sin(rel) * kick) >> 14;
    }

    /* Wounded posture: hanging lower (flyers) and limping/listing (ground & boss). */
    int droop_z = 0;
    int w_lean = 0;
    int w_tip = 0;
    if (stage == 1){
      w_lean = k->heavy >= 3 ? 1100 : 1700;
      if (k->flies) droop_z = -CM(10);
    } else if (stage == 2){
      int wobble = (fx_sin(g_ticks * 460 + i * 9000) * (k->heavy >= 3 ? 650 : 1200)) >> 14;
      w_lean = (k->heavy >= 3 ? 2100 : 3300) + wobble;
      w_tip = k->heavy >= 3 ? 1100 : 1900;
      if (k->flies) droop_z = -CM(24) + (fx_sin(g_ticks * 520 + i * 7000) >> 5);
    } else if (b->mood == MOOD_DEAD && b->kind <= BEAST_MOTHER && !k->great){
      w_lean = 3200;
    }

    struct FigureDraw* d = draw_figure(f, k->fig, b->anim, b->anim_at / 16,
                                       x + shake + rx, y + ry, z + droop_z, b->yaw, b->zone);
    if (!d) continue;
    d->tip = (short)(b->tip + rtip + w_tip);
    d->lean = (short)(b->lean + rlean + w_lean);
    d->scale = b->scale;
    d->burst = b->burst;
    if (b->mood == MOOD_REST && b->asleep){
      /* A dark shape: what it is one sees when it gets up. */
      unsigned l = d->light;
      d->light = ((l >> 1 & 511) * 5 >> 4) << 1 | ((l >> 11 & 511) * 5 >> 4) << 11 | ((l >> 21 & 511) * 6 >> 4) << 21;
    }
    if (hitfx[i].hit_flash > 3){
      /* Bright warm-gold flash ONLY on blows that actually counted! */
      d->look = LOOK_TINTED;
      d->much = 165;
      d->tint = 490u << 1 | 440u << 11 | 300u << 21;
    } else if (b->frozen){
      d->look = LOOK_TINTED;
      d->much = 150;
      d->tint = 190u << 1 | 330u << 11 | 440u << 21;
    } else if (b->burning){
      d->look = LOOK_TINTED;
      d->much = (unsigned char)(70 + (g_ticks * 37 & 31));
      d->tint = 420u << 1 | 170u << 11 | 40u << 21;
      glim_add(f, x, y, z + 50000, M(4), 300, 140, 40, b->zone);
      flames_draw(f, x, y, z + FROM_UNITS(b->m.height) / 4, FROM_UNITS(b->m.radius), fx_max(FROM_UNITS(b->m.height), CM(60)), 6, i);
    } else if (b->aged){
      d->look = LOOK_TINTED;
      d->much = 110;
      d->tint = 150u << 1 | 140u << 11 | 140u << 21;
    } else if (b->mood == MOOD_ALLY){
      d->look = LOOK_TINTED;
      d->much = 90;
      d->tint = 60u << 1 | 380u << 11 | 170u << 21;
    } else if (b->mood == MOOD_DEAD && b->kind <= BEAST_MOTHER){
      /* Struck down: muted ashy stone/dust silhouette so nobody mistakes it for alive. */
      d->look = LOOK_TINTED;
      d->much = 145;
      d->tint = 95u << 1 | 95u << 11 | 105u << 21;
    } else if (b->mood == MOOD_CALM && b->kind <= BEAST_MOTHER){
      /* Calmed / kind way: settles into a warm golden-amber peace glow! */
      int warm = 72 + ((fx_sin(g_ticks * 260 + i * 5000) + 16384) >> 10);
      d->look = LOOK_TINTED;
      d->much = (unsigned char)fx_clamp(warm, 64, 108);
      d->tint = 430u << 1 | 305u << 11 | 125u << 21;
    } else if (stage > 0){
      /* Wounded crack pulse: gentle at <=2/3, stronger warm/bright fracture at <=1/3. */
      int pulse = (fx_sin(g_ticks * (stage == 2 ? 560 : 320) + i * 7000) + 16384) >> 9;
      int base = stage == 2 ? 90 : 44;
      int col = beast_crack_colour(b->kind);
      unsigned cr = (unsigned)((col & 15) * 32);
      unsigned cg = (unsigned)(((col >> 4) & 15) * 32);
      unsigned cb = (unsigned)(((col >> 8) & 15) * 32);
      d->look = LOOK_TINTED;
      d->much = (unsigned char)fx_clamp(base + (stage == 2 ? pulse * 3 / 4 : pulse / 2), 36, 145);
      d->tint = cr << 1 | cg << 11 | cb << 21;
    }

    int top = z + FROM_UNITS(k->height * b->scale >> 8);
    int mid = z + droop_z + FROM_UNITS(k->height * b->scale >> 9);
    if (b->mood == MOOD_CALM && b->kind <= BEAST_MOTHER){
      /* Warm golden ambient light around calmed creatures so nobody keeps attacking. */
      int r = k->great ? M(7) : M(4);
      glow_add(f, x, y, mid, k->great ? 120 : 54, 0x39E, GLOW_ROUND, 0);
      glim_add(f, x, y, mid, r, 230, 175, 85, b->zone);
    } else if (stage == 2 && b->mood < MOOD_CALM){
      /* Visible glowing fracture core at <=1/3 strength (and clear late-stage boss aura!). */
      int p = 32 + ((fx_sin(g_ticks * 620 + i * 5000) + 16384) >> 10);
      glow_add(f, x + rx, y + ry, mid, k->great ? p * 2 + 40 : p, beast_crack_colour(b->kind), GLOW_ROUND, 0);
    } else if (stage == 1 && k->great && b->mood < MOOD_CALM){
      /* Boss stage 2 (<=2/3): subtle glowing fracture line at torso so stage shift reads clearly. */
      int p = 44 + ((fx_sin(g_ticks * 360 + i * 5000) + 16384) >> 10);
      glow_add(f, x + rx, y + ry, mid, p, dimmed_colour(beast_crack_colour(b->kind), 11), GLOW_ROUND, 0);
    }
    if (b->asleep && g_ticks % 50 == i % 50) spark_new(x, y, top, 300, 0, 700, 60, 5, 0xC66, SPARK_FLOAT);
    if (b->stunned || b->blind){
      /* Small lights go round its head. */
      for (int q = 0; q < 3; ++q){
        int a = g_ticks * 2200 + q * 21845;
        int r = FROM_UNITS(k->radius) + 6000;
        glow_add(f, x + BYDIR(r, fx_cos(a)), y + BYDIR(r, fx_sin(a)), top + 6000, 7, b->blind ? 0x829 : 0x8FF, GLOW_ROUND, 0);
      }
    }
    if (b->opened) glow_add(f, x, y, z + FROM_UNITS(k->height * b->scale >> 9), 60, 0x147, GLOW_ROUND, 0);
    if (b->bound) for (int q = 0; q < 2; ++q) glow_add(f, x, y, z + FROM_UNITS(k->height * b->scale >> 8) * (q + 1) / 3, k->radius + 30, 0x116, GLOW_RING, 0);
    beast_adorn(f, b, x, y, z);
    /* What it is writing hangs before it, stroke by stroke. */
    if (b->mood == MOOD_WRITE) for (int q = 0; q < 2; ++q){
      int sign = q ? b->sign2 : b->sign;
      if (sign == SIGN_NONE) continue;
      int at[3];
      int right[3];
      int up[3];
      int yaw = fx_atan2(pl.m.y - y, pl.m.x - x);
      int size = k->great ? CM(95) : CM(48);
      int out = FROM_UNITS(k->radius) + (k->great ? CM(90) : CM(45));
      right[0] = -fx_sin(yaw);
      right[1] = fx_cos(yaw);
      right[2] = 0;
      up[0] = 0;
      up[1] = 0;
      up[2] = 16384;
      int side = b->sign2 == SIGN_NONE && b->written >= 0 ? 0 : q ? -size * 5 / 4 : size * 5 / 4;
      at[0] = x + BYDIR(out, fx_cos(yaw)) + BYDIR(side, right[0]);
      at[1] = y + BYDIR(out, fx_sin(yaw)) + BYDIR(side, right[1]);
      at[2] = z + FROM_UNITS(k->height * b->scale >> 8) * (k->great ? 5 : 6) / 8;
      sign_draw(f, sign, at, right, up, size, b->written * 256 / fx_max(b->stroke_time, 1), g_sign[sign].colour, 0);
      glim_add(f, at[0], at[1], at[2], M(6), g_sign[sign].r * 3 / 4, g_sign[sign].g * 3 / 4, g_sign[sign].b * 3 / 4, b->zone);
    }
  }
}
