/* Draw the silhouette orthographically, looking from the sun. A mask
 * can be reused as the figure moves because its centre follows the
 * figure separately. Poses, optional parts and orientation determine
 * the outline. Only the parent writes these masks, before the terrain barrier. */
#include "cast.h"
#include "span.h"
#include "plat.h"
#include "land.h"

static unsigned char* pictures;
static int picture_count;
static struct Shadows* banks;
static int key_offset;

/* Select the shadow beams and their silhouette cache for this process. */
void shadow_bank(int slot){
  shadows = banks+slot;
  key_offset = slot*DRAWN_FIGURES;
}

/* Allocate the plan and read the painted masks before forking. */
int shadow_init(void){
  if (shadows) return 0;
  int bytes = 0;
  pictures = (unsigned char*)plat_map_file("/skyforge2/data/casts.dat",&bytes);
  if (!pictures || bytes < CAST_BYTES || bytes % CAST_BYTES){
    int args[6];
    args[0] = bytes;
    plat_log("skyforge2: expected 128 by 128 masks in data/casts.dat, read %d bytes\n",args);
    return -1;
  }
  picture_count = bytes/CAST_BYTES;
  shadows = banks = (struct Shadows*)plat_shared_pages(2*sizeof(struct Shadows));
  if (!shadows) return -1;
  /* Seven low-density colours in BGR565. Every level leaves half as
   * much blue as red in shadow. The immutable remap is shared by all
   * workers and only the levels actually visited are read per frame. */
  shadows->wash = (unsigned short*)plat_shared_pages(7*65536*2);
  if (!shadows->wash) return -1;
  banks[1].wash = shadows->wash;
  unsigned short* dest = shadows->wash;
  for (int k = 1; k <= 7; ++k){
    for (int blue = 0; blue < 32; ++blue) for (int green = 0; green < 64; ++green){
      int c = ((blue*(32-(k >> 1)) >> 5) << 11) | ((green*(32-k) >> 5) << 5);
      for (int red = 0; red < 32; ++red) *dest++ = c | (red*(32-k) >> 5);
    }
  }
  for (int i = 0; i < RING_ROWS; ++i){
    int angle = (RING_HORIZON-i)*ANGLE_TURN/RING_TURN;
    /* The downward pole and unused rows below it have no finite slope. */
    shadows->slope[i] = angle <= -ANGLE_QUARTER ? -16777216 : fx_sin(angle)*4096/fx_cos(angle);
    banks[1].slope[i] = shadows->slope[i];
  }
  return 0;
}

/* Project an eye-relative vector into the vertical plane of the mask.
 * All lengths used by the ring are sixteenths of a metre. */
static void beam_at(struct Beam* b, struct Camera* c, int x, int y, int z){
  struct Shadows* p = shadows;
  int dx = (c->x-x) >> 12, dy = (c->y-y) >> 12, dz = (c->z-z) >> 12;
  b->along = BYDIR(dx,p->east)+BYDIR(dy,p->north);
  b->u = BYDIR(dy,p->east)-BYDIR(dx,p->north);
  b->v = BYDIR(dz,p->flat)-BYDIR(b->along,p->up);
}

/* Painted sheets use the same coordinates as figure shadows. Stretch
 * is applied along the ground projection of the sunlight, after turn. */
void shadow_begin(struct Frame* f){
  struct Shadows* p = shadows;
  p->count = p->wide = 0;
  p->eye_x = f->cam.x >> 16;
  p->eye_y = f->cam.y >> 16;
  p->eye_z = f->cam.z >> 16;
  p->east = fx_cos(f->hour.sun_yaw);
  p->north = fx_sin(f->hour.sun_yaw);
  p->up = fx_sin(f->hour.sun_up);
  p->flat = fx_cos(f->hour.sun_up);
  for (int i = 0; i < f->casts; ++i){
    struct Cast* a = f->cast+i;
    if ((unsigned)a->what >= (unsigned)picture_count || a->wide <= 0 || a->dark <= 0) continue;
    int coarse = a->wide >= 100 && a->dark < 128 && a->soft >= 96;
    struct Beam* b = coarse ? p->large+p->wide++ : p->beam+p->count++;
    beam_at(b,&f->cam,a->x,a->y,a->z);
    b->mask = pictures+CAST_BYTES*a->what;
    b->picture = 1;
    b->radius = a->wide*8;
    int stretch = a->stretch > 0 ? a->stretch : 256;
    b->height = fx_max(1,b->radius*stretch >> 8);
    b->half = b->radius;
    b->top = b->height; b->bottom = -b->height;
    b->squeeze = 65536/stretch;
    b->dark = a->dark; b->soft = a->soft;
    b->cosine = fx_cos(a->turn); b->sine = fx_sin(a->turn);
  }
}

