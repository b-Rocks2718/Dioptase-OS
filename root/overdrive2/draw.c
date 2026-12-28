/* Visibility comes in three stages. The road supplies nearby chunks in
 * drawing order, the camera rejects bounding spheres outside the band,
 * and each surviving corner gets one projection and one lighting sample. */
#include "span.h"
#include "facet.h"
#include "plat.h"

unsigned short* g_film;
unsigned char surface[75520];

/* Allocate the film before the drawing processes fork. Only the game writes
 * it, between pictures. Each process owns its own span tables. */
int draw_init(void){
  g_effort = EFFORT_FULL;
  g_film = (unsigned short*)plat_shared_pages(FILM_W * FILM_H * 2);
  if (!g_film || sky_init()) return -1;
  return span_init();
}

/* The band is half open. No worker may read or write another band's pixels. */
void draw_begin(struct Scene* s, int row0, int row1){
  drawing = s;
  textures_turn(s->turn);
  top_row = row0;
  band_materials = 0;
  end_row = row1;
  fill_words((unsigned*)&g_count, 0, sizeof(struct DrawCount) / 4);
  fill_words((unsigned*)(g_deep + row0 * VIEW_W), 0, (row1 - row0) * VIEW_W / 2);
  fill_words((unsigned*)(surface + row0 * VIEW_W), 0, (row1 - row0) * VIEW_W / 4);
  weather_begin(s);
  /* Clear the opaque sky before depth ownership is established. Use the
   * same quantization as the last step of the span haze table. */
  if (s->hour.haze_far <= FLAT_SKY_M){
    int fog = display_colour(s->hour.haze,1,0);
    fill_words((unsigned*)(g_pic+row0*VIEW_W),fog*0x10001,(row1-row0)*VIEW_W/2);
  }
  if (s->old) old_begin(s);
  facet_begin();
}

#define DOT(x,y,z,a) (BYDIR(x,a[0]) + BYDIR(y,a[1]) + BYDIR(z,a[2]))

/* Keep sub-unit precision through the rotation, even on long sight lines. */
void eye_point(struct Vertex* p, int x, int y, int z){
  struct Camera* c = &drawing->cam;
  x -= c->x;
  y -= c->y;
  z -= c->z;
  p->x = TO_UNITS(DOT(x,y,z,c->right));
  p->y = TO_UNITS(-DOT(x,y,z,c->up));
  p->z = TO_UNITS(DOT(x,y,z,c->ahead));
}

/* The side planes have normals (+/-f,0,half_width). The bottom and
 * top normals are no longer than (0,f,half_height), even with a short
 * band. Multiply the sphere radius by their lengths, rounded up with
 * one extra pixel for 2.14 axis rounding. Each process caches its lens. */
static int in_view(struct Vertex* v, int r, int poor){
  /* The panorama takes over behind the current picture's haze. Use the
   * nearest point of the sphere so a visible tip keeps the whole mesh.
   * Lamps have a separate test even when all the faces disappear. */
  if (poor && v->z-r > drawing->hour.haze_far*UNITS_PER_M) return 0;
  int f = drawing->cam.focal;
  int h = VIEW_H / 2;
  static int lens = -1;
  static int side;
  static int vertical;
  if (v->z+r <= 0) return 0;
  if (lens != f){
    lens = f;
    side = fx_isqrt(f*f+(VIEW_W/2)*(VIEW_W/2))+2;
    vertical = fx_isqrt(f*f+h*h)+2;
  }
  if (fx_abs(v->x)*f > v->z*(VIEW_W/2)+r*side) return 0;
  int along = v->y*f;
  int extent = r*vertical;
  return along <= (end_row-h)*v->z+extent && along >= (top_row-h)*v->z-extent;
}

/* Bounds in a region file are in road units. Keep this conversion and
 * the poor-geometry test identical for the host counter and both paths. */
int chunk_visible(struct Chunk* k, int poor){
  struct Vertex v;
  eye_point(&v,FROM_UNITS(k->x),FROM_UNITS(k->y),FROM_UNITS(k->z));
  return in_view(&v,k->reach+2,poor);
}

