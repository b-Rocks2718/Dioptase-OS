/* The creatures of Rootwell: dust moths, snapping plants and the fig, silk grubs,
 * weevils, puffcaps and cocoons. They are painted (data/2.fig) and move by the
 * moves of tools/parts/poses2.py. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "grip.h"
#include "land.h"
#include "skin.h"
#include "act.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "beast.h"
#include "flame.h"
#include "mote.h"
#include "spit.h"
#include "sound.h"
#include "thing.h"
#include "strata.h"
#include "stratum2.h"

/* The kind of the dust moths: the Mother's name begins as theirs does, so they
 * are told apart by the kind itself. */
static struct Kind* moth_kind;

/* Is a beast a dust moth? */
static int is_moth(struct Beast* b){
  return b->kind && b->kind == moth_kind;
}

/* Did it come with a wave of a brawl? Such a one was called out of the earth
 * for Wick: it must not wait somewhere out of sight, asleep or in the dark,
 * while the brawl waits for it to fall. */
static int from_wave(struct Beast* b){
  return b->hunts;
}

/* A burst of something soft: scales, silk, spores. */
static void puff_of(int x, int y, int count, int colour){
  spark_burst(SPARK_FLAKE, x, y, count, 500, 0, -60, 60, skin_tone[colour], 1);
}

int on_oval(int cx, int cy, int w, int h, int x, int y, int r){
  int a = w + r;
  int c = h + r;
  int dx = x - cx;
  int dy = y - cy;
  if (num_abs(dx) > a || num_abs(dy) > c) return 0;
  int u = dx * 64 / (a >> 2);
  int v = dy * 64 / (c >> 2);
  return u * u + v * v <= 65536;
}

/* What a body like that does to Wick when he runs into it. */
static void oval_touch(struct Beast* b, int cx, int cy, int w, int h){
  if (b->far < 60 && b->kind->touch && on_oval(cx, cy, w, h, wick.x, wick.y, 700)) flame_hurt(b->kind->touch, cx, cy);
}

/* ---- Dust moth: drinks light ---- */

/* It flies to the brightest light near it (lure_find) and drinks it: a lamp
 * grows dim, a flare burns down sooner, and Wick loses flame while it flutters
 * around his head. What it drinks makes it fat and slow. Fire catches in its
 * wings at once; then it flies wild, drops burning scales on whatever is below,
 * and goes out in a puff of sparks, larger the fatter it was. */
#define MOTH_FLIES 0
#define MOTH_FEEDS 1
#define MOTH_SITS 2
#define MOTH_ROUND 3                 /* going round something between it and its light */
#define MOTH_ROUND_TICKS 45          /* how long it goes sideways before it tries again */
#define MOTH_SIGHT 190               /* cells it sees light at */
#define MOTH_SPEED 470               /* 1/256 cells a tick, when thin */
#define MOTH_CLOSE 14                /* cells from a light at which it drinks */
#define MOTH_DRINKS 2                /* sixteenths of a point it takes from Wick a tick */

/* Choose the light to fly to, and look for fire that is not on the list of lights yet:
 * two places a time are enough, since every moth looks. */
static void moth_look(struct Beast* b){
  int lx;
  int ly;
  int which;
  int kind = lure_find(b->x, b->y, MOTH_SIGHT, play.arena[2] != 0, &lx, &ly, &which);
  /* While the Mother drinks her brood keeps still, wherever it is: nothing
   * flies between Wick and her then, and nothing else wants him. */
  if (play.arena[2] && mother_drinks()) kind = LURE_NONE;
  /* One that came with a wave finds Wick even where no light shows him the
   * way. */
  if (kind == LURE_NONE && !play.died && !play.held && from_wave(b)){
    kind = LURE_WICK;
    which = -1;
    lx = wick.x;
    ly = wick.y;
  }
  b->c = kind;
  b->d = which;
  b->home_x = lx;
  b->home_y = ly;
  /* Fire nearby, that nobody has seen yet? */
  for (int k = 0; k < 2; k++){
    int x = (b->x >> 8) + num_spread(70);
    int y = (b->y >> 8) + num_spread(50);
    int mat = CELL_MAT(world_at(x, y));
    if (mat == FLAME || mat == BURNING || mat == LAVA) lure_fire(x << 8, y << 8);
  }
}

/* A moth starts at a random place in its loops, so that a swarm does not fly in step. */
static void moth_begin(struct Beast* b){
  b->a = num_random(TURN);
  b->c = LURE_NONE;
}

/* A moth that has caught fire: it flies wild and upwards, sheds fire, and lasts only
 * so long. */
static void moth_burns(struct Beast* b){
  /* Wild, upwards, and shedding fire. */
  int a = b->a + b->age * 37 + num_spread(90);
  beast_fly(b, num_cos(a) * 640 >> 12, (num_sin(a) * 520 >> 12) - 160, 70, 700);
  if (b->age % 5 == 0) spark_fire(SPARK_SPARK, b->x, b->y, 1, 300, b->vx / 4, 200, b->burn_hue);
  if (b->age % 9 == 0) scene_edit(EDIT_FIRE, b->x >> 8, (b->y >> 8) + 2, 1, b->burn_hue, 140);
  if (b->age % 12 == 0) beast_harm(b, 2, HUES, b->x, b->y, 0, 0);
}

/* Fly to the light it has chosen and drink from it; without one, settle on the nearest
 * wall. */