/* A silhouette corner, in sixteenths of a mask pixel. */
struct Rim { int x; int y; };
static struct Rim pts[FIG_VERTS];
/* The mask while it grows, two words of 32 bits to a row, the leftmost
 * texel on top. Whole words are cheap to set, single bytes are not. */
#define ROW_WORDS 128
static unsigned rows[ROW_WORDS];

/* Fill between two intersections on horizontal lines through pixel
 * centres. A closed body throws the same shadow with the half of its
 * faces that looks to the sun, so the other half is left out. */
static void cover(struct Rim* a, struct Rim* b, struct Rim* c, int both){
  int area = (b->x-a->x)*(c->y-a->y)-(b->y-a->y)*(c->x-a->x);
  if (area == 0 || (area < 0 && !both)) return;
  struct Rim* tmp;
  if (a->y > b->y){ tmp = a; a = b; b = tmp; }
  if (b->y > c->y){ tmp = b; b = c; c = tmp; }
  if (a->y > b->y){ tmp = a; a = b; b = tmp; }
  int first = (a->y+7) >> 4, last = (c->y+7) >> 4;
  if (first >= last) return;
  int knee = (b->y+7) >> 4;
  int sy = first*16+8;
  int slope = ((c->x-a->x) << 16)/(c->y-a->y);
  int far = (a->x << 12)+((sy-a->y)*slope >> 4)+32767;
  int bend = 0, near = 0;
  unsigned* row = rows+first*2;
  for (int y = first; y < last; ++y, row += 2){
    if (y == first || y == knee){
      struct Rim* h = y < knee ? a : b;
      struct Rim* l = y < knee ? b : c;
      bend = ((l->x-h->x) << 16)/(l->y-h->y);
      near = (h->x << 12)+((y*16+8-h->y)*bend >> 4)+32767;
    }
    int x0 = far >> 16, x1 = near >> 16;
    far += slope; near += bend;
    if (x0 > x1){ int x = x0; x0 = x1; x1 = x; }
    if (x0 >= x1) continue;
    if (x0 < 32){
      unsigned w = 0xffffffffu >> x0;
      if (x1 < 32) w &= ~(0xffffffffu >> x1);
      row[0] |= w;
    }
    if (x1 > 32){
      unsigned w = x0 > 32 ? 0xffffffffu >> (x0-32) : 0xffffffffu;
      if (x1 < 64) w &= ~(0xffffffffu >> (x1-32));
      row[1] |= w;
    }
  }
}

/* The key belongs to an instance slot and is private to the parent.
 * Quantization is finer than a texel at the rim of the projection. */
struct Key {
  int fig; int pose; int pose2; int mix;
  unsigned parts;
  int axis[6];
  int half; int bottom; int top;
  int age;                           /* pictures since it was drawn */
};
static struct Key keys[192];         /* two private keys per shared mask index */
#define AXIS_STEP 400                /* 1.4 degrees move the rim by less than a texel */
#define AXIS_LEAP 2000               /* up to 7 degrees may wait for two more pictures */

