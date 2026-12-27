/* A panorama wrapped around the world. Longitude comes from the horizontal
 * direction of the eye ray, height from its vertical component after
 * normalization. This also works looking straight down or upside down.
 * Sample the angles on a coarse grid, unwrapping each cell across north. */
#include "span.h"
#include "plat.h"

#define RING 1024
#define LEVEL 64
#define POLE 184
#define FOREGROUND 0x1000           /* spare bit of sky texels, stripped before display */
static unsigned short* sky;    /* 1024 columns by 256 elevations */
static unsigned char vapour[65536];  /* streaks of cloud, in the lower sky */
static unsigned short cloud[256];
/* The cloud layer moves independently. Restore the few cells it
 * covered before painting the next longitude of the same panorama. */
static unsigned short* under;
static unsigned short* covered;
static unsigned short* wisps;
static int cover_count;
static int wisp_count;
static int drift;
static int cover = -1;
static struct Hour previous;
static int horizon = -1;
#ifndef HOST_BUILD
static unsigned short lake_ink[4096];
#endif

/* Keep this large private block outside the ISA's short PC-relative
 * addressing range. Fork inherits a private mapping in each worker. */
int sky_init(void){
  sky = (unsigned short*)plat_alloc((256+3*64)*RING*2);
  if (!sky) return -1;
  under = sky+256*RING;
  covered = under+64*RING;
  wisps = covered+64*RING;
#ifndef HOST_BUILD
  /* At full reflection the underlying salt contributes nothing. Cache
   * the rounded fourteen-sixteenths returned by the C blend below. */
  for (int c = 0; c < 4096; ++c)
    lake_ink[c] = ((((c & 0xf0f)*14+0x808) >> 4) & 0xf0f) | ((((c & 0xf0)*14+0x80) >> 4) & 0xf0);
#endif
  return 0;
}

/* Blend channels independently in 1/256 steps. */
static unsigned mix_rgb(unsigned a, unsigned b, int t){
  return ((((a & 0xff00ff)*(256-t)+(b & 0xff00ff)*t) >> 8) & 0xff00ff)
    | ((((a & 0xff00)*(256-t)+(b & 0xff00)*t) >> 8) & 0xff00);
}

/* Paint a disc with a warm, broad halo. The elevation follows the
 * direction of the two baked suns, so light and shadow agree. */
static void disc(int yaw, int up, int moon){
  if (up < -DEGREES(12)) return;
  int centre = LEVEL + (fx_sin(up)*POLE >> 14);
  int size = moon ? 5 : 15;
  int radius = moon ? 22 : 62;
  int slope = fx_cos(up);
  for (int dy = -radius; dy <= radius; ++dy){
    int y = centre+dy;
    if (y < LEVEL || y > LEVEL+POLE) continue;
    for (int dx = -radius*2; dx <= radius*2; ++dx){
      int x = ((yaw >> 6)+dx) & (RING-1);
      int off = dx*slope >> 14;
      int d = off*off + dy*dy;
      if (d > radius*radius) continue;
      int i = y*RING+x;
      if (d <= size*size){
        int t = fx_clamp((dy+size)*256/(size*2),0,256);
        sky[i] = moon ? 0xfed : display_colour(mix_rgb(0xff3c20,0xffed83,t),x,y);
      }
      else {
        int k = radius*radius*128/(radius*radius+12*d);
        int c = sky[i];
        int colour = ((c & 15) << 16 | (c & 240) << 4 | (c >> 8))*17;
        sky[i] = display_colour(mix_rgb(colour,moon ? 0x9caaff : 0xffcf69,k),x,y);
      }
    }
  }
}

/* Two ridges break the horizon. At sea level the farther one dissolves
 * into little islands. Other rings add roofs and warm windows. */
