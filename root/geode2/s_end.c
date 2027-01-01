/* The end of the endless world (s_end.h).
 *
 * The Eclipse falls out of the sky and lies on its disc, a cold stone. Nothing is left to strike.
 * Somebody lays a hand on it, and the eight lights that they have won leave them, one after the
 * other, each with its note, and go into it. Then nothing happens for a while. Then it is lifted
 * to where it has always hung, and it is a sun; the morning goes out from it over the torn pieces,
 * one after the other, and each blooms. The hearts come back as embers, for nobody likes to lose
 * what they have won. Last a page over that morning, without a word: what one has done until then.
 *
 * What cannot be lost: from the hand on it is done, whatever happens next (guard_award). Before
 * that sb.lights says that it lies there, and whoever comes back finds it lying after its stone
 * has been touched. */
#include "s_end.h"
#include "s_ui.h"
#include "icons.h"
#include "terra.h"
#include "plat.h"

#define BLOCKS(n) ((n) * FIX_ONE)

#define E_FALLS 0
#define E_LIES 1
#define E_GIVES 2
#define E_STILL 3
#define E_RISES 4
#define E_MORNING 5
static int part;                     /* E_* */
static int time;                     /* ticks in it */
static int ball_y;
static int from_y;
static int given;                    /* lights that have left, bit HEART_* */
static int back;                     /* and those that have come back */
static int white;

#define LIES_AT 300000               /* so high its middle is when it lies: it has sunk in a little */
#define HOLDS 46                     /* ticks for which it still hangs there */
#define DROPS 52                     /* and in which it falls */
#define ONE_LIGHT 50                 /* ticks from one light to the next */
#define LIGHT_FLIES 30
#define STILL_LONG 130
#define RISE_LONG 440
#define UP BLOCKS(30)
#define WAVE 26                      /* ticks from one piece of the Edge to the next */
#define WAVE_FLIES 44
#define PIECES 12
#define BACK_FROM 430                /* ticks of the morning after which the hearts come back */
#define MORNING_LONG 600

int end_given(void){ return part >= E_GIVES; }

int end_star(void){
  if (guard.stage == GS_NONE || guard.heart != ECLIPSE) return sb.beaten >> ECLIPSE & 1 ? 2 : 0;
  if (guard.stage == GS_WAKES && guard.time < 40) return 0;
  return guard.stage == GS_FALLS && part == E_MORNING ? 2 : 1;
}

int end_white(void){
  if (guard.stage == GS_FIGHTS && guard.heart == ECLIPSE) return eclipse_flash();
  return guard.stage == GS_NONE ? 0 : white;
}

static void goes(int next){
  part = next;
  time = 0;
}

void end_begin(void){
  goes(E_FALLS);
  from_y = eclipse_height();
  ball_y = from_y;
  given = 0;
  back = 0;
  white = 0;
  sb.lights = 255 | LIGHTS_FALLEN;
  eclipse_pillars(255);
  hall_air(0x0A0818, 170);
}

/* It strikes the disc. */
static void strikes_ground(void){
  guard_shake(110);
  audio_effect(SFX_BLAST, 255);
  audio_effect(SFX_WHALE_BREACH, 220);
  audio_effect(SFX_BREAK_OLD_STONE, 255);
  for (int i = 0; i < 44; ++i){
    int c = fx_cos(i * 93);
    int s = fx_sin(i * 93);
    spark(guard.x + c * 5, guard.floor + 9000, guard.z + s * 5, fx_mul(c, 15000 + (i & 3) * 3000), 1500 + (i % 5) * 900, fx_mul(s, 15000 + (i & 3) * 3000), i & 1 ? 0x87A : 0x546, 60, 5);
    if (i & 1) guard_dust(guard.x + c * 6, guard.z + s * 6, BLOCK_VOIDSTONE, 5);
  }
  guard_part(0, BLOCKS(5), BLOCKS(10));
  part_at(0, guard.x, guard.floor, guard.z, PART_SHUT);
}