/* Bits to bytes, four at a time, and the texels that are taken. */
static void unfold(unsigned char* mask, struct Key* k){
  static unsigned four[16];
  if (!four[1])
    for (int i = 0; i < 16; ++i)
      four[i] = (i & 8 ? 255u : 0) | (i & 4 ? 0xff00u : 0) | (i & 2 ? 0xff0000u : 0) | (i & 1 ? 0xff000000u : 0);
  unsigned* out = (unsigned*)mask;
  int bottom = MASK_SIDE, top = 0;
  unsigned west = 0, east = 0;
  for (int y = 0; y < MASK_SIDE; ++y){
    unsigned a = rows[y*2], b = rows[y*2+1];
    if (a | b){
      if (y < bottom) bottom = y;
      top = y+1;
      west |= a; east |= b;
    }
    for (int j = 28; j >= 0; j -= 4) *out++ = four[a >> j & 15];
    for (int j = 28; j >= 0; j -= 4) *out++ = four[b >> j & 15];
  }
  int left = west ? CLZ(west) : 32+CLZ(east);
  int right = east ? 64-CTZ(east) : 32-CTZ(west);
  k->half = fx_max(32-left,right-32);
  k->bottom = bottom-32;
  k->top = top-32;
}

/* Use the model-space axes of the sun so a pure translation is free. */
static void outline(int index, struct FigureDraw* d, struct FigHeader* h, int reach){
  struct Shadows* p = shadows;
  struct Key* k = keys+key_offset+index;
  int axis[6];
  int changed = k->mix != d->mix/16 || k->pose != d->pose || k->pose2 != d->pose2;
  int other = k->fig != d->fig+1 || k->parts != d->parts;
  for (int i = 0; i < 3; ++i){
    short* dir = i == 0 ? d->ahead : i == 1 ? d->right : d->up;
    int sign = i == 1 ? -1 : 1;
    int along = (dir[0]*p->east+dir[1]*p->north) >> 14;
    axis[i] = sign*((dir[1]*p->east-dir[0]*p->north) >> 14);
    axis[i+3] = sign*((dir[2]*p->flat-along*p->up) >> 14);
    int off = fx_max(fx_abs(k->axis[i]-axis[i]),fx_abs(k->axis[i+3]-axis[i+3]));
    if (off > AXIS_STEP) changed = 1;
    if (off > AXIS_LEAP) other = 1;
  }
  if (!other && (!changed || ++k->age < 2)) return;
  k->age = 0;
  k->fig = d->fig+1; k->pose = d->pose; k->pose2 = d->pose2; k->mix = d->mix/16; k->parts = d->parts;
  for (int i = 0; i < 6; ++i) k->axis[i] = axis[i];
  /* Straight from packed coordinates to sixteenths of a texel, in 16.16.
   * The reach of the figure is the central 62 texels. A clear border
   * prevents corners of the mask from meeting across a filter tap. */
  int half = (MASK_SIDE-2)*8;
  int step = fx_muldiv(h->step,half,reach);
  int m[6], at[2];
  for (int i = 0; i < 6; ++i) m[i] = BYDIR(step,axis[i]);
  for (int i = 0; i < 2; ++i){
    int o = BYDIR(h->org[0],axis[i*3])+BYDIR(h->org[1],axis[i*3+1])+BYDIR(h->org[2],axis[i*3+2]);
    at[i] = (MASK_SIDE*8 << 16)+fx_muldiv(o,half << 16,reach);
  }
  unsigned* a = (unsigned*)((char*)h+h->at_frames)+d->pose*h->nvert;
  unsigned* b = (unsigned)d->pose2 < (unsigned)h->nframe ? (unsigned*)((char*)h+h->at_frames)+d->pose2*h->nvert : a;
  int mix = a == b ? 0 : d->mix;
  struct Rim* o = pts;
  for (int i = 0; i < h->nvert; ++i, ++o){
    unsigned w = a[i];
    int x = w & 1023, y = w >> 10 & 1023, z = w >> 20;
    if (mix){
      w = b[i];
      x += ((int)(w & 1023)-x)*mix >> 8;
      y += ((int)(w >> 10 & 1023)-y)*mix >> 8;
      z += ((int)(w >> 20)-z)*mix >> 8;
    }
    int u = (at[0]+m[0]*x+m[1]*y+m[2]*z) >> 16, v = (at[1]+m[3]*x+m[4]*y+m[5]*z) >> 16;
    o->x = u < 16 ? 16 : u > (MASK_SIDE-1)*16 ? (MASK_SIDE-1)*16 : u;
    o->y = v < 16 ? 16 : v > (MASK_SIDE-1)*16 ? (MASK_SIDE-1)*16 : v;
  }
  fill_words(rows,0,ROW_WORDS);
  unsigned parts = d->parts;
  if (!(parts & FIG_PARTS_EXPLICIT)) parts |= h->default_parts;
  struct FigTri* t = (struct FigTri*)((char*)h+h->at_tris);
  for (int i = 0; i < h->ntri; ++i, ++t){
    if (t->part && !(parts & (1u << (t->part-1)))) continue;
    if (!(t->flags & TRI_GLASS)) cover(pts+t->a,pts+t->b,pts+t->c,t->flags & TRI_BOTH);
  }
  unfold(p->masks[index],k);
}