static void moth_think(struct Beast* b){
  if (b->burning){
    moth_burns(b);
    return;
  }
  if ((b->age + beast_number(b) * 3) % 12 == 0) moth_look(b);
  int fat = b->b;
  if (b->c == LURE_NONE){
    /* In the dark it settles on whatever is close, and waits. */
    if (b->state != MOTH_SITS){
      beast_fly(b, num_sin(b->age * 7 + b->a) >> 4, 60, 20, 700);
      if (grip_firm(b->x, b->y - 1400) || grip_firm(b->x + 1400, b->y) || grip_firm(b->x - 1400, b->y)) beast_go(b, MOTH_SITS);
    } else {
      b->vx = 0;
      b->vy = 0;
    }
    return;
  }
  if (b->state == MOTH_SITS) beast_go(b, MOTH_FLIES);
  /* To the light, and round it in loops when it is there. */
  int dx = num_clamp(b->home_x - b->x, -40000, 40000);
  int dy = num_clamp(b->home_y - b->y, -40000, 40000);
  int d = num_length(dx, dy) >> 8;
  if (b->state == MOTH_ROUND){
    /* Across the way to the light, to one side, until it is past what was in
     * the way; then straight for the light again. */
    int side = b->a & 1 ? 1 : -1;
    int across = num_length(dx, dy) + 1;
    beast_fly(b, -dy * side * (MOTH_SPEED - fat) / across, dx * side * (MOTH_SPEED - fat) / across, 34, 700);
    if (b->timer > MOTH_ROUND_TICKS) beast_go(b, MOTH_FLIES);
    return;
  }
  int a = b->a + b->age * (9 + (b->a & 7));
  int loop = d < MOTH_CLOSE * 2 ? 16 : 4;
  int tx = dx + (num_cos(a) * loop >> 4);
  int ty = dy + (num_sin(a * 2) * loop >> 5) - (b->c == LURE_WICK ? 1500 : 0);
  int l = num_length(num_clamp(tx, -30000, 30000), num_clamp(ty, -30000, 30000)) + 1;
  int speed = (MOTH_SPEED - fat) * num_min(l >> 8, 40) / 40 + 60;
  beast_fly(b, tx * speed / l, ty * speed / l, 34, 700);
  /* It flies straight at the light, so a beam or a ledge between them holds it
   * up: it goes round, the other way each time it is held up again. */
  if (b->state == MOTH_FLIES && b->timer > 20 && d > MOTH_CLOSE * 3 && num_abs(b->vx) + num_abs(b->vy) < speed / 4){
    b->a ^= 1;
    beast_go(b, MOTH_ROUND);
    return;
  }
  if (d > MOTH_CLOSE){
    if (b->state == MOTH_FEEDS) beast_go(b, MOTH_FLIES);
    return;
  }
  if (b->state != MOTH_FEEDS){
    beast_go(b, MOTH_FEEDS);
    if (b->c == LURE_WICK) sound_play(SFX_FLUTTER, 150, 300 + num_random(60));
  }
  /* It drinks. From Wick his fire is seen to run into it, and heard: that is
   * where his flame goes. */
  if (b->c == LURE_WICK){
    if (!play.ember){
      lure_drink(LURE_WICK, -1, MOTH_DRINKS);
      if (b->age % 3 == 0){
        int k = num_random(6);
        spark_add(SPARK_GLINT, wick.x + (b->x - wick.x) * k / 6 + num_spread(200), wick.y + (b->y - wick.y) * k / 6 + num_spread(200),
                  (b->x - wick.x) / 24, (b->y - wick.y) / 24, 12, fire_tone(saved.hue, 6), 2 + SPARK_ADD);
      }
    }
    if (b->age % 30 == 0) sound_play(SFX_SLURP, 110, 420);
  } else if (b->age % 3 == 0) lure_drink(b->c, b->d, 1);
  if (b->age % 4 == 0) b->b = num_min(fat + 1, 200);
}

/* A moth, larger the more it has drunk. */
static void moth_draw(struct Beast* b){
  int fat = b->b;
  int size = 236 + fat / 3;
  int tilt = num_clamp(b->vx / 6, -70, 70);
  int move = b->state == MOTH_SITS ? mv_moth_sits : b->state == MOTH_FEEDS ? mv_moth_feeds : mv_moth_flies;
  skin_open();
  if (move >= 0) act_draw(move, b->age + b->a, b->x, b->y, tilt, 0, size);
  else {
    int beat = num_sin(b->age * 80) >> 4;
    skin_limb(b->x, b->y, 300, b->x - 2400, b->y - beat * 4, 900, C_PALE);
    skin_limb(b->x, b->y, 300, b->x + 2400, b->y - beat * 4, 900, C_PALE);
    skin_layer = 2;
    skin_limb(b->x, b->y - 900, 420, b->x, b->y + 1500, 520 + fat * 2, C_PALE + 1);
  }
  skin_close(b->flash);
}

/* It goes out: the fatter it was, the more fire it drops. */
static void moth_dies(struct Beast* b){
  if (b->burning){
    int hue = b->burn_hue;
    spark_fire(SPARK_SPARK, b->x, b->y, 16 + b->b / 6, 900, 0, -200, hue);
    spark_fire(SPARK_EMBER, b->x, b->y, 12, 400, 0, -100, hue);
    scene_edit(EDIT_FIRE, b->x >> 8, b->y >> 8, 2 + b->b / 50, hue, 160);
    if (b->b > 120) spit_blast(b->x, b->y, 4, 10, hue, 6);
    sound_play(SFX_WHOOSH, 120, 420 + num_random(60));
  } else {
    puff_of(b->x, b->y, 14, C_PALE);
    sound_play(SFX_SQUISH, 120, 420);
  }
}

/* ---- Snapping plant, and the fig ---- */

/* Rooted on any surface, a head on a stalk that bends after what moves. It opens
 * when something comes near, which takes long enough to see, and bites what is
 * within reach. Shut, its jaws are hard; open, soft. Its root, where the pink bud
 * is, can be burnt. Whatever it catches it chews for a while: a moth that comes
 * to a light beside it buys a way past. The fig is one of them, grown large. */
#define SNAP_WAITS 0
#define SNAP_OPENS 1
#define SNAP_GAPES 2
#define SNAP_BITES 3
#define SNAP_CHEWS 4
#define SNAP_HIT 27                  /* ticks into its bite at which the jaws meet */
#define SNAP_CHEW 240                /* ticks it chews what it caught */
#define SNAP_LEAN 128                /* how far it bends after its prey: 45 degrees */

/* Where a fig differs. */
static int big(struct Beast* b){ return b->kind->name[0] == 'f'; }
static int snap_size(struct Beast* b){ return big(b) ? 400 : 256; }
static int snap_reach(struct Beast* b){ return big(b) ? 104 : 66; }

/* The direction away from the nearest surface, found once. */
static void snap_begin(struct Beast* b){
  if (b->d == 12345) return;
  int best = 1 << 30;
  int bx = 0;
  int by = 256;
  for (int a = 0; a < TURN; a += TURN / 16){
    int dx = num_cos(a) >> 4;
    int dy = num_sin(a) >> 4;
    int d = grip_ray(b->x, b->y, dx, dy, 48);
    if (d >= 0 && d < best){
      best = d;
      bx = dx;
      by = dy;
    }
  }
  if (best < (1 << 30)){
    b->x += bx * (best >> 8);
    b->y += by * (best >> 8);
  }
  b->nx = -bx;
  b->ny = -by;
  b->home_x = b->x;
  b->home_y = b->y;
  b->d = 12345;
  b->a = 0;
  b->facing = 1;
}

/* The angle at which it is drawn: its surface, and how it bends. */
static int snap_angle(struct Beast* b){
  return num_angle(b->nx, b->ny) - 768 + b->a;
}

/* Its move now, and how long it has been in it. */
static int snap_move(struct Beast* b, int* time){
  *time = b->timer;
  if (b->state == SNAP_OPENS) return mv_snap_opens;
  if (b->state == SNAP_GAPES){
    *time = 999;
    return mv_snap_opens;
  }
  if (b->state == SNAP_BITES) return mv_snap_bites;
  *time = b->age * (b->state == SNAP_CHEWS ? 3 : 1);
  return mv_snap_waits;
}

