/* What is thrown, and what bursts; see spit.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "grip.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "beast.h"
#include "flame.h"
#include "sound.h"
#include "thing.h"
#include "teach.h"
#include "spit.h"

struct Spit* spits;                  /* SPITS of them, reserved by spit_init */
static int next;
static int seen_blasts;

/* Firedamp and powder go up cell by cell and pop all over the place, and each pop by itself is nothing. Together they are
 * thunder, see gas_thunder and powder_thunder; this is what one of them has done since its last clap. */
#define POPS 3                       /* the places of so many are kept, whichever */
struct Pops {
  int count;
  int age;                           /* ticks since the first of them */
  int x[POPS];                       /* 1/256 cells */
  int y[POPS];
  int hue;                           /* of the last one */
};
static struct Pops gas_pops;
static struct Pops powder_pops;

/* Beams on the screen: they have done their harm and fade. */
#define BEAMS 4
struct Ray {
  int x;
  int y;
  int dx;
  int dy;
  int cells;
  int hue;
  int life;
};
static struct Ray beams[BEAMS];

/* Light that is left of a blast. */
#define FLARES 8
struct Flare {
  int x;
  int y;
  int hue;
  int reach;
  int life;
};
static struct Flare flares[FLARES];
static int next_flare;

/* Bars, as they have been said for this tick, in cells. */
#define BARS 4
struct Bars {
  int x;
  int y;
  int w;
  int h;
};
static struct Bars bars[BARS];
static int bar_count;

void spit_bars(int x, int y, int w, int h){
  if (bar_count >= BARS) return;
  struct Bars* b = &bars[bar_count++];
  b->x = x;
  b->y = y;
  b->w = w;
  b->h = h;
}

/* It has come upon metal at a cell. If that belongs to bars it goes on behind them;
 * returns 0 if it does not. */
static int passes_bars(struct Spit* s, int cx, int cy){
  for (int i = 0; i < bar_count; i++){
    struct Bars* b = &bars[i];
    if (cx < b->x || cx >= b->x + b->w || cy < b->y || cy >= b->y + b->h) continue;
    int v = b->w > b->h ? s->vy : s->vx;
    if (v == 0) continue;
    if (b->w > b->h) s->y = v > 0 ? b->y + b->h << 8 : (b->y << 8) - 1;
    else s->x = v > 0 ? b->x + b->w << 8 : (b->x << 8) - 1;
    return 1;
  }
  return 0;
}

int spit_init(void){
  spits = (struct Spit*)plat_shared_pages(SPITS * sizeof(struct Spit));
  return spits ? 0 : -1;
}

void spit_clear(void){
  for (int i = 0; i < SPITS; i++) spits[i].side = 0;
  for (int i = 0; i < BEAMS; i++) beams[i].life = 0;
  for (int i = 0; i < FLARES; i++) flares[i].life = 0;
  seen_blasts = sim_news->blast_count;
  gas_pops.count = 0;
  gas_pops.age = 0;
  powder_pops.count = 0;
  powder_pops.age = 0;
}

struct Spit* spit_add(int side, int way, int hue, int x, int y, int vx, int vy, int power, int life){
  for (int i = 0; i < SPITS; i++){
    next = next + 1 < SPITS ? next + 1 : 0;
    if (!spits[next].side) break;
  }
  struct Spit* s = &spits[next];
  s->side = side;
  s->way = way;
  s->hue = hue;
  s->mat = 0;
  s->x = x;
  s->y = y;
  s->vx = vx;
  s->vy = vy;
  s->power = power;
  s->size = side == SPIT_OURS ? 460 : 560;
  s->life = life;
  s->age = 0;
  s->bounces = 0;
  s->pierce = 0;
  s->fuse = 0;
  s->parts = 0;
  s->jet = 0;
  s->mask[0] = 0;
  s->mask[1] = 0;
  s->beast = -1;
  s->a = 0;
  s->b = 0;
  s->glow = side == SPIT_OURS ? 15 : hue == HUE_DAMP ? 0 : 8;
  s->colour = SKIN_FIRE(hue, 5);
  return s;
}

/* Light that goes out within `life` ticks. */
static void flare(int x, int y, int hue, int reach, int life){
  struct Flare* f = &flares[next_flare];
  next_flare = (next_flare + 1) % FLARES;
  f->x = x;
  f->y = y;
  f->hue = hue;
  f->reach = reach;
  f->life = life;
}

/* ---- Blasts ---- */

/* A blast as in spit.h, which leaves fire of its own hue or of another one. */
static void blast(int x, int y, int r, int force, int hue, int power, int leaves){
  scene_edit(EDIT_TURN, x >> 8, y >> 8, r * 2, ASH, AIR);
  scene_edit(EDIT_BLAST, x >> 8, y >> 8, r, force, leaves);
  if (power) beast_harm_around(x, y, (r << 8) * 3 / 2, power, hue);
  int d = num_length(num_clamp(wick.x - x, -30000, 30000), num_clamp(wick.y - y, -30000, 30000)) >> 8;
  if (d < r * 2) flame_throw(x, y, (r * 2 - d) * 46);
  if (d < 260) game_shake((260 - d) * r >> 2);
  spark_fire(SPARK_SPARK, x, y, 6 + r, r * 90, 0, -200, hue);
  spark_fire(SPARK_EMBER, x, y, 4 + r / 2, r * 40, 0, -120, hue);
  flare(x, y, hue, num_min(16 + r * 2, 46), 10 + r);
  if (r > 5) spark_blast(x, y, r, hue);
  if (r > 10) game_flash_in(r * 4, hue);
  int loud = d > 400 ? 40 : 256 - d / 2;
  sound_play(r > 13 ? SFX_BLAST_BIG : r > 7 ? SFX_BLAST : SFX_BLAST_SMALL, loud, 220 + num_random(70));
}

