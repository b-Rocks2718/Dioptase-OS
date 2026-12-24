/* Shows what is in a .look file, drawn by the game's own renderer: every solid
 * as a lump of rock, every wall texture, every prop, and a cave made of it all
 * under different lights. tools/lookbook.py builds and runs this and puts the
 * pages together.
 *
 *   lookbook <directory of the game> <N> <output directory> [title x y pin ...]
 *
 * Pages are written as page-*.ppm, and page-*.txt says what stands where.
 * Rooms for the UI also get page-*.tones with one frame byte, then the
 * three log-light indices per pixel in RGB order. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../plat.h"
#include "../../num.h"
#include "../../world.h"
#include "../../sim.h"
#include "../../look.h"
#include "../../land.h"
#include "../../light.h"
#include "../../shade.h"
#include "../../grip.h"
#include "../../skin.h"
#include "../../hero.h"
#include "../../scene.h"
#include "../../land.h"

extern char* host_root;
static char* out_dir;
static struct Look* look;
static unsigned short picture[PICTURE_W * SCREEN_H];
static float lattice[256][256];
static FILE* notes;

static char* texture_names[TEXTURES] = {"rock", "hardrock", "dirt", "brick", "wood", "ore", "metal", "growth",
                                        "clear", "other", "wall", "wall2", "wall3", "wall4", "wall5", "wall6"};
static int texture_mats[10] = {ROCK, HARDROCK, DIRT, BRICK, WOOD, COAL, METAL, MOSS, ICE, BONE};

/* Smooth noise, 0..1, one feature per unit. */
static float noise(float x, float y){
  int ix = floorf(x), iy = floorf(y);
  float fx = x - ix, fy = y - iy;
  fx = fx * fx * (3 - 2 * fx);
  fy = fy * fy * (3 - 2 * fy);
  float a = lattice[iy & 255][ix & 255], b = lattice[iy & 255][(ix + 1) & 255];
  float c = lattice[(iy + 1) & 255][ix & 255], d = lattice[(iy + 1) & 255][(ix + 1) & 255];
  return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy;
}

/* Fall back to rough stone for textures omitted from a partial kit. */
static int texel(int slot, int x, int y){
  if (!look->texture[slot]) slot = slot >= TEX_WALL ? TEX_WALL : TEX_ROCK;
  struct Texture* t = LOOK_TEXTURE(look, slot);
  return t->colour[t->pixel[(y & 255) * TEXTURE_W + (x & 255)]];
}

/* Place a sample of a texture at its world coordinates. */
static void put(int x, int y, int mat, int slot){ world_put(x, y, CELL(mat, texel(slot, x, y))); }

/* Fill only the air inside a pool or vein. */
static void pour(int x0, int y0, int x1, int y1, int mat){
  for (int y = y0; y < y1; y++)
    for (int x = x0; x < x1; x++)
      if (CELL_MAT(world_at(x, y)) == AIR) world_put(x, y, sim_fresh(mat, (unsigned)num_random(1 << 20) << 12));
}

/* Apply each layer independently at a site inside the world rim. */
static void place(struct Stamp* s, int px, int py){
  for (int y = 0; y < s->h; y++){
    for (int x = 0; x < s->w; x++){
      int at = y * s->w + x;
      if (s->cells){
        int c = ((unsigned short*)((char*)look + s->cells))[at];
        if (c) world_put(px + x, py + y, c == STAMP_CLEAR ? 0 : c);
      }
      if (s->wall){
        int c = ((unsigned short*)((char*)look + s->wall))[at];
        if (c) world_wall[((py + y) << WORLD_SHIFT) + px + x] = c == STAMP_HOLE ? 0 : c;
      }
    }
  }
}

/* Place a scene lamp at an integer cell centre in this test room. */
static void lamp(int x, int y, int reach, int r, int g, int b){
  scene_lamp(x << 8, y << 8, reach, r, g, b);
}

