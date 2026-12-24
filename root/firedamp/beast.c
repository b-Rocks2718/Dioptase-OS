/* What all enemies have in common; see beast.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "flow.h"
#include "game.h"
#include "flame.h"
#include "mote.h"
#include "spit.h"
#include "sound.h"
#include "thing.h"
#include "teach.h"
#include "beast.h"

struct Beast* beasts;
struct Chain* chains;
static struct Kind kinds[KINDS];
static int kind_count;

#define AWAKE 170                    /* cells outside the picture at which it still acts */
#define SIGHT_EVERY 8                /* ticks between two looks for the hero */
#define TOLD 130                     /* ticks for which its life is shown after a blow */
#define CRIES_APART 9                /* ticks between two of its cries, however many blows it takes */

int beast_init(void){
  beasts = (struct Beast*)plat_shared_pages(BEASTS * sizeof(struct Beast));
  chains = (struct Chain*)plat_shared_pages(CHAINS * sizeof(struct Chain));
  return beasts && chains ? 0 : -1;
}

struct Kind* beast_kind(char* name, int life, int radius, int touch, void (*think)(struct Beast* b), void (*draw)(struct Beast* b)){
  struct Kind* k = &kinds[kind_count];
  k->number = kind_count;
  if (kind_count < KINDS - 1) kind_count++;
  else plat_log("firedamp: beast_kind: more than KINDS (beast.h) kinds, the newest takes the last one's place\n", 0);
  k->name = name;
  k->life = life;
  k->radius = radius;
  k->touch = touch;
  k->think = think;
  k->draw = draw;
  k->embers = 2;
  k->motes = 1;
  return k;
}

int beast_number(struct Beast* b){
  int i = 0;
  while (i < BEASTS - 1 && &beasts[i] != b) i++;
  return i;
}

void beast_clear(void){
  for (int i = 0; i < BEASTS; i++) beasts[i].kind = NULL;
  for (int i = 0; i < CHAINS; i++) chains[i].used = 0;
}

int beast_life(struct Kind* k){
  if (!(k->flags & KIND_BOSS)) return k->life;
  return k->life * (80 + saved.level * 25) / 100 * (100 - game_scars()) / 100;
}

struct Beast* beast_spawn(char* name, int x, int y){
  struct Kind* k = NULL;
  for (int i = 0; i < kind_count && !k; i++){
    int n = 0;
    while (n < 15 && name[n] && kinds[i].name[n] == name[n]) n++;
    if (kinds[i].name[n] == name[n]) k = &kinds[i];
  }
  if (!k) return NULL;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (b->kind) continue;
    int* p = (int*)b;
    for (int n = 0; n < (int)sizeof(struct Beast) / 4; n++) p[n] = 0;
    b->kind = k;
    b->x = x;
    b->y = y;
    b->ny = -256;
    b->facing = num_random(2) ? 1 : -1;
    b->life = beast_life(k);
    b->most = b->life;
    b->home_x = x;
    b->home_y = y;
    b->thing = -1;
    b->chain = -1;
    b->far = 1000;
    b->age = num_random(200);
    if (k->begin) k->begin(b);
    return b;
  }
  return NULL;
}

void beast_go(struct Beast* b, int state){
  b->state = state;
  b->timer = 0;
}

/* ---- Moving ---- */

/* Is there ground at a place, rather than something loose or nothing? */
static int is_ground(int x, int y){ return CELL_MAT(world_at(x >> 8, y >> 8)) >= LOOSE_END; }

int beast_crawl(struct Beast* b, int ride, int speed){
  struct Grip g;
  int run = speed * b->facing;
  int steps = speed > 300 ? 2 : 1;
  int was_x = b->x;
  int was_y = b->y;
  int inside = is_ground(was_x, was_y);
  for (int i = 0; i < steps; i++){
    b->x += (-b->ny * run >> 8) / steps;
    b->y += (b->nx * run >> 8) / steps;
    grip_feel(&g, b->x, b->y, b->nx, b->ny);
    if (g.near >= GRIP_NONE) return 0;
    int nx = b->nx * 3 + g.nx;
    int ny = b->ny * 3 + g.ny;
    int l = num_length(nx, ny);
    if (l < 16){
      nx = -b->ny;
      ny = b->nx;
      l = 256;
    }
    b->nx = nx * 256 / l;
    b->ny = ny * 256 / l;
    int lift = num_clamp(ride - g.near, -300, 500);
    b->x += b->nx * lift >> 9;
    b->y += b->ny * lift >> 9;
  }
  if (!inside && is_ground(b->x, b->y)){
    /* In a heap of loose matter it has lost its way, and would go through the floor
     * below: back, and in the other direction. */
    b->x = was_x;
    b->y = was_y;
    b->facing = -b->facing;
  }
  b->vx = -b->ny * run >> 8;
  b->vy = b->nx * run >> 8;
  return 1;
}

