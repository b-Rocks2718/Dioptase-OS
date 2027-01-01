/* Models: everything in the world that is not a block, made of small voxels
 * (tools/vox.py). A model is drawn into the fan after the blocks of the same piece of
 * work, with the depth of every pixel to tell what is in front.
 *
 * It is a small world of its own, and drawn like one: the ray of a column of the fan is
 * turned into the model's grid and goes from column of voxels to column of voxels. In
 * each, the runs of voxels meet the rows: their sides where the ray enters, their tops
 * or undersides until it leaves. From front to back nothing is drawn twice, for the
 * rows that are already covered are kept as one stretch, and a figure that is solid
 * inside has covered everything after its first few voxels.
 *
 * Light: one brightness for the whole thing, from the air it stands in and the lamp of
 * the player, and a share of it for every side by where it looks. */
#include "geo.h"
#include "plat.h"
#include "frame.h"
#include "body.h"
#include "assets.h"
#include "gfx_defs.h"

#define MODEL_MAGIC 0x324C444D
/* What models.dat says of a model: eight words. */
struct ModelHead {
  int at;                            /* where its data begin in the file */
  int w;                             /* voxels along x, z, y */
  int d;
  int h;
  int scale;                         /* voxels to the metre: 4, 8 or 16 */
  int anchor_x;                      /* the point that stands on its place, in 1/16 voxels */
  int anchor_z;
  int poses;
};
static struct ModelHead* heads;
static unsigned char* file;
static int model_count;

/* A model that this picture may show. */
struct Seen {
  unsigned short* pose;
  int w;
  int d;
  int h;
  int sin;                           /* of its turn, 16.16 times voxels to the metre */
  int cos;
  int scale;
  int eye_x;                         /* the eye in its grid, in 16.16 voxels */
  int eye_z;
  int eye_y;                         /* and over its ground */
  int forward;                       /* its place before the camera, 16.16 blocks */
  int right;
  int radius;
  int fog;
  unsigned short* shade[10];         /* for top, bottom and the four sides two rows each, by the pixel's row */
  unsigned short* under[2];
};
static struct Seen* seen;
static unsigned char* order;         /* their numbers, the nearest first */
static int seen_count;
static int cam_forward_x;
static int cam_forward_z;

#ifndef GEO_HOST
/* The assembler has its own field offsets. Check them before allocating workers. */
static int figure_offsets(void);
#endif

/* Keep the mapped poses alive while workers read their shared voxel runs. */
int models_load(char* path){
#ifndef GEO_HOST
  if (!figure_offsets()){
    plat_log("geode2 models_load: check the figure offsets in figures.s against model.c\n", NULL);
    return -1;
  }
#endif
  int bytes = 0;
  file = (unsigned char*)plat_map_file(path, &bytes);
  int* head = (int*)file;
  if (!file || bytes < 8 || head[0] != MODEL_MAGIC){
    int args[1];
    args[0] = (int)path;
    plat_log("geode2: %s is missing or not a file of models (run tools/gen_models.py)\n", args);
    return -1;
  }
  model_count = head[1];
  heads = (struct ModelHead*)(head + 2);
  seen = (struct Seen*)plat_alloc(DRAWN_MODELS * sizeof(struct Seen));
  order = (unsigned char*)plat_alloc(DRAWN_MODELS);
  return seen && order ? 0 : -1;
}

/* The light at a place in the world, 0..255, and its hue. */
static int light_there(int x, int y, int z, int* hue){
  int bx = x >> FIX_SHIFT;
  int by = y >> FIX_SHIFT;
  int bz = z >> FIX_SHIFT;
  *hue = HUE_WARM;
  if (bx < 0 || by < 0 || bz < 0 || bx >= WORLD_W || by >= WORLD_H || bz >= WORLD_W) return 0;
  int cell = CELL(bx, bz);
  int lite = g_lite[(cell << COLUMN_SHIFT) + by];
  if (lite & LITE_BLOCKED) return 0;
  int glow = g_lighting->glow[LITE_GLOW(lite) * 2];
  int sun = g_lighting->sun[LITE_SUN(lite)] * g_day[cell] >> 8;
  if (sun > glow){
    *hue = g_lighting->sun_hue;
    return fx_min(sun + (glow >> 1), 255);
  }
  *hue = LITE_HUE(lite);
  return fx_min(glow + (sun >> 1), 255);
}

/* Two shade rows, for even and odd rows of the picture, that together come to a
 * brightness of 0..255. */
static void two_rows(unsigned short** to, unsigned short* slot, int bright){
  int level = fx_clamp(bright, 0, 247);
  to[0] = slot + ((level >> 3) << 8);
  to[1] = slot + (((level + 4) >> 3) << 8);
}

/* Whatever has just been hit is seen for a moment in colours that are three quarters white. */
static unsigned short flash_row[256];
static void flash_begin(void){
  for (int i = 0; i < 256; ++i){
    int c = g_palette[i];
    flash_row[i] = (unsigned short)((((c >> 8 & 15) >> 2) + 12) << 8 | (((c >> 4 & 15) >> 2) + 12) << 4 | (((c & 15) >> 2) + 12));
  }
}

