/* The foundry's workers keep their footing, warn before they strike and stall
 * when their gears take a green shock. Their poses share the game's scene. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "land.h"
#include "grip.h"
#include "game.h"
#include "fire.h"
#include "flame.h"
#include "skin.h"
#include "act.h"
#include "scene.h"
#include "spark.h"
#include "sound.h"
#include "spit.h"
#include "stratum5.h"

#define WORK_FOOT 7                 /* the centre used by the grip code above the sole */
#define WORK_RIM 12                 /* cells over that: what is lower than this is no wall but a rim */
#define KETTLE_WARN 31
#define KETTLE_POUR 27
#define KETTLE_RUNS 52              /* ticks from its whistle to the bang */
#define WARDEN_WARN 26
#define WARDEN_RUNG 28
#define WINCES 12                   /* ticks for which it jumps after a hit from behind */
#define WARDEN_TURNS 48             /* ticks until it has noticed that somebody is behind it */
#define PRESS_AIM 24
#define PRESS_IMPACT 30
#define PRESS_REACH 39
#define PRESS_STUCK 83
#define SNUFF_WARN 30

#define K_BOILS 1
#define K_TIPS 2
#define K_BURSTS 3
#define W_LOOKS 1
#define W_GRABS 2
#define W_CARRIES 3
#define W_WAVES 4
#define P_AIMS 1
#define P_SLAMS 2
#define P_STUCK 3
#define N_WARNS 1
#define N_DROPS 2
#define N_COVERS 3
#define N_RETURNS 4

static int warden_hand, press_ram, snuffer;
static int kettle_walks, kettle_boils, kettle_tips;
static int warden_rolls, warden_looks, warden_grabs, warden_carries, warden_waves;
static int press_walks, press_aims, press_slams, press_stuck;
static int snuff_hangs, snuff_drops;
static struct Beast* carrier;
static struct Beast* cap;
static int shake_off;
static int last_side;

/* Find the painted parts and moves anew when this stratum's figures load. */
void s5_workers_dress(void){
  warden_hand = skin_figure("warden-hand");
  press_ram = skin_figure("press-ram");
  snuffer = skin_figure("snuffer");
  kettle_walks = act_find("kettle-walks");
  kettle_boils = act_find("kettle-boils");
  kettle_tips = act_find("kettle-tips");
  warden_rolls = act_find("warden-rolls");
  warden_looks = act_find("warden-looks");
  warden_grabs = act_find("warden-grabs");
  warden_carries = act_find("warden-carries");
  warden_waves = act_find("warden-waves");
  press_walks = act_find("press-walks");
  press_aims = act_find("press-aims");
  press_slams = act_find("press-slams");
  press_stuck = act_find("press-stuck");
  snuff_hangs = act_find("snuff-hangs");
  snuff_drops = act_find("snuff-drops");
}

/* All the temporary holds end when the map's beasts are reset. */
void s5_workers_reset(void){
  carrier = NULL;
  cap = NULL;
  shake_off = 0;
  last_side = 0;
}

/* Move along the shop floor but keep feet pointed down on reaching a wall. A
 * machine can fall from a belt. Nothing pulls it back through the floor. Out of a
 * bath, or over a heap, it climbs. */
static void floor_walk(struct Beast* b, int speed){
  int ride = WORK_FOOT * S5_CELL;
  int ahead = b->x + b->facing * 7 * S5_CELL;
  if (speed && grip_firm(ahead, b->y + ride - 400) && !grip_firm(ahead, b->y - WORK_RIM * S5_CELL)){
    b->y -= 3 * S5_CELL;
    b->vx = b->facing * 400;
    b->vy = 0;
    return;
  }
  if (!grip_firm(b->x, b->y + ride + 440) || b->vy < -130){
    if (beast_fall(b, ride, 1) && b->ny < -125) b->vy = 0;
    return;
  }
  b->vx = num_toward(b->vx, speed * b->facing, 64);
  b->vy = 0;
  b->x += b->vx;
  if (grip_firm(b->x + b->facing * 5 * S5_CELL, b->y)){
    b->x -= b->vx;
    b->vx = 0;
    b->facing = -b->facing;
  }
  if (grip_firm(b->x, b->y + ride - 400)) b->y -= 200;
}