/* Where its head is now, into (hx, hy). */
static void snap_head(struct Beast* b, int* hx, int* hy){
  int time;
  int move = snap_move(b, &time);
  int pa;
  int reach = snap_reach(b) << 8;
  *hx = b->home_x + (b->nx * reach >> 9);
  *hy = b->home_y + (b->ny * reach >> 9);
  if (move >= 0 && pt_snap_upper >= 0) act_where(move, time, b->home_x, b->home_y, snap_angle(b), b->facing < 0, snap_size(b), pt_snap_upper, hx, hy, &pa);
}

/* What it would bite: Wick or a moth in reach on its open side, nearest first. */
static struct Beast* prey;
static int snap_prey(struct Beast* b, int range, int* px, int* py){
  int best = range << 8;
  int found = 0;
  prey = NULL;
  int dx = num_clamp(wick.x - b->home_x, -60000, 60000);
  int dy = num_clamp(wick.y - b->home_y, -60000, 60000);
  int d = num_length(dx, dy);
  if (!play.died && d < best && (dx * b->nx + dy * b->ny) > -d * 60){
    best = d;
    *px = wick.x;
    *py = wick.y;
    found = 1;
  }
  for (int i = 0; i < BEASTS; i++){
    struct Beast* m = &beasts[i];
    if (!is_moth(m) || m->burning) continue;
    dx = num_clamp(m->x - b->home_x, -60000, 60000);
    dy = num_clamp(m->y - b->home_y, -60000, 60000);
    d = num_length(dx, dy);
    if (d >= best || (dx * b->nx + dy * b->ny) < -d * 60) continue;
    best = d;
    *px = m->x;
    *py = m->y;
    prey = m;
    found = 1;
  }
  return found;
}

/* Bend after a place: which side, and how far. */
static void snap_aim(struct Beast* b, int px, int py, int step){
  int up = num_angle(b->nx, b->ny);
  int to = num_turn(up, num_angle(num_clamp(px - b->home_x, -30000, 30000), num_clamp(py - b->home_y, -30000, 30000)));
  if (b->state != SNAP_BITES && num_abs(to) > 24) b->facing = to > 0 ? 1 : -1;
  int want = num_clamp(to - b->facing * SNAP_LEAN, -SNAP_LEAN, SNAP_LEAN);
  b->a = num_toward(b->a, want, step);
}

/* Wait, open, gape, bite, chew. The bite goes where it aimed some ticks before the
 * jaws meet, so a quick step aside saves whoever is meant. */
static void snap_think(struct Beast* b){
  int px;
  int py;
  int reach = snap_reach(b);
  int hx;
  int hy;
  b->x = b->home_x;
  b->y = b->home_y;
  b->vx = 0;
  b->vy = 0;
  if (b->state == SNAP_WAITS){
    b->a = num_toward(b->a, 0, 2);
    if (b->timer > 30 && snap_prey(b, reach + 34, &px, &py)){
      beast_go(b, SNAP_OPENS);
      sound_play(SFX_SPAT, 120, big(b) ? 140 : 220);
    }
  } else if (b->state == SNAP_OPENS){
    if (snap_prey(b, reach + 60, &px, &py)) snap_aim(b, px, py, 6);
    if (b->timer >= 28) beast_go(b, SNAP_GAPES);
  } else if (b->state == SNAP_GAPES){
    if (!snap_prey(b, reach + 60, &px, &py)){
      if (b->timer > 90) beast_go(b, SNAP_WAITS);
      return;
    }
    snap_aim(b, px, py, 10);
    int dx = num_clamp(px - b->home_x, -60000, 60000);
    int dy = num_clamp(py - b->home_y, -60000, 60000);
    if (num_length(dx, dy) >> 8 < reach + 6 && b->timer > 10){
      beast_go(b, SNAP_BITES);
      sound_play(SFX_WARN, 170, big(b) ? 180 : 260);
    }
  } else if (b->state == SNAP_BITES){
    /* It goes on aiming while it draws back, then strikes where it aimed. */
    if (b->timer < 19 && snap_prey(b, reach + 60, &px, &py)) snap_aim(b, px, py, 8);
    if (b->timer == SNAP_HIT){
      snap_head(b, &hx, &hy);
      int r = big(b) ? 18 : 13;
      sound_play(SFX_CLANG, 200, big(b) ? 120 : 190);
      game_shake(big(b) ? 900 : 400);
      if (beast_strike(hx, hy, r << 8, big(b) ? 17 : 11)) return;
      for (int i = 0; i < BEASTS; i++){
        struct Beast* m = &beasts[i];
        if (!is_moth(m) || num_abs(m->x - hx) > (r + 6) << 8 || num_abs(m->y - hy) > (r + 6) << 8) continue;
        /* Caught: it will be busy for a while. */
        puff_of(m->x, m->y, 10, C_PALE);
        m->burning = 0;
        beast_harm(m, 999, HUES, m->x, m->y, 0, 0);
        sound_play(SFX_SQUISH, 220, 200);
        beast_go(b, SNAP_CHEWS);
        return;
      }
    }
    if (b->timer > SNAP_HIT + 44) beast_go(b, SNAP_WAITS);
  } else if (b->state == SNAP_CHEWS){
    b->a = num_toward(b->a, 0, 3);
    if (b->age % 20 == 0) sound_play(SFX_SQUISH, 60, 160 + num_random(40));
    if (b->timer > SNAP_CHEW) beast_go(b, SNAP_WAITS);
  }
  snap_head(b, &hx, &hy);
  b->b = hx;
  b->c = hy;
}

/* Is a circle on it? 1 the root, 2 the head, 3 the stalk. */
static int snap_touches(struct Beast* b, int x, int y, int r){
  int root = big(b) ? 13 << 8 : 9 << 8;
  int head = big(b) ? 16 << 8 : 10 << 8;
  int dx = num_clamp(x - b->home_x, -30000, 30000) >> 4;
  int dy = num_clamp(y - b->home_y, -30000, 30000) >> 4;
  int all = (root + r) >> 4;
  if (dx * dx + dy * dy <= all * all) return 1;
  dx = num_clamp(x - b->b, -30000, 30000) >> 4;
  dy = num_clamp(y - b->c, -30000, 30000) >> 4;
  all = (head + r) >> 4;
  if (dx * dx + dy * dy <= all * all) return 2;
  /* The stalk: near the line from the root to the head. */
  int sx = (b->b - b->home_x) >> 4;
  int sy = (b->c - b->home_y) >> 4;
  int px = (x - b->home_x) >> 4;
  int py = (y - b->home_y) >> 4;
  int l2 = sx * sx + sy * sy + 1;
  int t = num_clamp((px * sx + py * sy) / (l2 >> 8 | 1), 0, 256);
  int qx = px - (sx * t >> 8);
  int qy = py - (sy * t >> 8);
  all = (r >> 4) + (big(b) ? 64 : 40);
  return qx * qx + qy * qy <= all * all ? 3 : 0;
}

