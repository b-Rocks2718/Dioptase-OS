/* Sparks, dust and flying matter; see spark.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"

/* One of them. Places in 1/256 cells, speeds per tick. */
struct Spark {
  int x;
  int y;
  int vx;
  int vy;
  short life;                        /* ticks left; 0 is a free place */
  short born;                        /* how many it had */
  short kind;
  short size;
  unsigned tone;
  int cell;                          /* what it carries */
};

/* A cloud: a handful of balls around a place that all do the same. */
struct Cloud {
  int life;                          /* ticks it has altogether; 0 is a free place */
  int age;                           /* below 0 it is not to be seen yet */
  int x;
  int y;
  int vx;
  int vy;
  int size;
  int colour;
  unsigned tint;                     /* see skin_tint */
  int turn;                          /* angle: no two look alike */
};
static struct Cloud clouds[SPARK_CLOUDS];
static int next_cloud;
static unsigned cloud_seed = 1;      /* their own, for chance in the game must not depend on what is only looked at */

static struct Spark* sparks;         /* SPARKS */
static int next;                     /* where to look for a free place */
static int seen_debris;

int spark_init(void){
  sparks = (struct Spark*)plat_shared_pages(SPARKS * sizeof(struct Spark));
  return sparks ? 0 : -1;
}

void spark_clear(void){
  for (int i = 0; i < SPARKS; i++) sparks[i].life = 0;
  for (int i = 0; i < SPARK_CLOUDS; i++) clouds[i].life = 0;
  seen_debris = edit_news->debris_count;
}

/* A free place, or one that is taken away from an older spark. */
static struct Spark* place(void){
  for (int i = 0; i < 24; i++){
    next = next + 1 < SPARKS ? next + 1 : 0;
    if (!sparks[next].life) break;
  }
  return &sparks[next];
}

void spark_add(int kind, int x, int y, int vx, int vy, int life, unsigned tone, int size){
  struct Spark* s = place();
  s->kind = kind;
  s->x = x;
  s->y = y;
  s->vx = vx;
  s->vy = vy;
  s->life = life;
  s->born = life;
  s->tone = tone;
  s->size = size;
}

void spark_carry(int x, int y, int vx, int vy, int cell){
  struct Spark* s = place();
  s->kind = SPARK_CARRY;
  s->x = x;
  s->y = y;
  s->vx = vx;
  s->vy = vy;
  s->life = 400;
  s->born = 400;
  s->tone = shade_tone[CELL_COL(cell)] & 0x3FFFFFFF;
  if (CELL_MAT(cell) >= FLAME && CELL_COL(cell) >= COL_FLAME && CELL_COL(cell) < COL_OWN) s->tone = fire_tone(COL_HUE(CELL_COL(cell)), 6);
  s->size = 1;
  s->cell = cell;
}

void spark_burst(int kind, int x, int y, int count, int speed, int vx, int vy, int life, unsigned tone, int size){
  for (int i = 0; i < count; i++){
    int a = num_random(TURN);
    int v = num_random(speed) + (speed >> 3);
    spark_add(kind, x, y, vx + (num_cos(a) * v >> 12), vy + (num_sin(a) * v >> 12), life / 2 + num_random(life), tone, size);
  }
}

void spark_fire(int kind, int x, int y, int count, int speed, int vx, int vy, int hue){
  for (int i = 0; i < count; i++){
    int a = num_random(TURN);
    int v = num_random(speed) + (speed >> 3);
    int heat = 3 + num_random(5);
    spark_add(kind, x + num_spread(200), y + num_spread(200), vx + (num_cos(a) * v >> 12), vy + (num_sin(a) * v >> 12),
              10 + num_random(26), fire_tone(hue, heat), (heat > 5 ? 2 : 1) + SPARK_ADD);
  }
}

/* 0 .. n - 1, for clouds. */
static int cloud_random(int n){
  cloud_seed = cloud_seed * 1103515245 + 12345;
  return (int)(cloud_seed >> 16) % n;
}

void spark_cloud(int x, int y, int vx, int vy, int size, int life, int colour){
  struct Cloud* c = &clouds[next_cloud];
  next_cloud = (next_cloud + 1) % SPARK_CLOUDS;
  c->life = life;
  c->age = 0;
  c->x = x;
  c->y = y;
  c->vx = vx;
  c->vy = vy;
  c->size = size;
  c->colour = colour;
  c->tint = 0;
  c->turn = cloud_random(TURN);
}