/* The light comes down on a piece of the Edge. */
static void lights_up(int i){
  int X;
  int y;
  int Z;
  edge_piece(i, &X, &y, &Z);
  static short colours[4] = {0x9DF, 0xDEF, 0xFCE, 0xBFC};
  for (int k = 0; k < 3; ++k) spark_burst(X - win_x + k * 4 - 4 << FIX_SHIFT, y + 3 << FIX_SHIFT, Z - win_z + (k & 1) * 4 << FIX_SHIFT, colours[i + k & 3], 26, 12000, 8);
  audio_effect(i < 8 ? SFX_BELL_0 + i : SFX_FLOAT_0 + i - 8, 120);
}

/* After that it blooms, a flower at a time: each is a change of the land that costs something, and
 * from the disc nobody sees one. Whoever walks there finds them. */
#define FLOWERS 260                  /* tries, over all the pieces */
#define FLOWER_PACE 4                /* ticks for each */
static int flowers;                  /* tries that are left */
static void blooms(void){
  int X;
  int y;
  int Z;
  if (!flowers || g_ticks % FLOWER_PACE) return;
  if (win_realm != SB_EDGE){
    flowers = 0;
    return;
  }
  flowers -= 1;
  edge_piece(flowers % PIECES, &X, &y, &Z);
  int a = guard_random(ANGLE_COUNT);
  int r = guard_random(11);
  int x = X - win_x + (fx_cos(a) * r >> FIX_SHIFT);
  int z = Z - win_z + (fx_sin(a) * r >> FIX_SHIFT);
  if (x < 2 || z < 2 || x >= WORLD_W - 2 || z >= WORLD_W - 2 || !win_ready(x, z)) return;
  int h = y + 12;
  while (h > y - 6 && world_get(x, h - 1, z) == BLOCK_AIR) h -= 1;
  int under = world_get(x, h - 1, z);
  if (under != BLOCK_GRASS && under != BLOCK_MEADOW && under != BLOCK_MOSS && under != BLOCK_AMBERGRASS && under != BLOCK_PETALGRASS && under != BLOCK_HUMUS && under != BLOCK_HOLLOWMOSS) return;
  if (world_get(x, h, z) == BLOCK_AIR) set_block(x, h, z, BLOCK_FLOWERS);
}

/* Whoever stands under it is moved aside. */
static void room(void){
  int wide = 5 * FIX_ONE + 30000;
  if (ball_y > BLOCKS(8)) return;
  guard_stands(guard.x, guard.z, wide);
}

int end_use(void){
  if (guard.stage != GS_FALLS || part != E_LIES || pl.lost || guard_far(guard.x, guard.z) > BLOCKS(10)) return 0;
  goes(E_GIVES);
  guard_award();
  pl.vy = 3400;
  pl.ground = 0;
  return 1;
}

/* Right before it one sees nothing but stone: for a moment it presses one back, softly. */
#define BACK_FOR 34                  /* ticks */
#define BACK_FAR BLOCKS(13)
static void step_back(void){
  int a = guard_way(pl.x, pl.z);
  if (time > BACK_FOR || guard_out(pl.x, pl.z) > BACK_FAR) return;
  pl.vx = fx_mul(fx_cos(a), 8600);
  pl.vz = fx_mul(fx_sin(a), 8600);
}