void beast_toward(struct Beast* b){
  int tx = -b->ny * 14;
  int ty = b->nx * 14;
  int ahead = flow_steps(b->x + tx, b->y + ty);
  int behind = flow_steps(b->x - tx, b->y - ty);
  if (ahead == behind){
    int d = (wick.x - b->x >> 8) * tx + (wick.y - b->y >> 8) * ty;
    b->facing = d >= 0 ? 1 : -1;
  } else b->facing = ahead < behind ? 1 : -1;
}

int beast_fall(struct Beast* b, int ride, int heavy){
  struct Grip g;
  if (heavy) b->vy = num_min(b->vy + 46, 1300);
  int steps = (num_max(num_abs(b->vx), num_abs(b->vy)) >> 9) + 1;
  for (int i = 0; i < steps; i++){
    b->x += b->vx / steps;
    b->y += b->vy / steps;
    grip_feel(&g, b->x, b->y, 0, 0);
    if (g.near >= GRIP_NONE || g.near >= ride) continue;
    int into = b->vx * g.nx + b->vy * g.ny;
    b->x += g.nx * (ride - g.near) >> 8;
    b->y += g.ny * (ride - g.near) >> 8;
    if (into < 0){
      b->nx = g.nx;
      b->ny = g.ny;
      return 1;
    }
  }
  return 0;
}

void beast_fly(struct Beast* b, int vx, int vy, int gain, int ride){
  struct Grip g;
  b->vx = num_toward(b->vx, vx, gain);
  b->vy = num_toward(b->vy, vy, gain);
  int steps = (num_max(num_abs(b->vx), num_abs(b->vy)) >> 9) + 1;
  for (int i = 0; i < steps; i++){
    b->x += b->vx / steps;
    b->y += b->vy / steps;
  }
  grip_feel(&g, b->x, b->y, 0, 0);
  if (g.near >= GRIP_NONE || g.near >= ride) return;
  b->x += g.nx * (ride - g.near) >> 9;
  b->y += g.ny * (ride - g.near) >> 9;
  int into = b->vx * g.nx + b->vy * g.ny >> 8;
  if (into < 0){
    b->vx -= g.nx * into >> 8;
    b->vy -= g.ny * into >> 8;
  }
}

void beast_aim(struct Beast* b, int speed, int* vx, int* vy){
  int dx = num_clamp(wick.x - b->x, -30000, 30000);
  int dy = num_clamp(wick.y - b->y, -30000, 30000);
  int ticks = num_length(dx, dy) / speed;
  dx += wick.vx * ticks * 2 / 3;
  dy += wick.vy * ticks / 3;
  dx = num_clamp(dx, -30000, 30000);
  dy = num_clamp(dy, -30000, 30000);
  int l = num_length(dx, dy) + 1;
  *vx = dx * speed / l;
  *vy = dy * speed / l;
}

void beast_lob(struct Beast* b, int gravity, int ticks, int* vx, int* vy){
  *vx = (wick.x + wick.vx * ticks / 2 - b->x) / ticks;
  *vy = (wick.y - b->y) / ticks - gravity * ticks / 2;
}

int beast_strike(int x, int y, int r, int points){
  int dx = wick.x - x;
  int dy = wick.y - y;
  r += 700;
  if (num_abs(dx) > r || num_abs(dy) > r) return 0;
  if ((dx >> 4) * (dx >> 4) + (dy >> 4) * (dy >> 4) > (r >> 4) * (r >> 4)) return 0;
  return flame_hurt(points, x, y);
}

/* ---- Harm ---- */