/* What a blow does to it depends on where it lands: double in the open mouth, a
 * quarter on the shut jaws, half on the stalk, all of it on the root. */
static int snap_struck(struct Beast* b, int points, int hue, int x, int y){
  if (points > 900) return points;
  int part = snap_touches(b, x, y, 900);
  int open = b->state == SNAP_OPENS || b->state == SNAP_GAPES || (b->state == SNAP_BITES && b->timer < SNAP_HIT);
  if (part == 2 || (part == 0 && num_abs(x - b->b) + num_abs(y - b->c) < num_abs(x - b->home_x) + num_abs(y - b->home_y))){
    if (open) return points * 2;
    /* Tock. */
    sound_play(SFX_CLANG, 90, 400);
    spark_burst(SPARK_DUST, x, y, 4, 400, 0, 0, 14, skin_tone[C_GREEN + 2], 1);
    return (points + 3) / 4;
  }
  if (part == 3) return (points + 1) / 2;
  return points;
}

/* The plant, and a light at the bud on its root to show where it can be hurt. */
static void snap_draw(struct Beast* b){
  int time;
  int move = snap_move(b, &time);
  skin_open();
  if (move >= 0) act_draw(move, time, b->home_x, b->home_y, snap_angle(b), b->facing < 0, snap_size(b));
  else {
    skin_limb(b->home_x, b->home_y, 600, b->b, b->c, 300, C_GREEN + 1);
    skin_layer = 2;
    skin_ball(b->b, b->c, big(b) ? 3000 : 1900, b->state == SNAP_WAITS || b->state == SNAP_CHEWS ? C_GREEN : SKIN_FIRE(HUE_STRONTIUM, 3));
  }
  skin_close(b->flash);
  /* The bud at its root. */
  if (b->age % 3 == 0) fire_lamp(b->home_x + b->nx * 6, b->home_y + b->ny * 6, big(b) ? 10 : 6, HUE_STRONTIUM, 260);
}

/* It falls to pieces at both ends. */
static void snap_dies(struct Beast* b){
  spark_burst(SPARK_DUST, b->b, b->c, 18, 800, 0, -200, 40, skin_tone[C_GREEN + 1], 2);
  spark_burst(SPARK_DUST, b->home_x, b->home_y, 10, 500, 0, -200, 40, skin_tone[C_GREEN], 2);
  if (b->burning) spark_fire(SPARK_SPARK, b->home_x, b->home_y, 20, 900, 0, -200, b->burn_hue);
  sound_play(SFX_BEAST_DIES, 220, big(b) ? 150 : 240);
}

/* ---- Silk grub: crawls everywhere, and spits silk ---- */

/* A chain of seven pieces that crawls along floors, walls and ceilings. When it
 * sees Wick it rears its head, which takes a moment, and spits a ball of silk:
 * where it hits a wall it leaves a web, and on Wick it makes him slow until a
 * dash tears it. Silk burns, and strontium sticks to it. */
#define GRUB_CRAWLS 0
#define GRUB_SPITS 1
#define GRUB_FALLS 2
#define GRUB_LINKS 7
#define GRUB_GAP 2048                /* 1/256 cells between two pieces */
#define GRUB_SPIT_AT 25              /* ticks into its move at which the silk leaves */
#define GRUB_WEBBED 160              /* ticks a hit makes Wick slow */
#define WEBS 8

/* Balls of silk on their way: where each was last seen. */
static struct Spit* web_spit[WEBS];
static int web_x[WEBS];
static int web_y[WEBS];

/* Keep an eye on a ball of silk that has just been spat, for webs_tick. With all
 * places taken it flies on and leaves no web. */
static void web_add(struct Spit* s){
  for (int i = 0; i < WEBS; i++){
    if (web_spit[i]) continue;
    web_spit[i] = s;
    web_x[i] = s->x;
    web_y[i] = s->y;
    return;
  }
}

/* What became of the balls of silk: on Wick, or on a wall? */
void webs_tick(void){
  for (int i = 0; i < WEBS; i++){
    struct Spit* s = web_spit[i];
    if (!s) continue;
    if (s->side == SPIT_THEIRS && s->colour == C_SILK + 2 && s->life > 0){
      web_x[i] = s->x;
      web_y[i] = s->y;
      continue;
    }
    web_spit[i] = NULL;
    int dx = num_abs(wick.x - web_x[i]) >> 8;
    int dy = num_abs(wick.y - web_y[i]) >> 8;
    if (dx < 16 && dy < 16){
      webbed = GRUB_WEBBED;
      puff_of(wick.x, wick.y, 10, C_SILK + 2);
    } else scene_edit(EDIT_POUR, web_x[i] >> 8, web_y[i] >> 8, 3, WEB, 120);
  }
}

/* Give it its seven links, and let it drop to the ground below its place. */
static void grub_begin(struct Beast* b){
  if (b->chain < 0) b->chain = chain_new(GRUB_LINKS, b->x, b->y);
  b->state = GRUB_FALLS;
}

/* Crawl towards Wick along whatever surface it is on, and spit silk in an arc from
 * half a screen away. */
static void grub_think(struct Beast* b){
  if (b->a > 0) b->a--;
  if (b->state == GRUB_FALLS){
    if (beast_fall(b, 1500, 1)) beast_go(b, GRUB_CRAWLS);
  } else if (b->state == GRUB_CRAWLS){
    if (b->timer % 30 == 1 && b->sees) beast_toward(b);
    else if (!b->sees && num_random(200) == 0) b->facing = -b->facing;
    if (!beast_crawl(b, 1500, b->sees ? 190 : 120)) beast_go(b, GRUB_FALLS);
    if (b->age % 20 == 0 && b->far < 90) sound_play(SFX_SKITTER, 40, 330);
    if (b->sees && b->far < 150 && b->a == 0){
      beast_go(b, GRUB_SPITS);
      sound_play(SFX_CHIRP, 160, 300);
    }
  } else {
    /* It rears, and spits. */
    if (b->timer == GRUB_SPIT_AT){
      int vx;
      int vy;
      int ticks = num_clamp(b->far / 5, 16, 46);
      beast_lob(b, 44, ticks, &vx, &vy);
      struct Spit* s = spit_add(SPIT_THEIRS, FLY_LOB, HUE_DAMP, b->x + b->nx * 4, b->y + b->ny * 4, num_clamp(vx, -1300, 1300), num_clamp(vy, -1400, 900), 3, 120);
      s->colour = C_SILK + 2;
      s->size = 650;
      web_add(s);
      sound_play(SFX_SPAT, 200, 260);
    }
    if (b->timer > GRUB_SPIT_AT + 14){
      b->a = 170 + num_random(80);
      beast_go(b, GRUB_CRAWLS);
    }
  }
  chain_follow(b->chain, b->x, b->y, GRUB_GAP);
}

