/* Light on the block grid; see light.h. The inner loops are in loops.h.
 *
 * Strengths are kept as 16-bit fractions, 1024 for full light. Red and blue
 * share one word (red in the upper half), green has one of its own, so that
 * adding light to a block takes two additions. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "look.h"
#include "light.h"
#include "shade.h"

struct Light* light;
unsigned* light_tone;
unsigned char* light_slant;
static struct Light* lights[LIGHTS];

/* Where the grid was when light last spread. Shared, like everything that lasts
 * from one picture to the next: any of the processes may do the next one. */
struct Spread {
  int x;
  int y;
  int tick;                          /* counts passes */
};
static struct Spread* last;

/* The grid, with a row to spare above and below. */
static struct Glim* glims;

/* For a block dx to the side and dy up or down of a lamp (either way round):
 * the smaller over the larger, out of 256, and the distance in 1/4 blocks. */
#define SPAN 64
static unsigned char* slope;         /* SPAN x SPAN */
static unsigned char* distance;      /* SPAN x SPAN */

/* Strength of a lamp out of 256 by its reach and the distance in 1/4 blocks. */
#define FADE_W 256
static unsigned char* fades;         /* (LAMP_REACH + 1) x FADE_W */

/* What a block lets through, out of 256, by its solidity. */
static int passes[32];

/* The part of the direction that a change of brightness makes, see light_slants:
 * 0..4 for left to right, 0, 5 .. 20 for top to bottom. */
static unsigned char* leans;         /* 2 x 512 */
static unsigned char* logs;          /* LOGS: see logarithm */

/* Blocks to work out: those the picture shows, and one or two more for
 * interpolation. Pieces of PIECE_ROWS rows. */
#define SEEN_W 84
#define PIECE_ROWS 11

/* All light a block can get, three kinds of it, stays below this. */
#define LOGS 131072

/* The logarithm of light in 1/16 octaves: 0 for 16 or less, 96 for 1024, 207 for
 * the most there can be. */
static int logarithm(int v){
  if (v < 16) return 0;
  int n = 31 - __builtin_clz(v);     /* 4 or more */
  return (n - 4 << 4) + (v >> n - 4 & 15);
}

/* Square root, rounded down. Only for the tables, so it may be slow. */
static int root(int n){
  int r = 0;
  while ((r + 1) * (r + 1) <= n) r++;
  return r;
}

int light_init(void){
  last = (struct Spread*)plat_shared_pages(sizeof(struct Spread));
  for (int i = 0; i < LIGHTS; i++){
    lights[i] = (struct Light*)plat_shared_pages(sizeof(struct Light));
    if (!lights[i]) return -1;
  }
  glims = (struct Glim*)plat_shared_pages(GRID_ALL * 16);
  slope = (unsigned char*)plat_shared_pages(SPAN * SPAN);
  distance = (unsigned char*)plat_shared_pages(SPAN * SPAN);
  fades = (unsigned char*)plat_shared_pages((LAMP_REACH + 1) * FADE_W);
  leans = (unsigned char*)plat_shared_pages(1024);
  logs = (unsigned char*)plat_shared_pages(LOGS);
  if (!logs || !last || !glims || !slope || !distance || !fades || !leans) return -1;
  for (int a = 0; a < SPAN; a++){
    for (int b = a; b < SPAN; b++){
      int s = b ? a * 256 / b : 0;
      if (s > 255) s = 255;
      slope[a * SPAN + b] = s;
      slope[b * SPAN + a] = s;
      int d = root((a * a + b * b) * 16);
      if (d > 255) d = 255;
      distance[a * SPAN + b] = d;
      distance[b * SPAN + a] = d;
    }
  }
  for (int reach = 1; reach <= LAMP_REACH; reach++){
    int end = reach * 4;
    /* Half strength at a quarter of the reach, then roughly like one over the
     * square of the distance, and taken down to nothing at the end. */
    int half = end * end / 16;
    for (int d = 0; d < end; d++){
      int left = (end - d) * 256 / end;
      left = left > 128 ? 256 : left * 2;
      fades[reach * FADE_W + d] = 255 * half / (half + d * d) * left >> 8;
    }
  }
  for (int i = 0; i < LOGS; i++) logs[i] = logarithm(i);
  for (int i = 0; i < 32; i++) passes[i] = 256 - (i > 16 ? 16 : i) * 10;
  for (int i = 0; i < 512; i++){
    int d = i - 256;
    int n = d > 22 ? 4 : d > 5 ? 3 : d < -22 ? 0 : d < -5 ? 1 : 2;
    leans[i] = n;
    leans[512 + i] = n * 5;
  }
  light_use(0);
  light_forget();
  return 0;
}

