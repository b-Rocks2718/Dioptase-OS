/* What lies over the picture while one drives: the dial with overdrive and speed, the name of a place when
 * one first comes there, what has just been found, a rival's lamps, a key that has not been tried yet. The
 * radio's display belongs to radio.c. */
#include "hud.h"
#include "icons.h"
#include "rival.h"
#include "thing.h"

#define DIAL_X 256
#define DIAL_Y 172
#define DIAL_LAMPS 12
#define DIAL_MOST 18                 /* the arc grows by one lamp with each valve */
static char lamp_x[DIAL_MOST] = {1, 3, 5, 8, 12, 17, 22, 27, 32, 37, 42, 47, 51, 54, 56, 57, 57, 56};
static char lamp_y[DIAL_MOST] = {28, 23, 18, 13, 9, 6, 4, 3, 3, 4, 6, 9, 13, 18, 23, 28, 33, 38};

static int key = -1;                 /* the one that is shown */
static int key_time;
static int key_side;                 /* of the shunt: -1 only the left one, 1 the right one, 0 both in turn */
static int key_since;                /* beats since somebody last asked for a key that belongs to a place */

static struct Flat* flat_new(struct Frame* f, int kind, int x, int y, int fade){
  static struct Flat none;
  struct Flat* t = f->flats < FLATS_MAX ? &f->flat[f->flats++] : &none;
  t->kind = (short)kind;
  t->what = 0;
  t->x = (short)x;
  t->y = (short)y;
  t->w = 0;
  t->h = 0;
  t->colour = 0;
  t->fade = (short)fade;
  return t;
}

void hud_icon(struct Frame* f, int icon, int x, int y, int fade){
  if (fade < 16) flat_new(f, FLAT_ICON, x, y, fx_max(fade, 0))->what = (short)icon;
}

void hud_tinted(struct Frame* f, int icon, int x, int y, int colour, int fade){
  if (fade >= 16) return;
  struct Flat* t = flat_new(f, FLAT_ICON, x, y, fx_max(fade, 0));
  t->what = (short)icon;
  t->colour = (short)colour;
}

void hud_box(struct Frame* f, int x, int y, int w, int h, int colour, int fade){
  if (fade >= 16) return;
  struct Flat* t = flat_new(f, FLAT_BOX, x, y, fx_max(fade, 0));
  t->w = (short)w;
  t->h = (short)h;
  t->colour = (short)colour;
}

void hud_dim(struct Frame* f, int x, int y, int w, int h, int fade){
  if (fade >= 16) return;
  struct Flat* t = flat_new(f, FLAT_DIM, x, y, fx_max(fade, 0));
  t->w = (short)w;
  t->h = (short)h;
}

void hud_photo(struct Frame* f, int number, int x, int y, int large, int fade){
  if (fade >= 16) return;
  struct Flat* t = flat_new(f, FLAT_PHOTO, x, y, fx_max(fade, 0));
  t->what = (short)number;
  t->w = (short)large;
}

int hud_text(struct Frame* f, int hand, int x, int y, char* text, int colour, int fade){
  for (; *text; ++text){
    int icon = hand + *text - 32;
    if (*text < 32 || *text > 126) continue;
    if (*text > 32){
      if (colour) hud_tinted(f, icon, x, y, colour, fade);
      else hud_icon(f, icon, x, y, fade);
    }
    x += icon_width(icon);
  }
  return x;
}

int hud_width(int hand, char* text){
  int w = 0;
  for (; *text; ++text) if (*text >= 32 && *text < 127) w += icon_width(hand + *text - 32);
  return w;
}

char* number_text(char* to, int n){
  char digits[12];
  int k = 0;
  if (n < 0){
    *to++ = '-';
    n = -n;
  }
  do {
    digits[k++] = (char)('0' + n % 10);
    n /= 10;
  } while (n);
  while (k) *to++ = digits[--k];
  *to = 0;
  return to;
}

/* ---- Keys that have not been tried ---- */

void hud_key(int which){
  if (key >= 0 || st.keys[which] >= 3) return;
  key = which;
  key_side = 0;
  key_time = 0;
  key_since = -1;
}

/* Our lamps over the dial: while a duel runs, for a while after one has gone out, and under the roof of a
 * station, where they come on again one after the other. */
static int lamps_shown;              /* beats left */
static int lamps_were;
static int lamps_wave;               /* beats since the roof */

static void lamps_beat(void){
  int now = me_lamps();
  lamps_wave += 1;
  if (!g_station_ago && lamps_shown < 170){
    lamps_shown = 200;
    lamps_wave = 0;
  }
  if (now != lamps_were) lamps_shown = fx_max(lamps_shown, 200);
  if (rival_duel() && g_rival.who != RIVAL_SEVEN) lamps_shown = fx_max(lamps_shown, 60);
  if (lamps_shown) lamps_shown -= 1;
  lamps_were = now;
}

/* Which lamp of a row has gone out last: they do so from the edges inward, the left one first. */
static int last_out(int many, int burning){
  int gone = many - burning;
  return gone & 1 ? gone / 2 : many - gone / 2;
}