/* Body rectangles are measured upward from the worker's ground reference. */
static int body_at(struct Beast* b, int x, int y, int r, int wide, int tall){
  return num_abs(x - b->x) <= wide * S5_CELL + r && y >= b->y - tall * S5_CELL - r && y <= b->y + WORK_FOOT * S5_CELL + r;
}

/* The open vent is a real strike target, distinct from the front casing. White fire goes through anything. */
static int gearbox(struct Beast* b, int points, int hue, int vent){
  if (hue == HUES || hue == HUE_MAGNESIUM) return points;
  if (hue == HUE_COPPER){
    beast_daze(b, 26);
    return points;
  }
  if (hue == HUE_CRYOLITE) return vent ? points * 2 : (points + 1) / 2;
  if (hue == HUE_SODIUM && points >= 12) return points;      /* pressure wave, not the spray of sparks */
  if (vent) return points;
  if (!(b->age & 7)) spark_fire(SPARK_SPARK, b->x, b->y - 2100, 2, 460, 0, 0, hue);
  return 0;
}

/* A drop scalds on contact, then becomes water when it meets the floor. */
static void water_drop(int x, int y, int vx, int vy, int harm){
  struct Spit* s = spit_add(SPIT_THEIRS, FLY_LOB, HUE_DAMP, x, y, vx, vy, harm, 55);
  s->size = 550;
  s->mat = WATER;
  s->colour = S5_BLUE;
}

/* Brass, hot ash and a few salvageable embers fall out of a stopped worker. */
static void worker_dies(struct Beast* b){
  if (carrier == b){
    carrier = NULL;
    hero_throw(&wick, b->facing * 340, -600, 10);
  }
  if (b->kind->name[0] == 'k') s5_hint_over(S5_HINT_KETTLE);
  if (cap == b) cap = NULL;
  int y = b->y - 10 * S5_CELL;
  int hue = b->chill > 50 ? HUE_CRYOLITE : HUE_SODIUM;
  spark_fire(SPARK_SPARK, b->x, y, 24, 1000, b->vx / 2, -300, hue);
  for (int i = 0; i < 6; i++)
    spark_carry(b->x + num_spread(1800), y, num_spread(800), -250 - num_random(680), land_cell(i & 1 ? RUBBLE : CINDER, b->x >> S5_SHIFT, y >> S5_SHIFT));
  scene_edit(EDIT_POUR, b->x >> S5_SHIFT, y >> S5_SHIFT, 3, STEAM, 120);
  sound_play(hue == HUE_CRYOLITE ? SFX_GLASS : SFX_CLANG, 210, 235);
}

/* ---- Kettle ---- */

/* The short body is higher than the floor-level target at the feet. */
static int kettle_touches(struct Beast* b, int x, int y, int r){ return body_at(b, x, y, r, 17, 31); }

/* It is thin, any fire counts. */
static int kettle_struck(struct Beast* b, int points, int hue, int x, int y){
  b->e = hue;
  if (hue == HUE_COPPER) beast_daze(b, 26);
  return points;
}

/* After cold fire it only stops. After any other it boils, runs away from Wick and bursts, and if something heavy has
 * hit it, at once. */
static int kettle_ends(struct Beast* b){
  if (b->e == HUE_CRYOLITE) return 0;
  if (b->state == K_BURSTS) return b->timer <= KETTLE_RUNS;
  b->stun = 0;
  b->facing = wick.x < b->x ? 1 : -1;
  sound_play(SFX_WHISTLE, 225, 415);
  beast_go(b, K_BURSTS);
  if (b->e == HUES) b->timer = KETTLE_RUNS - 4;
  return 1;
}

