/* The duel: Wick's reflection has come out of the black glass. It runs, leaps
 * and dashes with the same legs (hero.h) and presses the same keys, and it
 * answers in his own words: what it spits flies like the salt he burns, and the
 * special he has just used comes back to him, cold. See stratum7_last.h. Main
 * process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "spit.h"
#include "flame.h"
#include "game.h"
#include "sound.h"
#include "stratum7_last.h"

struct Hero other;
static struct Pad keys;              /* what it presses */

#define KEEPS 0                      /* its distance: it runs about and evades */
#define AIMS 1
#define SPITS_OUT 2
#define COILS 3
#define DASHES 4
#define LEAPS_UP 5
#define HANGS 6
#define DIVES 7
#define SWELLS 8
#define POURS 9
#define POINTS 10
#define REELS 11
static int does;
static int timer;
static int wait;                     /* ticks until it attacks again */
static int go;                       /* the way it runs while it keeps its distance */
static int go_time;
static int turns;                    /* attacks so far */
static int count;                    /* of what it does several times */
static int answers;                  /* the salt it has learned from him */
static int learned;                  /* the special he has just used, its number + 1, or 0 */
static int was_cool;
static int dodge_rest;
static int hurt_sum;                 /* what it has taken since it last reeled */
static int line_x;                   /* where it points, a direction of length 256 */
static int line_y;
static int beam;                     /* ticks its beam is still seen */
static struct Spit* bomb;            /* what it has lobbed, or NULL */
static int bomb_x;
static int bomb_y;

/* What its spits do, by the salt they imitate: how many one after the other, how
 * many ticks apart, how fast. */
static int volley[HUES] = {3, 3, 3, 1, 2, 1, 3, 2};
static int volley_gap[HUES] = {10, 9, 13, 0, 20, 0, 6, 34};
static int volley_speed[HUES] = {860, 760, 0, 940, 470, 2100, 900, 0};
#define BOLT_HARM 9
#define COLD (SKIN_FIRE(HUE_DAMP, 6))

/* It begins with something else. */
static void does_now(int what){
  does = what;
  timer = 0;
}

/* One of its spits: cold fire out of its mouth, at an angle and a speed in 1/256 cells a tick. */
static struct Spit* cold(int way, int angle, int speed, int life){
  int x;
  int y;
  hero_mouth(&other, &x, &y);
  struct Spit* s = spit_add(SPIT_THEIRS, way, HUE_DAMP, x, y, num_cos(angle) * speed >> 12, num_sin(angle) * speed >> 12, BOLT_HARM, life);
  s->colour = COLD;
  s->size = 520;
  s->glow = 8;
  return s;
}

/* The angle from it to him. */
static int toward(void){
  return num_angle(num_clamp(wick.x - other.x, -30000, 30000), num_clamp(wick.y - other.y, -30000, 30000));
}

/* Where he will be when something of that speed gets there. */
static int ahead(int speed){
  int dx = num_clamp(wick.x - other.x, -30000, 30000);
  int dy = num_clamp(wick.y - other.y, -30000, 30000);
  int ticks = num_length(dx, dy) / speed;
  return num_angle(num_clamp(dx + wick.vx * ticks / 2, -30000, 30000), num_clamp(dy + wick.vy * ticks / 4, -30000, 30000));
}

/* Number n of a volley, in the manner of the salt it has learned: clots, a short fan, two that seek him, waves
 * along the floor, or plain ones that bounce or spread. */