/* Prepare one model for the picture, if it can be in it. */
static void see(struct Camera* cam, struct ModelDraw* m){
  struct Seen* s = &seen[seen_count];
  if (m->model < 0 || m->model >= model_count) return;
  struct ModelHead* h = &heads[m->model];
  int dx = m->x - cam->x;
  int dz = m->z - cam->z;
  if (fx_abs(dx) > g_lighting->view_dist || fx_abs(dz) > g_lighting->view_dist) return;
  int shift = h->scale == 16 ? 4 : h->scale == 8 ? 3 : 2;
  s->forward = FXMUL(dx, cam_forward_x) + FXMUL(dz, cam_forward_z);
  s->right = FXMUL(dz, cam_forward_x) - FXMUL(dx, cam_forward_z);
  s->radius = (fx_max(h->w, h->d) << FIX_SHIFT) * 3 / 4 >> shift;
  if (s->forward < -s->radius || fx_abs(s->right) > s->forward + s->radius * 2 + FIX_ONE) return;
  s->w = h->w;
  s->d = h->d;
  s->h = h->h;
  s->scale = shift;
  s->sin = fx_sin(m->yaw);
  s->cos = fx_cos(m->yaw);
  /* From the world into the grid: the model looks along its z, and its x goes to its
   * left. */
  int ex = -dx;
  int ez = -dz;
  s->eye_x = ((FXMUL(ex, s->sin) - FXMUL(ez, s->cos)) << shift) + (h->anchor_x << 12);
  s->eye_z = ((FXMUL(ex, s->cos) + FXMUL(ez, s->sin)) << shift) + (h->anchor_z << 12);
  s->eye_y = (cam->y - m->y) << shift;
  /* Whoever stands on a lamp or in a bush has their eye in it: a small thing is left out then,
   * for what one saw would be the inside of a voxel. */
  if (h->w <= 2 << shift && h->d <= 2 << shift && s->eye_x > 0 && s->eye_z > 0 && s->eye_x >> FIX_SHIFT < h->w && s->eye_z >> FIX_SHIFT < h->d && s->eye_y > 0 && s->eye_y >> FIX_SHIFT < h->h) return;
  unsigned char* data = file + h->at;
  int pose = m->pose >= 0 && m->pose < h->poses ? m->pose : 0;
  s->pose = (unsigned short*)(data + ((int*)data)[pose]);

  /* Light. The middle of the thing is where it is measured. */
  int hue = 0;
  int middle = m->y + ((h->h << (FIX_SHIFT - 1)) >> shift);
  int bright = light_there(m->x, middle, m->z, &hue);
  if (bright == 0) bright = light_there(m->x, m->y + FIX_ONE / 4, m->z, &hue);
  if (m->hue != HUE_OWN && m->hue != HUE_FLASH) hue = m->hue;
  bright = fx_max(bright, m->bright);
  int away = fx_near_hypot(fx_near_hypot(dx, dz), middle - cam->y);
  int index = (away >> 13) * g_lighting->lamp_scale >> 8;
  int lamp = index > 255 ? 0 : g_lighting->lamp[index];
  int mix = lamp * 5 < bright ? 0 : lamp < bright ? 1 : lamp < bright * 5 ? 2 : 3;
  int sum = fx_min(bright > lamp ? bright + (lamp >> 1) : lamp + (bright >> 1), 255);
  unsigned short* slot = g_shade + ((mix * HUES + hue) << 13);
  two_rows(&s->shade[0], slot, sum);
  two_rows(s->under, slot, sum >> 1);
  for (int side = 0; side < 4; ++side){
    /* The sides look along -x, +x, -z, +z of the grid; in the world that is this
     * angle, and light comes a little from the north-west. */
    int turn = side == 0 ? 1024 : side == 1 ? -1024 : side == 2 ? 2048 : 0;
    int toward = fx_cos(m->yaw + turn - 2560);
    two_rows(&s->shade[2 + side * 2], slot, sum * (170 + (toward * 45 >> FIX_SHIFT)) >> 8);
  }
  if (m->hue == HUE_FLASH){
    for (int i = 0; i < 10; ++i) s->shade[i] = flash_row;
    s->under[0] = flash_row;
    s->under[1] = flash_row;
  }
  s->fog = fx_clamp((away - g_lighting->tex_dist) >> g_lighting->fog_shift, 0, FOG_LEVELS - 1);
  seen_count += 1;
}

static void see_bodies(struct Frame* f);

void models_begin(struct Frame* f){
  seen_count = 0;
  if (!flash_row[0]) flash_begin();
  cam_forward_x = fx_cos(f->cam.yaw);
  cam_forward_z = fx_sin(f->cam.yaw);
  for (int i = 0; i < f->models; ++i) see(&f->cam, &f->model[i]);
  /* What is near is drawn first and hides what is behind it. */
  for (int i = 0; i < seen_count; ++i){
    int k = i;
    int at = seen[i].forward - seen[i].radius;
    while (k > 0 && seen[order[k - 1]].forward - seen[order[k - 1]].radius > at){
      order[k] = order[k - 1];
      k -= 1;
    }
    order[k] = (unsigned char)i;
  }
  see_bodies(f);
}

/* What stays the same for one column of one model. */
/* The same pitch and forward scale apply to every figure in this piece. */
struct Projection {
  int first;
  int end;
  int forward;
  int sine;
  int cosine;
};
static struct Projection projection;
static unsigned short* out;
static unsigned short* deep;
/* The rows this figure has covered in this column: [cover_top, cover_end). */
static int cover_top;
static int cover_end;

/* The first row whose ray is below a height `rise` over the eye (16.16 voxels) at the
 * distance d (16.16 voxels, in the band's units). */
static int row_at(int rise, int d){
  /* In 1/128 voxels, so that the products with 2.14 sines fit. */
  int up = rise >> 9;
  int depth = FXMUL(d, projection.forward) >> 9;
  int over = depth * (g_view->cos_pitch >> 2) + up * (g_view->sin_pitch >> 2);
  if (over <= 0) return g_view->sin_pitch < 0 ? projection.first : projection.end;
  int side = up * (g_view->cos_pitch >> 2) - depth * (g_view->sin_pitch >> 2);
  int scale = over / FOCAL;
  int r = VIEW_H / 2 - side / (scale == 0 ? 1 : scale);
  return r < projection.first ? projection.first : r > projection.end ? projection.end : r;
}

/* The colour of a voxel in shade, seen through the air between. */
#define MIST(s, pixel) ((s)->fog ? g_fog[((s)->fog << 12) + ((pixel) & 0xFFF)] : (pixel))

/* What a stretch of rows is painted with. */
struct Paint {
  int depth;
  int even;                          /* the pixels of a flat part, for even and odd rows */
  int odd;
  int eye;                           /* of a side: the eye's height in 16.16 voxels, */
  int y0;                            /* the lowest voxel of the run and the first over it, */
  int y1;
  unsigned char* colours;            /* and their colours from y0 on */
  unsigned short** shade;
  struct Seen* of;
  unsigned short* fog;               /* optional palette for this model's distance */
};
static struct Paint paint;

/* The side of a run at a distance d3 (as tau takes it), from row r upwards: until the rays go over
 * `high` or the row `first` is done. Returns the first row that is not. One voxel mostly covers
 * several rows: its two pixels are worked out once. */
