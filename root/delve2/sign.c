/* Signs: writing them in the air, knowing them, holding them on the staff, and how they
 * look as light.
 *
 * A sign is a path of strokes, each going up, down, left or right from where the last one
 * ended. The same path from its other end is the opposite sign: that is how the table is
 * laid out (sign ^ 1), and how the shapes are drawn. */
#include "game.h"

/* Strokes, breath, light (256 as painted), and the colour of its strokes. */
struct SignKind g_sign[SIGN_COUNT] = {
  {2, {3, 2, 0, 0}, 16, 346, 307, 230, 0xAEF},      /* LIGHT */
  {2, {1, 0, 0, 0}, 16, 115, 26, 218, 0xE27},       /* DARK */
  {2, {2, 3, 0, 0}, 16, 256, 371, 77, 0x4FB},       /* PUSH */
  {2, {0, 1, 0, 0}, 16, 358, 77, 282, 0xC4F},       /* PULL */
  {3, {3, 2, 0, 0}, 32, 384, 282, 51, 0x2CF},       /* OPEN */
  {3, {3, 1, 0, 0}, 32, 346, 38, 64, 0x32F},        /* CLOSE */
  {3, {3, 2, 3, 0}, 32, 410, 141, 20, 0x17F},       /* FIRE */
  {3, {0, 1, 0, 0}, 32, 141, 294, 384, 0xFC7},      /* COLD */
  {3, {0, 2, 3, 0}, 32, 38, 371, 128, 0x6F2},       /* WAKE */
  {3, {0, 1, 3, 0}, 32, 77, 64, 333, 0xF44},        /* SLEEP */
  {3, {2, 3, 1, 0}, 32, 90, 192, 397, 0xF94},       /* RISE */
  {3, {2, 0, 1, 0}, 32, 243, 141, 51, 0x37D},       /* FALL */
  {4, {2, 0, 1, 3}, 48, 371, 166, 205, 0xA8F},      /* AFTER */
  {4, {0, 2, 3, 1}, 48, 26, 269, 243, 0xDD2},       /* BEFORE */
  {1, {3, 0, 0, 0}, 0, 179, 358, 243, 0xAF9},       /* HELLO */
  {1, {0, 0, 0, 0}, 0, 120, 240, 170, 0x7A6},       /* GOODBYE */
};

struct Staff g_staff;

/* The corners of the eight shapes as one writes the first sign of each pair, in 1/256 of
 * half their size, x to the right and y up; the other sign goes the same way back. */
static short corner_x[40] = {
  -150, -150, 190, 0, 0,             /* a hook */
  -190, 150, 150, 0, 0,              /* the hook the other way */
  -180, -180, 180, 180, 0,           /* an arch */
  -200, -200, 200, 200, 0,           /* a step */
  -180, -180, 180, 180, 0,           /* a cup */
  -170, 190, 190, -170, 0,           /* a bracket */
  -230, 230, 230, -80, -80,          /* a spiral */
  0, 0, 0, 0, 0};
static short corner_y[40] = {
  -220, 200, 200, 0, 0,
  -200, -200, 220, 0, 0,
  -230, 210, 210, -230, 0,
  -230, 0, 0, 230, 0,
  230, -210, -210, 230, 0,
  -200, -200, 200, 200, 0,
  230, 230, -230, -230, 60,
  -230, 230, 0, 0, 0};

void sign_corner(int sign, int k, int* x, int* y){
  int at = (sign >> 1) * 5 + (sign & 1 ? g_sign[sign].strokes - k : k);
  *x = corner_x[at];
  *y = corner_y[at];
}

int sign_of(char* stroke, int count){
  for (int s = 0; s < SIGN_COUNT; ++s){
    int same = g_sign[s].strokes == count;
    for (int i = 0; i < count && same; ++i) same = g_sign[s].stroke[i] == stroke[i];
    if (same) return s;
  }
  return SIGN_NONE;
}

int sign_known(int sign){ return sign >= SIGN_HELLO || (st.known >> (sign >> 1) & 1); }

