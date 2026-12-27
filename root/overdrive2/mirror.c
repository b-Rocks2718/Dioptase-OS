/* A narrow second frustum. Reuse the main camera transform on the
 * poorest corners, then fill solid panels at their mean colour. Each
 * process keeps its own tiny depth buffer, touching only rows it owns. */
#include "span.h"
#include "figure.h"

#define OFFSET_Y (VIEW_H/2-MIRROR_H/2-MIRROR_Y)
#define LEFT ((VIEW_W-MIRROR_W)/2)
#define RIGHT (LEFT+MIRROR_W)
#define NEAR_GLASS (2*UNITS_PER_M)
static unsigned short depth[2288];              /* MIRROR_W * MIRROR_H */
static struct Scene rear;

/* Store the two crossings at a scanline centre, in virtual screen
 * coordinates. The side is determined by x, including two-sided walls. */
struct Crossing {
  int x;
  int q;
};
static struct Crossing left[MIRROR_H];
static struct Crossing right[MIRROR_H];

/* Clip at two metres before projection. A road quad regularly spans
 * the eye, even when every one of its visible corners is off the glass. */
static void cut(struct Vertex* v, struct Vertex* a, struct Vertex* b){
  int t = (NEAR_GLASS-a->z)*4096/(b->z-a->z);
  v->x = a->x+((b->x-a->x)*t >> 12);
  v->y = a->y+((b->y-a->y)*t >> 12);
  v->z = NEAR_GLASS;
  project_point(v);
}

/* Mirror at the final store. No second colour buffer or row copy. */
static void strip(int y, int x, int end, int q, int step, int ink){
  int j = (y-MIRROR_Y-OFFSET_Y)*MIRROR_W+x-LEFT;
  int p = (y-OFFSET_Y)*VIEW_W+VIEW_W-1-x;
  for (; x < end; ++x, ++j, --p){
    if ((q >> 4) > depth[j]){
      depth[j] = q >> 4;
      g_pic[p] = ink;
    }
    q += step;
  }
}

/* A clipped convex face needs at most five edges. Perspective depth
 * varies linearly between the two crossings of each covered row. */
static void panel(struct Vertex* vertices, struct Face* face){
  struct Vertex* p[8];
  struct Vertex clipped[4];
  struct Vertex* a = vertices+face->corner[3];
  int n = 0;
  int lo = end_row, hi = top_row;
  int xmin = RIGHT*16, xmax = LEFT*16;
  for (int i = 0; i < 4; ++i){
    struct Vertex* b = vertices+face->corner[i];
    if ((a->z < NEAR_GLASS) != (b->z < NEAR_GLASS)){
      cut(clipped+i,a,b);
      p[n++] = clipped+i;
    }
    if (b->z >= NEAR_GLASS) p[n++] = b;
    a = b;
  }
  for (int i = 0; i < n; ++i){
    int y = (p[i]->sy+7) >> 4;
    if (y < lo) lo = y;
    if (y > hi) hi = y;
    if (p[i]->sx < xmin) xmin = p[i]->sx;
    if (p[i]->sx > xmax) xmax = p[i]->sx;
  }
  if (xmax <= LEFT*16 || xmin >= RIGHT*16) return;
  lo = fx_max(lo,top_row);
  hi = fx_min(hi,end_row);
  if (lo >= hi) return;
  for (int y = lo; y < hi; ++y){
    int j = y-OFFSET_Y-MIRROR_Y;
    left[j].x = RIGHT*16;
    right[j].x = LEFT*16;
  }
  for (int i = 0; i < n; ++i){
    a = p[i];
    struct Vertex* b = p[i+1 == n ? 0 : i+1];
    if (b->sy < a->sy){ struct Vertex* swap = a; a = b; b = swap; }
    int first = fx_max(lo,(a->sy+7) >> 4);
    int last = fx_min(hi,(b->sy+7) >> 4);
    for (int y = first; y < last; ++y){
      int t = (y*16+8-a->sy)*2048/(b->sy-a->sy);
      int x = a->sx+((b->sx-a->sx)*t >> 11);
      int q = (a->q >> 4)+(((b->q-a->q) >> 4)*t >> 11);
      int j = y-OFFSET_Y-MIRROR_Y;
      if (x < left[j].x){ left[j].x = x; left[j].q = q; }
      if (x > right[j].x){ right[j].x = x; right[j].q = q; }
    }
  }
  struct Vertex* lit = vertices+face->corner[0];
  unsigned ink = g_textures[face->tex].mean;
  int r = fx_min(15,((ink & 255)*(96+lit->r)) >> 12);
  int g = fx_min(15,((ink >> 8 & 255)*(96+lit->g)) >> 12);
  int b = fx_min(15,((ink >> 16 & 255)*(96+lit->b)) >> 12);
  int colour = r | (g << 4) | (b << 8);
  if (face->flags & FACE_ROAD) colour = light_add(colour,0x111);
  for (int y = lo; y < hi; ++y){
    int j = y-OFFSET_Y-MIRROR_Y;
    int x = fx_max(LEFT,(left[j].x+7) >> 4);
    int end = fx_min(RIGHT,(right[j].x+7) >> 4);
    if (x >= end) continue;
    int dq = (right[j].q-left[j].q)*16/(right[j].x-left[j].x);
    int q = left[j].q+((x*16+8-left[j].x)*dq >> 4);
    strip(y,x,end,q,dq,colour);
  }
}

/* Nearest chunks come first. Cap poor corners and ignore distant scenery
 * so a busy skyline cannot hold up the worker with the mirror. */
