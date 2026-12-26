/* What lies over the picture: the middle of the view, the belt, the names of places,
 * the few hints (game.h). Nothing stays longer than it is needed. */
#include "game.h"
#include "body.h"
#include "icons.h"
#include "assets.h"
#include "book_data.h"

static int belt_shown;               /* ticks the belt is still to be seen */
static int belt_sum;                 /* what was in it when it was looked at last */
static int belt_slot;
#define HINT_LONG 780                /* ticks: whoever has not followed one by then knows it */
#define HINT_VESSEL 400              /* ticks: the keys of a ship or a boat, which are many */
#define HINT_PLACE 80                /* ticks that one stays at least which belongs to a place */
#define HINT_SHAKE 120               /* ticks: a warning, and what comes after it */
static int hint;                     /* the one that is shown, HINT_* */
static int hint_time;
static int keep_time;                /* ticks for which the shelf at home is shown */
static int keep_world;               /* and the world whose keepsake has just come to it */

/* Font icon index for an ASCII character (case-insensitive), or -1 for spaces and unknown characters. */
int hud_glyph(int c){
  if (c >= 'A' && c <= 'Z') return ICON_FONT_A + c - 'A';
  if (c >= 'a' && c <= 'z') return ICON_FONT_A + c - 'a';
  if (c >= '0' && c <= '9') return ICON_FONT_0 + c - '0';
  if (c == '-') return ICON_FONT_DASH;
  if (c == '.') return ICON_FONT_DOT;
  if (c == ',') return ICON_FONT_COMMA;
  if (c == '\'') return ICON_FONT_APOSTROPHE;
  return -1;
}

static int icon_width(int icon){ return (int)(ICON_AT(icon)[0] & 0xFFFF); }
static int icon_height(int icon){ return (int)(ICON_AT(icon)[0] >> 16); }

/* A place for one more flat thing. */
static struct Flat* flat_new(struct Frame* f, int kind, int x, int y, int fade){
  static struct Flat none;
  struct Flat* t = f->flats < FLATS_MAX ? &f->flat[f->flats++] : &none;
  t->kind = (short)kind;
  t->x = (short)x;
  t->y = (short)y;
  t->fade = (short)fade;
  t->w = 0;
  t->h = 0;
  t->colour = 0;
  t->what = 0;
  return t;
}

void hud_icon(struct Frame* f, int icon, int x, int y, int fade){
  if (fade < 8) flat_new(f, FLAT_ICON, x, y, fade)->what = (short)icon;
}

void hud_box(struct Frame* f, int x, int y, int w, int h, int colour, int fade){
  struct Flat* t = flat_new(f, FLAT_BOX, x, y, fade);
  t->w = (short)w;
  t->h = (short)h;
  t->colour = (short)colour;
}

void hud_dim(struct Frame* f, int x, int y, int w, int h, int left){
  struct Flat* t = flat_new(f, FLAT_DIM, x, y, left);
  t->w = (short)w;
  t->h = (short)h;
}

/* What falls out of the belt, and since when. */
#define FALLING 40
static int fell_time;
static int fell_slot;
static int fell_kind;

/* How long the bow of stars over the lantern is to be seen (draw_motes). */
#define MOTE_SHOWN 300               /* ticks */
#define MOTE_IN 70                   /* the last of them, when eight go into the flame */
static int mote_time;

int hud_width(char* text){
  int w = 0;
  for (; *text; ++text){
    int g = hud_glyph(*text);
    w += g < 0 ? 6 : icon_width(g) + 1;
  }
  return w;
}

int hud_text(struct Frame* f, int x, int y, char* text, int fade){
  int from = x;
  for (; *text; ++text){
    int g = hud_glyph(*text);
    if (g >= 0) hud_icon(f, g, x, y, fade);
    x += g < 0 ? 6 : icon_width(g) + 1;
  }
  return x - from;
}

