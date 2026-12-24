/* The Choir's voices while they are silent: statues in the wall; stratum6.h.
 * Main process.
 *
 * Seven bodies of that size, put together anew in every picture, would be too much
 * for the painters. So each of the three looks is put together once, in those
 * colours of the wall that come closest to its own, and a voice that does not sing
 * stands in the wall as a picture, before the depth. Only the main process writes
 * the wall; a painter that reads it meanwhile sees a row of the old picture at
 * worst. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "skin.h"
#include "game.h"
#include "stratum6.h"

/* A picture, and where in it the neck is. Cells. */
#define STILL_W 88
#define STILL_H 128
#define STILL_X 44
#define STILL_Y 52
#define STILL_CELLS 11264
#define CASTS 3
/* One after the other. Like the other tables here they are not part of the program:
 * what lies further than 1 MB from the code that uses it is out of its reach
 * (docs/ISA.md). NULL if there was no memory for all of them; then nobody turns to
 * stone. */
static unsigned short* pictures;

/* What colours of the creatures become, by colour and by the way they lean. */
#define LEANS 5                      /* to each side, in steps of 3 */
#define FOUND 2400                   /* 96 colours */
static short* found;
#define DULL 26                      /* 1/64 octaves: stone is a little darker than what lives */

/* Those that stand there. */
struct Still {
  int there;
  int cast;
  int x;                             /* its neck, cells */
  int y;
  int turned;                        /* it looks to the left */
  int late;                          /* ticks until the wall around it is as it should be */
};
static struct Still stills[7];
#define SLICES 4                     /* ticks in which the wall is changed */
#define LAG 6                        /* and before that: whoever draws it himself has begun, or not stopped yet */

/* Where the wall was open before anybody stood there: a bit for each cell. */
#define HALL_W 448
#define HALL_H 208
#define HALL_WORDS 14                /* in a row */
static int* open_wall;               /* HALL_H rows of them */
static int hall_x0;
static int hall_y0;

/* ---- Putting them together ---- */

/* The colour of the wall that comes closest to one of the creatures' that leans in some
 * direction. It is looked for only once. */
static int colour_of(struct Figures* f, int colour, int lean_x, int lean_y){
  int at = (colour - f->first) * LEANS * LEANS + (lean_y + 7) / 3 * LEANS + (lean_x + 7) / 3;
  if (at < 0 || at >= FOUND) return 0;
  if (!found[at]){
    unsigned t = f->tone[colour - f->first];
    if (t & SKIN_GLOWS) t -= TONE(384, 384, 384);
    found[at] = salt_closest((t & 0x3FFFFFFF) - TONE(DULL, DULL, DULL), (lean_x + 7) / 3 * 3 - 6, (lean_y + 7) / 3 * 3 - 6);
  }
  return found[at];
}

/* One part of a pose, the way skin.c would paint it. */
static void add_part(struct Figures* f, struct Pinned* p, unsigned short* out){
  struct Figure* g = (struct Figure*)((char*)f + f->list) + (p->part & 2047);
  unsigned short* from = (unsigned short*)((char*)f + g->pixels);
  int c = num_cos(p->angle);
  int s = num_sin(p->angle);
  int au = c * 4096 / p->wide;
  int av = -s * 4096 / p->tall;
  int bu = s * 4096 / p->wide;
  int bv = c * 4096 / p->tall;
  if (p->mirror){
    au = -au;
    bu = -bu;
  }
  int jx = STILL_X + (p->x >> 4);
  int jy = STILL_Y + (p->y >> 4);
  for (int y = 0; y < STILL_H; y++){
    int u = (g->x << 16) + 0x8000 - jx * au + (y - jy) * bu;
    int v = (g->y << 16) + 0x8000 - jx * av + (y - jy) * bv;
    for (int x = 0; x < STILL_W; x++, u += au, v += av){
      if ((unsigned)(u >> 16) >= (unsigned)g->w || (unsigned)(v >> 16) >= (unsigned)g->h) continue;
      int cell = from[(v >> 16) * g->w + (u >> 16)];
      if (!cell) continue;
      int lean = (cell >> 8 & 15) - 8;
      out[y * STILL_W + x] = colour_of(f, cell & 255, p->mirror ? -lean : lean, (cell >> 12) - 8);
    }
  }
}

/* The wheel behind its head: spokes of dark stone. */
static void add_wheel(int x, int y, unsigned short* out){
  for (int i = 0; i < 16; i++){
    int c = num_cos(i * 64);
    int s = num_sin(i * 64);
    int far = 24 + (i & 1) * 5;
    for (int r = 38; r < far * 2; r++){
      int px = x + (c * r >> 13);
      int py = y + (s * r >> 13);
      int wide = r < far * 2 - 5 ? 2 : 1;
      for (int k = 0; k < wide; k++){
        int at = (py + (num_abs(c) > num_abs(s) ? k : 0)) * STILL_W + px + (num_abs(c) > num_abs(s) ? 0 : k);
        if (at >= 0 && at < STILL_CELLS) out[at] = CELL_COL(salt_cell(k ? SALT_LILAC : SALT_GOLD, SALT_DARK));
      }
    }
  }
}

