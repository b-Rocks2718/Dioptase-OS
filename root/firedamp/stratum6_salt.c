/* What the Salt Cathedral is built of besides its pictures: crystals, clear
 * panes, bars, ducts with exact edges, other walls, and the mirrored half of the
 * white nave; stratum6.h has the list. Nearly everything here happens while the
 * world is built. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "look.h"
#include "land.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "beast.h"
#include "sound.h"
#include "thing.h"
#include "spit.h"
#include "stratum6.h"

/* Clear crystal: its colour, not its material, says that light goes through. */
#define CLEAR(i) CELL(CRYSTAL, COL_FIREDAMP + ((i) & 1))

/* The kinds of salt, each with the tones of its light side, its front, its dark
 * side and its edges, as logarithms like those of look.h. Which colours of the
 * palette come closest is looked up when a map is built. */
#define KINDS_OF_SALT 5
static short wanted[60] = {
  376, 330, 326,  348, 254, 270,  276, 184, 244,  384, 376, 356,    /* rose */
  356, 322, 372,  310, 262, 330,  196, 146, 212,  384, 376, 368,    /* lilac */
  300, 368, 372,  228, 330, 338,  140, 232, 262,  384, 384, 368,    /* teal */
  384, 372, 360,  352, 330, 346,  284, 250, 300,  384, 384, 376,    /* white */
  384, 350, 262,  352, 292, 210,  276, 204, 180,  384, 376, 330     /* gold */
};
static short colours[20];
static int colours_known;

#define PIECE 9                      /* cells: how long the pieces of coloured glass in a window are */

#define GRILLES 8
/* Bars that stand somewhere, in cells: fire flies through between them. */
struct Grille {
  int x;
  int y;
  int w;
  int h;
};
static struct Grille grilles[GRILLES];
static int grille_count;

#define SPIRES 6
#define SPIRE_ROOT 6                 /* rows of it in the ground */
/* A crystal that stands alone in the Choir's hall. A song wears it down or bursts it, and
 * it is whole again when Wick comes back. */
struct Spire {
  int x;                             /* cells: its middle, */
  int y;                             /* and the first row below it */
  int w;
  int h;
  int kind;
  int hue;                           /* of the note it answers to */
  int sings;                         /* ticks for which it has done so */
  int burst;
  int row;                           /* it is being put there again, up to this one */
};
static struct Spire spires[SPIRES];
static int spire_count;
#define MELTS 14                     /* places around each of them, two rows of seven, */
#define MELT_R 24                    /* where all loose salt goes within so many cells */
static int melts;                    /* places at which it has yet to do so */

/* No bars and no crystals that burst; and the colours are to be looked up again. */
void salt_clear(void){
  colours_known = 0;
  grille_count = 0;
  spire_count = 0;
  melts = 0;
}

int salt_closest(unsigned tone, int lean_x, int lean_y){
  int best = COL_OWN;
  int least = 1 << 28;
  int red = tone >> 20 & 1023;
  int green = tone >> 10 & 1023;
  int blue = tone & 1023;
  for (int c = COL_OWN; c < COLOURS; c++){
    unsigned t = game_look->tone[c];
    int off = (num_abs((int)(t >> 20 & 1023) - red) + num_abs((int)(t >> 10 & 1023) - green) + num_abs((int)(t & 1023) - blue)) * 4;
    if (off >= least || !(t & TONE_OPAQUE) || BLOCK_SHINES(game_look->gives[c])) continue;
    off += (num_abs(game_look->lean_x[c] - lean_x) + num_abs(game_look->lean_y[c] - lean_y)) * 4;
    if (off >= least) continue;
    least = off;
    best = c;
  }
  return best;
}

/* The colours are looked up when they are wanted for the first time on a map. */
int salt_cell(int kind, int part){
  if (!colours_known){
    colours_known = 1;
    for (int i = 0; i < KINDS_OF_SALT * 4; i++){
      short* w = wanted + i * 3;
      colours[i] = salt_closest(TONE(w[0], w[1], w[2]), (i & 3) == SALT_LIGHT ? -4 : (i & 3) == SALT_DARK ? 4 : 0, 0);
    }
  }
  return CELL(CRYSTAL, colours[kind * 4 + part]);
}