static void gives_tick(void){
  int k = (time - 20) / ONE_LIGHT;
  int into = (time - 20) % ONE_LIGHT;
  step_back();
  if (time < 20) return;
  if (k < 8 && into == 0){
    given |= 1 << k;
    for (int i = 0; i < 26; ++i){
      int a = i * 157;
      spark_fly(pl.x + fx_cos(a) / 3, pl.y + 70000 + fx_sin(a) / 3, pl.z + fx_sin(a) / 3, guard.x + (pl.x - guard.x) / 3, guard.floor + BLOCKS(3), guard.z + (pl.z - guard.z) / 3, i % 3 ? eclipse_tone(k) : 0xFFF, LIGHT_FLIES - 8 + i / 2);
    }
    audio_effect(SFX_BELL_0 + k, 255);
    audio_effect(SFX_CALL_OUT, 90);
  }
  if (k < 8 && into == LIGHT_FLIES){
    spark_burst(guard.x + (pl.x - guard.x) / 2, guard.floor + BLOCKS(3), guard.z + (pl.z - guard.z) / 2, eclipse_tone(k), 34, 6000, 7);
    guard_shake(6 + k * 2);
    eclipse_pillars(255 & ~given);
  }
  if (k >= 8) goes(E_STILL);
}

static void rises_tick(void){
  int t = fx_clamp((time - 40) * 256 / (RISE_LONG - 60), 0, 256);
  int soft = t * t * (768 - 2 * t) >> 16;
  ball_y = LIES_AT + (UP - LIES_AT) / 256 * soft;
  if (time == 1){
    audio_moment(MOMENT_SUN, 0);
    guard_shake(40);
    if (part_mob(0)) part_at(0, guard.x, guard.floor, guard.z, PART_GONE);
  }
  if (time < 120 && time % 6 == 0) guard_dust(guard.x + fx_cos(time * 97 & ANGLE_MASK) * 5, guard.z + fx_sin(time * 97 & ANGLE_MASK) * 5, BLOCK_VOIDSTONE, 4);
  if (time < 60) guard_shake(14);
  eclipse_turns(4 + t / 4);
  /* What is loose is drawn up with it. */
  if (time % 3 == 0){
    int a = guard_random(ANGLE_COUNT);
    int r = BLOCKS(4 + guard_random(18));
    spark(guard.x + fx_mul(fx_cos(a), r), guard.floor, guard.z + fx_mul(fx_sin(a), r), 0, 3000 + guard_random(3000), 0, 0xAEF, 70, 6);
  }
  if (time % 60 == 30 && time > 120 && time < 380) audio_effect(SFX_FLOAT_0 + (time / 60 & 3), 150);
  if (time > RISE_LONG - 26) white = fx_min(white + 1, 16);
  if (time < RISE_LONG) return;
  goes(E_MORNING);
  audio_effect(SFX_COUNTER, 255);
  audio_effect(SFX_GATE_OPEN, 200);
  hall_air(0xFFE0B0, 0);
  eclipse_pillars(255);
  spark_burst(guard.x, guard.floor + UP, guard.z, 0xBEF, 90, 20000, 8);
}

static void morning_tick(void){
  if (time > 14 && white > 0 && time % 3 == 0) white -= 1;
  for (int i = 0; i < PIECES; ++i) if (time == 40 + i * WAVE + WAVE_FLIES) lights_up(i);
  int k = (time - BACK_FROM) / 12;
  if (k >= 0 && k < 8 && (time - BACK_FROM) % 12 == 0){
    for (int i = 0; i < 9; ++i) spark_fly(guard.x + (pl.x - guard.x) / 3, guard.floor + BLOCKS(17), guard.z + (pl.z - guard.z) / 3, pl.x, pl.y + FIX_ONE, pl.z, i & 1 ? 0xFFF : eclipse_tone(k), 30 + i * 2);
    back |= 1 << k;
    audio_effect(SFX_BELL_0 + k, 130);                                  /* each comes back with the note with which it went */
  }
  if (time < MORNING_LONG) return;
  spark_burst(pl.x, pl.y + FIX_ONE, pl.z, 0xBEF, 50, 5200, 7);
  guard_ends();
  flowers = FLOWERS;
  end_page();
}