/* A painted piece along the chain from (x0, y0) towards (x1, y1), its back to the
 * side the grub holds on from. */
static void grub_piece(int part, int x0, int y0, int x1, int y1, int nx, int ny){
  int a = num_angle(num_clamp(x1 - x0, -30000, 30000), num_clamp(y1 - y0, -30000, 30000));
  int upx = num_sin(a) >> 4;
  int upy = -num_cos(a) >> 4;
  int mirror = upx * nx + upy * ny < 0;
  skin_part(part, x0, y0, mirror ? a + TURN / 2 : a, mirror, 256, 256);
}

/* Head, links and tail along its chain; a wave runs through them while it crawls. */
static void grub_draw(struct Beast* b){
  if (b->chain < 0) return;
  struct Chain* c = &chains[b->chain];
  skin_open();
  for (int k = GRUB_LINKS - 1; k >= 1; k--){
    int wave = num_sin(b->age * 14 + k * 160) >> 6;
    int x = c->x[k] + (b->nx * wave >> 8);
    int y = c->y[k] + (b->ny * wave >> 8);
    skin_layer = GRUB_LINKS - k;
    grub_piece(k == GRUB_LINKS - 1 ? pt_grub_tail : pt_grub_link, x, y, c->x[k - 1], c->y[k - 1], b->nx, b->ny);
  }
  skin_layer = GRUB_LINKS + 1;
  if (b->state == GRUB_SPITS && mv_grub_spits >= 0){
    int a = num_angle(num_clamp(b->x - c->x[1], -30000, 30000), num_clamp(b->y - c->y[1], -30000, 30000));
    int upx = num_sin(a) >> 4;
    int upy = -num_cos(a) >> 4;
    int mirror = upx * b->nx + upy * b->ny < 0;
    act_draw(mv_grub_spits, b->timer, b->x, b->y, mirror ? a + TURN / 2 : a, mirror, 256);
  } else grub_piece(pt_grub_head, b->x, b->y, b->x + (b->x - c->x[1]), b->y + (b->y - c->y[1]), b->nx, b->ny);
  skin_close(b->flash);
}

/* It bursts and leaves a web behind, which burns if it did. */
static void grub_dies(struct Beast* b){
  puff_of(b->x, b->y, 18, C_SILK + 1);
  scene_edit(EDIT_POUR, b->x >> 8, b->y >> 8, 3, WEB, 90);
  if (b->burning) scene_edit(EDIT_FIRE, b->x >> 8, b->y >> 8, 4, b->burn_hue, 160);
  sound_play(SFX_SQUISH, 220, 260);
}

/* ---- Weevil: an armoured beetle that charges ---- */

/* It walks on floors only. When it sees Wick on its level it lowers its snout,
 * which takes half a second, and charges until it is tired or runs into a wall;
 * that throws it on its back. A blast does the same. On its back it kicks for a
 * while, its soft belly up, and then rolls over. Of all fire only copper bites
 * through its shell, whose marks glow in copper's green to say so; the belly
 * takes any. After a charge it gets its breath back, a little way from him.
 * Its own fields: a counts down the ticks until it may charge again, b counts
 * its steps (the legs of its picture). */
#define WEEVIL_WALKS 0
#define WEEVIL_CHARGES 1
#define WEEVIL_LIES 2
#define WEEVIL_TURNS 3
#define WEEVIL_FALLS 4
#define WEEVIL_RIDE 2000             /* from the floor to where it is kept: grip feels only 9 cells */
#define WEEVIL_LIFT 1700             /* from there up to the middle of its shell */
#define WEEVIL_WIDE 5200             /* half its length, snout to tail */
#define WEEVIL_TALL 3400             /* half its height */
#define WEEVIL_WINDUP 30             /* ticks before the charge */
#define WEEVIL_RUSH 80               /* ticks it charges at most */
#define WEEVIL_BLOW 16
#define WEEVIL_FLIP 20               /* a blow of so many points throws it over */
#define WEEVIL_LIE 230               /* ticks on its back */
#define WEEVIL_RESTS 120             /* ticks after a charge before the next */
#define WEEVIL_KEEPS 70              /* cells from Wick at which it waits while it rests */

/* A step along the floor; returns 0 if a wall or an edge is in the way. */
static int weevil_step(struct Beast* b, int speed){
  int x = b->x;
  int y = b->y;
  int nx = b->nx;
  int ny = b->ny;
  if (!beast_crawl(b, WEEVIL_RIDE, speed)) return 1;
  if (b->ny > -180){
    b->x = x;
    b->y = y;
    b->nx = nx;
    b->ny = ny;
    return 0;
  }
  return 1;
}

/* Throw it on its back. */
static void weevil_flip(struct Beast* b){
  beast_go(b, WEEVIL_LIES);
  game_shake(900);
  sound_play(SFX_CLANG, 230, 150);
  spark_burst(SPARK_DUST, b->x, b->y + WEEVIL_RIDE, 12, 600, 0, -200, 30, skin_mix(110, 100, 90, 0), 2);
}

/* Red fire that stuck to its shell drops off at once, smoking, since the shell
 * takes none (weevil_struck): burning on there, it looked as if it did. */
static void weevil_sheds(struct Beast* b){
  int me = beast_number(b);
  for (int i = 0; i < SPITS; i++){
    struct Spit* s = &spits[i];
    if (s->side != SPIT_OURS || s->way != FLY_STICK || s->beast != me) continue;
    spark_burst(SPARK_DUST, s->x, s->y, 4, 300, 0, 160, 24, skin_mix(96, 92, 100, 0), 1);
    s->side = 0;
  }
}

/* Walk, charge at Wick when he is on its level, and lie on its back after a wall has
 * stopped it. */
