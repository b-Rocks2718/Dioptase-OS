/* The Cinder Galleries: drips, soot bats, blackdamp toads, husks of pickmen,
 * and fuse worms. Their boss, a train, is in stratum1_train.c. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
#include "land.h"
#include "skin.h"
#include "act.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "flow.h"
#include "game.h"
#include "beast.h"
#include "flame.h"
#include "mote.h"
#include "spit.h"
#include "sound.h"
#include "strata.h"
#include "stratum1.h"

/* Colours of the drip, which is not painted. */
#define C_DRIP SKIN_BEASTS           /* 5: from its skin to its middle, its eyes, its rim */
#define DAMP_BLOOD skin_mix(24, 44, 56, 0)

/* Moves of the painted creatures. */
static int bat_hangs;
static int bat_flies;
static int bat_swoops;
static int toad_sits;
static int toad_jumps;
static int toad_lands;
static int toad_swells;
static int husk_stands;
static int husk_walks;
static int husk_strikes;
static int husk_throws;

/* Parts that the game itself puts together. */
static int part_worm_head;
static int part_worm_link;
static int part_worm_tail;

/* Find the moves and parts of this stratum's creatures by name. */
static void dress(void){
  bat_hangs = act_find("bat-hangs");
  bat_flies = act_find("bat-flies");
  bat_swoops = act_find("bat-swoops");
  toad_sits = act_find("toad-sits");
  toad_jumps = act_find("toad-jumps");
  toad_lands = act_find("toad-lands");
  toad_swells = act_find("toad-swells");
  husk_stands = act_find("husk-stands");
  husk_walks = act_find("husk-walks");
  husk_strikes = act_find("husk-strikes");
  husk_throws = act_find("husk-throws");
  part_worm_head = skin_figure("worm-head");
  part_worm_link = skin_figure("worm-link");
  part_worm_tail = skin_figure("worm-tail");
  s1_train_dress();
  skin_tone[C_DRIP] = skin_mix(52, 96, 112, 0);
  skin_tone[C_DRIP + 1] = skin_mix(24, 44, 56, 0);
  skin_tone[C_DRIP + 2] = skin_mix(11, 18, 26, 0);
  skin_tone[C_DRIP + 3] = skin_mix(170, 244, 244, 1);
  skin_tone[C_DRIP + 4] = skin_mix(20, 58, 70, 1);
}

/* ---- Drip: a drop of the Damp that has learnt to walk ---- */

#define DRIP_SIZE 1300               /* 1/256 cells */
#define DRIP_RIDE 1100               /* how high it is carried */
#define DRIP_CRAWLS 0
#define DRIP_FALLS 1
#define DRIP_CROUCHES 2

/* It has touched his fire: that hurts both. */
static void drip_burns(struct Beast* b){
  if (!beast_strike(b->x, b->y, DRIP_SIZE, 8)) return;
  sound_play(SFX_SPLASH, 160, 420);
  sound_loop(LOOP_HISS, 256);
  spark_burst(SPARK_DUST, b->x, b->y - 800, 16, 520, 0, -420, 40, skin_mix(196, 210, 216, 0), 2);
  scene_edit(EDIT_POUR, b->x >> 8, (b->y >> 8) - 6, 4, STEAM, 120);
  beast_harm(b, 6, HUES, b->x, b->y, 0, 0);
}