/* Wood and glass break, everybody near is hurt, and other kettles burst with it. */
#define BURST_REACH 24              /* cells */
#define BURST_FORCE 60              /* too little for brick */
static void kettle_bursts(struct Beast* b){
  int x = b->x + b->facing * 8 * S5_CELL;
  int y = b->y - 3 * S5_CELL;
  spit_blast(x, y, BURST_REACH, BURST_FORCE, HUE_SODIUM, 0);
  s5_crush(b->x >> S5_SHIFT, b->y >> S5_SHIFT, 34, 44, 40, b);
  beast_strike(b->x, y, 31 * S5_CELL, 12);
  b->e = HUES;
  beast_harm(b, b->life, HUES, b->x, b->y, 0, 0);
}

/* It keeps its distance and tips hot water at Wick, after its lid has rattled. */
static void kettle_think(struct Beast* b){
  if (b->state == K_BURSTS){
    if (b->timer > KETTLE_RUNS) kettle_bursts(b);
    else floor_walk(b, grip_firm(b->x + b->facing * 19 * S5_CELL, b->y - 9 * S5_CELL) ? 0 : 540);
    return;
  }
  if (b->age % 8 == 0 && CELL_MAT(world_at(b->x >> S5_SHIFT, (b->y >> S5_SHIFT) + 5)) == LAVA){
    beast_harm(b, 4, HUE_CARBON, b->x, b->y, 0, 0);
    if (b->state == K_BURSTS) return;
  }
  if (b->state == 0){
    if (b->sees && b->far < 88) b->facing = wick.x < b->x ? 1 : -1;
    else if (num_abs(b->x - b->home_x) > 52 * S5_CELL) b->facing = b->x > b->home_x ? -1 : 1;
    floor_walk(b, b->sees && b->far < 88 ? 376 : 138);
    if (b->timer > 62 && b->sees && b->far < 94){
      sound_play(SFX_WARN, 195, 325);
      beast_go(b, K_BOILS);
    }
    return;
  }
  floor_walk(b, 0);
  if (b->state == K_BOILS){
    if (b->timer < KETTLE_WARN) return;
    b->facing = wick.x < b->x ? -1 : 1;
    beast_go(b, K_TIPS);
    sound_play(SFX_VALVE, 205, 380);
  } else if (b->timer >= KETTLE_POUR && b->timer < KETTLE_POUR + 18 && (b->timer - KETTLE_POUR) % 6 == 0){
    int x = b->x + b->facing * 13 * S5_CELL;
    int y = b->y - 16 * S5_CELL;
    water_drop(x, y, b->facing * (740 + b->timer * 13), -540, 10);
    scene_edit(EDIT_POUR, x >> S5_SHIFT, y >> S5_SHIFT, 4, STEAM, 120);
  } else if (b->timer > 63) beast_go(b, 0);
}

/* A hopping lid and an upward spout read as pressure before the water moves. The less life it has left the redder it
 * glows, and before it bursts it flickers faster and faster. */
static void kettle_draw(struct Beast* b){
  int foot = b->y + WORK_FOOT * S5_CELL;
  int bursts = b->state == K_BURSTS;
  int hot = bursts ? 8 : 8 - b->life * 8 / num_max(b->most, 1);
  int move = b->state == K_BOILS || bursts ? kettle_boils : b->state == K_TIPS ? kettle_tips : kettle_walks;
  skin_open();
  skin_tint = TONE(hot * 9, hot * 3, 0);
  act_draw(move, b->state ? b->timer << bursts : b->age, b->x, foot, 0, b->facing < 0, 256);
  skin_close(bursts && b->timer * b->timer / 84 & 1 ? 11 : b->flash);
  int y = foot - 40 * S5_CELL;
  if (hot) fire_lamp(b->x, foot - 14 * S5_CELL, 9 + hot, HUE_CARBON, hot * 120);
  if (b->state != K_BOILS && !bursts) return;
  if (b->timer % (bursts ? 2 : 3) == 0) spark_burst(SPARK_DUST, b->x, y, 2, 260, 0, bursts ? -760 : -380, 23, skin_mix(220, 218, 202, 0), 2);
  fire_lamp(b->x, y, 12, HUE_SODIUM, 680 + b->timer * 16);
}