/* Render the scene orders a band at a time, as the game's painters do. */
static void draw_view(struct View* v){
  shade_rows(v, picture, 0, SCREEN_H);
  for (int y = 0; y < SCREEN_H; y += SKIN_BAND)
    skin_play(scene->body, scene->bodies, v, picture, y, num_min(y + SKIN_BAND, SCREEN_H));
}

/* Save the three full log-light indices for uibook, before rounding, so an
 * additive plate can be exposed with the room. Read four bits at a time by
 * replacing the output lookup table, then restore the kit's own curve. This
 * host tool draws one page at a time. No other painter uses the table here. */
static void exposure(char* name, struct View* v){
  static unsigned char fields[SCREEN_H][SCREEN_W][3];
  /* shade.c uses one 256-entry curve for each rounding threshold. */
  for (int shift = 0; shift <= 4; shift += 4){
    for (int i = 0; i < NOISE_LEVELS * 256; i++){
      unsigned nibble = (i >> shift) & 15;
      shade_table[i] = nibble | nibble << 12 | nibble << 24;
    }
    draw_view(v);
    for (int y = 0; y < SCREEN_H; y++){
      for (int x = 0; x < SCREEN_W; x++){
        int px = picture[y * PICTURE_W + PICTURE_X + x];
        for (int c = 0; c < 3; c++){
          int part = (px >> (4*c) & 15) << shift;
          if (shift) fields[y][x][c] |= part;
          else fields[y][x][c] = part;
        }
      }
    }
  }
  shade_look(look);
  char path[600];
  snprintf(path, sizeof path, "%s/page-%s.tones", out_dir, name);
  FILE* f = fopen(path, "wb");
  if (!f || fputc(v->frame & 63, f) == EOF || fwrite(fields, 1, sizeof fields, f) != sizeof fields || fclose(f)){
    fprintf(stderr, "lookbook: cannot write the room exposure to %s\n", path);
    exit(1);
  }
}

/* Let `ticks` go by at this view and write the last picture. */
static void page_at(char* name, int vx, int vy, int ticks, struct Hero* hero, int fx, int fy){
  char path[600];
  struct View v = {vx, vy, fx, fy, 0};
  light_forget();
  for (int i = 0; i < ticks; i++){
    int x0 = num_max(32, (vx - 96) & ~31);
    sim_step(x0, num_max(24, vy - 96), x0 + 512, num_min(world->height - 24, vy + 330));
    /* Run all pieces in order on this one host thread before advancing. */
    light_solve(vx, vy, scene->lamp, scene->lamps, scene->ambient);
    for (int j = 0; j < LIGHT_PIECES; j++) light_finish(j);
  }
  v.frame = ticks;
  scene->bodies = 0;
  if (hero) hero_draw(hero);
  if (!strncmp(name, "9-", 2)) exposure(name, &v);
  draw_view(&v);
  snprintf(path, sizeof path, "%s/page-%s.ppm", out_dir, name);
  FILE* f = fopen(path, "wb");
  fprintf(f, "P6 %d %d 255\n", SCREEN_W, SCREEN_H);
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++){
    int p = picture[i / SCREEN_W * PICTURE_W + PICTURE_X + i % SCREEN_W];
    fputc((p & 15) * 17, f);
    fputc((p >> 4 & 15) * 17, f);
    fputc((p >> 8 & 15) * 17, f);
  }
  fclose(f);
}

/* Normal room views track the parallax of the camera. */
static void page(char* name, int vx, int vy, int ticks, struct Hero* hero){
  page_at(name, vx, vy, ticks, hero, vx / 4, vy / 9);
}

/* Start the label list for one page of the contact sheet. */
static void open_notes(char* name){
  char path[600];
  if (notes) fclose(notes);
  snprintf(path, sizeof path, "%s/page-%s.txt", out_dir, name);
  notes = fopen(path, "w");
}

/* Each room starts in the ambient light of the kit. */
static void fresh(int wall_slot){
  world_clear(640, 0, 1);
  for (int i = 0; i < 3; i++) scene->ambient[i] = look->ambient[i];
  for (int y = 0; y < 640; y++)
    for (int x = 0; x < 1200; x++) world_wall[(y << WORLD_SHIFT) + x] = texel(wall_slot, x, y);
  scene->lamps = 0;
}