static void weevil_think(struct Beast* b){
  if (b->a > 0) b->a--;
  if (b->state != WEEVIL_LIES) weevil_sheds(b);
  if (b->state != WEEVIL_LIES) oval_touch(b, b->x, b->y - WEEVIL_LIFT, WEEVIL_WIDE, WEEVIL_TALL);
  if (b->state != WEEVIL_FALLS && !grip_firm(b->x, b->y + WEEVIL_RIDE + 700) && !grip_firm(b->x - 1500, b->y + WEEVIL_RIDE + 700) && !grip_firm(b->x + 1500, b->y + WEEVIL_RIDE + 700)){
    /* A charge that ends in a fall counts as one: in a heap of ash it would
     * otherwise fall, land and charge again at once, over and over. */
    if (b->state == WEEVIL_CHARGES) b->a = WEEVIL_RESTS;
    b->vx = 0;
    b->vy = 0;
    beast_go(b, WEEVIL_FALLS);
  }
  if (b->state == WEEVIL_FALLS){
    if (beast_fall(b, WEEVIL_RIDE, 1) && b->ny < -150){
      game_shake(600);
      sound_play(SFX_LAND, 200, 150);
      beast_go(b, WEEVIL_WALKS);
    }
  } else if (b->state == WEEVIL_WALKS){
    int level = num_abs(wick.y - b->y) < 40 << 8;
    if (b->sees && level) b->facing = wick.x < b->x ? -1 : 1;
    else if (num_abs(b->x - b->home_x) > 80 << 8) b->facing = b->x > b->home_x ? -1 : 1;
    /* Rested it charges; resting it keeps a little way off and looks at him,
     * and does not shove into him. */
    int waits = b->sees && level && b->a > 0 && b->far < WEEVIL_KEEPS;
    if (!waits){
      b->b++;
      if (!weevil_step(b, b->sees ? 210 : 150)) b->facing = -b->facing;
    }
    if (b->age % 14 == 0 && b->far < 120) sound_play(SFX_SKITTER, 70, 160);
    if (b->sees && level && b->far < 150 && b->a == 0){
      beast_go(b, WEEVIL_CHARGES);
      sound_play(SFX_WARN, 220, 170);
      sound_play(SFX_CROAK, 160, 220);
    }
  } else if (b->state == WEEVIL_CHARGES){
    if (b->timer < WEEVIL_WINDUP) return;
    if (b->timer % 4 == 0) spark_burst(SPARK_DUST, b->x - b->facing * 2000, b->y + WEEVIL_RIDE, 2, 300, -b->facing * 200, -200, 24, skin_mix(110, 100, 90, 0), 1);
    beast_strike(b->x + b->facing * 2400, b->y - 800, 3000, WEEVIL_BLOW);
    if (!weevil_step(b, 860)){
      weevil_flip(b);
      return;
    }
    if (b->timer > WEEVIL_WINDUP + WEEVIL_RUSH){
      b->a = WEEVIL_RESTS;
      beast_go(b, WEEVIL_WALKS);
    }
  } else if (b->state == WEEVIL_LIES){
    if (b->timer > WEEVIL_LIE){
      beast_go(b, WEEVIL_TURNS);
      sound_play(SFX_SKITTER, 160, 150);
    }
  } else if (b->state == WEEVIL_TURNS){
    if (b->timer > 44){
      b->a = 90;
      beast_go(b, WEEVIL_WALKS);
    }
  }
}

/* Its body as an oval above the floor, for spits and for Wick. */
static int weevil_touches(struct Beast* b, int x, int y, int r){
  return on_oval(b->x, b->y - WEEVIL_LIFT, WEEVIL_WIDE, WEEVIL_TALL, x, y, r);
}

/* Shell or belly. Of all fire only copper bites through the shell, whose green
 * its marks bear (weevil_draw), as a crust shows the colour of the fire that
 * burns it. A spit of any other salt clinks off it, grey, as off everything that
 * does not feel it (spit.c), and red fire that would burn on it drops off
 * (weevil_sheds). Its belly takes twice a blow of any fire while it lies on its
 * back, and squelches. A heavy blow, a bomb's, turns it over; the world (a hue
 * past the last) gets a quarter of its blows through. */
#define WEEVIL_SHOWS 7               /* spits */
static int weevil_struck(struct Beast* b, int points, int hue, int x, int y){
  if (points > 900) return points;
  /* Fire does not stay on its shell: burning harms it only while it lies on
   * its back (beast.c would otherwise light it again with every tick of it). */
  if (b->burning > 0 && hue == b->burn_hue && points <= 3 && b->state != WEEVIL_LIES){
    b->burning = 0;
    return 0;
  }
  if (b->state == WEEVIL_LIES){
    if (points > 2) sound_play(SFX_SQUISH, 190, 190 + num_random(40));
    return points * 2;
  }
  if (b->state == WEEVIL_TURNS) return points;
  if (points >= WEEVIL_FLIP){
    weevil_flip(b);
    return points / 2;
  }
  /* Whoever goes on with another fire sees which one it is that the four spots glow in. */
  static int vain;
  if (hue < HUES && hue != HUE_COPPER && ++vain == WEEVIL_SHOWS){
    vain = 0;
    game_wants(HUE_COPPER);
  }
  return hue == HUE_COPPER ? points : hue < HUES ? 0 : (points + 3) / 4;
}

/* Its legs are moved on by the steps it takes, not by time. The four spots
 * along its shell glow in copper's green, the one fire that bites through it
 * (weevil_struck), and light the shell a little; on its back the shell is below
 * and they are not seen. */
#define MARKS 4
static short mark_x[MARKS] = {-3460, -1660, 150, 1950};   /* 1/256 cells from its middle, towards its head, */
static short mark_y[MARKS] = {-3300, -3800, -3300, -3800}; /* and up from where it is kept: on the spots of its picture */
static void weevil_draw(struct Beast* b){
  int move = mv_weevil_walks;
  int time = b->b;                   /* its legs move only while it walks */
  if (b->state == WEEVIL_CHARGES){
    move = mv_weevil_charges;
    time = b->timer;
  } else if (b->state == WEEVIL_LIES) move = mv_weevil_lies;
  else if (b->state == WEEVIL_TURNS){
    move = mv_weevil_turns;
    time = b->timer;
  }
  skin_open();
  if (move >= 0) act_draw(move, time, b->x, b->y + WEEVIL_RIDE, 0, b->facing < 0, 256);
  else {
    skin_ball(b->x, b->y, 2600, C_GREEN);
    skin_layer = 2;
    skin_ball(b->x + b->facing * 2400, b->y + 400, 900, C_GREEN + 1);
  }
  int marked = b->state != WEEVIL_LIES && b->state != WEEVIL_TURNS;
  if (marked){
    skin_layer = 3;
    for (int i = 0; i < MARKS; i++){
      int x = b->x + mark_x[i] * (b->facing < 0 ? -1 : 1);
      int y = b->y + mark_y[i];
      skin_ball(x, y, 330, SKIN_FIRE(HUE_COPPER, 4));
      skin_ball(x, y, 200, SKIN_FIRE(HUE_COPPER, 7));
    }
  }
  skin_close(b->flash);
  if (marked) fire_lamp(b->x, b->y - 3500, 3, HUE_COPPER, 300 + (num_abs(num_sin(b->age * 12)) >> 6));
}

