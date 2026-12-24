/* Building a world from a map; see land.h.
 *
 * Natural ground: every cell gets a number that says how solid it is there, the
 * characters of the map around it blended (1 for ground, 0 for space) plus
 * noise of four sizes, and is ground where that is above a half. All of it is
 * linear between places 8 cells apart, so a row is worked out in runs of 8 with
 * one addition per cell. Which ground it is comes from the map too, looked up a
 * little beside the place, by the same noise, so that seams between rock and
 * coal wander. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "loops.h"
#include "land.h"

struct Land* land;

/* What a character stands for. */
#define IS_NATURAL 1
#define IS_BUILT 2
#define IS_OPEN 3
#define IS_FILLED 4                  /* space filled with a liquid or gas */
static unsigned char kind_of[128];
static unsigned char mat_of[128];
static unsigned char texture_of[MATS]; /* by material */
static short shades_of[MATS];        /* instead: a material's first colour among those all strata share */
static unsigned char shade_count[MATS];
#define IS_THIN 5                    /* holds on to a neighbour */

/* A letter of the map stands for that kind of ground. */
static void meaning(int c, int kind, int mat){
  kind_of[c] = kind;
  mat_of[c] = mat;
}

/* A material has so many colours of its own, from that one on. */
static void shades(int mat, int first, int count){
  shades_of[mat] = first;
  shade_count[mat] = count;
}

/* The crust of the Damp is cracked, and in the cracks glows the fire that it yields to: how brightly, as the life
 * of a flame, on a piece that repeats. */
#define CRUST_W 64                   /* cells, a power of two */
#define PLATE_W 8                    /* the pieces between the cracks are about as large */
static unsigned char cracks[4096];   /* CRUST_W x CRUST_W */

/* Lay out the cracks: each is as far from the middle of one piece as from that of the next, and the middles are
 * strewn over a grid. */
static void crack(void){
  for (int i = 0; i < CRUST_W * CRUST_W; i++){
    int x = i & (CRUST_W - 1);
    int y = i / CRUST_W;
    int least = 9999;
    int next = 9999;
    for (int k = 0; k < 9; k++){
      int col = x / PLATE_W + k % 3 - 1;
      int row = y / PLATE_W + k / 3 - 1;
      unsigned h = ((col & (CRUST_W / PLATE_W - 1)) * 37 + (row & (CRUST_W / PLATE_W - 1)) * 101 + 11) * 0x9E3779B1u;
      h = (h ^ h >> 15) * 0x85EBCA6Bu;
      int far = num_length(col * PLATE_W * 16 + (h >> 25) - x * 16, row * PLATE_W * 16 + (h >> 18 & 127) - y * 16);
      next = far < least ? least : num_min(next, far);
      least = num_min(least, far);
    }
    cracks[i] = next - least < 15 ? 2 : next - least < 26;
  }
}

int land_init(void){
  land = (struct Land*)plat_shared_pages(sizeof(struct Land));
  if (!land) return -1;
  crack();
  for (int i = 0; i < 128; i++) meaning(i, 0, AIR);
  meaning('#', IS_NATURAL, ROCK);
  meaning('H', IS_NATURAL, HARDROCK);
  meaning('d', IS_NATURAL, DIRT);
  meaning('c', IS_NATURAL, COAL);
  meaning('i', IS_NATURAL, ICE);
  meaning('s', IS_NATURAL, SAND);
  meaning('%', IS_NATURAL, RUBBLE);
  meaning('B', IS_BUILT, BRICK);
  meaning('W', IS_BUILT, WOOD);
  meaning('M', IS_BUILT, METAL);
  meaning('X', IS_BUILT, HARDROCK);
  meaning('=', IS_BUILT, WOOD);
  meaning('-', IS_BUILT, METAL);
  meaning('|', IS_BUILT, WOOD);
  meaning('b', IS_NATURAL, BONE);
  meaning('n', IS_NATURAL, SNOW);
  meaning('q', IS_NATURAL, COALDUST);
  meaning('z', IS_NATURAL, SALT);
  meaning('p', IS_NATURAL, POWDER);
  meaning('y', IS_NATURAL, SODIUM);
  meaning('I', IS_BUILT, ICE);
  meaning('C', IS_BUILT, CRYSTAL);
  meaning('G', IS_BUILT, GLASS);
  meaning('T', IS_BUILT, TALLOW);
  meaning('O', IS_BUILT, OBSIDIAN);
  meaning('r', IS_BUILT, METAL);
  for (int i = 0; i < HUES; i++) meaning('1' + i, IS_BUILT, WARD);
  meaning('^', IS_THIN, SPIKE);
  meaning('h', IS_THIN, FUNGUS);
  meaning('x', IS_THIN, WEB);
  meaning('v', IS_THIN, VINE);
  meaning('.', IS_OPEN, AIR);
  meaning(',', IS_OPEN, AIR);
  meaning(';', IS_OPEN, AIR);
  meaning(' ', IS_OPEN, AIR);
  meaning('~', IS_FILLED, WATER);
  meaning('o', IS_FILLED, OIL);
  meaning('t', IS_FILLED, TAR);
  meaning('a', IS_FILLED, ACID);
  meaning('l', IS_FILLED, LAVA);
  meaning('g', IS_FILLED, GLOW);
  meaning('w', IS_FILLED, WAX);
  meaning('f', IS_FILLED, FIREDAMP);
  meaning('k', IS_FILLED, BLACKDAMP);
  meaning('m', IS_FILLED, MIASMA);
  meaning('u', IS_FILLED, GLOOM);
  for (int i = 0; i < MATS; i++) texture_of[i] = TEX_OTHER;
  texture_of[ROCK] = TEX_ROCK;
  texture_of[HARDROCK] = TEX_HARDROCK;
  texture_of[DIRT] = TEX_DIRT;
  texture_of[BRICK] = TEX_BRICK;
  texture_of[WOOD] = TEX_WOOD;
  texture_of[COAL] = TEX_ORE;
  texture_of[METAL] = TEX_METAL;
  texture_of[MOSS] = TEX_GROWTH;
  texture_of[VINE] = TEX_GROWTH;
  texture_of[FUNGUS] = TEX_GROWTH;
  texture_of[ICE] = TEX_CLEAR;
  texture_of[CRYSTAL] = TEX_CLEAR;
  texture_of[GLASS] = TEX_CLEAR;
  texture_of[SPIKE] = TEX_METAL;
  shades(OBSIDIAN, COL_OBSIDIAN, 8);
  shades(TALLOW, COL_LIQUID + ((WAX - WATER) << 4), 7);
  shades(WEB, COL_SALT, 4);
  return 0;
}

