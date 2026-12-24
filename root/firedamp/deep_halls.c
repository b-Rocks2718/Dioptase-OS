/* Makes the floors of the deep shaft; see deep.h. Main process.
 *
 * A floor is a grid of places, 18 x 14 characters each. Every place gets a hall,
 * the halls are joined by tunnels like the branches of a tree with a few loops,
 * and what is far from the entrance is worth more. Then come pools, planks,
 * creatures, and last the props. Everything is drawn in the same characters as
 * the maps that were made by hand (land.h), so that all rules of those hold here.
 * The same shaft and floor always give the same halls. */
#include "plat.h"
#include "num.h"
#include "land.h"
#include "thing.h"
#include "game.h"
#include "deep.h"

#define PLACE_W 18
#define PLACE_H 14
#define RIM 3                        /* characters of rock around everything */
#define HALLS 30

/* Ways out of a hall. */
#define WAY_RIGHT 1
#define WAY_LEFT 2
#define WAY_DOWN 4
#define WAY_UP 8

/* A hall of the floor that is being made up. */
struct Hall {
  int x;                             /* its space: upper left corner and size, characters */
  int y;
  int w;
  int h;
  int kind;                          /* HALL_ */
  int role;                          /* DEEP_ of deep.h */
  int ways;
  int far;                           /* halls from the entrance; -1 not known yet */
  int door;                          /* the row in which its side tunnels begin */
};
#define HALL_CAVE 0
#define HALL_OPEN 1                  /* a cave whose wall is open to the far view */
#define HALL_ROOM 2                  /* built, with straight walls */
#define HALL_PIECE 3                 /* drawn by hand, below */

static struct Hall halls[HALLS];
static int across;                   /* places beside each other, and rows of them */
static int rows;
static int first;                    /* the halls where one comes in and goes on */
static int last;
static int promised;                 /* the hall for what was promised of this floor (descent.here.promise), or -1, */
static int promised_thing;           /* and what of it was put there first */
static struct DeepStyle* style;

/* ---- Dice that fall the same way for the same shaft ---- */

static unsigned dice_at;

/* Chance that hangs on nothing but the shaft and the floor: 0..n - 1. */
static int dice(int n){
  dice_at ^= dice_at << 13;
  dice_at ^= dice_at >> 17;
  dice_at ^= dice_at << 5;
  return (int)((dice_at >> 3) % (unsigned)n);
}

/* Chance in a hundred. */
static int luck(int percent){ return dice(100) < percent; }

/* ---- Drawing ---- */

#define OVER_ROCK 1                  /* what may be drawn over: natural ground, */
#define OVER_WALL 2                  /* what is built, */
#define OVER_SPACE 4                 /* space, */
#define OVER_ALL 15

/* What a character of the map is, as an OVER_ bit; 8 for all that must stay. */
static int kind_of(int c){
  if (c == '.' || c == ',' || c == ';' || c == ' ') return OVER_SPACE;
  if (c == '#' || c == 'H' || c == 'c' || c == 'd' || c == 'i' || c == 'b' || c == 's' || c == '%' || c == 'n' || c == 'q' || c == 'z') return OVER_ROCK;
  if (c == 'B' || c == 'W' || c == 'M' || c == 'I' || c == 'C' || c == 'O' || c == 'T' || c == 'X' || c == 'G') return OVER_WALL;
  return 8;
}

/* The character at a place, hard rock outside. */
static int at(int x, int y){
  if (x < 0 || y < 0 || x >= land->width || y >= land->height) return 'H';
  return land->grid[y * MAP_W + x];
}

/* Draw a character, if what is there may be drawn over. */
static void put(int x, int y, int c, int over){
  if (x < RIM || y < RIM || x >= land->width - RIM || y >= land->height - RIM) return;
  char* p = land->grid + y * MAP_W + x;
  if (kind_of(*p) & over) *p = c;
}

/* Fill a rectangle in the same way. */
static void box(int x, int y, int w, int h, int c, int over){
  for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) put(i, j, c, over);
}

/* An ellipse; its middle and radii in sixteenths of a character, at most 200. */
static void carve(int x, int y, int rx, int ry, int c, int over){
  for (int j = (y - ry) / 16 - 1; j <= (y + ry) / 16 + 1; j++){
    for (int i = (x - rx) / 16 - 1; i <= (x + rx) / 16 + 1; i++){
      int dx = i * 16 + 8 - x;
      int dy = j * 16 + 8 - y;
      if (num_abs(dx) > rx || num_abs(dy) > ry) continue;
      if (dx * dx * 256 / (rx * rx) + dy * dy * 256 / (ry * ry) <= 256) put(i, j, c, over);
    }
  }
}

/* A way from one character to another; r in sixteenths. */
static void dig(int x0, int y0, int x1, int y1, int r, int c){
  int n = num_max(num_max(num_abs(x1 - x0), num_abs(y1 - y0)) * 2, 1);
  for (int k = 0; k <= n; k++){
    int wide = r + dice(9) - 4;
    carve((x0 * n + (x1 - x0) * k) * 16 / n + 8, (y0 * n + (y1 - y0) * k) * 16 / n + 8, wide, wide, c, OVER_ROCK | OVER_WALL);
  }
}

/* Whether it is open space. */
static int is_space(int c){ return kind_of(c) == OVER_SPACE; }

/* Can one stand on it? */
static int is_ground(int c){ return kind_of(c) & (OVER_ROCK | OVER_WALL) || c == '=' || c == '-'; }

/* Whether it is a liquid. */
static int is_pool(int c){ return c == '~' || c == 'o' || c == 't' || c == 'a' || c == 'l' || c == 'g' || c == 'w'; }

/* ---- Things ---- */

/* Place something; x and y in sixteenths of a character. Returns it, or NULL if
 * there are too many. */
static struct Thing* thing(char* kind, int x, int y, char* word, int value, int more){
  if (land->things >= THINGS) return NULL;
  struct Thing* t = &land->thing[land->things++];
  for (int i = 0; i < 16; i++) t->kind[i] = 0;
  for (int i = 0; i < 16; i++) t->word[i] = 0;
  for (int i = 0; i < 15 && kind[i]; i++) t->kind[i] = kind[i];
  if (word) for (int i = 0; i < 15 && word[i]; i++) t->word[i] = word[i];
  t->x = x;
  t->y = y;
  t->value = value;
  t->more = more;
  return t;
}

/* The same in the middle of a character. */
static struct Thing* set(char* kind, int col, int row, char* word, int value, int more){
  return thing(kind, col * 16 + 8, row * 16 + 8, word, value, more);
}

/* Is something within so many characters? */
static int is_busy(int col, int row, int near){
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    if (num_abs(t->x / 16 - col) < near && num_abs(t->y / 16 - row) < 3) return 1;
  }
  return 0;
}

#define POOL_BELOW 4                 /* rows below the floor of a hall down to which its pools reach */

/* A place on the ground of a hall for something three characters wide and `tall`
 * high. Returns 0 if none is found. */