/* A drop of the Damp crawls about, and lets itself fall on whoever passes below. */
static void drip_think(struct Beast* b){
  if (b->far < 40) drip_burns(b);
  if (!b->kind) return;
  if (b->state == DRIP_CRAWLS){
    if (b->timer % 18 == 1) beast_toward(b);
    if (!beast_crawl(b, DRIP_RIDE, b->sees ? 230 : 130)){
      beast_go(b, DRIP_FALLS);
      return;
    }
    int dx = wick.x - b->x;
    if (b->ny > 150 && b->sees && num_abs(dx) < 2600 && wick.y > b->y && b->timer > 30){
      /* Right above him. */
      b->vx = 0;
      b->vy = 0;
      sound_play(SFX_CHIRP, 110, 200);
      beast_go(b, DRIP_FALLS);
    } else if (b->sees && b->far < 70 && b->far > 14 && b->timer > 80){
      b->a = b->age;
      sound_play(SFX_CHIRP, 120, 256 + num_random(60));
      beast_go(b, DRIP_CROUCHES);
    }
  } else if (b->state == DRIP_CROUCHES){
    if (b->timer < 17) return;
    beast_lob(b, 46, 30, &b->vx, &b->vy);
    b->vx = num_clamp(b->vx, -900, 900);
    b->vy = num_clamp(b->vy, -1100, 700);
    b->x += b->nx * 3;
    b->y += b->ny * 3;
    beast_go(b, DRIP_FALLS);
  } else {
    int hit = beast_fall(b, DRIP_RIDE - 100, 1);
    if (hit && b->timer > 3){
      sound_play(SFX_SQUISH, 90, 300);
      spark_burst(SPARK_DUST, b->x, b->y, 5, 300, 0, 0, 20, DAMP_BLOOD, 1);
      beast_go(b, DRIP_CRAWLS);
    }
  }
}

/* A drop: wide where it sits, flat before it jumps, drawn out where it falls; a pale rim,
 * so that it is seen in the dark, and two eyes that look at him. */
static void drip_draw(struct Beast* b){
  int tx = -b->ny;
  int ty = b->nx;
  int wobble = num_sin(b->age * 30) >> 5;
  int flat = b->state == DRIP_CROUCHES ? num_min(b->timer * 40, 420) : 0;
  int long_ = b->state == DRIP_FALLS ? num_length(num_clamp(b->vx, -2000, 2000), num_clamp(b->vy, -2000, 2000)) : 0;
  int x = b->x - (b->nx * flat >> 8);
  int y = b->y - (b->ny * flat >> 8);
  skin_open();
  skin_disc(DISC_EDGE, x, y, DRIP_SIZE + 330 + wobble, C_DRIP + 4);
  skin_ball(x, y, DRIP_SIZE + wobble, C_DRIP);
  if (long_ > 200){
    skin_disc(DISC_EDGE, x - b->vx, y - b->vy, 1000, C_DRIP + 4);
    skin_limb(x, y, DRIP_SIZE - 80, x - b->vx * 2, y - b->vy * 2, 240, C_DRIP);
  } else {
    for (int i = -1; i <= 1; i += 2){
      skin_disc(DISC_EDGE, x + i * tx * 4 - b->nx * 3 / 2, y + i * ty * 4 - b->ny * 3 / 2, 1180 + flat / 3 - wobble, C_DRIP + 4);
      skin_ball(x + i * tx * 4 - b->nx * 3 / 2, y + i * ty * 4 - b->ny * 3 / 2, 880 + flat / 3 - wobble, C_DRIP);
    }
  }
  skin_layer = 2;
  skin_ball(x + b->nx / 2, y + b->ny / 2, 1030 + wobble, C_DRIP + 1);
  skin_ball(x - b->nx / 2, y - b->ny / 2, 860, C_DRIP + 2);
  int ex = (wick.x - b->x) / num_max(b->far, 1) >> 1;
  int ey = (wick.y - b->y) / num_max(b->far, 1) >> 1;
  skin_layer = 3;
  if (b->age % 140 > 6){
    skin_ball(x + ex + tx * 3 / 2 + b->nx, y + ey + ty * 3 / 2 + b->ny, 330, C_DRIP + 3);
    skin_ball(x + ex - tx * 3 / 2 + b->nx, y + ey - ty * 3 / 2 + b->ny, 330, C_DRIP + 3);
  }
  skin_close(b->flash);
}

/* ---- Soot bat ---- */

#define BAT_HANGS 0
#define BAT_CIRCLES 1                /* somewhere above him, now on this side, now on that */
#define BAT_POISES 2                 /* stands in the air with its wings up: about to */
#define BAT_DARTS 3                  /* straight at where he was */
#define BAT_CLIMBS 4
#define BAT_POISE 24                 /* ticks, as painted in bat-swoops */
#define BAT_DART 24

