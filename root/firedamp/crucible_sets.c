/* What the crucible can be filled with; see crucible.h. Main process.
 *
 * Every arrangement is drawn with a few shapes, in cells counted from the
 * picture's corner. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "land.h"
#include "game.h"
#include "crucible.h"

/* ---- Shapes ---- */

/* One cell of a material at a place of the picture, if that is inside the vessel. */
static void dot(int mat, int x, int y){
  if (!crucible_inside(x, y)) return;
  x += VESSEL_X;
  y += VESSEL_Y;
  world_put(x, y, mat ? land_cell(mat, x, y) : 0);
}

/* From x0, y0 up to, but not including, x1, y1. */
static void box(int mat, int x0, int y0, int x1, int y1){
  for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) dot(mat, x, y);
}

/* A round piece of it. */
static void disc(int mat, int cx, int cy, int r){
  for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) if (x * x + y * y <= r * r + r) dot(mat, cx + x, cy + y);
}

/* A line of thickness 1 (r 0), 3 (r 1) and so on. */
static void line(int mat, int x0, int y0, int x1, int y1, int r){
  int n = num_max(num_max(num_abs(x1 - x0), num_abs(y1 - y0)), 1);
  for (int i = 0; i <= n; i++){
    int x = x0 + (x1 - x0) * i / n;
    int y = y0 + (y1 - y0) * i / n;
    if (r) disc(mat, x, y, r);
    else dot(mat, x, y);
  }
}

/* What is around a place already burns. */
static void glow(int x, int y){
  for (int j = -2; j <= 2; j++)
    for (int i = -2; i <= 2; i++)
      if (CELL_MAT(world_at(VESSEL_X + x + i, VESSEL_Y + y + j)) == COAL) world_put(VESSEL_X + x + i, VESSEL_Y + y + j, CELL(COKE, FLAME_COL(HUE_CARBON, 7)));
}

/* A line that hangs through by `sag` in the middle. */
static void swag(int mat, int x0, int y0, int x1, int y1, int sag, int r){
  int px = x0;
  int py = y0;
  for (int i = 1; i <= 16; i++){
    int x = x0 + (x1 - x0) * i / 16;
    int y = y0 + (y1 - y0) * i / 16 + sag * i * (16 - i) / 64;
    line(mat, px, py, x, y, r);
    px = x;
    py = y;
  }
}

static unsigned dice;

/* Chance that is the same every time an arrangement is built: 0..n - 1. */
static int roll(int n){
  unsigned* at = &dice;              /* by its address, see NUMBERLESS in the Makefile */
  unsigned next = *at * 1664525u + 1013904223u;
  *at = next;
  return (int)((next >> 12) % (unsigned)n);
}

/* Ground with a wavy top: from column x0 to x1, the top going from y0 to y1, down to
 * `bottom`; rough is how wavy. */
static void ground(int mat, int x0, int y0, int x1, int y1, int bottom, int rough){
  int phase = roll(TURN);
  for (int x = x0; x < x1; x++){
    int wave = num_sin(phase + x * 19) * 2 + num_sin(phase * 3 + x * 47);
    int top = y0 + (y1 - y0) * (x - x0) / num_max(x1 - x0, 1) + (wave * rough >> 14);
    for (int y = top; y < bottom; y++) dot(mat, x, y);
  }
}

/* The first row from y on, going down, in which there is something at x. */
static int top_at(int x, int y){
  while (y < IN_FLOOR && CELL_MAT(world_at(VESSEL_X + x, VESSEL_Y + y)) == AIR) y++;
  return y;
}

/* ---- Things ---- */