static void skyline(struct Hour* h, int kind){
  unsigned seed = 971+kind;
  int height = 0;
  int roof = 0;
  for (int x = 0; x < RING; ++x){
    int a = x*64;
    int base = (fx_sin(7*a)+fx_sin(17*a)/2+fx_cos(41*a)/4) >> 11;
    int back = fx_max(0,base+(kind ? 15 : 2)+(fx_sin(3*a) >> 10));
    int front = fx_max(0,base/2+(kind ? 7 : -3)+(fx_cos(5*a) >> 11));
    if (kind && x >= roof){
      height = fx_random(&seed,30)+4;
      roof = x+fx_random(&seed,10)+4;
    }
    for (int y = 0; y < fx_max(back,fx_max(front,height)); ++y){
      int c = display_colour(mix_rgb(h->sky_low,h->sky_top,y >= back || y < front ? 158 : 85),x,y);
      if (y < height){
        c = display_colour(mix_rgb(h->sky_top,0x09091e,142),x,y);
        if (x+1 < roof && !(x & 1) && y%3 == 1 && fx_random(&seed,24) < h->windows) c = 0x7bf;
      }
      sky[(LEVEL+y)*RING+x] = c | FOREGROUND;
    }
  }
}

/* Each painted ring is eight DTEX tiles. Rows 0..63 are distant, rows
 * 64..127 near. Within each half the bottom row meets the horizon.
 * Longitude starts in the east and increases towards the north. */
static int painted_ring(struct Hour* h, int kind){
  static char* names[7] = {"sea","city","harbour","flats","peaks","tide","ring"};
  if ((unsigned)kind >= 7) return 0;
  struct Picture tiles[8];
  char name[24];
  for (int k = 0; k < 8; ++k){
    char* prefix = "ring_";
    char* region = names[kind];
    int n = 0;
    while (*prefix) name[n++] = *prefix++;
    while (*region) name[n++] = *region++;
    name[n++] = '_'; name[n++] = '0'+k; name[n] = 0;
    if (picture_named(name,tiles+k) || tiles[k].log2 != 7) return 0;
  }
  for (int k = 0; k < 8; ++k){
    struct Picture* tile = tiles+k;
    unsigned colours[256];
    for (int i = 0; i < 256; ++i){
      unsigned w = tile->palette[i];
      unsigned rgb = 0;
      for (int j = 0; j < 3; ++j){
        int field = w >> (1+10*j) & 1023;
        int ambient = j == 0 ? h->sky.r : j == 1 ? h->sky.g : h->sky.b;
        int light = fx_max(ambient,(field >> 5)*16);
        int c = fx_min(255,((field & 31)*light) >> 5);
        rgb |= (unsigned)c << (16-j*8);
      }
      colours[i] = rgb;
    }
    for (int z = 0; z < 64; ++z){
      unsigned char* row = tile->level[0]+(63-z)*128;
      for (int u = 0; u < 128; ++u){
        int near = row[8192+u];
        int index = near ? near : row[u];
        if (!index) continue;
        int x = k*128+u;
        unsigned rgb = mix_rgb(colours[index],h->haze,near ? 58 : 122);
        sky[(LEVEL+z)*RING+x] = display_colour(rgb,x,z) | FOREGROUND;
      }
    }
  }
  return 1;
}

/* Cache the composite, so sampling it never needs a second texture.
 * A worker can miss several cloud ticks and still rebuild the right sky. */
static void weather(struct Hour* h){
  if (drift == h->turned && cover == h->clouds) return;
  unsigned short* strip = sky+RING*LEVEL;
  for (int i = 0; i < cover_count; ++i) strip[covered[i]] = under[i];
  cover_count = 0;
  drift = h->turned;
  cover = h->clouds;
  for (int i = 0; i < wisp_count; ++i){
    int at = wisps[i];
    if (vapour[at] >= cover) continue;
    int j = (at & ~1023) | ((at-drift) & 1023);
    if (strip[j] & FOREGROUND) continue;
    under[cover_count] = strip[j];
    covered[cover_count++] = j;
    strip[j] = cloud[LEVEL+(at >> 10)];
  }
}

/* The painter wraps four 128-column luminous panels around the salt
 * pan, between about 5 and 51 degrees. Their black mask leaves the
 * gradient alone. The regular sun, discs and distant ring go on top. */
