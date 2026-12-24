/* The crucible; see crucible.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "land.h"
#include "skin.h"
#include "scene.h"
#include "crew.h"
#include "fire.h"
#include "spark.h"
#include "beast.h"
#include "flame.h"
#include "input.h"
#include "hud.h"
#include "sound.h"
#include "words.h"
#include "save.h"
#include "deep.h"
#include "game.h"
#include "crucible.h"

int crucible_on;
int crucible_hall = 5;

/* ---- The samples on the bench ---- */

/* Something the bench offers: a material, or fire for FLAME. */
struct Sample {
  char* name;
  char* text;
  int mat;
  int bright;                        /* its strongest channel on the bench, as a field of a tone (look.h) */
};
#define SAMPLES 24
#define SAMPLES_ROW 12
static struct Sample samples[SAMPLES] = {
  {"Fire", "1 to 8: its salt", FLAME, 768},
  {"Water", "Puts out most fires.", WATER, 600},
  {"Oil", "Swims, and burns.", OIL, 500},
  {"Tar", "Slow. Burns long.", TAR, 400},
  {"Lava", "Lights whatever it meets.", LAVA, 760},
  {"Acid", "Eats all but glass.", ACID, 640},
  {"Moonwater", "Water with a light of its own.", GLOW, 660},
  {"The Damp", "It fears fire.", GLOOM, 420},
  {"Sand", "Runs, and lies.", SAND, 660},
  {"Snow", "Until it is warm.", SNOW, 720},
  {"Black powder", "Stand back.", POWDER, 520},
  {"Coal dust", "Flares up.", COALDUST, 460},
  {"Sodium", "Keep it dry.", SODIUM, 700},
  {"Spores", "They float.", SPORE, 680},
  {"Firedamp", "Rises. No flames!", FIREDAMP, 560},
  {"Blackdamp", "Sinks. Smothers.", BLACKDAMP, 480},
  {"Rock", "Stays.", ROCK, 560},
  {"Wood", "Burns well.", WOOD, 580},
  {"Coal", "Burns for ages.", COAL, 470},
  {"Metal", "Try 2 and 6 on it.", METAL, 600},
  {"Glass", "Acid leaves it be.", GLASS, 680},
  {"Ice", "Melts away.", ICE, 690},
  {"Tallow", "Melts, then burns.", TALLOW, 690},
  {"Fuse", "Draw a thin line.", FUSE, 560}
};
static int picked = 1;               /* the sample in use */
static int brush = 5;                /* its radius */
#define BRUSH_MOST 16

/* The bench in the picture (frame-bench of data/ui), and the recess of a sample
 * on it. */
#define BENCH_Y 196
#define RECESS_X(i) (8 + (i) % SAMPLES_ROW * 19)
#define RECESS_Y(i) (4 + (i) / SAMPLES_ROW * 17)
#define SWATCH_W 15                  /* what is seen of a sample, a cell inside the recess */
#define SWATCH_H 13

/* The swatches, painted anew for every look from its own colours. */
#define BENCH_W 236
#define BENCH_H 36
struct Bench {
  struct Plate plate;
  unsigned tones[256];
  unsigned char pixels[8496];        /* BENCH_W x BENCH_H */
};
static struct Bench* bench;
static int inks;                     /* tones in use */
static unsigned char ink_of[COLOURS];   /* for the sample being painted, by a cell's colour: its number among them, or 0 */

/* The three fields of a tone, and the strongest of them. Of what can be seen
 * through, they are what it does to the colour behind: here that is grey. */
static int field[3];
static int read_tone(int col){
  unsigned t = game_look->tone[col];
  int see = !(t & TONE_OPAQUE);
  int most = 0;
  for (int i = 0; i < 3; i++){
    int f = t >> (20 - i * 10) & 1023;
    if (see) f = 300 + (f > 511 ? f - 1024 : f) * 2;
    field[i] = f;
    most = num_max(most, f);
  }
  return most;
}

/* A cell's colour in so much light: one of the plate's tones, which are few, so
 * those that are nearly the same are taken for one. */
static int swatch_ink(int cell, int light){
  int col = CELL_COL(cell);
  if (ink_of[col]) return ink_of[col];
  read_tone(col);
  unsigned tone = 0;
  for (int i = 0; i < 3; i++) tone = tone << 10 | (num_clamp(field[i] + light, 0, 1000) & -24);
  int n = 1;
  while (n <= inks && bench->tones[n] != tone) n++;
  if (n > 255) return 255;
  if (n > inks) inks = n;
  bench->tones[n] = tone;
  ink_of[col] = n;
  return n;
}

/* A cell of a sample at a place of its swatch. Fire has the shape of one. */
static int swatch_cell(int mat, int x, int y){
  if (mat == FLAME){
    int from_top = y - 1;
    int wide = from_top < 6 ? from_top * 3 / 4 : SWATCH_H + 1 - y;
    int d = num_abs(x - SWATCH_W / 2 - (y < 5));
    return d > wide || y < 1 ? 0 : CELL(FLAME, FLAME_COL(saved.hue, num_clamp((wide - d) * 2 + y / 3, 1, 7)));
  }
  return land_cell(mat, x + mat * 37, y + mat * 23);
}

/* Paint the swatch of a sample into its recess. */
static void paint_sample(int i){
  unsigned char* out = bench->pixels + (RECESS_Y(i) + 1) * BENCH_W + RECESS_X(i) + 1;
  /* However dark a material is in this stratum, on the bench it can be told from
   * the others. */
  int most = 0;
  int n = 0;
  for (int k = 0; k < 40; k++){
    int c = swatch_cell(samples[i].mat, k * 7 % SWATCH_W, 1 + k % (SWATCH_H - 1));
    if (!c) continue;
    most += read_tone(CELL_COL(c));
    n++;
  }
  int light = samples[i].bright - most / num_max(n, 1);
  for (int k = 0; k < 1024; k++) ink_of[k] = 0;
  for (int y = 0; y < SWATCH_H; y++){
    for (int x = 0; x < SWATCH_W; x++){
      int c = swatch_cell(samples[i].mat, x, y);
      out[y * BENCH_W + x] = c ? swatch_ink(c, light) : 0;
    }
  }
}

