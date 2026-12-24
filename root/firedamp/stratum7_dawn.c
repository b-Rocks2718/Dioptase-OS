/* The day. Outside, the far view of the last hall: it grows dark while the light
 * is drunk, and when it comes back the sun is there again, and with it another
 * picture (data/7.day, painted by tools/day7.py). Inside, how the light gets in: the
 * heart that has been warmed burns a way up through the black glass in the shaft,
 * layer by layer in all eight hues, daylight comes down, and whoever never had a
 * shape finds one. See stratum7_last.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "skin.h"
#include "act.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "sound.h"
#include "thing.h"
#include "words.h"
#include "rival.h"
#include "stratum7_last.h"

/* ---- Outside ---- */

#define SUN_X 147                    /* the disc in the far view: its middle and radius */
#define SUN_Y 122
#define SUN_R 34
#define VISTA_BLACK 256              /* a field of a tone that is as dark as it gets */

static unsigned night_tone[256];     /* the palette and the light of the night, as the look has them */
static int night_ambient[3];
static int day_ambient[3] = {470, 400, 330};
static unsigned* day;                /* the file: 256 tones, then the picture */
static int night_dark;
static int rows_done;                /* of the picture that is there now: those that show the day */
static unsigned char black;          /* the darkest colour of the day: the disc before the sun */
static unsigned char half_width[70]; /* of a disc of radius SUN_R, by rows from its upper edge */
static int part_mask;
static int part_stone;
static int own_hue;                  /* its fire is of a colour that is far from his */

/* A field of a tone, lowered by so much, but never blacker than black. */
static unsigned lowered(unsigned tone, int shift, int by){
  int f = (int)(tone >> shift & 1023) - by;
  return (unsigned)num_clamp(f, VISTA_BLACK, 1000) << shift;
}

void dawn_far(int dark){
  night_dark = dark;
  for (int i = 0; i < 256; i++){
    unsigned t = night_tone[i];
    int r = (int)(t >> 20 & 1023) - VISTA_BLACK;
    int g = (int)(t >> 10 & 1023) - VISTA_BLACK;
    int b = (int)(t & 1023) - VISTA_BLACK;
    game_look->vista_tone[i] = TONE(VISTA_BLACK + (r * (256 - dark) >> 8), VISTA_BLACK + (g * (256 - dark) >> 8), VISTA_BLACK + (b * (256 - dark) >> 8));
  }
  for (int i = 0; i < 3; i++) game_look->ambient[i] = night_ambient[i] * (256 - dark) >> 8;
}

/* The day's picture takes the place of the other one, some rows at a time: nobody
 * sees it as long as it is dark. */
static void bring_rows(int n){
  unsigned* from = day + 256 + rows_done * (VISTA_W / 4);
  unsigned* to = (unsigned*)((char*)game_look + game_look->vista) + rows_done * (VISTA_W / 4);
  n = num_min(n, VISTA_H - rows_done);
  for (int i = 0; i < n * (VISTA_W / 4); i++) to[i] = from[i];
  rows_done += n;
}

/* Its palette, 0 before the first light .. 256 full day: red comes first. */
static void day_light(int k){
  int less = 256 - k;
  for (int i = 0; i < 256; i++){
    unsigned t = day[i];
    game_look->vista_tone[i] = lowered(t, 20, less * 7 / 8) | lowered(t, 10, less * 11 / 8) | lowered(t, 0, less * 9 / 8);
  }
  for (int i = 0; i < 3; i++) game_look->ambient[i] = day_ambient[i] * k >> 8;
}

/* The black disc with its middle (dx, dy) away from that of the sun: it is only
 * seen where the sun is behind it. */
static void put_disc(int dx, int dy){
  unsigned char* to = (unsigned char*)game_look + game_look->vista;
  unsigned char* from = (unsigned char*)(day + 256);
  for (int j = 0; j < 2 * SUN_R; j++){
    int row = (SUN_Y - SUN_R + j) * VISTA_W + SUN_X;
    int w = half_width[j];
    int k = j - dy;
    for (int x = -w; x <= w; x++) to[row + x] = from[row + x];
    if (k < 0 || k >= 2 * SUN_R) continue;
    int left = num_max(-w, dx - half_width[k]);
    int right = num_min(w, dx + half_width[k]);
    for (int x = left; x <= right; x++) to[row + x] = black;
  }
}