static int find_floor(struct Hall* h, int tall, int near, int* col, int* row){
  for (int tries = 0; tries < 60; tries++){
    int x = h->x + 1 + dice(num_max(h->w - 2, 1));
    int y = h->y + dice(h->h);
    if (!is_space(at(x, y))) continue;
    while (y < h->y + h->h + 2 && is_space(at(x, y + 1))) y++;
    if (!is_ground(at(x - 1, y + 1)) || !is_ground(at(x, y + 1)) || !is_ground(at(x + 1, y + 1))) continue;
    int free = 1;
    for (int j = 0; j < tall && free; j++) free = is_space(at(x - 1, y - j)) && is_space(at(x, y - j)) && is_space(at(x + 1, y - j));
    if (!free || is_busy(x, y, near)) continue;
    *col = x;
    *row = y;
    return 1;
  }
  return 0;
}

/* The same under its ceiling, with `deep` free characters below. */
static int find_roof(struct Hall* h, int deep, int near, int* col, int* row){
  for (int tries = 0; tries < 60; tries++){
    int x = h->x + 1 + dice(num_max(h->w - 2, 1));
    int y = h->y + dice(num_max(h->h / 2, 1));
    if (!is_space(at(x, y))) continue;
    while (y > h->y - 2 && is_space(at(x, y - 1))) y--;
    if (!is_ground(at(x, y - 1)) || at(x, y - 1) == '=' || at(x, y - 1) == '-') continue;
    int free = 1;
    for (int j = 1; j < deep && free; j++) free = is_space(at(x, y + j));
    if (!free || is_busy(x, y, near)) continue;
    *col = x;
    *row = y;
    return 1;
  }
  return 0;
}

/* The same in a pool of it that is three characters wide or more: just below the
 * surface. */
static int find_pool(struct Hall* h, int near, int* col, int* row){
  for (int tries = 0; tries < 60; tries++){
    int x = h->x + dice(h->w);
    for (int y = h->y; y < h->y + h->h + POOL_BELOW; y++){
      if (at(x, y) != style->pool) continue;
      if (at(x - 1, y) != style->pool || at(x + 1, y) != style->pool || is_busy(x, y, near)) break;
      *col = x;
      *row = y;
      return 1;
    }
  }
  return 0;
}

/* Somewhere in the open. */
static int find_air(struct Hall* h, int near, int* col, int* row){
  for (int tries = 0; tries < 60; tries++){
    int x = h->x + 1 + dice(num_max(h->w - 2, 1));
    int y = h->y + 1 + dice(num_max(h->h - 2, 1));
    if (!is_space(at(x, y)) || !is_space(at(x - 1, y)) || !is_space(at(x + 1, y)) || !is_space(at(x, y - 1)) || !is_space(at(x, y + 1)) || is_busy(x, y, near)) continue;
    *col = x;
    *row = y;
    return 1;
  }
  return 0;
}

/* ---- Halls drawn by hand ---- */

/* 16 x 10 characters each. Besides those of a map: B , = ~ c become what the
 * stratum has instead, and
 *   1 2  a creature on the ground, one that hangs or flies     $  embers
 *   *    a lantern      !  a keg      &  a barrel      @  more embers, where it takes some trouble to get at them */