/* The moment in which a lamp of a row bursts, `age` beats ago: rays fly off, then its glass falls. */
static void draw_burst(struct Frame* f, int x, int y, int age){
  static short way[16] = {8, 0, 6, 6, 0, 8, -6, 6, -8, 0, -6, -6, 0, -8, 6, -6};
  x += 3;
  y += 3;
  if (age < 16) for (int i = 0; i < 16; i += 2){
    int far = 4 + age;
    int thick = age < 6 ? 2 : 1;
    hud_box(f, x + way[i] * far / 8, y + way[i + 1] * far / 8, thick, thick, age < 7 ? 0xFFF : 0x6CF, age - 2);
  }
  if (age < 48) for (int i = 0; i < 6; ++i) hud_box(f, x + way[i * 2 + 1] * age / 40, y - (i & 1) * age / 6 + age * age / 70, 1, 1, i & 1 ? 0xEFF : 0x7DF, age / 4);
}

static void draw_lamps(struct Frame* f){
  int x = DIAL_X + 49 - st.lamps * 9;
  int fade = lamps_shown < 24 ? 16 - lamps_shown * 16 / 24 : 0;
  int last = me.hurt ? last_out(st.lamps, me_lamps()) : -1;
  for (int i = 0; i < st.lamps; ++i){
    int burns = me.burning >> i & 1;
    int wave = lamps_wave < 90 && lamps_wave / 7 == i;
    int just = i == last && !burns && me.hurt >> 2 & 1;
    hud_icon(f, wave || just ? ICON_LAMP_RUN : burns && lamps_wave / 7 >= i ? ICON_LAMP_ON : ICON_LAMP_OFF, x + i * 9, DIAL_Y - 9, fade);
    if (i == last && !burns) draw_burst(f, x + i * 9, DIAL_Y - 9, HURT_BEATS - me.hurt);
  }
}

void hud_remind(int which, int side){
  if (key >= 0 && key != which && key_since >= 0) return;
  if (key != which) key_time = 0;
  key = which;
  key_side = side;
  key_since = 0;
}

static int vain;                     /* beats left in which the arc shows that there was nothing to burn */

void hud_beat(struct Input* in){
  lamps_beat();
  if (vain) vain -= 1;
  if (in->pressed & IN_RUSH && !me.car.rushing && me.car.bar <= RUSH_LEAST && !me.dark){
    vain = 32;
    audio_effect(SFX_OVERDRIVE_OFF, 110);
  }
  static int wants[KEYS_SHOWN] = {IN_GAS, IN_DRIFT, IN_RUSH, IN_SHUNT_L | IN_SHUNT_R, IN_FLASH, IN_MAP, IN_DRIFT, IN_FLASH};
  if (me.title) me.title -= 1;
  if (me.found) me.found -= 1;
  /* The first key of all, when nobody touches anything. */
  if (me.still > 100 && !me.car.v && !st.keys[KEY_GAS]) hud_key(KEY_GAS);
  if (me.car.bar > FIX_ONE / 2 && !me.car.rushing && !st.keys[KEY_RUSH] && me.car.v > SPEED(45)) hud_key(KEY_RUSH);
  /* Before the first bend that is too tight for this speed: the drift. */
  if (!st.keys[KEY_DRIFT] && g_ticks % 8 == 0 && me.car.v > SPEED(40) && !me.car.air && !rival_duel() && drive_most(&me.car, PULL(31)) < me.car.v - SPEED(10)) hud_key(KEY_DRIFT);
  /* The road map, when there is more than one region on it. */
  if (!st.keys[KEY_MAP] && st.rivals && me.title == 1) hud_key(KEY_MAP);
  if (key < 0) return;
  key_time += 1;
  if (key_since >= 0){
    /* It is gone with its reason. */
    if (++key_since > 40) key = -1;
    return;
  }
  int done = in->held & wants[key] && key_time > 20;
  if (done || key_time > 600){
    st.keys[key] += done ? 3 : 1;
    key = -1;
  }
}

static void draw_key(struct Frame* f){
  static short caps[KEYS_SHOWN] = {ICON_KEY_W, ICON_KEY_SPACE, ICON_KEY_SHIFT, ICON_KEY_Q, ICON_KEY_F, ICON_KEY_M, ICON_KEY_SPACE, ICON_KEY_F};
  static short downs[KEYS_SHOWN] = {ICON_KEY_W_DOWN, ICON_KEY_SPACE_DOWN, ICON_KEY_SHIFT_DOWN, ICON_KEY_Q_DOWN, ICON_KEY_F_DOWN, ICON_KEY_M_DOWN, ICON_KEY_SPACE_DOWN, ICON_KEY_F_DOWN};
  int fade = key_time < 20 ? 16 - key_time * 16 / 20 : 0;
  /* Those that are held stay down. */
  int down = key == KEY_OLD || key == KEY_GLIDE ? key_time % 80 > 14 : key_time % 60 > 34;
  int cap = down ? downs[key] : caps[key];
  int x = VIEW_W / 2 - icon_width(cap) / 2;
  if (key == KEY_SHUNT){
    /* One after the other: left, right. */
    int left = key_side ? key_side < 0 : key_time / 60 & 1;
    if (key_side <= 0) hud_icon(f, left && down ? ICON_KEY_Q_DOWN : ICON_KEY_Q, x - 12, 196, fade);
    if (key_side >= 0) hud_icon(f, !left && down ? ICON_KEY_E_DOWN : ICON_KEY_E, x + 12, 196, fade);
  } else hud_icon(f, cap, x, 196, fade);
}