static int painted_hue = -1;         /* of the flame on the bench */

/* Paint all swatches. The flame among them has the colour of the salt that is chosen. */
static void paint_bench(void){
  inks = 0;
  for (int i = 0; i < SAMPLES; i++) paint_sample(i);
  painted_hue = saved.hue;
}

/* ---- The vessel ---- */

#define ROUND_FLOOR 26               /* radius of its corners at the bottom, */
#define ROUND_LID 14                 /* and at the top */

/* Is a place in a corner of the vessel cut off by a round of radius r, whose middle
 * is dx, dy away? */
static int beyond(int dx, int dy, int r){
  return dx > 0 && dy > 0 && dx * dx + dy * dy > r * r;
}

int crucible_inside(int x, int y){
  if (x < IN_X || x >= IN_RIGHT || y < IN_Y || y >= IN_FLOOR) return 0;
  int from_side = num_min(x - IN_X, IN_RIGHT - 1 - x);
  if (beyond(ROUND_FLOOR - from_side, y - (IN_FLOOR - ROUND_FLOOR), ROUND_FLOOR)) return 0;
  if (beyond(ROUND_LID - from_side, IN_Y + ROUND_LID - y, ROUND_LID)) return 0;
  /* Three hoops of iron hold it together. */
  int hoop = (y - 22) % 54;
  return from_side >= 3 || hoop < 0 || hoop > 8;
}

/* The brightest and the darkest colour of the iron in this look. */
static void find_iron(int* bright, int* dark){
  struct Texture* t = LOOK_TEXTURE(game_look, game_look->texture[TEX_METAL] ? TEX_METAL : TEX_ROCK);
  int most = -1;
  int least = 4096;
  for (int i = 0; i < 256; i++){
    unsigned tone = game_look->tone[t->colour[i]];
    int sum = (tone >> 20 & 1023) + (tone >> 10 & 1023) + (tone & 1023);
    if (sum > most){
      most = sum;
      *bright = t->colour[i];
    }
    if (sum < least){
      least = sum;
      *dark = t->colour[i];
    }
  }
}

/* It cannot be harmed, whatever is done in it: iron to look at, but BEDROCK. */
void crucible_build(void){
  int bright = 0;
  int dark = 0;
  find_iron(&bright, &dark);
  for (int y = 0; y < SCREEN_H; y++){
    for (int x = 0; x < SCREEN_W; x++){
      if (crucible_inside(x, y)) continue;
      int col = CELL_COL(land_cell(METAL, VESSEL_X + x, VESSEL_Y + y));
      /* The inner edge catches the light, and a groove runs behind it. */
      if (crucible_inside(x, y - 1) || crucible_inside(x - 1, y) || crucible_inside(x + 1, y)) col = bright;
      else if (crucible_inside(x, y + 1) || crucible_inside(x - 3, y) || crucible_inside(x + 3, y) || crucible_inside(x, y - 3)) col = dark;
      world_put(VESSEL_X + x, VESSEL_Y + y, CELL(BEDROCK, col));
    }
  }
}

/* ---- Taps: they never stop ---- */

#define TAPS 10
/* A place where something comes out of nowhere, or goes there. */
struct Tap {
  int on;
  int x;                             /* cells of the world: its mouth */
  int y;
  int mat;                           /* AIR takes away whatever comes near */
  int hue;
};
static struct Tap taps[TAPS];

void crucible_tap(int x, int y, int mat, int hue){
  for (int i = 0; i < TAPS; i++){
    struct Tap* t = &taps[i];
    if (t->on) continue;
    t->on = 1;
    t->x = VESSEL_X + x;
    t->y = VESSEL_Y + y;
    t->mat = mat;
    t->hue = hue;
    return;
  }
}

/* A tap runs, a drain swallows; once a tick. */
static void tap_tick(struct Tap* t){
  if (t->mat == AIR) scene_edit(EDIT_LAY, t->x, t->y, 5, AIR, 200);
  else if (t->mat == FLAME) scene_edit(EDIT_FIRE, t->x, t->y + 1, 2, t->hue, 110);
  else scene_edit(EDIT_LAY, t->x, t->y + 1, t->mat == LAVA ? 2 : 1, t->mat, t->mat >= LOOSE_END ? 0 : 130);
}

/* The mouth of a tap, or the grating of a drain. */
static void tap_draw(struct Tap* t){
  int x = t->x << 8;
  int y = t->y << 8;
  skin_open();
  if (t->mat == AIR){
    /* The grating of a drain. */
    for (int i = -4; i <= 4; i += 2) skin_limb(x + i * 256, y - 5 * 256, 160, x + i * 256, y + 5 * 256, 160, SKIN_IRON);
    skin_limb(x - 5 * 256, y - 5 * 256, 220, x + 5 * 256, y - 5 * 256, 220, SKIN_IRON);
    skin_limb(x - 5 * 256, y + 5 * 256, 220, x + 5 * 256, y + 5 * 256, 220, SKIN_IRON);
  } else {
    skin_limb(x, y - 2 * 256, 460, x, y - 6 * 256, 520, SKIN_BRASS);
    skin_limb(x - 5 * 256, y - 6 * 256, 380, x + 3 * 256, y - 6 * 256, 460, SKIN_BRASS);
    skin_limb(x - 256, y - 10 * 256, 220, x + 4 * 256, y - 10 * 256, 220, SKIN_BRASS);
    skin_limb(x + 256, y - 6 * 256, 200, x + 256, y - 10 * 256, 200, SKIN_BRASS);
    if (t->mat == FLAME) skin_ball(x + 256, y - 10 * 256, 420, SKIN_FIRE(t->hue, 4));
  }
  skin_close(0);
}

/* ---- Beginning ---- */

static int halls;                    /* a bit for each that can be chosen */
static int stands_in;                /* the one that is there */
static int set;                      /* the arrangement that was put in last */
static int pace;                     /* 0 as it is, 1 slow, 2 time stands still */
static int pace_count;
static int hand_x;                   /* where the mouse was in the last picture, cells of the picture, while a button is held */
static int hand_y;
static int hand_was;                 /* 1 it poured, 2 it cleared */