#define PIECE_W 16
#define PIECE_H 10
#define PIECES 47
static char* pieces[470] = {
  /* scaffold */
  "................",
  "...1........*...",
  "..=====...====..",
  "..|...|...|..|..",
  "..|...|...|..|..",
  "..|...|.1.|..|..",
  "..|..======..|..",
  "..|..|....|..|..",
  "..|..|.$&.|..|..",
  "..|..|....|..|..",
  /* wooden store */
  "................",
  "..WWWWWWWWWWWW..",
  "..W;;;;;;;;;;W..",
  "..W;$;;;;;;;;W..",
  "..W====;;;;;;W..",
  "..W;;;;;;;@;;W..",
  "..W;;;;;;====W..",
  "..;;;;1;;;;;;;..",
  "..;;!;;;;;!;;;..",
  "..WWWWWWWWWWWW..",
  /* a basin with a way around it */
  "................",
  "..2....*.....2..",
  "................",
  "................",
  "====........====",
  "####........####",
  "####........####",
  "####~~~~~~~~####",
  "####~~~~~~~~####",
  "####~~~~~~~~####",
  /* columns */
  ",,,,,,,,,,,,,,,,",
  ",,,,,,,*,,,,,,,,",
  ",,BB,,,,,,,,BB,,",
  ",,BB,,,,,,,,BB,,",
  ",,BB,,1,,,@,BB,,",
  ",,BBBBBBBBBBBB,,",
  ",,,,,,,,,,,,,,,,",
  ",,,,,,,,,,,,,,,,",
  ",,,,1,,,,,,,1,,,",
  "BBBBBBBBBBBBBBBB",
  /* teeth */
  "................",
  ".^^^........^^^.",
  ".###...2....###.",
  ".###........###.",
  "...............",
  ".......&&.......",
  "......====......",
  ".1..............",
  "####........####",
  "####^^^^^^^^####",
  /* there and back */
  "................",
  ".========.......",
  ".|......|.......",
  ".|......|....1..",
  ".......=========",
  ".......|.......|",
  ".......|..2....|",
  ".=========......",
  ".|..$....|......",
  ".|.......|......",
  /* islands */
  "''''''''''''''''",
  "'''2''''''''''''",
  "'''''####'''''''",
  "''''######''''2'",
  "''''''##''''''''",
  "''##''''''''''''",
  "'####''''####'''",
  "''##''''######''",
  "'''''1'''###''''",
  "################",
  /* fuel store */
  "BBBBBBBBBBBBBBBB",
  "B,,,,,,,,,,,,,,B",
  "B,,,,,,*,,,,,,,B",
  "B,,====,,,,,,,,B",
  "B,,|,,|,,,,,,,,B",
  ",,,|,,|,,1,,,,,,",
  ",,,|,,|,,,,,,,,,",
  "ccccccc,,,cccccc",
  "ccccccc,,,cccccc",
  "BBBBBBBBBBBBBBBB",
  /* sand held up by boards */
  "..############..",
  "..#ssssssssss#..",
  "..##ssssssss##..",
  "..###ssssss###..",
  "..####WWWW####..",
  "................",
  "...1............",
  "................",
  ".......$$.......",
  "################",
  /* a tank on a wooden floor */
  "..BBBBBBBBBBBB..",
  "..B~~~~~~~~~~B..",
  "..B~~~~~~~~~~B..",
  "..BBBWWWWWWBBB..",
  "................",
  "................",
  "...1........1...",
  ".....======.....",
  ".....|....|.....",
  ".....|.$..|.....",
  /* powder tower */
  ".......BB.......",
  "......B,,B......",
  "......B,,B......",
  "......B,,B......",
  "......B,,B......",
  "......B!!B......",
  ".....WWWWWW.....",
  "................",
  "..1..........1..",
  "################",
  /* balconies */
  ",,,,,,,,,,,,,,,,",
  "BBBB,,,,,,,,BBBB",
  ",,,,,,2,,,,,,,,,",
  ",,,,,,,,,,,,,,,,",
  ",1,,,,====,,,,1,",
  "=====,,,,,,=====",
  ",,,,,,,,,,,,,,,,",
  ",,,,,,,,,,,,,,,,",
  ",,,&,,,,,,,,&,,,",
  "BBBBBBBBBBBBBBBB",
  /* a cage of rock with something in it */
  "................",
  "...##########...",
  "..##dddddddd##..",
  "..#dd......dd#..",
  "..#d...@....d#..",
  "..#dd######dd#..",
  "..##dddddddd##..",
  "...##########...",
  ".1............1.",
  "################",
  /* a bridge and its shadow */
  "''''''''''''''''",
  "'''''2''''''''''",
  "''''''''''''''''",
  "'1''''''''''''1'",
  "================",
  "''|''''''''''|''",
  "''|'''''2''''|''",
  "##|''''''''''|##",
  "####''''''''####",
  "####^^^^^^^^####",
  /* cellar vaults */
  "BBBBBBBBBBBBBBBB",
  "B,,,B,,,,,,B,,,B",
  "B,$,B,,,,,,B,@,B",
  "B===B,,,,,,B===B",
  "B,,,,,,,,,,,,,,B",
  "B,,,,,,,,,,,,,,B",
  ",,,,,,BBBB,,,,,,",
  ",,,1,,B&&B,,1,,,",
  ",,,,,,,,,,,,,,,,",
  "BBBBBBBBBBBBBBBB",
  /* wrecked gallery */
  "################",
  "..W..........W..",
  "..W..*.......W..",
  "..W..........W..",
  "..W..%%......W..",
  "..W.%%%%...1.W..",
  "..W%%%%%%....W..",
  "................",
  "................",
  "################",
  /* the long drop */
  "####........####",
  "###..........###",
  "###===.......###",
  "###..........###",
  "###.......===###",
  "###..2.......###",
  "###====......###",
  "###..........###",
  "###......====###",
  "###..........###",
  /* two rooms, one above the other */
  "WWWWWWWWWWWWWWWW",
  "W;;;;;;;;;;;;;;W",
  "W;;1;;;;;;;*;;;W",
  "W;;;;;;;;;;;;;;W",
  "WWWWWWWWWW;;;WWW",
  "W;;;;;;;;;;;;;;W",
  "W;;;;;;;;;;;;;;W",
  ";;;;$;;;;;&;;;;;",
  ";;;;;;;1;;;;;;;;",
  "WWWWWWWWWWWWWWWW",
  /* a stove: coal behind brick, and a board over its mouth */
  "................",
  "................",
  "....BBBBBBBB....",
  "....BccccccB....",
  "....BccccccB....",
  "....BWWWWWWB....",
  "..2.........2...",
  "................",
  "......$..1......",
  "################",
  /* a dome full of gas */
  "######ffff######",
  "####ffffffff####",
  "###ffffffffff###",
  "###ffffffffff###",
  "##............##",
  "................",
  "...1...$....1...",
  "....======......",
  "................",
  "################",
  /* sodium over water */
  "................",
  "....yyy..yyy....",
  "...==========...",
  "................",
  "................",
  ".1............1.",
  "####........####",
  "####~~~~~~~~####",
  "####~~~~~~~~####",
  "################",
  /* candles */
  "................",
  "................",
  "..T....2...T....",
  "..T........T....",
  "..TT..T...TT....",
  "..TT..T...TT..T.",
  "..TT..TT..TT..T.",
  "1.TT..TT..TT.TT.",
  "..TT..TT..TT.TT1",
  "################",
  /* iron stages */
  "................",
  "--------........",
  "..........2.....",
  "....------------",
  "................",
  "------------....",
  "......1.........",
  "....------------",
  "..$.............",
  "################",
  /* a chimney of brick with something in it, and boards under that */
  "......BBBB......",
  "......B@.B......",
  "......B..B......",
  "......B..B......",
  "......BWWB......",
  "................",
  ".1............1.",
  "....==....==....",
  "................",
  "################",
  /* steps, and what is below them */
  "................",
  "................",
  ".............1..",
  "............####",
  "..........######",
  "........######..",
  "..2...######....",
  "....######......",
  "..######....$...",
  "################",
  /* vines */
  "################",
  "..v..v....v..v..",
  "..v..v....v..v..",
  "..v..2....v..v..",
  "..v.......v.....",
  "................",
  "................",
  "..1..........1..",
  "###..######..###",
  "###..######..###",
  /* a broken bridge */
  "................",
  "................",
  ".1..........1...",
  "======....======",
  "##|........|####",
  "##|...2....|####",
  "##............##",
  "##~~~~~~~~~~~~##",
  "##~~~~~~~~~~~~##",
  "################",
  /* iron chests with boards for a bottom */
  "................",
  "..MMMM....MMMM..",
  "..M..M....M..M..",
  "..M$.M....M.$M..",
  "..M..M....M..M..",
  "..MWWM....MWWM..",
  "................",
  ".....2..........",
  "..!....1.....!..",
  "################",
  /* a way up beside a cellar */
  "###....#########",
  "###....#########",
  "###....######...",
  "###....####.....",
  "###.2..###......",
  "###....###......",
  "###.........1...",
  "###.......######",
  "......##########",
  ".1....##########",
  /* crates */
  "................",
  "................",
  "......WW........",
  "...2..WW........",
  ".....WWWW....2..",
  ".....WWWW.......",
  "..WW.WWWW..WW...",
  "..WW.W&&W..WW...",
  ".1WWWW$.WWWWWW1.",
  "################",
  /* a diving bell */
  "................",
  "................",
  "####........####",
  "####~~~~~~~~####",
  "####~BBBBBB~####",
  "####~B.@..B~####",
  "####~B....B~####",
  "####~~~~~~~~####",
  "####~~~~~~~~####",
  "################",
  /* sand over a pit of thorns: the boards burn, and there is a floor */
  "###ssssssssss###",
  "###ssssssssss###",
  "####ssssssss####",
  "#####WWWWWW#####",
  "................",
  "................",
  ".1............1.",
  "####........####",
  "####........####",
  "####^^^^^^^^####",
  /* a chest in ice */
  "................",
  "....iiiiiiii....",
  "...iii....iii...",
  "...ii..@...ii...",
  "...iiiiiiiiii...",
  "....iiiiiiii....",
  "................",
  "..1..........1..",
  "................",
  "################",
  /* a trough of oil on boards */
  "................",
  "..BBBBBBBBBBBB..",
  "..BooooooooooB..",
  "..BooooooooooB..",
  "..BBBBBWWBBBBB..",
  "................",
  "................",
  ".1....====....1.",
  "......|..|......",
  "################",
  /* a cell with a chamber of powder in its wall, and coal that leads there */
  "################",
  "####......######",
  "####..@...pp####",
  "####......pp####",
  "###########cc###",
  "............c...",
  "............c...",
  ".1..............",
  "......1.........",
  "################",
  /* a tank on tallow, and what it could put out */
  "..MMMMMMMMMMMM..",
  "..M~~~~~~~~~~M..",
  "..M~~~~~~~~~~M..",
  "..MMMMTTTTMMMM..",
  "................",
  "................",
  ".1............1.",
  "####........####",
  "####llllllll####",
  "####llllllll####",
  /* a bell full of gas, with a chest on it */
  "......$.........",
  "...BBBBBBBBBB...",
  "...BffffffffB...",
  "...BffffffffB...",
  "...BffffffffB...",
  "................",
  "..2..........2..",
  "......====......",
  ".1....|..|....1.",
  "################",
  /* snow on a ledge of boards */
  "nnnnnnnn........",
  "nnnnnnnnn.......",
  "nnnnnnnnnW......",
  "WWWWWWWWWW......",
  "................",
  "................",
  "..1.........1...",
  "................",
  "....$...........",
  "################",
  /* combs of tallow */
  "................",
  "..TTTTTTTTTTTT..",
  "..T...T...T..T..",
  "..T.$.T.2.T..T..",
  "..TTTTTTTTTTTT..",
  "..T..T...T...T..",
  "..T..T.2.T.$.T..",
  "..TTTTTTTTTTTT..",
  "................",
  "################",
  /* a pool over a cellar, with earth between them */
  "................",
  ".1............1.",
  "####~~~~~~~~####",
  "####~~~~~~~~####",
  "####~~~~~~~~####",
  "######dddd######",
  "###..........###",
  "###..........###",
  "###....@.....###",
  "################",
  /* the ribs of something large */
  "................",
  "..2.............",
  "................",
  "...bb......bb...",
  "..b..b....b..b..",
  ".b....b..b....b.",
  "b......bb......b",
  "................",
  "...1....$...1...",
  "################",
  /* a lamp of glowing water in crystal */
  "................",
  ".....CCCCCC.....",
  "....CggggggC....",
  "...CggggggggC...",
  "...CggggggggC...",
  "....CggggggC....",
  ".....CCCCCC.....",
  "................",
  "..1..........1..",
  "################",
  /* kegs on boards, over everybody's heads */
  "................",
  "................",
  "...!..!..!..!...",
  "..============..",
  "..|..........|..",
  "..|..........|..",
  "..|..........|..",
  "..|....$.....|..",
  "..|.1......1.|..",
  "################",
  /* a bridge of ice over thorns */
  "................",
  "................",
  "................",
  ".1............1.",
  "###iiiiiiiiii###",
  "###..........###",
  "###..........###",
  "###..........###",
  "###^^^^^^^^^^###",
  "################",
  /* a loose roof on props */
  "################",
  "#%%%%%%%%%%%%%%#",
  "#%%%%%%%%%%%%%%#",
  "WWWWWWWWWWWWWWWW",
  "..|....||....|..",
  "..|....||....|..",
  "..|....||....|..",
  "..|.1..||..1.|..",
  "..|....||....|..",
  "################",
  /* tar */
  "................",
  "..2..........2..",
  "................",
  "................",
  "###....##....###",
  "###tttt##tttt###",
  "###tttt##tttt###",
  "###tttt##tttt###",
  "################",
  "################",
  /* bad air in a hollow, and a chest at the bottom of it */
  "................",
  "................",
  ".1............1.",
  "####........####",
  "####kkkkkkkk####",
  "####kkkkkkkk####",
  "####kkkkkkkk####",
  "####kkk@kkkk####",
  "################",
  "################"
};

