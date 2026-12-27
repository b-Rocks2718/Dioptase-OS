/* The house in the house. A model of it stands at the north wall of the playroom, and what is in
 * this room is in its windows, small: somebody with a staff, a horse, and at the back a house.
 *
 * What one does to the little one is done to the great one a moment later, for everything here
 * is said back: knock, and somebody knocks at the sky; push, and the floor slides away. Whoever
 * looks in at its window for a while is looked at, through the round window behind them. */
#include "realm.h"
#include "minds.h"
#include "figures.h"
#include "toy.h"

#define FRONT_X CM(-350)             /* the middle of its front */
#define FRONT_Y CM(9460)
#define SILL CM(-650)                /* of its two windows, which are 1 m square */
#define SAID_BACK 46                 /* ticks until it is done to the great one */
#define KNOCK_APART 24

#define EYE_X M(9)                   /* the round window in the north wall, 3 m in radius */
#define EYE_Y M(98)
#define EYE_Z M(1)
#define EYE_STAYS 380                /* ticks */
#define PEEP 54                      /* ticks one has to look in */

/* What goes on in the great room, in ticks that are left of it. */
#define SNOWS 0
#define EMBERS 1
#define STARS 2                      /* those of the ceiling twinkle */
#define DUST_FALLS 3
#define DUST_RISES 4
#define LAMP_OUT 5
#define LAMP_LOW 6
#define GOES_ON 7
static int on[GOES_ON];

static int said;                     /* the sign that is on its way */
static int due;                      /* ticks until it arrives, 0: none is */
static int knocks;                   /* that are still to come */
static int knock_wait;
static int peep;                     /* ticks for which somebody has been looking in */
static int eye_left;                 /* ticks the eye stays */
static int eye_in;                   /* how far it has come before the window, 0..256 */
static int eye_lids;                 /* pieces */
static int eye_ball;
static int eye_shut;
static int moon;                     /* the light that comes in there */
static int coloured;                 /* the darkness of the room has been changed */
static unsigned toy_chance = 91;     /* only for what glitters */

/* A face before the great window, as large as the window is, that has bent down to look in. It
 * comes from the side; the ball of its eye turns after whoever is in the room, now and then
 * the lids shut, and as long as it is there the moon does not shine in. */
static void eye_moves(void){
  int blink = g_ticks % 230;
  int shut = blink < 9 || (blink > 20 && blink < 27);
  piece_show(eye_lids, eye_in && !shut);
  piece_show(eye_ball, eye_in && !shut);
  piece_show(eye_shut, eye_in && shut);
  if (moon >= 0) g_style[g_region.lights[moon].style] = (unsigned char)(16 - eye_in * 15 / 256);
  if (!eye_in) return;
  int beside = (256 - eye_in) * 6;
  int dx = pl.m.x - EYE_X;
  int dz = player_z(pl.eye) - EYE_Z;
  int far = fx_max(fx_hypot3(dx, pl.m.y - EYE_Y, dz), M(2));
  piece_shift(shut ? eye_shut : eye_lids, beside, 0, 0);
  if (!shut) piece_shift(eye_ball, beside + fx_mul(fx_div(dx, far), 240), 0, fx_mul(fx_div(dz, far), 110));
}

/* Forget everything that was going on when the House is entered. */
void toy_begin(void){
  for (int i = 0; i < GOES_ON; ++i) on[i] = 0;
  due = knocks = knock_wait = peep = eye_left = eye_in = coloured = 0;
  eye_lids = region_piece("EyeLids");
  eye_ball = region_piece("EyeBall");
  eye_shut = region_piece("EyeShut");
  moon = region_light("PlayMoon");
  eye_moves();
}

/* Whether the player is in the playroom, where all of this is. */
static int in_playroom(void){ return fx_abs(pl.m.x) < M(17) && pl.m.y > M(64) && pl.m.y < M(98) && pl.m.z < M(6) && pl.m.z > M(-9); }

/* Whether a place is on the little house or within a hand's breadth of it. */
static int at_toy(int x, int y, int z){ return fx_abs(x - FRONT_X) < CM(340) && y > FRONT_Y - CM(120) && y < FRONT_Y + CM(270) && z < CM(-220); }

int toy_sign(int sign, int x, int y, int z){
  int aloud = sign == SIGN_HELLO || sign == SIGN_GOODBYE;
  if (!in_playroom()) return 0;
  if (aloud ? fx_near_hypot(x - FRONT_X, y - FRONT_Y) > M(5) : !at_toy(x, y, z)) return 0;
  said = sign;
  due = SAID_BACK;
  /* The model itself gives no more than a rattle of its two panes. */
  if (!aloud) sound_at(SFX_GLASS, x, y, z, 110);
  return 1;
}