static int side_up(int r, int first, int d3, int high){
  int* tau = g_view->tau;
  int top = -0x7FFFFFFF;             /* how high the voxel in hand reaches */
  int even = 0;
  int odd = 0;
  while (r >= first){
    int h = MULH(d3, tau[r]) << 1;
    if (h >= high) break;
    if (h >= top){
      int y = fx_clamp((h + paint.eye) >> FIX_SHIFT, paint.y0, paint.y1 - 1);
      int texel = paint.colours[y - paint.y0];
      even = MIST(paint.of, paint.shade[0][texel]);
      odd = MIST(paint.of, paint.shade[1][texel]);
      top = y == paint.y1 - 1 ? 0x7FFFFFFF : ((y + 1) << FIX_SHIFT) - paint.eye;
    }
    if (deep[r] > paint.depth){
      deep[r] = (unsigned short)paint.depth;
      out[r] = (unsigned short)(r & 1 ? odd : even);
    }
    r -= 1;
  }
  return r;
}

/* The same downwards, until the rays go under `low`. */
static int side_down(int r, int last, int d3, int low){
  int* tau = g_view->tau;
  int foot = 0x7FFFFFFF;
  int even = 0;
  int odd = 0;
  while (r < last){
    int h = MULH(d3, tau[r]) << 1;
    if (h < low) break;
    if (h < foot){
      int y = fx_clamp((h + paint.eye) >> FIX_SHIFT, paint.y0, paint.y1 - 1);
      int texel = paint.colours[y - paint.y0];
      even = MIST(paint.of, paint.shade[0][texel]);
      odd = MIST(paint.of, paint.shade[1][texel]);
      foot = y == paint.y0 ? -0x7FFFFFFF : (y << FIX_SHIFT) - paint.eye;
    }
    if (deep[r] > paint.depth){
      deep[r] = (unsigned short)paint.depth;
      out[r] = (unsigned short)(r & 1 ? odd : even);
    }
    r += 1;
  }
  return r;
}

/* The top of a run, whose far edge is at d3, from row r upwards; and an underside downwards. */
static int flat_up(int r, int first, int d3, int high){
  int* tau = g_view->tau;
  while (r >= first && MULH(d3, tau[r]) << 1 < high){
    if (deep[r] > paint.depth){
      deep[r] = (unsigned short)paint.depth;
      out[r] = (unsigned short)(r & 1 ? paint.odd : paint.even);
    }
    r -= 1;
  }
  return r;
}
static int flat_down(int r, int last, int d3, int low){
  int* tau = g_view->tau;
  while (r < last && MULH(d3, tau[r]) << 1 >= low){
    if (deep[r] > paint.depth){
      deep[r] = (unsigned short)paint.depth;
      out[r] = (unsigned short)(r & 1 ? paint.odd : paint.even);
    }
    r += 1;
  }
  return r;
}

/* One colour in the rows from `from` to before `to`, without looking at heights. */
static void flat_rows(int from, int to){
  for (int r = from; r < to; ++r){
    if (deep[r] <= paint.depth) continue;
    deep[r] = (unsigned short)paint.depth;
    out[r] = (unsigned short)(r & 1 ? paint.odd : paint.even);
  }
}

/* The two pixels of a flat part. */
static void flat_colour(struct Seen* s, unsigned short** shade, int texel){
  paint.even = MIST(s, shade[0][texel]);
  paint.odd = MIST(s, shade[1][texel]);
}

/* The way of a ray through the columns of voxels of a figure. */
struct March {
  unsigned short* pose;
  unsigned short* here;              /* the entry of the column it is in */
  int next_x;                        /* the distances at which it leaves that, on either axis */
  int next_z;
  int delta_x;
  int delta_z;
  int step_x;                        /* to the entry of the next one */
  int step_z;
  int left_x;                        /* columns until the figure ends */
  int left_z;
  int d_in;                          /* where it has entered this one, */
  int d_out;                         /* and where it leaves the figure */
  int eye;                           /* its height in 16.16 voxels */
  int scale;                         /* from distances to those that tau takes */
  int side;                          /* 1 it has come in along x, 2 along z */
  int shuts;                         /* 1: something is covered already: */
  int top;                           /* tau of the row above that, */
  int low;                           /* and of the row below */
};

#ifndef GEO_HOST
extern int figure_layout[32];
/* Project one boundary with the same truncation and clipping as row_at. */
int figure_row(int rise, int distance, struct Projection* p);
/* Paint towards an exclusive stop row. The start and stop determine direction. */
int figure_side(int row, int stop, int d3, int edge, struct Paint* p, int* tau,
                unsigned short* pixels, unsigned short* depths);
/* Advance the private cursor without spilling the ray between empty cells. */
int figure_march(struct March* m);

/* Check the assembler against the compiler before either can touch a picture. */
static int figure_offsets(void){
  struct March m;
  int i = 0;
  if (figure_layout[i++] != (int)&m.pose - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.here - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.next_x - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.next_z - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.delta_x - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.delta_z - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.step_x - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.step_z - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.left_x - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.left_z - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.d_in - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.d_out - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.eye - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.scale - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.side - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.shuts - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.top - (int)&m) return 0;
  if (figure_layout[i++] != (int)&m.low - (int)&m) return 0;
  if (figure_layout[i++] != (int)&paint.depth - (int)&paint) return 0;
  if (figure_layout[i++] != (int)&paint.eye - (int)&paint) return 0;
  if (figure_layout[i++] != (int)&paint.y0 - (int)&paint) return 0;
  if (figure_layout[i++] != (int)&paint.y1 - (int)&paint) return 0;
  if (figure_layout[i++] != (int)&paint.colours - (int)&paint) return 0;
  if (figure_layout[i++] != (int)&paint.shade - (int)&paint) return 0;
  if (figure_layout[i++] != (int)&paint.fog - (int)&paint) return 0;
  if (figure_layout[i++] != (int)&projection.first - (int)&projection) return 0;
  if (figure_layout[i++] != (int)&projection.end - (int)&projection) return 0;
  if (figure_layout[i++] != (int)&projection.forward - (int)&projection) return 0;
  if (figure_layout[i++] != (int)&projection.sine - (int)&projection) return 0;
  if (figure_layout[i++] != (int)&projection.cosine - (int)&projection) return 0;
  if (figure_layout[i++] != FOCAL || figure_layout[i] != VIEW_H / 2) return 0;
  return 1;
}
#endif

/* On to the next column in which there is anything to be seen: 0 if there is none. Most of a large
 * figure is empty or stands behind what is there already; how high over the eye a column would have
 * to reach, or how low, to be seen past that, is one product. Half a pixel to spare, for the rows
 * are worked out in another way. */