/* A number, its last digit ending at x. */
static void hud_number(struct Frame* f, int x, int y, int n, int fade){
  do {
    int g = ICON_FONT_0 + n % 10;
    x -= icon_width(g);
    hud_icon(f, g, x, y, fade);
    n /= 10;
  } while (n > 0);
}

void hud_hint(int which){
  /* One after the other: two that are of use at the same time would keep each other from
   * ever being seen, or from ever going. But the book is in front of everything, and what
   * shakes one off does not wait. */
  if (hint == which || (st.hints >> which & 1) || (hint && which != HINT_BOOK && which != HINT_HOLD)) return;
  hint = which;
  hint_time = 0;
}

/* Current fade (0..8) for an active hint, or 8 when that hint is not shown. */
int hud_hint_fade(int which){
  if (hint != which) return 8;
  return fx_clamp(8 - (hint_time - 12) / 4, 0, 8);
}

/* Permanently dismiss a hint once its action has been performed. */
void hud_hint_done(int which){
  st.hints |= 1u << which;
  if (hint == which){
    hint = 0;
    hint_time = 0;
  }
}

/* The player is somewhere else at once: what was of use only at the old place goes. */
void hud_elsewhere(void){
  if (hint == HINT_CAREFUL || hint == HINT_CLIMB || hint == HINT_SWIM || hint == HINT_HOLD) hint = 0;
}

void hud_tick(struct Input* in){
  hands_tick();
  book_sheet_tick();
  int sum = 0;
  for (int i = 0; i < BELT; ++i) sum += st.count[i] * (i + 3) + st.kind[i] * 1000;
  if (sum != belt_sum || st.slot != belt_slot || in->slot || in->scroll) belt_shown = 200;
  belt_sum = sum;
  belt_slot = st.slot;
  if (belt_shown > 0) belt_shown -= 1;
  if (fell_time > 0 && fell_time-- == FALLING) audio_effect(SFX_DIG_SOFT + 2, 90);
  hint_time += 1;
  if (keep_time > 0) keep_time -= 1;
  if (mote_time > 0){
    mote_time -= 1;
    /* The flame takes them in. */
    if (mote_time == 6 && (motes_found() & 7) == 0){
      hands_flare();
      audio_effect(SFX_LAMP_ON, 220);
    }
  }
  /* What somebody does by themselves they need not be shown. */
  if (pl.dig) st.hints |= 1u << HINT_DIG;
  if (in->pressed & IN_PUT && pl.wait) st.hints |= 1u << HINT_PUT;
  if (in->slot || in->scroll) st.hints |= 1u << HINT_BELT;
  if (hint && (st.hints >> hint & 1) && hint_time < 60) hint = 0;
  /* A hint goes when what it shows has been done. */
  if (hint == HINT_BOOK){
    if (!book_open()){
      hint = 0;
      hint_time = 0;
    }
    return;
  }
  int done = 0;
  if (hint == HINT_WALK) done = in->held & (IN_FORWARD | IN_BACK | IN_LEFT | IN_RIGHT) && hint_time > 60;
  if (hint == HINT_JUMP) done = in->pressed & IN_JUMP;
  if (hint == HINT_USE) done = in->pressed & IN_USE;
  if (hint == HINT_DIG) done = in->held & IN_DIG && hint_time > 60;
  if (hint == HINT_PUT) done = in->pressed & IN_PUT;
  if (hint == HINT_BELT) done = in->slot || in->scroll || hint_time > 500;
  if (hint == HINT_CAREFUL) done = in->held & IN_DOWN && hint_time > 60;
  if (hint == HINT_CLIMB) done = in->held & IN_DOWN && pl.climbing;
  if (hint == HINT_SWIM) done = in->held & IN_DOWN && pl.wet;
  if (hint == HINT_HOLD){
    done = in->held & IN_DOWN && hint_time > 50;
    if (!done && hint_time > HINT_SHAKE) hint = 0;
  }
  /* What is of use only here goes when one is somewhere else, and comes back with the place;
   * how to tread softly at an edge is said three times. */
  if (hint_time > HINT_PLACE && ((hint == HINT_CLIMB && !pl.climbing) || (hint == HINT_SWIM && !pl.wet))) hint = 0;
  if (hint == HINT_CAREFUL && !done && hint_time > HINT_PLACE * 3){
    static int times;
    times += 1;
    if (times == 3) done = 1;
    else hint = 0;
  }
  if (hint == HINT_STEER || hint == HINT_ROW){
    /* These stand for a while. Who lets go before that is shown them again the next time. */
    done = hint_time > HINT_VESSEL;
    if (!done && !(hint == HINT_STEER ? pl.steers : boat_rows())) hint = 0;
  }
  if (hint && (done || hint_time > HINT_LONG)){
    st.hints |= 1u << hint;
    hint = 0;
    hint_time = 0;
  }
}