/* It hangs from the ceiling above its place. */
static void bat_begin(struct Beast* b){
  /* Up to the ceiling. */
  int y = b->y;
  while (y > b->y - (60 << 8) && !grip_firm(b->x, y)) y -= 256;
  b->y = y + 1700;
  b->home_y = b->y;
}

/* A bat of soot hangs, circles when it is woken, waits a moment and darts at Wick. */
static void bat_think(struct Beast* b){
  if (b->state == BAT_HANGS){
    b->vx = 0;
    b->vy = 0;
    if ((b->sees && b->far < 100 && b->timer > 40) || b->life < b->most || b->hunts){
      sound_play(SFX_CHIRP, 170, 330 + num_random(60));
      b->a = num_random(1024);
      b->life = num_min(b->life, b->most - 1);
      beast_go(b, BAT_CIRCLES);
    }
    return;
  }
  if (b->age % 13 == 0 && b->state != BAT_DARTS) sound_play(SFX_FLUTTER, num_max(20, 140 - b->far), 256 + num_random(40));
  if (b->state == BAT_CIRCLES){
    int dx;
    int dy;
    if (b->sees){
      /* To a place above him, from which it can dive. */
      int side = num_sin(b->age * 5 + b->a);
      dx = num_clamp(wick.x + side - b->x, -30000, 30000);
      dy = num_clamp(wick.y - (54 << 8) - b->y, -30000, 30000);
      int l = num_length(dx, dy) + 1;
      dx = dx * 256 / l;
      dy = dy * 256 / l;
    } else flow_way(b->x, b->y, &dx, &dy);
    int wave = num_sin(b->age * 26 + b->a) >> 5;
    beast_fly(b, dx * 580 / 256 - (dy * wave >> 8), dy * 520 / 256 + (dx * wave >> 8), 34, 1500);
    if (b->sees && b->far < 100 && b->timer > 50 + (b->a & 31)){
      sound_play(SFX_CHIRP, 200, 420 + num_random(60));
      beast_go(b, BAT_POISES);
    }
  } else if (b->state == BAT_POISES){
    beast_fly(b, 0, -120, 60, 1500);
    if (b->timer >= BAT_POISE){
      if (b->sees) beast_aim(b, 1350, &b->vx, &b->vy);
      sound_play(SFX_WHOOSH, 90, 420);
      beast_go(b, b->sees ? BAT_DARTS : BAT_CIRCLES);
    }
  } else if (b->state == BAT_DARTS){
    int was = b->vx;
    beast_fly(b, b->vx, b->vy, 0, 1500);
    if (b->timer >= BAT_DART || (was != 0 && b->vx == 0)) beast_go(b, BAT_CLIMBS);
  } else {
    beast_fly(b, num_sin(b->age * 9 + b->a) >> 3, -560, 40, 1500);
    if (b->timer > 40 && (grip_firm(b->x, b->y - 2000) || b->timer > 130)){
      b->a = num_random(1024);
      beast_go(b, b->sees || b->timer > 130 ? BAT_CIRCLES : BAT_HANGS);
    }
  }
}

/* One of its three moves, leaning into its flight. */
static void bat_draw(struct Beast* b){
  int left = b->vx < 0;
  skin_open();
  if (b->state == BAT_HANGS) act_draw(bat_hangs, b->age + b->thing * 17, b->x, b->y - 1700, 0, b->thing & 1, 256);
  else if (b->state == BAT_POISES) act_draw(bat_swoops, b->timer, b->x, b->y, 0, left, 256);
  else if (b->state == BAT_DARTS) act_draw(bat_swoops, BAT_POISE + b->timer * 3 / 4, b->x, b->y, num_clamp(b->vx >> 4, -90, 90), left, 256);
  else act_draw(bat_flies, b->age, b->x, b->y, num_clamp(b->vx >> 4, -50, 50), left, 256);
  skin_close(b->flash);
}

/* ---- Blackdamp toad: breathes what no fire burns in ---- */

#define TOAD_SITS 0
#define TOAD_JUMPS 1
#define TOAD_SWELLS 2
#define TOAD_RIDE 2560               /* 10 cells from its middle to its feet, as painted */
#define TOAD_FULL 47                 /* when toad-swells is at its largest: it lets go */