void spit_blast(int x, int y, int r, int force, int hue, int power){ blast(x, y, r, force, hue, power, hue); }

/* Another pop. Which of them are remembered is a matter of chance. */
static void pops_add(struct Pops* p, int x, int y, int hue){
  int n = p->count < POPS ? p->count : num_random(p->count + 1);
  if (n < POPS){
    p->x[n] = x;
    p->y[n] = y;
  }
  p->count++;
  p->hue = hue;
}

/* Another tick. Every so many of them, for as long as the fire runs on, the pops since the last clap make one, unless they are
 * too few: returns how many they are, else 0. Where some of them were can still be seen in p until the next pop. */
static int pops_clap(struct Pops* p, int every, int least){
  int n = p->count;
  if (!n || ++p->age < every) return 0;
  p->count = 0;
  p->age = 0;
  return n < least ? 0 : n;
}

/* A clap of firedamp is somewhere among its pops, and the louder the more they are. Its wave goes through the open only. */
#define THUNDER_EVERY 6              /* ticks */
#define THUNDER_LEAST 5              /* pops; fewer are not worth it */
#define THUNDER_MOST 36              /* and more do not make it any louder */
#define THUNDER_FORCE 44             /* it breaks earth and timber, but no coal and no rock (edit_hard) */
#define THUNDER_WAVE 80              /* cells that its wave goes */
#define THUNDER_COSTS 12             /* points of Wick's flame, if he is in the midst of it */

/* So many pops of firedamp make a clap. */
static void gas_thunder(int n){
  int x = gas_pops.x[0];
  int y = gas_pops.y[0];
  n = num_min(n, THUNDER_MOST);
  blast(x, y, 12 + n / 3, THUNDER_FORCE, HUE_CARBON, 0, HUE_CARBON);
  for (int i = 1; i < POPS; i++) spark_blast(gas_pops.x[i], gas_pops.y[i], 8 + n / 3, HUE_CARBON);
  game_flash_in(40 + n * 2, HUE_CARBON);
  beast_harm_wave(x, y, THUNDER_WAVE << 8, 12 + n * 2 / 3, HUE_CARBON);
  int d = num_length(num_clamp(wick.x - x, -30000, 30000), num_clamp(wick.y - y, -30000, 30000)) >> 8;
  if (d < THUNDER_WAVE && beast_way(x, y, wick.x, wick.y)) flame_hurt(num_max(2, THUNDER_COSTS * (THUNDER_WAVE - d) / THUNDER_WAVE), x, y);
}

/* Powder does not wait for so many, and what a clap of it finds of powder goes up with the next one: so the kegs of a store
 * follow each other, and a heap is gone in three or four. All of that has the hue of the fire that lit it. */
#define CHARGE_EVERY 4               /* ticks */
#define CHARGE_LEAST 2               /* pops */
#define CHARGE_MOST 24
#define CHARGE_FORCE 120             /* it breaks whatever there is but metal and hard rock (edit_hard) */
#define CHARGE_HARM 40

/* So many pops of powder make a clap. */
static void powder_thunder(int n){
  int r = 14 + num_min(n, CHARGE_MOST);
  blast(powder_pops.x[0], powder_pops.y[0], r, CHARGE_FORCE, powder_pops.hue, CHARGE_HARM, powder_pops.hue);
  for (int i = 1; i < num_min(n, POPS); i++) spark_blast(powder_pops.x[i], powder_pops.y[i], r * 2 / 3, powder_pops.hue);
}

void spit_news(void){
  int now = sim_news->blast_count;
  int left = 5;                      /* that many a tick; the others are part of them */
  int small = 2;                     /* and so many pops of gas */
  if (now - seen_blasts > BLASTS) seen_blasts = now - BLASTS;
  for (; seen_blasts != now; seen_blasts++){
    struct Blast* b = &sim_news->blasts[seen_blasts & (BLASTS - 1)];
    int x = b->x << 8;
    int y = b->y << 8;
    if (b->force == 1){
      pops_add(&gas_pops, x, y, b->hue);
      if (small-- > 0) spit_blast(x, y, 6, 20, HUE_CARBON, 9);
      continue;
    }
    if (b->force == 2) pops_add(&powder_pops, x, y, b->hue);
    if (left-- <= 0) continue;
    if (b->force == 2) spit_blast(x, y, 9, 66, b->hue, 20);
    /* Yellow fire in turn would set off the water around it, and so on for ever. The
       pops of one charge look like one blast, and hurt like one. */
    else blast(x, y, 8, 52, HUE_SODIUM, left == 4 ? 16 : 3, HUE_CARBON);
  }
  int gas = pops_clap(&gas_pops, THUNDER_EVERY, THUNDER_LEAST);
  int powder = pops_clap(&powder_pops, CHARGE_EVERY, CHARGE_LEAST);
  if (gas) gas_thunder(gas);
  if (powder) powder_thunder(powder);
}