/* The shell comes apart, and a heap of ash is left. */
static void weevil_dies(struct Beast* b){
  spark_burst(SPARK_SPARK, b->x, b->y, 24, 1100, 0, -300, 40, skin_tone[C_GREEN + 2], 2);
  scene_edit(EDIT_POUR, b->x >> 8, b->y >> 8, 4, ASH, 120);
  sound_play(SFX_BEAST_DIES, 240, 150);
  game_shake(1000);
}

/* ---- Puffcap: a mushroom that walks in its sleep ---- */

/* It sleeps until Wick comes close, then waddles after him and sneezes a cloud of
 * spores, with a long breath first. The spores do nothing, unless fire comes to
 * them; Wick is fire. When it dies it lets out all it has. */
#define PUFF_SLEEPS 0
#define PUFF_WALKS 1
#define PUFF_PUFFS 2
#define PUFF_FALLS 3
#define PUFF_RIDE 2000               /* from the floor to where it is kept */
#define PUFF_LIFT 3200               /* from there up to the middle of its cap and stem */
#define PUFF_RELEASE 35              /* ticks into its sneeze at which the spores come */

#define PUFF_WIDE 3000               /* half its width, cap and stem */
#define PUFF_TALL 4400               /* half its height */

/* Cap and stem as one oval, for spits and for Wick. */
static int puff_touches(struct Beast* b, int x, int y, int r){
  return on_oval(b->x, b->y - PUFF_LIFT, PUFF_WIDE, PUFF_TALL, x, y, r);
}

/* Sleep, waddle after Wick, sneeze spores at him when he is close. One that has been
 * hurt or came with a wave does not sleep. */
static void puff_think(struct Beast* b){
  if (b->a > 0) b->a--;
  if (b->state != PUFF_SLEEPS) oval_touch(b, b->x, b->y - PUFF_LIFT, PUFF_WIDE, PUFF_TALL);
  if (b->state != PUFF_FALLS && !grip_firm(b->x, b->y + PUFF_RIDE + 700) && !grip_firm(b->x - 1200, b->y + PUFF_RIDE + 700) && !grip_firm(b->x + 1200, b->y + PUFF_RIDE + 700)){
    b->vx = 0;
    b->vy = 0;
    beast_go(b, PUFF_FALLS);
  }
  if (b->state == PUFF_FALLS){
    if (beast_fall(b, PUFF_RIDE, 1) && b->ny < -150) beast_go(b, b->life < b->most ? PUFF_WALKS : PUFF_SLEEPS);
  } else if (b->state == PUFF_SLEEPS){
    if (b->life < b->most || (b->sees && b->far < 70) || from_wave(b)){
      beast_go(b, PUFF_WALKS);
      sound_play(SFX_CHIRP, 120, 180);
    }
  } else if (b->state == PUFF_WALKS){
    b->facing = wick.x < b->x ? -1 : 1;
    if (b->far > 18 && !weevil_step(b, 80)) b->facing = -b->facing;
    if (b->far < 64 && b->sees && b->a == 0){
      beast_go(b, PUFF_PUFFS);
      sound_play(SFX_WARN, 120, 330);
    }
    if (b->far > 220 && b->timer > 400 && !from_wave(b)) beast_go(b, PUFF_SLEEPS);
  } else {
    if (b->timer == PUFF_RELEASE){
      spores_add(b->x + b->facing * 1200, b->y - PUFF_LIFT - 1000, 9, -1);
      puff_of(b->x, b->y - PUFF_LIFT - 1200, 16, C_PALE);
      sound_play(SFX_PUFF, 220, 200);
    }
    if (b->timer > 58){
      b->a = 200;
      beast_go(b, PUFF_WALKS);
    }
  }
}

/* The mushroom; asleep it lets go of a spore now and then. */
static void puff_draw(struct Beast* b){
  int move = b->state == PUFF_SLEEPS ? mv_puff_sleeps : b->state == PUFF_PUFFS ? mv_puff_puffs : mv_puff_walks;
  int time = b->state == PUFF_PUFFS ? b->timer : b->age;
  skin_open();
  if (move >= 0) act_draw(move, time, b->x, b->y + PUFF_RIDE, 0, b->facing < 0, 256);
  else {
    skin_limb(b->x, b->y + PUFF_RIDE, 900, b->x, b->y - PUFF_LIFT, 700, C_PALE);
    skin_layer = 2;
    skin_ball(b->x, b->y - PUFF_LIFT - 1600, 2400, SKIN_FIRE(HUE_STRONTIUM, 2));
  }
  skin_close(b->flash);
  if (b->state == PUFF_SLEEPS && b->age % 50 == 0 && game_near(b->x, b->y, 0)) spark_add(SPARK_FLAKE, b->x + num_spread(1500), b->y - PUFF_LIFT - 2800, 0, -40, 70, skin_tone[C_PALE], 1);
}

/* All its spores at once, alight if it burnt. */
static void puff_dies(struct Beast* b){
  spores_add(b->x, b->y - PUFF_LIFT, 12, b->burning ? b->burn_hue : -1);
  puff_of(b->x, b->y, 20, C_PALE);
  sound_play(SFX_PUFF, 230, 160);
}

/* ---- Cocoon: a nest of moths that hangs on a thread ---- */

/* It hangs from the ceiling and lets out a moth now and then, while Wick is near,
 * up to as many as the map says (3 if it says nothing). A blow cuts its thread:
 * it falls, splits, and what is in it comes out dazed. Silk burns. */
#define COCOON_HANGS 0
#define COCOON_FALLS 1
#define COCOON_THREAD 5              /* links */
#define COCOON_LINK 900              /* 1/256 cells */
#define COCOON_HATCH 420             /* ticks between two moths */
#define COCOON_BODY 4600             /* from the end of the thread to its middle */

/* Hang it on a thread from the ceiling above its place. */
static void cocoon_begin(struct Beast* b){
  if (b->chain >= 0) return;
  int y = b->y;
  while (y > b->y - (90 << 8) && !grip_firm(b->x, y)) y -= 256;
  b->home_x = b->x;
  b->home_y = y + 200;
  b->chain = chain_new(COCOON_THREAD, b->home_x, b->home_y);
  b->a = COCOON_HATCH / 2;
}

/* How many of its moths are about. */
static int cocoon_brood(struct Beast* b){
  int n = 0;
  int me = beast_number(b) + 1;
  for (int i = 0; i < BEASTS; i++) if (is_moth(&beasts[i]) && beasts[i].e == me && beasts[i].f == 77) n++;
  return n;
}

/* Let out one moth, marked as its own by its fields e and f; from a cocoon that has
 * just burst it comes out stunned. */