/* A toad sits, jumps after Wick, and swells up to breathe out blackdamp. */
#define TOAD_TOUCH 11                /* harm in points */
static void toad_think(struct Beast* b){
  if (b->far < 40) beast_strike(b->x + b->facing * 1800, b->y - 1600, 2900, TOAD_TOUCH);
  if (b->state == TOAD_SITS){
    b->vx = 0;
    if (!grip_firm(b->x, b->y + TOAD_RIDE + 400) && beast_fall(b, TOAD_RIDE, 1) == 0) return;
    b->facing = wick.x < b->x ? -1 : 1;
    if (b->timer < 70 || b->far > 150 || !b->sees) return;
    if (++b->a % 3 == 0 && b->far < 90){
      sound_play(SFX_CROAK, 220, 190);
      beast_go(b, TOAD_SWELLS);
      return;
    }
    beast_lob(b, 46, 40, &b->vx, &b->vy);
    b->vx = num_clamp(b->vx, -700, 700);
    b->vy = num_clamp(b->vy, -1250, -500);
    sound_play(SFX_CROAK, 130, 280);
    b->y -= 400;
    beast_go(b, TOAD_JUMPS);
  } else if (b->state == TOAD_JUMPS){
    if (beast_fall(b, TOAD_RIDE, 1) && b->ny < -120){
      game_shake(500);
      sound_play(SFX_LAND, 200, 180);
      spark_burst(SPARK_DUST, b->x, b->y + 2300, 12, 600, 0, -100, 26, skin_mix(110, 100, 90, 0), 1);
      b->b = 1;                      /* it has landed, and does not just sit */
      beast_go(b, TOAD_SITS);
    }
  } else {
    /* It swells up, and lets go. */
    if (b->timer == TOAD_FULL){
      sound_play(SFX_PUFF, 220, 150);
      for (int i = 0; i < 4; i++) scene_edit(EDIT_POUR, (b->x >> 8) + b->facing * (26 + i * 11), (b->y >> 8) - 6 - num_random(9), 9, BLACKDAMP, 200);
    }
    if (b->timer > 70) beast_go(b, TOAD_SITS);
  }
}

/* While it swells up it can be pricked. */
static int toad_struck(struct Beast* b, int points, int hue, int x, int y){
  if (b->state == TOAD_SWELLS && b->timer < TOAD_FULL && points > 3){
    /* Pricked. */
    b->stun = 80;
    beast_go(b, TOAD_SITS);
    sound_play(SFX_PUFF, 220, 330);
    spark_burst(SPARK_DUST, b->x + b->facing * 5000, b->y - 700, 16, 900, b->facing * 300, 0, 30, skin_mix(150, 146, 120, 0), 1);
    return points * 3;
  }
  return points;
}

/* Its back, and its head with the sac. */
static int toad_touches(struct Beast* b, int x, int y, int r){
  int dx = (x - b->x) * b->facing;
  int dy = y - b->y;
  int swell = b->state == TOAD_SWELLS ? 900 : 0;
  if (num_abs(dx + 1800) < 3000 + r && num_abs(dy + 1500) < 2700 + r) return 1;
  return num_abs(dx - 4600) < 3000 + r + swell && num_abs(dy + 1900) < 2200 + r + swell ? 2 : 0;
}

/* As the move it is in. */
static void toad_draw(struct Beast* b){
  int left = b->facing < 0;
  skin_open();
  if (b->state == TOAD_JUMPS) act_draw(toad_jumps, b->timer, b->x, b->y, 0, left, 256);
  else if (b->state == TOAD_SWELLS) act_draw(toad_swells, b->timer, b->x, b->y, 0, left, 256);
  else if (b->b && b->timer < 20) act_draw(toad_lands, b->timer, b->x, b->y, 0, left, 256);
  else act_draw(toad_sits, b->age, b->x, b->y, 0, left, 256);
  skin_close(b->flash);
}

/* All its gas comes out at once. */
static void toad_dies(struct Beast* b){
  spark_burst(SPARK_SPARK, b->x, b->y, 30, 1000, 0, -200, 40, skin_mix(104, 122, 92, 0), 2);
  scene_edit(EDIT_POUR, b->x >> 8, b->y >> 8, 12, BLACKDAMP, 180);
  sound_play(SFX_SQUISH, 256, 180);
  sound_play(SFX_BEAST_DIES, 220, 200);
}