static void milky_way(int strength){
  char name[8] = "milky_0";
  for (int k = 0; k < 4; ++k){
    struct Picture tile;
    name[6] = '0'+k;
    if (picture_named(name,&tile) || tile.log2 != 7) return;
    unsigned short colours[256];
    for (int i = 1; i < 256; ++i){
      unsigned w = tile.palette[i];
      int r = ((w >> 1 & 31)*strength+16) >> 5;
      int g = ((w >> 11 & 31)*strength+16) >> 5;
      int b = ((w >> 21 & 31)*strength+16) >> 5;
      colours[i] = fx_min(15,r) | (fx_min(15,g) << 4) | (fx_min(15,b) << 8);
    }
    for (int y = 0; y < 128; ++y){
      unsigned short* row = sky+(LEVEL+16+127-y)*RING+k*256;
      for (int x = 0; x < 128; ++x){
        int j = tile.level[0][y*128+x];
        if (!j) continue;
        row[2*x] = light_add(row[2*x],colours[j]);
        row[2*x+1] = light_add(row[2*x+1],colours[j]);
      }
    }
  }
}

/* Cache static layers across turns. Only the longitude of the translucent
 * cloud mask changes from frame to frame. */
static void make_sky(struct Hour* h, int kind){
  if (kind == horizon && h->haze == previous.haze && h->sky.r == previous.sky.r &&
      h->sky.g == previous.sky.g && h->sky.b == previous.sky.b && h->sky_low == previous.sky_low && h->sky_middle == previous.sky_middle &&
      h->sky_top == previous.sky_top && h->stars == previous.stars && h->windows == previous.windows &&
      h->sun_yaw == previous.sun_yaw && h->moon_yaw == previous.moon_yaw &&
      h->sun_up == previous.sun_up && h->moon_up == previous.moon_up) return;
  horizon = kind;
  previous = *h;
  unsigned seed = 237;
  for (int y = 0; y < 256; ++y){
    int z = y-LEVEL;
    unsigned rgb = z < 0 ? mix_rgb(h->sky_low,kind ? 0x151330 : 0x103850,fx_min(233,-z*12+75)) :
      z < 72 ? mix_rgb(h->sky_low,h->sky_middle,z*256/72) :
      mix_rgb(h->sky_middle,h->sky_top,fx_min(256,(z-72)*256/(POLE-72)));
    cloud[y] = display_colour(mix_rgb(rgb,h->sky_low,78),0,1);
    unsigned short dots[4];
    for (int k = 0; k < 4; ++k) dots[k] = display_colour(rgb,k,y);
    for (int x = 0; x < RING; ++x) sky[y*RING+x] = dots[x & 3];
  }
  for (int i = 0; i < h->stars*27; ++i){
    int x = fx_random(&seed,RING);
    int y = LEVEL+10+fx_random(&seed,POLE-16);
    sky[y*RING+x] = i & 7 ? 0xb97 : 0xfed;
  }
  for (int i = 0; i < 65536; ++i) vapour[i] = 16;
  for (int i = 0; i < 72; ++i){
    int x = fx_random(&seed,RING);
    int y = fx_random(&seed,52)+7;
    int width = 9+fx_random(&seed,56);
    for (int j = -width; j <= width; ++j){
      int r = (width-fx_abs(j))/10+fx_random(&seed,2);
      for (int k = -r; k <= r; ++k){
        int thick = fx_random(&seed,5)+fx_abs(k);
        if (y+k >= 0 && y+k < 64) vapour[(y+k)*RING+((x+j) & 1023)] = thick;
      }
    }
  }
  if (kind == FLATS_HORIZON && h->stars) milky_way(h->stars);
  disc(h->sun_yaw,h->sun_up,0);
  if (h->stars) disc(h->moon_yaw,h->moon_up,1);
  if (!painted_ring(h,kind)) skyline(h,kind);
  cover = -1;
  cover_count = wisp_count = 0;
  for (int i = 0; i < 65536; ++i) if (vapour[i] < 16) wisps[wisp_count++] = i;
}