/* ---- Reading a map ---- */

/* How far the reading of a map has got. */
struct Reader {
  char* at;
  char* end;
  int line;
};

/* The next word on this line into out (at most 15 letters). Returns its length,
 * 0 at the end of the line. */
static int word(struct Reader* r, char* out){
  int n = 0;
  while (r->at < r->end && *r->at == ' ') r->at++;
  while (r->at < r->end && *r->at != ' ' && *r->at != '\n' && *r->at != '\r'){
    if (n < 15) out[n++] = *r->at;
    r->at++;
  }
  out[n] = 0;
  return n;
}

/* To the first letter of the next line, or to the end. */
static void next_line(struct Reader* r){
  while (r->at < r->end && *r->at != '\n') r->at++;
  if (r->at < r->end) r->at++;
  r->line++;
}

/* Are the two names the same? */
static int same(char* a, char* b){
  while (*a && *a == *b){
    a++;
    b++;
  }
  return *a == *b;
}

/* A number with an optional fraction, times 16; -1 if it is not one. */
static int sixteenths(char* s){
  int v = 0;
  int place = 0;
  if (*s < '0' || *s > '9') return -1;
  while (*s >= '0' && *s <= '9') v = v * 10 + *s++ - '0';
  v *= 160;
  if (*s == '.'){
    s++;
    if (*s >= '0' && *s <= '9') place = *s - '0';
  }
  return (v + place * 16) / 10;
}

/* Keep a letter of what is told about things and goals. */
static void say(int c){ if (land->said < SAYS_MOST) land->says[land->said++] = c; }

/* A line about something: its name and the rest of the line. Returns 0 if there was no room left for it. */
static int read_say(struct Reader* r){
  char name[16];
  if (land->say_count >= SAY_LINES) return 0;
  land->say_at[land->say_count++] = land->said;
  word(r, name);
  for (int i = 0; name[i]; i++) say(name[i]);
  say(0);
  while (r->at < r->end && *r->at == ' ') r->at++;
  while (r->at < r->end && *r->at != '\n' && *r->at != '\r') say(*r->at++);
  say(0);
  return land->said < SAYS_MOST;
}

char* land_says(char* about, int nth){
  int count = 0;
  for (int i = 0; i < land->say_count; i++) if (same(land->says + land->say_at[i], about)) count++;
  if (!count) return NULL;
  nth = nth % count;
  int i = 0;
  while (!same(land->says + land->say_at[i], about) || nth-- > 0) i++;
  /* The text comes after the 0 at the end of the name. */
  char* s = land->says + land->say_at[i];
  while (*s) s++;
  return s + 1;
}

int land_read(char* text, int bytes){
  struct Reader r;
  char w[16];
  r.at = text;
  r.end = text + bytes;
  r.line = 1;
  land->things = 0;
  land->said = 0;
  land->say_count = 0;
  land->name[0] = 0;
  land->width = 0;
  while (1){
    if (r.at >= r.end) return r.line;
    if (!word(&r, w) || w[0] == '/'){
      next_line(&r);
      continue;
    }
    if (same(w, "grid")) break;
    if (same(w, "name")){
      int n = 0;
      while (r.at < r.end && *r.at == ' ') r.at++;
      while (r.at < r.end && *r.at != '\n' && n < 39) land->name[n++] = *r.at++;
      land->name[n] = 0;
    } else if (same(w, "size")){
      word(&r, w);
      land->width = sixteenths(w) >> 4;
      word(&r, w);
      land->height = sixteenths(w) >> 4;
    } else return r.line;
    next_line(&r);
  }
  next_line(&r);
  if (land->width < 8 || land->width > MAP_W || land->height < 8 || land->height > MAP_H) return r.line;
  for (int i = 0; i < MAP_W * MAP_H; i++) land->grid[i] = 'H';
  for (int y = 0; y < land->height; y++){
    for (int x = 0; x < land->width; x++){
      if (r.at >= r.end) return r.line;
      int c = *r.at == '\n' ? ' ' : *r.at++;
      if (c < 0 || c > 127 || !kind_of[c]) return r.line;
      land->grid[y * MAP_W + x] = c;
    }
    if (r.at < r.end && *r.at != '\n') return r.line;
    next_line(&r);
  }
  if (!word(&r, w) || !same(w, "things")) return r.line;
  next_line(&r);
  while (r.at < r.end){
    struct Thing* t = &land->thing[land->things];
    char x[16];
    char y[16];
    if (!word(&r, w) || w[0] == '/'){
      next_line(&r);
      continue;
    }
    if (same(w, "say")){
      if (!read_say(&r)) return r.line;
      next_line(&r);
      continue;
    }
    if (land->things >= THINGS || !word(&r, x) || !word(&r, y) || sixteenths(x) < 0 || sixteenths(y) < 0) return r.line;
    for (int i = 0; i < 16; i++) t->kind[i] = w[i];
    t->x = sixteenths(x);
    t->y = sixteenths(y);
    t->value = 0;
    t->more = 0;
    t->word[0] = 0;
    int numbers = 0;
    while (word(&r, w)){
      if (sixteenths(w) >= 0){
        if (numbers++) t->more = sixteenths(w) >> 4;
        else t->value = sixteenths(w) >> 4;
      } else for (int i = 0; i < 16; i++) t->word[i] = w[i];
    }
    land->things++;
    next_line(&r);
  }
  return 0;
}