/* ---- The husk of a pickman: coal and pit props, and habit ---- */

#define HUSK_WALKS 0
#define HUSK_SWINGS 1
#define HUSK_THROWS 2
#define HUSK_FALLS 3
#define HUSK_REACH 52                /* cells at which it raises its pick: whoever runs on runs into it */
#define HUSK_NEAR 22                 /* cells: so close to him it stops, */
#define HUSK_CLOSE 16                /* and so close it steps back, for its pick needs room */
#define HUSK_BACK 100                /* 1/256 cells in a tick */
#define HUSK_RAISED 22               /* ticks until that comes down, */
#define HUSK_PAINTED 24              /* and when it does so in the move husk-strikes */
#define HUSK_BELOW 4600              /* 1/256 cells: so far below its middle he has to be for it to step off an edge */
#define HUSK_LEAVES 2300             /* and how far that takes it out into the air */
#define HUSK_HEARS 60                /* cells: so close it knows where he is without seeing him, unless he is on another floor */
#define HUSK_HOPS 16                 /* cells over its middle: what is lower than that, a cart or a barrel, does not keep it from him */
#define HUSK_UP 780                  /* 1/256 cells a tick with which it leaves the ground for that, */
#define HUSK_OVER 330                /* and forward when it is high enough */
#define HUSK_DOWN 34                 /* cells: down from such a thing it steps as well */
#define HUSK_HITS 5                  /* for which it hurts, */
#define HUSK_SWING 48                /* and until it walks on */
#define HUSK_TOUCH 9                 /* harm in points */

#define HUSK_ROW 7                   /* it is that many circles tall, from its boots to its helmet, */
#define HUSK_STEP 2100               /* so far one from the other */
#define HUSK_LEGS 5                  /* those he cannot run or leap through */

/* It is as tall as a man, so whoever touches it at any height burns himself; once is
 * enough. */
static void husk_touch(struct Beast* b){
  for (int i = 0; i < HUSK_LEGS; i++) if (beast_strike(b->x, b->y - i * HUSK_STEP, 1400, HUSK_TOUCH)) return;
}

/* Is it something low that keeps it from going on, with room for it over that? */
static int husk_hops(struct Beast* b){
  int x = b->x + b->facing * 2800;
  int y = b->y - (HUSK_HOPS << 8);
  if (!grip_firm(x, b->y + 600) && !grip_firm(x, b->y - 1000)) return 0;
  for (int i = 0; i < HUSK_LEGS; i++) if (grip_firm(x, y - i * HUSK_STEP)) return 0;
  return 1;
}

/* A pickman without anybody in it walks to and fro, swings its pick at what is near
 * and throws coal at what is not. It burns well, and runs then. */