void sign_meet(int sign){
  if (sign < 0 || sign_known(sign)) return;
  st.known |= 1 << (sign >> 1);
  audio_moment(MOMENT_SECRET, 0);
}

int sign_great(int a, int b){
  if (a < 0 || b < 0 || (a ^ 1) != b) return -1;
  int pair = a >> 1;
  return pair == 0 ? GREAT_FLASH : pair == 1 ? GREAT_SHATTER : pair == 2 ? GREAT_BITE : pair == 3 ? GREAT_STEAM : pair == 4 ? GREAT_DREAM :
         pair == 5 ? GREAT_QUAKE : pair == 6 ? GREAT_STOP : -1;
}

/* ---- Writing ---- */

#define STROKE_LONG 22               /* pixels of the mouse that make a stroke */
#define HOLD_MOST 96                 /* beats for which the world can hold its breath */
#define SPARK_WAIT 14                /* ticks from spark to spark */

/* One more stroke. The same direction again only makes the last one longer. */
static void stroke_add(int s){
  struct Staff* w = &g_staff;
  w->drag_x = 0;
  w->drag_y = 0;
  if (w->count && w->stroke[w->count - 1] == s) return;
  if (w->count == 0 && (st.flags & SAVED_RING ? w->loaded[1] != SIGN_NONE : w->loaded[0] != SIGN_NONE)){
    /* Nothing more can hang there: what does makes room. */
    w->loaded[0] = SIGN_NONE;
    w->loaded[1] = SIGN_NONE;
  }
  if (w->count >= 5) return;
  w->stroke[w->count] = (char)s;
  w->age[w->count] = 0;
  w->count += 1;
  audio_stroke(WHO_STAFF, s);
}

/* The hand has moved: does it make a stroke? */
static void hand(struct Input* in){
  struct Staff* w = &g_staff;
  if (in->pressed & IN_UP) stroke_add(STROKE_U);
  if (in->pressed & IN_DOWN) stroke_add(STROKE_D);
  if (in->pressed & IN_WEST) stroke_add(STROKE_L);
  if (in->pressed & IN_EAST) stroke_add(STROKE_R);
  w->drag_x += in->hand_x;
  w->drag_y += in->hand_y;
  int ax = fx_abs(w->drag_x);
  int ay = fx_abs(w->drag_y);
  if (ax < STROKE_LONG && ay < STROKE_LONG) return;
  if (ax * 5 > ay * 7) stroke_add(w->drag_x > 0 ? STROKE_R : STROKE_L);
  else if (ay * 5 > ax * 7) stroke_add(w->drag_y > 0 ? STROKE_D : STROKE_U);
  else {
    /* Neither the one nor the other yet: the older half of the way counts less. */
    w->drag_x = w->drag_x * 3 / 4;
    w->drag_y = w->drag_y * 3 / 4;
  }
}

/* The strokes fall to dust. */
static void to_dust(void){
  g_staff.dust = 1;
  audio_effect(SFX_SIGN_DUST, 150);
}

/* The hand has let go: what has been written? */
static void finish(void){
  struct Staff* w = &g_staff;
  int sign = sign_of(w->stroke, w->count);
  int count = w->count;
  w->writing = 0;
  if (count == 0){
    /* A short press without a stroke: let go of what hangs there. */
    if (w->loaded[0] != SIGN_NONE) to_dust();
    w->loaded[0] = SIGN_NONE;
    w->loaded[1] = SIGN_NONE;
    return;
  }
  if (sign != SIGN_NONE && !sign_known(sign) && realm_in_sight(sign)) sign_meet(sign);
  if (sign == SIGN_NONE || !sign_known(sign) || pl.breath < g_sign[sign].cost){
    if (sign != SIGN_NONE && sign_known(sign)) audio_effect(SFX_BREATH_EMPTY, 200);
    to_dust();
    /* There is such a sign, but nobody has said it to one yet. */
    if (sign != SIGN_NONE && !sign_known(sign)) audio_effect(SFX_SIGN_ALMOST, 145);
    return;
  }
  st.flags |= SAVED_WRITTEN;
  pl.breath -= g_sign[sign].cost;
  pl.rest = 0;
  audio_sign(WHO_STAFF, sign);
  if (sign & 1 && sign < SIGN_HELLO) st.flags |= SAVED_BACK;
  if (sign >= SIGN_HELLO){
    w->said = sign;
    w->sent = 1;
    w->how = SAY_SEND;
    act_self(sign);
    return;
  }
  if (w->loaded[0] == SIGN_NONE || !(st.flags & SAVED_RING)) w->loaded[0] = sign;
  else w->loaded[1] = sign;
  w->loaded_at = g_beats;
}