/* ---- Warden ---- */

/* The front waistcoat and the wheel share one continuous casing. */
static int warden_touches(struct Beast* b, int x, int y, int r){ return body_at(b, x, y, r, 17, 61); }

/* Its coat is iron. What comes from behind meets the open gears on its back, and it jumps; a raised hand bares the coil
 * in its elbow. */
static int warden_struck(struct Beast* b, int points, int hue, int x, int y){
  if (hue == HUES || (x - b->x) * b->facing >= 0) return gearbox(b, points, hue, b->state == W_LOOKS || b->state == W_WAVES);
  if (points > 2) b->d = WINCES;
  if (hue == HUE_COPPER) beast_daze(b, 26);
  return points + points / 2;
}

/* Let go once, either gently at the delivery point or in a player's jump. */
static void warden_release(struct Beast* b, int escape){
  carrier = NULL;
  hero_throw(&wick, b->facing * (escape ? 420 : 230), escape ? -1000 : -220, 9);
  if (escape) sound_play(SFX_PUFF, 200, 275);
  else sound_play(SFX_BELL, 185, 390);
  beast_go(b, W_WAVES);
  play.safe = num_max(play.safe, 28);
}

/* Holding still permits a delivery. A new dash or jump, or alternating the
 * direction keys, escapes. A stalled crane cannot keep hold of Wick. */
void s5_workers_steer(struct Pad* pad){
  if (carrier){
    struct Beast* b = carrier;
    if (!b->kind || b->state != W_CARRIES){
      carrier = NULL;
      return;
    }
    if (pad->x && pad->x != last_side){
      last_side = pad->x;
      shake_off++;
    }
    if (b->stun || b->chill >= CHILL_FROZEN || pad->jump || pad->dash || shake_off >= 3){
      warden_release(b, 1);
      return;
    }
    pad->x = 0;
    pad->y = 0;
    pad->jump = 0;
    pad->jump_held = 0;
    pad->dash = 0;
  }
  if (cap && cap->kind && cap->state == N_COVERS){
    if (pad->dash || pad->jump || cap->stun || cap->chill >= CHILL_FROZEN){
      beast_go(cap, N_RETURNS);
      cap = NULL;
    } else pad->fire = 0;
  }
}

/* The glove takes a local delivery route. A closing bar or a blocked socket
 * cuts the ride short rather than relocating Wick through solid matter. */
static void warden_carry(struct Beast* b){
  if (carrier != b || play.died || !b->kind){
    if (carrier == b) carrier = NULL;
    beast_go(b, W_WAVES);
    return;
  }
  int dx = b->a * S5_CELL - b->x;
  if (num_abs(dx) < 20 * S5_CELL || b->timer > 92 || play.ember){
    warden_release(b, 0);
    return;
  }
  b->facing = dx < 0 ? -1 : 1;
  floor_walk(b, 430);
  int x = b->x + b->facing * 22 * S5_CELL;
  int y = b->y - 16 * S5_CELL;
  int angle;
  if (act_where(warden_carries, b->timer, b->x, b->y + WORK_FOOT * S5_CELL, 0, b->facing < 0, 256, warden_hand, &x, &y, &angle))
    x += b->facing * 7 * S5_CELL;
  if (grip_firm(x, y) || grip_firm(x, y + 730) || grip_firm(x + b->facing * 890, y)) warden_release(b, 0);
  else s5_carry(x, y);
}