/* A branch with smaller ones at its end, or with leaves. */
static void branch(int x, int y, int angle, int long_, int r){
  int x1 = x + (num_cos(angle) * long_ >> 12);
  int y1 = y + (num_sin(angle) * long_ >> 12);
  line(WOOD, x, y, x1, y1, r);
  if (long_ < 7){
    for (int i = 0; i < 22; i++){
      int a = roll(TURN);
      int d = roll(7);
      dot(i & 1 ? MOSS : VINE, x1 + (num_cos(a) * d >> 12), y1 + (num_sin(a) * d >> 12));
    }
    disc(MOSS, x1, y1, 2 + roll(3));
    return;
  }
  branch(x1, y1, angle - 70 - roll(90), long_ * (60 + roll(16)) / 100, num_max(r - 1, 0));
  branch(x1, y1, angle + 70 + roll(90), long_ * (60 + roll(16)) / 100, num_max(r - 1, 0));
  if (roll(3) == 0) branch(x1, y1, angle + roll(80) - 40, long_ * 6 / 10, num_max(r - 1, 0));
}

/* A tree about 2.6 times as high as its trunk is long. */
static void tree(int x, int y, int trunk){
  branch(x, y, TURN * 3 / 4 + roll(50) - 25, trunk, trunk > 16 ? 2 : 1);
  line(WOOD, x - 3, y + 1, x, y - 4, 1);
  line(WOOD, x + 3, y + 1, x, y - 4, 1);
}

/* A house of boards with a thatched roof; x is its left wall, y the ground. */
static void house(int x, int y, int w, int h, int chimney){
  box(WOOD, x, y - h, x + 2, y);
  box(WOOD, x + w - 2, y - h, x + w, y);
  box(WOOD, x, y - h, x + w, y - h + 2);
  if (h > 30) box(WOOD, x, y - h / 2, x + w - 12, y - h / 2 + 2);
  box(WOOD, x, y - 2, x + w, y);
  /* A door and windows: holes in the wall that is seen from the side are not to be
   * seen, so they are where one can look in. */
  for (int i = 0; i < w / 2 + 5; i++){
    line(VINE, x - 5 + i, y - h - i * 3 / 4, x - 5 + i, y - h - i * 3 / 4 + 3, 0);
    line(VINE, x + w + 4 - i, y - h - i * 3 / 4, x + w + 4 - i, y - h - i * 3 / 4 + 3, 0);
  }
  line(WOOD, x, y - h, x + w / 2, y - h - w * 3 / 8 + 1, 0);
  line(WOOD, x + w - 1, y - h, x + w / 2, y - h - w * 3 / 8 + 1, 0);
  if (chimney) box(BRICK, x + w * 3 / 4 - 2, y - h - w / 4 - 8, x + w * 3 / 4 + 3, y - h);
  /* A table and a stool. */
  box(WOOD, x + 6, y - 9, x + 17, y - 7);
  box(WOOD, x + 7, y - 7, x + 8, y - 2);
  box(WOOD, x + 15, y - 7, x + 16, y - 2);
}

/* A keg of something; x, y the middle of its foot. */
static void keg(int x, int y, int mat){
  for (int j = 0; j < 15; j++){
    int half = 5 + (j > 1 && j < 13) + (j > 3 && j < 11);
    for (int i = -half; i <= half; i++){
      int shell = i == -half || i == half || j == 0 || j == 14;
      dot(shell ? j == 3 || j == 11 ? METAL : WOOD : mat, x + i, y - 1 - j);
    }
  }
}

/* A glass with something in it: x, y the left end of its foot, `full` cells high. */
static void beaker(int x, int y, int w, int h, int mat, int full){
  box(GLASS, x, y - h, x + 2, y);
  box(GLASS, x + w - 2, y - h, x + w, y);
  box(GLASS, x, y - 2, x + w, y);
  dot(GLASS, x - 1, y - h);
  dot(GLASS, x + w, y - h);
  if (mat) box(mat, x + 2, y - 2 - full, x + w - 2, y - 2);
}

/* A timber frame in a gallery: x its left post. */
static void props(int x, int y, int w, int h){
  box(WOOD, x, y - h, x + 3, y);
  box(WOOD, x + w - 3, y - h, x + w, y);
  box(WOOD, x - 3, y - h - 3, x + w + 3, y - h);
}

/* ---- The arrangements ---- */