void end_tick(void){
  time += 1;
  switch (part){
  case E_FALLS:
    eclipse_turns(time < HOLDS ? 40 - time * 38 / HOLDS : 2);
    if (time < HOLDS){
      if (time % 9 == 1){
        spark_burst(guard.x + guard_random(BLOCKS(8)) - BLOCKS(4), guard.floor + from_y + guard_random(BLOCKS(8)) - BLOCKS(4), guard.z + guard_random(BLOCKS(8)) - BLOCKS(4), eclipse_tone(time / 9 & 7), 30, 7000, 7);
        audio_effect(SFX_BREAK_CRYSTAL, 160);
        guard_shake(12);
      }
    } else if (time <= HOLDS + DROPS){
      int t = time - HOLDS;
      ball_y = from_y - (from_y - LIES_AT) / (DROPS * DROPS) * t * t;
      if (t == DROPS){
        ball_y = LIES_AT;
        strikes_ground();
      }
    }
    guard_makes_room(guard.x, guard.z, BLOCKS(9));
    if (time > HOLDS + DROPS + 70) goes(E_LIES);
    break;
  case E_LIES:
    if (time % 60 == 20 && guard_far(guard.x, guard.z) < BLOCKS(20)) audio_effect(SFX_LISTENER_HEART, 130);
    /* Whoever goes away finds it again: sb.lights says so. */
    if (guard_far(guard.x, guard.z) > BLOCKS(44)){
      guard_ends();
      return;
    }
    break;
  case E_GIVES: gives_tick(); break;
  case E_STILL:
    hall_air(0, 256);
    if (time == 70) audio_effect(SFX_LISTENER_HEART, 200);
    if (time > STILL_LONG) goes(E_RISES);
    break;
  case E_RISES: rises_tick(); break;
  case E_MORNING: morning_tick(); return;
  }
  room();
}

void end_draw(struct Frame* f){
  int lights = 0;
  int lit = part == E_FALLS && time < HOLDS && (time & 6) ? -1 : 0;
  int pose = POSE_ECLIPSE_BALL_STONE;
  int ring_y = ball_y;
  if (part == E_FALLS && time < HOLDS){
    pose = POSE_ECLIPSE_BALL_NIGHT + (time >> 2 & 1);
    lights = time & 4 ? 255 : 0;
  }
  if (part == E_FALLS && time > HOLDS) ring_y = fx_max(ball_y - (time - HOLDS) * 3000, 40000);
  if (part >= E_LIES && part <= E_STILL) ring_y = 40000;
  if (part == E_GIVES && time > 20 + ONE_LIGHT + LIGHT_FLIES){
    int n = (time - 20 - LIGHT_FLIES) / ONE_LIGHT;
    pose = POSE_ECLIPSE_BALL_WAKES + (n >= 7 ? 1 : 0);
  }
  if (part == E_STILL) pose = POSE_ECLIPSE_BALL_WAKES + (time > 66 && time < 84 ? 1 : 0);
  if (part == E_RISES){
    pose = time < 120 ? POSE_ECLIPSE_BALL_WAKES : time < 220 ? POSE_ECLIPSE_BALL_WAKES + 1 : time < 330 ? POSE_ECLIPSE_BALL_WAKES + 2 : POSE_ECLIPSE_BALL_SUN;
    /* The ring comes up round it, and light runs along it. */
    int t = fx_clamp((time - 20) * 256 / 130, 0, 256);
    ring_y = 40000 + (ball_y - 40000) / 256 * t;
    lit = fx_clamp((time - 170) / 45, 0, 4);
    lights = (1 << fx_clamp((time - 170) / 24, 0, 8)) - 1;
    mob_spot(f, guard.x, guard.floor + ball_y, guard.z, 200 + time * 2, time < 220 ? 0x39F : 0x7DF, fx_clamp(time / 90, 1, 5));
  }
  if (part == E_MORNING){
    /* The light on its way to the pieces. */
    for (int i = 0; i < PIECES; ++i){
      int t = time - 40 - i * WAVE;
      if (t < 0 || t > WAVE_FLIES + 40) continue;
      int X;
      int y;
      int Z;
      edge_piece(i, &X, &y, &Z);
      int to_x = (X - win_x << FIX_SHIFT) - guard.x;
      int to_y = (y + 2 << FIX_SHIFT) - guard.floor - UP;
      int to_z = (Z - win_z << FIX_SHIFT) - guard.z;
      if (t > WAVE_FLIES){
        mob_spot(f, guard.x + to_x, guard.floor + UP + to_y, guard.z + to_z, 900 - (t - WAVE_FLIES) * 16, 0x9DF, fx_max(5 - (t - WAVE_FLIES) / 8, 1));
        continue;
      }
      for (int k = 0; k < 9; ++k){
        int s = fx_max(t - k, 0) * 256 / WAVE_FLIES;
        int over = fx_mul(fx_sin(s * 8 & ANGLE_MASK), BLOCKS(9));
        mob_spot(f, guard.x + to_x / 256 * s, guard.floor + UP + to_y / 256 * s + over, guard.z + to_z / 256 * s, 190 - k * 16, k < 3 ? 0xFFF : 0x9EF, 8 - k / 2);
      }
    }
    return;
  }
  eclipse_ball(f, pose, ball_y);
  eclipse_ring(f, ring_y, lights, lit);
}