static void surroundings(void){
  struct Group* group = visible_group();
  if (!group) return;
  int remaining = 480;
  for (int i = 0; i < group->count && remaining > 0; ++i){
    unsigned index = (unsigned short)g_region.see[group->first+i];
    if (index < sizeof(rear.hidden)*8 && (rear.hidden[index >> 3] & (1 << (index & 7)))) continue;
    struct Chunk* k = g_region.chunks+index;
    if (!k->poor_faces) continue;
    struct Vertex v;
    eye_point(&v,FROM_UNITS(k->x),FROM_UNITS(k->y),FROM_UNITS(k->z));
    int r = k->reach;
    if (v.z+r < NEAR_GLASS || v.z-r > 96*UNITS_PER_M ||
        (fx_abs(v.x)-r)*rear.cam.focal > (v.z+r)*MIRROR_W/2 ||
        (fx_abs(v.y)-r)*rear.cam.focal > (v.z+r)*MIRROR_H/2) continue;
    struct Vertex* verts = mirror_project(k);
    remaining -= k->poor_corners;
    struct Face* face = g_region.faces+k->first_poor;
    for (int t = 0; t < k->poor_faces; ++t, ++face){
      if (face->flags & (FACE_CLEAR|FACE_OLD|FACE_FILM)) continue;
      if (verts[face->corner[0]].outside & verts[face->corner[1]].outside &
          verts[face->corner[2]].outside & verts[face->corner[3]].outside) continue;
      panel(verts,face);
    }
  }
}

/* At this resolution a car is often just two headlights. Retain the
 * body, windscreen and roof line when near, then put each lit lens on
 * its own side using the model's tags, including the flashing beacons. */
static void vehicle(struct FigureDraw* d){
  struct Vertex v;
  eye_point(&v,d->x,d->y,d->z);
  if (v.z < UNITS_PER_M || v.z > 100*UNITS_PER_M || fx_abs(v.x) > v.z+3*UNITS_PER_M) return;
  struct FigHeader* h = figure_file(d->fig);
  if (!h || !h->nlamp || (unsigned)d->pose >= (unsigned)h->nframe) return;
  project_point(&v);
  int x = v.sx >> 4;
  int y = v.sy >> 4;
  int w = fx_max(1,rear.cam.focal*d->scale/v.z);
  int height = fx_max(2,w*h->height/UNITS_PER_M);
  if (x+w < LEFT || x-w >= RIGHT || y < top_row || y-height > end_row) return;
  int paint = d->paint >= 0 ? d->paint : 0x654;
  for (int j = fx_max(y-height,top_row); j < fx_min(y,end_row); ++j){
    int band = (y-j)*8/height;
    int radius = band > 5 ? w-w/4 : w;
    int ink = band == 8 || band == 5 ? light_add(paint,0x222) : band > 5 ? 0x321 : band < 2 ? 0x111 : paint;
    strip(j,fx_max(x-radius,LEFT),fx_min(x+radius,RIGHT),v.q >> 4,0,ink);
  }
  struct FigLamp* lamps = (struct FigLamp*)((char*)h+h->at_lamps);
  struct FigSpot* tags = (struct FigSpot*)((char*)h+h->at_tags)+h->ntag*d->pose;
  int front = 0;
  for (int k = 0; k < 3; ++k) front -= d->ahead[k]*rear.cam.ahead[k];
  for (int k = 0; k < h->nlamp; ++k){
    if (!(d->lamps & (1u << k))) continue;
    int kind = lamps[k].kind;
    if (kind != LAMP_BEACON && kind != LAMP_ROOF && (tags[k].x > 0) != (front > 0)) continue;
    int cx = x+(front > 0 ? 1 : -1)*tags[k].y*w/UNITS_PER_M;
    int cy = y-fx_max(1,tags[k].z*w/UNITS_PER_M);
    int r = w/6;
    int ink = light_add(lamps[k].colour,lamps[k].colour);
    for (int j = fx_max(cy-r/2,top_row); j < fx_min(cy+r/2+1,end_row); ++j)
      strip(j,fx_max(LEFT,cx-r),fx_min(RIGHT,cx+r+1),(v.q >> 4)+k+16,0,ink);
  }
}

/* Borrow the worker's private camera and virtual clip rows. Restore
 * both before the HUD. The shared frame and main depth stay untouched. */
void mirror_draw(struct Frame* f){
  int first = top_row, last = end_row;
  rear = f->scene;
  rear.cam = f->mirror.eye;
  if (!rear.cam.focal) rear.cam.focal = MIRROR_FOCAL;
  drawing = &rear;
  top_row = fx_max(first,MIRROR_Y)+OFFSET_Y;
  end_row = fx_min(last,MIRROR_Y+MIRROR_H)+OFFSET_Y;
  int sky = display_colour(rear.hour.sky_low,0,0);
  for (int y = top_row; y < end_row; ++y){
    for (int i = 0; i < MIRROR_W; ++i){
      depth[(y-OFFSET_Y-MIRROR_Y)*MIRROR_W+i] = 0;
      g_pic[(y-OFFSET_Y)*VIEW_W+MIRROR_X+i] = sky;
    }
  }
  surroundings();
  for (int i = fx_max(0,f->mirror.first); i < f->figures; ++i)
    if (f->figure[i].look != LOOK_NEAR && f->figure[i].scale) vehicle(f->figure+i);
  drawing = &f->scene;
  top_row = first;
  end_row = last;
}