static void husk_think(struct Beast* b){
  int far_x = num_abs(wick.x - b->x) >> 8;
  if (b->far < 44) husk_touch(b);
  if (b->state == HUSK_WALKS){
    int knows = b->sees || (b->far < HUSK_HEARS && num_abs(wick.y - b->y) < 8000);
    int speed = b->burning ? 330 : knows ? 190 : 110;
    if (knows || b->burning) b->facing = wick.x < b->x ? -1 : 1;
    else if (num_abs(b->x - b->home_x) > 60 << 8) b->facing = b->x > b->home_x ? -1 : 1;
    int was_x = b->x;
    int was_y = b->y;
    if (b->c) b->c--;
    b->e = !b->c && (far_x > HUSK_NEAR || !knows);       /* it walks */
    if (!b->e && knows && far_x < HUSK_CLOSE && b->far < HUSK_NEAR * 2){
      if (!beast_crawl(b, 1500, -HUSK_BACK) || b->ny > -170){
        b->x = was_x;                                    /* not over an edge, nor up a wall */
        b->y = was_y;
        b->nx = 0;
        b->ny = -256;
      }
    }
    if (b->e){
      if (!beast_crawl(b, 1500, speed)){
        beast_go(b, HUSK_FALLS);
        return;
      }
      /* It walks upright: walls and ceilings are not for it. At an edge it stops and turns,
       * unless Wick is somewhere below: then it steps over. */
      if (b->ny > -170){
        b->x = was_x;
        b->y = was_y;
        b->nx = 0;
        b->ny = -256;
        if (knows && husk_hops(b)){
          b->vx = 0;
          b->vy = -HUSK_UP;
          beast_go(b, HUSK_FALLS);
          return;
        }
        int down = land_floor((b->x >> 8) + b->facing * 14, b->y >> 8) - (b->y >> 8);
        if ((knows || b->far < HUSK_HEARS) && (wick.y > b->y + HUSK_BELOW || down < HUSK_DOWN) && (wick.x - b->x) * b->facing > -2560 &&
            !grip_firm(b->x + b->facing * HUSK_LEAVES, b->y + 900)){
          b->x += b->facing * HUSK_LEAVES;
          b->vx = b->facing * 160;
          b->vy = 0;
          beast_go(b, HUSK_FALLS);
          return;
        }
        b->c = 40;
        if (!knows) b->facing = -b->facing;
        b->home_x = b->x;
      }
      b->d += speed;
      if (b->age % 26 == 0) sound_play(SFX_STEP, num_max(10, 130 - b->far), 120);
    }
    if (knows && b->far < HUSK_REACH && b->timer > 16){
      sound_play(SFX_WARN, 210, 220);
      game_alarm();
      beast_go(b, HUSK_SWINGS);
    } else if (b->sees && b->far > 60 && b->far < 140 && b->timer > 100){
      beast_go(b, HUSK_THROWS);
    }
  } else if (b->state == HUSK_SWINGS){
    if (b->timer == HUSK_RAISED){
      sound_play(SFX_WHOOSH, 160, 340);
      if (grip_firm(b->x + b->facing * 4600, b->y - 600)) sound_play(SFX_CLANG, 170, 300);
      scene_edit(EDIT_BLAST, (b->x >> 8) + b->facing * 19, (b->y >> 8) - 4, 4, 30, HUE_CARBON);
      spark_burst(SPARK_DUST, b->x + b->facing * 5200, b->y + 1200, 10, 520, 0, -160, 26, skin_mix(110, 100, 90, 0), 1);
    }
    if (b->timer >= HUSK_RAISED && b->timer < HUSK_RAISED + HUSK_HITS && !beast_strike(b->x + b->facing * 3300, b->y - 1800, 2800, 14))
      beast_strike(b->x + b->facing * 5400, b->y + num_clamp(wick.y - b->y, 200, 3600), 2300, 14);
    if (b->timer > HUSK_SWING) beast_go(b, HUSK_WALKS);
  } else if (b->state == HUSK_THROWS){
    if (b->timer == 26){
      int vx;
      int vy;
      int x = b->x;
      int y = b->y;
      b->y -= 5200;
      beast_lob(b, 44, 46, &vx, &vy);
      b->y = y;
      struct Spit* s = spit_add(SPIT_THEIRS, FLY_LOB, b->burning ? b->burn_hue : HUE_DAMP, x, y - 5200, vx, vy, 9, 200);
      s->mat = b->burning ? FLAME : COALDUST;
      s->colour = SKIN_COAL;
      s->size = 640;
      sound_play(SFX_SPAT, 150, 180);
    }
    if (b->timer > 50) beast_go(b, HUSK_WALKS);
  } else {
    if (!b->vx && b->vy < 0 && b->vy > -200) b->vx = b->facing * HUSK_OVER;
    if (beast_fall(b, 1500, 1) || b->vy == 0){
      b->nx = 0;
      b->ny = -256;
      beast_go(b, HUSK_WALKS);
    }
  }
}

/* Is there a part of it in that circle? It stands on b->y, which is at its feet. */
static int husk_touches(struct Beast* b, int x, int y, int r){
  for (int i = 0; i < HUSK_ROW; i++){
    int dx = x - b->x;
    int dy = y - (b->y - i * HUSK_STEP);
    int all = r + 1700;
    if (num_abs(dx) < all && num_abs(dy) < all) return 1;
  }
  return 0;
}