/* Dynamic figures own their own distance fade. */
int draw_sees(int x, int y, int z, int reach){
  struct Vertex v;
  eye_point(&v,x,y,z);
  return in_view(&v,TO_UNITS(reach)+2,0);
}

static struct Vertex points[256];    /* local indices are bytes */

/* Lamps are baked at half the scale of daylight. Style dims lamps alone. */
#define LIGHT(ch,bulb) fx_min(495, (p->sky*h->sky.ch + p->dawn*h->dawn.ch + p->dusk*h->dusk.ch + ((p->bulb*h->lamp.ch*style) >> 3)) >> 8)

#ifndef HOST_BUILD
/* Project a contiguous range of corners into this worker's claimed slot. */
void span_project(struct Vertex* out, struct Corner* points, int n, struct Scene* scene, int shift, int style, int* origin);
#endif

/* Transform the small offsets with ordinary products. The origin was
 * already rotated at full precision. */
#define LOCAL(a) ((p->x*a[0] + p->y*a[1] + p->z*a[2]) >> shift)
static void project_chunk(struct Chunk* k, int n, struct Vertex* out){
  struct Camera* c = &drawing->cam;
  struct Hour* h = &drawing->hour;
  int style = drawing->style[k->style];
  /* Only the compressed corner offsets change scale. The dot product
   * uses 14 fractional bits, of which the world position retains eight. */
  int shift = 6-k->scale;
  int dx = FROM_UNITS(k->x)-c->x;
  int dy = FROM_UNITS(k->y)-c->y;
  int dz = FROM_UNITS(k->z)-c->z;
  int bx = DOT(dx,dy,dz,c->right);
  int by = DOT(dx,dy,dz,c->up);
  int bz = DOT(dx,dy,dz,c->ahead);
#ifndef HOST_BUILD
  if (n > 0 && !draw_reference){
    int origin[3];
    origin[0] = bx;
    origin[1] = -by;
    origin[2] = bz;
    span_project(out,g_region.corners+k->first_corner,n,drawing,shift,style,origin);
    return;
  }
#endif
  for (int i = 0; i < n; ++i){
    struct Vertex* v = out+i;
    struct Corner* p = g_region.corners + k->first_corner + i;
    /* Keep the low eight bits until after adding the chunk origin.
     * Rounding both halves independently can split a shared road seam. */
    v->x = TO_UNITS(bx+LOCAL(c->right));
    v->y = TO_UNITS(-by-LOCAL(c->up));
    v->z = TO_UNITS(bz+LOCAL(c->ahead));
    v->r = LIGHT(r,lamp_r);
    v->g = LIGHT(g,lamp_g);
    v->b = LIGHT(b,lamp_b);
    project_point(v);
  }
}

/* Mirror faces consume these vertices before the next chunk is projected. */
struct Vertex* mirror_project(struct Chunk* k){
  project_chunk(k,k->poor_corners,points);
  return points;
}

/* 140 detailed and 240 distant chunks plus room for named gates
 * and projectors. Longer lists still use the direct path for the tail.
 * Each claimant publishes its index and geometry together at prepared.
 * Pack the index separately so reading a row of empty jobs costs only
 * a few pages even when the visible group spans the whole hillside. */
#define JOBS 400
/* Halves of faces that were cut at the near plane, once for all bands. Their
 * numbers in the lists follow those of all faces. A face too many goes to
 * every band and is cut there. */
#define JOB_PIECES 48
#define JOB_LIST 560                 /* both */
#define BANDS 8
struct JobIndex {
  int level;                         /* 0 detailed, 1 poor */
  int lamps;                         /* emit into every band, even off the road */
  int count[BANDS];                  /* -1 means the face list needs the direct path */
};
static struct JobIndex* index_table;

/* A band touches this larger slot only when it owns at least one face. */
struct Job {
  short face[BANDS][JOB_LIST];
  struct Vertex point[256];
  struct Piece piece[JOB_PIECES];
};
static struct Job* jobs;
static int band = -1;

void draw_band_is(int which){
  band = which;
  figure_band(which);
  figures_prepared(1);
}