void toy_struck(int x, int y, int z){
  if (!in_playroom() || !at_toy(x, y, z) || knocks) return;
  sound_at(SFX_DOOR_KNOCK, x, y, z, 90);
  knocks = 3;
  knock_wait = SAID_BACK;
}

/* Something small in the air round the player, from the ceiling down or from the floor up. */
static void speck(int up, int speed, int life, int size, int colour){
  int x = pl.m.x + fx_random(&toy_chance, M(12)) - M(6);
  int y = pl.m.y + fx_random(&toy_chance, M(12)) - M(6);
  int z = up ? pl.m.z + CM(10) : fx_min(pl.m.z + M(4) + fx_random(&toy_chance, M(2)), CM(550));
  spark_new(fx_clamp(x, CM(-1680), CM(1680)), fx_clamp(y, CM(6420), CM(9780)), z, fx_random(&toy_chance, 500) - 250, fx_random(&toy_chance, 500) - 250, up ? speed : -speed, life, size, colour, SPARK_STAY);
}

/* The whole room is moved: everything that stands on its floor keeps its place a little longer. */
static void lurch(int vy, int vz){
  pl.m.vy += vy;
  pl.m.vz = vz;
  pl.m.ground = 0;
  struct Beast* b = beast_find(BEAST_HORSE);
  if (!b || b->mood >= MOOD_CALM) return;
  b->m.vy += vy;
  b->stunned = fx_max(b->stunned, 60);
}

/* What was done to the little house happens to the great one. */
static void said_back(int sign){
  int zone = pl.zone;
  if (sign == SIGN_LIGHT){
    /* Somebody holds a lamp to the window. */
    on[LAMP_OUT] = on[LAMP_LOW] = 0;
    audio_effect(SFX_LIGHT_ON, 255);
    flare(EYE_X, M(95), EYE_Z, M(34), 360, 320, 230, 260, zone);
  } else if (sign == SIGN_DARK){
    on[LAMP_OUT] = 460;
    audio_effect(SFX_DARK_OUT, 255);
  } else if (sign == SIGN_OPEN){
    house_play_door(1);
    audio_effect(SFX_DOOR_GREAT_OPEN, 235);
    on[DUST_FALLS] = 60;
  } else if (sign == SIGN_CLOSE){
    house_play_door(0);
    audio_effect(SFX_DOOR_GREAT_CLOSE, 255);
    on[DUST_FALLS] = 60;
    g_quake = fx_max(g_quake, 12);
  } else if (sign == SIGN_PUSH || sign == SIGN_PULL){
    lurch(sign == SIGN_PUSH ? -11000 : 11000, 2600);
    audio_effect(SFX_GREAT_QUAKE, 255);
    on[DUST_FALLS] = 90;
    g_quake = fx_max(g_quake, 36);
  } else if (sign == SIGN_FIRE){
    on[EMBERS] = 420;
    on[SNOWS] = 0;
    audio_effect(SFX_FIRE_CATCH, 255);
    flare(EYE_X, M(95), EYE_Z, M(34), 420, 170, 50, 320, zone);
  } else if (sign == SIGN_COLD){
    on[SNOWS] = 900;
    on[EMBERS] = 0;
    audio_effect(SFX_COLD_FREEZE, 220);
  } else if (sign == SIGN_WAKE){
    on[STARS] = 420;
    on[LAMP_OUT] = on[LAMP_LOW] = 0;
    audio_effect(SFX_WAKE_RING, 235);
  } else if (sign == SIGN_SLEEP){
    on[LAMP_LOW] = on[STARS] = 760;
    audio_effect(SFX_SLEEP_HUSH, 235);
  } else if (sign == SIGN_RISE){
    /* It has been picked up. */
    pl.feather = fx_max(pl.feather, 240);
    lurch(0, 5200);
    audio_effect(SFX_RISE_PILLAR, 235);
    on[DUST_RISES] = 80;
    g_quake = fx_max(g_quake, 10);
  } else if (sign == SIGN_FALL){
    /* And set down, not gently. */
    lurch(0, 3800);
    audio_effect(SFX_FALL_SHOCK, 255);
    on[DUST_FALLS] = 110;
    g_quake = fx_max(g_quake, 40);
  } else if (sign == SIGN_AFTER){
    on[DUST_FALLS] = 420;
    audio_effect(SFX_AFTER_GROW, 230);
  } else if (sign == SIGN_BEFORE){
    on[DUST_RISES] = 420;
    audio_effect(SFX_BEFORE_MEND, 230);
  } else if (sign == SIGN_HELLO){
    audio_call(CALL_HELLO_ANSWER, 255);
    eye_left = EYE_STAYS;
  } else if (sign == SIGN_GOODBYE){
    if (eye_left) eye_left = fx_min(eye_left, 60);
    else audio_call(CALL_GOODBYE_FAR, 200);
  }
}

