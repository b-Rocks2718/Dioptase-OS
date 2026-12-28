/* A panorama wrapped around the world. Longitude comes from the horizontal
 * direction of the eye ray, height from its vertical component after
 * normalization. This also works looking straight down or upside down.
 * Sample the angles on a coarse grid, unwrapping each cell across north.
 *
 * Every process has a panorama of its own, finished with stars, sun, clouds
 * and the far ring, so that sampling it needs no second texture. When the
 * hour changes, its rows are painted anew from the top down, a slice a
 * beat. How far that has come is said by the scene (sky_follow), not
 * counted by each process: whoever draws whichever band sees the same sky,
 * and whoever has missed pictures makes up for them. */
#include "span.h"
#include "plat.h"

#define RING 1024
#define ROWS 256
#define LEVEL 64                     /* the row of the horizon */
#define POLE 184
#define CLOUD_ROWS 64                /* clouds and the far ring lie in so many rows from there up */
#define STARS_MOST 432               /* 27 for each step of Hour.stars */
#define SLICE_EDGES 33               /* SKY_SLICES and one more: bcc takes no sums here */
#define CLEAR_AIR 16                 /* no cloud: more than Hour.clouds can be */
static unsigned short* sky;          /* RING columns by ROWS elevations */
/* Two of them: the one that is shown, and the one before the last sudden change. Lightning goes to and fro between
 * the same two skies, and the second time neither has to be painted. */
static unsigned short* skies[2];
static int shown;                    /* which of them */
static struct Hour holds[2];         /* the hour that each shows, */
static int holds_kind[2];            /* and the horizon; -1: it is not finished */
static unsigned char vapour[65536];  /* how thin the streaks of cloud are, CLOUD_ROWS rows of RING */
static short slice_from[SLICE_EDGES]; /* the rows of each slice, counted from the top down */
static int painted[SKY_SLICES];      /* for which change of the hour each has been painted, 0 never */
static short star_x[STARS_MOST];     /* the stars of a row hang on a chain, */
static short star_next[STARS_MOST];
static short star_first[ROWS];       /* which begins here, NONE */
static struct Picture tiles[8];      /* the far ring, */
static int tiles_of = -1;            /* of this horizon */
static unsigned ring_ink[4096];      /* its colours in the haze, 256 far ones and 256 near ones for each tile, */
static int ring_for[8];              /* and for which change they have been mixed */
static struct Picture milky[4];
static unsigned short milky_ink[1024];
static int milky_strong;             /* the strength those are for */
#ifndef HOST_BUILD
static unsigned short lake_ink[4096];
#endif

/* What a row costs, roughly: the far ring most, then the milky way over the flats; the rest hardly anything. */
static int row_costs(int y){ return y < LEVEL ? 1 : y < LEVEL+CLOUD_ROWS ? 14 : y < LEVEL+144 ? 7 : 1; }

/* Whatever does not depend on the hour: where the stars are, the streaks of
 * cloud, and slices that take equally long. */
static void plan(void){
  static short star_y[STARS_MOST];
  unsigned seed = 237;
  for (int y = 0; y < ROWS; ++y) star_first[y] = NONE;
  for (int i = 0; i < 65536; ++i) vapour[i] = CLEAR_AIR;
  for (int i = 0; i < 72; ++i){
    int x = fx_random(&seed,RING);
    int y = fx_random(&seed,52)+7;
    int width = 9+fx_random(&seed,56);
    for (int j = -width; j <= width; ++j){
      int r = (width-fx_abs(j))/10+fx_random(&seed,2);
      for (int k = -r; k <= r; ++k){
        int thick = fx_random(&seed,5)+fx_abs(k);
        if (y+k >= 0 && y+k < CLOUD_ROWS) vapour[(y+k)*RING+((x+j) & (RING-1))] = (unsigned char)thick;
      }
    }
  }
  seed = 237;
  for (int i = 0; i < STARS_MOST; ++i){
    star_x[i] = (short)fx_random(&seed,RING);
    star_y[i] = (short)(LEVEL+10+fx_random(&seed,POLE-16));
  }
  /* The chains lead from the first star to the last, so that of two in one place the later one stays. */
  for (int i = STARS_MOST-1; i >= 0; --i){
    star_next[i] = star_first[star_y[i]];
    star_first[star_y[i]] = (short)i;
  }
  int sum = 0, all = 0, slice = 0;
  for (int y = 0; y < ROWS; ++y) all += row_costs(y);
  for (int n = 0; n < ROWS; ++n){
    int y = ROWS-1-n;
    while (slice < SLICE_EDGES && sum >= all*slice/SKY_SLICES) slice_from[slice++] = (short)n;
    sum += row_costs(y);
  }
  while (slice < SLICE_EDGES) slice_from[slice++] = ROWS;
}