/* Reserve all slots before fork. No shared addresses are stored in them. */
int draw_pool(void){
  index_table = (struct JobIndex*)plat_shared_pages(JOBS*sizeof(struct JobIndex));
  if (!index_table) return -1;
  jobs = (struct Job*)plat_shared_pages(JOBS*sizeof(struct Job));
  return jobs && !beam_pool() ? figure_pool() : -1;
}

/* The last sample belongs to the final interval even at an exact group boundary. */
static struct Group* camera_group(struct Camera* c){
  if (!g_region.head || (unsigned)c->edge >= (unsigned)g_region.head->nedge) return NULL;
  struct Edge* e = g_region.edges+c->edge;
  int sample = fx_clamp(c->along/M(SAMPLE_M),0,e->count-2);
  return g_region.groups+e->group+sample/GROUP_SAMPLES;
}

/* The drawing workers have already selected their scene. */
struct Group* visible_group(void){ return camera_group(&drawing->cam); }

/* Projectors have long triggers. Cache the slots of their chunks, never
 * the visibility result, which depends on this picture's eye and haze.
 * If more than fit are present, conservatively keep decoding. Only the
 * parent uses this cache. Region mappings stay live throughout play. */
#define SCREEN_SLOTS 8
int draw_has_screen(struct Scene* s){
  static struct Group* previous;
  static int slot[SCREEN_SLOTS];
  static int count;
  struct Group* group = camera_group(&s->cam);
  if (!group) return 0;
  if (previous != group){
    previous = group;
    count = 0;
    for (int i = 0; i < group->count; ++i){
      struct Chunk* k = g_region.chunks+(unsigned short)g_region.see[group->first+i];
      int poor = i >= group->count-group->poor;
      struct Face* face = g_region.faces+(poor ? k->first_poor : k->first_face);
      int n = poor ? k->poor_faces : k->faces;
      for (int j = 0; j < n; ++j) if (face[j].flags & FACE_FILM){
        if (count == SCREEN_SLOTS){
          ++count;
          return 1;
        }
        slot[count++] = i;
        break;
      }
    }
  }
  if (!count || count > SCREEN_SLOTS) return count != 0;
  /* Borrow the parent's private view state between draws. A worker
   * still finishing its band has its own copy. No pixels are touched. */
  struct Scene* save = drawing;
  int first = top_row;
  int end = end_row;
  drawing = s;
  top_row = 0;
  end_row = VIEW_H;
  int found = 0;
  for (int i = 0; i < count; ++i){
    unsigned k = (unsigned short)g_region.see[group->first+slot[i]];
    if (k < sizeof(s->hidden)*8 && (s->hidden[k >> 3] & (1 << (k & 7)))) continue;
    if (chunk_visible(g_region.chunks+k,slot[i] >= group->count-group->poor)){
      found = 1;
      break;
    }
  }
  drawing = save;
  top_row = first;
  end_row = end;
  return found;
}

/* Compare the nearest possible depth of the whole chunk, never the
 * index in the group. This keeps a large bend or crossing detailed even
 * if it follows many little lamps. */
static int detail(struct Chunk* k, int poor, struct Vertex* v){
  if (g_effort == EFFORT_FULL) return poor;
  int z = v->z-k->reach-2;
  static int rich[8] = {42,52,66,84,105,135,175,230};
  return poor || z > rich[g_effort]*UNITS_PER_M;
}

/* The chunk sphere encloses the halos as well as the mesh. Retain a
 * wide margin beside and behind the camera for glints on moving cars
 * and displaced reflections. Never use the vertical limits of a band
 * here, as a lamp can reflect several bands below its own image. */
static int keep_lamps(struct Chunk* k, struct Vertex* v){
  int r = k->reach+2;
  if (g_effort <= 6 && v->z-r > (75+24*g_effort)*UNITS_PER_M) return 0;
  int margin = 64*UNITS_PER_M;
  if (v->z+r < -margin) return 0;
  return fx_abs(v->x)-r <= 2*fx_max(v->z+r,0)+margin;
}