/* Send, say or set down what hangs on the staff. */
static void use(int how){
  struct Staff* w = &g_staff;
  int a = w->loaded[0];
  int b = w->loaded[1];
  int eye[3];
  int dir[3];
  if (how == SAY_SEND){
    player_eye(eye);
    player_look(dir);
    struct Shot* s = shot_new(SHOT_SIGN, a, BY_PLAYER, eye, dir, 26214);
    if (s) s->sign2 = (short)b;
    audio_effect(SFX_SIGN_SEND, 190);
  } else if (how == SAY_SELF){
    int great = sign_great(a, b);
    audio_effect(SFX_SIGN_SELF, 170);
    if (great >= 0) act_great(great, pl.m.x, pl.m.y, player_z(65536), pl.zone);
    else {
      act_self(a);
      if (b != SIGN_NONE) act_self(b);
    }
  } else {
    if (!act_set(a, b)){
      audio_effect(SFX_MENU_BACK, 100);
      return;
    }
    audio_effect(SFX_SIGN_SET, 180);
  }
  w->said = a;
  w->sent = 1;
  w->how = how;
  w->loaded[0] = SIGN_NONE;
  w->loaded[1] = SIGN_NONE;
}

int sign_beat(struct Input* in){
  struct Staff* w = &g_staff;
  if (w->sent && ++w->sent > 40) w->sent = 0;
  if (w->dust && ++w->dust > 40) w->dust = 0;
  for (int i = 0; i < w->count; ++i) w->age[i] += 1;
  int able = (st.flags & SAVED_STAFF) && !pl.dead && !pl.asleep && pl.wet < 3;
  if (!able){
    w->writing = 0;
    w->count = 0;
    return 0;
  }
  if (!w->writing && w->breath_held < HOLD_MOST && (g_beats & 1)) w->breath_held += 1;
  if (in->held & IN_WRITE){
    if (!w->writing && (in->pressed & IN_WRITE)){
      w->writing = 1;
      w->count = 0;
      w->drag_x = 0;
      w->drag_y = 0;
      w->dust = 0;
    }
    if (w->writing){
      w->writing += 1;
      hand(in);
      if (w->breath_held > 0){
        w->breath_held -= 1;
        return 1;
      }
    }
    return 0;
  }
  if (w->writing) finish();
  if (w->loaded[0] != SIGN_NONE){
    if (in->pressed & IN_SEND) use(SAY_SEND);
    else if (in->pressed & IN_SELF) use(SAY_SELF);
    else if (in->pressed & IN_SET) use(SAY_SET);
    if (in->pressed & (IN_SEND | IN_SELF | IN_SET)) pl.spark_wait = SPARK_WAIT;
  }
  return 0;
}

/* ---- How it looks ---- */

void stroke_light(struct Frame* f, int* a, int* b, int size, int colour, int over){
  if (f->strokes >= STROKES_MAX) return;
  struct Stroke* s = &f->stroke[f->strokes++];
  s->x0 = a[0];
  s->y0 = a[1];
  s->z0 = a[2];
  s->x1 = b[0];
  s->y1 = b[1];
  s->z1 = b[2];
  s->size = (short)size;
  s->colour = (short)colour;
  s->over = (short)over;
}