/* A table with a great candle, two smaller ones, and a glass of oil. */
static void candle(void){
  box(WOOD, 36, 156, 284, 163);
  box(WOOD, 52, 163, 60, 186);
  box(WOOD, 260, 163, 268, 186);
  /* The great one, on its plate. */
  box(METAL, 126, 152, 194, 156);
  box(METAL, 124, 149, 128, 153);
  box(METAL, 192, 149, 196, 153);
  for (int y = 64; y < 152; y++) box(TALLOW, 142 - (y > 140) * 3 - (y > 146) * 3, y, 178 + (y > 140) * 3 + (y > 146) * 3, y + 1);
  for (int i = 0; i < 9; i++){
    int x = 143 + i * 4;
    box(TALLOW, x, 62 - roll(3), x + 3, 66);
    if (i == 0 || i == 8 || i == 3) box(TALLOW, i == 0 ? 139 : i == 8 ? 178 : x, 70, (i == 0 ? 139 : i == 8 ? 178 : x) + 3, 84 + roll(30));
  }
  /* A wick of coal: it glows for a long time, and slowly goes down with what it
   * melts. */
  line(COAL, 160, 56, 160, 146, 1);
  glow(160, 57);
  /* Smaller ones on books. */
  box(BRICK, 62, 150, 98, 156);
  box(BONE, 64, 145, 96, 150);
  box(WOOD, 66, 141, 94, 145);
  box(TALLOW, 74, 108, 86, 141);
  line(COAL, 80, 103, 80, 138, 0);
  box(TALLOW, 218, 132, 228, 156);
  line(COAL, 223, 127, 223, 153, 0);
  beaker(238, 156, 28, 26, OIL, 14);
  line(ROPE, 252, 136, 252, 150, 0);
}

/* A mountain full of lava with snow on one side. */
static void volcano(void){
  /* The mountain, from its foot up. */
  for (int x = 70; x < 262; x++){
    int d = num_abs(x - 166);
    int top = 52 + d * 10 / 9 + (num_sin(x * 61) + num_sin(x * 113) >> 11);
    if (d < 10) top = 68;
    if (x > 146 && x < 160) top = num_max(top, 66);        /* here it runs over */
    int cap = top < 92 && x > 174 ? SNOW : ROCK;           /* on the left it has long since melted */
    for (int y = top; y < 186; y++) dot(y > top + 9 + (x & 3) ? ROCK : top < 92 ? cap : y < top + 4 ? DIRT : ROCK, x, y);
  }
  disc(LAVA, 166, 150, 24);
  line(LAVA, 166, 130, 166, 74, 4);
  crucible_tap(166, 58, LAVA, 0);
  /* The sea, and what lives on the shore. */
  ground(SAND, 10, 172, 84, 160, 186, 6);
  ground(SAND, 248, 160, 310, 174, 186, 6);
  for (int y = 146; y < 180; y++){
    for (int x = 10; x < 310; x++) if (CELL_MAT(world_at(VESSEL_X + x, VESSEL_Y + y)) == AIR && (x < 90 || x > 240)) dot(WATER, x, y);
  }
  tree(104, top_at(104, 60), 9);
  tree(118, top_at(118, 60), 7);
  tree(222, top_at(222, 60), 9);
  tree(236, top_at(236, 60), 8);
  /* A boat. */
  box(WOOD, 26, 140, 58, 143);
  box(WOOD, 29, 143, 55, 146);
  box(WOOD, 42, 116, 44, 140);
  for (int i = 0; i < 18; i++) box(WEB, 45, 118 + i, 46 + i, 119 + i);
}