int beast_at(int x, int y, int r, int* mask){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->spent || mask[i >> 5] >> (i & 31) & 1) continue;
    if (b->kind->touches){
      if (b->kind->touches(b, x, y, r)) return i;
      continue;
    }
    int all = r + b->kind->radius;
    int dx = b->x - x;
    int dy = b->y - y;
    if (num_abs(dx) > all || num_abs(dy) > all) continue;
    if ((dx >> 4) * (dx >> 4) + (dy >> 4) * (dy >> 4) <= (all >> 4) * (all >> 4)) return i;
  }
  return -1;
}

/* The end: usually a burst of sparks, and what it leaves. */
#define SMALL_LIFE 50                /* up to a toad: these die with a pop, and larger ones groan */
static int dying;                    /* someone is just now */
static void die(struct Beast* b){
  struct Kind* k = b->kind;
  dying = 1;
  if (!(k->flags & KIND_CALM)) saved.kills++;
  if (k->line) game_past(k->line);
  teach_beaten(k);
  if (b->thing >= 0) thing_fell(b->thing);
  if (k->dies) k->dies(b);
  else {
    int hue = b->burning ? b->burn_hue : HUE_CARBON;
    spark_fire(SPARK_SPARK, b->x, b->y, 12 + (k->radius >> 7), 900, b->vx / 2, b->vy / 2, hue);
    spark_fire(SPARK_EMBER, b->x, b->y, 8, 500, 0, -100, hue);
    /* From 340 for a drop of the Damp to 255 for a toad. */
    if (k->life <= SMALL_LIFE) sound_play(SFX_SMALL_DIES, 200, 380 - (num_min(k->radius, 3000) * 14 >> 8) + num_random(28));
    else sound_play(SFX_BEAST_DIES, 200, 300 - num_min(k->radius >> 5, 120) + num_random(40));
    if (k->flags & KIND_DAMP) scene_edit(EDIT_POUR, b->x >> 8, b->y >> 8, 2 + (k->radius >> 9), GLOOM, 110);
    else scene_edit(EDIT_POUR, b->x >> 8, b->y >> 8, 2, ASH, 90);
  }
  if (b->mark == MARK_BURSTING) spit_blast(b->x, b->y, 13, 60, HUE_CARBON, 10);
  if (!(k->flags & KIND_BOSS)){
    mote_embers(b->x, b->y, b->mark == MARK_RICH ? 12 + k->embers * 4 : b->mark ? k->embers * 2 : k->embers);
    mote_add(MOTE_FLAME, b->x, b->y, k->motes);
    if (WORN(TALLY_ASH)){
      spit_blast(b->x, b->y, 7, 20, b->burning ? b->burn_hue : saved.hue, 14);
      game_tag(TALLY_ASH);
    }
  }
  if (b->chain >= 0) chains[b->chain].used = 0;
  b->kind = NULL;
  if (beast_number(b) == thing_boss){
    thing_boss_dies();
    game_boss_dies();
  }
  dying = 0;
}

#define STEADY 110                   /* ticks after a daze */
void beast_daze(struct Beast* b, int ticks){
  if (b->steady) return;
  b->stun = num_max(b->stun, ticks);
  b->steady = ticks + STEADY;
}

int beast_took;

/* Up to a fifth of its life at once, and that much again only after STANDS / 5 ticks; of what goes beyond, a
 * sixteenth. */
#define STANDS 3000
#define AT_ONCE 5
int beast_bears(struct Beast* b, int points){
  int room = num_max(0, b->most * 64 / AT_ONCE - b->bore) >> 6;
  if (points > room) points = room + (points - room + num_random(16) >> 4);
  b->bore += points << 6;
  return points;
}

/* Rime flies off one that pale fire has struck, in a ring: a few flakes when it
 * has only got colder, many when it has frozen stiff. Their directions are
 * counted out and not thrown, so that a cold spit does not move the dice of
 * everything that comes after it. */
#define RIME_FLAKES 6                /* off one that got colder; three times as many off one that froze */
#define RIME_FLIES 360               /* 1/256 cells a tick */
static void shed_rime(struct Beast* b, int froze){
  int n = froze ? RIME_FLAKES * 3 : RIME_FLAKES;
  int speed = froze ? RIME_FLIES * 2 : RIME_FLIES;
  for (int i = 0; i < n; i++){
    int a = i * TURN / n + b->age * 37;
    spark_add(SPARK_FLAKE, b->x, b->y, num_cos(a) * speed >> 12, (num_sin(a) * speed >> 12) - 80, 18 + (i & 3) * 6, fire_tone(HUE_CRYOLITE, 6), 1 + (i & 1));
  }
}