static int march(struct March* m){
  unsigned short* here = m->here;
  int next_x = m->next_x;
  int next_z = m->next_z;
  int left_x = m->left_x;
  int left_z = m->left_z;
  for (;;){
    int d;
    int side;
    if (next_x < next_z){
      d = next_x;
      left_x -= 1;
      next_x += m->delta_x;
      here += m->step_x;
      side = 1;
    } else {
      d = next_z;
      left_z -= 1;
      next_z += m->delta_z;
      here += m->step_z;
      side = 2;
    }
    if ((left_x | left_z) < 0 || d >= m->d_out) return 0;
    int at = *here;
    if (!at) continue;
    if (m->shuts){
      unsigned short* p = m->pose + at;
      if (*p == 1){
        int near = d << m->scale;
        int far = fx_min(next_x < next_z ? next_x : next_z, m->d_out) << m->scale;
        int high = ((p[1] >> 8) << FIX_SHIFT) - m->eye;
        int low = ((p[1] & 255) << FIX_SHIFT) - m->eye;
        int spare = near >> 11;
        if ((m->top == 0x7FFFFFFF || high + spare <= MULH(high < 0 ? far : near, m->top) << 1) &&
            (m->low == -0x7FFFFFFF || low - spare >= MULH(low > 0 ? far : near, m->low) << 1)) continue;
      }
    }
    m->here = here;
    m->next_x = next_x;
    m->next_z = next_z;
    m->left_x = left_x;
    m->left_z = left_z;
    m->d_in = d;
    m->side = side;
    return 1;
  }
}

/* Keep the comparison pass entirely in C, including the empty first cell. */
#ifdef GEO_HOST
#define advance(m) march(m)
#else
#define advance(m) (g_render_plain ? march(m) : figure_march(m))
#endif

/* Dispatch at the caller so the reference routines need no stack frame on
 * the fast path. Both side callers start inside the requested interval. */
#ifdef GEO_HOST
#define project_row(h,d) row_at(h,d)
#define paint_up(r,end,d,h) side_up(r,end,d,h)
#define paint_down(r,end,d,h) side_down(r,end,d,h)
#else
#define project_row(h,d) (g_render_plain ? row_at(h,d) : figure_row(h,d,&projection))
#define paint_up(r,end,d,h) (g_render_plain ? side_up(r,end,d,h) : figure_side(r,(end)-1,d,h,&paint,g_view->tau,out,deep))
#define paint_down(r,end,d,h) (g_render_plain ? side_down(r,end,d,h) : figure_side(r,end,d,h,&paint,g_view->tau,out,deep))
#endif

/* One model in one column of the fan, whose ray goes along (rx, rz). */
static void column(struct Seen* s, int rx, int rz){
  /* The ray in the grid, in voxels per unit of distance. */
  int gx = FXMUL(rx, s->sin) - FXMUL(rz, s->cos);
  int gz = FXMUL(rx, s->cos) + FXMUL(rz, s->sin);
  int ox = s->eye_x >> s->scale;     /* the eye in blocks, like the ray */
  int oz = s->eye_z >> s->scale;
  int side_w = (s->w << FIX_SHIFT) >> s->scale;
  int side_d = (s->d << FIX_SHIFT) >> s->scale;
  int ax = fx_abs(gx);
  int az = fx_abs(gz);
  int d_in = 64;
  int d_out = FX_RECIP_MAX;
  int entered = -1;
  /* Where it is inside the box. */
  int inv_x = ax < 64 ? 0 : fx_recip(ax);
  int inv_z = az < 64 ? 0 : fx_recip(az);
  if (inv_x){
    int near = fx_mul(gx > 0 ? -ox : ox - side_w, inv_x);
    int far = fx_mul(gx > 0 ? side_w - ox : ox, inv_x);
    if (near > d_in){ d_in = near; entered = gx > 0 ? 0 : 1; }
    if (far < d_out) d_out = far;
  } else if (ox < 0 || ox >= side_w) return;
  if (inv_z){
    int near = fx_mul(gz > 0 ? -oz : oz - side_d, inv_z);
    int far = fx_mul(gz > 0 ? side_d - oz : oz, inv_z);
    if (near > d_in){ d_in = near; entered = gz > 0 ? 2 : 3; }
    if (far < d_out) d_out = far;
  } else if (oz < 0 || oz >= side_d) return;
  if (d_in >= d_out) return;

  /* The first voxel column, and the way to the next borders. */
  int px = (ox + fx_mul(d_in, gx)) << s->scale;
  int pz = (oz + fx_mul(d_in, gz)) << s->scale;
  int x = fx_clamp(px >> FIX_SHIFT, 0, s->w - 1);
  int z = fx_clamp(pz >> FIX_SHIFT, 0, s->d - 1);
  if (entered == 0) x = 0;
  if (entered == 1) x = s->w - 1;
  if (entered == 2) z = 0;
  if (entered == 3) z = s->d - 1;
  int step_x = gx > 0 ? 1 : -1;
  int delta_x = inv_x ? inv_x >> s->scale : FX_RECIP_MAX;
  int delta_z = inv_z ? inv_z >> s->scale : FX_RECIP_MAX;
  int next_x = inv_x ? fx_mul(((gx > 0 ? x + 1 : x) << (FIX_SHIFT - s->scale)) - ox, gx > 0 ? inv_x : -inv_x) : FX_RECIP_MAX;
  int next_z = inv_z ? fx_mul(((gz > 0 ? z + 1 : z) << (FIX_SHIFT - s->scale)) - oz, gz > 0 ? inv_z : -inv_z) : FX_RECIP_MAX;
  int eye = s->eye_y >> FIX_SHIFT;
  cover_top = 0;
  cover_end = 0;
  /* All rows the model can have in this column: when they are covered, it is done. */
  int first = fx_min(project_row((s->h << FIX_SHIFT) - s->eye_y, d_in << s->scale), project_row((s->h << FIX_SHIFT) - s->eye_y, d_out << s->scale));
  int last = fx_max(project_row(-s->eye_y, d_in << s->scale), project_row(-s->eye_y, d_out << s->scale));
  /* Rows in which something nearer stands already show nothing of it. */
  int nearest = d_in >> DEPTH_SHIFT;
  while (first < last && deep[first] <= nearest) first += 1;
  while (first < last && deep[last - 1] <= nearest) last -= 1;
  if (first >= last) return;
  struct March m;
  m.pose = s->pose;
  m.here = s->pose + z * s->w + x;
  m.next_x = next_x;
  m.next_z = next_z;
  m.delta_x = delta_x;
  m.delta_z = delta_z;
  m.step_x = step_x;
  m.step_z = gz > 0 ? s->w : -s->w;
  m.left_x = gx > 0 ? s->w - 1 - x : x;
  m.left_z = gz > 0 ? s->d - 1 - z : z;
  m.d_in = d_in;
  m.d_out = d_out;
  m.eye = s->eye_y;
  m.scale = s->scale + 2;
  m.side = 0;
  m.shuts = 0;
  int in_x = gx > 0 ? 0 : 1;
  int in_z = gz > 0 ? 2 : 3;
  if (!*m.here){
    if (!advance(&m)) return;
    entered = m.side == 1 ? in_x : in_z;
  }
  paint.of = s;
  paint.fog = s->fog ? g_fog + (s->fog << 12) : NULL;
  paint.eye = s->eye_y;
  for (;;){
    unsigned short* p = m.pose + *m.here;
    int d_next = m.next_x < m.next_z ? m.next_x : m.next_z;
    if (d_next > d_out) d_next = d_out;
    int count = *p++;
    int near = m.d_in << s->scale;
    int far = d_next << s->scale;
    paint.depth = m.d_in >> DEPTH_SHIFT;
    paint.shade = &s->shade[2 + entered * 2];
    for (; count > 0; --count){
      int y0 = *p & 255;
      int y1 = *p >> 8;
      unsigned char* colours = (unsigned char*)(p + 1);
      p += 1 + ((y1 - y0 + 1) >> 1);
      int high = (y1 << FIX_SHIFT) - s->eye_y;
      int low = (y0 << FIX_SHIFT) - s->eye_y;
      paint.colours = colours;
      paint.y0 = y0;
      paint.y1 = y1;
      if (cover_top < cover_end){
        /* What is there already grows at both ends, if this run reaches it. */
        int up = cover_top - 1;
        int down = cover_end;
        int over = up >= first && MULH(near << 2, g_view->tau[up]) << 1 < low;
        int under = down < last && MULH(near << 2, g_view->tau[down]) << 1 >= high;
        if (!over && !under){
          if (up >= first){
            if (entered >= 0) up = paint_up(up, first, near << 2, high);
            if (y1 <= eye && up >= first){
              flat_colour(s, s->shade, colours[y1 - y0 - 1]);
              up = flat_up(up, first, far << 2, high);
            }
            cover_top = up + 1;
          }
          if (down < last){
            if (entered >= 0) down = paint_down(down, last, near << 2, low);
            if (y0 > eye && down < last){
              flat_colour(s, s->under, colours[0]);
              down = flat_down(down, last, far << 2, low);
            }
            cover_end = down;
          }
          continue;
        }
      }
      /* The first one, or one that stands apart from what is there. */
      int side_top = fx_max(project_row(high, near), first);
      int side_end = fx_min(project_row(low, near), last);
      int top = side_top;
      int end = side_end;
      if (entered >= 0 && side_top < side_end) paint_up(side_end - 1, side_top, near << 2, 0x7FFFFFFF);
      if (y1 <= eye){
        top = fx_max(project_row(high, far), first);
        flat_colour(s, s->shade, colours[y1 - y0 - 1]);
        flat_rows(top, fx_min(side_top, last));
      }
      if (y0 > eye){
        end = fx_min(project_row(low, far), last);
        flat_colour(s, s->under, colours[0]);
        flat_rows(fx_max(side_end, first), end);
      }
      if (top >= end) continue;
      if (cover_top >= cover_end){
        cover_top = top;
        cover_end = end;
      } else if (top <= cover_end && end >= cover_top){
        cover_top = fx_min(cover_top, top);
        cover_end = fx_max(cover_end, end);
      }
    }
    if (cover_top < cover_end){
      if (cover_top <= first && cover_end >= last) return;
      m.shuts = 1;
      m.top = cover_top <= first ? 0x7FFFFFFF : g_view->tau[cover_top - 1];
      m.low = cover_end >= last ? -0x7FFFFFFF : g_view->tau[cover_end];
    }
    if (!advance(&m)) return;
    entered = m.side == 1 ? in_x : in_z;
  }
}