static void cocoon_hatch(struct Beast* b, int dazed){
  struct Beast* m = beast_spawn("moth", b->x + num_spread(1200), b->y + 1500);
  if (!m) return;
  m->e = beast_number(b) + 1;
  m->f = 77;
  if (dazed) m->stun = 90;
  puff_of(b->x, b->y + 1500, 8, C_SILK + 1);
}

/* Swing on the thread and hatch moths while Wick is near; cut off, fall and split. */
static void cocoon_think(struct Beast* b){
  if (b->state == COCOON_HANGS){
    if (b->chain >= 0){
      struct Chain* c = &chains[b->chain];
      int n = c->n - 1;
      c->x[n] += num_sin(play.time * 4 + b->home_x) >> 10;
      chain_hang(b->chain, b->home_x, b->home_y, COCOON_LINK, 40);
      b->x = c->x[n];
      b->y = c->y[n] + COCOON_BODY;
    }
    b->vx = 0;
    b->vy = 0;
    if (b->d > 0) b->d--;
    if (b->a > 0) b->a--;
    if (b->a == 0 && b->far < 230 && cocoon_brood(b) < (b->e > 0 ? b->e : 3)){
      b->a = COCOON_HATCH + num_random(120);
      b->d = 40;
      cocoon_hatch(b, 0);
      sound_play(SFX_FLUTTER, 140, 220);
    }
    return;
  }
  /* It falls, and splits where it lands. */
  if (beast_fall(b, 1800, 1)){
    if (!b->burning){
      cocoon_hatch(b, 1);
      cocoon_hatch(b, 1);
    }
    beast_harm(b, 999, HUES, b->x, b->y, 0, 0);
  }
}

/* Any blow at all cuts its thread. */
static int cocoon_struck(struct Beast* b, int points, int hue, int x, int y){
  if (b->state == COCOON_HANGS && points < 900){
    beast_go(b, COCOON_FALLS);
    if (b->chain >= 0) chains[b->chain].used = 0;
    b->chain = -1;
    b->vx = 0;
    b->vy = 0;
    sound_play(SFX_SQUISH, 180, 300);
  }
  return points;
}

/* The thread and the bag of silk, which wriggles before a moth comes out. */
static void cocoon_draw(struct Beast* b){
  int wriggle = b->d > 0 ? num_sin(b->d * 90) >> 7 : num_sin(b->age * 6 + b->home_x) >> 10;
  int top_x = b->x;
  int top_y = b->y - COCOON_BODY;
  int angle = 0;
  skin_open();
  if (b->chain >= 0){
    struct Chain* c = &chains[b->chain];
    for (int k = 1; k < c->n; k++) skin_limb(c->x[k - 1], c->y[k - 1], 70, c->x[k], c->y[k], 70, C_SILK + 1);
    angle = num_clamp(num_turn(256, num_angle(c->x[c->n - 1] - c->x[c->n - 2], c->y[c->n - 1] - c->y[c->n - 2] + 1)), -120, 120);
  }
  skin_layer = 2;
  if (pt_cocoon >= 0) skin_part(pt_cocoon, top_x, top_y, angle + wriggle, 0, 256 - wriggle / 2, 256 + wriggle);
  else skin_limb(top_x, top_y + 800, 900, top_x, top_y + 7000, 1400, C_SILK + 1);
  skin_close(b->flash);
}

/* Silk everywhere, burning if it burnt. */
static void cocoon_dies(struct Beast* b){
  puff_of(b->x, b->y, 20, C_SILK + 2);
  if (b->burning) scene_edit(EDIT_FIRE, b->x >> 8, b->y >> 8, 4, b->burn_hue, 180);
  sound_play(SFX_SQUISH, 230, 220);
}

/* ---- */

/* The kinds of Rootwell. Those that come in numbers (moths, grubs, puffcaps,
 * and the weevil among the grubs of the warrens) want room for themselves
 * (KIND_ROOM): beast.c pushes them apart, so that two never stand in one
 * place. The tall ones say where the row of what is left of their life stands
 * (top: cells above b->y, which for those that walk is low in their body).
 * Moths, snapping plants, weevils and puffcaps are introduced by hints of the
 * map, beside the first of them (stratum2.c); the others have a line. */
void root_beasts(void){
  struct Kind* k;
  k = beast_kind("moth", 16, 1100, 0, moth_think, moth_draw);
  moth_kind = k;
  k->flags = KIND_FLIES | KIND_ROOM;
  k->begin = moth_begin;
  k->dies = moth_dies;
  k->embers = 1;
  k = beast_kind("snap", 44, 1600, 0, snap_think, snap_draw);
  k->begin = snap_begin;
  k->touches = snap_touches;
  k->struck = snap_struck;
  k->dies = snap_dies;
  k->embers = 4;
  k->motes = 2;
  k = beast_kind("fig", 140, 2600, 0, snap_think, snap_draw);
  k->line = "A fig, a snapping plant grown huge. It opens before it bites: spit into its mouth then, or burn the bud at its root.";
  k->voice = 160;
  k->begin = snap_begin;
  k->touches = snap_touches;
  k->struck = snap_struck;
  k->dies = snap_dies;
  k->embers = 16;
  k->motes = 5;
  k = beast_kind("grub", 30, 1000, 8, grub_think, grub_draw);
  k->line = "A silk grub. When it rears its head and chirps, it spits silk: that slows you until you dash. Silk burns.";
  k->flags = KIND_ROOM;
  k->begin = grub_begin;
  k->dies = grub_dies;
  k->weak = 1 << HUE_STRONTIUM;
  k->embers = 3;
  k = beast_kind("weevil", 170, 2700, 10, weevil_think, weevil_draw);
  k->voice = 160;
  k->flags = KIND_ROOM;
  k->top = ((WEEVIL_LIFT + WEEVIL_TALL) >> 8) + 5;
  k->touches = weevil_touches;
  k->struck = weevil_struck;
  k->dies = weevil_dies;
  k->embers = 14;
  k->motes = 4;
  k = beast_kind("puff", 26, 1700, 6, puff_think, puff_draw);
  k->flags = KIND_ROOM;
  k->top = ((PUFF_LIFT + PUFF_TALL) >> 8) + 4;
  k->touches = puff_touches;
  k->dies = puff_dies;
  k->embers = 3;
  k = beast_kind("cocoon", 28, 1700, 0, cocoon_think, cocoon_draw);
  k->line = "A cocoon of moths. It wriggles before one comes out. Any blow brings it down; if it burns, none come out.";
  k->begin = cocoon_begin;
  k->struck = cocoon_struck;
  k->dies = cocoon_dies;
  k->weak = 1 << HUE_CARBON | 1 << HUE_STRONTIUM;
  k->embers = 4;
}