/* Enter face j of a chunk for every band that owns one of rows lo to hi. */
static void enter(struct Job* job, struct JobIndex* entry, int hands, int* edges, int j, int lo, int hi){
  for (int t = 0; t < hands; ++t)
    if (lo < edges[t+1] && hi > edges[t]) job->face[t][entry->count[t]++] = j;
}

/* Each worker claims complete chunks during the preparation phase. The
 * full-screen outcodes are shared. A straddling face is binned in every
 * affected band, retaining original order and the same pixel-centre rule
 * as span.c. A face that reaches behind the eye is cut first, unless the old
 * painter does that itself. */
int draw_prepare(struct Frame* frame, int who, int hands, int* edges, int* next, int* all){
  struct Scene* scene = &frame->scene;
  drawing = scene;
  g_effort = EFFORT_FULL-frame->reduction;
  band = who;
  figure_band(who);
  top_row = 0;
  end_row = VIEW_H;
  figures_prepared(1);
  weather_lamps(scene);
  struct Group* list = visible_group();
  int limit = list ? fx_min(list->count,JOBS) : 0;
  int cars = figure_jobs(frame);
  int beams = scene->nbeam;
  int glows = glow_jobs(frame);
  int done = 0;
  int i;
  *all = limit+cars+beams+glows;
  for (;;){
#ifdef HOST_BUILD
    /* Host tools call this only in single-process comparison tests. */
    i = (*next)++;
#else
    i = __atomic_fetch_add(next,1);
#endif
    if (i >= *all) break;
    ++done;
    if (i < cars){
      figure_prepare(frame,i,hands,edges);
      continue;
    }
    i -= cars;
    if (i < beams){
      beam_prepare(i);
      continue;
    }
    i -= beams;
    if (i < glows){
      glow_prepare(frame,i);
      continue;
    }
    i -= glows;
    struct Job* job = jobs+i;
    struct JobIndex* entry = index_table+i;
    for (int j = 0; j < hands; ++j) entry->count[j] = 0;
    unsigned index = (unsigned short)g_region.see[list->first+i];
    struct Chunk* k = g_region.chunks+index;
    struct Vertex centre;
    eye_point(&centre,FROM_UNITS(k->x),FROM_UNITS(k->y),FROM_UNITS(k->z));
    int poor = detail(k,i >= list->count-list->poor,&centre);
    entry->level = poor;
    entry->lamps = k->lamps && keep_lamps(k,&centre);
    int count = poor ? k->poor_faces : k->faces;
    if (!count || !in_view(&centre,k->reach+2,poor)) continue;
    if (count > JOB_FACES){
      for (int j = 0; j < hands; ++j) entry->count[j] = -1;
      continue;
    }
    struct Face* f = g_region.faces+(poor ? k->first_poor : k->first_face);
    struct Vertex* verts = job->point;
    project_chunk(k,poor ? k->poor_corners : k->corners,verts);
    int pieces = 0;
    for (int j = 0; j < count; ++j, ++f){
      struct Vertex* a = verts+f->corner[0];
      struct Vertex* b = verts+f->corner[1];
      struct Vertex* c = verts+f->corner[2];
      struct Vertex* d = verts+f->corner[3];
      if (a->outside & b->outside & c->outside & d->outside) continue;
      if ((f->flags & FACE_OLD) && !scene->old) continue;
      int lo = 0;
      int hi = VIEW_H;
      if (!((a->outside | b->outside | c->outside | d->outside) & 16)){
        int l = a->sy < b->sy ? a->sy : b->sy;
        int r = a->sy > b->sy ? a->sy : b->sy;
        if (c->sy < l) l = c->sy;
        if (c->sy > r) r = c->sy;
        if (d->sy < l) l = d->sy;
        if (d->sy > r) r = d->sy;
        lo = (l+7) >> 4;
        hi = (r+7) >> 4;
        if (lo >= hi) continue;
      } else if (!(f->flags & FACE_SPECIAL) && pieces+2 <= JOB_PIECES){
        for (int half = 1; half < 3; ++half){
          if (half == 2 && c == d) break;
          struct Vertex* e = verts+f->corner[half];
          struct Vertex* g = verts+f->corner[half+1];
          if (a->outside & e->outside & g->outside) continue;
          struct Piece* p = job->piece+pieces;
          if (!span_cut(p,verts,f,half)) continue;
          int l = VIEW_H*16;
          int r = 0;
          for (int t = 0; t < 4; ++t){
            l = fx_min(l,p->v[t].sy);
            r = fx_max(r,p->v[t].sy);
          }
          enter(job,entry,hands,edges,JOB_FACES+pieces,(l+7) >> 4,(r+7) >> 4);
          ++pieces;
        }
        continue;
      }
      enter(job,entry,hands,edges,j,lo,hi);
    }
  }
  return done;
}