static char* material_names[22] = {
  "smoke", "steam", "firedamp", "blackdamp", "miasma", "flame", "water", "oil", "tar", "acid", "lava", "glow", "wax", "gloom",
  "sand", "rubble", "ash", "coaldust", "snow", "powder", "salt", "spore"
};
static unsigned char materials_named[22] = {
  SMOKE, STEAM, FIREDAMP, BLACKDAMP, MIASMA, FLAME, WATER, OIL, TAR, ACID, LAVA, GLOW, WAX, GLOOM,
  SAND, RUBBLE, ASH, COALDUST, SNOW, POWDER, SALT, SPORE
};

int land_material(char* name){
  for (int i = 0; i < 22; i++) if (same(material_names[i], name)) return materials_named[i];
  return -1;
}

int land_char(int col, int row){
  if (col < 0 || row < 0 || col >= land->width || row >= land->height) return 'H';
  return land->grid[row * MAP_W + col];
}

/* ---- Building ---- */

/* A number 0..1023 for a corner of the noise lattice. */
static int corner(int i, int j, int salt){
  unsigned h = (unsigned)i * 374761393u + (unsigned)j * 668265263u + (land->seed + salt) * 2246822519u;
  h = (h ^ h >> 13) * 1274126177u;
  return (h ^ h >> 16) & 1023;
}

/* The four sizes of noise: cells between corners as a shift, and how much each
 * counts out of 256. */
#define SIZES 4
static int size_shift[SIZES] = {6, 5, 4, 3};
static int size_part[SIZES] = {70, 48, 30, 18};

/* The corners above and below the row that was worked out last, for each size of
 * the two noises there are: they serve 8 to 64 rows. */
#define KNOTS 257                    /* WORLD_W / 8 + 1 */
static short corners_above[1542];    /* (4 + 2) * KNOTS */
static short corners_below[1542];
static int corners_for[6];           /* the row of the lattice they are from, plus 1; 0: none */

/* Get the random numbers at the corners of a row of squares, if they are not those
 * that are there already. which: the size of the squares. */
static void find_corners(int which, int j, int salt, int count){
  short* above = corners_above + which * KNOTS;
  short* below = corners_below + which * KNOTS;
  if (corners_for[which] == j + 1) return;
  corners_for[which] = j + 1;
  for (int c = 0; c < count; c++){
    above[c] = corner(c, j, salt);
    below[c] = corner(c, j + 1, salt);
  }
}

/* Noise at every 8th cell of a row, 0..1023 times 256, the values between corners
 * blended smoothly up and down and evenly sideways. first is where its sizes are
 * kept among the corners. */
static void noise_row(int* out, int y, int salt, int many, int first){
  for (int i = 0; i < KNOTS; i++) out[i] = 0;
  for (int s = 0; s < many; s++){
    int shift = size_shift[s];
    int part = size_part[s];
    int f = (y & ((1 << shift) - 1)) << 8 >> shift;
    int per = shift - 3;             /* knots from corner to corner, as a shift */
    int spans = (KNOTS - 1) >> per;
    f = f * f * (768 - 2 * f) >> 16;
    find_corners(first + s, y >> shift, salt + s, spans + 1);
    short* above = corners_above + (first + s) * KNOTS;
    short* below = corners_below + (first + s) * KNOTS;
    int* o = out;
    int b = above[0] * (256 - f) + below[0] * f;
    for (int c = 1; c <= spans; c++){
      int v = b;
      b = above[c] * (256 - f) + below[c] * f;
      int step = (b - v) / (1 << per);
      for (int k = 1 << per; k; k--){
        *o++ += (v >> 8) * part;
        v += step;
      }
    }
    *o += (b >> 8) * part;
  }
}

/* 1024 where the map has natural ground, 0 where it is open. Built things count
 * as open: ground runs up to them but does not swell into them. Least of all does
 * it climb a post, which would leave a hollow tooth of rock when the post has burnt. */
static int ground(int col, int row){
  int c = land_char(col, row);
  int k = kind_of[c];
  return k == IS_NATURAL ? 1024 : k != IS_BUILT ? 0 : c == '|' ? 300 : 600;
}

/* Which wall is behind a character of space: ragged '.', ',', ';' or ' '. */
static int wall_kind(int col, int row){
  int c = land_char(col, row);
  if (kind_of[c] == IS_OPEN) return c;
  if (c == 'B' || c == 'X') return ',';
  if (c == 'W' || c == '=' || c == '|') return ';';
  /* Ground, liquids and gases: like the nearest space above, else beside. Crust and
   * black glass burn away, layer by layer, and leave one wall behind all of it. */
  int layers = mat_of[c] == WARD || mat_of[c] == OBSIDIAN;
  for (int i = 1; i <= (layers ? 8 : 6); i++){
    int d = land_char(col, row - i);
    if (kind_of[d] == IS_OPEN) return d;
    if (kind_of[d] != IS_FILLED && !(layers && mat_of[d] == mat_of[c])) break;
  }
  for (int i = 1; i <= 3; i++){
    int d = land_char(col - i, row);
    if (kind_of[d] == IS_OPEN) return d;
    d = land_char(col + i, row);
    if (kind_of[d] == IS_OPEN) return d;
  }
  return '.';
}

/* One of the painted patterns of this stratum, or the plainest one if it has none for
 * that. */
static struct Texture* texture(int slot){
  if (!land->look->texture[slot]) slot = slot >= TEX_WALL ? TEX_WALL : TEX_ROCK;
  return LOOK_TEXTURE(land->look, slot);
}

/* What land_rows needs for every run of 8 cells, side by side: the machine keeps
 * the places of only 16 pages of memory at hand, and a row already takes one for
 * its cells, one for its wall and one for each texture. Every process has a desk of
 * its own, since they build rows at the same time. */