static void one_spit(int n){
  int hue = answers;
  int a = ahead(num_max(volley_speed[hue], 400));
  if (hue == HUE_STRONTIUM){
    /* Clots that burst where they come down. */
    int ticks = 34 + n * 5;
    int x;
    int y;
    hero_mouth(&other, &x, &y);
    struct Spit* s = spit_add(SPIT_THEIRS, FLY_LOB, HUE_DAMP, x, y, (wick.x + num_spread(26 << 8) - x) / ticks, (wick.y - y) / ticks - 22 * ticks, BOLT_HARM, 200);
    s->mat = GLOOM;
    s->size = 800;
    s->colour = C_INK + 2;
    s->glow = 8;
  } else if (hue == HUE_SODIUM){
    for (int i = -2; i <= 2; i++) cold(FLY_STRAIGHT, a + i * 38, volley_speed[hue], 26);
  } else if (hue == HUE_POTASSIUM) cold(FLY_SEEK, a + (n ? 90 : -90), volley_speed[hue], 170);
  else if (hue == HUE_SULPHUR){
    hall_wave(other.x, wick.x > other.x ? 1 : -1, 260, BOLT_HARM);
    if (n == 0) hall_wave(other.x, wick.x > other.x ? -1 : 1, 120, BOLT_HARM);
  } else {
    struct Spit* s = cold(FLY_STRAIGHT, a + (hue == HUE_CRYOLITE ? (n - 1) * 44 : num_spread(12)), volley_speed[hue], 120);
    if (hue == HUE_COPPER) s->bounces = 3;
    if (hue == HUE_MAGNESIUM){
      s->power = 13;
      s->size = 420;
    }
  }
  sound_play(SFX_SPAT, 210, 300 + n * 30);
  sound_play(SFX_SPIT + hue, 110, 170);
}

/* A ring of cold around it, or half of one above the floor. */
static void ring(int from, int steps, int part, int speed, int life){
  for (int i = 0; i <= steps; i++) cold(FLY_STRAIGHT, from + i * part, speed, life);
  sound_play(SFX_GLASS, 220, 160);
  sound_play(SFX_WHOOSH, 220, 330);
  game_shake(900);
}

/* Does something of his come at it that will be there in a moment? */
static int threatened(void){
  for (int i = 0; i < SPITS; i++){
    struct Spit* s = &spits[i];
    if (s->side != SPIT_OURS || s->way == FLY_ORBIT || s->way == FLY_STICK || s->way == FLY_CREEP) continue;
    int dx = other.x - s->x >> 8;
    int dy = other.y - s->y >> 8;
    if (num_abs(dx) > 74 || num_abs(dy) > 50) continue;
    if (dx * (s->vx >> 4) + dy * (s->vy >> 4) > 0) return 1;
  }
  return 0;
}

/* The leap key, and an arrow with it. */
static void press_leap(int x){
  keys.x = x;
  keys.jump = 1;
  keys.jump_held = 1;
}

/* ---- What it does ---- */

/* What it does next. A special he has used since the last time is answered first; otherwise it goes through its
 * plan. */
static void choose(void){
  static int plan[6] = {AIMS, COILS, AIMS, LEAPS_UP, COILS, AIMS};
  int form = learned - 1;
  learned = 0;
  turns++;
  count = 0;
  if (form == FORM_NOVA) does_now(SWELLS);
  else if (form == FORM_LANCE) does_now(POINTS);
  else if (form == FORM_JET) does_now(POURS);
  else if (form >= 0){
    count = form == FORM_WISPS ? -3 : form == FORM_BOMB ? -1 : 0;
    does_now(count ? AIMS : LEAPS_UP);
  } else does_now(plan[turns % 6]);
}

/* Between two attacks: it runs about, near enough to be a danger, gets out of the way of what he spits, and does
 * not stay on a wall for long. */