/* It walks as fast as it moves, so that its feet stay where they stand. */
static void husk_draw(struct Beast* b){
  int move = b->state == HUSK_SWINGS ? husk_strikes : b->state == HUSK_THROWS ? husk_throws : b->e ? husk_walks : husk_stands;
  int time = b->state == HUSK_WALKS ? (b->e ? b->d >> 8 : b->age) : b->timer;
  if (b->state == HUSK_SWINGS && time < HUSK_RAISED) time = time * HUSK_PAINTED / HUSK_RAISED;
  else if (b->state == HUSK_SWINGS) time += HUSK_PAINTED - HUSK_RAISED;
  skin_open();
  act_draw(move, time, b->x, b->y - 3800, 0, b->facing < 0, 256);
  skin_close(b->flash);
}

/* It falls to pieces that burn. */
static void husk_dies(struct Beast* b){
  /* It falls to pieces that burn. */
  int hot = b->burning;
  for (int i = 0; i < 46; i++){
    int c = i % 3 == 0 ? CELL(hot ? CINDER : COALDUST, hot ? FLAME_COL(b->burn_hue, 7) : COL_COALDUST + (i & 3)) : CELL(COALDUST, COL_COALDUST + (i & 3));
    spark_carry(b->x + num_spread(1200), b->y - num_random(5200), num_spread(500), -num_random(600), c);
  }
  scene_edit(EDIT_FIRE, b->x >> 8, (b->y >> 8) - 8, 8, hot ? b->burn_hue : HUE_CARBON, hot ? 120 : 20);
  sound_play(SFX_CRUMBLE, 230, 230);
  sound_play(SFX_BEAST_DIES, 160, 190);
}

/* ---- Fuse worm: burns from its tail to its head ---- */

#define WORM_LINKS 11
#define WORM_STEP 1230               /* from link to link, a little less than they are long */
#define WORM_RIDE 1100
#define WORM_BURNS 11                /* ticks for each link */

/* Its links lie where it starts. */
static void worm_begin(struct Beast* b){
  if (b->chain < 0) b->chain = chain_new(WORM_LINKS, b->x, b->y);
}

/* A fuse worm crawls along the rock. Once lit it hurries, burns towards its head, and
 * goes off. */
static void worm_think(struct Beast* b){
  int lit = b->state;
  if (b->timer % 24 == 1 && !(lit && b->sees)) beast_toward(b);
  if (num_random(90) == 0) b->facing = -b->facing;
  if (b->b == 0 && !beast_crawl(b, WORM_RIDE, lit ? 470 : 210)) b->b = 1;
  if (b->b && beast_fall(b, WORM_RIDE, 1)) b->b = 0;
  chain_follow(b->chain, b->x, b->y, WORM_STEP);
  if (b->age % 16 == 0 && b->far < 100) sound_play(SFX_SKITTER, 60, 256 + lit * 100);
  if (!lit) return;
  /* The fire comes nearer to its head. */
  b->a++;
  if (b->chain >= 0){
    int k = num_clamp(WORM_LINKS - 1 - b->a / WORM_BURNS, 0, WORM_LINKS - 1);
    struct Chain* c = &chains[b->chain];
    spark_fire(SPARK_SPARK, c->x[k], c->y[k], 1, 500, 0, -100, b->c);
    if (b->a % 8 == 0) scene_edit(EDIT_FIRE, c->x[k] >> 8, c->y[k] >> 8, 1, b->c, 160);
  }
  if (b->a > WORM_LINKS * WORM_BURNS){
    int hue = b->c;
    int x = b->x;
    int y = b->y;
    b->state = 0;
    beast_harm(b, 999, HUES, x, y, 0, 0);
    spit_blast(x, y, 11, 80, hue, 34);
    beast_strike(x, y, 15 << 8, 15);
  }
}

/* Fire lights it, cold puts it out; blows of any size do no more than that. */
static int worm_struck(struct Beast* b, int points, int hue, int x, int y){
  if (points > 900) return points;
  if (hue == HUE_CRYOLITE || hue >= HUES){
    b->state = 0;
    b->a = 0;
    return points;
  }
  if (!b->state){
    b->state = 1;
    b->c = hue;
    b->a = 0;
    sound_play(SFX_CHIRP, 190, 420);
  }
  return 0;
}

