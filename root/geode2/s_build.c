/* Hands for large things (sand.h).
 *
 * In a picture of 320 x 236 a castle is not built block by block. With G one takes another
 * hand: for a line, a wall, a floor, a box and so on. The first click sets a corner, the second
 * the one opposite; between the two a frame of lights shows what it will be, and its measures
 * stand beside the cross. The right button builds with the block of the belt, the left one
 * clears. In survival play there are the line, the wall and the floor, and every block comes
 * out of the pack.
 *
 * A work may have ten thousands of blocks. It is done column by column over as many ticks as it
 * takes, a column's runs worked out once and the light in pieces when a square of columns is
 * finished, so that the picture goes on.
 *
 * Whatever is done here, and every single block of the hand as well, can be taken back with U,
 * and with Y put forward again: the history keeps for each block what is not there now, and
 * going back or forward exchanges the two. */
#include "s_ui.h"
#include "s_build.h"
#include "s_pack.h"
#include "plat.h"

#define HAND 0
#define LINE 1
#define WALL 2
#define FLOOR 3
#define BOX 4
#define HOLLOW 5
#define BALL 6
#define LAND 7
#define SWAP 8
#define COPY 9
#define PASTE 10
#define TOOLS 11
#define SURVIVAL_TOOLS 4             /* the hand, line, wall, floor */

static int tool;
static int row_time;                 /* ticks that the row of signs is still shown */
#define ROW_TIME 200
static int told_time;                /* ticks that the picture still says how far one has gone back */
#define TOLD 90
static int set;                      /* 1: the first corner is there */
static int from[3];                  /* it, in the window */
static int clears;                   /* the first click was the left one */
static int aim[3];                   /* where the cross points: the place that would be filled, or cleared */
static int aimed;
#define FAR_CREATIVE 48              /* blocks one reaches */
#define FAR_SURVIVAL 14
#define IN_AIR 7                     /* with nothing before one the corner hangs in the air */

/* ---- what is there to be done ---- */

/* A work in hand: everything in a box that belongs to its shape. */
struct Work {
  int kind;                          /* 0: none */
  int lo[3];                         /* the box, x, y, z */
  int hi[3];
  int a[3];                          /* the two corners as they were set */
  int b[3];
  int type;                          /* what comes there; 0: air */
  int x;                             /* the next column */
  int z;
  int square_x;                      /* the first one of the square it is in */
  int square_z;
};
static struct Work work;
#define COLUMNS_A_TICK 14
#define SQUARE 16                    /* columns along a side for which light is worked out together */

/* The history: works one after the other, each a stretch of `steps`. */
#define STEPS_MAX 200000
#define WORKS_MAX 48
static unsigned* steps;              /* x - 128 + X0 .. : dx | dz << 8 | y << 16 | type << 24, from the work's origin */
struct Past {
  int at;                            /* its first step, and how many */
  int count;
  int X;                             /* world place of dx = 0 */
  int Z;
};
static struct Past past[WORKS_MAX];
static int past_count;
static int past_now;                 /* so many of them are done; those after that have been taken back */
static int steps_used;
static int recording;

/* What a copy holds. */
#define CLIP_MOST 40
#define CLIP_CELLS 64000             /* CLIP_MOST to the third */
static unsigned char* clip;
static int clip_w;
static int clip_h;
static int clip_d;
static int clip_turn;                /* quarter turns */

/* Begin a new work in the history: what had been taken back is gone for good. */
static void past_begin(void){
  if (!steps) steps = (unsigned*)plat_alloc(STEPS_MAX * 4);
  if (!steps) return;
  past_count = past_now;
  steps_used = past_count ? past[past_count - 1].at + past[past_count - 1].count : 0;
  /* Too many, or no room: the oldest go. */
  while (past_count >= WORKS_MAX || (past_count && steps_used > STEPS_MAX * 3 / 4)){
    int off = past[1].at;
    if (past_count == 1){
      past_count = 0;
      steps_used = 0;
      break;
    }
    for (int i = off; i < steps_used; ++i) steps[i - off] = steps[i];
    for (int i = 1; i < past_count; ++i){
      past[i - 1] = past[i];
      past[i - 1].at -= off;
    }
    past_count -= 1;
    steps_used -= off;
  }
  struct Past* p = &past[past_count];
  p->at = steps_used;
  p->count = 0;
  p->X = win_x;
  p->Z = win_z;
  past_count += 1;
  past_now = past_count;
  recording = 1;
}