/* Sand that takes its time. */
static void hourglass(void){
  box(WOOD, 88, 176, 232, 184);
  box(WOOD, 88, 12, 232, 20);
  box(WOOD, 92, 20, 97, 176);
  box(WOOD, 223, 20, 228, 176);
  box(METAL, 98, 20, 222, 23);
  box(METAL, 98, 173, 222, 176);
  for (int y = 23; y < 173; y++){
    int d = num_abs(y - 98);
    int half = d < 6 ? 3 : 3 + (d - 6) * (d - 6) / 70 + (d - 6) / 3;
    half = num_min(half, 56);
    box(GLASS, 160 - half - 3, y, 160 - half, y + 1);
    box(GLASS, 160 + half + 1, y, 160 + half + 4, y + 1);
    if (y > 34 && y < 97) for (int x = 160 - half; x <= 160 + half; x++) dot(y < 46 ? POWDER : y < 60 ? SALT : y < 74 ? COALDUST : SAND, x, y);
  }
  keg(40, 186, POWDER);
  keg(62, 186, POWDER);
  keg(51, 171, POWDER);
  keg(262, 186, OIL);
  keg(284, 186, OIL);
  /* What comes through at last touches this. */
  line(FUSE, 160, 170, 160, 175, 0);
}

/* Kegs in a cellar, of powder, oil and sodium, and a fuse that visits all of them. */
static void powder_store(void){
  ground(ROCK, 10, 60, 310, 40, 62, 8);
  box(ROCK, 10, 8, 310, 50);
  for (int f = 0; f < 3; f++){
    int y = 96 + f * 45;
    if (f < 2) box(WOOD, 20 + f * 22, y, 300 - f * 30, y + 4);
    for (int i = 0; i < 12; i++){
      int x = 34 + f * 24 + i * 21;
      if (x > 284 - f * 24 || roll(6) == 0) continue;
      keg(x, y, f == 1 && roll(3) == 0 ? OIL : f == 2 && roll(4) == 0 ? SODIUM : POWDER);
      if (roll(3) == 0 && f != 1) keg(x + 10, y - 15, POWDER);
    }
  }
  box(WOOD, 60, 100, 64, 141);
  box(WOOD, 250, 100, 254, 141);
  /* Somebody has thought of everything. */
  line(FUSE, 14, 184, 14, 70, 0);
  line(FUSE, 14, 95, 40, 95, 0);
  line(FUSE, 14, 140, 60, 140, 0);
  line(FUSE, 14, 185, 300, 185, 0);
  line(FUSE, 40, 95, 296, 95, 0);
}

/* Shelves with a jar of everything. */
static void apothecary(void){
  static unsigned char wares[14] = {WATER, OIL, ACID, GLOW, TAR, LAVA, WAX, SAND, SALT, POWDER, COALDUST, SNOW, SODIUM, GLOOM};
  int k = 0;
  for (int f = 0; f < 3; f++){
    int y = 62 + f * 58;
    box(WOOD, 16, y, 304, y + 4);
    for (int i = 0; i < 5; i++){
      int x = 26 + i * 56;
      int w = 36 + roll(8);
      int h = 26 + roll(12);
      int mat = k < 14 ? wares[(k * 5 + 3) % 14] : AIR;
      k++;
      if (mat == LAVA){
        /* Not even glass keeps this for long. */
        box(BRICK, x, y - h, x + 4, y);
        box(BRICK, x + w - 4, y - h, x + w, y);
        box(BRICK, x, y - 4, x + w, y);
        box(LAVA, x + 4, y - h + 8, x + w - 4, y - 4);
      } else beaker(x, y, w, h, mat, h - 8 - roll(6));
    }
  }
  box(WOOD, 13, 8, 17, 186);
  box(WOOD, 303, 8, 307, 186);
}