/* Texture coordinates in 16.16, with longitude wrapping at RING. */
struct Ray {
  int u;
  int v;
};

/* The grid uses absolute screen rows, independent of the worker split. */
static void ray(struct Ray* r, struct Camera* c, int x, int y){
  int d[3];
  for (int i = 0; i < 3; ++i)
    d[i] = (c->ahead[i]*c->focal + c->right[i]*(x-VIEW_W/2) + c->up[i]*(VIEW_H/2-y)) >> 8;
  int len = fx_max(1,fx_isqrt(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]));
  r->u = fx_atan2(d[1],d[0]) << 10;
  r->v = fx_clamp((LEVEL << 16)+fx_div(d[2],len)*POLE,0,255 << 16);
}

/* Shortest difference of two longitudes. */
static int arc(int a, int b){ return ((b-a) << 6) >> 6; }

#ifndef HOST_BUILD
/* Return a conservative bit per tile that might contain open sky. */
int span_holes(unsigned short* depth, int rows);
/* One band-owned segment, always aligned to 16 columns. */
void span_lake(unsigned short* pic, unsigned char* material, int u, int v, int du, int dv, unsigned short* pixels, unsigned short* ink);
void span_sky(unsigned short* pic, unsigned short* depth, int u, int v, int du, int dv, unsigned short* pixels);
#endif

/* Rays on the vertical plane through the sun have zero horizontal
 * cross product with its direction. Solve for the brighter strip on
 * each row. The material buffer keeps the light off foreground cliffs. */
static void sun_path(struct Scene* s, int first, int last){
  struct Camera* c = &s->cam;
  if (s->hour.sun_up < 0 || s->hour.sun_up > DEGREES(18)) return;
  int cs = fx_cos(s->hour.sun_yaw);
  int sn = fx_sin(s->hour.sun_yaw);
  if (c->ahead[0]*cs+c->ahead[1]*sn <= 0) return;
  int right = (c->right[0]*sn-c->right[1]*cs) >> 14;
  int up = (c->up[0]*sn-c->up[1]*cs) >> 14;
  int forward = (c->ahead[0]*sn-c->ahead[1]*cs) >> 14;
  if (fx_abs(right) < 512) return;
  for (int y = first; y < last; ++y){
    int centre = VIEW_W/2-(forward*c->focal+up*(VIEW_H/2-y))/right;
    /* Depression below the true horizon, even in a banked turn.
     * Scatter a dwindling number of short crests over a wider angle.
     * Two independent offsets make glints rare at the outer edges. */
    if (centre < -96 || centre >= VIEW_W+96) continue;
    int down = -(c->ahead[2]*c->focal+c->right[2]*(centre-VIEW_W/2)+c->up[2]*(VIEW_H/2-y)) >> 14;
    if (down < 0) continue;
    unsigned ripple = (unsigned)(y+19)*2654435761u;
    int width = 10+down*3/8+(ripple >> 29);
    int crests = 240/(12+down);
    if ((int)(ripple >> 24) < fx_min(178,down*2)) continue;
    unsigned seed = ripple+(unsigned)((s->time+(y & 7)) >> 3)*2246822519u;
    for (int j = 0; j < crests; ++j){
      seed = seed*1664525u+1013904223u;
      int offset = ((int)(seed >> 24)-(int)(seed >> 16 & 255))*width >> 8;
      int x = centre+offset;
      int n = 1+(seed >> 9 & 3);
      int amount = (8+(seed >> 4 & 7))*(width-fx_abs(offset))/width;
      for (int p = x; p < x+n; ++p){
        if ((unsigned)p >= VIEW_W) continue;
        int i = y*VIEW_W+p;
        if (!(surface[i] & SEA_PIXEL)) continue;
        int k = fx_max(1,amount-((g_pic[i] >> 4) & 3)-(g_deep[i] >> 11));
        g_pic[i] = light_add(g_pic[i],k | ((k*3/4) << 4) | ((k/4) << 8));
      }
    }
  }
}