/* Copy one of the halls that were drawn by hand, and place what its marks ask for. */
static void draw_piece(struct Hall* h, int n, int mirror){
  int inner = style->inner;
  for (int j = 0; j < PIECE_H; j++){
    char* line = pieces[n * PIECE_H + j];
    for (int i = 0; i < PIECE_W && line[i]; i++){
      int c = line[i];
      int x = h->x + (mirror ? PIECE_W - 1 - i : i);
      int y = h->y + j;
      int mark = 0;
      if (c == '1' || c == '2' || c == '$' || c == '*' || c == '!' || c == '&' || c == '@'){
        /* What stands there has the space of its neighbour around it. */
        mark = c;
        c = i > 0 ? line[i - 1] : line[i + 1];
        if (c == '1' || c == '2' || c == '$' || c == '&' || c == '!') c = i > 1 ? line[i - 2] : '.';
        if (c != ',' && c != ';' && c != '\'') c = '.';
      }
      if (c == ',') c = inner;
      if (c == '\'') c = ' ';
      if (c == 'B') c = style->built;
      if (c == '=') c = style->floor;
      if (c == '~') c = style->pool;
      if (c == '^' && style->thin != '^' && luck(60)) c = style->thin;
      if (c == 'c') c = style->seams[0];
      put(x, y, c, OVER_ALL);
      if (mark == '*') thing("lantern", x * 16 + 8, h->y * 16 + 8, NULL, 2 + dice(3), 0);
      if (mark == '$') set("cache", x, y, NULL, 8 + dice(8) + deep_floor, 0);
      if (mark == '@') set("cache", x, y, NULL, 16 + dice(14) + deep_floor * 2, 0);
      if (mark == '!') set("keg", x, y, NULL, 0, 0);
      if (mark == '&') set("barrel", x, y, NULL, 0, 0);
      if (mark == '1') deep_creature(x, y, DWELLS_LOW, dice(1000));
      if (mark == '2') deep_creature(x, y, DWELLS_HIGH, dice(1000));
    }
  }
}

/* ---- The plan ---- */

/* The hall next to number i in a direction, or -1. */
static int beside(int i, int way){
  int col = i % across;
  int row = i / across;
  if (way == WAY_RIGHT) return col + 1 < across ? i + 1 : -1;
  if (way == WAY_LEFT) return col > 0 ? i - 1 : -1;
  if (way == WAY_DOWN) return row + 1 < rows ? i + across : -1;
  return row > 0 ? i - across : -1;
}

/* The opposite direction. */
static int turned(int way){ return way == WAY_RIGHT ? WAY_LEFT : way == WAY_LEFT ? WAY_RIGHT : way == WAY_DOWN ? WAY_UP : WAY_DOWN; }

/* Join the halls: from the newest one that still has a neighbour without a way,
 * mostly sideways, so that the way down, or up, is a long one. */
static void plan(void){
  static int path[HALLS];
  int count = across * rows;
  int deep = 1;
  int up = deep_mood == MOOD_CLIMB || deep_mood == MOOD_RISING;
  for (int i = 0; i < count; i++) halls[i].ways = 0;
  for (int i = 0; i < count; i++) halls[i].far = -1;
  first = dice(across) + (up ? count - across : 0);
  path[0] = first;
  halls[first].far = 0;
  while (deep > 0){
    int i = path[deep - 1];
    int ways[4];
    int n = 0;
    for (int w = 1; w <= 8; w <<= 1){
      int k = beside(i, w);
      if (k >= 0 && halls[k].far < 0) ways[n++] = w;
    }
    if (n == 0){
      deep--;
      continue;
    }
    int way = ways[dice(n)];
    if (way == (up ? WAY_UP : WAY_DOWN) && luck(45)) way = ways[dice(n)];
    int k = beside(i, way);
    halls[i].ways |= way;
    halls[k].ways |= turned(way);
    halls[k].far = halls[i].far + 1;
    path[deep++] = k;
  }
  /* A few loops, so that nobody has to go all the way back. */
  for (int i = 0; i < count; i++){
    int way = luck(50) ? WAY_RIGHT : WAY_DOWN;
    int k = beside(i, way);
    if (k < 0 || !luck(24)) continue;
    halls[i].ways |= way;
    halls[k].ways |= turned(way);
  }
  /* With those, how far is it? */
  for (int i = 0; i < count; i++) halls[i].far = i == first ? 0 : 999;
  for (int again = 1; again;){
    again = 0;
    for (int i = 0; i < count; i++){
      for (int w = 1; w <= 8; w <<= 1){
        int k = halls[i].ways & w ? beside(i, w) : -1;
        if (k < 0 || halls[k].far + 1 >= halls[i].far) continue;
        halls[i].far = halls[k].far + 1;
        again = 1;
      }
    }
  }
  /* On down from the farthest place of the lowest row, or of the highest. */
  last = up ? 0 : count - 1;
  for (int i = up ? 0 : count - across; i < (up ? across : count); i++) if (halls[i].far > halls[last].far) last = i;
}