/* A mine cut open: a tower, three galleries between seams of coal, gas in one and water in another. */
static void mine(void){
  ground(DIRT, 10, 58, 310, 50, 72, 7);
  ground(ROCK, 10, 68, 310, 64, 186, 6);
  /* Seams of coal. */
  for (int s = 0; s < 3; s++){
    int y0 = 84 + s * 34;
    int slant = roll(16) - 8;
    for (int x = 10; x < 310; x++) box(COAL, x, y0 + slant * x / 160 + (num_sin(x * 17 + s * 300) >> 10), x + 1, y0 + 8 + slant * x / 160 + (num_sin(x * 23 + s * 200) >> 10));
  }
  /* The shaft and three galleries. */
  box(AIR, 146, 40, 166, 176);
  for (int s = 0; s < 3; s++){
    int y = 104 + s * 34;
    box(AIR, s == 1 ? 60 : 24, y - 18, s == 2 ? 200 : 292, y);
    for (int x = s == 1 ? 66 : 32; x < (s == 2 ? 176 : 270); x += 38) if (num_abs(x + 14 - 156) > 24) props(x, y, 26, 15);
  }
  box(WOOD, 143, 46, 146, 176);
  box(WOOD, 166, 46, 169, 176);
  box(AIR, 143, 86, 170, 104);
  box(AIR, 143, 120, 170, 138);
  box(AIR, 143, 154, 170, 172);
  /* Gas in the upper gallery, water in the lowest, and somebody's powder. */
  box(FIREDAMP, 24, 87, 60, 95);
  box(FIREDAMP, 200, 87, 292, 94);
  disc(AIR, 250, 74, 7);
  disc(FIREDAMP, 250, 74, 6);
  box(WATER, 24, 164, 142, 172);
  disc(LAVA, 262, 168, 14);
  keg(276, 138, POWDER);
  keg(262, 138, POWDER);
  keg(100, 138, POWDER);
  /* The tower over the shaft, a hut and a tree. */
  int y = top_at(130, 20);
  line(WOOD, 134, y, 152, 14, 1);
  line(WOOD, 178, y, 160, 14, 1);
  line(WOOD, 141, 36, 171, 36, 0);
  disc(METAL, 156, 14, 6);
  disc(AIR, 156, 14, 3);
  line(ROPE, 156, 20, 156, 120, 0);
  house(206, top_at(212, 20) + 2, 44, 24, 1);
  tree(70, top_at(70, 20) + 1, 12);
  tree(284, top_at(284, 20) + 1, 9);
}

/* One thing leads to another. To begin with, green fire at the fuse on the upper
 * left. */
static void machine(void){
  /* 1: the fuse lights a wire, which carries the green fire around a corner or two
   * to another fuse. */
  line(FUSE, 14, 26, 38, 26, 0);
  line(METAL, 39, 26, 39, 62, 0);
  line(METAL, 39, 62, 74, 62, 0);
  line(METAL, 74, 62, 74, 26, 0);
  line(METAL, 74, 26, 108, 26, 0);
  line(FUSE, 109, 26, 116, 26, 0);
  line(FUSE, 116, 26, 116, 47, 0);
  /* 2: it melts the plug of a hopper of coal dust, which goes up as it falls. */
  for (int i = 0; i < 20; i++){
    box(BRICK, 104 + i, 10 + i, 108 + i, 12 + i);
    box(BRICK, 156 - i, 10 + i, 160 - i, 12 + i);
  }
  for (int i = 0; i < 20; i++) box(COALDUST, 108 + i, 11 + i, 156 - i, 12 + i);
  box(BRICK, 122, 30, 126, 46);
  box(BRICK, 138, 30, 142, 46);
  box(COALDUST, 126, 31, 138, 42);
  box(TALLOW, 126, 42, 138, 45);
  line(FUSE, 116, 47, 142, 47, 0);
  box(BRICK, 112, 92, 154, 96);
  box(COALDUST, 116, 88, 150, 92);
  line(FUSE, 142, 47, 142, 91, 0);
  /* 3: from there a fuse runs to the water, which falls onto sodium. */
  line(FUSE, 142, 91, 172, 91, 0);
  line(FUSE, 172, 91, 172, 71, 0);
  line(FUSE, 172, 71, 206, 71, 0);
  box(GLASS, 176, 34, 178, 66);
  box(GLASS, 214, 34, 216, 66);
  box(GLASS, 176, 66, 188, 69);
  box(GLASS, 204, 66, 216, 69);
  box(WATER, 178, 40, 214, 66);
  box(TALLOW, 188, 66, 204, 69);
  box(BRICK, 180, 118, 214, 122);
  box(BRICK, 180, 112, 183, 118);
  box(BRICK, 211, 113, 214, 118);
  box(SODIUM, 183, 113, 211, 118);
  /* A trough for the water: what comes next must stay dry. */
  box(BRICK, 164, 152, 230, 156);
  box(BRICK, 164, 136, 167, 152);
  box(BRICK, 227, 136, 230, 152);
  /* 4: the blow lights the charge under the lava's glass. */
  line(FUSE, 212, 112, 244, 112, 0);
  line(FUSE, 244, 112, 244, 58, 0);
  line(FUSE, 244, 58, 260, 58, 0);
  box(BRICK, 236, 12, 241, 52);
  box(BRICK, 297, 12, 302, 52);
  box(BRICK, 236, 52, 262, 57);
  box(BRICK, 278, 52, 302, 57);
  box(LAVA, 241, 18, 297, 52);
  box(GLASS, 262, 53, 278, 54);
  box(GLASS, 260, 57, 262, 66);
  box(GLASS, 260, 66, 280, 68);
  box(GLASS, 278, 57, 280, 66);
  box(POWDER, 262, 55, 278, 66);
  /* It lights the charge from above, or the first blow would come too far below the glass. */
  line(FUSE, 260, 58, 262, 58, 0);
  line(FUSE, 262, 58, 262, 54, 0);
  line(FUSE, 262, 54, 277, 54, 0);
  /* 5: under it are the kegs, and from there a last fuse runs along five mortars. */
  box(BRICK, 214, 182, 304, 186);
  for (int i = 0; i < 4; i++) keg(230 + i * 19, 182, POWDER);
  for (int i = 0; i < 3; i++) keg(240 + i * 19, 167, i == 1 ? OIL : POWDER);
  box(FUSE, 30, 183, 226, 185);
  box(FUSE, 224, 178, 226, 183);
  for (int i = 0; i < 5; i++){
    int x = 40 + i * 36;
    int h = 26 + (i & 1) * 12;
    box(HARDROCK, x, 184 - h, x + 3, 183);
    box(HARDROCK, x + 11, 184 - h, x + 14, 183);
    box(POWDER, x + 3, 184 - h + 8, x + 11, 184);
    if (i > 0) tree(x - 11, 183, 6 + (i & 1) * 2);
  }
}