/* Cache muted palettes privately, keyed by the mapped DTEX address.
 * Several chunks may use the same picture at different switch settings.
 * A region change can reuse texture indices but the catalogue stays
 * mapped throughout the game. Evicting an entry only costs a refill. */
#define DARK_SLOTS 16
static unsigned unlit[DARK_SLOTS][256];
static unsigned* original[DARK_SLOTS];
static int glass[DARK_SLOTS];

/* The printed colour still receives daylight. Neither the palette's
 * minimum illumination nor the whole-face glow may relight a dead sign. */
static void dark_face(struct Vertex* v, struct Face* f){
  struct Picture picture = g_textures[f->tex];
  int slot = f->tex & (DARK_SLOTS-1);
  int window = !lamp_level && (f->flags & FACE_WINDOWS);
  if (original[slot] != picture.palette || glass[slot] != window){
    original[slot] = picture.palette;
    glass[slot] = window;
    for (int i = 0; i < 256; ++i){
      unsigned ink = picture.palette[i];
      /* Unlit panes reflect a muted sky. Keep the masonry unchanged. */
      if (window && (ink & LIGHT_BITS)) ink = (9 << 1) | (13 << 11) | (17 << 21);
      unlit[slot][i] = ink & ~LIGHT_BITS;
    }
  }
  picture.palette = unlit[slot];
  if (f->flags & FACE_GLOW){
    struct Face sign = *f;
    sign.flags &= ~FACE_GLOW;
    paint_face(v,&sign,&picture);
  } else paint_face(v,f,&picture);
}

/* The reference path also handles chunks beyond the shared capacity. */
static void chunk(struct Chunk* k, int poor){
  int n = poor ? k->poor_corners : k->corners;
  int count = poor ? k->poor_faces : k->faces;
  struct Face* f = g_region.faces + (poor ? k->first_poor : k->first_face);
#ifdef COST_CHUNKS
  int before = g_count.pixels;
#endif
  g_count.chunks++;
  g_count.poor += poor;
  g_count.corners += n;
  g_count.faces += count;
  project_chunk(k,n,points);
  int dark = drawing->style[k->style] < 8;
  for (; count--; ++f){
    if ((f->flags & FACE_OLD) && !drawing->old) continue;
    if (dark || (!lamp_level && (f->flags & FACE_WINDOWS))) dark_face(points,f);
    else paint_face(points,f,g_textures+f->tex);
  }
#ifdef COST_CHUNKS
  /* Measure after clipping, masking and depth testing, before another
   * chunk can overdraw any of this one. Only the host cost tool opts in. */
  extern void cost_chunk(struct Chunk*,int,int);
  cost_chunk(k,poor,g_count.pixels-before);
#endif
}

/* The slot is indexed by the original list position even when the
 * nearest pavement was submitted ahead of its surrounding hillside. */