/* A small triangle that points up or down; `x` is the column of its tip. */
static void arrow(struct Frame* f, int x, int y, int down, int fade){
  for (int k = 0; k < 4; ++k) hud_box(f, x - k, down ? y + 4 - k : y + k, 1 + k * 2, 1, 0xDEF, fade);
}

/* The four keys for walking, as they lie on the keyboard. */
static void walk_keys(struct Frame* f, int x, int y, int fade){
  hud_icon(f, ICON_KEY_W, x + 15, y - 15, fade);
  hud_icon(f, ICON_KEY_A, x, y, fade);
  hud_icon(f, ICON_KEY_S, x + 15, y, fade);
  hud_icon(f, ICON_KEY_D, x + 30, y, fade);
}

/* Up with Space, down with C. */
static void rise_keys(struct Frame* f, int x, int y, int fade){
  int wide = icon_width(ICON_KEY_SPACE);
  arrow(f, x, y + 4, 0, fade);
  hud_icon(f, ICON_KEY_SPACE, x + 6, y, fade);
  hud_icon(f, ICON_KEY_C, x + wide + 11, y, fade);
  arrow(f, x + wide + 31, y + 4, 1, fade);
}

/* Keys as pictures, low in the middle. */
static void draw_hint(struct Frame* f){
  int fade = fx_clamp(8 - (hint_time - 30) / 4, 0, 8);
  int y = 176;
  if (!hint || fade == 8) return;
  if (hint == HINT_WALK){
    walk_keys(f, 113, y, fade);
    hud_icon(f, ICON_MOUSE, 184 + (fx_sin(hint_time * 40) >> 14), y - 10, fade);
  } else if (hint == HINT_JUMP) hud_icon(f, ICON_KEY_SPACE, 160 - icon_width(ICON_KEY_SPACE) / 2, y, fade);
  else if (hint == HINT_USE) hud_icon(f, ICON_KEY_E, 154, y, fade);
  else if (hint == HINT_DIG) hud_icon(f, ICON_MOUSE_LEFT, 153, y - 8, fade);
  else if (hint == HINT_PUT) hud_icon(f, ICON_MOUSE_RIGHT, 153, y - 8, fade);
  else if (hint == HINT_BELT) hud_icon(f, ICON_MOUSE_WHEEL, 153, y - 8, fade);
  else if (hint == HINT_CAREFUL || (hint == HINT_HOLD && hint_time % 24 < 16)) hud_icon(f, ICON_KEY_C, 154, y, fade);
  else if (hint == HINT_CLIMB){
    /* Up with the one, down with the other. */
    hud_icon(f, ICON_KEY_W, 138, y, fade);
    hud_icon(f, ICON_KEY_C, 168, y, fade);
    arrow(f, 132, y + 4, 0, fade);
    arrow(f, 187, y + 4, 1, fade);
  } else if (hint == HINT_STEER){
    walk_keys(f, 96, y, fade);
    rise_keys(f, 158, y, fade);
  } else if (hint == HINT_SWIM) rise_keys(f, 126, y, fade);
  else if (hint == HINT_ROW) walk_keys(f, 138, y, fade);
}