#define RING_PARTS 7                 /* ticks */
void spit_ring(int x, int y, int r, int hue, int power){
  int life = 13;
  int speed = (r << 8) / life;
  int from = num_random(TURN);
  for (int i = 0; i < 40; i++){
    int a = from + i * TURN / 40;
    struct Spit* s = spit_add(SPIT_OURS, FLY_STRAIGHT, hue, x, y, num_cos(a) * speed >> 12, num_sin(a) * speed >> 12, power, life + num_random(3));
    s->size = 520;
    s->pierce = 9;
    s->parts = RING_PARTS;
    s->glow = i % 8 == 0 ? 10 : 0;
  }
  flare(x, y, hue, 40, 16);
}

/* The lance has met what it does not open, at a place: light sparks fly back from it, and it rings, as when a bomb has
 * broken nothing (shrug). */
static void beam_shut(int x, int y, int dx, int dy){
  spark_burst(SPARK_SPARK, x, y, 12, 520, -dx, -dy, 28, skin_mix(214, 220, 236, 0), 1);
  if (!play.fight_near) sound_play(SFX_CLANG, 170, 130);
}

/* The lance's bore is wide enough for Wick to go through. On most walls he
 * holds on and creeps; ice gives him no hold, so down a bore in ice he falls,
 * and for that he needs more room. Through rock and brick it goes without
 * opening them: of rock it could only take a slit that is too narrow for Wick,
 * and looks like a way. */
#define BORE 6                       /* radius of the blast that clears it, cells, */
#define BORE_ICE 8                   /* and in ice; */
#define BORE_FORCE 74                /* what that breaks (edit_hard), */
#define BORE_ROCK 58                 /* and what it breaks where there is rock: all that is softer */
#define SHUT_STEPS 4                 /* steps of 2 cells in a row through what stays shut until it says so */
void spit_beam(int x, int y, int dx, int dy, int hue, int power){
  int mask[2];
  int cells = 0;
  int shut = 0;                      /* steps in a row through what stays shut, */
  int opened = 0;                    /* and has it opened anything? */
  mask[0] = 0;
  mask[1] = 0;
  for (int i = 0; i < 110; i++){
    x += dx * 2;
    y += dy * 2;
    cells += 2;
    int mat = CELL_MAT(world_at(x >> 8, y >> 8));
    if (mat >= GAS_END && edit_hard[mat] >= 100 && mat != METAL){
      if (shut < SHUT_STEPS || opened) beam_shut(x, y, dx, dy);
      break;
    }
    if (mat == METAL && hue != HUE_MAGNESIUM && hue != HUE_COPPER) break;
    int force = mat == ROCK ? BORE_ROCK : BORE_FORCE;
    if (mat < LIQUID_END) shut = 0;
    else if (edit_hard[mat] > force) shut++;
    else {
      shut = 0;
      opened = 1;
    }
    if (shut == SHUT_STEPS && !opened) beam_shut(x - dx * 2 * SHUT_STEPS, y - dy * 2 * SHUT_STEPS, dx, dy);
    if (mat >= LIQUID_END){
      if (i % 2 == 0) scene_edit(EDIT_BLAST, x >> 8, y >> 8, mat == ICE ? BORE_ICE : BORE, force, hue);
      scene_edit(EDIT_FIRE, x >> 8, y >> 8, 2, hue, 200);
    } else if (i % 3 == 0) scene_edit(EDIT_FIRE, x >> 8, y >> 8, 1, hue, 120);
    int hit;
    while ((hit = beast_at(x, y, 700, mask)) >= 0){
      mask[hit >> 5] |= 1 << (hit & 31);
      beast_harm(&beasts[hit], power, hue, x, y, dx * 2, dy * 2);
    }
  }
  scene_edit(EDIT_BLAST, x >> 8, y >> 8, 4, 90, hue);
  spark_fire(SPARK_SPARK, x, y, 14, 900, -dx, -dy, hue);
  int at = 0;
  for (int i = 1; i < BEAMS; i++) if (beams[i].life < beams[at].life) at = i;
  beams[at].x = x - dx * cells;
  beams[at].y = y - dy * cells;
  beams[at].dx = dx;
  beams[at].dy = dy;
  beams[at].cells = cells;
  beams[at].hue = hue;
  beams[at].life = 12;
}

/* ---- What happens where something hits ---- */

/* Off a wall. Returns 0 if there is no telling which way it faces. */
static int bounce(struct Spit* s, int part){
  struct Grip g;
  grip_feel(&g, s->x, s->y, 0, 0);
  int into = s->vx * g.nx + s->vy * g.ny >> 8;
  if (g.near >= GRIP_NONE || into >= 0) return 0;
  s->vx -= g.nx * into >> 7;
  s->vy -= g.ny * into >> 7;
  s->vx = s->vx * part >> 8;
  s->vy = s->vy * part >> 8;
  s->x += g.nx * 2;
  s->y += g.ny * 2;
  return 1;
}

/* Sodium in water: it hisses and sinks on for a moment, each piece for another one,
 * and then it goes off, as it does at once when it meets something: a depth charge
 * that also breaks rock, a little at a time, but no brick (84). What the jet is made
 * of is smaller. */