/* Remember what stood at a place before the work that goes on changes it. */
static void past_note(int x, int y, int z, int type){
  if (!recording || !steps || steps_used >= STEPS_MAX) return;
  struct Past* p = &past[past_count - 1];
  int dx = win_x + x - p->X;
  int dz = win_z + z - p->Z;
  if (dx < 0 || dz < 0 || dx > 255 || dz > 255) return;
  steps[steps_used] = (unsigned)(dx | dz << 8 | y << 16) | (unsigned)type << 24;
  steps_used += 1;
  p->count += 1;
}

void build_noted(int x, int y, int z, int before){
  past_begin();
  past_note(x, y, z, before);
  recording = 0;
}

void build_noted_both(int x, int y, int z, int before, int* other, int before_other){
  past_begin();
  past_note(x, y, z, before);
  past_note(other[0], other[1], other[2], before_other);
  recording = 0;
}

/* In survival play only what somebody has put there is taken back, and it goes into the pack; and
 * it is put forward again only out of the pack. What has been dug stays dug: who has the ore in
 * the pack is not to have it in the rock again as well. */
static int may_exchange(int x, int y, int z, int now, int then, int forward){
  if (sb.mode == SB_CREATIVE) return 1;
  int type = forward ? then : now;
  /* The upper half of a door and the head of a bed cost nothing, and stand only by the other one. */
  int half = type == BLOCK_DOOR_TOP || type == BLOCK_DOOR_OPEN_TOP || type == BLOCK_BED_HEAD;
  int item = type == BLOCK_DOOR_OPEN ? BLOCK_DOOR : type;
  if (forward){
    int other[3];
    if ((g_blocks[now].flags & BF_SOLID) || then == BLOCK_AIR) return 0;
    if (!half) return pack_take(item, 1);
    return fix_other(x, y, z, then, other) && (g_blocks[world_get(other[0], other[1], other[2])].flags & BF_SHAPE);
  }
  if ((g_blocks[then].flags & BF_SOLID) || now == BLOCK_AIR || (g_blocks[now].flags & BF_LIQUID)) return 0;
  if (!half) pack_give(item, 1);
  return 1;
}

/* Exchange a work with what the history has of it. */
static void exchange(struct Past* p, int forward){
  edit_begin();
  for (int k = 0; k < p->count; ++k){
    unsigned* s = &steps[p->at + (forward ? k : p->count - 1 - k)];
    int x = p->X - win_x + (int)(*s & 255);
    int z = p->Z - win_z + (int)(*s >> 8 & 255);
    int y = (int)(*s >> 16 & 127);
    if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W || !win_ready(x, z)) continue;
    int now = world_get(x, y, z);
    int then = (int)(*s >> 24);
    if (now == then || !may_exchange(x, y, z, now, then, forward)) continue;
    set_block(x, y, z, then);
    *s = (*s & 0x00FFFFFF) | (unsigned)now << 24;
  }
  edit_end();
  audio_effect(forward ? SFX_PLACE_STONE : SFX_BREAK_SOFT, 130);
}

/* ---- shapes ---- */