/* Whether only one way leads to a hall that is neither the first nor the last. */
static int is_end(int i){
  int w = halls[i].ways;
  return (w & w - 1) == 0 && i != first && i != last;
}

/* What the halls are for: what lies at the end of a way is worth the way. */
static void give_roles(void){
  int count = across * rows;
  int ends = 0;
  for (int i = 0; i < count; i++) halls[i].role = i == first ? DEEP_ENTRANCE : i == last ? DEEP_LIFT : DEEP_NOTHING;
  for (int n = 0; n < count; n++){
    /* The farthest that has none yet. */
    int best = -1;
    for (int i = 0; i < count; i++) if (halls[i].role == DEEP_NOTHING && is_end(i) && (best < 0 || halls[i].far > halls[best].far)) best = i;
    if (best < 0) break;
    ends++;
    halls[best].role = ends == 1 ? DEEP_TAG : ends == 2 ? DEEP_SPRING : ends == 3 ? DEEP_BRAWL : luck(50) ? DEEP_HOARD : DEEP_NEST;
  }
  /* Without enough ends, something lies on the way. */
  if (ends < 1 || ends < 2){
    int role = ends < 1 ? DEEP_TAG : DEEP_SPRING;
    for (int tries = 0; tries < 40; tries++){
      int i = dice(count);
      if (halls[i].role != DEEP_NOTHING || halls[i].far < 2) continue;
      halls[i].role = role;
      if (role == DEEP_SPRING) break;
      role = DEEP_SPRING;
    }
  }
  /* What was promised is as far off as there is room for it. */
  promised = -1;
  if (descent.here.promise == DEEP_NOTHING) return;
  for (int i = 0; i < count; i++) if (halls[i].role == DEEP_NOTHING && (promised < 0 || halls[i].far > halls[promised].far)) promised = i;
  if (promised >= 0) halls[promised].role = descent.here.promise;
}

/* Decide what kind of hall it is, how large, and where in its place it lies. */
static void shape(int i){
  struct Hall* h = &halls[i];
  int x0 = RIM + i % across * PLACE_W;
  int y0 = RIM + i / across * PLACE_H;
  int k = dice(100);
  h->kind = k < 34 ? HALL_CAVE : k < 50 ? HALL_OPEN : k < 66 ? HALL_ROOM : HALL_PIECE;
  if (h->role == DEEP_ENTRANCE || h->role == DEEP_LIFT) h->kind = luck(50) ? HALL_CAVE : HALL_ROOM;
  if (h->role == DEEP_BRAWL) h->kind = HALL_ROOM;
  if (h->role == DEEP_SPRING && h->kind == HALL_PIECE) h->kind = HALL_OPEN;
  if (h->kind == HALL_PIECE){
    h->w = PIECE_W;
    h->h = PIECE_H;
    h->x = x0 + 1;
    h->y = y0 + 2;
  } else {
    h->w = 11 + dice(5);
    h->h = 6 + dice(4);
    if (h->role == DEEP_BRAWL){
      h->w = 15;
      h->h = 9;
    }
    h->x = x0 + 1 + dice(PLACE_W - 1 - h->w);
    h->y = y0 + 2 + dice(PLACE_H - 3 - h->h);
  }
  h->door = h->y + h->h - 2;
}

/* Ground that runs out as soon as there is a hole in it. */
static int is_loose(int c){ return c == 'z' || c == 'n' || c == 's' || c == '%' || c == 'q'; }

/* Veins of other ground, right across everything. Loose ground lies in pockets
 * instead: a whole vein of it would fill the hall below. Whoever can burrow finds more earth. */
#define EARTHY 55                    /* of 100 veins, for him */
static void veins(void){
  int digs = HAS_GIFT(GIFT_BURROW);
  int n = 4 + dice(4) + digs * 2;
  for (int k = 0; k < n; k++){
    int kinds = 0;
    while (style->seams[kinds]) kinds++;
    int c = style->seams[dice(kinds)];
    if (digs && luck(EARTHY)) c = 'd';
    int y = RIM + dice(land->height - RIM * 2);
    int x = dice(land->width / 2);
    int end = x + land->width / 3 + dice(land->width / 2);
    int slope = dice(7) - 3;
    int loose = is_loose(c);
    int r = loose ? 14 + dice(8) : 18 + dice(20);
    for (; x < end; x++){
      y = num_clamp(y, 2, land->height - 3);
      if (!loose || (end - x) % 9 < 3) carve(x * 16, y * 16 + dice(12), r, r * 3 / 4, c, OVER_ROCK);
      if (dice(8) < num_abs(slope)) y += slope > 0 ? 1 : -1;
      if (luck(6)) slope = dice(7) - 3;
    }
  }
}

/* Nothing may trickle into this hall. */
static void shore_up(struct Hall* h){
  for (int y = num_max(h->y - 5, 0); y < num_min(h->y + h->h + 1, land->height); y++)
    for (int x = num_max(h->x - 3, 0); x < num_min(h->x + h->w + 3, land->width); x++)
      if (is_loose(land->grid[y * MAP_W + x])) land->grid[y * MAP_W + x] = '#';
}

/* Dig a hall out, with floors, pillars or pools as its kind has them. */
static void build_hall(struct Hall* h){
  int mx = h->x * 16 + h->w * 8;
  int my = h->y * 16 + h->h * 8;
  if (h->kind == HALL_PIECE){
    draw_piece(h, dice(PIECES), luck(50));
    return;
  }
  if (h->kind == HALL_ROOM){
    /* Nobody climbs up walls of ice, so where the way goes on through the ceiling they are of brick. */
    int walls = style->built == 'I' && h->ways & WAY_UP ? 'B' : style->built;
    box(h->x - 1, h->y - 1, h->w + 2, h->h + 2, walls, OVER_ALL);
    box(h->x, h->y, h->w, h->h, style->inner, OVER_ALL);
    if (h->role == DEEP_BRAWL){
      box(h->x + 2, h->y + 4, 4, 1, style->floor, OVER_ALL);
      box(h->x + h->w - 6, h->y + 4, 4, 1, style->floor, OVER_ALL);
    } else if (h->h > 7 && luck(70)){
      int w = 4 + dice(5);
      int x = h->x + (luck(50) ? 0 : h->w - w);
      box(x, h->y + h->h / 2, w, 1, style->floor, OVER_ALL);
    }
    return;
  }
  int c = h->kind == HALL_OPEN ? ' ' : '.';
  carve(mx, my, h->w * 8, h->h * 8, c, OVER_ALL);
  for (int k = 0; k < 2; k++){
    int rx = h->w * 3 + dice(h->w * 3);
    int ry = h->h * 3 + dice(h->h * 3);
    carve(mx - h->w * 8 + rx + dice(num_max(h->w * 16 - rx * 2, 1)), my - h->h * 8 + ry + dice(num_max(h->h * 16 - ry * 2, 1)), rx, ry, luck(75) ? c : '.', OVER_ROCK);
  }
  /* Something to stand on across it. */
  if (h->h > 6 && luck(60)){
    int w = 4 + dice(4);
    box(h->x + 1 + dice(num_max(h->w - w - 2, 1)), h->y + h->h / 2 + dice(2), w, 1, style->floor, OVER_SPACE);
  }
}