/* A cave around (600, 250) with a bit of everything in it. */
static void cave(void){
  fresh(TEX_WALL);
  for (int y = 0; y < 640; y++)
    for (int x = 0; x < 1200; x++){
      int slot = noise(x / 80.0 + 3, y / 80.0 + 90) > .5 ? TEX_WALL + 1 : TEX_WALL;
      world_wall[(y << WORLD_SHIFT) + x] = texel(slot, x, y);
    }
  for (int y = 16; y < 624; y++){
    for (int x = 16; x < 1200; x++){
      float d = noise(x / 55.0, y / 40.0) * .62 + noise(x / 22.0 + 9, y / 18.0) * .27 + noise(x / 7.0, y / 6.0 + 30) * .11;
      float room = hypotf((x - 600) / 190.0, (y - 250) / 85.0);
      float room2 = hypotf((x - 700) / 70.0, (y - 330) / 60.0);
      if (room2 < room) room = room2;
      float v = d * .8 + (room > 1.25 ? .5 : (room - .75) * .9);
      if (v < .52) continue;
      if (v < .548 && noise(x / 30.0 + 40, y / 30.0) > .45) put(x, y, MOSS, TEX_GROWTH);
      else if (noise(x / 44.0 + 70, y / 20.0) > .63) put(x, y, COAL, TEX_ORE);
      else if (v < .62 && noise(x / 60.0, y / 60.0 + 80) > .5) put(x, y, DIRT, TEX_DIRT);
      else if (noise(x / 90.0 + 7, y / 90.0 + 130) > .6) put(x, y, HARDROCK, TEX_HARDROCK);
      else put(x, y, ROCK, TEX_ROCK);
    }
  }
  for (int y = 290; y < 298; y++) for (int x = 545; x < 640; x++) put(x, y, WOOD, TEX_WOOD);
  for (int y = 298; y < 350; y++) for (int x = 556; x < 562; x++) put(x, y, WOOD, TEX_WOOD);
  for (int y = 298; y < 350; y++) for (int x = 622; x < 628; x++) put(x, y, WOOD, TEX_WOOD);
  for (int y = 276; y < 330; y++) for (int x = 460; x < 512; x++) put(x, y, BRICK, TEX_BRICK);
  pour(660, 330, 760, 390, WATER);
}

/* A thin slice of each sample under grazing light. The lump page also tests
 * opacity, which hides most of the grain in its interior. */
static void faces(void){
  open_notes("1-faces");
  fresh(TEX_WALL);
  for (int i = 0; i < TEX_WALL; i++){
    int px = 100 + (i % 5) * 64;
    int py = 100 + (i / 5) * 118;
    if (!look->texture[i]) continue;
    fprintf(notes, "%d %d %s\n", px - 98, py - 97, texture_names[i]);
    for (int y = py + 13; y < py + 115; y++)
      for (int x = px + 2; x < px + 62; x++)
        world_wall[(y << WORLD_SHIFT) + x] = texel(i, x, y);
    lamp(px + 8, py + 38, 26, 680, 680, 680);
  }
  world_sum_wall(0, world->height);
  world_sum_all();
  page("1-faces", 100, 100, 20, NULL);
}

/* Four overlapping windows onto the whole parallax picture. Use the normal
 * screen palette and rounding even where a room would have hidden the sky. */