static void draw_chunk(struct Chunk* k, struct Group* list, int i){
  int poor;
  if (band >= 0 && i < JOBS) poor = index_table[i].level;
  else {
    struct Vertex centre;
    eye_point(&centre,FROM_UNITS(k->x),FROM_UNITS(k->y),FROM_UNITS(k->z));
    poor = detail(k,i >= list->count-list->poor,&centre);
    if (in_view(&centre,k->reach+2,poor)) chunk(k,poor);
    return;
  }
  if ((poor ? k->poor_faces : k->faces) <= JOB_FACES){
    struct Job* job = jobs+i;
    int n = index_table[i].count[band];
    if (!n) return;
    g_count.chunks++;
    g_count.poor += poor;
    g_count.corners += poor ? k->poor_corners : k->corners;
    g_count.faces += n;
    struct Face* faces = g_region.faces+(poor ? k->first_poor : k->first_face);
    int dark = drawing->style[k->style] < 8;
    if (!dark && lamp_level){
      facet_list(job->point,faces,job->face[band],n,job->piece);
      return;
    }
    for (int t = 0; t < n; ++t){
      int j = job->face[band][t];
      struct Face* f = faces+j;
      struct Vertex* v = job->point;
      if (j >= JOB_FACES){
        f = &job->piece[j-JOB_FACES].f;
        v = job->piece[j-JOB_FACES].v;
      }
      if (dark || (!lamp_level && (f->flags & FACE_WINDOWS))) dark_face(v,f);
      else paint_face(v,f,g_textures+f->tex);
    }
  } else if (chunk_visible(k,poor))
    chunk(k,poor);
}

#define FRONT 12

/* The list uses the distance to a bounding sphere. A broad hillside
 * can therefore precede the tunnel enclosing the eye. Give the nearest
 * road chunks first refusal on depth. A short prefix of their faces is
 * a cheap hint only. A missed road is still drawn in its normal place.
 * Keep original order within each set, including ties between lanes. */
static int pavement(struct Group* list){
  int early = 0;
  int n = fx_min(FRONT,list->count-list->poor);
  for (int i = 0; i < n; ++i){
    unsigned j = (unsigned short)g_region.see[list->first+i];
    if (j < sizeof(drawing->hidden)*8 && (drawing->hidden[j >> 3] & (1 << (j & 7)))) continue;
    struct Chunk* k = g_region.chunks+j;
    int count = fx_min(k->faces,12);
    struct Face* f = g_region.faces+k->first_face;
    for (int t = 0; t < count; ++t) if (f[t].flags & FACE_ROAD){
      draw_chunk(k,list,i);
      early |= 1 << i;
      break;
    }
  }
  return early;
}

/* The final sample of an edge shares the group of its last interval. */
void draw_world(void){
  light_count = 0;
  struct Group* list = visible_group();
  if (!list) return;
  int early = pavement(list);
  for (int i = 0; i < list->count; ++i){
    struct JobIndex* entry = band >= 0 && i < JOBS ? index_table+i : NULL;
    if (entry && !entry->lamps && !entry->count[band]) continue;
    unsigned j = (unsigned short)g_region.see[list->first + i];
    if (j < sizeof(drawing->hidden)*8 && (drawing->hidden[j >> 3] & (1 << (j & 7)))) continue;
    struct Chunk* k = g_region.chunks + j;
    /* Collect before band rejection. A light above this band can still
     * reflect in it or illuminate a passing car. */
    int style = drawing->style[k->style];
    if (entry){
      if (!entry->lamps) style = 0;
    } else if (k->lamps){
      struct Vertex centre;
      eye_point(&centre,FROM_UNITS(k->x),FROM_UNITS(k->y),FROM_UNITS(k->z));
      if (!keep_lamps(k,&centre)) style = 0;
    }
    for (int l = 0; style && l < k->lamps && light_count < GLOWS_MAX; ++l){
      struct Lamp* m = g_region.lamps+k->first_lamp+l;
      if ((m->flags & LAMP_BLINKS) && (drawing->time & 32)) continue;
      if ((m->flags & LAMP_ROW) && ((drawing->time/6-l) & 3)) continue;
      int level = m->flags & LAMP_BLINKS ? style : style*lamp_level >> 4;
      if (!level) continue;
      int colour = m->colour;
      colour = (((colour & 0xf0f)*level >> 4) & 0xf0f) | (((colour & 0xf0)*level >> 4) & 0xf0);
      light_put(FROM_UNITS(k->x+m->x),FROM_UNITS(k->y+m->y),FROM_UNITS(k->z+m->z),m->size,colour,1);
    }
    if (i >= FRONT || !(early & (1 << i))) draw_chunk(k,list,i);
  }
}