/* Towers of ice on snow. */
static void ice_palace(void){
  ground(SNOW, 10, 168, 310, 166, 186, 6);
  box(ICE, 60, 176, 260, 186);
  /* Towers and walls. */
  for (int i = 0; i < 5; i++){
    static short tower_x[5] = {62, 102, 146, 194, 234};
    static short tower_h[5] = {76, 104, 142, 104, 76};
    int x = tower_x[i];
    int w = i == 2 ? 30 : 24;
    int top = 176 - tower_h[i];
    box(ICE, x, top, x + 4, 176);
    box(ICE, x + w - 4, top, x + w, 176);
    for (int f = top; f < 170; f += 26) box(ICE, x, f, x + w, f + 3);
    for (int k = 0; k <= w / 2 + 2; k++) box(ICE, x - 2 + k, top - k * 2, x + w + 2 - k, top - k * 2 + 2);
    box(SNOW, x + w / 2 - 3, top - w - 6, x + w / 2 + 3, top - w + 2);
    box(CRYSTAL, x + w / 2 - 1, top - w - 16, x + w / 2 + 1, top - w - 5);
  }
  box(ICE, 86, 130, 102, 134);
  box(ICE, 126, 96, 146, 100);
  box(ICE, 176, 96, 194, 100);
  box(ICE, 218, 130, 234, 134);
  /* A frozen heart of moonwater in the great hall. */
  disc(GLASS, 161, 78, 11);
  disc(GLOW, 161, 78, 9);
  box(METAL, 150, 150, 172, 153);
  box(METAL, 160, 90, 162, 150);
  /* Icicles in the vault. */
  for (int i = 0; i < 26; i++){
    int x = 18 + i * 11 + roll(6);
    int l = 8 + roll(26);
    for (int k = 0; k < l; k++) box(ICE, x - (l - k) / 9, 8 + k, x + (l - k) / 9 + 1, 9 + k);
  }
  tree(30, top_at(30, 100) + 1, 10);
  tree(292, top_at(292, 100) + 1, 11);
}