/* ---- bodies made of blocks ----
 *
 * The same march, a voxel being a block; but blocks have pictures, and they are large on
 * the screen, so a side finds its texel for every row, and a top or an underside the
 * place where the row's ray meets it, by the reciprocal of the distance, which runs
 * evenly from row to row. */

/* Visible row slices left after clipping against the column's covered span. */
static int part_top[2];
static int part_end[2];

/* Clip [top, end) against [cover_top, cover_end), merging adjacent coverage, and return 0..2 visible slices in part_top/part_end. */
static int uncovered(int top, int end){
  int n = 0;
  if (top >= end) return 0;
  if (cover_top >= cover_end){
    cover_top = top;
    cover_end = end;
    part_top[0] = top;
    part_end[0] = end;
    return 1;
  }
  if (top < cover_top){
    part_top[n] = top;
    part_end[n] = fx_min(end, cover_top);
    n += 1;
  }
  if (end > cover_end){
    part_top[n] = fx_max(top, cover_end);
    part_end[n] = end;
    n += 1;
  }
  /* Only what touches the stretch becomes part of it. */
  if (top <= cover_end && end >= cover_top){
    cover_top = fx_min(cover_top, top);
    cover_end = fx_max(cover_end, end);
  }
  return n;
}
struct SeenBody {
  int w;
  int d;
  unsigned char* vox;
  unsigned char* runs;
  unsigned char single;              /* private copy from this frame's draw list */
  int sin;                           /* of its heading, 16.16 */
  int cos;
  int eye_x;                         /* the eye in its blocks, 16.16 */
  int eye_y;
  int eye_z;
  int forward;
  int right;
  int radius;
  int hue;
  int bright;
  int share[6];                      /* of the light for each side, in 1/256 */
  int flash;
};
static struct SeenBody seen_bodies[DRAWN_BODIES];
static int seen_body_count;

/* A loose cube has one occupied interval and a terminator. Each worker
 * takes its type from the frame, never from a mutable physics slot. */
static unsigned char cube_runs[4] = {0, 1, 0, 0};