int beast_harm(struct Beast* b, int points, int hue, int x, int y, int vx, int vy){
  struct Kind* k = b->kind;
  beast_took = 0;
  if (!k || b->doomed) return 0;
  int boss = k->flags & KIND_BOSS;
  int firm = k->flags & (KIND_BOSS | KIND_FIRM);
  if (hue < HUES && k->weak >> hue & 1) points *= 2;
  if (hue < HUES && k->proof >> hue & 1) points = (points + 3) / 4;
  if (WORN(TALLY_HOB) && play.flame * 3 < game_most()){
    points *= 2;
    game_tag(TALLY_HOB);
  }
  if (WORN(TALLY_ROOK) && wick.y < b->y - 5000){
    points += points / 2;
    game_tag(TALLY_ROOK);
  }
  if (k->struck) points = k->struck(b, points, hue, x, y);
  if (points <= 0) return 0;
  if (WORN(TALLY_JORUN) && b->burning && b->burn_hue != hue && points > 2){
    b->burning = 0;
    points += 14;
    game_tag(TALLY_JORUN);
    spark_fire(SPARK_SPARK, b->x, b->y, 24, 1300, 0, 0, hue);
    sound_play(SFX_WHOOSH, 160, 300);
  }
  if (b->chill >= CHILL_FROZEN && points > 2){
    /* It bursts out of the ice. */
    points *= 3;
    b->chill = 0;
    sound_play(SFX_GLASS, 230, 256);
    spark_burst(SPARK_SPARK, b->x, b->y, 16, 900, 0, 0, 30, skin_mix(170, 210, 240, 0), 1);
  }
  /* What the world does to it, a hue past the last one, counts as it is. */
  b->life -= boss && hue < HUES && !(k->flags & KIND_PACED) ? beast_bears(b, points) : points;
  beast_took = points;
  b->flash = points > 2 ? 13 : num_max(b->flash, 5);
  b->told = TOLD;
  if (points > 2){
    game_alarm();
    int voice = k->voice ? k->voice : 320 - num_min(k->radius >> 5, 140);
    if (b->age - b->cried >= CRIES_APART || b->age < b->cried){
      b->cried = b->age;
      sound_play(boss ? SFX_BOSS_HURT : SFX_BEAST_HURT, 150, voice + num_random(50));
    }
    if (!firm){
      int part = k->flags & KIND_FLIES ? 5 : 9;
      b->vx += vx / part;
      b->vy += vy / part;
    }
  }
  if (hue == HUE_CRYOLITE){
    b->burning = 0;
    if (!boss){
      b->chill += points * 7;
      int froze = b->chill >= CHILL_FROZEN && b->chill - points * 7 < CHILL_FROZEN;
      if (froze){
        b->chill = CHILL_FROZEN + 150;
        sound_play(SFX_FREEZE, 220, 300);
      }
      if (!(k->flags & KIND_CALM)) shed_rime(b, froze);
    }
  } else if (hue < HUES && hue != HUE_COPPER && !(k->flags & KIND_WET) && !(k->proof >> hue & 1)){
    b->chill = 0;
    b->burning = num_max(b->burning, hue == HUE_STRONTIUM ? 260 : hue == HUE_SULPHUR ? 200 : 110);
    b->burn_hue = hue;
  }
  if (hue == HUE_MAGNESIUM && !firm) beast_daze(b, 34);
  if (b->life > 0) return 0;
  if (k->ends && k->ends(b)){
    b->life = 1;
    return 0;
  }
  /* Whoever bursts may take others along, and those yet others: each waits for
   * its turn in beast_tick. */
  b->doomed = 1;
  if (!boss && !(k->flags & KIND_CALM)) game_stop(2);
  if (!dying) die(b);
  return 1;
}

/* What the two below do. If open is set, walls and floors keep it off. */
static void harm_around(int x, int y, int r, int points, int hue, int open){
  int mask[2];
  int hit;
  mask[0] = 0;
  mask[1] = 0;
  while ((hit = beast_at(x, y, r, mask)) >= 0){
    struct Beast* b = &beasts[hit];
    mask[hit >> 5] |= 1 << (hit & 31);
    if (open && !beast_way(x, y, b->x, b->y)) continue;
    int dx = b->x - x;
    int dy = b->y - y;
    int l = num_length(num_clamp(dx, -30000, 30000), num_clamp(dy, -30000, 30000)) + 1;
    int part = 256 - num_min(l, r) * 150 / r;
    beast_harm(b, num_max(1, points * part >> 8), hue, x, y, dx * points * 90 / l, dy * points * 90 / l - points * 40);
  }
}