/* ---- The dial ---- */

static void draw_dial(struct Frame* f){
  struct Car* c = &me.car;
  int all = DIAL_LAMPS + fx_clamp(st.valves, 0, DIAL_MOST - DIAL_LAMPS);
  int full = (c->bar * all + FIX_ONE - 1) >> 16;
  int stage = car_stage(c);
  int charged = 0;
  if (c->slide) charged = stage < STAGES ? c->charge * all / g_stage[stage] : all;
  for (int i = 0; i < all; ++i){
    if (vain >> 3 & 1 && !c->slide){
      hud_tinted(f, ICON_LAMP_ON, DIAL_X + lamp_x[i], DIAL_Y + lamp_y[i], 0x13A, 0);
      continue;
    }
    int icon = i < full ? c->rushing ? ICON_LAMP_RUN : ICON_LAMP_ON : ICON_LAMP_OFF;
    if (c->slide && i < charged) icon = ICON_LAMP_BLUE + fx_min(stage, 2);
    else if (c->slide && stage) icon = ICON_LAMP_BLUE + stage - 1;
    /* A new valve: the lamp that has come with it blinks for a moment. */
    if (i == all - 1 && me.found && me.found_what / 32 == 2) icon = me.found >> 3 & 1 ? ICON_LAMP_RUN : ICON_LAMP_OFF;
    hud_icon(f, icon, DIAL_X + lamp_x[i], DIAL_Y + lamp_y[i], 0);
  }
  int speed = fx_abs(c->v) * 216 >> 16;
  if (speed >= 100) hud_icon(f, ICON_DIGIT_0 + speed / 100 % 10, DIAL_X + 18, DIAL_Y + 18, 0);
  if (speed >= 10) hud_icon(f, ICON_DIGIT_0 + speed / 10 % 10, DIAL_X + 29, DIAL_Y + 18, 0);
  hud_icon(f, ICON_DIGIT_0 + speed % 10, DIAL_X + 40, DIAL_Y + 18, 0);
}

/* ---- Names, finds, a rival's lamps ---- */

static void draw_found(struct Frame* f){
  int in = fx_min(100 - me.found, 12);
  int out = fx_min(me.found, 12);
  int x = VIEW_W - 72 * fx_min(in, out) / 12;
  int kind = me.found_what / 32;
  if (kind == 0){
    hud_icon(f, ICON_CASSETTE, x, 70, 0);
    hud_icon(f, ICON_LABEL_COAST + me.found_what % 32 - 1, x + 4, 73, 0);
  } else hud_icon(f, kind == 1 ? ICON_MAP_LAMP : kind == 2 ? ICON_MAP_VALVE : kind == 3 ? ICON_MAP_PAINT : ICON_MAP_POSTCARD, x + 40, 90, 0);
}

static void draw_rival(struct Frame* f){
  int many = g_rival.most;
  int x = VIEW_W / 2 - (many * 9 + 12) / 2;
  int fade = g_rival.seen < 32 ? 16 - g_rival.seen / 2 : 0;
  hud_icon(f, ICON_VOICE_LOU + g_rival.who, x, 8, fade);
  int age = rival_burst();
  int last = age < 80 ? last_out(many, g_rival.lamps) : -1;
  for (int i = 0; i < many; ++i){
    /* From the edges inward, as ours. */
    int burning = i >= (many - g_rival.lamps + 1) / 2 && i < many - (many - g_rival.lamps) / 2;
    hud_icon(f, burning ? ICON_LAMP_ON : i == last && age >> 2 & 1 ? ICON_LAMP_RUN : ICON_LAMP_OFF, x + 13 + i * 9, 10, fade);
    if (i == last && !burning) draw_burst(f, x + 13 + i * 9, 10, age);
  }
}

void hud_draw(struct Frame* f){
  if (!me.scene) draw_dial(f);
  if (!me.scene && lamps_shown) draw_lamps(f);
  if (me.title){
    int icon = ICON_PLACE_COAST + st.region;
    int fade = me.title > 270 ? (me.title - 270) * 16 / 30 : me.title < 40 ? 16 - me.title * 16 / 40 : 0;
    if (st.region < REGION_HOME) hud_icon(f, icon, (VIEW_W - icon_width(icon)) / 2, 28, fade);
  }
  if (me.found) draw_found(f);
  if (g_rival.who && g_rival.most && !me.scene) draw_rival(f);
  if (key >= 0) draw_key(f);
}