/* Inside the world? */
static int inside(int x, int y){
  return x >= WORLD_RIM && x < WORLD_W - WORLD_RIM && y >= WORLD_RIM && y < world->height - WORLD_RIM;
}

void salt_put(int x, int y, int cell){
  if (inside(x, y)) world_cells[(y << WORLD_SHIFT) + x] = cell;
}

void salt_window(int x, int y, int w, int h, int mat){
  static char piece[4] = {SALT_ROSE, SALT_GOLD, SALT_TEAL, SALT_LILAC};
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++){
      int lead = i % PIECE == 0 || i == w - 1 || j == 0 || j == h - 1;
      int cell = lead ? salt_cell(SALT_GOLD, j ? SALT_DARK : SALT_MAIN) : salt_cell(piece[i / PIECE & 3], j > h / 2 ? SALT_MAIN : SALT_LIGHT);
      salt_put(x + i, y + j, CELL(mat, CELL_COL(cell)));
    }
}

/* Whether there is nothing firm in a cell. */
static int is_open(int x, int y){ return !IS_FIRM(CELL_MAT(world_at(x, y))); }

/* ---- Crystals ---- */

/* How the cells of a crystal are put: as matter or as a picture on the wall while
 * the world is built, or as changes to a world in which Wick is about. */
#define PUT_CELLS 0
#define PUT_WALL 1
#define PUT_LATER 2

/* The last of these ask for one box for each run of equal cells in a row. */
static int run_x;
static int run_y;
static int run_w;
static int run_cell;

/* Ask for the box that has come together. */
static void run_ends(void){
  if (run_w) scene_edit(EDIT_BOX, run_x, run_y, run_w, 1, run_cell);
  run_w = 0;
}

/* Add a cell to the run if it goes on with it, or begin another one. */
static void run_put(int x, int y, int cell){
  if (run_w && y == run_y && x == run_x + run_w && cell == run_cell){
    run_w++;
    return;
  }
  run_ends();
  run_x = x;
  run_y = y;
  run_w = 1;
  run_cell = cell;
}

/* Rows row0 to row1 of one crystal, counted from its foot at (x, y); those below 0 are
 * in the ground. It is `wide` and `high` cells, its point is shifted by `tilt` cells, and
 * way is 1 upwards and -1 downwards. */
static void crystal(int x, int y, int wide, int high, int tilt, int way, int kind, int put, int row0, int row1){
  int tip = num_min(wide * 5 / 4 + 2, high * 2 / 3);
  for (int j = row0; j < row1; j++){
    int middle = (x << 4) + tilt * 16 * j / high;
    /* Half its width, in 1/16 cells; the point is cut on one side first. */
    int half = wide * 8;
    int left = j > high - tip ? half - (j - high + tip) * half * 5 / (tip * 4) : half;
    int right = j > high - tip * 3 / 4 ? half - (j - high + tip * 3 / 4) * half * 4 / (tip * 3) : half;
    int from = middle - num_max(left, 0) + 8 >> 4;
    int to = middle + num_max(right, 0) + 8 >> 4;
    int ridge = middle - half / 3 >> 4;
    int back = middle + half * 2 / 5 >> 4;
    int at_y = y - 1 - j * way;
    if (way < 0) at_y = y + j;
    for (int i = from; i < to; i++){
      if (!inside(i, at_y) || (j < 0 && put != PUT_WALL && !is_open(i, at_y))) continue;
      int part = i < ridge ? SALT_LIGHT : i == ridge ? SALT_EDGE : i < back ? SALT_MAIN : SALT_DARK;
      if (j > high - tip && i - from < 2) part = SALT_EDGE;
      int cell = salt_cell(kind, part);
      if (put == PUT_LATER) run_put(i, at_y, cell);
      else if (put == PUT_WALL) world_wall[(at_y << WORLD_SHIFT) + i] = CELL_COL(cell);
      else world_cells[(at_y << WORLD_SHIFT) + i] = cell;
    }
  }
  run_ends();
}