void beast_harm_around(int x, int y, int r, int points, int hue){ harm_around(x, y, r, points, hue, 0); }

void beast_harm_wave(int x, int y, int r, int points, int hue){ harm_around(x, y, r, points, hue, 1); }

int beast_way(int x0, int y0, int x1, int y1){
  int dx = x1 - x0;
  int dy = y1 - y0;
  int n = (num_max(num_abs(dx), num_abs(dy)) >> 9) + 1;
  for (int i = 1; i < n; i++) if (grip_firm(x0 + dx / n * i, y0 + dy / n * i)) return 0;
  return 1;
}

struct Beast* beast_target(int x, int y, int dx, int dy, int range){
  struct Beast* best = NULL;
  int least = 1 << 30;
  range <<= 8;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || ((b->kind->flags & KIND_HIDDEN) && !b->shown)) continue;
    int ex = b->x - x;
    int ey = b->y - y;
    if (num_abs(ex) > range || num_abs(ey) > range) continue;
    int l = num_length(ex, ey) + 1;
    int along = ((ex >> 2) * dx + (ey >> 2) * dy) / ((l >> 2) + 1);        /* 256: straight ahead */
    if ((dx | dy) && along < 205) continue;                                /* 37 degrees to either side */
    int cost = l + (dx | dy ? (256 - along) * 160 : 0);
    if (cost >= least || l > range || !beast_way(x, y, b->x, b->y)) continue;
    least = cost;
    best = b;
  }
  return best;
}

/* ---- One tick ---- */

/* It has moved: is it too close to another one that wants room for itself, then it gives way a little. One that walks
 * does so along what it walks on. */
static void give_way(struct Beast* b, int me){
  struct Kind* k = b->kind;
  int wide = k->room ? k->room : k->radius;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* o = &beasts[i];
    if (i == me || !o->kind || !(o->kind->flags & KIND_ROOM)) continue;
    int near = (wide + (o->kind->room ? o->kind->room : o->kind->radius)) * 7 / 8;
    int dx = b->x - o->x;
    int dy = b->y - o->y;
    if (num_abs(dx) >= near || num_abs(dy) >= near) continue;
    if (dx == 0 && dy == 0) dx = i < me ? 1 : -1;
    int push = num_min((near - num_max(num_abs(dx), num_abs(dy))) / 8 + 24, 160);
    int x = b->x;
    int y = b->y;
    if (k->flags & KIND_FLIES){
      x += dx > 0 ? push : -push;
      y += dy > 0 ? push / 2 : -push / 2;
    } else {
      int ahead = dy * b->nx - dx * b->ny >= 0 ? push : -push;
      x += -b->ny * ahead >> 8;
      y += b->nx * ahead >> 8;
    }
    if (grip_firm(x, y)) continue;
    b->x = x;
    b->y = y;
  }
}

/* Nor does Wick stand in somebody: on the ground he is pressed to the side, gently enough that he can still run past.
 * Only by those that want room for themselves and walk. */
#define PRESS_MOST 330               /* 1/256 cells in a tick; he runs at 575 */
static void press_aside(struct Beast* b){
  struct Kind* k = b->kind;
  int wide = (k->room ? k->room : k->radius) + 800;
  int dx = wick.x - b->x;
  if (num_abs(dx) >= wide || wick.y > b->y + wide || wick.y < b->y - (k->top ? k->top << 8 : wide)) return;
  if (wick.mode != HERO_HOLDS || wick.ny > -170 || wick.dash || play.held || play.died) return;
  int push = num_min((wide - num_abs(dx)) / 6 + 40, PRESS_MOST);
  int side = dx < 0 ? -1 : 1;
  if (!grip_firm(wick.x + side * (push + 900), wick.y)) wick.x += side * push;
}