/* A look in the first pose of a move, without the wheel its painter gave it. */
static void put_together(int cast, int move, int wheel){
  struct Figures* f = skin_figures_of(1);
  unsigned short* out = pictures + cast * STILL_CELLS;
  for (int i = 0; i < STILL_CELLS; i++) out[i] = 0;
  if (!f || move < 0) return;
  struct Move* m = (struct Move*)((char*)f + f->move_list) + (move & 2047);
  struct Step* s = (struct Step*)((char*)f + m->list);
  struct Pose* pose = (struct Pose*)((char*)f + f->pose_list) + s->pose;
  struct Pinned* p = (struct Pinned*)((char*)f + pose->list);
  for (int i = 0; i < pose->parts; i++) if (p[i].part == wheel) add_wheel(STILL_X + (p[i].x >> 4), STILL_Y + (p[i].y >> 4), out);
  for (int i = 0; i < pose->parts; i++) if (p[i].part != wheel) add_part(f, &p[i], out);
}

void still_init(void){
  pictures = (unsigned short*)plat_shared_pages(CASTS * STILL_CELLS * 2);
  found = (short*)plat_shared_pages(FOUND * 2);
  open_wall = (int*)plat_shared_pages(HALL_H * HALL_WORDS * 4);
  if (!found || !open_wall) pictures = NULL;
}

void still_enter(int x, int y, int* moves, int wheel){
  hall_x0 = x - HALL_W / 2;
  hall_y0 = y - HALL_H;
  if (!pictures) return;
  for (int i = 0; i < HALL_H * HALL_WORDS; i++) open_wall[i] = 0;
  for (int i = 0; i < FOUND; i++) found[i] = 0;
  for (int i = 0; i < CASTS; i++) put_together(i, moves[i], wheel);
  if (hall_x0 < 0 || hall_y0 < 0) return;
  for (int j = 0; j < HALL_H; j++){
    unsigned short* wall = world_wall + (hall_y0 + j << WORLD_SHIFT) + hall_x0;
    for (int i = 0; i < HALL_W; i++) if (!wall[i]) open_wall[j * HALL_WORDS + (i >> 5)] |= 1 << (i & 31);
  }
}

/* ---- Coming and going ---- */

/* Bring the wall up to date where a statue stands or stood, in some of its rows.
 * Where two of them overlap the one with the lower number is in front. */
static void show(struct Still* s, int from, int to){
  for (int j = from; j < to; j++){
    int y = s->y - STILL_Y + j;
    int row = y - hall_y0;
    if (row < 0 || row >= HALL_H) continue;
    int x0 = s->x - STILL_X;
    int col = x0 - hall_x0;
    if (col < 0 || col + STILL_W > HALL_W) continue;
    unsigned short line[STILL_W];
    for (int i = 0; i < STILL_W; i++) line[i] = 0;
    for (int k = 0; k < 7; k++){
      struct Still* o = &stills[k];
      int off = s->x - o->x;
      int in = y - o->y + STILL_Y;
      if (!o->there || in < 0 || in >= STILL_H || num_abs(off) >= STILL_W) continue;
      unsigned short* picture = pictures + o->cast * STILL_CELLS + in * STILL_W;
      int step = 1;
      if (o->turned){
        picture += STILL_W - 1;
        step = -1;
      }
      int first = num_max(-off, 0);
      int last = num_min(STILL_W - off, STILL_W);
      picture += (first + off) * step;
      for (int i = first; i < last; i++, picture += step) if (!line[i]) line[i] = *picture;
    }
    unsigned short* wall = world_wall + (y << WORLD_SHIFT) + x0;
    int* open = open_wall + row * HALL_WORDS;
    for (int i = 0; i < STILL_W; i++, col++) if (open[col >> 5] >> (col & 31) & 1) wall[i] = line[i];
  }
}

void still_put(int i, int cast, int x, int y, int turned){
  struct Still* s = &stills[i];
  if (!pictures) return;
  s->there = 1;
  s->cast = cast;
  s->x = x >> 8;
  s->y = y >> 8;
  s->turned = turned;
  s->late = LAG + SLICES;
}

void still_take(int i){
  if (!stills[i].there) return;
  stills[i].there = 0;
  stills[i].late = LAG + SLICES;
}

int still_shows(int i){ return stills[i].there && !stills[i].late; }

void still_clear(void){
  for (int i = 0; i < 7; i++) if (stills[i].there || stills[i].late){
    stills[i].there = 0;
    stills[i].late = 0;
    show(&stills[i], 0, STILL_H);
  }
}

void still_tick(void){
  for (int i = 0; i < 7; i++){
    struct Still* s = &stills[i];
    if (!s->late) continue;
    if (--s->late < SLICES) show(s, (SLICES - 1 - s->late) * STILL_H / SLICES, (SLICES - s->late) * STILL_H / SLICES);
  }
}