#define FUSE_LEAST 3                 /* ticks */
#define FUSE_MORE 13
static void go_off(struct Spit* s){
  int small = s->jet;
  spit_blast(s->x, s->y, small ? 6 : 11, small ? 60 : 80, s->hue, small ? 7 : 26);
  s->side = 0;
}

/* Red fire that would stick to an enemy (number hit) or, with -1, to a wall: where enough of it sticks already, it
 * only makes the oldest of that burn on. Returns whether it did. */
#define STICKS_MOST 4                /* to one enemy */
#define STICKS_APART 1500            /* on a wall, 1/256 cells */
#define STICKS_WALL 200              /* ticks for which it burns there, */
#define STICKS_BEAST 150             /* and on an enemy */
static int feeds(struct Spit* s, int hit){
  struct Spit* oldest = NULL;
  int n = 0;
  for (int i = 0; i < SPITS; i++){
    struct Spit* o = &spits[i];
    if (o->side != SPIT_OURS || o->way != FLY_STICK || o->beast != hit) continue;
    if (hit < 0 && (num_abs(o->x - s->x) > STICKS_APART || num_abs(o->y - s->y) > STICKS_APART)) continue;
    n++;
    if (!oldest || o->life < oldest->life) oldest = o;
  }
  if (n < (hit < 0 ? 1 : STICKS_MOST)) return 0;
  oldest->life = hit < 0 ? STICKS_WALL : STICKS_BEAST;
  s->side = 0;
  return 1;
}

/* The hero's fire meets crust: that shows what it yields to, or goes up in flames at once. */
#define CRUST_LIT 90                 /* ticks until it may sound again as if it had just been lit */
static void hit_crust(struct Spit* s, int cx, int cy){
  static int lit;                    /* when that was last */
  int yields = WARD_HUE(CELL_COL(world_at(cx, cy)));
  if (yields != s->hue){
    game_wants(yields);
    return;
  }
  scene_edit(EDIT_FIRE, cx, cy, 4, yields, 220);
  if (num_abs(play.time - lit) > CRUST_LIT){
    sound_play(SFX_WHOOSH, 200, 270);
    flare(s->x, s->y, yields, 26, 20);
  }
  lit = play.time;
}

/* The hero's fire meets something firm; (cx, cy) is the cell. */
#define PUFF 6                       /* cells around where it hits ash: that flies up and is gone */
static void hit_wall(struct Spit* s, int cx, int cy, int mat){
  int hue = s->hue;
  if (s->power){
    game_struck(cx << 8, cy << 8);
    thing_knock(cx, cy, mat, hue);
  }
  if (s->power && mat == WARD) hit_crust(s, cx, cy);
  if (mat == ASH){
    scene_edit(EDIT_TURN, cx, cy, PUFF, ASH, AIR);
    spark_burst(SPARK_DUST, s->x, s->y, 3, 300, 0, -140, 40, skin_mix(104, 100, 98, 0), 2);
  }
  if (s->fuse){
    go_off(s);
    return;
  }
  int loud = 150;
  if (s->way == FLY_BOMB){
    if (!bounce(s, 130)) s->life = 1;
    else sound_play(SFX_CLANG, 60, 300);
    return;
  }
  if (hue == HUE_COPPER && mat != METAL && s->bounces > 0 && bounce(s, 256)){
    s->bounces--;
    sound_play(SFX_HIT + hue, 90, 256 + num_random(60));
    spark_fire(SPARK_SPARK, s->x, s->y, 3, 500, 0, 0, hue);
    return;
  }
  scene_edit(EDIT_FIRE, cx, cy, s->power > 12 ? 4 : 3, hue, 130);
  if (hue == HUE_MAGNESIUM) scene_edit(EDIT_BLAST, cx, cy, 3, 64, hue);
  else if (hue != HUE_CRYOLITE) scene_edit(EDIT_BLAST, cx, cy, 2, 24 + s->power / 2, hue);
  if (hue == HUE_POTASSIUM) scene_edit(EDIT_TURN, cx, cy, 12, BLACKDAMP, AIR);
  if (hue == HUE_STRONTIUM && s->way != FLY_STICK && s->power){
    s->x -= s->vx / 2;
    s->y -= s->vy / 2;
    if (feeds(s, -1)) return;
    s->way = FLY_STICK;
    s->beast = -1;
    s->life = STICKS_WALL;
    s->vx = 0;
    s->vy = 0;
    s->glow = 13;
    sound_play(SFX_HIT + hue, loud, 256);
    return;
  }
  if (hue == HUE_SULPHUR && s->way != FLY_CREEP){
    for (int way = -1; way <= 1; way += 2){
      struct Spit* c = spit_add(SPIT_OURS, FLY_CREEP, hue, s->x - s->vx / 2, s->y - s->vy / 2, 0, 0, num_max(2, s->power / 2), 130);
      c->a = way;
      c->pierce = 99;
      c->glow = 10;
      c->size = 420;
    }
  }
  spark_fire(SPARK_SPARK, s->x, s->y, 5, 600, -s->vx / 4, -s->vy / 4, hue);
  sound_play(SFX_HIT + hue, loud, 230 + num_random(50));
  flare(s->x, s->y, hue, 13, 6);
  s->side = 0;
}