/* Whether the place where a shadow falls is in the picture and near
 * enough to be seen. The sunlight is followed down in three steps, each
 * from the height of the land under the last. */
static int falls_in_view(struct Frame* f, struct FigureDraw* d, int radius){
  struct Shadows* p = shadows;
  int x = d->x, y = d->y;
  int rise = fx_max(p->up,1500);
  for (int i = 0; i < 3; ++i){
    int fall = fx_max(0,d->z-land_surface(x,y)) >> 8;
    int away = fx_min(fall*p->flat/rise,1024*256) << 8;
    x = d->x-BYDIR(away,p->east);
    y = d->y-BYDIR(away,p->north);
  }
  /* A slanting light draws it out along the ground. */
  int r = radius*16*(p->flat+rise)/rise+512;
  if (d->casts == CAST_OURS) r += fx_max(0,d->z-land_surface(x,y)) >> 10;
  struct Vertex o;
  eye_point(&f->cam,&o,x,y,land_surface(x,y));
  int focal = f->cam.focal;
  if (o.z+r < Z_CLIP || o.z > radius*(d->casts == CAST_OURS ? 2048 : 640)) return 0;
  return (fx_abs(o.x)-r)*focal <= (o.z+r)*(VIEW_W/2) && (fx_abs(o.y)-r)*focal <= (o.z+r)*(VIEW_H/2);
}

/* Our own plane keeps its true moving outline: it tells how high we are.
 * Of the others only what is close and in a small company gets one, the
 * rest a soft stain. Sun height and the terrain's depth test are the
 * same for both. A shadow that nobody sees costs the rays nothing. */
void shadow_figure(struct Frame* f, int i, struct FigHeader* h){
  struct FigureDraw* d = f->figure+i;
  struct Beam* b = shadows->beam+shadows->count;
  int reach = h->reach+h->height/2;
  int radius = fx_max(1,(reach*d->scale >> 12)*MASK_SIDE/(MASK_SIDE-2));
  int dist = fx_max(fx_abs(f->cam.x-d->x),fx_abs(f->cam.y-d->y)) >> 12;
  int ours = d->casts == CAST_OURS;
  if ((!ours && dist > radius*96) || !falls_in_view(f,d,radius)) return;
  beam_at(b,&f->cam,d->x,d->y,d->z);
  b->dark = relief_sun(d->x,d->y,d->z);
  if (!b->dark) return;
  ++shadows->count;
  b->radius = b->height = radius;
  b->soft = 0;
  b->picture = 0;
  if (!ours && (dist > radius*18 || (f->figures > 3 && !f->effort_most))){
    b->picture = 1;
    b->mask = pictures;
    b->radius = b->height = fx_max(1,radius/2);
    b->cosine = DIR_ONE; b->sine = 0; b->squeeze = 256;
    b->half = b->radius;
    b->top = b->height; b->bottom = -b->height;
    b->dark >>= 1;
  } else {
    outline(i,d,h,reach);
    b->mask = shadows->masks[i];
    struct Key* k = keys+key_offset+i;
    if (k->half <= 0){ --shadows->count; return; }
    /* Round the occupied texel limits outwards. The ray adds room
     * for the penumbra according to distance from the caster. */
    b->half = (k->half*radius+31) >> 5;
    b->bottom = k->bottom*radius >> 5;
    b->top = (k->top*radius+31) >> 5;
  }
}