/* Both kinds of drawing share the same texture, depth and rotation path. */
static void see_bodies(struct Frame* f){
  seen_body_count = 0;
  for (int i = 0; i < f->bodies; ++i){
    struct BodyDraw* d = &f->body[i];
    struct SeenBody* s = &seen_bodies[seen_body_count];
    int h = 1;
    if (d->which < 0){
      s->w = 1;
      s->d = 1;
      s->single = (unsigned char)-d->which;
      s->vox = &s->single;
      s->runs = cube_runs;
    } else {
      struct Body* b = &bodies[d->which];
      s->w = b->w;
      s->d = b->d;
      h = b->h;
      s->vox = b->vox;
      s->runs = b->runs;
    }
    int dx = f->cam.x - d->x;
    int dz = f->cam.z - d->z;
    s->sin = fx_sin(d->yaw);
    s->cos = fx_cos(d->yaw);
    s->eye_x = FXMUL(dx, s->cos) + FXMUL(dz, s->sin) + (s->w << FIX_SHIFT) / 2;
    s->eye_z = FXMUL(dz, s->cos) - FXMUL(dx, s->sin) + (s->d << FIX_SHIFT) / 2;
    s->eye_y = f->cam.y - d->y;
    s->forward = -(FXMUL(dx, cam_forward_x) + FXMUL(dz, cam_forward_z));
    s->right = -(FXMUL(dz, cam_forward_x) - FXMUL(dx, cam_forward_z));
    s->radius = (s->w + s->d) << (FIX_SHIFT - 1);
    if (s->forward < -s->radius || s->forward > g_lighting->view_dist + s->radius || fx_abs(s->right) > s->forward + s->radius * 2 + FIX_ONE) continue;
    s->bright = light_there(d->x, d->y + ((h + 2) << FIX_SHIFT), d->z, &s->hue);
    if (d->which < 0) s->bright = fx_max(s->bright, 166);
    for (int side = 0; side < 4; ++side){
      int toward = fx_cos(d->yaw + (side == 0 ? 2048 : side == 1 ? 0 : side == 2 ? -1024 : 1024) - 2560);
      s->share[side] = 178 + (toward * 40 >> FIX_SHIFT);
    }
    s->share[4] = 256;
    s->share[5] = 130;
    s->flash = d->flash;
    seen_body_count += 1;
  }
  defer_twins = !g_render_plain && (seen_count || seen_body_count);
}

/* Shade rows and fog level shared across pixels of the current body face. */
static unsigned short* face_shade[2];
static int face_fog;

/* Populate face_shade and face_fog for one side of a body at ray distance d, combining ambient light, the player's lamp, and face orientation. */
static void face_light(struct SeenBody* s, int side, int d, int length){
  int away = FXMUL(d, length);
  int index = (away >> 13) * g_lighting->lamp_scale >> 8;
  int lamp = index > 255 ? 0 : g_lighting->lamp[index];
  int bright = s->bright;
  int mix = lamp * 5 < bright ? 0 : lamp < bright ? 1 : lamp < bright * 5 ? 2 : 3;
  int sum = fx_min(bright > lamp ? bright + (lamp >> 1) : lamp + (bright >> 1), 255);
  two_rows(face_shade, g_shade + ((mix * HUES + s->hue) << 13), sum * s->share[side] >> 8);
  if (s->flash){
    face_shade[0] = flash_row;
    face_shade[1] = flash_row;
  }
  face_fog = fx_clamp((away - g_lighting->tex_dist) >> g_lighting->fog_shift, 0, FOG_LEVELS - 1);
}

/* Write a pixel of a body if nothing is nearer. */
#define BODY_PIXEL(r, depth, texel) \
  if (deep[r] > (depth) && (texel)){ \
    int pixel = face_shade[(r) & 1][texel]; \
    out[r] = (unsigned short)(face_fog ? g_fog[(face_fog << 12) + (pixel & 0xFFF)] : pixel); \
    deep[r] = (unsigned short)(depth); \
  }