/* The hero's fire has got into a liquid or gas. Returns 1 if that is its end. */
static int enter(struct Spit* s, int cx, int cy, int mat){
  int hue = s->hue;
  if (mat == FIREDAMP || mat == OIL || mat == TAR || mat == WAX || mat == MIASMA){
    if (hue == HUE_CRYOLITE) return 0;
    scene_edit(EDIT_FIRE, cx, cy, 3, hue, 200);
    return mat != FIREDAMP && mat != MIASMA;
  }
  if (mat == GLOOM){
    if (s->age & 1) scene_edit(EDIT_FIRE, cx, cy, 3, hue, 160);
    s->life -= 3;
    return 0;
  }
  if (mat == WATER || mat == GLOW || mat == ACID){
    if (hue == HUE_POTASSIUM || s->age < s->parts) return 0;
    if (hue == HUE_CRYOLITE){
      scene_edit(EDIT_TURN, cx, cy, 7, WATER, ICE);
      scene_edit(EDIT_TURN, cx, cy, 7, GLOW, ICE);
      sound_play(SFX_FREEZE, 170, 256);
      return 1;
    }
    if (hue == HUE_SODIUM && s->power){
      if (!s->fuse){
        s->fuse = FUSE_LEAST + num_random(FUSE_MORE);
        s->life = FUSE_LEAST + FUSE_MORE;
      }
      return 0;
    }
    scene_edit(EDIT_FIRE, cx, cy, 2, hue, 256);
    if (hue == HUE_MAGNESIUM && (s->life -= 6) > 0) return 0;
    /* A puff of steam: that it is the fire which goes out in there, and not the key that does nothing. */
    if (s->power && !s->jet) spark_cloud(s->x, s->y, s->vx / 12, -240, 1500, 26, SKIN_STEAM);
    sound_play(SFX_SPLASH, 90, 380);
    return 1;
  }
  if (mat == LAVA && hue == HUE_CRYOLITE){
    scene_edit(EDIT_TURN, cx, cy, 7, LAVA, OBSIDIAN);
    sound_play(SFX_FREEZE, 170, 200);
    return 1;
  }
  if (mat == BLACKDAMP && hue != HUE_POTASSIUM && hue != HUE_MAGNESIUM) return ++s->b > 6;
  return 0;
}

/* Copper's arcs run on to others close by. */
static void arc(struct Spit* s, int x, int y){
  int mask[2];
  mask[0] = s->mask[0];
  mask[1] = s->mask[1];
  for (int i = 0; i < 2; i++){
    int hit = beast_at(x, y, 44 << 8, mask);
    if (hit < 0) return;
    mask[hit >> 5] |= 1 << (hit & 31);
    struct Beast* b = &beasts[hit];
    for (int k = 0; k < 10; k++)
      spark_add(SPARK_GLINT, x + (b->x - x) * k / 10 + num_spread(500), y + (b->y - y) * k / 10 + num_spread(500), 0, 0, 8 + num_random(8), fire_tone(HUE_COPPER, 6), 2 + SPARK_ADD);
    beast_harm(b, num_max(1, s->power / 2), HUE_COPPER, b->x, b->y, 0, 0);
    sound_play(SFX_ZAP, 140, 256 + num_random(80));
  }
}

/* It meets somebody who does not feel it: a clink, and what is left falls off, grey. That counts as something this kind
 * has cost him (teach.h). A great one has a line about it for whoever goes on with that and has lost to it often enough
 * to be told anything, once in an evening. */
#define GLANCE_COSTS 5
#define GLANCES 12                   /* in a row */
static int glances;
static void glance(struct Spit* s, int some, struct Beast* b){
  struct Kind* k = b->kind;
  if (!some) return;
  sound_play(SFX_CLANG, 84, 470 + num_random(70));
  spark_burst(SPARK_DUST, s->x, s->y, 4, 380, -s->vx / 5, -s->vy / 5 - 160, 26, skin_mix(96, 92, 100, 0), 2);
  spark_burst(SPARK_SPARK, s->x, s->y, 3, 420, -s->vx / 4, -s->vy / 4 - 200, 14, skin_mix(190, 180, 170, 0), 1);
  if (!(k->flags & KIND_BOSS)) teach_costs(k, GLANCE_COSTS);
  else if (k->line && !(k->ends && b->life <= 1) && game_tries() >= TRIES_SILENT && glances < GLANCES && ++glances == GLANCES) game_teach(k->line);
}

/* It meets an enemy. */
static void hit_beast(struct Spit* s, int hit){
  struct Beast* b = &beasts[hit];
  s->mask[hit >> 5] |= 1 << (hit & 31);
  if (s->way == FLY_BOMB){
    s->life = 1;
    return;
  }
  if (s->fuse){
    go_off(s);
    return;
  }
  int power = s->power;
  if (!power){
    if (num_random(3) == 0) spark_fire(SPARK_SPARK, s->x, s->y, 1, 800, s->vx / 6, s->vy / 6, s->hue);
    if (s->pierce > 0) s->pierce--;
    else s->side = 0;
    return;
  }
  game_struck(s->x, s->y);
  int dead = beast_harm(b, power, s->hue, s->x, s->y, s->vx, s->vy);
  /* Little ones are many. */
  int some = power > 2 || num_random(5) == 0;
  if (!beast_took && b->kind && !b->doomed && !(b->kind->flags & KIND_CALM)) glance(s, some, b);
  else {
    if (beast_took && glances < GLANCES) glances = 0;
    if (some) sound_play(SFX_HIT + s->hue, power > 2 ? 200 : 120, 240 + num_random(40));
    spark_fire(SPARK_SPARK, s->x, s->y, power > 2 ? 9 : 1, 800, s->vx / 6, s->vy / 6, s->hue);
  }
  if (s->hue == HUE_COPPER) arc(s, s->x, s->y);
  if (s->way == FLY_CREEP) return;
  if (s->hue == HUE_STRONTIUM && !dead && s->way != FLY_STICK){
    if (feeds(s, hit)) return;
    s->way = FLY_STICK;
    s->beast = hit;
    s->a = s->x - b->x;
    s->b = s->y - b->y;
    s->life = STICKS_BEAST;
    return;
  }
  if (s->pierce > 0){
    s->pierce--;
    return;
  }
  s->side = 0;
}

