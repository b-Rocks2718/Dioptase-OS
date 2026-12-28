/* A repeatable column of air. Workers reconstruct the same particles from
 * the road position and clock, then touch only their own rows. A missed
 * picture or a change of band boundaries never advances a private RNG. */
#include "span.h"
#include "figure.h"

int sheltered;

/* Whether the eye is under a roof, which the acoustic room tells, and how
 * bright lamps are. The crew's preparation asks for it before any band. */
void weather_lamps(struct Scene* s){
  struct Camera* c = &s->cam;
  sheltered = 0;
  if (g_region.head && (unsigned)c->edge < (unsigned)g_region.head->nedge){
    struct Edge* e = g_region.edges+c->edge;
    int at = fx_clamp(c->along/M(SAMPLE_M),0,e->count-1);
    sheltered = g_region.samples[e->first+at].room == ROOM_TUNNEL;
  }
  /* The red lamp coefficient runs from 22 in full sun to 255 at night.
   * Follow the mixed hour outdoors, keeping tunnels lit in all weathers. */
  lamp_level = sheltered ? 16 : fx_clamp(((s->hour.lamp.r - 22)*16 + 116) / 233, 0, 16);
}

/* Keep the immutable shared hour intact while shortening the private haze
 * ramp outside. */
void weather_begin(struct Scene* s){
  struct Hour* h = &s->hour;
  snow_limit = 0;
  weather_lamps(s);
  if (!h->snow || sheltered){
    draw_hour(h);
    return;
  }
  struct Hour air = *h;
  int left = 16-h->snow;
  /* Flakes shorten the ramp but keep its colour, including at night.
   * Never open up a bank of fog already closer than the snow limits. */
  air.haze_near = fx_min(h->haze_near,8+((h->haze_near-8)*left >> 4));
  air.haze_far = fx_min(h->haze_far,20+((h->haze_far-20)*left*left >> 8));
  snow_limit = DEEP_AT_1M/air.haze_far;
  draw_hour(&air);
}

/* Particles have no depth ownership. They can pass in front of a car
 * without planting a solid silhouette in the road. */
static void fleck(int x, int y, int near, int colour){
  if ((unsigned)x >= VIEW_W || y < top_row || y >= end_row) return;
  int at = y*VIEW_W+x;
  if (g_deep[at] < near) g_pic[at] = light_add(g_pic[at],colour);
}

/* Far, middle and close flakes drift at different rates. Drive through
 * a repeating depth interval, expanding about the vanishing point. The
 * very closest flakes leave a fading tail towards the centre at speed. */
static void snow(struct Scene* s, int wind){
  unsigned seed = 52977;
  for (int layer = 0; layer < 3; ++layer){
    int near = 2600 << layer;
    int drift = s->time*(3+layer*3);
    int travel = s->cam.along >> (12-layer);
    int count = s->hour.snow*(18-layer*6);
    for (int i = 0; i < count; ++i){
      seed = seed*1664525u+1013904223u;
      int scale = 160+(((seed >> 23)+travel) & 255);
      int y = (((seed >> 8)+drift) & 2047)-1024;
      y = y*scale >> 11;
      int py = VIEW_H/2+y;
      if (py < top_row-8 || py >= end_row+8) continue;
      int x = ((seed+(drift >> 1)+(wind*s->time >> 2)) & 2047)-1024;
      x = x*scale >> 11;
      int px = VIEW_W/2+x;
      if ((unsigned)px >= VIEW_W) continue;
      fleck(px,py,near,layer == 0 ? 0x432 : layer == 1 ? 0x887 : 0xfff);
      if (layer == 2){
        fleck(px+1,py,near,0x877);
        fleck(px,py+1,near,0x665);
        int length = s->rush >> 6;
        for (int j = 1; j <= length; ++j)
          fleck(px-(x*j >> 7),py-(y*j >> 7),near,(6-j)*0x111);
      }
    }
  }
}