static void panorama(void){
  if (!look->vista) return;
  unsigned char* pixels = (unsigned char*)look + look->vista;
  for (int i = 0; i < 4; i++){
    int sx = i % 2 * (VISTA_W - SCREEN_W);
    int sy = i / 2 * (VISTA_H - SCREEN_H);
    char path[600];
    snprintf(path, sizeof path, "%s/page-8-vista-%c.ppm", out_dir, 'a' + i);
    FILE* f = fopen(path, "wb");
    fprintf(f, "P6 %d %d 255\n", SCREEN_W, SCREEN_H);
    for (int y = 0; y < SCREEN_H; y++){
      int* row = shade_noise_row(0, sy + y);
      for (int x = 0; x < SCREEN_W; x++){
        int k = pixels[(sy + y) * VISTA_W + sx + x];
        int p = shade_colour(look->vista_tone[k], row[(sx + x) & 63]);
        fputc((p & 15) * 17, f);
        fputc((p >> 4 & 15) * 17, f);
        fputc((p >> 8 & 15) * 17, f);
      }
    }
    fclose(f);
  }
}

/* The hall is drawn in screen coordinates. Keep margins around it for light
 * and moving matter. Missing props are allowed in a work-in-progress kit. */
enum { HALL_X = 288, HALL_Y = 180 };

/* Stand a named stamp on a given course, or suspend it if top is set. */
static void fit(char* name, int x, int y, int top){
  struct Stamp* s = look_stamp(look, name);
  if (s) place(s, HALL_X + x, HALL_Y + y - (top ? 0 : s->h));
}

/* Build the walls out of three materials and bed the flags in uneven stone. */
static void hall(int works){
  fresh(TEX_WALL + (works ? 3 : 2));
  for (int x = -50; x < SCREEN_W + 50; x++){
    int crown = 15 + 24 * noise(x / 58.0, 4) + 8 * noise(x / 9.0, 2);
    for (int y = -24; y < SCREEN_H + 48; y++){
      int wx = HALL_X + x, wy = HALL_Y + y;
      if (y < 68 || x < 8 || x > 300)
        world_wall[(wy << WORLD_SHIFT) + wx] = texel(TEX_WALL, wx, wy);
      if (y < crown || y >= 206) put(wx, wy, ROCK, TEX_ROCK);
      else if (y < 40) put(wx, wy, WOOD, TEX_WOOD);
      else if (y >= 196) put(wx, wy, BRICK, TEX_BRICK);
    }
  }
  for (int x = -10; x <= 310; x += 320){
    fit("pillar-top", x, 40, 1);
    for (int j = 0; j < 4; j++) fit("pillar-mid", x, 56 + 32*j, 1);
    fit("pillar-foot", x, 184, 1);
  }
  if (works){
    fit("feature-a", 2, 195, 0);
    fit("window", 184, 139, 0);
    fit("decor-b", 239, 94, 0);
    fit("gate", 251, 196, 0);
    fit("clutter-e", 34, 196, 0);
    fit("clutter-b", 82, 196, 0);
    fit("clutter-f", 4, 196, 0);
    fit("clutter-a", 12, 196, 0);
    fit("tube", 216, 185, 0);
    fit("hang-c", 175, 40, 1);
    lamp(HALL_X + 74, HALL_Y + 104, 38, 840, 650, 470);
    lamp(HALL_X + 251, HALL_Y + 98, 29, 400, 560, 800);
  } else {
    fit("arch", 8, 162, 0);
    fit("hearth", 139, 196, 0);
    fit("lamp", 271, 196, 0);
    fit("decor-a", 155, 88, 0);
    fit("hang-a", 32, 40, 1);
    fit("hang-b", 97, 39, 1);
    fit("hang-d", 267, 40, 1);
    fit("clutter-g", 16, 196, 0);
    fit("clutter-a", 57, 196, 0);
    lamp(HALL_X + 304, HALL_Y + 112, 22, 330, 355, 510);
    lamp(HALL_X + 29, HALL_Y + 121, 32, 430, 480, 590);
    lamp(HALL_X + 216, HALL_Y + 150, 36, 1230, 540, 145);
    /* Place slow-burning coals on the hearthstone, directly in the mouth. */
    for (int x = 184; x < 215; x++){
      int height = 2 + num_random(4);
      for (int y = 0; y < height; y++)
        world_put(HALL_X + x, HALL_Y + 189 - y, CELL(COKE, FLAME_COL(HUE_CARBON, 7)));
    }
  }
  world_sum_wall(0, world->height);
  world_sum_all();
  /* hero_place preserves animation counters. Start each scene on frame zero. */
  struct Hero hero = {0};
  struct Pad pad = {0};
  hero_place(&hero, (HALL_X + (works ? 162 : 116)) << 8, (HALL_Y + 188) << 8);
  for (int i = 0; i < 28; i++) hero_tick(&hero, &pad);
  lamp(hero.x >> 8, hero.y >> 8, 38, 1340, 740, 310);
  page(works ? "9-workshop" : "9-fireside", HALL_X, HALL_Y, 38, &hero);
}