/* What an enemy threw is over: it splashes. */
static void splash(struct Spit* s){
  int cx = s->x >> 8;
  int cy = s->y >> 8;
  if (s->mat){
    if (s->mat == FLAME) scene_edit(EDIT_FIRE, cx, cy, 3, s->hue, 150);
    else scene_edit(EDIT_POUR, cx, cy, 2, s->mat, 150);
  }
  if (s->hue < HUE_DAMP) spark_fire(SPARK_SPARK, s->x, s->y, 5, 500, 0, 0, s->hue);
  else spark_burst(SPARK_DUST, s->x, s->y, 6, 400, 0, 0, 16, skin_mix(40, 52, 60, 0), 1);
  sound_play(s->hue == HUE_DAMP ? SFX_SQUISH : SFX_HIT + s->hue, 90, 300);
  s->side = 0;
}

/* ---- Flying ---- */

/* Turn the velocity towards a place by at most `most` of a turn. */
static void turn_to(struct Spit* s, int x, int y, int most){
  int v = num_length(s->vx, s->vy);
  int a = num_angle(s->vx, s->vy);
  int d = num_turn(a, num_angle(num_clamp(x - s->x, -30000, 30000), num_clamp(y - s->y, -30000, 30000)));
  a += num_clamp(d, -most, most);
  s->vx = num_cos(a) * v >> 12;
  s->vy = num_sin(a) * v >> 12;
}

/* A bomb that breaks nothing (see EDIT_BLAST), with rock about that is too hard for it: that rings, and glitters where it
 * has been hit, unless somebody fights here. The rock may be a little way off, because a bomb leaps back from what it was
 * thrown at. */
#define BOMB_LEAPS 30                /* cells */
static void shrug(struct Spit* s, int r, int force){
  int hard_x[16];                    /* the first rock in each of the directions */
  int hard_y[16];
  int rock = 0;
  for (int a = 0; a < TURN; a += TURN / 16){
    int hit = 0;                     /* what is behind the first rock is not seen */
    for (int d = 5; d < BOMB_LEAPS; d += 6){
      int x = s->x + (num_cos(a) * d >> 4);
      int y = s->y + (num_sin(a) * d >> 4);
      int mat = CELL_MAT(world_at(x >> 8, y >> 8));
      if (mat >= GAS_END && edit_hard[mat] < force - force * d * d / (r * r)) return;
      if (mat != HARDROCK || hit) continue;
      hard_x[rock] = x;
      hard_y[rock++] = y;
      hit = 1;
    }
  }
  if (!rock || play.fight_near) return;
  sound_play(SFX_CLANG, 170, 130);
  for (int i = 0; i < rock; i++) spark_burst(SPARK_SPARK, hard_x[i], hard_y[i], 5, 420, (s->x - hard_x[i]) / 12, (s->y - hard_y[i]) / 12, 26, skin_mix(214, 220, 236, 0), 1);
}

/* A bomb goes off, each salt in its own way. */
static void burst(struct Spit* s){
  int force = s->hue == HUE_MAGNESIUM ? 140 : 88;
  if (s->hue == HUE_CRYOLITE){
    int cx = s->x >> 8;
    int cy = s->y >> 8;
    scene_edit(EDIT_TURN, cx, cy, 16, WATER, ICE);
    scene_edit(EDIT_TURN, cx, cy, 16, LAVA, OBSIDIAN);
    beast_harm_around(s->x, s->y, 26 << 8, s->power, s->hue);
    spark_fire(SPARK_SPARK, s->x, s->y, 30, 1100, 0, 0, s->hue);
    flare(s->x, s->y, s->hue, 40, 20);
    sound_play(SFX_FREEZE, 256, 200);
  } else {
    int r = s->hue == HUE_SODIUM ? 19 : 15;
    shrug(s, r, force);
    spit_blast(s->x, s->y, r, force, s->hue, s->power);
    /* A shut door beside it says what it waits for. */
    for (int x = -16; x <= 16; x += 16) thing_knock((s->x >> 8) + x, s->y >> 8, METAL, s->hue);
  }
  if (s->hue == HUE_SULPHUR || s->hue == HUE_STRONTIUM){
    /* Burning drops all around. */
    for (int i = 0; i < 5; i++){
      struct Spit* d = spit_add(SPIT_OURS, FLY_LOB, s->hue, s->x, s->y, num_spread(700), -300 - num_random(500), 6, 100);
      d->size = 380;
    }
  }
  s->side = 0;
}

/* One of them for a tick: where it goes, what it meets there, and what it leaves
 * behind on the way. */