/* The first ten figures share a paired axle layout. A tag is the wheel
 * centre, so start the plume just behind it at ground level. */
static int axle(int fig){
  static short traffic[10] = {SEVEN_TAG_WHEEL_RL,ODETTE_TAG_WHEEL_RL,ESTATE_TAG_WHEEL_RL,
    VAN_TAG_WHEEL_RL,HATCH_TAG_WHEEL_RL,SALOON_TAG_WHEEL_RL,PICKUP_TAG_WHEEL_RL,
    BUS_TAG_WHEEL_RL,MILK_TAG_WHEEL_RL,TAXI_TAG_WHEEL_RL};
  if ((unsigned)fig < 10) return traffic[fig];
  if (fig == FIG_TWIN) return TWIN_TAG_WHEEL_RL;
  if (fig == FIG_BRAM) return BRAM_TAG_WHEEL_RL;
  if (fig == FIG_VEIT) return VEIT_TAG_WHEEL_RL;
  if (fig == FIG_SAL) return SAL_TAG_WHEEL_RL;
  if (fig == FIG_HAUL) return HAUL_TAG_WHEEL_RL;
  return -1;
}

/* Scatter two tapered wakes across the wet pavement. Test the material
 * under each speck rather than borrowing the next worker's contact row. */
static void spray(struct Frame* f){
  struct Scene* s = &f->scene;
  for (int i = 0; i < f->figures; ++i){
    struct FigureDraw* d = f->figure+i;
    int first = axle(d->fig);
    if (first < 0 || d->look != LOOK_PLAIN || !d->scale) continue;
    if ((d->parts & FIG_PARTS_EXPLICIT) && (d->parts & SEVEN_PART_WHEEL_STILL)) continue;
    if (!draw_sees(d->x,d->y,d->z,M(5))) continue;
    for (int side = 0; side < 2; ++side){
      int at[3], dir[3], off[3];
      figure_spot(d->fig,d->pose,first+side,at,dir);
      if (!at[1]) continue;
      for (int k = 0; k < 3; ++k)
        off[k] = ((d->ahead[k]*(at[0]-135)-d->right[k]*at[1]) >> 6)*d->scale >> 8;
      struct Vertex v;
      eye_point(&v,d->x+off[0],d->y+off[1],d->z+off[2]);
      if (v.z < UNITS_PER_M || v.z > 32*UNITS_PER_M) continue;
      project_point(&v);
      int x = v.sx >> 4;
      int y = v.sy >> 4;
      int size = fx_min(40,s->cam.focal*128/v.z);
      if (y+size*2 < top_row || y-size >= end_row) continue;
      unsigned seed = (s->time >> 1)+i*91+side*537;
      int count = size*s->hour.wet >> 2;
      for (int j = 0; j < count; ++j){
        seed = seed*1664525u+1013904223u;
        int spread = ((seed >> 24)*size >> 8)+1;
        int px = x+(((int)(seed >> 16 & 255)-128)*spread >> 7)+(side ? spread : -spread)/2;
        int py = y+((int)(seed >> 8 & 255)*spread >> 7)-(size >> 2);
        if ((unsigned)px >= VIEW_W || py < top_row || py >= end_row) continue;
        int p = py*VIEW_W+px;
        if (surface[p] & FACE_WET) g_pic[p] = light_add(g_pic[p],seed & 2 ? 0x432 : 0x765);
      }
    }
  }
}

/* A falling streak is a short staircase. Impact sites last eight beats,
 * during which two highlights rise, separate and fall back to the road. */