/* A garden under glass, with the Damp around it. */
static void greenhouse(void){
  /* Outside is the Damp. */
  box(GLOOM, 10, 60, 310, 186);
  /* A dome of glass over a garden. */
  for (int y = 24; y < 176; y++){
    for (int x = 50; x < 270; x++){
      int dx = x - 160;
      int dy = y < 130 ? (130 - y) * 26 / 25 : 0;
      int d = dx * dx + dy * dy;
      if (d > 110 * 110) continue;
      dot(d > 107 * 107 || y > 172 ? GLASS : AIR, x, y);
    }
  }
  box(METAL, 48, 174, 272, 182);
  for (int i = 0; i < 5; i++) box(METAL, 60 + i * 48, 182, 68 + i * 48, 186);
  for (int x = 54; x < 266; x++){
    int top = 158 + (num_sin(x * 14) >> 10) - (x > 150 && x < 200 ? 0 : 3);
    box(DIRT, x, top, x + 1, 172);
  }
  /* A pond. */
  for (int x = 182; x < 232; x++){
    int d = num_abs(x - 207);
    int deep = 12 - d * d / 52;
    box(GLOW, x, 157, x + 1, 157 + deep);
    if (deep > 0) box(AIR, x, 150, x + 1, 157);
  }
  tree(110, top_at(110, 60) + 1, 24);
  tree(158, top_at(158, 60) + 1, 15);
  tree(246, top_at(246, 80) + 1, 10);
  for (int i = 0; i < 14; i++){
    int x = 66 + roll(190);
    int y = top_at(x, 120);
    if (CELL_MAT(world_at(VESSEL_X + x, VESSEL_Y + y)) != DIRT) continue;
    line(FUNGUS, x, y, x, y - 3 - roll(4), 0);
    box(FUNGUS, x - 2, y - 6, x + 3, y - 4);
  }
  for (int i = 0; i < 90; i++) dot(SPORE, 70 + roll(180), 70 + roll(70));
  /* Somebody left a lamp on, and a keg. */
  keg(84, top_at(84, 100), OIL);
}

/* A small town of wood under a hill with a church. */
static void town(void){
  ground(DIRT, 10, 170, 160, 150, 186, 5);
  ground(DIRT, 160, 150, 310, 168, 186, 5);
  house(22, top_at(40, 60) + 2, 40, 24, 1);
  house(72, top_at(90, 60) + 2, 46, 38, 1);
  house(214, top_at(230, 60) + 2, 42, 34, 1);
  house(264, top_at(280, 60) + 2, 36, 22, 0);
  /* The church on the hill. */
  int y = top_at(160, 60) + 2;
  box(WOOD, 128, y - 40, 131, y);
  box(WOOD, 196, y - 40, 199, y);
  box(WOOD, 128, y - 42, 199, y - 39);
  for (int i = 0; i < 38; i++){
    box(VINE, 124 + i, y - 42 - i * 3 / 4, 126 + i, y - 39 - i * 3 / 4);
    box(VINE, 203 - i, y - 42 - i * 3 / 4, 205 - i, y - 39 - i * 3 / 4);
  }
  box(AIR, 150, 34, 176, y - 42);
  box(WOOD, 150, 34, 153, y);
  box(WOOD, 173, 34, 176, y);
  box(WOOD, 150, 64, 176, 66);
  for (int i = 0; i < 17; i++) box(VINE, 146 + i, 34 - i, 181 - i, 36 - i);
  disc(METAL, 163, 50, 6);
  disc(AIR, 163, 56, 4);
  line(ROPE, 163, 37, 163, 45, 0);
  for (int i = 0; i < 4; i++) box(WOOD, 136 + i * 14, y - 9, 144 + i * 14, y - 7);
  box(BRICK, 126, y, 202, y + 6);
  /* A well, trees, and what the smith keeps in his shed. */
  y = top_at(206, 100);
  tree(120, top_at(120, 60) + 1, 7);
  keg(236, top_at(236, 130), POWDER);
  tree(208, y + 1, 8);
}