/* The kind of salt that a map calls by a name, lilac if it is none of them. */
static int salt_named(char* name){
  static char* names[5] = {"rose", "lilac", "teal", "white", "gold"};
  for (int i = 0; i < KINDS_OF_SALT; i++) if (thing_same(name, names[i])) return i;
  return SALT_LILAC;
}

/* A group of them that grow apart from one place, upwards with way 1 and down from
 * the ceiling with -1: the tallest in the middle and in front. */
static void crystals(struct Thing* t, int way, int put){
  int kind = salt_named(t->word);
  int n = num_clamp(t->value, 1, 11);
  int high = t->more;
  int y = t->y;
  unsigned seed = t->x * 31 + t->y * 17 + 5;
  if (way > 0) y = land_floor(t->x, num_max(t->y - 16, WORLD_RIM));
  else {
    while (y > WORLD_RIM && !is_open(t->x, y)) y--;
    while (y > WORLD_RIM && is_open(t->x, y - 1)) y--;
  }
  for (int i = n - 1; i >= 0; i--){
    int side = i & 1 ? -1 : 1;
    int out = (i + 1) / 2;
    seed = seed * 1103515245 + 12345;
    int some = seed >> 16 & 15;
    int h = i ? high * (12 - out * 2 - (some & 3)) / 14 : high;
    int wide = num_clamp(h / 5 + 4 + (some & 1), 5, 22);
    int x = t->x + side * out * (high / 9 + 5);
    int foot = y;
    if (h < 9) continue;
    if (way > 0){
      foot = land_floor(x, y - 12);
      if (foot > y + 14) foot = y + 4;
    }
    /* Now and then one of another colour stands among them. */
    crystal(x, foot, wide, h, side * out * (h / 7 + (some >> 2)), way, some > 12 ? (kind + 1) % KINDS_OF_SALT : kind, put, -SPIRE_ROOT, h);
  }
}

/* ---- Crystals that a song can burst ---- */

#define SPIRE_SINGS 56               /* ticks from the first ringing to the end */
#define SPIRE_GROWS 4                /* rows in a tick */
#define SPLINTERS 40                 /* cells: so far they hurt */

/* Build one of them. */
static void spire(struct Thing* t){
  if (spire_count >= SPIRES) return;
  struct Spire* s = &spires[spire_count++];
  s->x = t->x;
  s->y = land_floor(t->x, t->y - 16);
  s->h = t->value;
  s->w = num_clamp(s->h / 5 + 4, 5, 22);
  s->kind = salt_named(t->word);
  s->sings = 0;
  s->burst = 0;
  s->row = s->h;
  crystal(s->x, s->y, s->w, s->h, 0, 1, s->kind, PUT_CELLS, -SPIRE_ROOT, s->h);
}

int salt_spire(int i, int* x, int* y){
  if (i >= spire_count) return -1;
  *x = spires[i].x << 8;
  *y = (spires[i].y - spires[i].h / 2) << 8;
  return !spires[i].burst && !spires[i].sings;
}

void salt_burst(int i, int hue){
  spires[i].hue = hue;
  spires[i].sings = 1;
}

/* All of them grow again from the ground in the ticks that follow, and what they grow from
 * is the salt that has been left lying about them. */
void salt_rest(void){
  melts = spire_count * MELTS;
  for (int i = 0; i < spire_count; i++){
    spires[i].sings = 0;
    spires[i].burst = 0;
    spires[i].row = -SPIRE_ROOT;
  }
}

/* What a song has cut off falls as salt. */
static void drop_top(struct Spire* s){
  int left = s->x - s->w / 2 - 1;
  int up = 0;                        /* rows that still stand on each other */
  int holds = 1;
  while (holds && up < s->h){
    holds = 0;
    for (int i = 0; i < s->w + 2 && !holds; i++) holds = IS_FIRM(CELL_MAT(world_at(left + i, s->y - 1 - up)));
    up += holds;
  }
  int loose = 0;
  for (int j = up; j < s->h; j++){
    for (int i = 0; i < s->w + 2; i++){
      if (!IS_FIRM(CELL_MAT(world_at(left + i, s->y - 1 - j)))) continue;
      if (loose++ % 3 == 0) spark_carry(left + i << 8, s->y - 1 - j << 8, num_spread(90), 0, CELL(SALT, COL_SALT + (i + j & 3)));
    }
  }
  if (!loose) return;
  scene_edit(EDIT_BOX, left, s->y - s->h, s->w + 2, s->h - up, 0);
  if (loose > 20) sound_play(SFX_GLASS, num_min(60 + loose / 2, 200), 280);
}