/* A look, a reach and a trip to the nearest furnace, followed by a wave. */
static void warden_think(struct Beast* b){
  if (b->state == W_CARRIES){
    warden_carry(b);
    return;
  }
  int dx = wick.x - b->x;
  int dy = wick.y - b->y;
  int near = b->sees && num_abs(dx) < 43 * S5_CELL && dy > -46 * S5_CELL && dy < 11 * S5_CELL;
  if (b->d) b->d--;
  if (b->state == 0){
    int behind = b->sees && dx * b->facing < 0;
    if (!behind) b->c = 0;
    else if (++b->c > WARDEN_TURNS){
      b->c = 0;
      b->facing = -b->facing;
    }
    if (!b->sees && num_abs(b->x - b->home_x) > 58 * S5_CELL) b->facing = b->x > b->home_x ? -1 : 1;
    floor_walk(b, near || behind ? 0 : b->sees ? 400 : 160);
    if (b->timer > 55 && near && !behind && !carrier && !cap && !play.held && !play.arena[2]){
      sound_play(SFX_WARN, 190, 365);
      beast_go(b, W_LOOKS);
      b->f = 0;
    }
  } else {
    floor_walk(b, 0);
    if (b->state == W_LOOKS && b->timer >= WARDEN_WARN){
      beast_go(b, W_GRABS);
      b->f = b->facing;
    } else if (b->state == W_GRABS){
      if (b->timer >= WARDEN_RUNG && near && !wick.dash && !carrier && !play.held && !play.died && !play.ember){
        b->a = s5_furnace(b->x >> S5_SHIFT, b->y >> S5_SHIFT);
        if (!b->a) b->a = (b->x >> S5_SHIFT) - b->facing * 70;
        carrier = b;
        last_side = 0;
        shake_off = 0;
        flame_drain(24);
        sound_play(SFX_BELL, 170, 325);
        beast_go(b, W_CARRIES);
      } else if (b->timer > WARDEN_RUNG + 10) beast_go(b, W_WAVES);
    } else if (b->state == W_WAVES && b->timer > 70) beast_go(b, 0);
  }
}

/* The gears on its back stand out beside the coat and shine green, as whatever is open does on a machine. */
static void warden_gears(int x, int y, int age){
  skin_layer = 12;
  for (int i = 0; i < 4; i++){
    int a = age * 7 + i * TURN / 8;
    int dx = num_cos(a) * 9 >> 4;
    int dy = num_sin(a) * 9 >> 4;
    skin_limb(x - dx, y - dy, 360, x + dx, y + dy, 360, S5_BRASS);
  }
  skin_layer++;
  skin_ball(x, y, 1650, S5_OXIDE);
  skin_layer++;
  skin_ball(x, y, 1150, SKIN_FIRE(HUE_COPPER, 5));
  skin_layer++;
  skin_ball(x, y, 420, S5_BRASS);
  fire_lamp(x, y, 11, HUE_COPPER, 760);
}

/* The glove opens wide before any contact. It remains up for the goodbye. */
static void warden_draw(struct Beast* b){
  int foot = b->y + WORK_FOOT * S5_CELL - b->d * (WINCES - b->d) * 34;
  int f = b->facing;
  int move = warden_rolls;
  if (b->state == W_LOOKS) move = warden_looks;
  if (b->state == W_GRABS) move = warden_grabs;
  if (b->state == W_CARRIES) move = warden_carries;
  if (b->state == W_WAVES) move = warden_waves;
  skin_open();
  act_draw(move, b->state ? b->timer : b->age, b->x, foot, 0, f < 0, 256);
  warden_gears(b->x - f * 20 * S5_CELL, foot - 40 * S5_CELL, b->stun ? 0 : b->age);
  skin_close(b->flash);
  if (b->state == W_LOOKS) fire_lamp(b->x + f * 2100, foot - 66 * S5_CELL, 14, HUE_MAGNESIUM, 900);
}

/* ---- Press ---- */

/* The ram is an extra part while extended and remains easy to hit with white
 * fire. Ordinary fire does real harm only around the rear vent. */