/* The darkest colour in the day's picture, for the disc in front of its sun. */
static void find_black(void){
  int least = 1 << 30;
  for (int i = 0; i < 256; i++){
    int sum = (day[i] >> 20 & 1023) + (day[i] >> 10 & 1023) + (day[i] & 1023);
    if (sum >= least) continue;
    least = sum;
    black = i;
  }
}

/* The look is read anew whenever the stratum is entered: this is how it was. */
void dawn_dress(void){
  int bytes;
  if (!day) day = (unsigned*)plat_map_file("/firedamp/data/7.day", &bytes);
  for (int i = 0; i < 256; i++) night_tone[i] = game_look->vista_tone[i];
  for (int i = 0; i < 3; i++) night_ambient[i] = game_look->ambient[i];
  for (int j = 0; j < 2 * SUN_R; j++) half_width[j] = num_root(num_max(SUN_R * SUN_R - (j - SUN_R) * (j - SUN_R), 0));
  rows_done = 0;
  night_dark = 0;
  if (day) find_black();
  part_mask = skin_figure("shape-mask");
  part_stone = skin_figure("shape-heart");
}

/* ---- The scene ---- */

#define RISES 26                     /* ticks: the light of the heart begins to go up */
#define FIRST_LAYER 62               /* the lowest layer of the glass has burnt away, */
#define LAYER_LATER 14               /* and the next, */
#define BREAKS (FIRST_LAYER + 8 * LAYER_LATER)
#define COMES_DOWN (BREAKS + 26)     /* the picture follows the light down again */
#define SUN_COMES (COMES_DOWN + 50)
#define SUN_FREE (SUN_COMES + 170)   /* the disc has gone by */
#define TAKES_SHAPE (SUN_COMES + 60) /* what is left of it flows together */
#define HAS_SHAPE (TAKES_SHAPE + 70)
#define SPEAKS (HAS_SHAPE + 50)      /* it says something, */
#define ANSWERS (SPEAKS + 36)        /* he says something, with a spark in it, */
#define CATCHES (ANSWERS + 20)       /* and then it has a fire too */
#define GOES_HOME (CATCHES + 80)
#define ENDS (GOES_HOME + 80)
#define SHAFT_HALF 56                /* cells: half the width of the shaft */
#define APART 17                     /* cells: each of the two sits so far from the middle, before the sun */
#define SONG_WAITS 640               /* before anybody sings */
#define MASK_ASIDE 108               /* and its mask lies so far away */
static int at_x;                     /* where it lay, 1/256 cells */
static int at_y;
static struct Hero own;              /* the shape it finds */
static int own_x;                    /* where that sits */
static int aside;                    /* -1, 1: the side of the middle on which Wick is */
static int mask_x;                   /* its mask falls */
static int mask_y;
static int mask_vy;
static int mask_turn;

static int notes[8] = {256, 288, 323, 341, 384, 430, 484, 512};
#define LAYERS 8                     /* of a tile each, from the ceiling of the hall up: black glass, which no fire of his marks */
#define SHAFT_TOP (last.top - LAYERS * TILE) /* cells: the upper edge of the last one */
/* In which hue each of them burns, from below. White is next to the day. */
static int layer_hue[LAYERS] = {HUE_CARBON, HUE_COPPER, HUE_STRONTIUM, HUE_SODIUM, HUE_POTASSIUM, HUE_CRYOLITE, HUE_SULPHUR, HUE_MAGNESIUM};

/* Layer i of the glass, counted from below, turns into the cell c, which may be air. */
static void turn_layer(int i, int c){
  scene_edit(EDIT_BOX, last.middle - SHAFT_HALF, last.top - (i + 1) * TILE, SHAFT_HALF * 2, TILE, c);
}