void crucible_begin(void){
  crucible_on = 1;
  halls = 1 << 1 | 1 << 5;
  for (int i = 1; i <= STRATUM_LAST; i++) if (saved.lamps[i] & LIT_SEEN) halls |= 1 << i;
  save_visit(1);
  save_equip(STRATUM_LAST);
  saved.salts = 255;
  saved.forms = 63;
  saved.gifts = 15;
  saved.tallies = 0;
  saved.worn = 0;
  saved.heat = 4;
}

void crucible_other_hall(int step){
  do crucible_hall = (crucible_hall + step + 8) % 8;
  while (!(halls >> crucible_hall & 1));
}

int crucible_moved(void){ return crucible_on && crucible_hall != stands_in; }

void crucible_map(void){
  char* name = "crucible";
  int i;
  for (i = 0; name[i]; i++) land->name[i] = name[i];
  land->name[i] = 0;
  land->width = 26;
  land->height = 20;
  for (i = 0; i < MAP_W * MAP_H; i++) land->grid[i] = (i & (MAP_W - 1)) < 26 && i < 20 * MAP_W ? ' ' : 'H';
  land->things = 1;
  struct Thing* t = &land->thing[0];
  char* kind = "start";
  for (i = 0; i < 16; i++) t->kind[i] = 0;
  for (i = 0; kind[i]; i++) t->kind[i] = kind[i];
  t->word[0] = 0;
  t->x = VESSEL_X + 60;
  t->y = VESSEL_Y + IN_FLOOR - 10;
  t->value = 0;
  t->more = 0;
}

static unsigned char needed[COLOURS];   /* colours that something else is painted with */
static int free_col;                 /* where to look for one that is not */
static int levels;                   /* shades a repainted texture gets */

/* The next colour of the palette that the vessel does not need. */
static int next_free(void){
  while (free_col < COLOURS - 1 && needed[free_col]) free_col++;
  return free_col++;
}

/* Paint a texture in shades of a colour of its own. How bright a place is stays as
 * it was, and roughly how it leans, for which every shade comes in four kinds. */
static void repaint(int texture, int red, int green, int blue, int spread){
  short slot[32];
  int least = 4096;
  int most = 0;
  if (!game_look->texture[texture]) return;
  struct Texture* t = LOOK_TEXTURE(game_look, texture);
  for (int i = 0; i < 32; i++) slot[i] = -1;
  for (int pass = 0; pass < 2; pass++){
    for (int i = 0; i < 256; i++){
      int col = t->colour[i];
      unsigned tone = game_look->tone[col];
      int light = (tone >> 20 & 1023) + (tone >> 10 & 1023) + (tone & 1023);
      if (!pass){
        least = num_min(least, light);
        most = num_max(most, light);
        continue;
      }
      int level = (light - least) * levels / (most - least + 1);
      int kind = level * 4 + (game_look->lean_x[col] < 0) * 2 + (game_look->lean_y[col] < 0);
      if (slot[kind] < 0){
        int to = next_free();
        int v = (level * 2 + 1 - levels) * spread / levels;
        slot[kind] = to;
        game_look->tone[to] = TONE(red + v, green + v, blue + v) | TONE_OPAQUE;
        game_look->lean_x[to] = game_look->lean_x[col];
        game_look->lean_y[to] = game_look->lean_y[col];
        game_look->gives[to] = game_look->gives[col];
      }
      t->colour[i] = slot[kind];
    }
  }
}

/* The eight shades of a liquid, the last one for its surface. */
static void colour_liquid(int mat, int red, int green, int blue){
  for (int i = 0; i < 16; i++){
    int shade = i & 7;
    int more = shade == 7 ? 70 : shade * 5;
    game_look->tone[COL_LIQUID + ((mat - WATER) << 4) + i] =
      TONE(num_min(red + more, 384), num_min(green + more, 384), num_min(blue + more, 384)) | TONE_OPAQUE;
  }
}

/* ---- The hall behind it ---- */

/* By stratum: steps by which it is darker than there, as long as there is no more light in the vessel than HALL_LIGHT
 * (light_mixed). The Foundry's is dark enough where it belongs. */
static short hall_dark[STRATA] = {0, 40, 40, 40, 40, 14, 40, 40};
#define HALL_LIGHT 77
#define HALL_NIGHT 14                /* so many more when the vessel stands in the dark */
#define HALL_LIT -16                 /* steps in the brightest flash */
#define HALL_FADES 2                 /* steps in a picture by which it gets dark again */
static unsigned hall_tone[256];      /* its colours as its stratum dresses them */
static int hall_off[3];              /* how much darker they are now: red, green, blue */

/* The lowest field of a tone, darker by so many steps. */
static int less(unsigned field, int off){ return num_clamp((int)(field & 1023) - off * 4, 0, 1023); }

/* Give the far view its colours anew, each channel as much darker as hall_off says. */
static void paint_hall(void){
  for (int i = 0; i < 256; i++){
    unsigned t = hall_tone[i];
    game_look->vista_tone[i] = (t & 0xC0000000) | TONE(less(t >> 20, hall_off[0]), less(t >> 10, hall_off[1]), less(t, hall_off[2]));
  }
}

/* One has to know a thing in the vessel when one sees it: before a far view that is a good deal darker than in its
 * stratum. That has dressed it by now. */
static void dim_hall(void){
  for (int i = 0; i < 256; i++) hall_tone[i] = game_look->vista_tone[i];
  for (int c = 0; c < 3; c++) hall_off[c] = hall_dark[crucible_hall];
  paint_hall();
}

static int bright = 1;               /* 0 dark, 1 so that one can see, 2 like day */

/* Whatever shines in the vessel shines on the hall as well: a blast shows all of it for a moment, a fire flickers there. */
static void light_hall(void){
  int mixed[3];
  int changed = 0;
  int most = hall_dark[crucible_hall];
  light_mixed(mixed);
  for (int c = 0; c < 3; c++){
    int off = num_clamp(most + (HALL_LIGHT - mixed[c]) * 3 / 2, HALL_LIT, bright ? most : most + HALL_NIGHT);
    if (off > hall_off[c]) off = num_min(off, hall_off[c] + HALL_FADES);
    changed |= off != hall_off[c];
    hall_off[c] = off;
  }
  if (changed) paint_hall();
}