static void keep_distance(struct Beast* b){
  int x = other.x >> 8;
  int dx = wick.x - other.x >> 8;
  int far = num_abs(dx);
  if (--go_time <= 0){
    go_time = 22 + num_random(36);
    go = far < 74 ? (dx > 0 ? -1 : 1) : far > 150 ? (dx > 0 ? 1 : -1) : num_random(3) - 1;
    if (x < last.x0 + 50) go = 1;
    if (x > last.x1 - 50) go = -1;
  }
  keys.x = go;
  keys.jump_held = other.vy < 0;
  if (dodge_rest) dodge_rest--;
  if (other.mode == HERO_HOLDS && other.ny > -200){
    /* Up a wall, but not for long. */
    keys.x = other.nx > 0 ? -1 : 1;
    keys.y = -1;
    if (num_random(26) == 0 || other.ny > 60 || (other.y >> 8) < last.floor - 120) press_leap(x < last.middle ? 1 : -1);
  } else if (!dodge_rest && threatened()){
    dodge_rest = 34;
    int k = num_random(256);
    if (k < 96) press_leap(num_random(2) ? 1 : -1);
    else if (k < 130 && !other.dash_rest){
      keys.dash = 1;
      keys.x = dx > 0 ? -1 : 1;
      if (x < last.x0 + 70 || x > last.x1 - 70) keys.x = -keys.x;
    }
  } else if (other.mode == HERO_HOLDS && num_random(70) == 0) press_leap(go);
  else if (other.mode == HERO_FLIES && other.vy > 200 && num_random(24) == 0) press_leap(go);
  if (wait) wait--;
  if (!wait && other.mode == HERO_HOLDS && other.ny < -200 && !play.died && b->far < 260) choose();
}

/* Look at him, and stand still. */
static void face_him(void){
  keys.brace = 1;
  if (other.mode == HERO_HOLDS && other.run == 0) other.facing = (wick.x > other.x) == (other.ny < 0) ? 1 : -1;
  other.aim = toward();
  other.aim_time = 3;
}

/* It keeps its distance for so many ticks before it attacks again. */
static void rest_for(int ticks){
  wait = ticks;
  go_time = 0;
  does_now(KEEPS);
}

#define AIM_TICKS 28
#define COIL_TICKS 25
#define HANG_TICKS 17
#define SWELL_TICKS 32
#define POINT_TICKS 44
#define BEAM_CELLS 420
#define REEL_TICKS 46                /* it takes no harm meanwhile */

/* Cold gathers at a place, so that one sees what is coming. */
static void gather(int x, int y, int k){
  int a = num_random(TURN);
  spark_add(SPARK_GLINT, x + num_cos(a) * 2 / 3, y + num_sin(a) * 2 / 3, -num_cos(a) / 18, -num_sin(a) / 18, 11, fire_tone(HUE_DAMP, 5 + (k & 1)), 1 + (k & 1) + SPARK_ADD);
}

/* What it is doing now, tick by tick. Everything that hurts begins with a sound and with cold that gathers where it
 * comes from. */