/* Fire, water and cold on its body. */
static void suffer(struct Beast* b){
  struct Kind* k = b->kind;
  int fire = 0;
  int wet = 0;
  int acid = 0;
  int hue = 0;
  int r = k->radius * 3 / 4;
  for (int n = 0; n < 5; n++){
    int cx = b->x + (n == 1 ? r : n == 2 ? -r : 0) >> 8;
    int cy = b->y + (n == 3 ? r : n == 4 ? -r : 0) >> 8;
    int c = world_at(cx, cy);
    int mat = CELL_MAT(c);
    if (mat == FLAME || mat == BURNING || mat == COKE || mat == LAVA || mat == HOTMETAL){
      fire++;
      if (mat != LAVA) hue = FIRE_HUE(CELL_COL(c));
    }
    if (mat == WATER || mat == GLOW) wet++;
    if (mat == ACID) acid++;
  }
  if (fire && !(k->flags & KIND_WET) && b->age % 8 == 0) beast_harm(b, 2 + fire, hue, b->x, b->y, 0, 0);
  if (!b->kind) return;
  if (acid && b->age % 10 == 0) beast_harm(b, 3, HUES, b->x, b->y, 0, 0);
  if (!b->kind) return;
  if (wet > 1) b->burning = 0;
  if (b->burning){
    b->burning--;
    if (b->age % 16 == 0){
      /* The fire it already has on it is no new hit: that would feed it for ever, and
       * magnesium's would never let it move again. */
      int left = b->burning;
      int stun = b->stun;
      beast_harm(b, b->burn_hue == HUE_SULPHUR ? 3 : 2, b->burn_hue, b->x, b->y, 0, 0);
      if (!b->kind) return;
      b->burning = left;
      b->stun = stun;
    }
    if (b->burning > 60) b->burning = num_min(b->burning, 300);
    if (b->age % 5 == 0) spark_fire(SPARK_EMBER, b->x + num_spread(k->radius), b->y + num_spread(k->radius), 1, 160, 0, -120, b->burn_hue);
    if (b->age % 14 == 0) scene_edit(EDIT_FIRE, (b->x + num_spread(k->radius)) >> 8, (b->y + num_spread(k->radius)) >> 8, 1, b->burn_hue, 60);
    if (WORN(TALLY_FITCH) && b->age % 20 == 0){
      int mask[2];
      int me = beast_number(b);
      mask[0] = me < 32 ? 1 << me : 0;
      mask[1] = me < 32 ? 0 : 1 << (me - 32);
      int other = beast_at(b->x, b->y, 30 << 8, mask);
      if (other >= 0 && !beasts[other].burning){
        beast_harm(&beasts[other], 3, b->burn_hue, b->x, b->y, 0, 0);
        game_tag(TALLY_FITCH);
      }
    }
  }
}

static struct Beast* acting;         /* whose turn it is in beast_tick, NULL between two of them */

/* What flies about by itself, a spit or a stone, belongs to the nearest of those who see him. */
void beast_blame(int points){
  struct Beast* who = acting;
  for (int i = 0; !acting && i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->kind->flags & KIND_CALM || !b->sees || (who && who->far <= b->far)) continue;
    who = b;
  }
  if (who && who->kind) teach_costs(who->kind, points);
}

/* Those far from the picture sleep. A boss never does, nor does one of KIND_AWAKE or one of those Wick is shut in
 * with, in however wide a hall: he cannot get out before it has come to him. */
static int awake(struct Beast* b){
  if (b->kind->flags & (KIND_BOSS | KIND_AWAKE) || game_near(b->x, b->y, AWAKE)) return 1;
  return thing_left() && b->thing >= 0 && thing_same(land->thing[b->thing].kind, "wave");
}