/* The way from one hall to its neighbour on the right, or below. */
/* Where a tunnel may begin in a hall. In column x, coming from below or from
 * above: the first free row; -1 if there is a pool, or nothing free at all. */
static int first_free(struct Hall* h, int x, int from_below){
  for (int j = 0; j < h->h; j++){
    int y = from_below ? h->y + h->h - 1 - j : h->y + j;
    int c = at(x, y);
    if (is_pool(c)) return -1;
    if (is_space(c)) return y;
  }
  return -1;
}

/* At one side: the lowest row on which one can walk in, and in *x the column where
 * it is free. What is drawn by hand may have rock or a basin below. */
static int side_door(struct Hall* h, int right, int* x){
  int edge = right ? h->x + h->w - 1 : h->x;
  int in = right ? -1 : 1;
  int row = h->door;
  if (h->kind == HALL_PIECE) for (row = h->y + h->h - 1; row > h->y + 1; row--) if (is_space(at(edge, row)) && is_space(at(edge, row - 1))) break;
  if (h->kind == HALL_PIECE) row = row > h->y + 1 ? row - 1 : h->door;
  for (int i = 0; i < h->w / 2; i++, edge += in) if (is_space(at(edge, row))) break;
  *x = edge;
  return row;
}

/* Dig a way between two neighbours, or down from a to b; or one that is full of earth. */
static void join(struct Hall* a, struct Hall* b, int down, int earth){
  int r = 26 + dice(10);
  int c = luck(20) ? ' ' : '.';
  if (earth) c = 'd';
  int xa;
  int xb;
  if (down){
    int ya = -1;
    int yb = -1;
    for (int tries = 0; tries < 30 && ya < 0; tries++) ya = first_free(a, xa = a->x + 2 + dice(a->w - 4), 1);
    for (int tries = 0; tries < 30 && yb < 0; tries++) yb = first_free(b, xb = b->x + 2 + dice(b->w - 4), 0);
    if (ya < 0) ya = a->y + a->h - 1;
    if (yb < 0) yb = b->y;
    int middle = (a->y + a->h - 1 + b->y) / 2;
    dig(xa, ya, xa, middle, r, c);
    dig(xa, middle, xb, middle, r, c);
    dig(xb, middle, xb, yb, r, c);
  } else {
    int ya = side_door(a, 1, &xa);
    int yb = side_door(b, 0, &xb);
    int middle = (a->x + a->w - 1 + b->x) / 2;
    dig(xa, ya, middle, ya, r, c);
    dig(middle, ya, middle, yb, r, c);
    dig(middle, yb, xb, yb, r, c);
  }
}

/* For who can burrow: earth where there is no way between two neighbours. Nobody shall leave a brawl like that. */
#define SHORT_CUTS 70                /* of 100 pairs of halls */
static void short_cuts(int count){
  for (int i = 0; i < count; i++){
    for (int way = WAY_RIGHT; way <= WAY_DOWN; way += WAY_DOWN - WAY_RIGHT){
      int k = beside(i, way);
      if (k < 0 || halls[i].ways & way || halls[i].role == DEEP_BRAWL || halls[k].role == DEEP_BRAWL || !luck(SHORT_CUTS)) continue;
      join(&halls[i], &halls[k], way == WAY_DOWN, 1);
    }
  }
}

/* Hollows in the ground, full of what this stratum is full of. */
static void pools(struct Hall* h){
  int wet = style->pools > 50;       /* water is what this stratum is about */
  int deep = deep_mood == MOOD_FLOOD ? 48 : (wet ? 34 : 22) + dice(18);
  int wide = h->w * (deep_mood == MOOD_FLOOD ? 7 : 3 + wet + dice(3));
  int x = h->x * 16 + h->w * 8 + dice(48) - 24;
  int floor = h->y + h->h;
  while (floor > h->y && !is_space(at(x / 16, floor - 1))) floor--;
  carve(x, floor * 16, wide, deep, style->pool, OVER_ROCK);
}

/* What is liquid stays only where it is held from below and from the sides. */
static void contain(void){
  for (int again = 1; again;){
    again = 0;
    for (int y = RIM; y < land->height - RIM; y++){
      for (int x = RIM; x < land->width - RIM; x++){
        int c = at(x, y);
        if (!is_pool(c)) continue;
        int l = at(x - 1, y);
        int r = at(x + 1, y);
        int b = at(x, y + 1);
        if ((is_pool(l) || (is_ground(l) && l != '=' && l != '-')) && (is_pool(r) || (is_ground(r) && r != '=' && r != '-')) && (is_pool(b) || (is_ground(b) && b != '=' && b != '-'))) continue;
        land->grid[y * MAP_W + x] = '#';
        again = 1;
      }
    }
  }
}

/* Can Wick get through here? What burns away counts, what eats him does not. */
static int is_way(int c){
  return is_space(c) || c == '~' || c == 'g' || c == 'o' || c == '|' || c == 'f' || c == 'k' || c == 'm' || c == 'u' || c == 'h' || c == 'x' || c == 'v';
}

/* Whether he fits in at a place: easily, where all four characters of which p is the upper left one are open, or in a gap
 * of one, which is as wide as he is long. There he also takes the time to burn a wall of wood down. */
static int fits(int p, int easily){
  if (p <= MAP_W || p >= MAP_W * (MAP_H - 1) - 1) return 0;
  char* g = land->grid + p;
  return easily ? is_way(g[0]) && is_way(g[1]) && is_way(g[MAP_W]) && is_way(g[MAP_W + 1]) : is_way(g[0]) || g[0] == 'W';
}

/* For flood: which characters of the map it has been to, and those it still has to go on from. */
static char* seen;
static short* queue;

int deep_halls_init(void){
  seen = (char*)plat_shared_pages(MAP_W * MAP_H);
  queue = (short*)plat_shared_pages(MAP_W * MAP_H * 2);
  return seen && queue ? 0 : -1;
}