static void act(struct Beast* b){
  int x;
  int y;
  timer++;
  hero_mouth(&other, &x, &y);
  if (does == KEEPS) keep_distance(b);
  else if (does == AIMS){
    face_him();
    keys.fire = 1;
    if (timer == 1) sound_play(SFX_WARN, 170, 330);
    gather(x, y, timer);
    if (timer < AIM_TICKS) return;
    if (count == -1){
      /* His own bomb. */
      int ticks = 44;
      struct Spit* s = cold(FLY_LOB, 0, 0, 200);
      s->vx = (wick.x - s->x) / ticks;
      s->vy = (wick.y - s->y) / ticks - 22 * ticks;
      s->size = 1100;
      s->glow = 14;
      bomb = s;
      sound_play(SFX_SPAT, 230, 170);
      rest_for(70);
      return;
    }
    if (count < 0){
      for (int i = 0; i < 3; i++) cold(FLY_SEEK, 640 + i * 130, 400, 190 + i * 20);
      sound_play(SFX_SPAT, 230, 380);
      rest_for(90);
      return;
    }
    does_now(SPITS_OUT);
  } else if (does == SPITS_OUT){
    face_him();
    keys.fire = 1;
    int gap = num_max(volley_gap[answers], 1);
    if ((timer - 1) % gap == 0){
      one_spit(count);
      count++;
    }
    if (count >= volley[answers]) rest_for(66);
  } else if (does == COILS){
    face_him();
    if (timer == 1) sound_play(SFX_WARN, 190, 250);
    if (timer == 6) sound_play(SFX_CHIRP, 170, 200);
    gather(other.x, other.y, timer);
    if (timer < COIL_TICKS) return;
    count = 0;
    does_now(DASHES);
  } else if (does == DASHES){
    /* Three times, straight at where he is. */
    if (!other.dash && (timer - 1) % 24 == 0){
      if (count == 3){
        rest_for(84);
        return;
      }
      int dy = wick.y - other.y >> 8;
      keys.x = wick.x > other.x ? 1 : -1;
      keys.y = dy < -34 ? -1 : dy > 40 ? 1 : 0;
      keys.dash = 1;
      other.dash_rest = 0;
      other.air_dash = 1;
      count++;
      sound_play(SFX_DASH, 230, 190);
    } else if (!other.dash) face_him();
    if (other.dash) beast_strike(other.x, other.y, 11 << 8, 11);
  } else if (does == LEAPS_UP){
    keys.jump_held = 1;
    keys.x = num_abs(wick.x - other.x) < 2600 ? 0 : wick.x > other.x ? 1 : -1;
    if (timer == 1){
      press_leap(keys.x);
      sound_play(SFX_LEAP, 200, 180);
    }
    if (timer == 20) press_leap(keys.x);
    if (timer > 26 && other.vy > -160) does_now(HANGS);
    if (timer > 60) rest_for(40);
  } else if (does == HANGS){
    other.vx = 0;
    other.vy = -50;
    other.aim = 256;
    other.aim_time = 3;
    if (timer == 1) sound_play(SFX_WARN, 230, 280);
    gather(other.x, other.y, timer);
    if (timer > HANG_TICKS) does_now(DIVES);
  } else if (does == DIVES){
    other.vx = 0;
    other.vy = 1300;
    other.y += 500;
    beast_strike(other.x, other.y, 10 << 8, 12);
    spark_add(SPARK_GLINT, other.x + num_spread(900), other.y - 1200, 0, -100, 18, fire_tone(HUE_DAMP, 6), 2 + SPARK_ADD);
    if (other.mode == HERO_FLIES && timer < 50) return;
    hall_wave(other.x, -1, 170, BOLT_HARM);
    hall_wave(other.x, 1, 170, BOLT_HARM);
    hall_ring(other.x, 256);
    ring(TURN / 2 + 90, 4, 83, 700, 40);
    sound_play(SFX_LAND, 256, 200);
    rest_for(80);
  } else if (does == SWELLS){
    face_him();
    if (timer == 1) sound_play(SFX_WARN, 220, 200);
    for (int i = 0; i < 2; i++) gather(other.x, other.y, timer + i);
    if (timer < SWELL_TICKS) return;
    ring(0, 15, 64, 820, 34);
    rest_for(80);
  } else if (does == POURS){
    face_him();
    keys.fire = 1;
    if (timer == 1){
      sound_play(SFX_WARN, 190, 300);
      count = toward();
    }
    gather(x, y, timer);
    if (timer < AIM_TICKS) return;
    /* A stream that follows him, but not as fast as he can run. */
    count += num_clamp(num_turn(count, toward()), -5, 5);
    sound_loop(LOOP_JET, 200);
    if (timer % 3 == 0){
      struct Spit* s = cold(FLY_STRAIGHT, count + num_spread(16), 1000, 30);
      s->power = 7;
      s->size = 700;
    }
    if (timer > AIM_TICKS + 56) rest_for(84);
  } else if (does == POINTS){
    face_him();
    keys.fire = 1;
    if (timer == 1) sound_play(SFX_WARN, 230, 360);
    if (timer < POINT_TICKS - 14){
      int a = toward();
      line_x = num_cos(a) >> 4;
      line_y = num_sin(a) >> 4;
    }
    if (timer < POINT_TICKS) return;
    /* Is he within a few cells of the line? */
    int dx = num_clamp(wick.x - x, -60000, 60000) >> 4;
    int dy = num_clamp(wick.y - y, -60000, 60000) >> 4;
    int along = dx * line_x + dy * line_y >> 8;
    int beside = dx * line_y - dy * line_x >> 8;
    if (along > 0 && num_abs(beside) < 12 * 16) flame_hurt(14, x, y);
    beam = 14;
    sound_play(SFX_SPIT + HUE_MAGNESIUM, 256, 140);
    sound_play(SFX_BLAST, 170, 300);
    game_shake(1100);
    rest_for(80);
  } else if (does == REELS){
    /* It is thrown back, then it dashes out of his reach, and answers. */
    keys.brace = timer < 22;
    keys.fire = timer < 16;
    if (timer == 24){
      int away = wick.x > other.x ? -1 : 1;
      if (away < 0 && (other.x >> 8) < last.x0 + 90 || away > 0 && (other.x >> 8) > last.x1 - 90) away = -away;
      keys.dash = 1;
      keys.x = away;
      other.dash_rest = 0;
      other.air_dash = 1;
      sound_play(SFX_DASH, 210, 190);
    }
    if (timer > REEL_TICKS) rest_for(12);
  }
}