struct Desk {
  int built;                         /* the world it is all about, as land->built */
  int rough[KNOTS];                  /* KNOTS: noise at every 8th cell */
  int lean[KNOTS];                   /* made from noise too: how far aside to look for what is there */
  int firm[256];                     /* by runs: above 0 where there is ground, at the left end, */
  int slope[256];                    /* and its change from cell to cell */
  unsigned char how[256];            /* RUN_ */
  unsigned char mat[256];            /* and the ground's material, or MANY */
  unsigned char slot[256];           /* the wall's texture, or 0 for a hole, or MANY */
  short above[130];                  /* MAP_W + 2: how firm the characters are in the row above, */
  short here[130];                   /* in this one */
  short below[130];                  /* and below, from one beside the map on */
  unsigned char grid[MAP_W];         /* the characters of this row */
  unsigned char kind[128];
  unsigned char hangs[128];          /* something thin is above or below */
  unsigned char shining[16];         /* by textures: something in it gives light */
  unsigned char known[MATS];         /* by materials: the next two are right */
  unsigned char* pixel[MATS];
  unsigned short cells[16384];       /* 256 for each material: the cells its texture's bytes stand for */
  unsigned char* wall_pixel[16];     /* by textures */
  unsigned short wall[1536];         /* the colours of the 6 textures of the wall */
  unsigned short lighter[COLOURS];   /* by colours: what lighter() has found, or 0 */
};
static struct Desk desk;

void land_begin(struct Look* look, int seed){
  land->look = look;
  land->seed = seed;
  land->built++;
  for (int row = 0; row < MAP_H; row++){
    land->shines[row] = 0;
    for (int i = 0; i < 8; i++) land->holes[(row << 3) + i] = 0;
    for (int col = 0; col < MAP_W; col++){
      int c = land->grid[row * MAP_W + col];
      int back = row < land->height && col < land->width ? wall_kind(col, row) : '.';
      land->plan[row * MAP_W + col] = back << 8 | (kind_of[c] == IS_NATURAL ? mat_of[c] : 0);
    }
  }
  world_open(land->height << TILE_SHIFT);
}

/* Forget what is on the desk from the last world. */
static void clear_desk(void){
  desk.built = land->built;
  for (int i = 0; i < 6; i++) corners_for[i] = 0;
  for (int mat = 0; mat < MATS; mat++) desk.known[mat] = 0;
  for (int col = 0; col < COLOURS; col++) desk.lighter[col] = 0;
  for (int slot = TEX_WALL; slot < TEXTURES; slot++){
    struct Texture* t = texture(slot);
    desk.shining[slot] = 0;
    desk.wall_pixel[slot] = t->pixel;
    for (int i = 0; i < 256; i++){
      desk.wall[((slot - TEX_WALL) << 8) + i] = t->colour[i];
      if (BLOCK_SHINES(world_gives[t->colour[i]])) desk.shining[slot] = 1;
    }
  }
}

/* Smooth noise at one place, 0..1023, with corners every 1 << shift cells. */
static int swell(int x, int y, int shift, int salt){
  int i = x >> shift;
  int j = y >> shift;
  int fx = (x & ((1 << shift) - 1)) << 8 >> shift;
  int fy = (y & ((1 << shift) - 1)) << 8 >> shift;
  fx = fx * fx * (768 - 2 * fx) >> 16;
  fy = fy * fy * (768 - 2 * fy) >> 16;
  int above = corner(i, j, salt) * (256 - fx) + corner(i + 1, j, salt) * fx >> 8;
  int below = corner(i, j + 1, salt) * (256 - fx) + corner(i + 1, j + 1, salt) * fx >> 8;
  return above * (256 - fy) + below * fy >> 8;
}

/* Molten metal is drawn in veins, not in grains: its seven shades go round and
 * round, four times from the lowest to the highest swell, and shade_shimmer lets
 * them wander. */
int land_vein(int x, int y){
  int height = swell(x + (y >> 1), y * 3 >> 1, 5, 31) * 5 + swell(x, y, 3, 32) * 2 + swell(x, y, 4, 33);      /* .. 8 * 1023 */
  return (height * 28 >> 13) % 7;
}

/* A cell of something that flows, blows or trickles. */
static int loose_cell(int mat, int x, int y){
  int any = corner(x, y, 7);
  return mat == LAVA ? CELL(LAVA, COL_LAVA + (any & 8) + land_vein(x, y)) : sim_fresh(mat, any << 16);
}

/* Is that the upper edge of metal, which may have a colour of its own? */
static int is_edge(int x, int y){
  return land->edge && !(y & TILE - 1) && mat_of[land_char(x >> TILE_SHIFT, y >> TILE_SHIFT)] == METAL && !IS_FIRM(CELL_MAT(world_at(x, y - 1)));
}

/* A cell of a material as it is while a world is being built. Whether metal ends there cannot be asked yet, as somebody
 * else may still have to build what lies above it: land_finish colours those edges. */
static int new_cell(int mat, int x, int y){
  if (mat < LOOSE_END) return loose_cell(mat, x, y);
  if (shade_count[mat]) return CELL(mat, shades_of[mat] + corner(x, y, 7) % shade_count[mat]);
  struct Texture* t = texture(texture_of[mat]);
  return CELL(mat, t->colour[t->pixel[((y & (TEXTURE_W - 1)) << 8) + (x & (TEXTURE_W - 1))]]);
}

int land_cell(int mat, int x, int y){
  return mat == METAL && is_edge(x, y) ? CELL(METAL, land->edge) : new_cell(mat, x, y);
}

/* The wall's texture for a kind of space. The natural wall comes in two that
 * change into each other from place to place. */
static int wall_slot(int kind, int other){
  if (kind == ',') return TEX_WALL + 2;
  if (kind == ';') return TEX_WALL + 3;
  return other ? TEX_WALL + 1 : TEX_WALL;
}