/* Mark in `seen` everywhere that he can get to from a place of the map. */
static void flood(int col, int row, int easily){
  int head = 0;
  int tail = 0;
  int from = row * MAP_W + col;
  for (int i = 0; i < MAP_W * MAP_H; i++) seen[i] = 0;
  for (int i = 0; i < 4; i++){
    int p = from - (i & 1) - (i & 2 ? MAP_W : 0);
    if (!fits(p, easily)) continue;
    seen[p] = 1;
    queue[tail++] = p;
  }
  while (head < tail){
    int p = queue[head++];
    for (int w = 0; w < 4; w++){
      int q = p + (w == 0 ? 1 : w == 1 ? -1 : w == 2 ? MAP_W : -MAP_W);
      if (seen[q] || !fits(q, easily)) continue;
      seen[q] = 1;
      queue[tail++] = q;
    }
  }
}

/* Whether such a flood has got to a thing. */
static int is_reached(struct Thing* t){
  int p = t->y / TILE * MAP_W + t->x / TILE;
  return seen[p] || seen[p - 1] || seen[p - MAP_W] || seen[p - MAP_W - 1];
}

int deep_whole(void){
  int x;
  int y;
  int lift = thing_find("lift", -1, &x, &y);
  if (lift < 0 || thing_find("start", -1, &x, &y) < 0) return 0;
  flood(x / TILE, y / TILE, 1);
  if (!is_reached(&land->thing[lift])) return 0;
  flood(x / TILE, y / TILE, 0);
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    if ((i == promised_thing || thing_same(t->kind, "offer") || thing_same(t->kind, "spring")) && !is_reached(t)) return 0;
  }
  return 1;
}

/* ---- What is in it ---- */

/* Light, kegs, gas and thorns for a hall. */
static void furnish(struct Hall* h){
  int x;
  int y;
  /* Light, but not everywhere. */
  if (h->kind != HALL_PIECE && deep_mood != MOOD_DARK && luck(h->role == DEEP_NOTHING ? 62 : 90) && find_roof(h, 4, 4, &x, &y)) set("lantern", x, y, NULL, 2 + dice(num_max(h->h - 5, 1)), 0);
  if (luck(deep_mood == MOOD_POWDER ? 70 : 16)) for (int n = 1 + dice(3); n > 0; n--) if (find_floor(h, 2, 2, &x, &y)) set(deep_mood == MOOD_POWDER || luck(35) ? "keg" : "barrel", x, y, NULL, 0, 0);
  if (h->kind == HALL_CAVE && style->gas && luck(deep_mood == MOOD_GAS ? 80 : 14)){
    /* It gathers under the roof, or in the hollows. */
    int heavy = style->gas == 'k' || style->gas == 'u';
    int top = heavy ? h->y + h->h - 2 : h->y;
    for (int j = top; j < top + 2; j++) for (int i = h->x; i < h->x + h->w; i++) if (at(i, j) == '.') put(i, j, style->gas, OVER_SPACE);
  }
  /* Thorns: on the ground between two places to stand, or above. */
  if (h->kind != HALL_PIECE && h->role == DEEP_NOTHING && luck(16 + num_min(deep_floor * 2, 24))){
    int from = h->x + 3 + dice(num_max(h->w - 8, 1));
    int above = luck(35);
    for (int i = from; i < from + 2 + dice(3); i++){
      int j = above ? h->y : h->y + h->h;
      if (above) while (j < h->y + h->h && !is_space(at(i, j))) j++;
      else while (j > h->y && !is_space(at(i, j))) j--;
      if (is_space(at(i, j)) && is_ground(at(i, j + (above ? -1 : 1)))) put(i, j, style->thin, OVER_SPACE);
    }
  }
}

#define HOARD 2                      /* caches in a hoard, */
#define HOARD_PROMISED 3             /* and in one that was told of; there are more embers in each of those */
/* Place what a hall is for: the cage, the lift, an offer, a spring, a brawl. */
static void fill_role(struct Hall* h){
  int x;
  int y;
  int mx = h->x + h->w / 2;
  int told = promised >= 0 && h == &halls[promised];
  if (told) promised_thing = land->things;
  if (h->role == DEEP_ENTRANCE){
    if (!find_floor(h, 3, 4, &x, &y)){
      x = mx;
      y = h->y + h->h - 1;
    }
    set("start", x, y, NULL, 0, 0);
    set("cage", x, y, NULL, 0, 0);
  } else if (h->role == DEEP_LIFT){
    if (!find_floor(h, 3, 4, &x, &y)){
      x = mx;
      y = h->y + h->h - 1;
    }
    set("lift", x, y, NULL, 0, 0);
  } else if (h->role == DEEP_TAG && find_floor(h, 4, 4, &x, &y)) set("offer", x, y, NULL, 0, 0);
  else if (h->role == DEEP_SPRING && find_floor(h, 3, 4, &x, &y)) set("spring", x, y, NULL, 0, 0);
  else if (h->role == DEEP_HOARD)
    for (int n = 0; n < (told ? HOARD_PROMISED : HOARD); n++) if (find_floor(h, 2, 3, &x, &y)) set("cache", x, y, NULL, (told ? 22 : 14) + dice(12) + deep_floor * 2, 0);
  /* There was no room for it. */
  if (told && land->things < promised_thing + (h->role == DEEP_HOARD ? HOARD : 1)) promised_thing = -1;
  if (h->role == DEEP_NEST){
    if (find_air(h, 4, &x, &y)) deep_nest(x, y, dice(1000));
    if (find_floor(h, 2, 3, &x, &y)) set("cache", x, y, NULL, 20 + dice(12) + deep_floor * 2, 0);
  }
  if (h->role == DEEP_BRAWL){
    set("brawl", h->x, h->y, NULL, h->w, h->h);
    if (h->ways & WAY_RIGHT) set("bars", h->x + h->w, h->door, NULL, 0, 0);
    if (h->ways & WAY_LEFT) set("bars", h->x - 1, h->door, NULL, 0, 0);
    int waves = 2 + (deep_floor > 5);
    for (int w = 1; w <= waves; w++)
      for (int n = 0; n < 1 + w + num_min(deep_floor / 4, 2); n++) if (find_air(h, 2, &x, &y)) deep_wave(x, y, w, dice(1000));
  }
}

/* Nobody waits right beside the lift, and few in its hall: the last steps are not the place for an ambush. */
#define LIFT_FREE 5                  /* characters to each side */
#define LIFT_GUARDS 9                /* one more in that hall every so many floors */

/* Creatures, by how much the floor can afford. */
static void populate(int count){
  int lift = 0;
  int guards = 0;
  thing_find("lift", -1, &lift, &guards);
  guards = deep_floor / LIFT_GUARDS + 1;
  int budget = 5 + deep_floor * 3 / 2 + count / 2;
  if (deep_mood == MOOD_CROWD) budget = budget * 9 / 5;
  if (deep_mood == MOOD_QUIET) budget /= 3;
  int x;
  int y;
  if (deep_dwells(DWELLS_WET))
    for (int i = 0; i < count; i++)
      if (luck(deep_mood == MOOD_QUIET ? 30 : 75) && find_pool(&halls[i], 2, &x, &y)) budget -= deep_creature(x, y, DWELLS_WET, dice(1000));
  for (int tries = 0; tries < 200 && budget > 0; tries++){
    struct Hall* h = &halls[dice(count)];
    if (h->role == DEEP_ENTRANCE || h->role == DEEP_BRAWL || h->role == DEEP_SPRING) continue;
    int where = luck(40) ? DWELLS_HIGH : DWELLS_LOW;
    if (where == DWELLS_HIGH ? !find_roof(h, 3, 3, &x, &y) : !find_floor(h, 2, 3, &x, &y)) continue;
    if (h->role == DEEP_LIFT && (num_abs(x - lift / TILE) < LIFT_FREE || guards-- <= 0)) continue;
    budget -= deep_creature(x, y, where, dice(1000));
  }
}