/* In a stratum everything has its colours. Here one has to know a thing when one
 * sees it. */
void crucible_dress(void){
  /* There is no wall here, so its colours can be used for other things. */
  int unused = 0;
  for (int i = 0; i < COLOURS; i++) needed[i] = i < COL_OWN;
  for (int k = 0; k < TEX_WALL; k++){
    if (k == TEX_WOOD || k == TEX_GROWTH || k == TEX_CLEAR || !game_look->texture[k]) continue;
    struct Texture* t = LOOK_TEXTURE(game_look, k);
    for (int i = 0; i < 256; i++) needed[t->colour[i]] = 1;
  }
  for (int i = 0; i < COLOURS; i++) unused += !needed[i];
  free_col = COL_OWN;
  levels = num_min(unused / 12, 8);
  repaint(TEX_WOOD, 262, 194, 124, 74);
  repaint(TEX_GROWTH, 150, 264, 104, 80);
  repaint(TEX_CLEAR, 236, 296, 336, 54);
  colour_liquid(WATER, 90, 216, 316);
  colour_liquid(ACID, 220, 330, 60);
  colour_liquid(GLOW, 120, 320, 330);
}

/* Light in the vessel for F: hardly any, some, or plenty. */
static void set_light(void){
  static short lights[3] = {40, 330, 700};
  for (int i = 0; i < 3; i++) game_look->ambient[i] = lights[bright] + (bright && i == 2) * 24;
}

/* ---- What was kept ---- */

#define LEFT_NAME "/firedamp/vessel"
#define KEPT_MAGIC 0x56455332        /* "VES2" */
#define SET_KEPT -1                  /* among the arrangements: what is in `kept`, */
#define SET_FIRST 2                  /* and what stands ready for somebody who has never been here: a fire mountain */
#define KEPT_CELLS 53400             /* IN_RIGHT - IN_X times IN_FLOOR - IN_Y */
/* A vessel as it lies on the disk. */
struct Kept {
  int magic;
  int sum;                           /* of all cells: half of one is worse than none */
  int hall;                          /* its look, to which the cells' colours belong */
  struct Tap taps[TAPS];
  unsigned short cells[KEPT_CELLS];  /* by rows */
};
static struct Kept* kept;
int crucible_shelf;
static int in_hand = -1;             /* whose vessel `kept` holds: a shelf's, or -1 */
static int on_shelf;                 /* and was there one? */
static int carried;                  /* `kept` holds what was in the vessel before it was set up anew */

static char* shelf_name[3] = {"/firedamp/vessel1", "/firedamp/vessel2", "/firedamp/vessel3"};

/* The sum of all cells in `kept`. */
static int kept_sum(void){
  int sum = KEPT_MAGIC;
  for (int i = 0; i < KEPT_CELLS; i++) sum = sum * 5 + kept->cells[i];
  return sum;
}

/* Fetch a vessel from the disk. Is it there, and whole? */
static int read_kept(char* name){
  if (plat_read_file(name, kept, sizeof(struct Kept)) != (int)sizeof(struct Kept)) return 0;
  return kept->magic == KEPT_MAGIC && kept->sum == kept_sum();
}

/* Looks on the disk only when the shelf is another one than before. */
int crucible_kept(void){
  if (in_hand != crucible_shelf){
    in_hand = crucible_shelf;
    on_shelf = read_kept(shelf_name[crucible_shelf]);
  }
  return on_shelf;
}

/* Copy what is in the vessel to `kept`. */
static void pack(void){
  unsigned short* out = kept->cells;
  crew_rest();
  kept->magic = KEPT_MAGIC;
  kept->hall = stands_in;
  for (int i = 0; i < TAPS; i++){
    kept->taps[i].on = taps[i].on;
    kept->taps[i].x = taps[i].x;
    kept->taps[i].y = taps[i].y;
    kept->taps[i].mat = taps[i].mat;
    kept->taps[i].hue = taps[i].hue;
  }
  for (int y = IN_Y; y < IN_FLOOR; y++)
    for (int x = IN_X; x < IN_RIGHT; x++) *out++ = world_at(VESSEL_X + x, VESSEL_Y + y);
  kept->sum = kept_sum();
}

void crucible_keep(void){
  pack();
  in_hand = crucible_shelf;
  on_shelf = 1;
  game_note(plat_write_file(shelf_name[crucible_shelf], kept, sizeof(struct Kept)) ? "There is no room for it on the disk." : "It will be here when you come back.");
}

/* The crucible is about to be built anew: what is in the vessel is put aside, and comes back into it then. */
void crucible_carry(void){
  pack();
  in_hand = -1;
  carried = 1;
}

void crucible_end(void){
  if (crucible_on){
    pack();
    in_hand = -1;
    plat_write_file(LEFT_NAME, kept, sizeof(struct Kept));
  }
  crucible_on = 0;
}

/* Put it into the vessel, which is empty. In another look, what has a texture is
 * painted with the one it has there. */
static void put_kept(void){
  unsigned short* in = kept->cells;
  for (int y = IN_Y; y < IN_FLOOR; y++){
    for (int x = IN_X; x < IN_RIGHT; x++){
      int c = *in++;
      if (!c || !crucible_inside(x, y)) continue;
      if (kept->hall != stands_in && CELL_COL(c) >= COL_OWN) c = land_cell(CELL_MAT(c), VESSEL_X + x, VESSEL_Y + y);
      world_put(VESSEL_X + x, VESSEL_Y + y, c);
    }
  }
  for (int i = 0; i < TAPS; i++) if (kept->taps[i].on) crucible_tap(kept->taps[i].x - VESSEL_X, kept->taps[i].y - VESSEL_Y, kept->taps[i].mat, kept->taps[i].hue);
}