/* One tick for all of them that are awake. */
void beast_tick(void){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    struct Kind* k = b->kind;
    if (!k) continue;
    if (b->doomed){
      die(b);
      continue;
    }
    b->age++;
    if (b->flash) b->flash--;
    if (b->told) b->told--;
    if (b->bore > 0) b->bore -= num_max(1, b->most * 64 / STANDS);
    if (b->steady) b->steady--;
    if (!awake(b)) continue;
    int dx = num_clamp(wick.x - b->x, -200000, 200000) >> 4;
    int dy = num_clamp(wick.y - b->y, -200000, 200000) >> 4;
    b->far = num_length(dx, dy) >> 4;
    if ((b->age + i) % SIGHT_EVERY == 0) b->sees = b->far < 230 && !play.died && beast_way(b->x, b->y, wick.x, wick.y);
    suffer(b);
    if (!b->kind) continue;
    if (b->stun > 0) b->stun--;
    if (b->chill > 0 && (b->chill >= CHILL_FROZEN || b->age % 2 == 0)){
      b->chill--;
      if (b->chill == CHILL_FROZEN - 1) b->chill = 0;
    }
    if (b->chill >= CHILL_FROZEN || b->stun > 0){
      /* It drops like a stone, or hangs where it is. */
      if (!(k->flags & (KIND_BOSS | KIND_FIRM))){
        b->vx = b->vx * 15 / 16;
        beast_fall(b, k->radius * 3 / 4, b->chill >= CHILL_FROZEN || (k->flags & KIND_FLIES));
      }
      if (b->chill >= CHILL_FROZEN) continue;
    } else {
      /* What is cold is slow. */
      if (b->chill > 40 && b->age & 1) continue;
      int x = b->x;
      int y = b->y;
      acting = b;
      b->timer++;
      k->think(b);
      if (b->kind && k->flags & KIND_ROOM && (b->x != x || b->y != y)) give_way(b, i);
      if (b->mark == MARK_SWIFT && b->age & 1 && b->kind){
        b->timer++;
        k->think(b);
      }
      acting = NULL;
    }
    if (!b->kind) continue;
    if (k->touch && b->far < 40 + (k->radius >> 8) && !k->touches){
      acting = b;
      beast_strike(b->x, b->y, k->radius, k->touch);
      acting = NULL;
    }
    if (b->far < 80 && (k->flags & (KIND_ROOM | KIND_FLIES)) == KIND_ROOM) press_aside(b);
    if (b->sees && b->far < 200 && !(k->flags & KIND_CALM)) play.fight = num_min(play.fight, 120);
  }
}

/* What is left of the life of one that has been hit, as a row of little embers above it: each is a fifth. */
#define FIFTHS 5
#define FIFTH_WIDE 4                 /* cells */
static void draw_life(struct Beast* b){
  struct Kind* k = b->kind;
  if (!b->told || k->flags & (KIND_BOSS | KIND_CALM) || (k->flags & KIND_HIDDEN && !b->shown) || b->life <= 0) return;
  int left = (b->life * FIFTHS + b->most - 1) / num_max(b->most, 1);
  int y = b->y - ((k->top ? k->top : (k->radius >> 8) + 6) << 8);
  unsigned black = skin_mix(5, 4, 6, 0);
  for (int i = 0; i < FIFTHS; i++){
    int x = b->x + ((i * 2 - FIFTHS + 1) * FIFTH_WIDE << 7);
    scene_speck(x, y, 3, black);
    scene_speck(x, y, i < left ? 2 : 1, fire_tone(HUE_CARBON, i < left ? 5 : 1));
    if (i < left) scene_speck(x, y, 1, fire_tone(HUE_CARBON, 7));
  }
}

/* What pale fire has done to one is seen on it from the first spit on: it
 * pales, the more the colder it is, and rime sits on it. One that is frozen
 * stiff is white all over, a statue of itself. */
#define HOAR_RED 44                  /* what the tones of one that is frozen gain, 64 an octave: towards white, and blue most */
#define HOAR_GREEN 60
#define HOAR_BLUE 80
#define HOAR_SPECKS 14               /* specks of rime on one that is frozen; fewer on one that is only cold */

/* What skin_tint has to be for a creature as cold as this one. */
static unsigned hoar_tint(struct Beast* b){
  /* One that is only cold gains up to three quarters of that, so that freezing is a step that is seen. */
  int part = b->chill >= CHILL_FROZEN ? CHILL_FROZEN * 4 : b->chill * 3;
  return TONE(HOAR_RED * part / (CHILL_FROZEN * 4), HOAR_GREEN * part / (CHILL_FROZEN * 4), HOAR_BLUE * part / (CHILL_FROZEN * 4));
}

/* The rime on a cold creature, as bright specks. They keep their places on its
 * body from tick to tick, so that they are seen to sit on it and not to hang in
 * the air round it. */