/* Is a character solid, so that something thin can hold on to it? */
static int holds(int col, int row){
  int k = kind_of[land_char(col, row)];
  return k == IS_NATURAL || k == IS_BUILT;
}

/* How far a cell is from the solid sides of its character, at most 15 (deep in
 * the ground beyond them it is less than 0), and its place along that side. */
static int off_side(int x, int y, int col, int row, int* along){
  int best = 99;
  int in_x = x - (col << TILE_SHIFT);
  int in_y = y - (row << TILE_SHIFT);
  *along = in_x;
  if (holds(col, row + 1)) best = 15 - in_y;
  if (holds(col, row - 1) && in_y < best) best = in_y;
  if (holds(col - 1, row) && in_x < best){
    best = in_x;
    *along = in_y;
  }
  if (holds(col + 1, row) && 15 - in_x < best){
    best = 15 - in_x;
    *along = in_y;
  }
  return best;
}

/* The cell of something thin at a place, or 0; what is the character. Ragged
 * ground can end short of its character or reach beyond it, so this is also
 * asked for the free cells of ground beside it. */
static int thin(int what, int x, int y, int col, int row){
  int along;
  int off = off_side(x, y, col, row, &along);
  int grain = corner(x, y, 31);
  if (what == '^'){
    int slope = num_abs((along & 7) * 2 - 7);                      /* 1 .. 7 */
    return off < 12 - slope * 3 / 2 ? land_cell(SPIKE, x, y) : 0;
  }
  if (what == 'h') return off < 3 + (corner(along >> 2, row * 3 + col, 5) & 3) + (grain > 700) ? land_cell(FUNGUS, x, y) : 0;
  if (what == 'x'){
    /* Threads: from side to side, sagging, and across them. */
    int sag = (num_abs((x & 31) - 16) * num_abs((x & 31) - 16)) >> 5;
    return ((y + sag) % 9 == 0 || (x * 2 + y * 3) % 23 == 0) && grain > 60 ? land_cell(WEB, x, y) : 0;
  }
  /* Vines: strands two or three cells wide, of different lengths. */
  int strand = x >> 2;
  int top = row;
  while (land_char(col, top - 1) == 'v') top--;
  int bottom = row;
  while (land_char(col, bottom + 1) == 'v') bottom++;
  int most = (bottom - top + 1) << TILE_SHIFT;
  int deep = y - (top << TILE_SHIFT);
  int wave = num_sin((y << 3) + strand * 300) >> 11;
  if (((x + wave) & 3) > 1 + (corner(strand, 3, 41) & 1) || (corner(strand, 9, 43) & 3) == 0) return 0;
  return deep < most / 2 + corner(strand, top, 47) * most / 2048 && (deep > -9) ? land_cell(VINE, x, y) : 0;
}

/* Eight cells or colours of the wall that are empty. */
static void clear_run(unsigned short* at){
  unsigned* pair = (unsigned*)at;
  pair[0] = 0;
  pair[1] = 0;
  pair[2] = 0;
  pair[3] = 0;
}

/* Have a material's texture ready. */
static void know(int mat){
  struct Texture* t = texture(texture_of[mat]);
  desk.known[mat] = 1;
  desk.pixel[mat] = t->pixel;
  for (int i = 0; i < 256; i++) desk.cells[(mat << 8) + i] = CELL(mat, t->colour[i]);
}

#define RUN_OPEN 0                   /* nothing stands there */
#define RUN_SOLID 1                  /* only ground */
#define RUN_MIXED 2                  /* anything: see build_run */

#define MANY 255                     /* it changes within the run: ask for every cell */
#define LEAN_OTHER 11                /* where the ground leans more than this it has the other natural wall */

/* The plan of the map some cells aside from a place, so that the edges between
 * materials and between walls wander where the map has straight ones. */
static int plan_aside(int x, int y, int lean){
  int col = (x + lean) >> TILE_SHIFT;
  int row = (y + (lean >> 1)) >> TILE_SHIFT;
  if ((unsigned)col < (unsigned)land->width && (unsigned)row < (unsigned)land->height) return land->plan[row * MAP_W + col];
  return wall_kind(col, row) << 8 | HARDROCK;
}

/* What the ground is made of in a character of the map, if the plan aside says
 * from: where there is no ground aside it is that of the character, or of the
 * one below. */
static int ground_mat(int from, int col, int row){
  unsigned short* plan = land->plan + row * MAP_W + col;
  if (from & 255) return from & 255;
  if (plan[0] & 255) return plan[0] & 255;
  if (row + 1 >= land->height) return HARDROCK;
  return plan[MAP_W] & 255 ? plan[MAP_W] & 255 : ROCK;
}

/* Which texture is behind a character whose own plan is here, or 0 for a hole.
 * Natural walls and holes run into each other, but masonry and panelling begin
 * and end with the character. */
static int wall_behind(int here, int from, int lean){
  int back = here >> 8;
  if (back != ',' && back != ';' && (from >> 8 == '.' || from >> 8 == ' ')) back = from >> 8;
  return back == ' ' ? 0 : wall_slot(back, lean > LEAN_OTHER);
}

/* The wall of a run in which it changes, one cell after the other. */
static void wall_run(int knot, int y, unsigned short* out){
  int x0 = knot << 3;
  int here = land->plan[(y >> TILE_SHIFT) * MAP_W + (knot >> 1)];
  int lean = desk.lean[knot] << 3;
  int more = desk.lean[knot + 1] - desk.lean[knot];
  int off = ((y & (TEXTURE_W - 1)) << 8) + (x0 & (TEXTURE_W - 1));
  for (int i = 0; i < 8; i++, lean += more){
    int slot = wall_behind(here, plan_aside(x0 + i, y, lean >> 3), lean >> 3);
    out[i] = slot ? desk.wall[((slot - TEX_WALL) << 8) + desk.wall_pixel[slot][off + i]] : 0;
    if (slot && desk.shining[slot]) land->shines[y >> TILE_SHIFT] = 1;
  }
}