/* Does a place belong to the work's shape? */
static int belongs(struct Work* w, int x, int y, int z){
  if (w->kind == HOLLOW) return x == w->lo[0] || x == w->hi[0] || y == w->lo[1] || y == w->hi[1] || z == w->lo[2] || z == w->hi[2];
  if (w->kind == WALL || w->kind == LINE){
    /* Along the longer of its sides, one step after the other. */
    int dx = w->b[0] - w->a[0];
    int dz = w->b[2] - w->a[2];
    int dy = w->b[1] - w->a[1];
    int long_x = fx_abs(dx) >= fx_abs(dz);
    int n = fx_max(fx_abs(dx), fx_abs(dz));
    if (w->kind == LINE && fx_abs(dy) > n){
      int k = fx_abs(y - w->a[1]);
      int m = fx_abs(dy);
      return x == w->a[0] + (dx * k * 2 + (dx < 0 ? -m : m)) / (2 * m) && z == w->a[2] + (dz * k * 2 + (dz < 0 ? -m : m)) / (2 * m);
    }
    if (!n) return w->kind == WALL || y == w->a[1];
    int k = long_x ? fx_abs(x - w->a[0]) : fx_abs(z - w->a[2]);
    if (long_x ? z != w->a[2] + (dz * k * 2 + (dz < 0 ? -n : n)) / (2 * n) : x != w->a[0] + (dx * k * 2 + (dx < 0 ? -n : n)) / (2 * n)) return 0;
    return w->kind == WALL || y == w->a[1] + (dy * k * 2 + (dy < 0 ? -n : n)) / (2 * n);
  }
  if (w->kind == BALL){
    int r = (w->hi[0] - w->lo[0]) / 2;
    int dx = x - w->a[0];
    int dy = y - w->a[1];
    int dz = z - w->a[2];
    return dx * dx + dy * dy + dz * dz <= r * r + r;
  }
  return 1;
}

/* The block of the copy that comes to a place of the work's box, turned as it is. */
static int clip_at(int x, int y, int z){
  int w = clip_turn & 1 ? clip_d : clip_w;
  int d = clip_turn & 1 ? clip_w : clip_d;
  int cx = clip_turn == 0 ? x : clip_turn == 1 ? z : clip_turn == 2 ? w - 1 - x : d - 1 - z;
  int cz = clip_turn == 0 ? z : clip_turn == 1 ? w - 1 - x : clip_turn == 2 ? d - 1 - z : x;
  return clip[(cz * clip_w + cx) * clip_h + y];
}

/* The box and the corners of a work between two places. */
static void frame_work(struct Work* w, int kind, int* a, int* b){
  w->kind = kind;
  for (int i = 0; i < 3; ++i){
    w->a[i] = a[i];
    w->b[i] = b[i];
  }
  if (kind == FLOOR) w->b[1] = a[1];
  if (kind == BALL){
    int r = fx_min(fx_isqrt((unsigned)((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]) + (b[2] - a[2]) * (b[2] - a[2]))), 24);
    for (int i = 0; i < 3; ++i){
      w->lo[i] = a[i] - r;
      w->hi[i] = a[i] + r;
    }
  } else if (kind == PASTE){
    int wide = clip_turn & 1 ? clip_d : clip_w;
    int deep = clip_turn & 1 ? clip_w : clip_d;
    w->lo[0] = a[0] - wide / 2;
    w->lo[1] = a[1];
    w->lo[2] = a[2] - deep / 2;
    w->hi[0] = w->lo[0] + wide - 1;
    w->hi[1] = w->lo[1] + clip_h - 1;
    w->hi[2] = w->lo[2] + deep - 1;
  } else for (int i = 0; i < 3; ++i){
    w->lo[i] = fx_min(w->a[i], w->b[i]);
    w->hi[i] = fx_max(w->a[i], w->b[i]);
  }
}

/* The box stays inside the window and off the bottom of the world. */
static void fit(struct Work* w){
  for (int i = 0; i < 3; ++i){
    int most = i == 1 ? WORLD_H - 3 : WORLD_W - 1;
    w->lo[i] = fx_clamp(w->lo[i], i == 1 ? 2 : 0, most);
    w->hi[i] = fx_clamp(w->hi[i], w->lo[i], most);
  }
}