/* The light has come up to layer i: it glows, and burns away as crust does. */
static void light_layer(int i){
  turn_layer(i, CELL(WARD, FLAME_COL(layer_hue[i], 5)));
  for (int k = -2; k <= 2; k++) scene_edit(EDIT_FIRE, last.middle + k * 24, last.top - i * TILE - 4, 9, layer_hue[i], 200);
}

/* Layer i has burnt through. */
static void layer_goes(int i){
  int y = last.top - i * TILE - TILE / 2;
  turn_layer(i, 0);
  sound_play(SFX_CHOIR, 256, notes[i]);
  sound_play(SFX_GLASS, 200, 200 + i * 20);
  game_shake(900);
  game_flash(26);
  for (int k = -2; k <= 2; k++) spark_fire(SPARK_SPARK, last.middle + k * 20 << 8, y << 8, 14, 1300, 0, 200, layer_hue[i]);
}

/* Somebody lies on the glass on that side of the middle, with the face to it and the body straight behind. */
static void lay(struct Hero* h, int x, int side){
  int floor = (last.floor << 8) - 1100;
  hero_place(h, x + side * (40 << 8), floor);
  h->mode = HERO_HOLDS;
  for (int i = 39; i >= 0; i--) hero_follow(h, x + side * (i << 8), floor, 0, -256);
  h->facing = -side;
  h->look = side < 0 ? 0 : TURN / 2;
}

void dawn_begin(int x, int y){
  last_go(LAST_DAWN);
  at_x = x;
  at_y = y;
  mask_y = 0;
  mask_vy = 0;
  mask_turn = 0;
  aside = wick.x >> 8 < last.middle ? -1 : 1;
  own_x = last.middle - aside * APART << 8;
  lay(&own, own_x, -aside);
  own.flame = 0;
  dark_dress(&own);
  own_hue = wick.hue == HUE_SULPHUR || wick.hue == HUE_CRYOLITE || wick.hue == HUE_POTASSIUM ? HUE_CARBON : HUE_SULPHUR;
  own.fire = SKIN_FIRE(own_hue, 0);
  thing_boss_dies();
  rival_beat();
  hall_drunk(HALL_LAMPS);
  sound_play(SFX_WHOOSH, 256, 160);
  sound_play(SFX_CHOIR, 256, 256);
  game_flash(60);
  play.held = 1;
  game_save();
}

/* Ticks since a moment of the scene, negative before it. */
static int time_since(int t){ return last.time - t; }

int dawn_bright(void){ return last.stage == LAST_DAY || time_since(SUN_COMES) >= 0; }

/* What is left of it: drops that lie about, and then run together to somebody
 * small. */
static void flow_together(void){
  int t = time_since(TAKES_SHAPE);
  int nx;
  int ny;
  for (int i = 0; i < DROPS; i++){
    struct Drop* d = &drops[i];
    if (t < 0){
      d->to_r = 1500 + (i * 37 & 511);
      d->vy = num_min(d->vy + 40, 1200);
      d->y = num_min(d->y + d->vy, (last.floor << 8) - 700);
      d->x += d->vx;
      d->vx = d->vx * 7 / 8;
      d->r += (d->to_r - d->r) / 12;
      continue;
    }
    hero_spine(&own, i / 3, &d->to_x, &d->to_y, &nx, &ny);
    d->to_r = t < 44 ? 900 : 300;
  }
  if (t >= 0) drops_flow(0, 0, 1);
}

/* Whoever has found a shape now: it looks at itself, then at him, says something, catches fire from what he
 * answers, and leaps into the glass, to where the picture of somebody with a light belongs. */