/* The first place from the left that is open to above, firm, and not on fire. */
void crucible_seat(int* x, int* y){
  *y = VESSEL_Y + IN_Y + 30;
  for (int at = 60; at < IN_RIGHT - 20; at += 10){
    int row = IN_Y + 2;
    int mat = 0;
    *x = VESSEL_X + at;
    while (row <= IN_FLOOR && (mat = CELL_MAT(world_at(*x, VESSEL_Y + row))) < GAS_END && mat != FLAME) row++;
    if (row < IN_Y + 24 || !IS_FIRM(mat) || mat == BURNING || mat == COKE || mat == HOTMETAL) continue;
    *y = VESSEL_Y + row;
    return;
  }
  *x = VESSEL_X + SCREEN_W / 2;
}

static int looks_on;                 /* something prepared is in it, and he has not touched it yet: what that does of itself is
                                      * nobody's discovery */

/* Take out what is in the vessel and put in something else. */
static void fill(int n){
  set = num_max(n, 0);
  looks_on = n > 0;
  crew_rest();
  for (int i = 0; i < TAPS; i++) taps[i].on = 0;
  for (int y = IN_Y; y < IN_FLOOR; y++)
    for (int x = IN_X; x < IN_RIGHT; x++)
      if (crucible_inside(x, y)) world_put(VESSEL_X + x, VESSEL_Y + y, 0);
  char* name = NULL;
  if (n == SET_KEPT) put_kept();
  else name = set_build(n);
  if (n == SETS - 1){
    /* It is meant for the night. */
    bright = 0;
    set_light();
  }
  world_sum(VESSEL_X, VESSEL_Y, VESSEL_X + SCREEN_W, VESSEL_Y + SCREEN_H);
  beast_clear();
  spark_clear();
  scene->forget = 1;
  if (n){
    /* Where he was there may be lava now. */
    int x;
    int y;
    crucible_seat(&x, &y);
    game_stand(x, y);
  }
  if (name) game_note(name);
}

/* The arrangement that only a full notebook opens. */
void crucible_last_page(void){ fill(SETS - 1); }

void crucible_fetch(void){ if (crucible_kept()) fill(SET_KEPT); }

/* The arrangements that can be chosen: the last one has to be earned. */
static int sets(void){ return crucible_notes() == NOTES ? SETS : SETS - 1; }

static void count_anew(void);
static void find_lines(void);
static int blasts_then[4];           /* sim_news->blast_count a second ago, and two, three, four */
static int earned;                   /* the last riddle has just been solved: N turns the last page */
static int spits_then;               /* play.spits in the last tick */
static int never_here;               /* no vessel has ever been left behind */
#define KEYS_AFTER 260               /* ticks after which such a guest is told with which keys to change what is in it */

void crucible_enter(void){
  play.arena[0] = VESSEL_X;
  play.arena[1] = VESSEL_Y;
  play.arena[2] = VESSEL_X + SCREEN_W;
  play.arena[3] = VESSEL_Y + SCREEN_H;
  stands_in = crucible_hall;
  set_light();
  dim_hall();
  paint_bench();
  sim_news->seen = 0;
  for (int i = 0; i < 4; i++) blasts_then[i] = sim_news->blast_count;
  hand_was = 0;
  pace = 0;
  count_anew();
  find_lines();
  never_here = !carried && !read_kept(LEFT_NAME);
  fill(never_here ? SET_FIRST : SET_KEPT);
  if (!carried) game_note("Nothing in here can hurt Wick. He may run, leap and spit in it as well.");
  carried = 0;
  in_hand = -1;
}

/* ---- Hands ---- */

/* The brush at a place of the picture: hold 1 pours what is picked, 2 takes away. */
static void pour(int x, int y, int hold){
  int mat = samples[picked].mat;
  x += VESSEL_X;
  y += VESSEL_Y;
  if (hold == 2) scene_edit(EDIT_LAY, x, y, brush, AIR, 256);
  else if (mat == FLAME) scene_edit(EDIT_FIRE, x, y, brush, saved.hue, 60);
  else scene_edit(EDIT_LAY, x, y, brush, mat, mat >= LOOSE_END ? 256 : 70);
}

/* The sample under a place of the picture, or -1. */
static int sample_at(int x, int y){
  for (int i = 0; i < SAMPLES; i++)
    if (x >= RECESS_X(i) && x < RECESS_X(i) + 17 && y - BENCH_Y >= RECESS_Y(i) && y - BENCH_Y < RECESS_Y(i) + 15) return i;
  return -1;
}

/* Choose a sample. -1 is none, and changes nothing. */
static void pick(int i){
  if (i < 0 || i == picked) return;
  picked = i;
  sound_play(SFX_MENU_MOVE, 130, 256);
}

void crucible_hands(void){
  int x = input_x / 2;
  int y = input_y / 2;
  int hold = input_held[KEY_CLICK_LEFT] ? 1 : input_held[KEY_CLICK_RIGHT] ? 2 : 0;
  if (input_wheel){
    brush = num_clamp(brush - input_wheel, 1, BRUSH_MOST);
    input_wheel = 0;
  }
  if (y >= BENCH_Y){
    if (hold && !hand_was) pick(sample_at(x, y));
    /* Whoever began in the vessel may slip over its edge. */
    if (hand_was < 1) hold = 0;
  }
  if (!hold){
    hand_was = input_held[KEY_CLICK_LEFT] | input_held[KEY_CLICK_RIGHT] ? -1 : 0;
    return;
  }
  if (hand_was == -1) return;
  int from_x = hand_was == hold ? hand_x : x;
  int from_y = hand_was == hold ? hand_y : y;
  int far = num_max(num_abs(x - from_x), num_abs(y - from_y));
  int n = num_clamp(far / num_max(brush, 2) + 1, 1, 12);
  for (int i = 1; i <= n; i++) pour(from_x + (x - from_x) * i / n, from_y + (y - from_y) * i / n, hold);
  hand_x = x;
  hand_y = y;
  hand_was = hold;
}