/* From tail to head; what has burned away is not there any more, and the end glows. */
static void worm_draw(struct Beast* b){
  if (b->chain < 0) return;
  struct Chain* c = &chains[b->chain];
  int glow = b->state ? WORM_LINKS - 1 - b->a / WORM_BURNS : WORM_LINKS;
  /* Its bristles are painted on its right as it goes; the ground may be on its
   * left. */
  int flip = (c->x[0] - c->x[1]) / 16 * b->ny - (c->y[0] - c->y[1]) / 16 * b->nx > 0;
  skin_open();
  for (int k = WORM_LINKS - 1; k > 0; k--){
    if (k > glow) continue;                                /* burnt away */
    /* Its body goes up and down as it creeps. */
    int lift = (num_sin(b->age * 24 - k * 200) >> 6) + 60;
    int x0 = c->x[k] + (b->nx * lift >> 8);
    int y0 = c->y[k] + (b->ny * lift >> 8);
    skin_bone(k == WORM_LINKS - 1 ? part_worm_tail : part_worm_link, x0, y0, c->x[k - 1], c->y[k - 1], flip, 0);
  }
  skin_layer = 2;
  skin_bone(part_worm_head, b->x, b->y, b->x + (b->x - c->x[1]), b->y + (b->y - c->y[1]), flip, 0);
  if (b->state && glow > 0 && glow < WORM_LINKS){
    skin_layer = 3;
    skin_ball(c->x[glow], c->y[glow], 620, SKIN_FIRE(b->c, 5));
    skin_ball(c->x[glow], c->y[glow], 400, SKIN_FIRE(b->c, 7));
    fire_lamp(c->x[glow], c->y[glow], 12, b->c, 800);
  }
  skin_close(b->flash);
}

/* ---- */

/* Tell beast.c about the creatures of this stratum. */
static void init(void){
  struct Kind* k;
  k = beast_kind("drip", 20, DRIP_SIZE, 0, drip_think, drip_draw);
  k->flags = KIND_DAMP | KIND_ROOM;
  k->line = "A drip, a drop of the Damp. It puts fire out, and it lets itself fall on whoever walks below.";
  k = beast_kind("sootbat", 14, 1700, 7, bat_think, bat_draw);
  k->flags = KIND_FLIES | KIND_ROOM;
  k->begin = bat_begin;
  k->line = "A soot bat. When it hangs still in the air with its wings up, it is about to dart. Do not be there.";
  k = beast_kind("toad", 50, 2560, 0, toad_think, toad_draw);
  k->flags = KIND_ROOM;
  k->top = 20;
  k->touches = toad_touches;
  k->struck = toad_struck;
  k->dies = toad_dies;
  k->line = "A toad full of blackdamp. When it swells up, spit: that pricks it. If it breathes out, get away.";
  k->embers = 6;
  k->motes = 2;
  k = beast_kind("husk", 60, 1700, 0, husk_think, husk_draw);
  k->voice = 180;
  k->room = 2700;                     /* two of them shall not look like one */
  k->flags = KIND_ROOM;
  k->top = 66;
  k->touches = husk_touches;
  k->dies = husk_dies;
  k->line = "A husk: a pickman's coat, and nobody in it. Its pick comes down slowly. It burns well, and runs then.";
  k->embers = 7;
  k->motes = 3;
  k = beast_kind("fuseworm", 12, 1200, 6, worm_think, worm_draw);
  k->begin = worm_begin;
  k->struck = worm_struck;
  k->line = "A fuse worm. Once it is lit it burns up to its head, and goes off. Best among others.";
  k->embers = 3;
  s1_train_init();
}

/* The first stratum: see strata.h. */
void stratum1(struct Stratum* s){
  s->boss_music = MUSIC_BOSS;
  s->init = init;
  s->dress = dress;
  s->enter = s1_train_enter;
  s->rest = s1_train_rest;
  s->tick = s1_train_tick;
  s->draw = s1_train_draw;
}