/* Go on with the work in hand. */
static void work_on(void){
  struct Work* w = &work;
  if (!w->kind) return;
  edit_begin();
  for (int n = 0; n < COLUMNS_A_TICK && w->kind; ++n){
    if (win_ready(w->x, w->z)){
      edit_column(1);
      for (int y = w->lo[1]; y <= w->hi[1]; ++y){
        int type = w->type;
        if (w->kind == PASTE) type = clip_at(w->x - w->lo[0], y - w->lo[1], w->z - w->lo[2]);
        else if (!belongs(w, w->x, y, w->z)) continue;
        int there = world_get(w->x, y, w->z);
        if (there == type || (g_blocks[there].dig == DIG_SHELL && sb.mode != SB_CREATIVE)) continue;
        if (sb.mode != SB_CREATIVE){
          /* Out of the pack, and only where there is room. */
          if (there != BLOCK_AIR && there != BLOCK_TUFT && !(g_blocks[there].flags & BF_LIQUID)) continue;
          if (!pack_take(type, 1)) continue;
        }
        past_note(w->x, y, w->z, there);
        set_block(w->x, y, w->z, type);
      }
      edit_column(0);
    }
    /* On, through one square of columns after the other. */
    w->x += 1;
    if (w->x <= w->hi[0] && w->x < w->square_x + SQUARE) continue;
    w->x = w->square_x;
    w->z += 1;
    if (w->z <= w->hi[2] && w->z < w->square_z + SQUARE) continue;
    /* This one is finished: its light. */
    edit_end();
    edit_begin();
    w->square_x += SQUARE;
    if (w->square_x > w->hi[0]){
      w->square_x = w->lo[0];
      w->square_z += SQUARE;
      if (w->square_z > w->hi[2]) w->kind = 0;
    }
    w->x = w->square_x;
    w->z = w->square_z;
  }
  edit_end();
  if (g_ticks % 5 == 0) audio_effect(w->type ? SFX_PLACE_SOFT + hand_voice(w->type) : SFX_BREAK_STONE, 90);
  if (!w->kind) recording = 0;
}

/* Begin what the two corners say. */
static void work_begin(int kind, int* a, int* b, int type){
  if (work.kind) return;
  frame_work(&work, kind, a, b);
  fit(&work);
  work.type = type;
  work.x = work.lo[0];
  work.z = work.lo[2];
  work.square_x = work.lo[0];
  work.square_z = work.lo[2];
  past_begin();
}

/* Keep what is in a box. */
static void copy_box(int* a, int* b){
  struct Work w;
  frame_work(&w, BOX, a, b);
  fit(&w);
  if (!clip) clip = (unsigned char*)plat_alloc(CLIP_CELLS);
  if (!clip) return;
  clip_w = fx_min(w.hi[0] - w.lo[0] + 1, CLIP_MOST);
  clip_h = fx_min(w.hi[1] - w.lo[1] + 1, CLIP_MOST);
  clip_d = fx_min(w.hi[2] - w.lo[2] + 1, CLIP_MOST);
  clip_turn = 0;
  for (int z = 0; z < clip_d; ++z) for (int x = 0; x < clip_w; ++x) for (int y = 0; y < clip_h; ++y)
    clip[(z * clip_w + x) * clip_h + y] = (unsigned char)world_get(w.lo[0] + x, w.lo[1] + y, w.lo[2] + z);
  tool = PASTE;
  audio_effect(SFX_LAMP_ON, 150);
}

/* All blocks of a kind that hang together become another kind. */
#define SWAP_MOST 4000
static void swap_from(int* a, int to){
  static int ring[SWAP_MOST];
  int kind = world_get(a[0], a[1], a[2]);
  int in = 1;
  if (kind == to || kind == BLOCK_AIR || g_blocks[kind].dig == DIG_SHELL) return;
  past_begin();
  edit_begin();
  ring[0] = a[0] | a[2] << 8 | a[1] << 16;
  past_note(a[0], a[1], a[2], kind);
  set_block(a[0], a[1], a[2], to);
  for (int out = 0; out < in; ++out){
    int x = ring[out] & 255;
    int z = ring[out] >> 8 & 255;
    int y = ring[out] >> 16;
    for (int d = 0; d < 6 && in < SWAP_MOST; ++d){
      int nx = x + dir_x[d];
      int ny = y + dir_y[d];
      int nz = z + dir_z[d];
      if (world_get(nx, ny, nz) != kind || ny < 2 || !win_ready(nx, nz)) continue;
      past_note(nx, ny, nz, kind);
      set_block(nx, ny, nz, to);
      ring[in++] = nx | nz << 8 | ny << 16;
    }
  }
  edit_end();
  recording = 0;
  audio_effect(SFX_PLACE_SOFT + hand_voice(to), 200);
}