/* What he has done lately comes back to him. */
static void learn(void){
  if (play.form_cool > was_cool + 5) learned = saved.form + 1;
  was_cool = play.form_cool;
  if (does != SPITS_OUT) answers = saved.hue;
}

/* Its bomb has gone once it is no longer a thing that flies: then it bursts into a ring, and into waves if it lay
 * on the floor. */
static void tend_bomb(void){
  struct Spit* s = bomb;
  if (s->side == SPIT_THEIRS && s->way == FLY_LOB){
    bomb_x = s->x;
    bomb_y = s->y;
    return;
  }
  bomb = NULL;
  sound_play(SFX_BLAST, 190, 330);
  sound_play(SFX_GLASS, 200, 200);
  for (int i = 0; i < 9; i++){
    int a = i * TURN / 9 + 20;
    struct Spit* p = spit_add(SPIT_THEIRS, FLY_STRAIGHT, HUE_DAMP, bomb_x, bomb_y - 700, num_cos(a) * 720 >> 12, num_sin(a) * 720 >> 12, BOLT_HARM, 40);
    p->colour = COLD;
    p->glow = i % 3 ? 0 : 9;
  }
  if (bomb_y > last.floor - 24 << 8){
    hall_wave(bomb_x, -1, 60, BOLT_HARM);
    hall_wave(bomb_x, 1, 60, BOLT_HARM);
  }
}

/* The noises it makes, which are his, only lower. */
static void sounds(void){
  int d = other.did;
  if (d & DID_LEAP) sound_play(SFX_LEAP, 150, 190);
  if (d & DID_PUFF) sound_play(SFX_PUFF, 150, 190);
  if (d & DID_LAND){
    sound_play(SFX_LAND, num_min(60 + other.hit / 8, 200), 190);
    if (other.ny < -200) hall_ring(other.x, 170);
  }
  if ((d & DID_STEP) && other.age % 3 == 0) sound_play(SFX_STEP, 60, 200);
  if (d & (DID_PUFF | DID_DASH)) spark_burst(SPARK_GLINT, other.x, other.y, 14, 500, 0, 100, 24, fire_tone(HUE_DAMP, 5), 2 + SPARK_ADD);
}

/* ---- How it comes out ---- */

#define STAYS 74                     /* ticks the reflection stays where it was */
#define SINKS 32                     /* it leaps, which down there means away from him */
#define GONE 44                      /* nothing is to be seen in the glass */
#define LEAPS_OUT 52
#define UNDER 40                     /* cells below the glass: deeper it is not said to be, where it goes down and comes out can be seen */
static int times;                    /* it has done so before: then it is quicker */
static int out_x;                    /* cells: where it comes out */