/* Whether somebody stands close to one of its windows and looks in. */
static int looks_in(void){
  int dy = FRONT_Y - pl.m.y;
  if (dy < CM(20) || dy > CM(230)) return 0;
  for (int side = -1; side <= 1; side += 2){
    int dx = FRONT_X + side * CM(150) - pl.m.x;
    int dz = SILL + CM(50) - player_z(pl.eye);
    if (fx_abs(dx) > CM(130)) continue;
    if (fx_abs(fx_turn(pl.yaw, fx_atan2(dy, dx))) < 3200 && fx_abs(fx_turn(pl.pitch, fx_atan2(dz, fx_hypot(dx, dy)))) < 3600) return 1;
  }
  return 0;
}

/* The room as it is while something goes on in it; and what falls or rises there. */
static void goes_on(void){
  for (int i = 0; i < GOES_ON; ++i) if (on[i]) on[i] -= 1;
  if (on[SNOWS]) speck(0, 1500, 170, 5 + fx_random(&toy_chance, 5), 0xFEC);
  if (on[EMBERS] && g_ticks % 3 == 0) speck(0, 1100, 200, 4 + fx_random(&toy_chance, 5), 0x27F);
  if (on[DUST_FALLS] && g_ticks % 2 == 0) speck(0, 3600, 80, 3 + fx_random(&toy_chance, 4), 0x79A);
  if (on[DUST_RISES] && g_ticks % 2 == 0) speck(1, 2200, 130, 3 + fx_random(&toy_chance, 4), 0x9BC);
  if (on[LAMP_LOW]) hum_at(HUM_LULLABY_FAR, pl.m.x, pl.m.y, pl.m.z + M(9), 255);
  int bright = on[LAMP_OUT] ? 0 : on[LAMP_LOW] ? 5 : 16;
  if (moon >= 0 && !eye_in && g_ticks % 4 == 0) g_style[g_region.lights[moon].style] = (unsigned char)fx_toward(g_style[g_region.lights[moon].style], bright ? 16 : 0, 2);
  int l = region_light("PlayLamp");
  if (l >= 0 && g_ticks % 4 == 0){
    int now = g_style[g_region.lights[l].style];
    if (now != bright) house_shade("PlayLamp", fx_toward(now, bright, 2));
  }
  /* The colour of the darkness: blue, red, or none at all. */
  int want = on[LAMP_OUT] ? 1 : on[SNOWS] ? 2 : on[EMBERS] ? 3 : 0;
  if (want == coloured) return;
  coloured = want;
  if (want) realm_light(want == 1 ? 0x040203 : want == 2 ? 0x2A160C : 0x08143A, want == 1 ? 200 : 28, 50);
  else realm_light(-1, -1, 80);
}

void toy_tick(void){
  if (!in_playroom()){
    int any = coloured;
    for (int i = 0; i < GOES_ON; ++i) any |= on[i];
    if (any){
      house_shade("PlayLamp", 16);
      realm_light(-1, -1, 40);
    }
    if (any | due | knocks | eye_left) toy_begin();
    return;
  }
  if (due && --due == 0) said_back(said);
  if (knocks && --knock_wait <= 0){
    knocks -= 1;
    knock_wait = KNOCK_APART;
    audio_effect(SFX_SKY_KNOCK, 255);
    on[DUST_FALLS] = fx_max(on[DUST_FALLS], 24);
    g_quake = fx_max(g_quake, 11);
  }
  peep = looks_in() ? fx_min(peep + 1, 400) : 0;
  if (peep == PEEP && !eye_left) eye_left = EYE_STAYS;
  if (eye_left == 40) audio_effect(SFX_MOTHER_CLOTH, 115);
  if (eye_left && peep < PEEP) eye_left -= 1;
  int was = eye_in;
  eye_in = fx_toward(eye_in, eye_left > 40 ? 256 : 0, 5);
  if (!was && eye_in) audio_effect(SFX_EYE_LOOKS, 240);
  if (was | eye_in) eye_moves();
  goes_on();
}