/* Raise or lower the ground in a round patch by one, softer towards its rim. */
#define PATCH 4
static void mould(int* a, int up){
  past_begin();
  edit_begin();
  for (int dz = -PATCH; dz <= PATCH; ++dz){
    for (int dx = -PATCH; dx <= PATCH; ++dx){
      int x = a[0] + dx;
      int z = a[2] + dz;
      int far = dx * dx + dz * dz;
      if (far > PATCH * PATCH + 2 || x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W || !win_ready(x, z)) continue;
      if (far > 7 && fx_random(&g_seed, 20) < far) continue;
      /* The ground near the height that was aimed at. */
      int y = fx_min(a[1] + PATCH + 1, WORLD_H - 4);
      while (y > 3 && y > a[1] - PATCH - 3 && !(g_blocks[world_get(x, y, z)].flags & BF_SOLID)) y -= 1;
      int ground = world_get(x, y, z);
      if (!(g_blocks[ground].flags & BF_SOLID) || (g_blocks[ground].flags & BF_SHAPE) || y < 3) continue;
      if (up){
        int over = world_get(x, y + 1, z);
        int under = ground == BLOCK_GRASS || ground == BLOCK_MEADOW ? BLOCK_DIRT : ground;
        past_note(x, y + 1, z, over);
        set_block(x, y + 1, z, ground);
        if (under != ground){
          past_note(x, y, z, ground);
          set_block(x, y, z, under);
        }
      } else {
        int next = world_get(x, y - 1, z);
        past_note(x, y, z, ground);
        set_block(x, y, z, BLOCK_AIR);
        if ((ground == BLOCK_GRASS || ground == BLOCK_MEADOW) && next == BLOCK_DIRT){
          past_note(x, y - 1, z, next);
          set_block(x, y - 1, z, ground);
        }
      }
    }
  }
  edit_end();
  recording = 0;
  audio_effect(up ? SFX_PLACE_SOFT : SFX_BREAK_SOFT, 150);
}

/* ---- the hand ---- */

/* Where the cross points, farther than an arm reaches. With `clear` the block itself, else the
 * place before it; with nothing there a place in the air. */
static void find_aim(int clear){
  int far = sb.mode == SB_CREATIVE ? FAR_CREATIVE : FAR_SURVIVAL;
  aimed = 1;
  if (ray_cast(pl.x, pl.y + pl.eye, pl.z, look_x, look_y, look_z, far, 0)){
    int d = clear ? -1 : ray_face;
    aim[0] = ray_x + (d >= 0 ? dir_x[d] : 0);
    aim[1] = ray_y + (d >= 0 ? dir_y[d] : 0);
    aim[2] = ray_z + (d >= 0 ? dir_z[d] : 0);
    return;
  }
  aim[0] = (pl.x + look_x * IN_AIR) >> FIX_SHIFT;
  aim[1] = (pl.y + pl.eye + look_y * IN_AIR) >> FIX_SHIFT;
  aim[2] = (pl.z + look_z * IN_AIR) >> FIX_SHIFT;
}

/* So many tools there are for this way of playing. */
static int tools(void){ return sb.mode == SB_CREATIVE ? clip ? TOOLS : TOOLS - 1 : SURVIVAL_TOOLS; }

static void choose(int to){
  tool = (to + tools()) % tools();
  set = 0;
  row_time = ROW_TIME;
  audio_effect(SFX_MENU_MOVE, 90);
}