/* The reflection stays where it was, turns away, sinks, and leaps up out of the glass on the other side of him. */
static void come_out(struct Beast* b){
  int t = b->timer;
  int floor = last.floor << 8;
  other.hurt = 0;
  if (t < STAYS + SINKS){
    /* It holds on to the other side. */
    int down = num_max(t - STAYS, 0);
    if (t == STAYS - 16) sound_play(SFX_CHIRP, 160, 150);
    if (t == STAYS){
      /* The cry itself comes after some breaths, just when it breaks out of the glass. */
      sound_play(ITS_CRY, 256, 256);
      sound_play(SFX_LEAP, 170, 150);
      hall_ring(other.x, 256);
    }
    other.mode = down ? HERO_FLIES : HERO_HOLDS;
    hero_follow(&other, other.x, floor + 1100 + down * 900 - down * down * 8, 0, 256);
    if (down) dark_look(&other, other.x, floor + 60000);
    else dark_look(&other, wick.x, wick.y);
  } else if (t < STAYS + SINKS + GONE){
    int left = wick.x >> 8 > last.middle;
    out_x = num_clamp((wick.x >> 8) + (left ? -128 : 128), last.x0 + 60, last.x1 - 60);
    other.x = out_x << 8;
    if (t % 9 == 0) hall_ring((out_x << 8) + num_spread(700), 60 + (t - STAYS - SINKS) * 5);
    if (t % 2 == 0) spark_add(SPARK_GLINT, (out_x << 8) + num_spread(4000), floor + num_random(3000), 0, -120, 20, fire_tone(HUE_DAMP, 5), 1 + SPARK_ADD);
  } else {
    int k = t - STAYS - SINKS - GONE;
    if (k == 0){
      hero_place(&other, out_x << 8, floor + 2000);
      sound_play(SFX_GLASS, 256, 150);
      sound_play(SFX_SPLASH, 230, 200);
      game_shake(1500);
      hall_ring(out_x << 8, 256);
      drops_bleed(out_x << 8, floor - 500, 40, 1200);
      spark_burst(SPARK_GLINT, out_x << 8, floor - 300, 30, 1100, 0, -500, 40, fire_tone(HUE_DAMP, 6), 2 + SPARK_ADD);
    }
    /* Up, over its own back, and down on its feet. */
    int a = 768 + k * TURN / LEAPS_OUT;
    int y = floor - 1100 - k * (LEAPS_OUT - k) * 30;
    other.mode = HERO_FLIES;
    other.facing = wick.x > out_x << 8 ? 1 : -1;
    hero_follow(&other, out_x << 8, y, num_cos(a) >> 4, num_sin(a) >> 4);
    dark_look(&other, wick.x, wick.y);
    if (k >= LEAPS_OUT - 1){
      hall_ring(other.x, 220);
      sound_play(SFX_LAND, 220, 180);
      hero_place(&other, out_x << 8, floor - 1100);
      other.facing = wick.x > other.x ? 1 : -1;
      times++;
      last_go(LAST_DUEL);
      beast_go(b, LAST_DUEL);
      wait = 40;
      does_now(KEEPS);
      go = 0;
      go_time = 30;
    }
  }
}

/* ---- All of it ---- */

/* The fight begins: the reflection that he has at that moment stays behind in the glass, below him and the other way up. */
void duel_begin(struct Beast* b){
  struct Hero* h = &other;
  hero_mirror_down(h, &wick, last.floor << 8);
  b->timer = times ? STAYS - 18 : 0;
  h->hue = HUE_DAMP;
  h->flame = 256;
  does_now(KEEPS);
  learned = 0;
  was_cool = 0;
  answers = saved.hue;
  dodge_rest = 0;
  hurt_sum = 0;
  beam = 0;
  bomb = NULL;
  turns = 0;
}