/* The last page: a wheel of all eight fires over a lake in the snow. */
static void wheel(void){
  static short hill[2] = {10, 226};
  /* The shores, the lake and a bed for it. */
  for (int k = 0; k < 2; k++){
    int x0 = hill[k];
    ground(ROCK, x0, k ? 168 : 138, x0 + 84, k ? 138 : 168, 186, 6);
    for (int x = x0; x < x0 + 84; x++){
      int y = top_at(x, 60);
      box(SNOW, x, y - 5 - roll(2), x + 1, y);
    }
  }
  box(ROCK, 94, 180, 226, 186);
  for (int y = 166; y < 180; y++) for (int x = 60; x < 260; x++) if (CELL_MAT(world_at(VESSEL_X + x, VESSEL_Y + y)) == AIR) dot(WATER, x, y);
  /* The wheel, on two legs that stand in the lake. */
  line(METAL, 160, 84, 118, 180, 1);
  line(METAL, 160, 84, 202, 180, 1);
  line(METAL, 134, 144, 186, 144, 0);
  for (int a = 0; a < TURN; a += 3){
    dot(METAL, 160 + (num_cos(a) * 58 >> 12), 84 + (num_sin(a) * 58 >> 12));
    dot(METAL, 160 + (num_cos(a) * 55 >> 12), 84 + (num_sin(a) * 55 >> 12));
    dot(METAL, 160 + (num_cos(a) * 56 >> 12), 84 + (num_sin(a) * 56 >> 12));
  }
  for (int i = 0; i < 8; i++){
    int a = i * TURN / 8 + TURN / 16;
    int x = 160 + (num_cos(a) * 57 >> 12);
    int y = 84 + (num_sin(a) * 57 >> 12);
    line(METAL, 160, 84, x, y, 0);
    /* A bowl of glass, which does not carry the green fire away. */
    disc(GLASS, x, y + 2, 9);
    box(AIR, x - 10, y - 8, x + 11, y - 1);
    disc(AIR, x, y - 1, 7);
    for (int j = -5; j <= 5; j++)
      for (int k = -6; k <= 6; k++)
        if (k * k + j * j < 36 && j > -2 && crucible_inside(x + k, y + j)) world_put(VESSEL_X + x + k, VESSEL_Y + y + j, CELL(COKE, FLAME_COL(i, 7)));
    crucible_tap(x, y - 5, FLAME, i);
  }
  disc(GLASS, 160, 84, 13);
  disc(GLOW, 160, 84, 11);
  /* A brook comes down from the left, and the lake runs over somewhere. */
  crucible_tap(80, 128, WATER, 0);
  crucible_tap(246, 162, AIR, 0);
  tree(28, top_at(28, 60) + 3, 12);
  tree(56, top_at(56, 60) + 3, 8);
  tree(270, top_at(270, 60) + 3, 9);
  tree(294, top_at(294, 60) + 3, 13);
  for (int i = 0; i < 60; i++) dot(SNOW, 14 + roll(290), 10 + roll(40));
}

char* set_build(int n){
  unsigned* at = &dice;
  *at = 77u + n * 1000003u;
  if (n == 1) candle();
  else if (n == 2) volcano();
  else if (n == 3) town();
  else if (n == 4) hourglass();
  else if (n == 5) mine();
  else if (n == 6) greenhouse();
  else if (n == 7) powder_store();
  else if (n == 8) ice_palace();
  else if (n == 9) apothecary();
  else if (n == 10) machine();
  else if (n == 11) wheel();
  if (n == 1) return "By candlelight";
  if (n == 2) return "An island";
  if (n == 3) return "A town of wood";
  if (n == 4) return "The hourglass";
  if (n == 5) return "A mine";
  if (n == 6) return "The last garden";
  if (n == 7) return "The powder store";
  if (n == 8) return "The palace of ice";
  if (n == 9) return "The apothecary's shelf";
  if (n == 10) return "One thing leads to another. Light it green.";
  if (n == 11) return "The last page. Thank you for looking so closely.";
  return "An empty vessel";
}