static void draw_hoar(struct Beast* b){
  struct Kind* k = b->kind;
  int frozen = b->chill >= CHILL_FROZEN;
  int n = frozen ? HOAR_SPECKS : 2 + b->chill * (HOAR_SPECKS - 4) / CHILL_FROZEN;
  int r = k->radius;
  /* Its body: as wide as its round, and from there up to under where its life is shown. */
  int top = k->top ? (k->top - 6) << 8 : r;
  for (int i = 0; i < n; i++){
    /* A place on it that is the same in every tick. */
    unsigned at = (unsigned)(i * 7 + 3) * 2654435761u;
    int dx = ((int)(at >> 10 & 255) - 128) * r >> 7;
    int dy = (r >> 1) - ((int)(at >> 20 & 255) * (top + (r >> 1)) >> 8);
    scene_speck(b->x + dx, b->y + dy, (frozen && !(i & 3) ? 2 : 1) + SPARK_ADD, fire_tone(HUE_CRYOLITE, frozen ? 7 : 5));
  }
}

/* Put one of them into the scene if it can be seen, with its light if it burns
 * and its rime if it is cold. */
static void draw_one(struct Beast* b){
  if (!(b->kind->flags & KIND_BOSS) && !game_near(b->x, b->y, 40 + (b->kind->radius >> 8))) return;
  /* Rime is for what lives: a lever or a lantern that a cold spit has struck stays as it is. */
  int cold = b->chill && !(b->kind->flags & KIND_CALM);
  if (b->burning && b->burning & 2) skin_tint = TONE(12, 4, 0) << 2;
  else if (cold) skin_tint = hoar_tint(b);
  b->kind->draw(b);
  skin_tint = 0;                     /* a kind that is not drawn from a skin has not used it up */
  draw_life(b);
  if (b->burning) fire_lamp(b->x, b->y, 9, b->burn_hue, 520);
  if (cold) draw_hoar(b);
  if (b->chill >= CHILL_FROZEN && (b->age & 7) == 0) spark_add(SPARK_GLINT, b->x + num_spread(b->kind->radius), b->y + num_spread(b->kind->radius), 0, 0, 14, fire_tone(HUE_CRYOLITE, 5), 1 + SPARK_ADD);
}

/* First what hangs or stands about, levers and lanterns and the like, so that nobody who fights is hidden behind it. */
void beast_draw(void){
  for (int i = 0; i < BEASTS; i++) if (beasts[i].kind && beasts[i].kind->flags & KIND_CALM) draw_one(&beasts[i]);
  for (int i = 0; i < BEASTS; i++) if (beasts[i].kind && !(beasts[i].kind->flags & KIND_CALM)) draw_one(&beasts[i]);
}

/* ---- Chains ---- */

int chain_new(int n, int x, int y){
  for (int i = 0; i < CHAINS; i++){
    struct Chain* c = &chains[i];
    if (c->used) continue;
    c->used = 1;
    c->n = num_min(n, LINKS);
    for (int k = 0; k < c->n; k++){
      c->x[k] = x;
      c->y[k] = y;
      c->px[k] = x;
      c->py[k] = y;
    }
    return i;
  }
  return -1;
}

/* Bring point k to within `distance` of the one before it. */
static void link(struct Chain* c, int k, int distance){
  int dx = c->x[k] - c->x[k - 1];
  int dy = c->y[k] - c->y[k - 1];
  int l = num_length(num_clamp(dx, -30000, 30000), num_clamp(dy, -30000, 30000));
  if (l <= distance) return;
  c->x[k] = c->x[k - 1] + dx * distance / l;
  c->y[k] = c->y[k - 1] + dy * distance / l;
}

void chain_follow(int chain, int x, int y, int distance){
  if (chain < 0) return;
  struct Chain* c = &chains[chain];
  c->x[0] = x;
  c->y[0] = y;
  for (int k = 1; k < c->n; k++) link(c, k, distance);
}

void chain_hang(int chain, int x, int y, int distance, int gravity){
  if (chain < 0) return;
  struct Chain* c = &chains[chain];
  c->x[0] = x;
  c->y[0] = y;
  for (int k = 1; k < c->n; k++){
    int vx = c->x[k] - c->px[k];
    int vy = c->y[k] - c->py[k];
    c->px[k] = c->x[k];
    c->py[k] = c->y[k];
    c->x[k] += vx - (vx >> 5);
    c->y[k] += vy - (vy >> 5) + gravity;
  }
  for (int again = 0; again < 2; again++) for (int k = 1; k < c->n; k++) link(c, k, distance);
}