int build_tick(struct Input* in){
  static int land_wait;
  work_on();
  if (row_time > 0) row_time -= 1;
  if (land_wait > 0) land_wait -= 1;
  if (in->pressed & IN_BUILD) choose(row_time || tool ? (in->held & IN_RUN ? tool - 1 : tool + 1) : LINE);
  else if (row_time && in->scroll) choose(tool + in->scroll);
  /* The wheel is for the row while it is there; the figures are always for the belt. */
  if (row_time) in->scroll = 0;
  if (told_time > 0) told_time -= 1;
  if ((in->pressed & IN_UNDO) && !work.kind && past_now > 0){
    past_now -= 1;
    exchange(&past[past_now], 0);
    told_time = TOLD;
  }
  if ((in->pressed & IN_REDO) && !work.kind && past_now < past_count){
    exchange(&past[past_now], 1);
    past_now += 1;
    told_time = TOLD;
  }
  if (tool >= tools()) tool = HAND;
  if (tool == HAND){
    set = 0;
    return 0;
  }
  struct Stack* s = pack_hand();
  int type = s->count && s->item < 256 && !(g_blocks[s->item].flags & BF_SHAPE) ? s->item : 0;
  int put = in->pressed & IN_PUT;
  int cut = (in->pressed & IN_DIG) && sb.mode == SB_CREATIVE;
  find_aim(set ? clears : tool == SWAP || tool == COPY || (tool == LAND));
  if (put || cut || (in->held & (IN_PUT | IN_DIG))) row_time = fx_min(row_time, 40);
  if (tool == LAND){
    if ((in->held & (IN_PUT | IN_DIG)) && !land_wait){
      mould(aim, in->held & IN_PUT);
      land_wait = 12;
    }
    return 1;
  }
  if (!put && !cut) return 1;
  if (tool == SWAP){
    if (put && type) swap_from(aim, type);
    if (cut) swap_from(aim, BLOCK_AIR);
  } else if (tool == PASTE){
    if (put) work_begin(PASTE, aim, aim, 1);
    else clip_turn = (clip_turn + 1) & 3;
  } else if (!set){
    if (put && !type && tool != COPY) return 1;
    clears = cut && tool != COPY;
    find_aim(clears || tool == COPY);
    for (int i = 0; i < 3; ++i) from[i] = aim[i];
    set = 1;
    audio_effect(SFX_SWITCH, 120);
  } else if ((clears && put) || (!clears && cut && tool != COPY)){
    set = 0;                         /* the other button: never mind */
    audio_effect(SFX_MENU_BACK, 100);
  } else {
    set = 0;
    if (tool == COPY) copy_box(from, aim);
    else work_begin(tool, from, aim, clears ? BLOCK_AIR : type);
  }
  return 1;
}

/* ---- what one sees of it ---- */

#define DOTS_MOST 16
/* A line of lights along an edge of the frame: two for a block, but not too many. They are as large
 * from afar as close by, and every third is white and wanders: else they are lost in grass. */
static void edge(struct Frame* f, int x0, int y0, int z0, int x1, int y1, int z1, int colour){
  int n = fx_min((x1 - x0 + y1 - y0 + z1 - z0) * 2, DOTS_MOST);
  for (int k = 0; k <= n && n && f->spots < SPOTS_MAX; ++k){
    struct Spot* s = &f->spot[f->spots++];
    s->x = (x0 << FIX_SHIFT) + ((x1 - x0) << FIX_SHIFT) / n * k;
    s->y = (y0 << FIX_SHIFT) + ((y1 - y0) << FIX_SHIFT) / n * k;
    s->z = (z0 << FIX_SHIFT) + ((z1 - z0) << FIX_SHIFT) / n * k;
    s->size = (short)fx_clamp(3 + (fx_near_hypot(s->x - pl.x, s->z - pl.z) >> FIX_SHIFT + 2), 3, 14);
    s->colour = (short)((k + g_ticks / 9) % 3 ? colour : 0xFFF);
    s->glow = 8;
    s->over = 1;
  }
}

/* The frame of what would be done now. */
static void draw_frame(struct Frame* f, struct Work* w, int colour){
  int x0 = w->lo[0];
  int y0 = w->lo[1];
  int z0 = w->lo[2];
  int x1 = w->hi[0] + 1;
  int y1 = w->hi[1] + 1;
  int z1 = w->hi[2] + 1;
  for (int k = 0; k < 4; ++k){
    int a = k & 1;
    int b = k >> 1;
    edge(f, x0, a ? y1 : y0, b ? z1 : z0, x1, a ? y1 : y0, b ? z1 : z0, colour);
    edge(f, a ? x1 : x0, y0, b ? z1 : z0, a ? x1 : x0, y1, b ? z1 : z0, colour);
    edge(f, a ? x1 : x0, b ? y1 : y0, z0, a ? x1 : x0, b ? y1 : y0, z1, colour);
  }
}