static int press_touches(struct Beast* b, int x, int y, int r){
  if (body_at(b, x, y, r, 28, 53)) return 1;
  if (b->state == P_STUCK && num_abs(x - b->x - b->facing * PRESS_REACH * S5_CELL) < 22 * S5_CELL + r &&
      num_abs(y - b->y + 12 * S5_CELL) < 17 * S5_CELL + r) return 2;
  return 0;
}

/* Copper buys time. A cold shock to the glowing rear vent cracks its casing. */
static int press_struck(struct Beast* b, int points, int hue, int x, int y){
  int vent = b->state == P_STUCK && (x - b->x) * b->facing < 13 * S5_CELL;
  return gearbox(b, points, hue, vent);
}

/* The attack locks to a floor mark in Aim. The painted slam stroke lands on
 * tick 30, then the open vent gives a full second to get behind it. */
static void press_think(struct Beast* b){
  int dx = wick.x - b->x;
  int dy = wick.y - b->y;
  if (b->state == 0){
    if (b->sees) b->facing = dx < 0 ? -1 : 1;
    else if (num_abs(b->x - b->home_x) > 46 * S5_CELL) b->facing = b->x > b->home_x ? -1 : 1;
    floor_walk(b, b->sees ? 295 : 125);
    if (b->sees && b->timer > 48 && num_abs(dx) < 79 * S5_CELL && num_abs(dy) < 48 * S5_CELL){
      sound_play(SFX_WARN, 236, 177);
      beast_go(b, P_AIMS);
    }
    return;
  }
  floor_walk(b, 0);
  if (b->state == P_AIMS && b->timer >= PRESS_AIM) beast_go(b, P_SLAMS);
  if (b->state == P_SLAMS && b->timer >= PRESS_IMPACT){
    int x = b->x + b->facing * PRESS_REACH * S5_CELL;
    int y = b->y + WORK_FOOT * S5_CELL;
    beast_strike(x, y - 10 * S5_CELL, 23 * S5_CELL, 16);
    s5_crush(x >> S5_SHIFT, y >> S5_SHIFT, 25, 30, S5_ARM, b);
    game_shake(1050);
    sound_play(SFX_CLANG, 245, 151);
    spark_fire(SPARK_SPARK, x, y - 900, 18, 1170, 0, -340, HUE_SODIUM);
    beast_go(b, P_STUCK);
  }
  if (b->state == P_STUCK){
    if (b->timer % 14 == 0) scene_edit(EDIT_POUR, (b->x >> S5_SHIFT) - b->facing * 17, (b->y >> S5_SHIFT) - 25, 3, STEAM, 112);
    if (b->timer >= PRESS_STUCK) beast_go(b, 0);
  }
}

/* The enamel on the ram and the coloured back vent remain visible in smoke. */
static void press_draw(struct Beast* b){
  int x = b->x;
  int foot = b->y + WORK_FOOT * S5_CELL;
  int f = b->facing;
  int t = b->state ? b->timer : b->age;
  int move = press_walks;
  if (b->state == P_AIMS) move = press_aims;
  if (b->state == P_SLAMS) move = press_slams;
  if (b->state == P_STUCK) move = press_stuck;
  int vent = b->state == P_STUCK;
  skin_open();
  if (b->state) act_swap(press_ram, -1);
  act_draw(move, t, x, foot, 0, f < 0, 256);
  if (b->state){
    int travel = b->state == P_SLAMS ? num_clamp((t - 23) * 19 / (PRESS_IMPACT - 23), 0, 19) : vent ? 21 : 0;
    int hx = x + f * PRESS_REACH * S5_CELL;
    int hy = foot - (57 - travel) * S5_CELL;
    skin_layer = 12;
    skin_limb(x + f * 17 * S5_CELL, foot - 47 * S5_CELL, 1110, hx, foot - 54 * S5_CELL, 870, S5_OXIDE);
    skin_limb(hx, foot - 54 * S5_CELL, 690, hx, hy + 3700, 640, S5_STEEL);
    skin_part(press_ram, hx, hy, 0, f < 0, 256, 256);
  }
  skin_close(b->flash);
  if (vent) fire_lamp(x - f * 22 * S5_CELL, foot - 42 * S5_CELL, 18, HUE_COPPER, 1160);
  else if (b->state){
    int cx = x + f * PRESS_REACH * S5_CELL;
    fire_lamp(cx, foot - 6 * S5_CELL, 17, HUE_SODIUM, 760 + (t & 7) * 70);
    if (t % 5 == 0) spark_add(SPARK_GLINT, cx + num_spread(3800), foot - 3 * S5_CELL, 0, -40, 8, fire_tone(HUE_SODIUM, 6), 1 + SPARK_ADD);
  }
}