/* Put a tap where the mouse is, or take away the one that is there. A drain counts as one. */
static void place_tap(int mat){
  int x = input_x / 2;
  int y = input_y / 2;
  for (int i = 0; i < TAPS; i++){
    struct Tap* t = &taps[i];
    if (!t->on || num_abs(t->x - VESSEL_X - x) > 7 || num_abs(t->y - 4 - VESSEL_Y - y) > 9) continue;
    t->on = 0;
    sound_play(SFX_LEVER, 200, 256);
    return;
  }
  int there = 0;
  for (int i = 0; i < TAPS; i++) there += taps[i].on;
  if (!crucible_inside(x, y) || mat >= LOOSE_END || there == TAPS){
    sound_play(SFX_NO, 180, 256);
    if (!crucible_inside(x, y)) game_note("No tap holds there. It wants to be inside the vessel.");
    else if (mat >= LOOSE_END) game_note("It does not run: no tap can give it.");
    else if (there == TAPS) game_note("There are only ten taps. T at one of them takes it away.");
    return;
  }
  crucible_tap(x, y, mat, saved.hue);
  sound_play(SFX_VALVE, 200, 256);
  game_note(word_with("Tap # of 10", there + 1));
}

int crucible_key(int key){
  if (key == KEY_CLICK_LEFT || key == KEY_CLICK_RIGHT) return 1;
  if (key == 'i') pick((picked + 1) % SAMPLES);
  else if (key == 'u') pick((picked + SAMPLES - 1) % SAMPLES);
  else if (key == 'n'){
    fill(earned ? SETS - 1 : (set + 1) % sets());
    earned = 0;
  }
  else if (key == 'b') fill(set > 0 ? set - 1 : sets() - 1);
  else if (key == 'r') fill(0);
  else if (key == 't') place_tap(samples[picked].mat);
  else if (key == 'y') place_tap(AIR);
  else if (key == ',' || key == '.') brush = num_clamp(brush + (key == '.' ? 1 : -1), 1, BRUSH_MOST);
  else if (key == 'f'){
    static char* paces[3] = {"Time goes on.", "Time creeps.", "Time stands still."};
    pace = (pace + 1) % 3;
    game_note(paces[pace]);
  } else if (key == 'g'){
    bright = (bright + 1) % 3;
    set_light();
  } else if (key == 'h'){
    char* name = deep_dweller(crucible_hall, num_random(1000));
    int x = input_x / 2;
    int y = input_y / 2;
    if (!name || !crucible_inside(x, y) || !beast_spawn(name, (VESSEL_X + x) << 8, (VESSEL_Y + y) << 8)) sound_play(SFX_NO, 180, 256);
    else sound_play(SFX_CHIRP, 180, 256);
  } else return 0;
  return 1;
}

int crucible_steps(int steps){
  if (pace == 0) return steps;
  if (pace == 2) return 0;
  pace_count += steps;
  steps = pace_count / 5;
  pace_count %= 5;
  return steps;
}

/* ---- The notebook ---- */

#define NOTES_NAME "/firedamp/notes"
char* note_name[NOTES] = {
  "Steam", "Ice", "Cold glass", "Snow", "Thaw", "Obsidian", "Rain", "Firedamp",
  "Black powder", "Sodium", "The yellow blow", "Bad air", "Fire under water", "Green lightning", "White heat", "A casting",
  "Coke", "Tallow", "The Damp burns", "Will-o'-the-wisp", "Brimstone", "Acid", "Ash", "All eight colours",
  "The bar is open", "Flood", "Up to the brim", "Ice age", "A salute", "A menagerie", "The long night", "Forest fire"
};
char* note_riddle[NOTES] = {
  "Boil something.", "The seventh salt burns cold. Try it on water.", "The seventh salt on something very hot.", "The seventh salt on steam.",
  "What the cold has made, the heat unmakes.", "Lava and water do not get along.", "What goes up as steam comes down again.", "The gas this mine is named for, and a spark.",
  "Three things are in it, and it wants a fourth.", "One of the metals here should never get wet.", "The fourth salt does not like water either.", "Flames can drown in air.",
  "The fifth salt does not care what it is in.", "Metal carries one of the salts further than any wire.", "Metal gives in to the hottest salt only.", "What has melted becomes hard again.",
  "Coal takes its time to catch.", "Candles are made of it.", "It drinks light until it chokes on it.", "What acid leaves behind burns too.",
  "The last salt smells, and what it leaves is worse.", "Pour it on nearly anything.", "All that wood leaves behind.", "Have every salt burn at once.",
  "Four drinks in one vessel, a good measure of each.", "Water, water everywhere.", "Leave no room for air.", "Freeze a lake.",
  "Fifty blasts in the time of three breaths.", "Seven beasts in one cage. H calls them.", "Keep something burning for two minutes. With your hands off.", "Set a whole wood on fire."
};
char* note_told[NOTES] = {
  "Fire on water. The water takes it in, and goes up as steam.",
  "Cryolite's cold fire on water: a skin of ice.",
  "Cold fire on lava. It stands still for good, as glass.",
  "Cold fire on steam: it snows.",
  "Something warm came near ice or snow, and it was water again.",
  "Lava and water met. Black glass, and a cloud of steam.",
  "Steam that had cooled down fell as drops.",
  "Firedamp and a flame. All of it at once.",
  "Black powder and a flame. It eats its way through a heap.",
  "Sodium in water. It needs no flame, and it leaps.",
  "Yellow fire on water. It does not go out, it goes off.",
  "A flame in blackdamp: it was put out, whatever its hue.",
  "Violet potassium fire burned on under water.",
  "Copper's green fire ran along metal, into every branch.",
  "White magnesium fire on metal: it glowed, and ran.",
  "Molten metal cooled down, and kept the shape it had run into.",
  "Coal caught fire. It glows for the better part of a minute.",
  "Tallow grew warm, ran like water, and burned like oil.",
  "The Damp drank fire until it went up in smoke.",
  "Miasma, the green air above acid, took fire.",
  "Blue sulphur fire burned, and left miasma behind.",
  "Acid ate something, and itself with it. Glass it leaves alone.",
  "Something burned all the way, and this was left.",
  "All eight salts were alight in one breath.",
  "Four liquids stood in it. The light ones swim on the heavy ones.",
  "Two thirds of all that was in it was water.",
  "There was no air left in it.",
  "A whole lake of ice.",
  "Fifty blasts in three breaths, and the vessel held.",
  "Seven beasts at once, and Wick among them.",
  "Two minutes of fire, and nobody fed it.",
  "A whole wood stood in flames."
};
#define NOTE_HUES 23                 /* those from here on are judged by looking at all that is there */
#define NOTE_BAR 24
#define NOTE_FLOOD 25
#define NOTE_BRIM 26
#define NOTE_ICE_AGE 27
#define NOTE_SALUTE 28
#define NOTE_ZOO 29
#define NOTE_NIGHT 30
#define NOTE_FOREST 31