/* One that blazes in the colour of a fire. */
static void fire_cloud(int x, int y, int vx, int vy, int size, int life, unsigned blaze){
  int which = next_cloud;
  spark_cloud(x, y, vx, vy, size, life, SKIN_WHITE);
  clouds[which].tint = blaze;
}

#define SMOKE_COMES 7                /* ticks: the fire of a blast hides its smoke as long as that */

void spark_smoke(int x, int y, int r){
  int n = num_min(1 + r / 5, 6);
  for (int i = 0; i < n; i++){
    int a = i * TURN / n + cloud_random(200);
    int far = r * (60 + cloud_random(80));
    spark_cloud(x + (num_cos(a) * far >> 12), y + (num_sin(a) * far >> 12), num_cos(a) * r >> 10, (num_sin(a) * r >> 11) - 120 - cloud_random(160),
                r * (80 + cloud_random(70)), 40 + r + cloud_random(30), SKIN_SMOKE);
  }
}

void spark_blast(int x, int y, int r, int hue){
  int from = next_cloud;
  int n = num_min(2 + r / 4, 7);
  spark_smoke(x, y, r);
  for (; from != next_cloud; from = (from + 1) % SPARK_CLOUDS) clouds[from].age = -SMOKE_COMES;
  for (int i = 0; i < n; i++){
    int a = i * TURN / n + cloud_random(160);
    int far = r * (70 + cloud_random(110));
    fire_cloud(x + (num_cos(a) * far >> 12), y + (num_sin(a) * far >> 12), num_cos(a) * r >> 8, num_sin(a) * r >> 8, r * (100 + cloud_random(80)), 10 + r / 2 + cloud_random(10),
               i & 1 ? fire_blaze(hue, 0, 190) : fire_blaze(hue, 30, 250));
  }
  fire_cloud(x, y, 0, 0, r * 230, 10 + r / 3, fire_blaze(hue, 80, 256));
  fire_cloud(x, y, 0, 0, r * 150, 8 + r / 3, fire_blaze(hue, 200, 256));
}

/* They rise and slow down. Under a roof they stay. */
static void clouds_drift(void){
  for (int i = 0; i < SPARK_CLOUDS; i++){
    struct Cloud* c = &clouds[i];
    if (!c->life) continue;
    if (++c->age >= c->life){
      c->life = 0;
      continue;
    }
    if (c->age < 0) continue;
    c->vx -= c->vx >> 4;
    c->vy -= (c->vy + 60) >> 4;
    int x = num_max(c->x + c->vx, 0);
    int y = num_max(c->y + c->vy, 0);
    if (IS_FIRM(CELL_MAT(world_at(x >> 8, y >> 8)))) continue;
    c->x = x;
    c->y = y;
  }
}

/* Where the balls of a cloud are, by its size: an angle, how far out, how large, and when in
 * its life it begins to dwindle, all in 1/256. */
#define PUFFS 6
static short puff[24] = {
  0, 0, 150, 176,   20, 104, 112, 96,   230, 112, 96, 136,
  420, 100, 118, 70,   610, 108, 90, 120,   820, 98, 104, 150
};

void spark_draw_clouds(void){
  for (int i = 0; i < SPARK_CLOUDS; i++){
    struct Cloud* c = &clouds[i];
    int reach = c->size >> 8;
    int x = (c->x >> 8) - scene->view.x;
    int y = (c->y >> 8) - scene->view.y;
    if (!c->life || c->age < 0 || x < -reach || y < -reach || x >= SCREEN_W + reach || y >= SCREEN_H + reach) continue;
    int part = c->age * 256 / c->life;
    int grown = part < 48 ? 90 + part * 166 / 48 : 256;
    skin_open();
    skin_tint = c->tint;
    for (int k = 0; k < PUFFS; k++){
      short* p = puff + k * 4;
      int left = part > p[3] ? 256 - (part - p[3]) * 256 / (256 - p[3]) : 256;
      int r = (c->size * p[2] >> 8) * grown >> 8;
      int far = (c->size * p[1] >> 8) * grown >> 8;
      r = r * left >> 8;
      if (r < 200) continue;
      skin_ball(c->x + (num_cos(p[0] + c->turn) * far >> 12), c->y + (num_sin(p[0] + c->turn) * far * 3 >> 14), r, c->colour);
    }
    skin_close(0);
  }
}