/* Keep this large private block outside the ISA's short PC-relative
 * addressing range. Fork inherits a private mapping in each worker. */
int sky_init(void){
  skies[0] = (unsigned short*)plat_alloc(2*ROWS*RING*2);
  if (!skies[0]) return -1;
  skies[1] = skies[0]+ROWS*RING;
  sky = skies[0];
  holds_kind[0] = holds_kind[1] = -1;
  plan();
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

/* What a row cuts out of a disc with its warm, broad halo. The elevation
 * follows the direction of the two baked suns, so light and shadow agree. */
static void disc_row(unsigned short* row, int y, int yaw, int up, int moon){
  if (up < -DEGREES(12) || y < LEVEL || y > LEVEL+POLE) return;
  int dy = y-(LEVEL + (fx_sin(up)*POLE >> 14));
  int size = moon ? 5 : 15;
  int radius = moon ? 22 : 62;
  int slope = fx_cos(up);
  int most = radius*radius-dy*dy;
  if (most < 0) return;
  for (int way = -1; way <= 1; way += 2){
    for (int dx = way < 0 ? -1 : 0; dx >= -radius*2 && dx <= radius*2; dx += way){
      int off = dx*slope >> 14;
      if (off*off > most) break;
      int d = off*off+dy*dy;
      int x = ((yaw >> 6)+dx) & (RING-1);
      if (d <= size*size){
        int t = fx_clamp((dy+size)*256/(size*2),0,256);
        row[x] = (unsigned short)(moon ? 0xfed : display_colour(mix_rgb(0xff3c20,0xffed83,t),x,y));
      } else {
        int k = radius*radius*128/(radius*radius+12*d);
        int c = row[x];
        int colour = ((c & 15) << 16 | (c & 240) << 4 | (c >> 8))*17;
        row[x] = (unsigned short)display_colour(mix_rgb(colour,moon ? 0x9caaff : 0xffcf69,k),x,y);
      }
    }
  }
}

/* The far ring of a horizon is eight DTEX tiles. Texel rows 0..63 are
 * distant, 64..127 near. Within each half the bottom row meets the horizon.
 * Longitude starts in the east and increases towards the north. */
static void ring_open(int kind){
  static char* names[7] = {"sea","city","harbour","flats","peaks","tide","ring"};
  char name[24];
  tiles_of = kind;
  for (int k = 0; k < 8; ++k){
    tiles[k].log2 = 0;
    ring_for[k] = 0;
    if ((unsigned)kind >= 7) continue;
    char* prefix = "ring_";
    char* region = names[kind];
    int n = 0;
    while (*prefix) name[n++] = *prefix++;
    while (*region) name[n++] = *region++;
    name[n++] = '_'; name[n++] = (char)('0'+k); name[n] = 0;
    if (picture_named(name,tiles+k)) tiles[k].log2 = 0;
  }
}

/* Mix the colours of one tile with the light of the hour and its haze. */
static void ring_mix(int k, struct Hour* h, int number){
  ring_for[k] = number;
  if (tiles[k].log2 != 7) return;
  unsigned* ink = ring_ink+k*512;
  for (int i = 0; i < 256; ++i){
    unsigned w = tiles[k].palette[i];
    unsigned rgb = 0;
    for (int j = 0; j < 3; ++j){
      int field = w >> (1+10*j) & 1023;
      int ambient = j == 0 ? h->sky.r : j == 1 ? h->sky.g : h->sky.b;
      int light = fx_max(ambient,(field >> 5)*16);
      int c = fx_min(255,((field & 31)*light) >> 5);
      rgb |= (unsigned)c << (16-j*8);
    }
    ink[i] = mix_rgb(rgb,h->haze,122);
    ink[256+i] = mix_rgb(rgb,h->haze,58);
  }
}

/* One row of the far ring over the sky that is there: the near half of a tile goes before the far one. */
static void ring_row(unsigned short* row, int z, struct Hour* h, int number){
  for (int k = 0; k < 8; ++k){
    if (tiles[k].log2 != 7) continue;
    if (ring_for[k] != number) ring_mix(k,h,number);
    unsigned char* far = tiles[k].level[0]+(63-z)*128;
    unsigned* ink = ring_ink+k*512;
    for (int u = 0; u < 128; ++u){
      int near = far[8192+u];
      int index = near ? 256+near : far[u];
      if (index) row[k*128+u] = (unsigned short)display_colour(ink[index],u,z);
    }
  }
}

/* The painter wraps four 128-column luminous panels around the salt
 * pan, between about 5 and 51 degrees. Their black mask leaves the
 * gradient alone. The regular sun, discs and distant ring go on top. */
static void milky_row(unsigned short* row, int y, int strength){
  if (y < 0 || y >= 128) return;
  if (milky_strong != strength){
    char name[8] = "milky_0";
    milky_strong = strength;
    for (int k = 0; k < 4; ++k){
      name[6] = (char)('0'+k);
      if (picture_named(name,milky+k)) milky[k].log2 = 0;
      if (milky[k].log2 != 7) continue;
      for (int i = 1; i < 256; ++i){
        unsigned w = milky[k].palette[i];
        int r = ((w >> 1 & 31)*strength+16) >> 5;
        int g = ((w >> 11 & 31)*strength+16) >> 5;
        int b = ((w >> 21 & 31)*strength+16) >> 5;
        milky_ink[k*256+i] = (unsigned short)(fx_min(15,r) | (fx_min(15,g) << 4) | (fx_min(15,b) << 8));
      }
    }
  }
  for (int k = 0; k < 4; ++k){
    if (milky[k].log2 != 7) return;
    unsigned char* from = milky[k].level[0]+(127-y)*128;
    unsigned short* to = row+k*256;
    unsigned short* ink = milky_ink+k*256;
    for (int x = 0; x < 128; ++x){
      int j = from[x];
      if (!j) continue;
      to[2*x] = light_add(to[2*x],ink[j]);
      to[2*x+1] = light_add(to[2*x+1],ink[j]);
    }
  }
}

/* One row of the panorama, from what lies farthest away to what is nearest. */
static void paint_row(int y, struct Hour* h, int kind, int number){
  unsigned short* row = sky+y*RING;
  int z = y-LEVEL;
  unsigned rgb = z < 0 ? mix_rgb(h->sky_low,kind ? 0x151330 : 0x103850,fx_min(233,-z*12+75)) :
    z < 72 ? mix_rgb(h->sky_low,h->sky_middle,z*256/72) :
    mix_rgb(h->sky_middle,h->sky_top,fx_min(256,(z-72)*256/(POLE-72)));
  unsigned* words = (unsigned*)row;
  unsigned a = (unsigned)display_colour(rgb,0,y) | (unsigned)display_colour(rgb,1,y) << 16;
  unsigned b = (unsigned)display_colour(rgb,2,y) | (unsigned)display_colour(rgb,3,y) << 16;
  for (int i = 0; i < RING/2; i += 8){
    words[i] = words[i+2] = words[i+4] = words[i+6] = a;
    words[i+1] = words[i+3] = words[i+5] = words[i+7] = b;
  }
  if (z < 0) return;
  int stars = fx_min(h->stars*27,STARS_MOST);
  for (int i = star_first[y]; i != NONE && i < stars; i = star_next[i]) row[star_x[i]] = i & 7 ? 0xb97 : 0xfed;
  if (kind == FLATS_HORIZON && h->stars) milky_row(row,z-16,h->stars);
  disc_row(row,y,h->sun_yaw,h->sun_up,0);
  if (h->stars) disc_row(row,y,h->moon_yaw,h->moon_up,1);
  if (z >= CLOUD_ROWS) return;
  if (h->clouds > 0){
    unsigned char* streak = vapour+z*RING;
    unsigned short cloud = (unsigned short)display_colour(mix_rgb(rgb,h->sky_low,78),0,1);
    for (int x = 0; x < RING; ++x) if (streak[x] < h->clouds) row[(x-h->turned) & (RING-1)] = cloud;
  }
  ring_row(row,z,h,number);
}

/* Slice i for a change of the hour; the first eight also mix the colours of a tile of the far ring, which is
 * needed only by those after them. */
static void paint_slice(int i, struct Hour* h, int kind, int number){
  if (tiles_of != kind) ring_open(kind);
  if (i < 8 && ring_for[i] != number) ring_mix(i,h,number);
  for (int n = slice_from[i]; n < slice_from[i+1]; ++n) paint_row(ROWS-1-n,h,kind,number);
  painted[i] = number;
}

/* Whether two hours have different skies. */
static int differs(struct Hour* a, struct Hour* b){
  return a->haze != b->haze || a->sky.r != b->sky.r || a->sky.g != b->sky.g || a->sky.b != b->sky.b ||
    a->sky_low != b->sky_low || a->sky_middle != b->sky_middle || a->sky_top != b->sky_top ||
    a->stars != b->stars || a->clouds != b->clouds || a->turned != b->turned ||
    a->sun_yaw != b->sun_yaw || a->sun_up != b->sun_up || a->moon_yaw != b->moon_yaw || a->moon_up != b->moon_up;
}

/* Whether a colour is so far from another one that the edge between them would be seen wandering over the sky. */
static int leaps(unsigned a, unsigned b){
  for (int k = 0; k < 24; k += 8) if (fx_abs((int)(a >> k & 255)-(int)(b >> k & 255)) > 72) return 1;
  return 0;
}

/* Called once for each picture by the process that fills in its scene: lets the sky follow the hour. A small change
 * runs over it in SKY_SLICES beats, and what has changed meanwhile comes with the next one; another horizon,
 * lightning, or a scene after a pause are there at once. */
void sky_follow(struct Scene* s, int kind){
  static struct SkyTurn now;
  static int before;                 /* the time of the last scene */
  struct Hour* h = &s->hour;
  int beats = s->time-before;
  before = s->time;
  if (now.number && now.slices == SKY_SLICES && now.kind == kind && !differs(&now.next,h)){
    s->turn_sky = now;
    return;
  }
  if (!now.number || beats < 0 || beats >= SKY_SLICES || now.kind != kind || leaps(now.next.sky_low,h->sky_low) || leaps(now.next.sky_middle,h->sky_middle) || leaps(now.next.sky_top,h->sky_top)){
    now.was = now.next = *h;
    now.kind = kind;
    now.slices = SKY_SLICES;
    now.number += 1;
  } else if (now.slices < SKY_SLICES) now.slices = fx_min(now.slices+beats,SKY_SLICES);
  else if (differs(&now.next,h)){
    now.was = now.next;
    now.next = *h;
    now.slices = fx_max(beats,1);
    now.number += 1;
  }
  s->turn_sky = now;
}

/* All of the sky has become another one: take the one from before if it is that, or paint over it. */
static void turn_over(struct Hour* h, int kind, int number){
  shown ^= 1;
  sky = skies[shown];
  if (holds_kind[shown] == kind && !differs(&holds[shown],h)) for (int i = 0; i < SKY_SLICES; ++i) painted[i] = number;
  else {
    holds_kind[shown] = -1;
    for (int i = 0; i < SKY_SLICES; ++i) paint_slice(i,h,kind,number);
  }
  holds[shown] = *h;
  holds_kind[shown] = kind;
}

/* Bring the panorama of this process to where the scene says it is. A scene that nobody has led (the viewer, the
 * tests) shows its hour at once. */
static void make_sky(struct Scene* s, int kind){
  static struct Hour alone;
  static int alone_kind = -1;
  static int alone_number = -1;
  struct SkyTurn* t = &s->turn_sky;
  if (!t->number){
    if (alone_kind != kind || differs(&alone,&s->hour)){
      alone = s->hour;
      alone_kind = kind;
      alone_number -= 1;
    }
    if (painted[0] != alone_number || painted[SKY_SLICES-1] != alone_number) turn_over(&alone,kind,alone_number);
    return;
  }
  if (painted[SKY_SLICES-1] == t->number) return;
  /* Nothing of this change yet, and all of it is due. */
  if (t->slices == SKY_SLICES && painted[0] != t->number){
    turn_over(&t->next,t->kind,t->number);
    return;
  }
  holds_kind[shown] = -1;
  for (int i = 0; i < SKY_SLICES; ++i){
    int number = t->number-(i >= t->slices);
    if (painted[i] != number) paint_slice(i,i < t->slices ? &t->next : &t->was,t->kind,number);
  }
  if (t->slices == SKY_SLICES){
    holds[shown] = t->next;
    holds_kind[shown] = t->kind;
  }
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
              int c = sky[(v >> 16)*RING+((u >> 16) & 1023)];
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
            g_pic[i] = sky[row*RING+col];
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
  make_sky(s,g_region.head ? g_region.head->horizon : 0);
  panorama(&s->cam,row0,row1,0);
  if (h->mirror && (band_materials & FACE_WET)){
    struct Camera eye = s->cam;
    eye.ahead[2] = -eye.ahead[2];
    eye.right[2] = -eye.right[2];
    eye.up[2] = -eye.up[2];
    panorama(&eye,row0,row1,h->mirror);
  }
}