void light_use(int which){
  light = lights[which];
  light_tone = light->tone;
  light_slant = light->slant;
}

void light_forget(void){
  last->x = -100000;
}

/* Move the spread light along when the grid has moved over the world. */
static void follow(int x, int y){
  int dx = x - last->x;
  int dy = y - last->y;
  last->x = x;
  last->y = y;
  if (dx == 0 && dy == 0) return;
  if (dx <= -GRID_W || dx >= GRID_W || dy <= -GRID_H || dy >= GRID_H){
    clear_words(glims, GRID_ALL * 4);
    return;
  }
  int n = GRID_W - (dx < 0 ? -dx : dx);
  int from = dx > 0 ? dx : 0;
  int to = dx > 0 ? 0 : -dx;
  for (int k = 0; k < GRID_H; k++){
    int j = dy > 0 ? k : GRID_H - 1 - k;
    struct Glim* row = glims + j * GRID_W;
    int f = j + dy;
    if (f < 0 || f >= GRID_H){
      clear_words(row, GRID_W * 4);
      continue;
    }
    struct Glim* src = glims + f * GRID_W + from;
    if (dy > 0 || (dy == 0 && dx > 0)) light_move_up(row + to, src, n);
    else light_move_down(row + to, src, n);
    if (dx > 0) clear_words(row + n, dx * 4);
    if (dx < 0) clear_words(row, -dx * 4);
  }
}

/* Add one lamp. The share of its light that arrives at a block is the share that
 * arrived at the two blocks before it on the way from the lamp, weighted by how
 * the ray passes between them, less what this block takes. */
static void shine(struct Lamp* lamp){
  int cx = (lamp->x >> (8 + BLOCK_SHIFT)) - light->x;
  int cy = (lamp->y >> (8 + BLOCK_SHIFT)) - light->y;
  int reach = lamp->reach > LAMP_REACH ? LAMP_REACH : lamp->reach;
  struct Beam b;
  if (cx < 0 || cy < 0 || cx >= GRID_W || cy >= GRID_H || reach < 1) return;
  int shares[232];                   /* two rows of GRID_W, with a place to spare at both ends */
  int left = reach < cx ? reach : cx;
  int right = reach < GRID_W - 1 - cx ? reach : GRID_W - 1 - cx;
  b.fade = fades + reach * FADE_W;
  b.passes = passes;
  b.rb = (lamp->red >> 5) << 16 | lamp->blue >> 5;
  b.g = lamp->green >> 5;
  for (int half = 0; half < 2; half++){
    int way = half ? 1 : -1;
    int* before = shares + 1;
    int* row = before + GRID_W + 2;
    int rows = half ? GRID_H - 1 - cy : cy;
    if (rows > reach) rows = reach;
    for (int i = 0; i < 232; i++) shares[i] = 0;
    /* The lamp's own row and block come first; the second time round they are
     * worked out only for the rows after, with no colour. */
    int rb = b.rb;
    int g = b.g;
    for (int up = 0; up <= rows; up++){
      int y = cy + way * up;
      unsigned* blocks = world_blocks + ((light->y + y) << BLOCKS_SHIFT) + light->x;
      int any = 0;
      if (half && up == 0){
        b.rb = 0;
        b.g = 0;
      } else {
        b.rb = rb;
        b.g = g;
      }
      /* To the right with the block straight above or below the lamp, then to the
       * left without it. */
      b.before = before + cx;
      b.row = row + cx;
      b.block = blocks + cx;
      b.glim = glims + y * GRID_W + cx;
      b.slope = slope + up * SPAN;
      b.distance = distance + up * SPAN;
      if (up == 0){
        before[cx] = 4096;
        b.near = 1;
        b.far = right;
        b.behind = 4096;
      } else {
        b.near = (up < right ? up : right) + 1;
        b.far = right + 1 - b.near;
        b.behind = before[cx];
      }
      b.share = 0;
      any = light_beam_right(&b);
      if (left){
        b.before = before + cx - 1;
        b.row = row + cx - 1;
        b.block = blocks + cx - 1;
        b.glim = glims + y * GRID_W + cx - 1;
        b.slope++;
        b.distance++;
        b.near = up < left ? up : left;
        b.far = left - b.near;
        b.behind = before[cx];
        b.share = row[cx];
        any |= light_beam_left(&b);
      }
      if (!any) break;
      int* other = before;
      before = row;
      row = other;
    }
    b.rb = rb;
    b.g = g;
  }
}