/* One body in one column of the fan. */
static void body_column(struct SeenBody* s, int rx, int rz){
  int gx = FXMUL(rx, s->cos) + FXMUL(rz, s->sin);
  int gz = FXMUL(rz, s->cos) - FXMUL(rx, s->sin);
  int length = fx_hypot(rx, rz);
  int side_w = s->w << FIX_SHIFT;
  int side_d = s->d << FIX_SHIFT;
  int ax = fx_abs(gx);
  int az = fx_abs(gz);
  int inv_x = ax < 64 ? 0 : fx_recip(ax);
  int inv_z = az < 64 ? 0 : fx_recip(az);
  int d_in = 64;
  int d_out = FX_RECIP_MAX;
  int entered = -1;
  if (inv_x){
    int near = fx_mul(gx > 0 ? -s->eye_x : s->eye_x - side_w, inv_x);
    int far = fx_mul(gx > 0 ? side_w - s->eye_x : s->eye_x, inv_x);
    if (near > d_in){ d_in = near; entered = gx > 0 ? 0 : 1; }
    if (far < d_out) d_out = far;
  } else if (s->eye_x < 0 || s->eye_x >= side_w) return;
  if (inv_z){
    int near = fx_mul(gz > 0 ? -s->eye_z : s->eye_z - side_d, inv_z);
    int far = fx_mul(gz > 0 ? side_d - s->eye_z : s->eye_z, inv_z);
    if (near > d_in){ d_in = near; entered = gz > 0 ? 2 : 3; }
    if (far < d_out) d_out = far;
  } else if (s->eye_z < 0 || s->eye_z >= side_d) return;
  if (d_in >= d_out) return;
  int x = fx_clamp((s->eye_x + fx_mul(d_in, gx)) >> FIX_SHIFT, 0, s->w - 1);
  int z = fx_clamp((s->eye_z + fx_mul(d_in, gz)) >> FIX_SHIFT, 0, s->d - 1);
  if (entered == 0) x = 0;
  if (entered == 1) x = s->w - 1;
  if (entered == 2) z = 0;
  if (entered == 3) z = s->d - 1;
  int step_x = gx > 0 ? 1 : -1;
  int step_z = gz > 0 ? 1 : -1;
  int next_x = inv_x ? fx_mul(((gx > 0 ? x + 1 : x) << FIX_SHIFT) - s->eye_x, gx > 0 ? inv_x : -inv_x) : FX_RECIP_MAX;
  int next_z = inv_z ? fx_mul(((gz > 0 ? z + 1 : z) << FIX_SHIFT) - s->eye_z, gz > 0 ? inv_z : -inv_z) : FX_RECIP_MAX;
  int eye = s->eye_y >> FIX_SHIFT;
  cover_top = 0;
  cover_end = 0;
  for (;;){
    int d_next = next_x < next_z ? next_x : next_z;
    if (d_next > d_out) d_next = d_out;
    unsigned char* runs = s->runs + (z * BODY_W + x) * 8;
    unsigned char* col = s->vox + (z * BODY_W + x) * BODY_H;
    int depth = d_in >> DEPTH_SHIFT;
    for (int k = 0; k < 4 && runs[k * 2 + 1]; ++k){
      int y0 = runs[k * 2];
      int y1 = runs[k * 2 + 1];
      int high = (y1 << FIX_SHIFT) - s->eye_y;
      int low = (y0 << FIX_SHIFT) - s->eye_y;
      int side_top = project_row(high, d_in);
      int side_end = project_row(low, d_in);
      if (entered >= 0 && side_top < side_end){
        int hit = entered < 2 ? s->eye_z + fx_mul(d_in, gz) : s->eye_x + fx_mul(d_in, gx);
        int u = (hit >> 12) & 15;
        int odd = (entered < 2 ? z : x) & 1;
        if (entered == 1 || entered == 2){
          u = 15 - u;
          odd ^= 1;
        }
        int d3 = d_in << 3;
        face_light(s, entered, d_in, length);
        int parts = uncovered(side_top, side_end);
        for (int i = 0; i < parts; ++i){
          int shown = -1;
          unsigned char* texels = 0;
          for (int r = part_end[i] - 1; r >= part_top[i]; --r){
            int h = s->eye_y + MULH(d3, g_view->tau[r]);
            int y = fx_clamp(h >> FIX_SHIFT, y0, y1 - 1);
            if (y != shown){
              struct Block* block = &g_blocks[col[y]];
              shown = y;
              texels = g_textures + (block->tile[1] + (block->many & 2 ? odd + 2 * ((y & 1) ^ 1) : 0)) * 256 + u * 16;
            }
            int texel = texels[15 - ((h >> 12) & 15)];
            BODY_PIXEL(r, depth, texel)
          }
        }
      }
      /* The top, or the underside: rows between where the ray comes in and goes out. */
      int up = y1 <= eye;
      if (!up && y0 <= eye) continue;
      int plane = up ? high : low;
      int first = up ? project_row(plane, d_next) : side_end;
      int last = up ? side_top : project_row(plane, d_next);
      if (first >= last) continue;
      struct Block* block = &g_blocks[col[up ? y1 - 1 : y0]];
      int part = (x & 1) + (z & 1) * 2;
      unsigned char* texels = g_textures + (block->tile[up ? 0 : 2] + (block->many & (up ? 1 : 4) ? part : 0)) * 256;
      face_light(s, up ? 4 : 5, d_in, length);
      int parts = uncovered(first, last);
      for (int i = 0; i < parts; ++i){
        for (int r = part_top[i]; r < part_end[i]; ++r){
          /* distance = rise over slope; the slope has 29 fraction bits. */
          int slope = g_view->tau[r] >> 11;
          int d = slope ? fx_clamp(fx_div(plane << 2, slope), d_in, d_next) : d_in;
          int px = (s->eye_x + FXMUL(d, gx)) >> 12;
          int pz = (s->eye_z + FXMUL(d, gz)) >> 12;
          int texel = texels[(px & 15) * 16 + (pz & 15)];
          BODY_PIXEL(r, d >> DEPTH_SHIFT, texel)
        }
      }
    }
    if (d_next >= d_out) return;
    d_in = d_next;
    if (next_x < next_z){
      next_x += inv_x;
      x += step_x;
      entered = step_x > 0 ? 0 : 1;
      if (x < 0 || x >= s->w) return;
    } else {
      next_z += inv_z;
      z += step_z;
      entered = step_z > 0 ? 2 : 3;
      if (z < 0 || z >= s->d) return;
    }
  }
}

/* The columns of a piece of work, [*col, *end), in which something at a place before the
 * camera can be seen: a point `right` beside and `forward` before it is in column
 * half + FOCAL * F * right / forward. */
static void find_columns(int forward, int right, int radius, int half, int* col, int* end){
  if (forward <= radius + FIX_ONE / 2) return;
  int near = forward - radius;
  int wide = fx_mul(FOCAL << 8, projection.forward);
  int from = right - radius;
  int to = right + radius;
  *col = fx_max(*col, half + (fx_mul(fx_div(from, from < 0 ? near : forward + radius), wide) >> 8) - 1);
  *end = fx_min(*end, half + (fx_mul(fx_div(to, to > 0 ? near : forward + radius), wide) >> 8) + 2);
}

/* A wet terrain group can still show two distinct figure rays. Copy
 * each pair after all overlaps have settled, keeping the nearer depth.
 * The item owns whole pairs of rows, so both word copies are aligned. */
void models_item(int index){
  int twins = render_twins;
  struct Item* item = &g_view->item[index];
  struct Band* band = &g_view->band[item->band];
  int half = band->cols / 2;
  int step_x = -cam_forward_z / FOCAL;
  int step_z = cam_forward_x / FOCAL;
  projection.first = item->row0;
  projection.end = item->row1;
  projection.forward = band->forward;
  projection.sine = g_view->sin_pitch >> 2;
  projection.cosine = g_view->cos_pitch >> 2;
  for (int i = 0; i < seen_body_count + seen_count; ++i){
    struct SeenBody* sb = i < seen_body_count ? &seen_bodies[i] : NULL;
    struct Seen* s = sb ? NULL : &seen[order[i - seen_body_count]];
    int col = item->chunk * 8;
    int end = col + 8;
    if (sb) find_columns(sb->forward, sb->right, sb->radius, half, &col, &end);
    else find_columns(s->forward, s->right, s->radius, half, &col, &end);
    for (; col < end; ++col){
      if (twins & (1 << (col & 7))) continue;
      int off = col - half;
      int rx = fx_mul(cam_forward_x, band->forward) + step_x * off + step_x / 2;
      int rz = fx_mul(cam_forward_z, band->forward) + step_z * off + step_z / 2;
      out = g_fan + FAN_AT(col, 0);
      deep = g_depth + FAN_AT(col, 0);
      if (sb) body_column(sb, rx, rz);
      else column(s, rx, rz);
    }
  }
  if (twins && seen_body_count + seen_count){
    int words = (item->row1 - item->row0) / 2;
    for (int i = 1; i < 8; i += 2){
      if (!(twins & (1 << i))) continue;
      int col = item->chunk * 8 + i;
      int to = FAN_AT(col, item->row0);
      int from = FAN_AT(col - 1, item->row0);
      copy_words((unsigned*)(g_fan + to), (unsigned*)(g_fan + from), words);
      copy_words((unsigned*)(g_depth + to), (unsigned*)(g_depth + from), words);
    }
  }
}