#define PLANK_H 6                    /* cells that boards, an iron stage and rails are thick; below them is nothing */

/* The cells of a run where ground begins or ends or changes, or where something
 * else than ground stands. Rails that do not hang lie on the ground: there is no
 * hollow under them for anybody to get lost in once a blast has torn them up. */
static void build_run(int knot, int y, unsigned short* cells){
  int x0 = knot << 3;
  int col = x0 >> TILE_SHIFT;
  int row = y >> TILE_SHIFT;
  int top = y & 15;
  int here = desk.grid[col];
  int kind = desk.kind[col];
  int off = ((y & (TEXTURE_W - 1)) << 8) + (x0 & (TEXTURE_W - 1));
  int mat = desk.mat[knot];
  int many = mat == MANY;
  int lean = desk.lean[knot] << 3;
  int more = desk.lean[knot + 1] - desk.lean[knot];
  int solid = desk.firm[knot];
  int slope = desk.slope[knot];
  for (int i = 0; i < 8; i++, solid += slope, lean += more){
    int x = x0 + i;
    int cell = 0;
    if (solid > 0){
      if (many) mat = ground_mat(plan_aside(x, y, lean >> 3), col, row);
      if (mat < LOOSE_END) cell = loose_cell(mat, x, y);
      else {
        if (!desk.known[mat]) know(mat);
        cell = desk.cells[(mat << 8) + desk.pixel[mat][off + i]];
      }
    }
    if (kind == IS_FILLED && !cell) cell = loose_cell(mat_of[here], x, y);
    if (kind == IS_BUILT){
      int in = x & 15;
      int below = (here == '=' || here == '-' || here == 'r') && top >= PLANK_H;
      if (below || here == '|' && (in < 5 || in > 10)) in = -1;
      if (below && here == 'r' && holds(col, row + 1)) cell = new_cell(mat_of[land_char(col, row + 1)], x, y);
      else if (in < 0) cell = here == '|' ? cell : 0;
      else if (here == 'r') cell = CELL(METAL, texture(TEX_OTHER)->colour[texture(TEX_OTHER)->pixel[off + i]]);
      else if (mat_of[here] == WARD){
        int glows = cracks[(y & (CRUST_W - 1)) * CRUST_W + (x & (CRUST_W - 1))];
        cell = CELL(WARD, glows ? FLAME_COL(here - '1', glows) : COL_WARD + here - '1');
      }
      else cell = new_cell(mat_of[here], x, y);
    }
    if (!cell){
      if (kind == IS_THIN) cell = thin(here, x, y, col, row);
      else if (kind == IS_NATURAL && desk.hangs[col]){
        if (kind_of[land_char(col, row - 1)] == IS_THIN && top < 10) cell = thin(land_char(col, row - 1), x, y, col, row - 1);
        else if (kind_of[land_char(col, row + 1)] == IS_THIN && top > 5) cell = thin(land_char(col, row + 1), x, y, col, row + 1);
      }
    }
    cells[i] = cell;
  }
}

/* Find out for every run of a row what its wall and its ground are. */
static void plan_row(int y){
  int row = y >> TILE_SHIFT;
  int fy = (y - 8) & 15;
  short* upper = y & 8 ? desk.here : desk.above;   /* the characters whose middle is at or above y, */
  short* lower = y & 8 ? desk.below : desk.here;   /* and the next */
  int knots = land->width << 1;
  int from = plan_aside(0, y, desk.lean[0]);
  int near = upper[1] * (16 - fy) + lower[1] * fy;              /* how firm it is in the middle of this character */
  int last = upper[0] * (16 - fy) + lower[0] * fy;              /* and of the one before */
  for (int knot = 0; knot < knots; knot++){
    int col = knot >> 1;
    int s0;
    int s1;
    if (knot & 1){
      last = near;
      near = upper[col + 2] * (16 - fy) + lower[col + 2] * fy;
      s0 = last;
      s1 = (last + near) >> 1;
    } else {
      s0 = (last + near) >> 1;
      s1 = near;
    }
    s0 = s0 * 16 + desk.rough[knot] - 85000 - 131072;           /* noise averages 512 * 166; ground is more than a half */
    s1 = s1 * 16 + desk.rough[knot + 1] - 85000 - 131072;
    int slope = (s1 - s0) >> 3;
    int s7 = s0 + slope * 7;
    desk.firm[knot] = s0;
    desk.slope[knot] = slope;
    int kind = desk.kind[col];
    /* What is there at this knot and at the next; if that is the same, so is
     * what is between them, unless the lean changes much. */
    int lean = desk.lean[knot];
    int next = plan_aside((knot << 3) + 8, y, desk.lean[knot + 1]);
    int calm = (unsigned)(desk.lean[knot + 1] - lean + 11) < 23;
    int here = land->plan[row * MAP_W + col];
    int mat = ground_mat(from, col, row);
    if (!calm || ((from ^ next) & 255) && ground_mat(next, col, row) != mat) mat = MANY;
    desk.mat[knot] = mat;
    if (s0 > 0 && s7 > 0) desk.how[knot] = kind != IS_BUILT && mat >= LOOSE_END && mat != MANY ? RUN_SOLID : RUN_MIXED;
    else desk.how[knot] = s0 <= 0 && s7 <= 0 && (kind == IS_OPEN || kind == IS_NATURAL && !desk.hangs[col]) ? RUN_OPEN : RUN_MIXED;
    int slot = wall_behind(here, from, lean);
    desk.slot[knot] = !calm || slot != wall_behind(here, next, desk.lean[knot + 1]) ? MANY : slot;
    from = next;
  }
}

/* One row of cells: first the plan, then the wall and then the cells, so that
 * each of these goes on in few pages of memory. */