static int noted;                    /* a bit for each that was found out */
static int notes_read;

/* Fetch the notebook from the disk, once. */
static void read_notes(void){
  int pair[2];
  if (notes_read) return;
  notes_read = 1;
  if (plat_read_file(NOTES_NAME, pair, 8) == 8 && pair[1] == ~pair[0]) noted = pair[0];
}

/* Whether discovery number `note` has been made. */
int crucible_noted(int note){
  read_notes();
  return noted >> note & 1;
}

/* How many have been made. */
int crucible_notes(void){
  read_notes();
  return num_bits(noted);
}

static int to_tell;                  /* a bit for each that is noted, but not told yet: one after the other */
static int tell_rest;                /* ticks until it is the next one's turn */
#define TELL_EACH 150
#define TELLS_KEY 2                  /* so many of them say with which key one can read about it */

/* Tell the next discovery. */
static void tell(void){
  static char text[80];
  if (tell_rest > 0) tell_rest--;
  if (!to_tell || tell_rest) return;
  int which = 0;
  while (!(to_tell >> which & 1)) which++;
  to_tell &= ~(1 << which);
  tell_rest = TELL_EACH;
  sound_sting(STING_FOUND);
  char* lead = "Noted: ";
  int full = crucible_notes() == NOTES && !to_tell;
  char* more = full ? ". The notebook is full. N turns one more page." : crucible_notes() <= TELLS_KEY ? ". M opens the notebook." : ".";
  int n = 0;
  for (int i = 0; lead[i]; i++) text[n++] = lead[i];
  for (int i = 0; note_name[which][i]; i++) text[n++] = note_name[which][i];
  for (int i = 0; more[i] && n < 79; i++) text[n++] = more[i];
  text[n] = 0;
  game_note(text);
  spark_fire(SPARK_GLINT, wick.x, wick.y - 1600, 20, 500, 0, -200, HUE_SODIUM);
}

/* A discovery: write it down at once, unless it was known. */
static void note(int which){
  int pair[2];
  if (looks_on || crucible_noted(which)) return;
  noted |= 1 << which;
  pair[0] = noted;
  pair[1] = ~noted;
  plat_write_file(NOTES_NAME, pair, 8);
  to_tell |= 1 << which;
  earned = crucible_notes() == NOTES;
  if (which == crucible_riddle) crucible_riddle = -1;
}

/* How far each of those from NOTE_HUES on has got, and how that is said below the riddle. */
int crucible_riddle = -1;
static int so_far[9];
static char* so_far_text[9] = {
  "# of 8 burn", "# of 4 stand in it", "#% of it is water", "#% of it is still air", "#% of a lake", "# blasts", "# of 7", "# seconds", "#% of a wood"
};
#define SO_FAR(which, n) so_far[(which) - NOTE_HUES] = (n)

/* Up to where the vessel has to be filled for the flood, and for the brim: rows of the picture. */
static int flood_line;
static int brim_line;
static void find_lines(void){
  int all = 0;
  int below = 0;
  for (int y = IN_Y; y < IN_FLOOR; y++) for (int x = IN_X; x < IN_RIGHT; x++) all += crucible_inside(x, y);
  flood_line = 0;
  brim_line = 0;
  for (int y = IN_FLOOR - 1; y >= IN_Y; y--){
    for (int x = IN_X; x < IN_RIGHT; x++) below += crucible_inside(x, y);
    if (!flood_line && below > all * 2 / 3) flood_line = y;
    if (!brim_line && all - below < all / 40) brim_line = y;
  }
}

/* For those two a line on the glass. */
static void draw_line(void){
  int y = crucible_riddle == NOTE_FLOOD ? flood_line : brim_line;
  if (crucible_riddle != NOTE_FLOOD && crucible_riddle != NOTE_BRIM) return;
  for (int x = IN_X + 3; x < IN_RIGHT; x += 6) scene_speck((VESSEL_X + x) << 8, (VESSEL_Y + y) << 8, 1, skin_mix(220, 190, 110, 1));
}

/* All that is in the vessel is counted, some rows in every tick, into crucible_counts. */
static int hues_burning;             /* bits */
static int count_row;
static int untouched;                /* ticks without a hand in it while something burns */

/* Begin a round of counting. */
static void count_anew(void){
  count_row = 0;
  hues_burning = 0;
  for (int i = 0; i < MATS; i++) crucible_counts[i] = 0;
}

/* Discoveries that show in how much of everything there is, after a whole round of
 * counting. */
static void judge(void){
  int all = 0;
  int liquids = 0;
  for (int i = 0; i < MATS; i++) if (i != BEDROCK) all += crucible_counts[i];
  for (int m = WATER; m < LIQUID_END; m++) liquids += crucible_counts[m] > 1400;
  SO_FAR(NOTE_HUES, num_bits(hues_burning));
  SO_FAR(NOTE_BAR, liquids);
  SO_FAR(NOTE_FLOOD, crucible_counts[WATER] * 100 / all);
  SO_FAR(NOTE_BRIM, crucible_counts[AIR] * 100 / all);
  SO_FAR(NOTE_ICE_AGE, crucible_counts[ICE] / 50);
  SO_FAR(NOTE_FOREST, crucible_counts[BURNING] / 9);
  if (hues_burning == 255) note(NOTE_HUES);
  if (liquids >= 4) note(NOTE_BAR);
  if (crucible_counts[WATER] > all * 2 / 3) note(NOTE_FLOOD);
  if (crucible_counts[AIR] < all / 40) note(NOTE_BRIM);
  if (crucible_counts[ICE] > 5000) note(NOTE_ICE_AGE);
  if (crucible_counts[BURNING] > 900) note(NOTE_FOREST);
}