/* It grows, loses what has nothing below it any more, or rings with a note until it
 * bursts; then its splinters hurt whoever is near. */
static void tick_spire(struct Spire* s){
  if (s->row < s->h){
    int to = num_min(s->row + SPIRE_GROWS, s->h);
    crystal(s->x, s->y, s->w, s->h, 0, 1, s->kind, PUT_LATER, s->row, to);
    s->row = to;
    return;
  }
  if (!s->burst && (play.time + s->x) % 32 == 0) drop_top(s);
  if (!s->sings) return;
  if (s->sings % 9 == 1) sound_play(SFX_GLASS, 50 + s->sings, 380 + s->sings * 6);
  if (s->sings % 3 == 0) spark_add(SPARK_GLINT, (s->x + num_spread(s->w)) << 8, (s->y - num_random(s->h)) << 8, num_spread(120), -60, 20, fire_tone(s->hue, 6), 1 + SPARK_ADD);
  if (++s->sings < SPIRE_SINGS) return;
  s->sings = 0;
  s->burst = 1;
  scene_edit(EDIT_BOX, s->x - s->w / 2, s->y - s->h, s->w + 1, s->h, 0);
  for (int k = 0; k < 4; k++){
    int y = (s->y - s->h * (k * 2 + 1) / 8) << 8;
    foes_shatter(s->x << 8, y, 14, 900, 0);
    spark_fire(SPARK_GLINT, s->x << 8, y, 8, 1300, 0, -200, s->hue);
  }
  scene_edit(EDIT_POUR, s->x, s->y - 8, 8, SALT, 150);
  if (num_abs((wick.y >> 8) - s->y + s->h / 2) < s->h / 2 + 12) beast_strike(s->x << 8, wick.y, SPLINTERS << 8, 9);
  sound_play(SFX_GLASS, 256, 150);
  sound_play(SFX_CRUMBLE, 150, 330);
  game_shake(1300);
}

/* What rings shines from within, brighter and brighter. */
static void draw_spire(struct Spire* s){
  if (!s->sings || !game_near(s->x << 8, s->y << 8, 120)) return;
  int x = s->x << 8;
  int shakes = num_sin(s->sings * 300) >> 4;
  int tip = s->y - s->h + s->w;
  skin_open();
  skin_most = num_min(20 + s->sings * 3, 180);
  skin_limb(x + shakes, (s->y - 4) << 8, s->w * 90, x + shakes, tip << 8, s->w * 90, SKIN_FIRE(s->hue, 3));
  skin_limb(x + shakes, tip << 8, s->w * 90, x + shakes, (s->y - s->h + 3) << 8, 200, SKIN_FIRE(s->hue, 4));
  skin_layer = 2;
  skin_limb(x + shakes, (s->y - 8) << 8, s->w * 34, x + shakes, tip << 8, s->w * 30, SKIN_FIRE(s->hue, 7));
  skin_close(0);
  fire_lamp(x, tip << 8, 30, s->hue, s->sings * 22);
}

/* Let the salt go at the next of those places. */
static void melt(void){
  melts--;
  struct Spire* s = &spires[melts / MELTS];
  int across = melts % 7 - 3;
  int up = melts % MELTS / 7;
  scene_edit(EDIT_TURN, s->x + across * MELT_R, s->y - 16 - up * 32, MELT_R, SALT, AIR);
}

/* Let fire through the bars that are near, and look after the Choir's crystals. */
void salt_tick(void){
  for (int i = 0; i < grille_count; i++){
    struct Grille* g = &grilles[i];
    if (game_near(g->x << 8, g->y << 8, 140)) spit_bars(g->x, g->y, g->w, g->h);
  }
  for (int i = 0; i < spire_count; i++) tick_spire(&spires[i]);
  if (melts) melt();
}