#define CLIMB_SEEN 117965            /* 1.8 blocks from the eye */

/* The middle of the view. One can aim further up and down than the view tilts. */
static void draw_aim(struct Frame* f){
  int beyond = (pl.pitch >> 4) - f->cam.pitch;
  int y = VIEW_H / 2 - (beyond ? fx_mul(fx_div(fx_sin(beyond), fx_max(fx_cos(beyond), 6000)), FOCAL) : 0);
  int icon = thing_near || (pl.helm >= 0 && !pl.steers) || player_touches() ? ICON_AIM_USE : (pl.aim == 2 && pl.swing) || pl.refused ? ICON_AIM_NO : ICON_AIM;
  hud_icon(f, icon, VIEW_W / 2, y, 0);
  /* Close before something that one can climb a small arrow points up. */
  if (icon == ICON_AIM && pl.aim && pl.aim_near < CLIMB_SEEN && !pl.climbing && !pl.wet && !pl.flying){
    int type = pl.aim_body >= 0 ? BODY_AT(&bodies[pl.aim_body], pl.aim_x, pl.aim_y, pl.aim_z) : world_get(pl.aim_x, pl.aim_y, pl.aim_z);
    if (g_blocks[type].flags & BF_CLIMB) arrow(f, VIEW_W / 2, y - 13 - (g_ticks >> 4 & 1), 0, 2);
  }
  /* How far the digging is: dots on a ring. */
  if (pl.dig){
    int dots = pl.dig * 12 / DIG_DONE;
    for (int i = 0; i <= dots; ++i){
      int a = i * 341 - 1024;
      hud_box(f, VIEW_W / 2 + (fx_cos(a) * 9 >> 16), y + (fx_sin(a) * 9 >> 16), 2, 2, 0xDEF, 0);
    }
  }
}

void hud_fell(int slot, int kind){
  if (kind == BLOCK_AIR) return;
  fell_time = FALLING;
  fell_slot = slot;
  fell_kind = kind;
  belt_shown = fx_max(belt_shown, 200);
}

/* Draw the hotbar along the bottom while it is active, including any block hopping out when the belt overflows. */
static void draw_belt(struct Frame* f){
  int fade = belt_shown > 24 ? 0 : 8 - belt_shown / 3;
  int wide = icon_width(ICON_SLOT);
  if (fade >= 8) return;
  int x = 160 - (wide * BELT + BELT - 1) / 2;
  int y = 208;
  if (fell_time > 0){
    /* It hops out and drops. */
    int t = FALLING - fell_time;
    int side = fell_slot * 2 < BELT ? -1 : 1;
    struct Flat* cube = flat_new(f, FLAT_CUBE, x + fell_slot * (wide + 1) + 4 + side * t, y + 3 - t * 4 + t * t / 6, 0);
    cube->what = (short)fell_kind;
  }
  for (int i = 0; i < BELT; ++i){
    hud_dim(f, x + 1, y + 1, wide - 2, icon_height(ICON_SLOT) - 2, 4 + (fade >> 1));
    hud_icon(f, i == st.slot ? ICON_SLOT_ON : ICON_SLOT, x, y, fade);
    if (st.count[i]){
      struct Flat* t = flat_new(f, FLAT_CUBE, x + 4, y + 3, fade);
      t->what = st.kind[i];
      if (i == st.slot && st.count[i] > 1) hud_number(f, x + wide - 1, y - 13, st.count[i], fade);
    }
    x += wide + 1;
  }
}

/* ---- motes ----
 *
 * Eight stars stand in a bow over the lantern. Every mote lights one; when all of them
 * burn they go into the flame, and the lantern reaches further from then on. */