void sign_draw(struct Frame* f, int sign, int* at, int* right, int* up, int size, int shown, int colour, int over){
  int last[3];
  int thick = fx_max(size >> 12, 2);
  for (int k = 0; k <= g_sign[sign].strokes; ++k){
    int cx;
    int cy;
    int p[3];
    sign_corner(sign, k, &cx, &cy);
    cx = cx * (size >> 4) >> 4;
    cy = cy * (size >> 4) >> 4;
    for (int i = 0; i < 3; ++i) p[i] = at[i] + BYDIR(cx, right[i]) + BYDIR(cy, up[i]);
    if (k == 0) glow_add(f, p[0], p[1], p[2], thick * 3, colour, GLOW_ROUND, over);
    else {
      int part = shown - (k - 1) * 256;
      if (part <= 0) return;
      if (part < 256) for (int i = 0; i < 3; ++i) p[i] = last[i] + ((p[i] - last[i]) >> 8) * part;
      stroke_light(f, last, p, thick, colour, over);
      if (part < 256){
        glow_add(f, p[0], p[1], p[2], thick * 4, 0xFFF, GLOW_ROUND, over);
        return;
      }
    }
    for (int i = 0; i < 3; ++i) last[i] = p[i];
  }
}

/* What one is writing, in the frame of the eye: the path so far, its middle before the eye,
 * and the stroke that is just being drawn. */
void writing_draw(struct Frame* f){
  struct Staff* w = &g_staff;
  static int way_x[4] = {0, -1, 1, 0};
  static int way_y[4] = {-1, 0, 0, 1};
  int x[7];
  int y[7];
  int n = w->count;
  int dust = w->dust;
  if ((!w->writing && !dust) || (n == 0 && !w->writing)) return;
  x[0] = 0;
  y[0] = 0;
  int lo_x = 0;
  int hi_x = 0;
  int lo_y = 0;
  int hi_y = 0;
  int sign = sign_of(w->stroke, n);
  int known = sign != SIGN_NONE && sign_known(sign);
  int colour = known ? g_sign[sign].colour : 0x7B8;
  /* A sign that is one but has not been met yet trembles in its own colour for a third of a second. */
  int strange = dust && sign != SIGN_NONE && !known;
  int gone = strange ? fx_max(dust - 20, 0) * 3 / 2 : dust;
  for (int i = 0; i < n; ++i){
    /* A stroke shoots out within six beats. */
    int len = 9000 * fx_min(w->age[i] + 2, 6) / 6;
    if (i == 3) len = len * 5 / 8;
    x[i + 1] = x[i] + way_x[(int)w->stroke[i]] * len;
    y[i + 1] = y[i] + way_y[(int)w->stroke[i]] * len;
    lo_x = fx_min(lo_x, x[i + 1]);
    hi_x = fx_max(hi_x, x[i + 1]);
    lo_y = fx_min(lo_y, y[i + 1]);
    hi_y = fx_max(hi_y, y[i + 1]);
  }
  int mx = (lo_x + hi_x) / 2;
  int my = (lo_y + hi_y) / 2;
  int fall = gone * gone * 14;
  int a[3];
  int b[3];
  a[0] = b[0] = 45000;
  a[1] = 0;
  a[2] = 0;
  if (gone > 30) return;
  for (int i = 0; i <= n; ++i){
    b[1] = -(x[i] - mx) + (strange && !gone ? ((dust * 7 + i * 3) % 5 - 2) * 90 : ((i * 7919) % 5 - 2) * gone * 40);
    b[2] = y[i] - my - fall * (2 + i % 3) / 3;
    if (i == 0) glow_add(f, b[0], b[1], b[2], 5, colour, GLOW_ROUND, 2);
    else stroke_light(f, a, b, gone ? 1 : 2, gone ? 0x443 : strange ? dimmed_colour(g_sign[sign].colour, 16 - (dust >> 2)) : colour, 2);
    a[1] = b[1];
    a[2] = b[2];
  }
  if (w->writing){
    /* The hand, on its way to the next stroke. */
    b[1] = a[1] - fx_clamp(w->drag_x * 300, -6000, 6000);
    b[2] = a[2] - fx_clamp(w->drag_y * 300, -6000, 6000);
    if (w->drag_x || w->drag_y) stroke_light(f, a, b, 1, 0x465, 2);
    glow_add(f, b[0], b[1], b[2], 7, 0x9FB, GLOW_ROUND, 2);
  }
}