/* No fill lamps on this landing. Check how far the stamp emitters alone can
 * reach, and whether a repeated post looks continuous against open water. */
static void landing(void){
  fresh(TEX_WALL + 4);
  for (int x = -48; x < SCREEN_W + 48; x++){
    int top = 14 + noise(x / 36.0, 3) * 18 + noise(x / 8.0, 183) * 7;
    int bank = 185 + noise(x / 31.0, 42) * 20 + noise(x / 5.0, 5) * 5;
    for (int y = -32; y < 290; y++){
      int wx = HALL_X + x, wy = HALL_Y + y;
      if (y < top || (y >= bank && x < 171) || y >= 226 || x < -8 || x > 352)
        put(wx, wy, ROCK, TEX_ROCK);
      else if (y < 40 || (x < 240 && y >= 180 && y < 188))
        put(wx, wy, WOOD, TEX_WOOD);
      else if (y >= 188 && x < 169)
        put(wx, wy, DIRT, TEX_DIRT);
    }
  }
  fit("feature-c", 4, 180, 0);
  fit("breach", 211, 139, 0);
  fit("post-top", 170, 24, 1);
  for (int i = 0; i < 4; i++) fit("post-mid", 170, 40 + 32*i, 1);
  fit("post-foot", 170, 168, 1);
  fit("hang-b", 20, 40, 1);
  fit("hang-c", 274, 40, 1);
  fit("clutter-f", 54, 180, 0);
  fit("clutter-b", 13, 180, 0);
  fit("altar", 195, 180, 0);
  pour(HALL_X + 171, HALL_Y + 200, HALL_X + 353, HALL_Y + 226, WATER);
  world_sum_wall(0, world->height);
  world_sum_all();
  struct Hero hero = {0};
  struct Pad pad = {0};
  hero_place(&hero, (HALL_X + 136) << 8, (HALL_Y + 172) << 8);
  for (int i = 0; i < 28; i++) hero_tick(&hero, &pad);
  lamp(hero.x >> 8, hero.y >> 8, 40, 1500, 860, 340);
  page("9-landing", HALL_X, HALL_Y, 60, &hero);
}


/* Use art0.py's placement table for both exposures. The camera sees the
 * upper 236 rows of the shaft. Chains hang on the wall behind the hero, so
 * only the silhouettes of the castings stop the flame and catch his feet. */
static void signboard(char** positions, int burning){
  const char* word = "firedamp";
  struct Stamp* chain = look_stamp(look, "chain");
  world_clear(640, 0, 0);
  scene->lamps = 0;
  for (int i = 0; i < 3; i++) scene->ambient[i] = look->ambient[i];

  for (int i = 0; i < HUES; i++){
    int x = HALL_X + atoi(positions[3*i]);
    int y = HALL_Y + atoi(positions[3*i+1]);
    int pin = x + atoi(positions[3*i+2]);
    char name[16];
    snprintf(name, sizeof name, "letter-%c", word[i]);
    struct Stamp* s = look_stamp(look, name);
    if (!s || !chain || !chain->h){
      fprintf(stderr, "lookbook: missing %s or repeating chain in title look\n", name);
      exit(1);
    }
    for (int j = y - chain->h; j > HALL_Y-chain->h; j -= chain->h)
      place(chain, pin - chain->w/2, j);
    place(s, x, y);
    if (burning){
      /* Level three keeps the salts distinct in the light from adjoining
       * coals. Direct placement also works on the cold cryolite bed. */
      for (int j = y; j < y+s->h; j++)
        for (int k = x; k < x+s->w; k++)
          if (CELL_MAT(world_at(k, j)) == COAL) world_put(k, j, CELL(COKE, FLAME_COL(i, 3)));
    }
  }
  world_sum_wall(0, world->height);
  world_sum_all();
  struct Hero hero = {0};
  struct Pad pad = {0};
  hero_place(&hero, (HALL_X+170) << 8, (HALL_Y+34) << 8);
  for (int i = 0; i < 28; i++) hero_tick(&hero, &pad);
  lamp(hero.x >> 8, hero.y >> 8, 18, 860, 410, 150);
  page_at(burning ? "0-title-lit" : "0-title-cold", HALL_X, HALL_Y, 44, &hero, 96, 0);
}