/* Count three more rows of the vessel. */
static void look_around(void){
  int y = VESSEL_Y + IN_Y + count_row;
  unsigned short* row = world_cells + (y << WORLD_SHIFT) + VESSEL_X;
  for (int k = 0; k < 3; k++, row += WORLD_W){
    for (int x = IN_X; x < IN_RIGHT; x++){
      int c = row[x];
      crucible_counts[CELL_MAT(c)]++;
      if (CELL_MAT(c) == FLAME) hues_burning |= 1 << COL_HUE(CELL_COL(c));
    }
  }
  count_row += 3;
  if (count_row + 3 <= IN_FLOOR - IN_Y) return;
  judge();
  if (crucible_counts[FLAME] + crucible_counts[BURNING] + crucible_counts[COKE] < 20) untouched = 0;
  count_anew();
}

/* Look for discoveries: in the counts, in what matter reports, in the clock. At most
 * one of matter's in half a second. */
static void find_out(void){
  if (hand_was > 0) looks_on = 0;
  if (looks_on) sim_news->seen = 0;
  int seen = sim_news->seen;
  look_around();
  if (hand_was > 0) untouched = 0;
  else if (++untouched > 7200) note(NOTE_NIGHT);
  SO_FAR(NOTE_NIGHT, untouched / 60);
  if (play.time % 45 == 0){
    SO_FAR(NOTE_SALUTE, sim_news->blast_count - blasts_then[3]);
    if (sim_news->blast_count - blasts_then[3] >= 50) note(NOTE_SALUTE);
    for (int i = 3; i > 0; i--) blasts_then[i] = blasts_then[i - 1];
    blasts_then[0] = sim_news->blast_count;
    int beasts_here = 0;
    for (int i = 0; i < BEASTS; i++) beasts_here += beasts[i].kind != NULL;
    SO_FAR(NOTE_ZOO, beasts_here);
    if (beasts_here >= 7) note(NOTE_ZOO);
  }
  if (play.time % 30) return;
  for (int i = 0; i < NOTE_HUES; i++){
    if (!(seen >> i & 1) || crucible_noted(i)) continue;
    note(i);
    return;                          /* one after the other */
  }
}

/* ---- Time and picture ---- */

void crucible_tick(void){
  if (play.flame < game_most() || play.spits != spits_then) looks_on = 0;
  spits_then = play.spits;
  play.flame = game_most();
  play.ember = 0;
  play.safe = num_max(play.safe, 5);
  if (pace != 2) for (int i = 0; i < TAPS; i++) if (taps[i].on) tap_tick(&taps[i]);
  if (play.time > 60) find_out();
  if (never_here && play.time == KEYS_AFTER && set == SET_FIRST) game_note("N puts something else into the vessel. R empties it.");
  tell();
}

/* A ring of light around what the brush covers. */
static void draw_brush(void){
  int x = input_x / 2;
  int y = input_y / 2;
  if (y >= BENCH_Y) return;
  int n = num_clamp(brush * 3, 8, 28);
  for (int i = 0; i < n; i++){
    int a = i * TURN / n + play.time * 2;
    scene_speck(VESSEL_X + x + (num_cos(a) * (brush * 2 + 1) >> 13), VESSEL_Y + y + (num_sin(a) * (brush * 2 + 1) >> 13), 1 + SPARK_ADD, fire_tone(HUE_SODIUM, 3));
  }
  scene_lamp((VESSEL_X + x) << 8, (VESSEL_Y + y) << 8, 34, 520, 480, 420);
}

void crucible_draw(void){
  light_hall();
  for (int i = 0; i < TAPS; i++) if (taps[i].on) tap_draw(&taps[i]);
  draw_line();
  draw_brush();
}

void crucible_status(void){
  int at = sample_at(input_x / 2, input_y / 2);            /* the one that the hand is at is named */
  struct Sample* s = &samples[at < 0 ? picked : at];
  if (saved.hue != painted_hue){
    painted_hue = saved.hue;
    paint_sample(0);
  }
  scene_show(game_plate("frame-bench"), 0, BENCH_Y, 0);
  scene_show(&bench->plate, 0, BENCH_Y, 0);
  struct Plate* mark = game_plate("bench-mark");
  if (mark) scene_show(mark, RECESS_X(picked) - 2, BENCH_Y + RECESS_Y(picked) - 2, 0);
  else hud_text(RECESS_X(picked) / 4 + 1, (BENCH_Y + RECESS_Y(picked)) / 4 + 1, INK_GOLD, "^");
  if (crucible_riddle >= 0) hud_text_center(2, INK_GOLD, note_riddle[crucible_riddle]);
  if (crucible_riddle >= NOTE_HUES) hud_text_center(4, INK_TEXT, word_with(so_far_text[crucible_riddle - NOTE_HUES], so_far[crucible_riddle - NOTE_HUES]));
  hud_text(60, 50, at < 0 || at == picked ? INK_GOLD : INK_FIRE, s->name);
  hud_wrap(60, 52, 18, INK_TEXT, s->text, 1, 999);
  hud_text(60, 56, INK_DIM, s->mat == FLAME ? word_hue[saved.hue] : word_with("brush #", brush));
  hud_icon(HUD_ICONS - 1, hud_find("pointer"), input_x - ICON_W / 2 + 1, input_y - ICON_W / 2 + 1);
}

int crucible_init(void){
  bench = (struct Bench*)plat_shared_pages(sizeof(struct Bench));
  kept = (struct Kept*)plat_shared_pages(sizeof(struct Kept));
  if (!bench || !kept) return -1;
  bench->plate.w = BENCH_W;
  bench->plate.h = BENCH_H;
  bench->plate.tones = sizeof(struct Plate);
  bench->plate.pixels = sizeof(struct Plate) + 1024;
  return 0;
}