static void build_row(int y){
  int line = (y & (TEXTURE_W - 1)) << 8;           /* a texture's row */
  int width = land->width << TILE_SHIFT;
  int knots = land->width << 1;
  int inside = y >= WORLD_RIM && y < world->height - WORLD_RIM;
  unsigned short* out = world_wall + (y << WORLD_SHIFT);
  noise_row(desk.rough, y, 11, 4, 0);
  noise_row(desk.lean, y, 77, 2, 4);
  for (int knot = 0; knot <= knots; knot++) desk.lean[knot] = (desk.lean[knot] - 60000) >> 9;
  plan_row(y);
  for (int knot = 0; knot < knots; knot++, out += 8){
    int slot = desk.slot[knot];
    if (!slot || slot == MANY) land->holes[(y >> TILE_SHIFT << 3) + (knot >> 5)] |= 1u << (knot & 31);
    if (!slot) clear_run(out);
    else if (slot == MANY) wall_run(knot, y, out);
    else {
      land_paint(out, desk.wall_pixel[slot] + line + ((knot & 31) << 3), desk.wall + ((slot - TEX_WALL) << 8));
      if (desk.shining[slot]) land->shines[y >> TILE_SHIFT] = 1;
    }
  }
  for (int x = width; x < WORLD_W; x++) *out++ = 1;
  /* The rim, and what is beyond a map that is not as wide as the world. */
  out = world_cells + (y << WORLD_SHIFT);
  for (int x = 0; x < WORLD_W; x++){
    if (x == WORLD_RIM && inside) x = num_min(width, WORLD_W - WORLD_RIM);
    out[x] = CELL(BEDROCK, COL_EDGE);
  }
  if (!inside) return;
  for (int knot = WORLD_RIM >> 3; knot < num_min(knots, (WORLD_W - WORLD_RIM) >> 3); knot++){
    int mat = desk.mat[knot];
    int how = desk.how[knot];
    if (how == RUN_OPEN){
      clear_run(out + (knot << 3));
      continue;
    }
    if (how == RUN_MIXED) build_run(knot, y, out + (knot << 3));
    else {
      if (!desk.known[mat]) know(mat);
      land_paint(out + (knot << 3), desk.pixel[mat] + line + ((knot & 31) << 3), desk.cells + (mat << 8));
    }
  }
}

void land_rows(int row){
  if (desk.built != land->built) clear_desk();
  for (int col = -1; col <= MAP_W; col++){
    desk.above[col + 1] = ground(col, row - 1);
    desk.here[col + 1] = ground(col, row);
    desk.below[col + 1] = ground(col, row + 1);
  }
  for (int col = 0; col < MAP_W; col++){
    desk.grid[col] = land_char(col, row);
    desk.kind[col] = kind_of[desk.grid[col]];
    desk.hangs[col] = kind_of[land_char(col, row - 1)] == IS_THIN || kind_of[land_char(col, row + 1)] == IS_THIN;
  }
  for (int y = row << TILE_SHIFT; y < (row + 1) << TILE_SHIFT; y++) build_row(y);
}

/* Is there no hole in the wall in these 8 cells? Looks at two colours at a time. */
static int is_whole(unsigned short* at){
  unsigned* pair = (unsigned*)at;
  for (int i = 0; i < 4; i++) if ((pair[i] - 0x10001u) & ~pair[i] & 0x80008000u) return 0;
  return 1;
}

/* Colour what is beside a hole in 8 cells of natural wall. */
static void rim_run(unsigned short* at){
  if (is_whole(at) && is_whole(at - 2 * WORLD_W) && is_whole(at + 2 * WORLD_W) && at[-2] && at[9]) return;
  for (int i = 0; i < 8; i++, at++){
    if (!*at) continue;
    if (!at[-WORLD_W]) *at = COL_RIM + RIM_UP;
    else if (!at[WORLD_W]) *at = COL_RIM + RIM_DOWN;
    else if (!at[-1]) *at = COL_RIM + RIM_LEFT;
    else if (!at[1]) *at = COL_RIM + RIM_RIGHT;
    else if (!at[-2 * WORLD_W] || !at[2 * WORLD_W] || !at[-2] || !at[2]) *at = COL_RIM + RIM_BEHIND;
  }
}

/* The ground is known by its edges: there it is lighter than the picture that it is cut from, or in the dark
 * nobody could tell it from the wall behind it. By this much, 64 for twice as bright. */
#define EDGE_STEP 40
#define EDGE_LEAST 250               /* what it is on the average of the three at least, or coal would have none to be seen */
#define EDGE_FAR 1000000             /* more than any two colours differ */

/* A field of a tone as a number. */
#define FIELD(tone, at) ((int)((tone) >> (at) & 1023))

/* The painted colour of this stratum that is most like the given one made lighter by EDGE_STEP, among those that
 * do the same to light. */
static int lighter(int col){
  if (desk.lighter[col]) return desk.lighter[col];
  unsigned* tones = land->look->tone;
  unsigned tone = tones[col];
  int r = FIELD(tone, 20);
  int g = FIELD(tone, 10);
  int b = FIELD(tone, 0);
  int more = num_max(EDGE_STEP, EDGE_LEAST - (r + g + b) / 3);
  r += more;
  g += more;
  b += more;
  int best = col;
  int least = EDGE_FAR;
  for (int i = COL_OWN; i < COLOURS; i++){
    unsigned t = tones[i];
    if ((t ^ tone) & ~0x3FFFFFFF || world_gives[i] != world_gives[col]) continue;
    int dr = FIELD(t, 20) - r;
    int dg = FIELD(t, 10) - g;
    int db = FIELD(t, 0) - b;
    int off = dr * dr + dg * dg + db * db;
    if (off >= least) continue;
    least = off;
    best = i;
  }
  desk.lighter[col] = best;
  return best;
}

/* The two cells of a word: a bit for each, 6 and 22, that is set if it is firm. */
#define FIRM_BITS 0x400040u
#define FIRM_PAIR(pair) (((pair) & 0x3F003Fu) + (64 - LIQUID_END) * 0x10001u & FIRM_BITS)