/* Exercise one kit with the same light solver and simulation as the game. */
int main(int argc, char** argv){
  int n;
  char name[64];
  if (argc < 4){
    fprintf(stderr, "usage: lookbook <game directory> <N> <output directory>\n");
    return 2;
  }
  host_root = argv[1];
  out_dir = argv[3];
  unsigned char* pattern = plat_map_file("/firedamp/data/noise", &n);
  snprintf(name, sizeof name, "/firedamp/data/%s.look", argv[2]);
  look = plat_map_file(name, &n);
  num_init();                 /* the painted figures are turned with its tables */
  /* No map is built, but embers and veins of molten metal ask the land for its seed. */
  if (!pattern || !look || world_init() || sim_init() || light_init() || shade_init(pattern) || grip_init() || skin_init() || scene_init() || land_init()){
    fprintf(stderr, "lookbook: cannot read %s or data/noise\n", name);
    return 1;
  }
  num_seed = 4;
  for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) lattice[y][x] = num_random(65536) / 65536.0;
  shade_look(look);
  hero_dress(HUE_CARBON);

  if (argc == 4 + HUES*3 && look_stamp(look, "letter-f")){
    signboard(argv+4, 0);
    signboard(argv+4, 1);
  }

  /* The solids, as lumps. */
  open_notes("1-solids");
  fresh(TEX_WALL);
  for (int k = 0; k < 10; k++){
    int cx = 100 + 34 + k % 5 * 63, cy = 100 + 62 + k / 5 * 112;
    if (!look->texture[k]) continue;
    for (int y = -46; y < 46; y++)
      for (int x = -29; x < 29; x++){
        float r = fmaxf(abs(x) / 28.0, abs(y) / 45.0);
        if (r + noise((cx + x) / 9.0, (cy + y) / 9.0) * .16 < 1) put(cx + x, cy + y, texture_mats[k], k);
      }
    fprintf(notes, "%d %d %s\n", cx - 100 - 26, cy - 100 - 56, texture_names[k]);
  }
  lamp(100 + 160, 100 + 114, 48, 1500, 1000, 560);
  lamp(100 + 30, 100 + 8, 40, 700, 800, 1000);
  lamp(100 + 300, 100 + 8, 40, 700, 800, 1000);
  world_sum_wall(0, world->height);
  world_sum_all();
  page("1-solids", 100, 100, 30, NULL);

  faces();

  /* The walls. */
  open_notes("2-walls");
  fresh(TEX_WALL);
  for (int k = 0; k < 6; k++){
    int px = 100 + k % 3 * 107, py = 100 + k / 3 * 118;
    if (!look->texture[TEX_WALL + k]) continue;
    for (int y = 0; y < 116; y++) for (int x = 0; x < 105; x++) world_wall[((py + y) << WORLD_SHIFT) + px + x] = texel(TEX_WALL + k, px + x, py + y);
    lamp(px + 52, py + 50, 30, 1300, 860, 480);
    fprintf(notes, "%d %d %s\n", px - 100, py - 100, texture_names[TEX_WALL + k]);
  }
  world_sum_wall(0, world->height);
  world_sum_all();
  page("2-walls", 100, 100, 30, NULL);

  /* The props, on shelves of rock. */
  int shelf = 0, x = 104, tall = 0, floor = 100, sheet = 0;
  fresh(TEX_WALL);
  sprintf(name, "3-props-%c", 'a');
  open_notes(name);
  for (int s = 0; s <= look->stamps; s++){
    struct Stamp* p = s < look->stamps ? LOOK_STAMP(look, s) : NULL;
    /* A shelf is as high as its tallest prop. */
    if (shelf == 0 || !p || x + p->w > 416){
      if (p){
        tall = 0;
        int w = 104;
        for (int k = s; k < look->stamps; k++){
          struct Stamp* q = LOOK_STAMP(look, k);
          if (w + q->w > 416 && w > 104) break;
          w += q->w + 8;
          if (q->h > tall) tall = q->h;
        }
        shelf = 1;
        x = 104;
      }
      if (!p || floor + tall + 16 > 336){
        world_sum_wall(0, world->height);
        world_sum_all();
        page(name, 100, 100, 30, NULL);
        if (!p) break;
        fresh(TEX_WALL);
        sprintf(name, "3-props-%c", 'a' + ++sheet);
        open_notes(name);
        floor = 100;
      }
      floor += tall + 14;
      /* A rock shelf blocks every lamp above it. Give each row a light
       * just above the small props, plus a higher one for large wall pieces. */
      for (int i = 0; i < 3 && scene->lamps < LAMPS; i++){
        lamp(141 + i * 112, floor - num_min(tall + 4, 36), 35, 1150, 900, 650);
        if (tall > 76 && scene->lamps < LAMPS)
          lamp(155 + i * 105, floor - tall + 22, 34, 840, 745, 650);
      }
      for (int fy = 0; fy < 5; fy++) for (int fx = 90; fx < 430; fx++) put(fx, floor + fy, ROCK, TEX_ROCK);
    }
    place(p, x, floor - p->h);
    fprintf(notes, "%d %d %.16s\n", x - 100, floor - p->h - 100 - 9, p->name);
    x += p->w + 8;
  }

  /* The cave: by the salamander's light, with things burning, under other
   * lights, and as it is when a hearth has been lit. */
  struct Hero hero = {0};
  struct Pad pad;
  memset(&pad, 0, sizeof pad);
  cave();
  world_sum_wall(0, world->height);
  world_sum_all();
  hero_place(&hero, 590 << 8, 282 << 8);
  for (int i = 0; i < 40; i++){
    pad.x = i > 20;
    hero_tick(&hero, &pad);
  }
  open_notes("4-cave");
  scene->lamps = 0;
  lamp(hero.x >> 8, hero.y >> 8, 44, 1500, 860, 340);
  page("4-cave", 440, 150, 90, &hero);

  open_notes("5-fire");
  for (int i = 0; i < 10; i++) world_put(560 + i, 290, CELL(BURNING, FLAME_COL(HUE_CARBON, 7)));
  pour(470, 262, 490, 275, LAVA);
  page("5-fire", 440, 150, 150, &hero);

  open_notes("6-hues");
  cave();
  world_sum_wall(0, world->height);
  world_sum_all();
  lamp(500, 240, 34, 160, 1300, 520);
  lamp(575, 240, 34, 1400, 140, 200);
  lamp(650, 240, 34, 880, 320, 1500);
  lamp(720, 300, 34, 220, 420, 1500);
  page("6-hues", 440, 150, 60, NULL);

  open_notes("7-hearth-lit");
  scene->lamps = 0;
  lamp(hero.x >> 8, hero.y >> 8, 44, 1500, 860, 340);
  for (int i = 0; i < 3; i++) scene->ambient[i] = num_min(700, scene->ambient[i] * 4 + 60);
  page("7-hearth-lit", 440, 150, 60, &hero);
  panorama();
  shade_look(look);
  if (look_stamp(look, "hearth")){
    hall(0);
    hall(1);
    landing();
  }
  fclose(notes);
  return 0;
}