void spark_debris(void){
  int now = edit_news->debris_count;
  if (now - seen_debris > DEBRIS) seen_debris = now - DEBRIS;
  for (; seen_debris != now; seen_debris++){
    struct Rubbish* r = &edit_news->debris[seen_debris & (DEBRIS - 1)];
    int dx = r->x - r->from_x;
    int dy = r->y - r->from_y;
    int l = num_length(dx, dy) + 1;
    int v = 300 + num_random(700);
    int c = r->cell;
    int mat = CELL_MAT(c);
    /* A solid comes down as rubble in its own colour, wood as splinters. */
    if (mat >= LOOSE_END && mat != BURNING && mat != COKE) c = CELL(mat == WOOD || mat == COAL ? COALDUST : RUBBLE, CELL_COL(c));
    if (mat == BURNING || mat == COKE) c = CELL(CINDER, CELL_COL(c));
    if (mat < GAS_END) continue;
    spark_carry(r->x << 8, r->y << 8, dx * v / l + num_spread(200), dy * v / l - 200 - num_random(300), c);
  }
}

void spark_tick(void){
  clouds_drift();
  for (int i = 0; i < SPARKS; i++){
    struct Spark* s = &sparks[i];
    if (!s->life) continue;
    s->life--;
    int x = s->x + s->vx;
    int y = s->y + s->vy;
    int kind = s->kind;
    if (x < 0 || y < 0){
      s->life = 0;
      continue;
    }
    int mat = CELL_MAT(world_at(x >> 8, y >> 8));
    if (kind == SPARK_EMBER){
      s->vx += num_spread(24);
      s->vx -= s->vx >> 5;
      s->vy -= 7;
      s->vy -= s->vy >> 5;
      if (mat >= GAS_END) s->life = 0;
    } else if (kind == SPARK_SPARK){
      s->vy += 38;
      if (IS_FIRM(mat)){
        /* Off the side it came from. */
        if (IS_FIRM(CELL_MAT(world_at(s->x >> 8, y >> 8)))) s->vy = -s->vy / 3;
        if (IS_FIRM(CELL_MAT(world_at(x >> 8, s->y >> 8)))) s->vx = -s->vx / 2;
        s->life -= s->life >> 2;
        continue;
      }
      if (IS_LIQUID(mat)) s->life = 0;
    } else if (kind == SPARK_CARRY){
      s->vy = num_min(s->vy + 44, 1500);
      if (mat >= GAS_END){
        /* It stays in the last free cell. */
        scene_edit(EDIT_CELL, s->x >> 8, s->y >> 8, 0, s->cell, 0);
        s->life = 0;
        continue;
      }
    } else if (kind == SPARK_DUST || kind == SPARK_FLAKE){
      s->vx -= s->vx >> 4;
      s->vy -= s->vy >> 4;
      s->vx += num_spread(5);
      s->vy += kind == SPARK_DUST ? 2 : 1;
      if (IS_FIRM(mat)) continue;
    } else {
      s->vx -= s->vx >> 3;
      s->vy -= s->vy >> 3;
    }
    s->x = x;
    s->y = y;
  }
}

void spark_draw(void){
  int x0 = scene->view.x;
  int y0 = scene->view.y;
  for (int i = 0; i < SPARKS; i++){
    struct Spark* s = &sparks[i];
    if (!s->life) continue;
    int x = (s->x >> 8) - x0;
    int y = (s->y >> 8) - y0;
    if ((unsigned)x >= SCREEN_W || (unsigned)y >= SCREEN_H) continue;
    unsigned t = s->tone;
    /* Everything fades in its last ticks, embers flicker as well. */
    int left = s->life;
    int dim = left < 16 ? (16 - left) * 4 : 0;
    if (s->kind == SPARK_EMBER) dim += num_random(24);
    if (dim && s->kind != SPARK_CARRY) t = shade_dimmed(t, dim);
    scene_speck(s->x, s->y, s->size, t);
  }
}