/* ---- Snuffer ---- */

/* Start with a bell firmly suspended, regardless of how far above the
 * designer placed its centre. The saved home position is the return point. */
static void snuff_begin(struct Beast* b){
  int x = b->home_x >> S5_SHIFT;
  int y = b->home_y >> S5_SHIFT;
  int ceiling = y;
  for (int i = 1; i < 96 && !IS_FIRM(CELL_MAT(world_at(x, y - i))); i++) ceiling = y - i;
  b->x = b->home_x;
  b->y = (ceiling + 23) * S5_CELL;
  b->a = b->y;
  b->shown = 1;
}

/* The bell hangs low enough to hit with a leap, including during its warning. */
static int snuff_touches(struct Beast* b, int x, int y, int r){
  return num_abs(x - b->x) < 23 * S5_CELL + r && num_abs(y - b->y) < 21 * S5_CELL + r;
}

/* A bell is open at the bottom, and all around while it covers a flame. */
static int snuff_struck(struct Beast* b, int points, int hue, int x, int y){
  return gearbox(b, points, hue, b->state == N_COVERS || b->state == N_DROPS || y > b->y + 6 * S5_CELL);
}

/* Before it drops, the rim lights the column it will fall down. It cannot
 * hold Wick indefinitely, and its rope pulls it up through the same air. */
static void snuff_think(struct Beast* b){
  int dx = num_abs(wick.x - b->x);
  if (b->state == 0){
    b->x = b->home_x;
    b->y = b->a;
    if (b->timer > 50 && dx < 37 * S5_CELL && wick.y > b->y && b->far < 217 && b->sees){
      beast_go(b, N_WARNS);
      sound_play(SFX_WARN, 205, 271);
    }
  } else if (b->state == N_WARNS){
    if (b->timer >= SNUFF_WARN){
      beast_go(b, N_DROPS);
      b->vy = 120;
      sound_play(SFX_WHOOSH, 220, 200);
    }
  } else if (b->state == N_DROPS){
    b->vy = num_min(1700, b->vy + 93);
    int y = b->y + b->vy;
    if (!grip_firm(b->x, y + 18 * S5_CELL) && b->timer < 63){
      b->y = y;
      if (dx > 22 * S5_CELL || num_abs(wick.y - y - 12 * S5_CELL) > 19 * S5_CELL || wick.dash) return;
    }
    if (beast_strike(b->x, b->y + 16 * S5_CELL, 25 * S5_CELL, 11) && !carrier && !cap) cap = b;
    b->vy = 0;
    beast_go(b, N_COVERS);
    sound_play(SFX_CLANG, 205, 175);
  } else if (b->state == N_COVERS){
    if (cap == b && (dx > 32 * S5_CELL || num_abs(wick.y - b->y) > 39 * S5_CELL || play.died)) cap = NULL;
    if (cap == b && b->timer % 3 == 0) flame_drain(7);
    if (b->timer > 42){
      if (cap == b) cap = NULL;
      beast_go(b, N_RETURNS);
    }
  } else {
    b->y = num_toward(b->y, b->a, 610);
    if (b->y == b->a) beast_go(b, 0);
  }
}