/* The row of hearts: they beat together, leave one after the other, and come back. */
void end_hud(struct Frame* f){
  if (part == E_FALLS) eclipse_row(f, 255, 0, 0);
  if (part == E_LIES){
    eclipse_row(f, 255, 255, 0);
    if (guard_far(guard.x, guard.z) < BLOCKS(10)) hud_icon(f, ICON_KEY_E, VIEW_W / 2, VIEW_H / 2 + 22, g_ticks % 60 < 8 ? 2 : 0);
  }
  if (part == E_GIVES) eclipse_row(f, 255 & ~given, 0, 0);
  if (part == E_STILL && time < 40) eclipse_row(f, 0, 0, time);
  if (part == E_MORNING && time > BACK_FROM - 30) eclipse_row(f, back, 0, fx_max(BACK_FROM - time, 0));
}

/* ---- the page ---- */

static int page;                     /* ticks for which it has been there, 0: it is not */
static int closing;                  /* ticks of its going */
static int wings;                    /* ticks for which the key for flying is still shown */
#define CLOSES 16
#define PAGE_LONG 400                /* ticks until one is told how to go on */
#define WINGS_LONG 420

void end_page(void){
  page = 1;
  closing = 0;
}
int end_shown(void){ return page > 0; }

void end_page_tick(struct Input* in){
  blooms();
  if (wings > 0 && !sand_page()) wings = pl.flying ? 0 : wings - 1;
  if (!page) return;
  page += 1;
  if (closing && ++closing > CLOSES){
    page = 0;
    /* That one can fly from now on is told once. */
    if (!pl.flying) wings = WINGS_LONG;
  }
  if (!closing && page > 90 && in->pressed) closing = 1;
}

/* A picture and a number that runs up to what it is. */
static void line(struct Frame* f, int i, int thing, int sign, int n, int x, int y, int fade){
  int late = page - 50 - i * 9;
  if (late < 0) return;
  fade = fx_max(fade, fx_clamp(8 - late / 2, 0, 8));
  if (fade == 8) return;
  if (thing) ui_thing(f, thing, 0, x, y, fade);
  else ui_sign(f, sign, x + (16 - ui_sign_width(sign)) / 2, y + (16 - ui_sign_height(sign)) / 2, fade);
  ui_large(f, late > 40 ? n : n / 40 * late + n % 40 * late / 40, x + 21, y + 2, fade);
}

static int met(void){
  int n = 0;
  for (int i = 0; i < 24; ++i) n += sb.beings[i] != 0;
  for (int i = 0; i < 8; ++i) n += sb.beings_more[i] != 0;
  return n;
}