static void tick_own(void){
  int t = last.time;
  int home = time_since(GOES_HOME);
  if (home < 0){
    hero_follow(&own, own_x, own.y, 0, -256);
    /* First it looks at itself: a foot, a tail. Then at him. */
    if (t < HAS_SHAPE + 22) dark_look(&own, own_x + aside * 2000, (last.floor << 8) + 3000);
    else if (t < HAS_SHAPE + 40) dark_look(&own, own_x + aside * 3000, own.y - 6000);
    else dark_look(&own, wick.x, wick.y);
    if (t == SPEAKS || t == SPEAKS + 13){
      sound_play(SFX_CHIRP, 170, 300 + (t - SPEAKS) * 5);
      own.mouth = 220;
    }
    own.mouth = num_max(own.mouth - 14, 0);
    if (own.blink) own.blink--;
    else if (t % 90 == 17) own.blink = 7;
    if (t >= CATCHES) own.flame = num_min(own.flame + 6, 256);
    return;
  }
  /* Down into the glass, to where the picture of somebody with a light belongs:
   * below his feet. */
  int k = num_min(home, 40);
  int x = own_x + (wick.x - own_x) / 40 * k;
  int y = (last.floor << 8) - 1100 - (num_sin(k * TURN / 2 / 40) * 26 >> 4) + (home > 24 ? (home - 24) * 420 : 0);
  if (y < hall_below(wick.y)) hero_follow(&own, x, y, 0, -256);
  own.mode = HERO_FLIES;
  dark_look(&own, x + aside * 2000, home < 16 ? y - 2000 : y + 3000);
  if (home == 33){
    sound_play(SFX_SPLASH, 150, 330);
    hall_ring(x, 256);
    hall_ring(x + 900, 180);
    game_story(word_boss_end[play.stratum]);               /* at the foot of the picture, where it is not before the sun */
  }
}

/* He answers, and what he says has a spark in it. */
static void tick_answer(void){
  int t = time_since(ANSWERS);
  if (t < 0 || t > 20) return;
  int x;
  int y;
  hero_mouth(&wick, &x, &y);
  if (t == 0 || t == 11){
    sound_play(SFX_CHIRP, 200, 256 + t * 6);
    spark_fire(SPARK_SPARK, x, y, 5, 420, -aside * 500, -160, wick.hue);
  }
  if (t < 17) wick.mouth = t == 9 ? 60 : 220;
  if (last.time == CATCHES){
    hero_mouth(&own, &x, &y);
    spark_fire(SPARK_EMBER, own.x, own.y - 1200, 14, 500, 0, -200, own_hue);
    sound_play(SFX_WHOOSH, 130, 380);
    for (int i = 0; i < 3; i++) sound_play(SFX_CHOIR, 200, notes[i * 2 + 1]);
  }
}

void dawn_tick(void){
  int t = last.time;
  if (!day) return;
  if (last.stage == LAST_DAY){
    if (rows_done < VISTA_H){
      bring_rows(VISTA_H);
      day_light(256);
    }
    /* Its song belongs to the end: who stays here for longer hears that of the hearths. */
    if (last.time >= SONG_WAITS && last.time % 64 == 0 && !play.held) sound_music(MUSIC_HEARTH);
    return;
  }
  play.held = 1;
  play.rush = 1;
  play.safe = 60;
  bring_rows(4);
  /* Layer after layer glows for as long as the next one needs, and then it is gone. */
  int since = t - FIRST_LAYER + LAYER_LATER;
  int step = since / LAYER_LATER;
  if (since >= 0 && since % LAYER_LATER == 0 && step <= LAYERS){
    if (step < LAYERS) light_layer(step);
    if (step) layer_goes(step - 1);
  }
  if (t == SUN_COMES - 12) sound_music(MUSIC_DAWN);
  if (t == BREAKS){
    /* Nobody sees him now: when the picture comes down again he has found his place before the sun. */
    lay(&wick, last.middle + aside * APART << 8, aside);
    sound_play(SFX_BLAST_BIG, 190, 200);
    game_flash(150);
    game_shake(1500);
  }
  /* The mask lets go when the light touches it, and rolls away. */
  if (t > BREAKS + 14 && mask_y < last.floor - 24 << 8){
    if (!mask_y){
      mask_y = at_y - (62 << 8);
      mask_x = at_x;
      mask_vy = -500;
    }
    mask_vy = num_min(mask_vy + 26, 1000);
    mask_y = num_min(mask_y + mask_vy, last.floor - 24 << 8);
    mask_x -= aside * 430;
    mask_turn -= aside * 12;
    if (mask_y == last.floor - 24 << 8){
      sound_play(SFX_LAND, 240, 160);
      sound_play(SFX_GLASS, 90, 300);
      hall_ring(mask_x, 256);
      game_shake(500);
    }
  }
  int sun = num_clamp(time_since(SUN_COMES), 0, SUN_FREE - SUN_COMES);
  if (t >= SUN_COMES && t <= SUN_FREE && rows_done >= VISTA_H){
    day_light(num_min(sun * 256 / 150, 256));
    if (sun % 3 == 0){
      int go = sun * 74 / (SUN_FREE - SUN_COMES);
      put_disc(-go, -go * 3 / 4);
    }
  } else if (t < SUN_COMES && t > 4 && rows_done >= VISTA_H) put_disc(0, 0);
  flow_together();
  if (t >= HAS_SHAPE - 14) tick_own();
  tick_answer();
  /* Up with the light, down with the light. */
  int y = last.floor - 90;
  if (t > RISES && t < COMES_DOWN) y = last.floor - 90 - num_min((t - RISES) * 4, last.floor - 90 - SHAFT_TOP - 30);
  else if (t >= COMES_DOWN) y = num_min(SHAFT_TOP + 30 + (t - COMES_DOWN) * 6, last.floor + 40);
  play.look[0] = last.middle;
  play.look[1] = y;
  if (t < ENDS) return;
  play.look[0] = 0;
  play.rush = 0;
  play.held = 0;
  day_light(256);
  last_go(LAST_DAY);
}