/* ---- small pictures for pages ----
 *
 * A model is looked at along parallel rays, a little from above and from the side it looks
 * to, on a grid that is filled from its runs first. What is in the grid may also have been put
 * there by somebody else: model_grid gives it away. */

#define GRID 48                      /* voxels along each side */
#define GRID_CELLS 110592            /* its third power */
#define FROM_YAW 2510                /* the way the rays go: 220 degrees */
#define LEAST_SCALE 24000            /* voxels to a pixel, 16.16: what is small stays a little smaller */
#define FROM_ABOVE 230               /* and 20 down */
static unsigned char* grid;
static int grid_w;
static int grid_d;
static int grid_h;

unsigned char* model_grid(int w, int d, int h){
  if (!grid) grid = (unsigned char*)plat_alloc(GRID_CELLS);
  if (!grid || w > GRID || d > GRID || h > GRID) return NULL;
  grid_w = w;
  grid_d = d;
  grid_h = h;
  fill_words((unsigned*)grid, 0, GRID_CELLS / 4);
  return grid;
}

int model_to_grid(int model, int pose){
  if (model < 0 || model >= model_count) return -1;
  struct ModelHead* h = &heads[model];
  unsigned char* data = file + h->at;
  if (!model_grid(h->w, h->d, h->h)) return -1;
  unsigned short* from = (unsigned short*)(data + ((int*)data)[pose < h->poses ? pose : 0]);
  for (int z = 0; z < h->d; ++z){
    for (int x = 0; x < h->w; ++x){
      int at = from[z * h->w + x];
      if (!at) continue;
      unsigned short* p = from + at;
      for (int count = *p++; count > 0; --count){
        int y0 = *p & 255;
        int y1 = *p >> 8;
        unsigned char* colours = (unsigned char*)(p + 1);
        p += 1 + ((y1 - y0 + 1) >> 1);
        for (int y = y0; y < y1; ++y) grid[(y * grid_d + z) * grid_w + x] = colours[y - y0];
      }
    }
  }
  return 0;
}

void model_look(unsigned short* out, int w, int h, int row0, int row1){
  static unsigned char part[3] = {13, 16, 9};                          /* light on sides along x, tops, sides along z: 14ths */
  int c = fx_cos(FROM_YAW);
  int s = fx_sin(FROM_YAW);
  int flat = fx_cos(FROM_ABOVE);
  int down = fx_sin(FROM_ABOVE);
  int way[3];                                                            /* of the rays, along x, y, z */
  way[0] = fx_mul(c, flat);
  way[1] = -down;
  way[2] = fx_mul(s, flat);
  /* How far what is in it reaches across the rays, in both ways from its middle, and so how
   * many voxels a pixel has to be. That is worked out with the first rows. */
  static int scale;
  static int mid_a;
  static int mid_b;
  if (row0 == 0){
    int lo_a = 1 << 28;
    int hi_a = -lo_a;
    int lo_b = lo_a;
    int hi_b = -lo_a;
    unsigned char* cell = grid;
    for (int y = 0; y < grid_h; ++y){
      for (int z = 0; z < grid_d; ++z){
        for (int x = 0; x < grid_w; ++x){
          if (!*cell++) continue;
          int ex = 2 * x + 1 - grid_w;
          int ez = 2 * z + 1 - grid_d;
          int a = (ez * c - ex * s) >> 1;
          int b = fx_mul((ex * c + ez * s) >> 1, down) + (2 * y + 1 - grid_h) * (flat >> 1);
          lo_a = fx_min(lo_a, a);
          hi_a = fx_max(hi_a, a);
          lo_b = fx_min(lo_b, b);
          hi_b = fx_max(hi_b, b);
        }
      }
    }
    mid_a = (lo_a + hi_a) >> 1;
    mid_b = (lo_b + hi_b) >> 1;
    scale = fx_max(fx_max((hi_a - lo_a) / (w - 5), (hi_b - lo_b) / (h - 5)), LEAST_SCALE);
  }
  int side[3];
  side[0] = grid_w;
  side[1] = grid_h;
  side[2] = grid_d;
  int every[3];                                                          /* of the ray's length from border to border */
  for (int k = 0; k < 3; ++k) every[k] = fx_abs(way[k]) < 64 ? FX_RECIP_MAX : fx_div(FIX_ONE, fx_abs(way[k]));
  int far = grid_w + grid_h + grid_d;
  for (int py = row0; py < row1; ++py){
    for (int px = 0; px < w; ++px){
      int a = mid_a + (2 * px + 1 - w) * (scale >> 1);
      int b = mid_b + (h - 1 - 2 * py) * (scale >> 1);
      int at[3];
      int next[3];
      int cell[3];
      /* From before the grid, in the plane through its middle. */
      at[0] = (grid_w << 15) - fx_mul(a, s) + fx_mul(fx_mul(b, c), down) - way[0] * (far >> 1);
      at[1] = (grid_h << 15) + fx_mul(b, flat) - way[1] * (far >> 1);
      at[2] = (grid_d << 15) + fx_mul(a, c) + fx_mul(fx_mul(b, s), down) - way[2] * (far >> 1);
      for (int k = 0; k < 3; ++k){
        cell[k] = at[k] >> FIX_SHIFT;
        int left = way[k] > 0 ? FIX_ONE - (at[k] & FIX_MASK) : at[k] & FIX_MASK;
        next[k] = fx_mul(left, every[k]);
      }
      int colour = SKY_BIT;
      int in = 1;                                                        /* the axis along which the ray came in last */
      for (int n = far * 2; n > 0; --n){
        if (cell[0] >= 0 && cell[1] >= 0 && cell[2] >= 0 && cell[0] < side[0] && cell[1] < side[1] && cell[2] < side[2]){
          int voxel = grid[(cell[1] * grid_d + cell[2]) * grid_w + cell[0]];
          if (voxel){
            int c12 = g_palette[voxel];
            int light = g_kind[voxel] ? 15 : part[in];
            colour = fx_min((c12 & 15) * light / 14, 15) | fx_min((c12 >> 4 & 15) * light / 14, 15) << 4 | fx_min((c12 >> 8 & 15) * light / 14, 15) << 8;
            break;
          }
        }
        in = next[0] < next[1] ? next[0] < next[2] ? 0 : 2 : next[1] < next[2] ? 1 : 2;
        next[in] += every[in];
        cell[in] += way[in] > 0 ? 1 : -1;
      }
      out[py * w + px] = (unsigned short)colour;
    }
  }
}