/* The chain gives the falling bell a visible origin even when its hook is
 * above the camera. The danger stripe has the actual width of the bell. */
static void snuff_draw(struct Beast* b){
  int hangs = b->state == 0 || b->state == N_WARNS || b->state == N_RETURNS;
  int move = hangs ? snuff_hangs : snuff_drops;
  int x = b->x;
  int y = b->y - 21 * S5_CELL;
  int angle = b->state == N_WARNS ? num_sin(b->timer * 71) >> 7 : 0;
  skin_open();
  skin_limb(x, b->a - 22 * S5_CELL, 230, x, y, 245, S5_STEEL);
  skin_layer = 2;
  int px;
  int py;
  int pa;
  int pose = b->state == N_COVERS ? 39 : b->state == N_DROPS ? 24 + num_min(b->timer, 15) : b->age;
  if (act_where(move, pose, x, y, 0, 0, 256, snuffer, &px, &py, &pa)) angle += pa;
  skin_part(snuffer, x, y, angle, 0, 256, b->state == N_COVERS && b->timer < 8 ? 231 : 256);
  skin_layer = 3;
  int edge = y + 40 * S5_CELL;
  skin_limb(x - 19 * S5_CELL, edge, 420, x + 19 * S5_CELL, edge, 420, S5_BRASS);
  skin_ball(x, edge - 1700, 400, SKIN_FIRE(HUE_STRONTIUM, b->state == N_WARNS ? 7 : 2));
  skin_close(b->flash);
  if (b->state == N_WARNS){
    fire_lamp(x, edge + 800, 16, HUE_STRONTIUM, 1120);
    if (b->timer % 5 == 0){
      int floor = num_min(wick.y - 1 * S5_CELL, edge + 170 * S5_CELL);
      if (floor > edge) spark_add(SPARK_GLINT, x + num_spread(4000), floor, 0, -140, 9, fire_tone(HUE_STRONTIUM, 5), 1 + SPARK_ADD);
    }
  }
}

/* Set physical responses in the individual strike handlers. KIND_WET stops
 * the shared burning status from setting a brass casing alight. */
void s5_workers_init(void){
  struct Kind* k = beast_kind("kettle", 18, 1900, 0, kettle_think, kettle_draw);
  k->flags = KIND_WET | KIND_ROOM;
  k->touches = kettle_touches;
  k->struck = kettle_struck;
  k->ends = kettle_ends;
  k->dies = worker_dies;
  k->embers = 4;
  k->room = 17 * S5_CELL;
  k->top = 40;
  k = beast_kind("warden", 69, 2110, 0, warden_think, warden_draw);
  k->flags = KIND_WET | KIND_ROOM;
  k->touches = warden_touches;
  k->struck = warden_struck;
  k->dies = worker_dies;
  k->embers = 6;
  k->motes = 3;
  k->room = 18 * S5_CELL;
  k->top = 68;
  k->line = "A warden, iron in front. The gears in its back lie open.";
  k = beast_kind("press", 152, 2200, 0, press_think, press_draw);
  k->flags = KIND_WET | KIND_ROOM;
  k->touches = press_touches;
  k->struck = press_struck;
  k->dies = worker_dies;
  k->embers = 12;
  k->motes = 4;
  k->room = 26 * S5_CELL;
  k->top = 62;
  k->line = "A press on legs. Where the floor lights up it comes down, and then it is stuck. Its back is open while it is.";
  k = beast_kind("snuffer", 44, 2500, 0, snuff_think, snuff_draw);
  k->flags = KIND_WET;
  k->begin = snuff_begin;
  k->touches = snuff_touches;
  k->struck = snuff_struck;
  k->dies = worker_dies;
  k->embers = 5;
  k->motes = 2;
  k->top = 29;
  k->line = "A snuffer, made to put out candles. It falls when its rim lights up: step aside. It is soft from below.";
}