/* ---- What it looks like ---- */

/* Daylight comes down the shaft, and dust turns in it. part: 0 .. 256; from here
 * down to a row. */
#define DUST 54
static void draw_daylight(int part, int down){
  int y0 = num_max(scene->view.y, SHAFT_TOP - 60);
  int y1 = num_min(scene->view.y + SCREEN_H, down);
  if (y1 <= y0 || !game_near(last.middle << 8, scene->view.y + 100 << 8, 90)) return;
  int faint = 6 + (256 - part) / 6 + (last.stage == LAST_DAY ? 10 : 0);
  for (int i = 0; i < DUST; i++){
    /* Each sinks at its own pace and sways; further down the light is wider. */
    int y = y0 + (i * 977 + play.time * (2 + i % 3) / 6) % (y1 - y0);
    int wide = SHAFT_HALF - 4 + (y > last.top ? (y - last.top) / 5 : 0);
    int x = last.middle + (num_sin(i * 331 + play.time * (1 + i % 2)) * wide >> 12);
    int beat = num_sin(play.time * (3 + i % 4) + i * 170) >> 8;
    scene_speck(x << 8, y << 8, 1 + (i % 5 == 0) + SPARK_ADD, shade_dimmed(fire_tone(HUE_SODIUM, 7), faint + beat + 16));
  }
  for (int k = 0; k < 3; k++) if (last.top + k * 70 < down) scene_lamp(last.middle << 8, last.top + k * 70 << 8, 44, 880 * part >> 8, 780 * part >> 8, 600 * part >> 8);
}

/* The light of the heart on its way up, in the hue of the layer it burns. */
static void draw_beam(int t){
  int layer = num_clamp((t - FIRST_LAYER) / LAYER_LATER + (t >= FIRST_LAYER), 0, LAYERS - 1);
  int top = t < FIRST_LAYER ? at_y - (at_y - (last.top << 8)) / (FIRST_LAYER - RISES) * (t - RISES) : last.top - layer * TILE << 8;
  int hue = t >= BREAKS ? HUE_MAGNESIUM : layer_hue[layer];
  int thick = t > BREAKS ? num_max(1500 - (t - BREAKS) * 40, 0) : 1100 + (num_sin(t * 60) >> 4);
  if (thick < 200) return;
  /* Only what is on the screen: a long limb is many balls. */
  int from = num_min(at_y, scene->view.y + SCREEN_H + 10 << 8);
  top = num_max(top, scene->view.y - 10 << 8);
  if (from <= top) return;
  skin_open();
  skin_limb(at_x + (last.middle << 8) >> 1, from, thick, last.middle << 8, top, thick, SKIN_FIRE(hue, 4));
  skin_layer = 2;
  skin_limb(at_x + (last.middle << 8) >> 1, from, thick * 5 / 8, last.middle << 8, top, thick * 5 / 8, SKIN_FIRE(hue, 7));
  skin_close(0);
  fire_lamp(last.middle << 8, top, 40, hue, 2000);
  fire_lamp(last.middle << 8, (from + top) / 2, 30, hue, 900);
}