/* A dark line on a pane, from u0, v0 to u1, v1, cm right of the front's middle and over the sill. */
static void pane_line(struct Frame* f, int u0, int v0, int u1, int v1, int size, int colour){
  if (f->strokes >= STROKES_MAX) return;
  struct Stroke* w = &f->stroke[f->strokes++];
  w->x0 = FRONT_X + CM(u0);
  w->x1 = FRONT_X + CM(u1);
  w->y0 = w->y1 = FRONT_Y - CM(7);
  w->z0 = SILL + CM(v0);
  w->z1 = SILL + CM(v1);
  w->size = (short)size;
  w->colour = (short)(colour | STROKE_COVERS);
  w->over = 0;
}

/* Where something of the great room is in the little one, seen from its front. Each of the two
 * windows shows one half of it: cm right of the front's middle, how high its foot is over the
 * sill, and its size, 256 for what is nearest. */
static void small_place(int x, int y, int* u, int* v, int* size){
  int back = fx_clamp((y - M(64)) >> 8, 0, 34 * 256) / 34;
  int across = fx_clamp((x >> 8) * 100 / 256, -1650, 1650);
  *size = 256 - back * 110 / 256;
  *u = (across < 0 ? across + 850 : across - 850) * 36 / 850 * *size / 256 + (across < 0 ? -150 : 150);
  *v = 5 + back * 24 / 256;
}

/* Who is in the room is in its windows, and moves when they move. */
static void small_ones(struct Frame* f){
  static int flat_right[3] = {16384, 0, 0};
  static int flat_up[3] = {0, 0, 16384};
  int u;
  int v;
  int k;
  /* The house at the back of the little room, with two lights in it. */
  small_place(FRONT_X, FRONT_Y, &u, &v, &k);
  pane_line(f, u - 8, v + 5, u + 8, v + 5, 13, 0x79A);
  pane_line(f, u - 11, v + 12, u + 11, v + 12, 4, 0x128);
  pane_line(f, u - 7, v + 15, u + 7, v + 15, 4, 0x128);
  pane_line(f, u - 3, v + 18, u + 3, v + 18, 4, 0x128);
  pane_line(f, u - 5, v + 6, u - 4, v + 6, 3, 0x4BF);
  pane_line(f, u + 4, v + 6, u + 5, v + 6, 3, 0x4BF);
  struct Beast* b = beast_find(BEAST_HORSE);
  if (b){
    int at[3];
    small_place(b->m.x, b->m.y, &u, &v, &k);
    at[0] = FRONT_X + CM(u);
    at[1] = FRONT_Y - CM(8);
    at[2] = SILL + CM(v) + CM(8);
    flat_right[0] = fx_cos(b->yaw) < 0 ? -16384 : 16384;
    house_mark(f, MARK_HORSE, at, flat_right, flat_up, CM(1) * k / 256, 3, 0x013 | STROKE_COVERS);
  }
  small_place(pl.m.x, pl.m.y, &u, &v, &k);
  int tall = 34 * k / 256;
  int step = fx_near_hypot(pl.m.vx, pl.m.vy) > 600 ? (g_ticks / 6 & 1) + 1 : 1;
  pane_line(f, u - step, v, u, v + tall * 3 / 8, 4, 0x012);
  pane_line(f, u + step, v, u, v + tall * 3 / 8, 4, 0x012);
  pane_line(f, u, v + tall * 3 / 8, u, v + tall * 3 / 4, 8, 0x012);
  pane_line(f, u, v + tall * 7 / 8, u, v + tall, 7, 0x012);
  pane_line(f, u + 5, v, u + 5, v + tall * 9 / 8, 2, 0x012);
  glow_add(f, FRONT_X + CM(u + 5), FRONT_Y - CM(9), SILL + CM(v + tall * 9 / 8), 9, 0x4C4, GLOW_ROUND, 0);
}

void toy_draw(struct Frame* f){
  if (!in_playroom()) return;
  if (fx_near_hypot(pl.m.x - FRONT_X, pl.m.y - FRONT_Y) < M(15)) small_ones(f);
  if (!on[STARS]) return;
  /* The stars on the ceiling, each in its own time. */
  int much = fx_min(on[STARS], 60) / 4;
  for (int i = 0; i < 160; ++i){
    int x = (i * 7919 % 3200 - 1600) * 655;
    int y = (6500 + i * 104729 % 3200) * 655;
    if (fx_near_hypot(x - pl.m.x, y - pl.m.y) > M(15)) continue;
    int bright = (fx_sin(g_ticks * (170 + i % 37 * 13) + i * 5000) >> 10) * much / 15;
    if (bright > 1) glow_add(f, x, y, CM(580), 40 + i % 3 * 22, dimmed_colour(0xDEB, bright), GLOW_ROUND, 0);
  }
}