static void rain(struct Scene* s){
  unsigned seed = 734161;
  int drops = s->hour.rain*12;
  for (int i = 0; i < drops; ++i){
    seed = seed*1664525u+1013904223u;
    int speed = 3+(seed >> 30);
    int y = ((seed >> 15)+s->time*speed) & 255;
    if (y < top_row || y >= end_row+9) continue;
    int x = ((seed >> 5)-(s->time*speed >> 2)) % VIEW_W;
    for (int j = 0; j < speed+2; ++j)
      fleck(x+(j >> 2),y-j,2048*speed,j ? 0x211 : 0x543);
  }
  if (!(band_materials & FACE_ROAD)) return;
  for (int i = 0; i < drops/2; ++i){
    int tick = s->time+i;
    seed = seed*1664525u+1013904223u;
    unsigned place = seed+(tick >> 3)*2654435761u;
    int y = VIEW_H-1-(place >> 25);
    int age = tick & 7;
    y -= age*(7-age) >> 2;
    if (y < top_row || y >= end_row) continue;
    int x = (place >> 8) % (VIEW_W-8)+4;
    for (int j = -1; j <= 1; j += 2){
      int p = y*VIEW_W+x+j*(age >> 1);
      if ((surface[p] & FACE_ROAD) && g_deep[p] >= DEEP_AT_1M/18)
        g_pic[p] = light_add(g_pic[p],age > 4 ? 0x322 : 0x765);
    }
  }
}

/* Low crosswind carries warm puffs over the road. Tint the road in
 * broken clusters so backlit sand remains visible against white salt. */
static void dust(struct Frame* f){
  int time = f->scene.time;
  int wind = time*(f->wind+11);
  unsigned seed = 9839;
  for (int i = 0; i < f->dust*9; ++i){
    seed = seed*1664525u+1013904223u;
    int x = ((seed >> 7)+(wind >> (3+(i & 1)))) % (VIEW_W+32)-16;
    int y = VIEW_H/2-24+((seed >> 25)+(time >> 2) & 127);
    if (y+4 < top_row || y-4 >= end_row) continue;
    int near = 1800+((seed >> 8) & 8191);
    for (int j = 0; j < 8; ++j){
      unsigned a = seed*(j+1);
      int px = x+((a >> 16) & 15);
      int py = y+(a >> 29)-4;
      if ((unsigned)px >= VIEW_W || py < top_row || py >= end_row) continue;
      int at = py*VIEW_W+px;
      if (g_deep[at] > near) continue;
      int c = g_pic[at];
      int sand = a & 8 ? 0x7bf : 0x48b;
      g_pic[at] = ((c & 0xeee)+(sand & 0xeee)) >> 1;
    }
  }
}

/* A few peripheral rays lengthen out of the image at full speed.
 * Their heads follow the clock even if the driver skips a picture. */
static void speed_lines(struct Scene* s){
  unsigned seed = 937;
  for (int i = 0; i < (s->rush >> 3); ++i){
    seed = seed*1664525u+1013904223u;
    int scale = 93+(((seed >> 16)+s->time*3) & 63);
    int x = (seed >> 23) & 255;
    int y = (seed >> 10) & 255;
    if (i & 1) x = seed & 256 ? 256 : 0;
    else y = seed & 256 ? 256 : 0;
    x = (x-128)*5;
    y = (y-128)*4;
    for (int j = 0; j < (s->rush >> 4); ++j){
      int px = VIEW_W/2+(x*(scale+j) >> 9);
      int py = VIEW_H/2+(y*(scale+j) >> 9);
      if ((unsigned)px >= VIEW_W || py < top_row || py >= end_row) continue;
      int at = py*VIEW_W+px;
      g_pic[at] = light_add(g_pic[at],j < 5 ? 0x111 : 0x221);
    }
  }
}

/* Rain and snow lie behind the dashboard and in front of the road. */
void weather_draw(struct Frame* f){
  if (f->scene.hour.wet && (band_materials & FACE_WET) && !f->scene.hour.snow) spray(f);
  if (f->scene.rush) speed_lines(&f->scene);
  if (sheltered) return;
  if (f->dust) dust(f);
  if (f->scene.hour.rain) rain(&f->scene);
  if (f->scene.hour.snow) snow(&f->scene,f->wind);
}