static void fly(struct Spit* s, int number){
  s->age++;
  if (s->fuse){
    if (--s->fuse == 0){
      go_off(s);
      return;
    }
    s->vx -= s->vx / 14;
    s->vy -= s->vy / 14;
    spark_add(SPARK_FLAKE, s->x + num_spread(500), s->y, num_spread(100), -200 - num_random(200), 14 + num_random(14), skin_mix(210, 236, 236, 0), 1);
  }
  if (--s->life <= 0){
    if (s->way == FLY_BOMB) burst(s);
    s->side = 0;
    return;
  }
  if (s->way == FLY_STICK){
    if (s->beast >= 0){
      struct Beast* b = &beasts[s->beast];
      if (!b->kind){
        s->side = 0;
        return;
      }
      s->x = b->x + s->a;
      s->y = b->y + s->b;
      if (s->age % 20 == 0) beast_harm(b, 3, s->hue, s->x, s->y, 0, 0);
    } else if (s->age % 6 == 0){
      scene_edit(EDIT_FIRE, (s->x >> 8) + num_spread(2), (s->y >> 8) + num_spread(2), 2, s->hue, 80);
      if (s->age % 24 == 0) beast_harm_around(s->x, s->y, 9 << 8, 4, s->hue);
    }
    if (s->age % 5 == 0) spark_fire(SPARK_EMBER, s->x, s->y, 1, 120, 0, -100, s->hue);
    return;
  }
  if (s->way == FLY_ORBIT){
    struct Beast* t = beast_target(s->x, s->y, 0, 0, 90);
    int a = s->a + s->age * 17;
    int x = wick.x + (num_cos(a) * 15 >> 4);
    int y = wick.y - 1200 + (num_sin(a) * 12 >> 4);
    s->vx = (x - s->x) / 4;
    s->vy = (y - s->y) / 4;
    s->x += s->vx;
    s->y += s->vy;
    if (t && s->age > 20){
      s->way = FLY_SEEK;
      s->life = 120;
      s->vx = num_cos(a) >> 2;
      s->vy = num_sin(a) >> 2;
    }
    return;
  }
  if (s->way == FLY_CREEP){
    struct Grip g;
    for (int i = 0; i < 2; i++){
      grip_feel(&g, s->x, s->y, 0, 0);
      if (g.near >= GRIP_NONE){
        s->y += 500;
        break;
      }
      s->x += (-g.ny * s->a * 260 >> 8) + (g.nx * num_clamp(400 - g.near, -300, 300) >> 9);
      s->y += (g.nx * s->a * 260 >> 8) + (g.ny * num_clamp(400 - g.near, -300, 300) >> 9);
    }
    if (s->age % 4 == 0) scene_edit(EDIT_FIRE, s->x >> 8, s->y >> 8, 1, s->hue, 90);
    if (s->age % 16 == 0){
      s->mask[0] = 0;
      s->mask[1] = 0;
    }
    int hit = beast_at(s->x, s->y, s->size + 300, s->mask);
    if (hit >= 0) hit_beast(s, hit);
    return;
  }
  if (s->way == FLY_LOB) s->vy += LOB_WEIGHT;
  if (s->way == FLY_BOMB) s->vy += BOMB_WEIGHT;
  if (s->way == FLY_SEEK){
    if (s->side == SPIT_THEIRS) turn_to(s, wick.x, wick.y, 9);
    else {
      struct Beast* t = beast_target(s->x, s->y, 0, 0, 120);
      if (t) turn_to(s, t->x, t->y, 26);
    }
  }
  int fast = num_max(num_abs(s->vx), num_abs(s->vy));
  int steps = (fast >> 9) + 1;
  int was = 0;
  int iron = 0;
  for (int i = 0; i < steps; i++){
    s->x += s->vx / steps;
    s->y += s->vy / steps;
    int cx = s->x >> 8;
    int cy = s->y >> 8;
    int mat = CELL_MAT(world_at(cx, cy));
    if (mat == METAL && passes_bars(s, cx, cy)) continue;
    if (s->side == SPIT_THEIRS){
      int near = num_max(num_abs(wick.x - s->x), num_abs(wick.y - s->y)) < s->size + 900;
      if (near && beast_strike(s->x, s->y, s->size + 200, s->power)){
        splash(s);
        return;
      }
      if (IS_FIRM(mat) || (IS_LIQUID(mat) && mat != s->mat)){
        if (s->bounces > 0 && bounce(s, 200)) s->bounces--;
        else splash(s);
        return;
      }
      continue;
    }
    int hit = beast_at(s->x, s->y, s->size, s->mask);
    if (hit >= 0){
      hit_beast(s, hit);
      if (!s->side || s->way == FLY_STICK) return;
    }
    /* Iron is no obstacle to white fire; it only wears it down. */
    if (mat == METAL && s->hue == HUE_MAGNESIUM && s->way == FLY_STRAIGHT){
      if (!iron++ && s->power){
        thing_knock(cx, cy, METAL, s->hue);
        spark_fire(SPARK_SPARK, s->x, s->y, 2, 500, -s->vx / 5, -s->vy / 5, s->hue);
      }
      s->life--;
      continue;
    }
    if (IS_FIRM(mat)){
      hit_wall(s, cx, cy, mat);
      return;
    }
    if (mat && mat != was && s->way != FLY_BOMB){
      was = mat;
      if (enter(s, cx, cy, mat)){
        s->side = 0;
        return;
      }
    }
  }
  /* A tail of sparks. */
  if (s->side == SPIT_OURS && s->size > 400) spark_add(SPARK_EMBER, s->x + num_spread(300), s->y + num_spread(300), s->vx / 8, s->vy / 8, 8 + num_random(12), fire_tone(s->hue, 3 + num_random(4)), 1 + SPARK_ADD);
}