/* Props wherever there is room, like Map.dress in tools/mapkit.py. */
static char* clutter[8] = {"clutter-a", "clutter-b", "clutter-c", "clutter-d", "clutter-e", "clutter-f", "clutter-g", "clutter-h"};
static char* hangings[4] = {"hang-a", "hang-b", "hang-c", "hang-d"};
static char* decors[15] = {"decor-a", "decor-b", "decor-c", "decor-d", "decor-e", "decor-f", "decor-g", "decor-h", "decor-i", "decor-j", "decor-k", "decor-l", "decor-m", "decor-n", "decor-o"};
static char* features[4] = {"feature-a", "feature-b", "feature-c", "arch"};

/* Whether there is nothing but wall behind a rectangle around a place: no ground, no
 * hole. */
static int all_wall(int x, int y, int half_w, int half_h){
  for (int j = -half_h; j <= half_h; j++) for (int i = -half_w; i <= half_w; i++) if (!is_space(at(x + i, y + j)) || at(x + i, y + j) == ' ') return 0;
  return 1;
}

/* Would something solid here stand in a doorway, or close a hall together with
 * what stands or hangs in the same column already? */
static int is_in_the_way(struct Hall* h, int x){
  if ((h->ways & WAY_LEFT && x < h->x + 4) || (h->ways & WAY_RIGHT && x > h->x + h->w - 5)) return 1;
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    if (!thing_same(t->kind, "stamp") && !thing_same(t->kind, "stampm") && !thing_same(t->kind, "hang")) continue;
    if (t->y / TILE >= h->y - 2 && t->y / TILE < h->y + h->h + 3 && num_abs(t->x / TILE - x) < 5) return 1;
  }
  return 0;
}

/* Hang something on a wall. */
#define NICHE_BURNS 60               /* in how many of 100 niches */
static void hang_decor(int x, int y){
  int kinds = 0;
  while (style->decors[kinds]) kinds++;
  int c = style->decors[dice(kinds)];
  set("wall", x, y, decors[c - 'a'], 0, 0);
  if (c == style->niche && luck(NICHE_BURNS)) set("niche", x, y, NULL, 0, 0);
}

/* Props of the stratum, where they are in nobody's way. */
static void dress(int count){
  for (int i = 0; i < count; i++){
    struct Hall* h = &halls[i];
    int x;
    int y;
    /* One large thing behind it all. */
    if (h->kind != HALL_OPEN && luck(40)){
      for (int tries = 0; tries < 12; tries++){
        x = h->x + 4 + dice(num_max(h->w - 8, 1));
        y = h->y + 3 + dice(num_max(h->h - 6, 1));
        if (!all_wall(x, y, 4, 2) || is_busy(x, y, 7)) continue;
        set("wall", x, y, features[dice(4)], 0, 0);
        break;
      }
    }
    if (h->kind == HALL_ROOM && h->w > 11 && luck(60)){
      y = h->y + 2;
      for (x = h->x + 2; x < h->x + h->w - 1; x += 4) if (all_wall(x, y, 1, 1) && !is_busy(x, y, 3)) set("wall", x, y, "window", 0, 0);
    }
    for (int n = 1 + dice(3); n > 0; n--) if (find_floor(h, 5, 4, &x, &y) && !is_in_the_way(h, x)) set(luck(50) ? "stamp" : "stampm", x, y, clutter[dice(8)], 0, 0);
    if (luck(55) && find_roof(h, 6, 4, &x, &y) && !is_in_the_way(h, x)) set("hang", x, y, hangings[dice(4)], 0, 0);
    for (int tries = 0; tries < 9; tries++){
      x = h->x + 2 + dice(num_max(h->w - 4, 1));
      y = h->y + 1 + dice(num_max(h->h - 2, 1));
      if (all_wall(x, y, 2, 1) && !is_busy(x, y, 5)) hang_decor(x, y);
    }
  }
}

/* ---- */

/* Two floors in five are whole as they are thrown, and of those with high water one in four. */
#define THROWS 40

int deep_hall_count(void){ return across * rows; }

int deep_hall_at(int col, int row){
  for (int i = 0; i < across * rows; i++){
    struct Hall* h = &halls[i];
    if (col >= h->x && row >= h->y && col < h->x + h->w && row < h->y + h->h) return i;
  }
  return -1;
}

void deep_hall_middle(int hall, int* x, int* y){
  struct Hall* h = &halls[hall];
  *x = (h->x * 2 + h->w) * (TILE / 2);
  *y = (h->y * 2 + h->h) * (TILE / 2);
}

int deep_promised(void){ return promised_thing; }

void deep_halls(struct DeepStyle* s, unsigned seed){
  style = s;
  for (int again = 0; again < THROWS; again++){
    dice_at = (seed + again * 977u) * 2654435761u | 1;
    for (int i = 0; i < 5; i++) dice(2);
    across = 3 + (deep_floor > 2) + (deep_floor > 8);
    rows = 3 + (deep_floor > 5);
    int count = across * rows;
    land->width = RIM * 2 + across * PLACE_W;
    land->height = RIM * 2 + rows * PLACE_H;
    land->things = 0;
    land->said = 0;
    for (int i = 0; i < MAP_W * MAP_H; i++) land->grid[i] = 'H';
    for (int y = 1; y < land->height - 1; y++) for (int x = 1; x < land->width - 1; x++) land->grid[y * MAP_W + x] = '#';
    veins();
    plan();
    give_roles();
    for (int i = 0; i < count; i++) shape(i);
    for (int i = 0; i < count; i++) build_hall(&halls[i]);
    for (int i = 0; i < count; i++){
      if (halls[i].ways & WAY_RIGHT) join(&halls[i], &halls[beside(i, WAY_RIGHT)], 0, 0);
      if (halls[i].ways & WAY_DOWN) join(&halls[i], &halls[beside(i, WAY_DOWN)], 1, 0);
    }
    if (HAS_GIFT(GIFT_BURROW)) short_cuts(count);
    for (int i = 0; i < count; i++)
      if (halls[i].kind != HALL_PIECE && halls[i].kind != HALL_ROOM && halls[i].role != DEEP_ENTRANCE && halls[i].role != DEEP_LIFT && luck(deep_mood == MOOD_FLOOD ? 85 : style->pools)) pools(&halls[i]);
    contain();
    for (int i = 0; i < count; i++) if (halls[i].role == DEEP_ENTRANCE || halls[i].role == DEEP_LIFT) shore_up(&halls[i]);
    promised_thing = -1;
    for (int i = 0; i < count; i++) fill_role(&halls[i]);
    if (descent.here.promise != DEEP_NOTHING && promised_thing < 0) continue;
    for (int i = 0; i < count; i++) furnish(&halls[i]);
    populate(count);
    if (!deep_whole()) continue;
    dress(count);
    return;
  }
}