/* The bow, its stars `out` pixels from the flame, the first `lit` of them burning. */
static void draw_bow(struct Frame* f, int lit, int out, int fade){
  for (int i = 0; i < 8; ++i){
    int a = (125 - i * 23) * 4096 / 360 & ANGLE_MASK;
    int x = 34 + (fx_cos(a) * out >> FIX_SHIFT);
    int y = 203 - (fx_sin(a) * out >> FIX_SHIFT);
    /* The newest one flickers for a while. */
    int young = i == lit - 1 && mote_time > MOTE_SHOWN - 90 && (mote_time & 7) < 3;
    hud_icon(f, ICON_MOTE, x - icon_width(ICON_MOTE) / 2, y - icon_height(ICON_MOTE) / 2, fx_max(fade, i < lit ? young ? 3 : 0 : 6));
  }
}

void hud_mote(void){ mote_time = MOTE_SHOWN; }

/* Draw the fading bow of eight stars above the lantern after a mote is found, pulling them into the flame when a set of eight completes. */
static void draw_motes(struct Frame* f){
  if (mote_time <= 0) return;
  int n = motes_found();
  int full = n > 0 && (n & 7) == 0;
  int out = full && mote_time < MOTE_IN ? 40 * mote_time / MOTE_IN : 40;
  int fade = fx_clamp(8 - (MOTE_SHOWN - mote_time) / 3, 0, 8);
  if (!full) fade = fx_max(fade, fx_clamp(8 - mote_time / 4, 0, 8));
  if (fade < 8) draw_bow(f, full ? 8 : n & 7, out, fade);
}

/* ---- what one keeps ----
 *
 * On the long wall of the house is a shelf with eight places, empty at first. Whoever takes
 * something along sees it under its roof, with a light on every place that has been filled. */

#define KEEP_SHOWN 290
#define KEEP_X 112                   /* of the first place */
#define KEEP_Y 40
#define KEEP_WIDE 12                 /* pixels from one place to the next */
extern short sign_world[7];          /* w_island.c: the places are in the order of the signs */
extern short sign_colour[7];

void hud_keepsake(int world){
  keep_time = KEEP_SHOWN;
  keep_world = world;
}

static void draw_shelf(struct Frame* f){
  if (keep_time <= 0) return;
  int fade = fx_max(fx_clamp(8 - (KEEP_SHOWN - keep_time) / 4, 0, 8), fx_clamp(8 - keep_time / 5, 0, 8));
  if (fade == 8) return;
  hud_box(f, KEEP_X - 8, KEEP_Y + 9, KEEP_WIDE * 8 + 12, 3, 0x456, fade);
  for (int i = 0; i < 8; ++i){
    int w = i < 7 ? sign_world[i] : WORLD_OBSIDIAN;
    int x = KEEP_X + i * KEEP_WIDE;
    hud_box(f, x - 1, KEEP_Y + 6, 10, 3, 0x89A, fade);
    if (!st.worlds[w].keepsake){
      hud_box(f, x + 2, KEEP_Y + 2, 4, 4, 0x333, fade);
      continue;
    }
    int young = w == keep_world && (keep_time & 15) < 7 && keep_time > 120;
    hud_box(f, x, KEEP_Y - 1, 8, 7, young ? 0xFFF : i < 7 ? sign_colour[i] : 0xA88, fade);
    hud_box(f, x + 3, KEEP_Y + 1, 2, 3, 0xFFF, fade);
  }
  /* The roof over it says where that is. */
  for (int k = 0; k < 9; ++k){
    hud_box(f, KEEP_X - 14 + k * 7, KEEP_Y - 6 - k * 2, 8, 3, 0x364, fade);
    hud_box(f, KEEP_X + KEEP_WIDE * 8 + 2 - k * 7, KEEP_Y - 6 - k * 2, 8, 3, 0x364, fade);
  }
}

void hud_lantern(struct Frame* f){
  hands_lamp(f);
  draw_bow(f, motes_found() & 7, 40, 0);
}

void hud_draw(struct Frame* f){
  hands_draw(f);
  if (pl.lost) return;
  draw_aim(f);
  draw_belt(f);
  draw_hint(f);
  draw_motes(f);
  draw_shelf(f);
  book_sheet_draw(f);
}