/* Everything that flies goes on by a tick, and what shines after it fades. */
void spit_tick(void){
  for (int i = 0; i < SPITS; i++) if (spits[i].side) fly(&spits[i], i);
  bar_count = 0;
  for (int i = 0; i < BEAMS; i++) if (beams[i].life) beams[i].life--;
  for (int i = 0; i < FLARES; i++) if (flares[i].life) flares[i].life--;
}

/* ---- Looks ---- */

/* Fire that flies: a white heart, and behind it a tail as long as it is fast, no longer than its way so far, which
 * waves. What sticks or lies burns upwards instead. */
#define TAIL_TICKS 3                 /* so many ticks of its way the tail is long, */
#define TAIL_LONG 4600               /* and no longer than this (1/256 cells) */
#define TAIL_SLOW 160                /* slower than this it burns upwards, */
#define TAIL_UP 1500                 /* so high */
static void draw_fire(struct Spit* s){
  int flicker = (s->age * 7 & 3) * 30;
  int ticks = num_min(s->age + 1, TAIL_TICKS);
  int dx = -s->vx * ticks;
  int dy = -s->vy * ticks;
  int fast = num_max(num_abs(s->vx), num_abs(s->vy));
  int most = num_max(num_abs(dx), num_abs(dy));
  if (fast < TAIL_SLOW){
    dx = num_sin(s->age * 60) >> 4;
    dy = -TAIL_UP - flicker * 4;
  } else if (most > TAIL_LONG){
    dx = dx / 16 * (TAIL_LONG / 16) / (most / 256);
    dy = dy / 16 * (TAIL_LONG / 16) / (most / 256);
  }
  /* The end of the tail swings to both sides. */
  int swing = num_sin(s->age * 230) >> 8;
  int ex = s->x + dx - dy * swing / 128;
  int ey = s->y + dy + dx * swing / 128;
  skin_limb(s->x, s->y, s->size * 3 / 2 + flicker, ex, ey, 90, SKIN_FIRE(s->hue, 3));
  skin_layer = 1;
  skin_limb(s->x, s->y, s->size * 9 / 8 + flicker, s->x + dx * 5 / 8, s->y + dy * 5 / 8, 110, SKIN_FIRE(s->hue, 5));
  skin_layer = 2;
  skin_limb(s->x, s->y, s->size * 3 / 4, s->x + dx / 4, s->y + dy / 4, 130, SKIN_FIRE(s->hue, 7));
}

/* Everything that flies, the beams and the flares, as creatures are drawn, with their light. */
void spit_draw(void){
  for (int i = 0; i < SPITS; i++){
    struct Spit* s = &spits[i];
    if (!s->side || !game_near(s->x, s->y, 40)) continue;
    skin_open();
    if (s->side == SPIT_THEIRS && s->hue == HUE_DAMP){
      skin_ball(s->x, s->y, s->size, s->colour);
      skin_ball(s->x - s->vx / 2, s->y - s->vy / 2, s->size * 3 / 4, s->colour);
    } else if (!s->jet) draw_fire(s);
    else {
      int flicker = (s->age * 7 & 3) * 30;
      skin_ball(s->x, s->y, s->size + flicker, SKIN_FIRE(s->hue, 4));
      skin_ball(s->x - s->vx * 3 / 4, s->y - s->vy * 3 / 4, s->size * 3 / 4, SKIN_FIRE(s->hue, 3));
      skin_ball(s->x - s->vx * 3 / 2, s->y - s->vy * 3 / 2, s->size / 2, SKIN_FIRE(s->hue, 2));
      skin_layer = 2;
      skin_ball(s->x, s->y, s->size * 5 / 8, SKIN_FIRE(s->hue, 7));
    }
    skin_close(0);
    if (s->glow) fire_lamp(s->x, s->y, s->glow, s->hue, 700 + (s->age * 5 & 3) * 40);
  }
  for (int i = 0; i < BEAMS; i++){
    struct Ray* b = &beams[i];
    if (!b->life) continue;
    int thick = b->life > 6 ? 3 : 2;
    for (int k = 0; k < b->cells; k++){
      int off = num_spread(60 + (12 - b->life) * 40);
      scene_speck(b->x + b->dx * k + (-b->dy * off >> 8), b->y + b->dy * k + (b->dx * off >> 8), (k & 1 ? thick : 2) + SPARK_ADD, fire_tone(b->hue, num_min(7, b->life)));
    }
    for (int k = 0; k <= b->cells; k += 44) fire_lamp(b->x + b->dx * k, b->y + b->dy * k, 8 + b->life, b->hue, b->life * 100);
  }
  for (int i = 0; i < FLARES; i++){
    struct Flare* f = &flares[i];
    if (f->life && game_near(f->x, f->y, 150)) fire_lamp(f->x, f->y, f->reach, f->hue, num_min(f->life * 110, 2000));
  }
}