/* Only the light in crystals that ring: everything else is part of the world. */
void salt_draw(void){
  for (int i = 0; i < spire_count; i++) draw_spire(&spires[i]);
}

/* ---- The rest ---- */

/* Copy cells and wall upside down below the line y + h, and lay a pane there. */
static void mirror(int x0, int y0, int w, int h){
  int line = y0 + h;
  for (int j = 0; j < h; j++){
    int up = line - 1 - j;
    int down = line + j;
    if (down >= world->height - WORLD_RIM) return;
    for (int x = x0; x < x0 + w; x++){
      int wall = world_wall[(up << WORLD_SHIFT) + x];
      salt_put(x, down, world_cells[(up << WORLD_SHIFT) + x]);
      world_wall[(down << WORLD_SHIFT) + x] = wall;
      if (BLOCK_SHINES(world_gives[wall])) land->shines[down >> TILE_SHIFT] = 1;
    }
  }
  for (int x = x0; x < x0 + w; x++){
    for (int j = -4; j < 4; j++) salt_put(x, line + j, CLEAR(x + j >> 2));
    /* Scratches and glints, or nobody would see that something is there. */
    int g = (x * 7 + (x >> 4) * 13) & 31;
    if (g < 11) salt_put(x, line - 4, salt_cell(SALT_WHITE, g < 4 ? SALT_EDGE : SALT_LIGHT));
    if (g > 22) salt_put(x, line + 3, salt_cell(SALT_WHITE, SALT_MAIN));
  }
}

void salt_pane(int x, int y, int w, int h){
  for (int j = 0; j < h; j++){
    for (int i = 0; i < w; i++){
      int end = w > h ? i < 2 || i >= w - 2 : j < 2 || j >= h - 2;
      int glint = ((w > h ? i : j) * 5 + (w > h ? j : i) * 3) % 37 < 2;
      salt_put(x + i, y + j, end || glint ? salt_cell(SALT_WHITE, glint ? SALT_EDGE : SALT_MAIN) : CLEAR(i + j >> 2));
    }
  }
}

#define POINTS 5                     /* cells from the longest of them to the ground */
/* Golden bars. Those that lie are a grating in a floor, on a rail between two posts: two cells wide
 * with two between them, for a dash looks only at every third cell (hero.c) and gets through wherever
 * three are open. Those that stand are held by bands and have points that end above the ground: what
 * creeps goes through below. */
static void grille(int x, int y, int w, int h){
  int stands = h > w;
  for (int i = 0; i < w; i++){
    int bar = stands ? i % 3 : i >= w - 2 ? i - w + 2 : i & 3;
    int end = stands ? h - POINTS - (bar == 1) * 2 - (i / 3 & 1 ? 0 : 3) : h;
    for (int j = 0; j < end; j++){
      int band = stands ? (j + 20) % 24 : j == 0 && bar < 2 ? 0 : j == 3 ? 1 : 3;
      if (bar >= 2 && band >= 3) continue;
      int part = band == 0 ? SALT_EDGE : band == 1 ? SALT_LIGHT : band == 2 || bar == 1 ? SALT_DARK : SALT_LIGHT;
      salt_put(x + i, y + j, CELL(METAL, CELL_COL(salt_cell(SALT_GOLD, part))));
    }
  }
  if (grille_count < GRILLES){
    struct Grille* g = &grilles[grille_count++];
    g->x = x - stands;
    g->y = y;
    g->w = w + stands * 2;
    g->h = h;
  }
  /* The bands stand out on both sides. */
  for (int j = 4; stands && j < h - 12; j += 24)
    for (int k = 0; k < 3; k++){
      int cell = CELL(METAL, CELL_COL(salt_cell(SALT_GOLD, k == 0 ? SALT_EDGE : k == 1 ? SALT_LIGHT : SALT_DARK)));
      salt_put(x - 1, y + j + k, cell);
      salt_put(x + w, y + j + k, cell);
    }
}

/* Paint another texture on the wall of a rectangle, in cells. What is open to the far view
 * stays open. */