/* The mask on the black glass, where it fell. */
static void draw_mask(void){
  if (!mask_y) return;
  skin_open();
  skin_part(part_mask, mask_x, mask_y, mask_turn & (TURN - 1), 0, 226, 226);
  skin_close(0);
}

void dawn_draw(void){
  int t = last.time;
  if (last.stage == LAST_DAY){
    draw_daylight(256, last.floor);
    draw_mask();
    return;
  }
  if (t < BREAKS + 60){
    /* The stone, white by now, with its colours around it; then it is light. */
    int size = 226 + t / 3;
    int gone = num_max(t - BREAKS, 0) * 4;
    if (gone < 226){
      int close = num_max(52 - t, 8);
      skin_open();
      if (!mask_y) skin_part(part_mask, at_x, at_y - (62 << 8), 0, 0, 226, 226);
      skin_layer = 2;
      skin_part(part_stone, at_x, at_y, t * 2 & (TURN - 1), 0, num_max(size - gone, 16), num_max(size - gone, 16));
      skin_layer = 3;
      skin_ball(at_x, at_y, num_max(2600 + t * 34 - gone * 26, 256), SKIN_FIRE(HUE_SODIUM, 6));
      skin_layer = 4;
      skin_ball(at_x, at_y, num_max(1600 + t * 30 - gone * 18, 256), SKIN_FIRE(HUE_MAGNESIUM, 7));
      if (t < RISES + 20) for (int i = 0; i < HUES; i++){
        int a = i * TURN / HUES + t * (8 + t / 2);
        skin_ball(at_x + (num_cos(a) >> 4) * close, at_y + (num_sin(a) >> 4) * close, 900, SKIN_FIRE(i, 6));
      }
      skin_close(0);
      fire_lamp(at_x, at_y, 46, HUE_SODIUM, 1900);
    }
  }
  if (t < HAS_SHAPE) drops_draw(0);
  if (t > RISES && t < BREAKS + 40) draw_beam(t);
  if (t > BREAKS) draw_daylight(num_min((t - BREAKS) * 3, 256), num_min(SHAFT_TOP + (t - BREAKS) * 7, last.floor));
  draw_mask();
  if (t >= HAS_SHAPE - 14 && t < GOES_HOME + 60) hero_draw(&own);
  if (own.flame) fire_lamp(own.x, own.y - 1000, 26, own_hue, own.flame * 4);
  if (t >= SUN_COMES && t < SUN_COMES + 110){
    /* The first of the sun: a point at the edge of the disc that outshines all. */
    int k = t - SUN_COMES;
    int far = SUN_R - k / 6;
    int x = scene->view.x + SUN_X - scene->view.far_x + far * 4 / 5;
    int y = scene->view.y + SUN_Y - scene->view.far_y + far * 3 / 5;
    int long_ = k < 40 ? k + 1 : num_max(40 - (k - 40) / 2, 4);
    if (world_wall[(y << WORLD_SHIFT) + x]) return;
    for (int i = -long_; i <= long_; i++){
      unsigned tone = shade_dimmed(fire_tone(HUE_SODIUM, 7), num_abs(i) * 50 / long_);
      dark_dot(x + i, y, tone);
      dark_dot(x, y + i, tone);
      if (num_abs(i) * 2 < long_){
        dark_dot(x + i, y + i, tone);
        dark_dot(x + i, y - i, tone);
      }
    }
    fire_lamp(x << 8, y << 8, 40, HUE_SODIUM, 1500);
  }
}

/* It has been day here since the last visit. */
void dawn_stays(void){
  for (int i = 0; i < LAYERS; i++) turn_layer(i, 0);
  mask_x = last.middle + MASK_ASIDE << 8;
  mask_y = last.floor - 24 << 8;
  mask_turn = 250;
  last.time = SONG_WAITS;
  rows_done = 0;                     /* the whole picture at once, with the sun where it belongs */
}