/* Lighten a cell at an edge of rock, earth, coal or masonry, so many times. */
static void edge(unsigned short* at, int times){
  int mat = CELL_MAT(*at);
  if (mat != ROCK && mat != HARDROCK && mat != DIRT && mat != COAL && mat != BRICK) return;
  int col = CELL_COL(*at);
  while (times-- > 0) col = lighter(col);
  *at = CELL(mat, col);
}

/* The edges of the ground in a row of cells, two cells at a time. */
static void edge_row(int y){
  unsigned* at = (unsigned*)(world_cells + (y << WORLD_SHIFT));
  unsigned last = FIRM_BITS;
  unsigned here = FIRM_BITS;
  for (int i = 0; i < WORLD_W / 2 - 1; i++, at++){
    unsigned next = FIRM_PAIR(at[1]);
    if (here){
      unsigned above = FIRM_PAIR(at[-WORLD_W / 2]);
      unsigned top = here & ~above;
      unsigned any = here & ~(above & FIRM_PAIR(at[WORLD_W / 2]) & (here >> 16 | next << 16) & (here << 16 | last >> 16));
      if (any & 0xFFFF) edge((unsigned short*)at, top & 0xFFFF ? 2 : 1);
      if (any >> 16) edge((unsigned short*)at + 1, top >> 16 ? 2 : 1);
    }
    last = here;
    here = next;
  }
}

void land_rims(int row){
  if (row == 0 || row >= land->height - 1) return;              /* nobody sees the rim of the world */
  for (int y = row << TILE_SHIFT; y < (row + 1) << TILE_SHIFT; y++) edge_row(y);
  for (int i = 0; i < 8; i++){
    unsigned* near = land->holes + (row << 3) + i;
    unsigned holes = near[-8] | near[0] | near[8];
    if (i > 0) holes |= (near[-9] | near[-1] | near[7]) >> 31;
    if (i < 7) holes |= (near[-7] | near[1] | near[9]) << 31;
    holes |= holes << 1 | holes >> 1;
    for (int knot = i << 5; holes; knot++, holes >>= 1){
      int back = land->plan[row * MAP_W + (knot >> 1)] >> 8;
      if (!(holes & 1) || back == ',' || back == ';') continue;
      for (int y = row << TILE_SHIFT; y < (row + 1) << TILE_SHIFT; y++) rim_run(world_wall + (y << WORLD_SHIFT) + (knot << 3));
    }
  }
}

/* Wake what can move in a row of cells: two cells at a time, for each of which a
 * bit is set if its material is neither AIR nor from LOOSE_END on. */
static void wake_row(int y){
  unsigned* pair = (unsigned*)(world_cells + (y << WORLD_SHIFT));
  unsigned* out = world_wake[world->now] + (y << WAKE_SHIFT);
  for (int i = 0; i < WAKE_W; i++){
    unsigned bits = 0;
    for (int k = 0; k < 32; k += 2){
      unsigned mats = *pair++ & 0x3F003Fu;
      if (!mats) continue;
      unsigned loose = mats + 0x3F003Fu & ~(mats + (64 - LOOSE_END) * 0x10001u) & 0x400040u;
      if (loose) bits |= (loose >> 6 & 1 | loose >> 21 & 2) << k;
    }
    *out++ |= bits;
  }
}

/* Whatever can move is woken once, so that liquids level out and loose ground
 * settles the first time it is seen. */
void land_finish(int row){
  int y = row << TILE_SHIFT;
  for (int x = 0; land->edge && x < WORLD_W; x++) if (is_edge(x, y) && CELL_MAT(world_at(x, y)) == METAL) world_put(x, y, CELL(METAL, land->edge));
  for (int i = 0; i < TILE; i++) wake_row(y + i);
  if (land->shines[row]) world_sum_wall(y, y + TILE);
  world_sum(0, y, WORLD_W, y + TILE);
}

int land_floor(int x, int y){
  while (y < world->height - WORLD_RIM && !IS_FIRM(CELL_MAT(world_at(x, y)))) y++;
  return y;
}

void land_stamp(struct Stamp* s, int px, int py, int how){
  int mirror = how & STAMP_MIRROR;
  unsigned short* cells = s->cells ? (unsigned short*)((char*)land->look + s->cells) : NULL;
  unsigned short* wall = s->wall ? (unsigned short*)((char*)land->look + s->wall) : NULL;
  int at = 0;
  for (int j = 0; j < s->h; j++){
    int y = py - s->h + j;
    for (int i = 0; i < s->w; i++, at++){
      int x = px + (mirror ? s->w - 1 - i : i);
      if (x < WORLD_RIM || y < WORLD_RIM || x >= WORLD_W - WORLD_RIM || y >= world->height - WORLD_RIM) continue;
      int behind = wall ? wall[at] : STAMP_LEAVE;
      if (cells && cells[at] != STAMP_LEAVE){
        if (!(how & STAMP_FLAT)) world_cells[(y << WORLD_SHIFT) + x] = cells[at] == STAMP_CLEAR ? 0 : cells[at];
        else if (cells[at] != STAMP_CLEAR) behind = CELL_COL(cells[at]);
      }
      if (behind == STAMP_LEAVE) continue;
      if (behind == STAMP_HOLE) behind = 0;
      world_wall[(y << WORLD_SHIFT) + x] = behind;
      if (BLOCK_SHINES(world_gives[behind])) land->shines[y >> TILE_SHIFT] = 1;
    }
  }
}

unsigned short* land_cells_of(int n, int* w, int* h){
  if (!land->look || n < 0 || n >= land->look->stamps) return NULL;
  struct Stamp* s = LOOK_STAMP(land->look, n);
  *w = s->w;
  *h = s->h;
  return s->cells ? (unsigned short*)((char*)land->look + s->cells) : NULL;
}