static void veil(char* name, int x0, int y0, int w, int h){
  int slot = TEX_WALL + (thing_same(name, "curtain") ? 4 : 5);
  if (!game_look->texture[slot]) return;
  struct Texture* paint = LOOK_TEXTURE(game_look, slot);
  for (int y = num_max(y0, 0); y < y0 + h && y < world->height; y++){
    unsigned short* wall = world_wall + (y << WORLD_SHIFT);
    unsigned char* row = paint->pixel + ((y & (TEXTURE_W - 1)) << 8);
    for (int x = num_max(x0, 0); x < x0 + w && x < WORLD_W; x++) if (wall[x]) wall[x] = paint->colour[row[x & (TEXTURE_W - 1)]];
  }
}

#define FRAME 4                      /* cells */
/* A tall window to the far view with a pointed arch, w x h cells, its sill at
 * (x, y). Its frame is of rose salt, the ribs in it are dark against the light. */
static void lancet(int x, int y, int w, int h){
  int half = w / 2;
  int rise = num_min(half * 7 / 4, h);                     /* of the arch: two arcs of a circle twice as wide */
  int ribs = (w + 12) / 26;
  for (int j = 0; j < h + FRAME; j++){
    int row = y - 1 - j;
    int wide = half;
    if (j > h - rise){
      /* How wide the arch still is so far above where it begins. */
      int up = (j - h + rise) * 443 / rise;                /* 0 .. 443 = 256 * root 3 */
      wide = up >= 443 ? -1 : (num_root(262144 - up * up) - 256) * half / 256;
    }
    for (int i = -half - FRAME; i < half + FRAME; i++){
      int at_x = x + i;
      if (!inside(at_x, row)) continue;
      int in = wide - num_abs(i + (i < 0));                /* cells from its edge */
      unsigned short* wall = world_wall + (row << WORLD_SHIFT) + at_x;
      if (in > 0){
        int rib = ribs > 1 && (i + half) % (w / ribs) == 0 && i > -half + 2 && i < half - 2;
        *wall = rib || (ribs > 1 && j == h - rise) ? CELL_COL(salt_cell(SALT_LILAC, SALT_DARK)) : 0;
      } else if (in > -FRAME) *wall = CELL_COL(salt_cell(SALT_ROSE, in == 0 ? SALT_EDGE : i < 0 ? SALT_DARK : SALT_MAIN));
    }
  }
  /* The sill. */
  for (int j = 0; j < 6; j++)
    for (int i = -half - 7; i < half + 7; i++) if (inside(x + i, y + j)) world_wall[(y + j << WORLD_SHIFT) + x + i] = CELL_COL(salt_cell(SALT_ROSE, j == 0 ? SALT_EDGE : j < 3 ? SALT_LIGHT : j < 5 ? SALT_MAIN : SALT_DARK));
}

/* Build what a thing of the map asks for, if it is one of these. */
int salt_thing(struct Thing* t){
  char* k = t->kind;
  int w = t->value;
  int h = t->more;
  if (thing_same(k, "crystals")) crystals(t, 1, PUT_CELLS);
  else if (thing_same(k, "hanging")) crystals(t, -1, PUT_CELLS);
  else if (thing_same(k, "shards")) crystals(t, 1, PUT_WALL);
  else if (thing_same(k, "spire")) spire(t);
  else if (thing_same(k, "lancet")) lancet(t->x, t->y, w, h);
  else if (thing_same(k, "pane")){
    salt_pane(t->x, t->y, w, h);
    if (!thing_same(t->word, "mirror")) nave_shrugs(-1, t->x, t->y, w, h);
  } else if (thing_same(k, "grille")) grille(t->x, t->y, w, h);
  else if (thing_same(k, "fill")){
    int mat = thing_same(t->word, "salt") ? SALT : DIRT;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) salt_put(t->x + i, t->y + j, land_cell(mat, t->x + i, t->y + j));
  } else if (thing_same(k, "cut")){
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) salt_put(t->x + i, t->y + j, 0);
  } else if (thing_same(k, "veil")) veil(t->word, t->x, t->y, w << TILE_SHIFT, h << TILE_SHIFT);
  else if (thing_same(k, "mirror")) mirror(t->x, t->y, w << TILE_SHIFT, h);
  else return 0;
  return 1;
}