#define SUN_X 160
#define SUN_Y 66
void end_page_draw(struct Frame* f){
  if (!page){
    if (!wings || sand_page()) return;
    int fade = fx_max(fx_clamp(8 - (WINGS_LONG - wings) / 3, 0, 8), fx_clamp(8 - wings / 3, 0, 8));
    int up = (WINGS_LONG - wings) / 5 % 8;
    if (fade == 8) return;
    hud_icon(f, ICON_KEY_F, VIEW_W / 2, 172, fade);
    for (int i = 0; i < 2; ++i) for (int k = 0; k < 5; ++k) hud_box(f, VIEW_W / 2 - k - 1, 156 - up - i * 6 + k, k * 2 + 2, 1, 0xDEF, fx_max(fade, i * 2 + up / 2));
    return;
  }
  f->flats = 0;                      /* nothing else lies over the picture */
  int fade = fx_max(fx_clamp(8 - page / 4, 0, 8), closing / 2);
  if (fade >= 8) return;
  /* The sun in the middle, with rays, and the eight hearts round it. */
  int beat = fx_sin(g_ticks * 16 & ANGLE_MASK) >> 14;
  for (int i = 0; i < 24; ++i){
    int a = i * 171 + g_ticks * 2 & ANGLE_MASK;
    for (int k = 0; k < 3; ++k){
      int r = 18 + k * 3 + beat + (i & 1) * 2;
      hud_box(f, SUN_X + (fx_cos(a) * r >> 16) - 1, SUN_Y + (fx_sin(a) * r >> 16) - 1, 2, 2, k ? 0x7DF : 0xBEF, fx_max(fade, k * 2));
    }
  }
  static short discs[5] = {0x5BF, 0x7DF, 0x9EF, 0xCFF, 0xFFF};
  for (int i = 0; i < 5; ++i){
    int r = 14 - i * 2;
    for (int y = -r; y <= r; ++y){
      int half = (int)fx_isqrt((unsigned)(r * r - y * y));
      hud_box(f, SUN_X - half, SUN_Y + y, half * 2 + 1, 1, discs[i], fade);
    }
  }
  for (int i = 0; i < 8; ++i){
    int in = fx_clamp(page - 14 - i * 5, 0, 24);
    int a = i * 512 - 1024 + (24 - in) * 30 & ANGLE_MASK;
    int r = 46 * in / 24;
    if (in > 2) ui_sign(f, SICON_HEART_GREEN + i, SUN_X - 8 + (fx_cos(a) * r >> 16), SUN_Y - 8 + (fx_sin(a) * r >> 16), fx_max(fade, 8 - in / 3));
  }
  if (page < 44) return;
  if (!closing) ui_pane(f, 24, 134, 272, 62);
  line(f, 0, 0, SICON_SUN, sb.day + 1, 34, 142, fade);
  line(f, 1, ITEM_TOOLS + 3, 0, sb.count[COUNT_DUG], 98, 142, fade);
  line(f, 2, BLOCK_REDBRICK, 0, sb.count[COUNT_PUT], 164, 142, fade);
  line(f, 3, ITEM_HAMMER + 2, 0, sb.count[COUNT_MADE], 230, 142, fade);
  line(f, 4, 0, SICON_WAY, sb.count[COUNT_WAY], 34, 170, fade);
  line(f, 5, ITEM_GLOOM, 0, met(), 98, 170, fade);
  line(f, 6, 0, SICON_HARM, sb.count[COUNT_BEATEN], 164, 170, fade);
  line(f, 7, 0, SICON_CRYSTAL_EMPTY, sb.count[COUNT_DEATHS], 230, 170, fade);
  /* Whoever has looked for long enough is shown that any key goes on. */
  if (page > PAGE_LONG && !closing) hud_icon(f, ICON_MOUSE_LEFT, VIEW_W / 2, 208 + (g_ticks % 64 < 10), fx_clamp(8 - (page - PAGE_LONG) / 4, 2, 8));
}