void build_frame(struct Frame* f, int x, int y, int z, int w, int h, int d, int colour){
  struct Work box;
  box.lo[0] = x;
  box.lo[1] = y;
  box.lo[2] = z;
  box.hi[0] = x + w - 1;
  box.hi[1] = y + h - 1;
  box.hi[2] = z + d - 1;
  draw_frame(f, &box, colour);
}

#define ROW_X 60
#define ROW_Y 6
void build_draw(struct Frame* f){
  static char* names[TOOLS] = {"HAND", "LINE", "WALL", "FLOOR", "BOX", "HOLLOW", "BALL", "LAND", "SWAP", "COPY", "PASTE"};
  static int signs[TOOLS] = {SICON_BUILD_HAND, SICON_BUILD_LINE, SICON_BUILD_WALL, SICON_BUILD_FLOOR, SICON_BUILD_BOX, SICON_BUILD_HOLLOW, SICON_BUILD_BALL, SICON_BUILD_LAND, SICON_BUILD_SWAP, SICON_BUILD_COPY, SICON_BUILD_PASTE};
  if (work.kind) draw_frame(f, &work, 0x5BF);
  else if (tool != HAND && aimed && !pack_open() && !map_open()){
    struct Work w;
    int colour = set && clears ? 0x44F : 0x8EF;
    if (tool == PASTE) frame_work(&w, PASTE, aim, aim);
    else frame_work(&w, tool == SWAP || tool == LAND || !set ? BOX : tool == COPY ? BOX : tool, set ? from : aim, aim);
    fit(&w);
    draw_frame(f, &w, colour);
    if (set || tool == PASTE){
      int x = VIEW_W / 2 + 10;
      int y = VIEW_H / 2 + 8;
      x = ui_number(f, w.hi[0] - w.lo[0] + 1, x, y, 0) + 5;
      x = ui_number(f, w.hi[1] - w.lo[1] + 1, x, y, 0) + 5;
      ui_number(f, w.hi[2] - w.lo[2] + 1, x, y, 0);
    }
  }
  if (told_time){
    /* How many works can still be taken back, of how many there are. */
    ui_sign(f, SICON_BACK, 8, 30, told_time < 16 ? 8 - told_time / 2 : 0);
    ui_number(f, past_now, 24, 32, 0);
    hud_box(f, 24, 42, 40, 2, 0x433, 0);
    hud_box(f, 24, 42, past_count ? 40 * past_now / past_count : 0, 2, UI_GOLD, 0);
  }
  if (!row_time && tool == HAND) return;
  int n = tools();
  int fade = row_time ? 0 : 4;
  if (row_time){
    ui_pane(f, ROW_X, ROW_Y, n * 18 + 4, 20);
    for (int i = 0; i < n; ++i){
      ui_sign(f, signs[i], ROW_X + 4 + i * 18, ROW_Y + 3, i == tool ? 0 : 4);
      if (i == tool) ui_frame(f, ROW_X + 3 + i * 18, ROW_Y + 2, 16, 16, UI_GOLD);
    }
    hud_text(f, ROW_X + 11 + tool * 18 - hud_width(names[tool]) / 2, ROW_Y + 24, names[tool], 0);
  } else ui_sign(f, signs[tool], 6, 6, fade);
}

void build_shift(int dx, int dz){
  from[0] -= dx;
  from[2] -= dz;
  if (!work.kind) return;
  work.lo[0] -= dx;
  work.hi[0] -= dx;
  work.lo[2] -= dz;
  work.hi[2] -= dz;
  work.a[0] -= dx;
  work.b[0] -= dx;
  work.a[2] -= dz;
  work.b[2] -= dz;
  work.x -= dx;
  work.z -= dz;
  work.square_x -= dx;
  work.square_z -= dz;
}

void build_clear(void){
  tool = HAND;
  set = 0;
  row_time = 0;
  work.kind = 0;
  past_count = 0;
  past_now = 0;
  recording = 0;
}