/* A tick of it: it comes out of the glass, and then it is moved as a player would move him, by keys that it presses. */
void duel_think(struct Beast* b){
  dark_dress(&other);
  if (b->state == LAST_MIRROR) come_out(b);
  else {
    keys.x = 0;
    keys.y = 0;
    keys.jump = 0;
    keys.jump_held = 0;
    keys.dash = 0;
    keys.fire = 0;
    keys.brace = 0;
    other.puffs = 1;
    learn();
    act(b);
    hero_tick(&other, &keys);
    sounds();
    /* It never leaves the hall. */
    other.x = num_clamp(other.x, last.x0 + 3 << 8, last.x1 - 3 << 8);
    other.y = num_clamp(other.y, last.top + 3 << 8, last.floor - 2 << 8);
    if (bomb) tend_bomb();
    if (beam) beam--;
  }
  b->x = other.x;
  b->y = num_min(other.y, last.floor + UNDER << 8);
  b->vx = other.vx;
  b->vy = other.vy;
}

int duel_struck(struct Beast* b, int points, int hue){
  if (b->state == LAST_MIRROR) return 0;
  /* In a dash nothing touches it; neither does anything touch him then. Nor does
   * anything harm it before it stands again: it wants to be answered, not burnt down
   * in one breath. */
  if (other.dash || does == REELS) return 0;
  hurt_sum += points;
  if (points > 2){
    other.hurt = 12;
    drops_bleed(other.x, other.y, 4, 600);
  }
  if (hurt_sum > 130 && does != DIVES && does != HANGS){
    hurt_sum = 0;
    hero_throw(&other, wick.x > other.x ? -520 : 520, -620, 9);
    does_now(REELS);
    sound_play(SFX_BOSS_HURT, 200, 300);
  }
  return points;
}

/* The line it points along before its beam, which stands still for the last moment; and the beam itself. */
static void draw_line(void){
  int x;
  int y;
  hero_mouth(&other, &x, &y);
  if (does == POINTS && timer > 4){
    int shut = timer > POINT_TICKS - 14;
    for (int i = 6; i < 130; i++){
      if ((i + play.time / 2) % 4 == 0 && !shut) continue;
      int px = (x >> 8) + (line_x * i * 3 >> 8);
      int py = (y >> 8) + (line_y * i * 3 >> 8);
      if (py > last.floor) break;
      dark_dot(px, py, shade_dimmed(fire_tone(HUE_DAMP, 7), shut ? 14 : 44));
    }
  }
  if (!beam) return;
  for (int i = 2; i < BEAM_CELLS / 2; i++){
    int off = num_spread(40 + (14 - beam) * 40);
    int px = x + line_x * i * 2 + (-line_y * off >> 8);
    int py = y + line_y * i * 2 + (line_x * off >> 8);
    if (py > last.floor << 8) break;
    scene_speck(px, py, (beam > 7 ? 3 : 2) + SPARK_ADD, fire_tone(HUE_DAMP, num_min(7, beam)));
    if (i % 24 == 0) fire_lamp(px, py, 10 + beam, HUE_DAMP, beam * 100);
  }
}

/* It is drawn like Wick, with its cold light around it, and the line along which it is about to spit. */
void duel_draw(struct Beast* b){
  int gone = b->state == LAST_MIRROR && b->timer >= STAYS + SINKS && b->timer < STAYS + SINKS + GONE;
  if (gone) return;
  int hot = does == COILS || does == HANGS || does == SWELLS || other.dash;
  hero_draw(&other);
  fire_lamp(other.x, other.y - 600, 26, HUE_DAMP, 1100 + (hot ? 700 : 0) + (num_sin(play.time * 21) >> 5));
  if ((does == AIMS || does == POURS || does == POINTS) && b->state == LAST_DUEL){
    int x;
    int y;
    int r = 300 + num_min(timer, 30) * 24;
    hero_mouth(&other, &x, &y);
    skin_open();
    skin_ball(x, y, r, SKIN_FIRE(answers, 4));
    skin_layer = 2;
    skin_ball(x, y, r * 5 / 8, COLD);
    skin_close(0);
  }
  if (other.y < last.floor << 8) hall_shine(other.x, HUE_DAMP, 150);
  draw_line();
}