void light_solve(int x, int y, struct Lamp* lamps, int count, int* ambient){
  int bx = x >> BLOCK_SHIFT;
  int by = y >> BLOCK_SHIFT;
  light->x = (bx - GRID_MARGIN) & -GRID_STEP;
  light->y = (by - GRID_MARGIN) & -GRID_STEP;
  light->col = bx - light->x - 1;
  light->row = by - light->y - 1;
  follow(light->x, light->y);
  /* What is there anyway reaches into the open only: rock is black inside. */
  for (int i = 0; i < 32; i++){
    int n = i < 14 ? 16 - i : 2;
    int least = i < 14 ? 20 : 0;     /* never quite nothing, see shade_run */
    int r = ambient[0] * n >> 4;
    int g = ambient[1] * n >> 4;
    int b = ambient[2] * n >> 4;
    light->open[i * 2] = (r > least ? r : least) << 16 | (b > least ? b : least);
    light->open[i * 2 + 1] = g > least ? g : least;
  }
  light_clear(glims, GRID_ALL);
  int sum = 0;
  for (int i = 0; i < count; i++){
    /* All of them together have to fit a halfword. */
    sum += lamps[i].red > lamps[i].green ? lamps[i].red : lamps[i].green;
    if (sum < 48000) shine(&lamps[i]);
  }
  /* Two passes of diffusion. They alternate between the four corners they start
   * from, and light travels far along a pass. */
  for (int pass = 0; pass < 2; pass++){
    int n = last->tick++;
    int from_bottom = (n ^ n >> 1) & 1;
    int from_right = n >> 1 & 1;
    for (int k = 1; k < GRID_H - 1; k++){
      int j = from_bottom ? GRID_H - 1 - k : k;
      struct Glim* row = glims + j * GRID_W;
      unsigned* blocks = world_blocks + ((light->y + j) << BLOCKS_SHIFT) + light->x;
      if (from_right) light_spread_left(row + GRID_W - 2, blocks + GRID_W - 2, GRID_W - 2);
      else light_spread_right(row + 1, blocks + 1, GRID_W - 2);
    }
  }
}

void light_finish(int piece){
  /* The rows next to a piece are worked out too, for the directions at its edge.
   * Whoever does the neighbouring piece writes the same there. */
  int from = light->row + piece * PIECE_ROWS;
  for (int j = from - 1; j <= from + PIECE_ROWS; j++){
    int at = j * GRID_W + light->col - 1;
    light_develop(glims + at, world_blocks + ((light->y + j) << BLOCKS_SHIFT) + light->x + light->col - 1,
                  light->open, light_tone + at, light->bright + at, SEEN_W + 2, logs);
  }
  for (int j = from; j < from + PIECE_ROWS; j++){
    int at = j * GRID_W + light->col;
    light_slants(light->bright + at, leans, light_slant + at, SEEN_W);
  }
}

#define MIXES 4                      /* blocks from one that is looked at to the next */
#define MIX_MOST 143                 /* three octaves above full light: no single block counts for more */
void light_mixed(int* mixed){
  /* 256 times 2 to the power of 0 .. 15 sixteenths: light is mixed by adding, and not by adding its logarithms. */
  static short power[16] = {256, 267, 279, 292, 304, 318, 332, 347, 362, 378, 395, 412, 431, 450, 470, 490};
  int sum[3];
  int count = 0;
  for (int c = 0; c < 3; c++) sum[c] = 0;
  for (int j = MIXES / 2; j < LIGHT_PIECES * PIECE_ROWS; j += MIXES){
    unsigned* row = light_tone + (light->row + j) * GRID_W + light->col;
    for (int i = MIXES / 2; i < SEEN_W; i += MIXES){
      unsigned t = row[i];
      for (int c = 0; c < 3; c++){
        int v = num_min(t >> 22 - c * 10 & 255, MIX_MOST);
        sum[c] += power[v & 15] << (v >> 4);
      }
      count++;
    }
  }
  for (int c = 0; c < 3; c++){
    int left = sum[c] / count;
    int v = 0;
    for (; left >= 512; left >>= 1) v += 16;
    for (int i = 1; i < 16 && power[i] <= left; i++) v++;
    mixed[c] = v;
  }
}

int light_at(int x, int y){
  int i = (x >> BLOCK_SHIFT) - light->x;
  int j = (y >> BLOCK_SHIFT) - light->y;
  if (i < light->col || j < light->row || i >= light->col + SEEN_W || j >= light->row + LIGHT_PIECES * PIECE_ROWS) return 0;
  unsigned t = light_tone[j * GRID_W + i];
  int r = t >> 22 & 255;
  int g = t >> 12 & 255;
  int b = t >> 2 & 255;
  int m = r > g ? r : g;
  return m > b ? m : b;
}