/* Interpolate within a 16 by 16 tile. Avoid reading a neighbouring
 * band's depth even if the tile crosses its boundary. */
static void panorama(struct Camera* eye, int row0, int row1, int lake){
  struct Ray rays[42];
  int ready = 0;
  for (int y = row0 & ~15; y < row1; y += 16){
    int a = fx_max(y,row0);
    int b = fx_min(y+16,row1);
    int holes = (1 << 20)-1;
#ifndef HOST_BUILD
    if (!lake && !draw_reference) holes = span_holes(g_deep+a*VIEW_W,b-a);
#endif
    /* A tile needs the rays on both its sides. Reuse the matching
     * lower rays of the previous strip only where it had holes. */
    int need = holes | (holes << 1);
    for (int x = 0; x <= 20; ++x) if (need & (1 << x)){
      if (ready & (1 << x)) rays[x] = rays[x+21];
      else ray(&rays[x],eye,x*16,y);
      ray(&rays[x+21],eye,x*16,y+16);
    }
    ready = need;
    for (int x = 0; x < 20; ++x) if (holes & (1 << x)){
      struct Ray* p = rays+x;
      int ul = arc(p->u,p[21].u) >> 4;
      int ur = arc(p[1].u,p[22].u) >> 4;
      int vl = (p[21].v-p->v) >> 4;
      int vr = (p[22].v-p[1].v) >> 4;
      for (int j = a; j < b; ++j){
        int u = p->u + ul*(j-y);
        int v = p->v + vl*(j-y);
        int du = arc(u,p[1].u+ur*(j-y)) >> 4;
        int dv = (p[1].v+vr*(j-y)-v) >> 4;
        int at = j*VIEW_W+x*16;
        if (lake){
#ifndef HOST_BUILD
          if (lake == 16 && !draw_reference){
            span_lake(g_pic+at,surface+at,u,v,du,dv,sky,lake_ink);
            continue;
          }
#endif
          int k = (lake*14+8) >> 4;
          for (int i = at; i < at+16; ++i){
            if ((surface[i] & (MIRROR_PIXEL | FACE_WET)) == (MIRROR_PIXEL | FACE_WET)){
              int c = sky[(v >> 16)*RING+((u >> 16) & 1023)] & 0xfff;
              int old = g_pic[i];
              g_pic[i] = ((((old & 0xf0f)*(16-lake)+(c & 0xf0f)*k+0x808) >> 4) & 0xf0f)
                | ((((old & 0xf0)*(16-lake)+(c & 0xf0)*k+0x80) >> 4) & 0xf0);
            }
            u += du; v += dv;
          }
          continue;
        }
#ifndef HOST_BUILD
        if (!draw_reference){
          span_sky(g_pic+at,g_deep+at,u,v,du,dv,sky);
          continue;
        }
#endif
        for (int i = at; i < at+16; ++i){
          if (!g_deep[i]){
            int col = (u >> 16) & 1023;
            int row = v >> 16;
            g_pic[i] = sky[row*RING+col] & 0xfff;
          }
          u += du; v += dv;
        }
      }
    }
  }
}

/* Reflection in a horizontal lake reverses world elevation, including
 * roll and pitch. Use the same panorama without reading another band. */
void sky_draw(struct Scene* s, int row0, int row1){
  struct Hour* h = &s->hour;
  /* The solid whiteout background was cleared in draw_begin. */
  if (h->haze_far <= FLAT_SKY_M) return;
  sun_path(s,row0,row1);
  make_sky(h,g_region.head ? g_region.head->horizon : 0);
  weather(h);
  panorama(&s->cam,row0,row1,0);
  if (h->mirror && (band_materials & FACE_WET)){
    struct Camera eye = s->cam;
    eye.ahead[2] = -eye.ahead[2];
    eye.right[2] = -eye.right[2];
    eye.up[2] = -eye.up[2];
    panorama(&eye,row0,row1,h->mirror);
  }
}
