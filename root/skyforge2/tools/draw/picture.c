/* Compare one whole screen, disjoint bands and the bare Dioptase renderer.
 * A horizontal plane at ten metres below the eye makes the silhouette
 * independently observable in the ring. Profile a close pass and normal cruise.
 * The later passes deliberately clip geometry, glass and overlays. */
#include "../../cast.h"
#include "../../blast.h"
#include "../../mission.h"
#include "../../race.h"
#include "../../land_load.h"
#include "../../figures.h"
#include "../../plat.h"
#include "../../photo.h"
#include "../../span.h"
#ifdef HOST_BUILD
#include "../host/host.h"
#else
/* One bare core, reset entry and stack in start.s. The runner supplies
 * seven immutable 1 MiB slots above the stack, each with its byte count
 * in the first word. The zeroed arena occupies ordinary RAM below MMIO. */
#define BIRD_SLOT 0x02000000
#define MASK_SLOT 0x02100000
#define ICON_SLOT 0x02200000
#define BELL_SLOT 0x02300000
#define KITE_SLOT 0x02400000
#define TOWER_SLOT 0x02500000
#define BLAST_SLOT 0x02600000
#define PAGE 4096
#define LIMIT 0x04000000
static unsigned arena = 0x03000000;
void measure_begin(void);
void measure_end(void);

/* The fixtures have distinct first two letters after /skyforge2/data/. */
void* plat_map_file(char* path, int* bytes){
  int slot = path[16] == 'b' ? BIRD_SLOT : path[16] == 'c' ? MASK_SLOT : ICON_SLOT;
  if (path[16] == 't') slot = path[17] == 'h' ? BELL_SLOT : TOWER_SLOT;
  if (path[16] == 'b' && path[17] == 'l') slot = BLAST_SLOT;
  if (path[16] == 'g') slot = KITE_SLOT;
  *bytes = *(int*)slot;
  return (void*)(slot+PAGE);
}

/* Nothing in the arena is recycled before halt. */
void* plat_shared_pages(unsigned size){
  if (size > LIMIT-arena) return NULL;
  unsigned a = arena;
  arena += (size+PAGE-1)&~(PAGE-1);
  return (void*)a;
}

/* A single core owns every page for this test. */
void* plat_shared_alloc(unsigned size){ return plat_shared_pages(size); }

/* Nor does anybody else see the parent's own memory. */
void* plat_alloc(unsigned size){ return plat_shared_pages(size); }

/* Clear aligned words just as the game does on the OS. */
void fill_words(unsigned* p, unsigned v, unsigned n){ while (n--) *p++ = v; }

/* Report setup failures through main's status word at halt. */
void plat_log(char* fmt, int* args){ (void)fmt; (void)args; }
#endif

/* Ground level for the impact rings. */
int land_surface(int x, int y){ (void)x; (void)y; return 0; }

/* Bound the downward bounce when the fixture selects the hot biome. */
int relief_lava(int x, int y, int z){ (void)x; (void)y; (void)z; return 224; }

/* Fully lit reference over a flat background. */
int relief_sun(int x, int y, int z){ (void)x; (void)y; (void)z; return 256; }
static unsigned short pixels[75520], depths[75520];
unsigned short* g_pic;
unsigned short* g_deep;
static struct Frame f;

#define COLUMNS 400
#define BOTTOM 330
/* Keep the half-megabyte plane in the arena, away from the fixture's
 * short PC-relative loads of frame and instrument state. */
static unsigned* horizon[COLUMNS];
static unsigned short limits[8192];
static int vec[COLUMNS][2];

/* Known land depth for every ray, stored as in march.c. */
static void init_ring(void){
  for (int i = 0; i < 8192; ++i)
    limits[i] = fx_max(0,RING_HORIZON-(fx_turn(0,fx_atan2(i-4096,1024))*RING_TURN+32768 >> 16));
  for (int i = 0; i < COLUMNS; ++i){
    int x = fx_cos((i-COLUMNS/2)*ANGLE_TURN/RING_TURN), y = fx_sin((i-COLUMNS/2)*ANGLE_TURN/RING_TURN);
    vec[i][0] = x; vec[i][1] = y;
    for (int j = RING_HORIZON+1; j < BOTTOM; ++j){
      int distance = 160*4096/-shadows->slope[j];
      int z = distance*x >> 14;
      horizon[i][j] = (unsigned)fx_min(65535,DEEP_AT_1M*16/z) << 16 | 0x86dc;
    }
  }
}

/* The same columns in either drawing order. */
static void shade_ring(void){
  for (int i = 0; i < COLUMNS; ++i)
    cast_column(horizon[i],RING_HORIZON+1,BOTTOM,vec[i][0],vec[i][1],vec[i][0],0,limits+4096);
  cast_end();
}

/* A flying frame with a moving pose, two lamps and three knotted tails. */
static void flight(void){
  f.cam.focal = FOCAL;
  f.cam.ahead[0] = DIR_ONE; f.cam.up[2] = DIR_ONE; f.cam.right[1] = -DIR_ONE;
  f.hour.sun_yaw = DEGREES(-24);
  f.hour.sun_up = DEGREES(18);
  f.hour.sun.r = 255; f.hour.sun.g = 210; f.hour.sun.b = 154;
  f.hour.sky.r = 70; f.hour.sky.g = 82; f.hour.sky.b = 110;
  f.hour.haze = 2300;
  f.figures = 1;
  struct FigureDraw* d = f.figure;
  d->fig = FIG_BIRD; d->scale = 256; d->paint = -1;
  d->shine = 256; d->x = M(22); d->z = -M(5);
  d->ahead[0] = DIR_ONE; d->up[2] = DIR_ONE; d->right[1] = -DIR_ONE;
  d->pose2 = 2; d->mix = 70; d->casts = 1;
  d->lamps = BIRD_LAMP_PIP_L1 | BIRD_LAMP_PIP_R1;
  for (int n = 0; n < 3; ++n) for (int i = 0; i < 8; ++i){
    struct Stroke* s = f.stroke+f.strokes++;
    s->x0 = M(15)-CM(210)*i; s->x1 = s->x0-CM(210);
    s->y0 = CM(34)*(n-1)+fx_sin(i*9000+n*11000)*i/5;
    s->y1 = CM(34)*(n-1)+fx_sin((i+1)*9000+n*11000)*(i+1)/5;
    s->z0 = s->z1 = -M(5);
    s->size0 = 50-i*2; s->size1 = 48-i*2;
    s->colour = n == 0 ? 0x23d : n == 1 ? 0xc72 : 0x2cf;
    s->kind = STROKE_LIT;
  }
}

/* Include all particle and overlay kinds, including partially clipped
 * photos, transparent map pixels and a ribbon through the near plane. */
static int overlays(void){
  static unsigned short photo[4] = {0x05a,0x095,0xa44,0xfbe};
  if (photo_set(0,photo,2,2) || !photo_set(-1,photo,2,2)) return 1;
  f.figure[0].look = LOOK_GLASS;
  f.figure[0].much = 133; f.figure[0].tint = 0xefa;
  f.figure[0].parts = BIRD_PART_GLASS;
  for (int i = 0; i < 5; ++i){
    struct Glow* g = f.glow+f.glows++;
    g->x = M(26); g->y = M(8)-M(4)*i; g->z = M(5);
    g->size = 300; g->colour = 0x8be; g->kind = i;
  }
  f.stroke[0].x0 = -M(1); f.stroke[0].kind = STROKE_LIGHT;
  f.stroke[1].kind = STROKE_COVERS | STROKE_OVER;
  f.edges = 110; f.tint_by = 2; f.tint = 0x367;
  f.fade_to = 0x035; f.fade = 3;
  f.flats = 7;
  f.flat[0].kind = FLAT_SHEET; f.flat[0].y = -1;
  g_sheet[VIEW_W+4] = 0xfff;
  f.flat[1].kind = FLAT_BOX; f.flat[1].x = -10; f.flat[1].y = 30;
  f.flat[1].w = 58; f.flat[1].h = 20; f.flat[1].colour = 0x39d;
  f.flat[2].kind = FLAT_DIM; f.flat[2].x = 14; f.flat[2].y = 35;
  f.flat[2].w = 55; f.flat[2].h = 18; f.flat[2].fade = 6;
  f.flat[3].kind = FLAT_ICON; f.flat[3].what = ICON_TITLE; f.flat[3].x = 17; f.flat[3].y = 26;
  f.flat[4].kind = FLAT_PHOTO; f.flat[4].x = -1; f.flat[4].y = 234; f.flat[4].w = 2;
  f.flat[5].kind = FLAT_ADD; f.flat[5].what = ICON_EDGE_0; f.flat[5].x = 300;
  f.flat[6].kind = FLAT_ICON; f.flat[6].what = ICON_SMALL+33; f.flat[6].colour = FLAT_FULL | 0xacf;
  return 0;
}

/* Only the host's second invocation bypasses the crew-sized bands. */
static int direct;
static void draw(void){
  if (direct) picture_draw(&f,0,VIEW_H);
  else for (int y = 0; y < VIEW_H; y += 16) picture_draw(&f,y,fx_min(y+16,VIEW_H));
}

/* Include depth, even where two faces happen to have the same colour. */
static unsigned hash(unsigned sum){
  for (int i = 0; i < VIEW_W*VIEW_H; ++i)
    sum = sum*31+((unsigned)depths[i] << 16 | pixels[i]);
  return sum;
}

/* Replay an already prepared picture, including the depth and the
 * shadow plan. Nothing here may refresh the parent's projection. */
static unsigned replay(void){
  fill_words((unsigned*)pixels,0,VIEW_W*VIEW_H/2);
  fill_words((unsigned*)depths,0,VIEW_W*VIEW_H/2);
  init_ring();
  shade_ring();
  draw();
  unsigned sum = hash(0);
  for (int i = 0; i < COLUMNS; ++i) for (int j = RING_HORIZON+1; j < BOTTOM; ++j)
    sum = sum*31+horizon[i][j];
  return sum;
}

/* Prepare a different photo, empty geometry and a new sun while the
 * first picture is still live. Re-selecting either bank must yield the
 * original result, including the previous registration of photo zero. */
static int two_pictures(void){
  static struct Frame next;
  static unsigned short red[1] = {0x00f};
  fill_words((unsigned*)&f,0,sizeof(struct Frame)/4);
  flight();
  if (overlays()) return 0;
  picture_prepare(&f);
  unsigned sum = replay();
  picture_bank(1);
  if (photo_set(0,red,1,1)) return 0;
  next.cam = f.cam;
  next.hour = f.hour;
  next.hour.sun_yaw = DEGREES(61);
  next.flats = 1;
  next.flat[0].kind = FLAT_PHOTO;
  next.flat[0].w = 1;
  picture_prepare(&next);
  picture_bank(0);
  if (sum != replay()) return 0;
  picture_bank(1);
  pixels[0] = 0;
  picture_draw(&next,0,16);
  picture_bank(0);
  return pixels[0] == 0x00f;
}

/* Large models used to wrap around the signed product at 128 metres.
 * View each one from above and ahead. A valid silhouette must cover
 * pixels on both sides of the centre line in its enclosing sphere. */
static int large_model(int id, int metres){
  struct FigHeader* h = figure_file(id);
  if (!h) return 0;
  struct FigureDraw* d = f.figure;
  d->fig = id; d->look = 0; d->parts = 0;
  d->pose = d->pose2 = d->mix = 0;
  d->x = M(metres); d->z = 0;
  int a = DEGREES(26);
  d->ahead[0] = fx_cos(a); d->ahead[2] = fx_sin(a);
  d->up[0] = -fx_sin(a); d->up[2] = fx_cos(a);
  fill_words((unsigned*)depths,0,VIEW_W*VIEW_H/2);
  picture_prepare(&f);
  draw();
  int radius = ((h->reach+h->height/2) >> 8)+2;
  int far = DEEP_AT_1M/(metres+radius);
  int near = DEEP_AT_1M/(metres-radius);
  int left = 0, right = 0;
  for (int i = 0; i < VIEW_W*VIEW_H; ++i){
    int q = depths[i];
    if (!q) continue;
    if (q < far-1 || q > near+1) return 0;
    if (i%VIEW_W < VIEW_W/2) ++left;
    else ++right;
  }
  /* A wrap in the tall body projects its roof below the floor, nearly
   * doubling its area. Keep broad ranges around the inspected views. */
  if (id == FIG_TOWER && left+right > 16000) return 0;
  return left > 400 && right > 400;
}

/* Neither silhouette nor painted mask can move the underlying land. */
static unsigned ring_depth(void){
  unsigned sum = 0;
  for (int i = 0; i < COLUMNS; ++i) for (int j = RING_HORIZON+1; j < BOTTOM; ++j)
    sum = sum*31+(horizon[i][j] >> 16);
  return sum;
}

/* At cruise the eye is 44 m behind, 10 m above and pitched down
 * seven degrees (game_eye). Round the visible rectangle out to 250
 * columns and 120 rows of land, over a plane 40 m below the eye. */
#define CRUISE_LEFT 75
#define CRUISE_RIGHT 325
#define CRUISE_END 301
static int forward[COLUMNS];

/* Move the near fixture into the normal camera and rebuild its land
 * depths. Use the second hour, where the entire shadow is in view. */
static void setup_cruise(void){
  fill_words((unsigned*)&f,0,sizeof(struct Frame)/4);
  fill_words((unsigned*)depths,0,VIEW_W*VIEW_H/2);
  fill_words((unsigned*)pixels,0,VIEW_W*VIEW_H/2);
  flight();
  f.hour.sun_yaw = DEGREES(156); f.hour.sun_up = DEGREES(38);
  int c = fx_cos(DEGREES(7)), s = fx_sin(DEGREES(7));
  f.cam.ahead[0] = c; f.cam.ahead[2] = -s;
  f.cam.up[0] = s; f.cam.up[2] = c;
  f.figure[0].x = M(42); f.figure[0].z = -M(15);
  for (int i = 0; i < f.strokes; ++i){
    f.stroke[i].x0 += M(20); f.stroke[i].x1 += M(20);
    f.stroke[i].z0 -= M(10); f.stroke[i].z1 -= M(10);
  }
  for (int i = CRUISE_LEFT; i < CRUISE_RIGHT; ++i){
    forward[i] = vec[i][0]*c >> 14;
    for (int j = RING_HORIZON+1; j < CRUISE_END; ++j){
      int distance = 640*4096/-shadows->slope[j];
      int z = (distance*forward[i]+640*s) >> 14;
      horizon[i][j] = (unsigned)(DEEP_AT_1M*16/z) << 16 | 0x86dc;
    }
  }
  picture_prepare(&f);
}

/* The two entry points delimit one warm cruise for the profiler. */
void draw_cruise(void){
  picture_prepare(&f);
  for (int i = CRUISE_LEFT; i < CRUISE_RIGHT; ++i)
    cast_column(horizon[i],RING_HORIZON+1,CRUISE_END,vec[i][0],vec[i][1],forward[i],f.cam.ahead[2],limits+4096);
  cast_end();
  draw();
}

/* The cruise score includes the ground colours and requires a shadow. */
unsigned cruise_score(unsigned sum){
  int hits = 0;
  for (int i = CRUISE_LEFT; i < CRUISE_RIGHT; ++i)
    for (int j = RING_HORIZON+1; j < CRUISE_END; ++j){
      unsigned w = horizon[i][j];
      if ((w & 65535) != 0x86dc) ++hits;
      sum = sum*31+w;
    }
  return hits ? hash(sum) : 0;
}

/* Cover a full half-screen of ground, excluding only the very distant
 * horizon, with one soft mask. No figure or ribbon work in this pass. */
#define WASH_FIRST 209
#define WASH_END 327
static void setup_wash(void){
  f.figures = 0; f.casts = 1;
  struct Cast* b = f.cast;
  b->wide = 420; b->stretch = 256;
  b->soft = 200; b->dark = 90;
  b->x = -M(300); b->y = M(134); b->z = M(259);
  init_ring();
}

/* Include parent preparation and every job boundary in the profile. */
void draw_wash(void){
  shadow_begin(&f);
  for (int i = 40; i < 360; i += 8){
    for (int j = i; j < i+8; ++j)
      cast_column(horizon[j],WASH_FIRST,WASH_END,vec[j][0],vec[j][1],vec[j][0],0,limits+4096);
    cast_end();
  }
}

/* Catch skipping a patch, changing depth, or leaking beyond the job. */
unsigned wash_score(unsigned sum){
  int hits = 0;
  for (int i = 0; i < COLUMNS; ++i) for (int j = RING_HORIZON+1; j < BOTTOM; ++j){
    unsigned w = horizon[i][j];
    if ((w & 65535) != 0x86dc){
      if (i < 40 || i >= 360 || j < WASH_FIRST || j >= WASH_END) return 0;
      ++hits;
    }
    sum = sum*31+w;
  }
  return hits >= 37000 ? sum : 0;
}

/* Even a stack of dense foreground puffs must leave half the bird
 * visible. A puff behind it is still allowed solid central coverage. */
static int sand(void){
  f.strokes = 0; f.figure[0].lamps = 0;
  f.cam.ahead[0] = f.cam.up[2] = DIR_ONE;
  f.cam.ahead[2] = f.cam.up[0] = 0;
  f.glows = 3;
  for (int i = 0; i < f.glows; ++i){
    struct Glow* g = f.glow+i;
    g->kind = GLOW_PUFF; g->thin = g->over = 0;
    g->x = M(20+i); g->y = g->z = 0;
    g->size = 640; g->colour = 0x8ce;
  }
  fill_words((unsigned*)depths,0,VIEW_W*VIEW_H/2);
  glow_prepare(&f);
  glow_draw(0,VIEW_H);
  int n = 0;
  for (int i = 0; i < VIEW_W*VIEW_H; ++i) if (depths[i]){
    if ((i^(i/VIEW_W)) & 1) return 0;
    ++n;
  }
  if (n < 50) return 0;
  f.glows = 1; f.glow[0].x = M(48);
  fill_words((unsigned*)depths,0,VIEW_W*VIEW_H/2);
  glow_prepare(&f);
  glow_draw(0,VIEW_H);
  if (!depths[118*VIEW_W+160] || !depths[118*VIEW_W+161]) return 0;
  /* A bank of fully expanded flak puffs used to obscure the aircraft.
   * Verify the one-fifth bound across many overlaps and their offsets. */
  f.glows = 16;
  for (int i = 0; i < f.glows; ++i){
    struct Glow* g = f.glow+i;
    g->x = M(64+i%7); g->y = M((i%4)*24-36); g->z = M((i/4)*18-27);
    g->size = 9000; g->colour = 0x222;
    g->kind = GLOW_PUFF; g->thin = g->over = 0;
  }
  fill_words((unsigned*)depths,0,VIEW_W*VIEW_H/2);
  glow_prepare(&f);
  glow_draw(0,VIEW_H);
  int smoke = 0;
  for (int i = 0; i < VIEW_W*VIEW_H; ++i) if (depths[i]) ++smoke;
  return smoke > 1000 && smoke*5 <= VIEW_W*VIEW_H;
}

/* A long cable reaches the bottom edge seventy metres below the eye.
 * Its hidden end must never inflate the light radius over the horizon
 * or overflow the depth and width interpolation of the visible piece. */
static int cable(void){
  f.strokes = 1; f.glows = 0;
  struct Stroke* s = f.stroke;
  s->x0 = -M(20); s->x1 = M(265);
  s->y0 = s->y1 = 0;
  s->z0 = s->z1 = -M(70);
  s->size0 = 600; s->size1 = 300;
  s->colour = 0xed8; s->thin = 0; s->kind = STROKE_LIGHT;
  fill_words((unsigned*)pixels,0,VIEW_W*VIEW_H/2);
  fill_words((unsigned*)depths,0,VIEW_W*VIEW_H/2);
  glow_prepare(&f);
  glow_draw(0,VIEW_H);
  f.strokes = 0;
  int n = 0;
  for (int i = 0; i < VIEW_W*VIEW_H; ++i){
    if (!pixels[i]) continue;
    int x = i%VIEW_W - VIEW_W/2;
    if (i/VIEW_W < VIEW_H/2+45 || fx_abs(x) > 6 || depths[i]) return 0;
    ++n;
  }
  return n > 50;
}

/* The procedural strip material has no figure file. A gradient on a
 * single triangle must reach the centre even with zero active figures. */
static int strip(void){
  struct Vertex v[3];
  struct FigTri t;
  fill_words((unsigned*)&t,0,sizeof(struct FigTri)/4);
  t.b = 1; t.c = 2;
  f.glows = 0;
  fill_words((unsigned*)depths,0,VIEW_W*VIEW_H/2);
  picture_prepare(&f);
  for (int i = 0; i < 3; ++i){
    eye_point(&f.cam,v+i,M(60),i == 0 ? M(10) : i == 1 ? -M(10) : 0,i == 2 ? M(9) : -M(6));
    project_point(&f.cam,v+i);
    v[i].plain.r = i == 0 ? 256 : 0;
    v[i].plain.g = i == 1 ? 256 : 0;
    v[i].plain.b = i == 2 ? 256 : 0;
  }
  span_face(&f.cam,v,&t,TRI_BOTH,DRAWN_FIGURES);
  draw();
  int at = VIEW_W*118+160;
  return depths[at] && pixels[at] && pixels[at-12] != pixels[at+12];
}

/* Every pool full at once. Each wake has already wrapped once and
 * crosses several drawing jobs. Cover both bright and dark surfaces. */
static int trails[16];
static int setup_combat(void){
  blast_clear();
  int old = trail_new(TRAIL_SMOKE);
  trail_end(old);
  if (trail_point(old,1,2,3)) return 0;
  for (int i = 0; i < 16; ++i) trails[i] = trail_new(i%2);
  if (trail_point(old,1,2,3)) return 0;
  for (int n = 0; n < 110; ++n){
    blast_beat();
    for (int i = 0; i < 16; ++i)
      if (!trail_point(trails[i],M(85),M(55-n),M(50-6*i-n/4))) return 0;
    if (n >= 86 && n < 98)
      fx_burst(BLAST_LARGE | (n&1 ? BLAST_THORN : 0),M(65),M(48-8*(n-86)),M(3),0,0,0);
  }
  for (int i = 0; i < VIEW_W*VIEW_H; ++i){
    pixels[i] = i < VIEW_W*120 ? 0xe96 : 0x9cf;
    depths[i] = i%VIEW_W < 30 ? 65535 : 0;
  }
  return 1;
}

/* Include transient submissions and command projection in the cost. */
void draw_combat(void){
  blast_beat();
  for (int i = 0; i < 160; ++i)
    fx_tracer(M(62),M(44-6*(i%16)),M(30-7*(i/16)),0,M(6),-M(3),i&1 ? 0xfeb : TRACER_THORN);
  for (int i = 0; i < 16; ++i){
    trail_point(trails[i],M(85),-M(55),M(23-6*i));
    fx_engine(M(35),M(24)-CM(300)*i,-M(11),256,i&1 ? 0x15f : 0);
  }
  blast_prepare(&f);
  if (direct) blast_draw(0,VIEW_H);
  else for (int y = 0; y < VIEW_H; y += 16) blast_draw(y,fx_min(y+16,VIEW_H));
}

/* All foreground samples must still hide the effects. Verify showers
 * over both backgrounds and all original land depths. */
unsigned combat_score(unsigned sum){
  int sky = 0, sand = 0;
  for (int i = 0; i < VIEW_W*VIEW_H; ++i){
    if (depths[i] != (i%VIEW_W < 30 ? 65535 : 0)) return 0;
    if (pixels[i] != (i < VIEW_W*120 ? 0xe96 : 0x9cf)){
      if (depths[i]) return 0;
      if (i < VIEW_W*120) ++sky;
      else ++sand;
    }
  }
  if (sky < 800 || sand < 800) return 0;
  return hash(sum);
}

/* Long chords can touch every draw job. Exercise both signs of dy and
 * both horizontal edges, with the same translucent colours as in play. */
static unsigned crossing(unsigned sum){
  blast_clear();
  int a = trail_new(TRAIL_MISSILE), b = trail_new(TRAIL_SMOKE);
  trail_point(a,M(52),M(39),M(38));
  trail_point(b,M(52),-M(39),-M(38));
  blast_beat();
  trail_point(a,M(52),M(41),-M(38));
  trail_point(b,M(52),-M(41),M(38));
  fill_words((unsigned*)depths,0,VIEW_W*VIEW_H/2);
  fill_words((unsigned*)pixels,0,VIEW_W*VIEW_H/2);
  blast_prepare(&f);
  blast_draw(0,VIEW_H);
  for (int i = 0; i < VIEW_H; ++i){
    int changed = 0;
    for (int j = 0; j < VIEW_W; ++j) if (pixels[i*VIEW_W+j]) ++changed;
    if (!changed) return 0;
  }
  return hash(sum);
}

/* The only state read by the parent while constructing instruments.
 * No mission logic, flight simulation, sound, menus or terrain needed. */
struct Me me;
struct State st;
struct Arms arms;
struct Mission mission;
struct Target g_target[TARGETS];
struct LandPlace* g_places;
struct Event g_event[EVENTS];
int g_events;
struct RaceHud g_race_hud;
struct RivalInfo g_rivals[RACE_RIVALS];
int g_beats;

/* Simulate an uninterrupted player-controlled approach. */
int scene_runs(void){ return 0; }

/* The page stack is empty while the instrument fixture is active. */
int menu_page(void){ return 0; }

/* The reload line and the name of a pickup come from files that are not part of this program. */
int arms_reload(int arm){ (void)arm; return 420; }
char* race_pickup_name(int pick){ (void)pick; return "SHIELD"; }

/* This test has no terrain database and no place captions. */
char* land_name(int i){ (void)i; return ""; }

/* Put the visible gun lead on the exact boresight. A second contact
 * lies behind, while the hidden third one must leave no mark. */
static void setup_instruments(void){
  fill_words((unsigned*)&f,0,sizeof(struct Frame)/4);
  fill_words((unsigned*)pixels,0,VIEW_W*VIEW_H/2);
  fill_words((unsigned*)depths,0,VIEW_W*VIEW_H/2);
  f.cam.focal = FOCAL;
  f.cam.ahead[0] = DIR_ONE; f.cam.up[2] = DIR_ONE; f.cam.right[1] = -DIR_ONE;
  me.bird.nose_x = DIR_ONE; me.bird.boost = 190;
  g_target[TARGET_ME].hull = 62;
  arms.special[1] = ARM_BOMBS; arms.left[0] = 4; arms.left[1] = 2;
  arms.heat = 180; arms.target = 1; arms.aims = 1; arms.aim[0] = M(320);
  arms.warned = 39;
  for (int i = 1; i <= 3; ++i){
    struct Target* t = g_target+i;
    t->hull = t->hull_most = 100;
    t->x = i == 1 ? M(320) : -M(200);
    t->y = i == 1 ? M(60) : -M(100);
    t->side = SIDE_FOE;
    t->bits = i == 3 ? TARGET_HIDDEN : TARGET_GOAL;
  }
  g_target[1].lock = 256;
  mission.number = mission.lives = 3;
  mission.points = 4500; mission.chain = 3;
  hud_open();
  hud.goal[0].text = "INTERCEPT"; hud.goal[0].count = 1; hud.goal[0].need = 5;
  hud.clock = 2800; hud.label = "TIME";
  hud.face = HUD_MAGPIE; hud.radio = "I HAVE YOUR WING.\nTAKE THE ONE ON THE LEFT.";
  /* The radio needs some beats to unfold: a first picture begins that, the measured one comes when all is said and the mouth still moves. */
  g_beats = 25;
  hud_draw(&f);
  f.flats = 0;
  g_beats = 65;
}

/* Time both parent commands and all workers, including the radio. */
void draw_instruments(void){
  hud_draw(&f);
  overlay_prepare(&f);
  if (direct) overlay_draw(&f,0,VIEW_H);
  else for (int y = 0; y < VIEW_H; y += 16) overlay_draw(&f,y,fx_min(y+16,VIEW_H));
}

/* Verify the pilot can put the cross in the circle, tell the range
 * and find the rear contact on the radar, with just two dots despite
 * three slots. No arrow leads there while the first goal is in view. */
unsigned instrument_score(unsigned sum){
  int lead = 0, sight = 0, blips = 0, edges = 0, corners = 0, portrait = 0;
  for (int i = 0; i < f.flats; ++i){
    struct Flat* t = f.flat+i;
    if (t->kind != FLAT_ICON) continue;
    if (t->what == ICON_LEAD && t->x == 160 && t->y == 118) ++lead;
    if (t->what == ICON_SIGHT_HOT && t->x == 160 && t->y == 118) ++sight;
    if (t->what >= ICON_BLIP && t->what <= ICON_BLIP_GOAL) ++blips;
    if (t->what >= ICON_EDGE_0 && t->what <= ICON_EDGE_15) ++edges;
    if (t->what >= ICON_BRACKET_0 && t->what <= ICON_BRACKET_3) ++corners;
    if (t->what == ICON_RADIO_MAGPIE_1) ++portrait;
  }
  if (!lead || !sight || blips != 2 || edges || corners != 4 || !portrait || f.flats >= FLATS_MAX) return 0;
  return hash(sum);
}

/* The race has a closed loop, a rival ahead and an off-course pilot.
 * It must have a visible map and no inherited aiming or radio icons. */
static unsigned race_score(unsigned sum){
  f.flats = 0;
  hud.race = 1; hud.time = 3200; hud.best = 2990;
  hud.place = 2; hud.racers = 2; hud.lap = 1; hud.laps = 3;
  hud.pickup = "WALL"; hud.drift = 125; hud.gates = 4;
  hud.route[1][0] = hud.route[2][0] = 500;
  hud.route[2][1] = hud.route[3][1] = 800;
  hud.pilot[1][1] = 730; hud.pilot[0][0] = -200;
  hud_draw(&f);
  int maps = 0;
  for (int i = 0; i < f.flats; ++i){
    struct Flat* t = f.flat+i;
    if (t->kind == FLAT_PHOTO) ++maps;
    if (t->kind == FLAT_ICON && (t->what == ICON_SIGHT || t->what == ICON_SIGHT_HOT || t->what == ICON_RADIO_MAGPIE_1)) return 0;
  }
  if (maps != 1) return 0;
  overlay_prepare(&f);
  draw();
  return hash(sum);
}

/* The initial flight is warm. A second hour forces a new silhouette.
 * A painted shadow must not alter depth, glass must leave it untouched. */
#ifdef HOST_BUILD
int main(int argc, char** argv){
  direct = argc > 1;
  (void)argv;
#else
int main(void){
#endif
  fx_init();
  if (icons_load("/skyforge2/data/icons.dat") || figures_load() || !figure_file(FIG_BIRD)) return 1;
  unsigned* plane = (unsigned*)plat_shared_pages(COLUMNS*BOTTOM*4);
  if (!plane) return 22;
  for (int i = 0; i < COLUMNS; ++i) horizon[i] = plane+i*BOTTOM;
  g_pic = pixels; g_deep = depths;
  init_ring();
  unsigned z = ring_depth();
  flight();
  picture_prepare(&f);
#ifndef HOST_BUILD
  measure_begin();
#endif
  picture_prepare(&f);
  shade_ring();
  draw();
#ifndef HOST_BUILD
  measure_end();
#endif
  if (ring_depth() != z) return 9;
  unsigned sum = hash(0);
  for (int i = 0; i < COLUMNS; ++i) for (int j = RING_HORIZON+1; j < BOTTOM; ++j)
    sum = sum*31+horizon[i][j];
  int covered = 0;
  for (int i = 0; i < VIEW_W*VIEW_H; ++i) if (depths[i]) ++covered;
  if (covered < 500) return 2;
  f.hour.sun_yaw = DEGREES(156); f.hour.sun_up = DEGREES(38);
  init_ring();
  picture_prepare(&f);
  shade_ring();
  int hits = 0;
  for (int i = 0; i < COLUMNS; ++i) for (int j = RING_HORIZON+1; j < BOTTOM; ++j){
    unsigned w = horizon[i][j];
    if ((w & 65535) != 0x86dc) ++hits;
    sum = sum*31+w;
  }
  if (ring_depth() != z) return 9;
  if (hits < 100) return 3;
  f.casts = 1; f.cast[0].dark = 180; f.cast[0].wide = 20;
  f.cast[0].x = M(30); f.cast[0].z = -M(8); f.cast[0].stretch = 320;
  f.cast[0].soft = 80; f.cast[0].turn = 8192;
  if (overlays()) return 4;
  picture_prepare(&f);
  shade_ring();
  if (ring_depth() != z) return 9;
  draw();
  sum = hash(sum);
  for (int i = 0; i < COLUMNS; ++i) for (int j = RING_HORIZON+1; j < BOTTOM; ++j)
    sum = sum*31+horizon[i][j];
  /* A large solar-aligned stain takes the fast painted-mask path. */
  f.cast[0].turn = 0; f.cast[0].wide = 300; f.cast[0].stretch = 256;
  f.cast[0].dark = 34; f.cast[0].soft = 200;
  picture_prepare(&f);
  shade_ring();
  if (ring_depth() != z) return 9;
  for (int i = 0; i < COLUMNS; ++i) for (int j = RING_HORIZON+1; j < BOTTOM; ++j)
    sum = sum*31+horizon[i][j];
  f.flats = f.glows = f.strokes = f.fade = f.tint_by = f.edges = f.casts = 0;
  f.figure[0].x = M(4); f.figure[0].z = 0; f.figure[0].lamps = 0;
  fill_words((unsigned*)depths,0,VIEW_W*VIEW_H/2);
  picture_prepare(&f);
  draw();
  for (int i = 0; i < VIEW_W*VIEW_H; ++i) if (depths[i]) return 5;
  sum = hash(sum);
  if (!large_model(FIG_THE_BELL,380)) return 6;
  sum = hash(sum);
  if (!large_model(FIG_GREAT_KITE,1080)) return 7;
  sum = hash(sum);
  if (!large_model(FIG_TOWER,235)) return 8;
  sum = hash(sum);
  setup_cruise();
  draw_cruise();
  sum = cruise_score(sum);
  if (!sum) return 10;
  if (!sand()) return 11;
  sum = hash(sum);
  if (!cable()) return 23;
  sum = hash(sum);
  setup_wash();
  draw_wash();
  sum = wash_score(sum);
  if (!sum || ring_depth() != z) return 12;
  if (cast_remote(0,0,0,0x86dc) == 0x86dc || cast_remote(0,3500,0,0x86dc) != 0x86dc) return 14;
  if (!strip()) return 13;
  sum = hash(sum);
  if (!setup_combat()) return 15;
  draw_combat();
  sum = combat_score(sum);
  if (!sum) return 16;
  sum = crossing(sum);
  if (!sum) return 17;
  /* Rain must cross row jobs exactly once, and vanish when submerged. */
  blast_clear();
  fill_words((unsigned*)&f,0,sizeof(struct Frame)/4);
  fill_words((unsigned*)pixels,0,VIEW_W*VIEW_H/2);
  f.hour.rain = 16;
  f.cam.up[2] = 14000;
  f.cam.right[2] = -7800;
  f.rush = 240;
  f.time = 416;
  f.under = M(2);
  picture_prepare(&f);
  draw();
  for (int i = 0; i < VIEW_W*VIEW_H; ++i) if (pixels[i]) return 18;
  f.under = 0;
  draw();
  int drops = 0;
  for (int i = 0; i < VIEW_W*VIEW_H; ++i) if (pixels[i]) ++drops;
  if (drops < 80) return 19;
  sum = hash(sum);
  setup_instruments();
  draw_instruments();
  sum = instrument_score(sum);
  if (!sum) return 20;
  sum = race_score(sum);
  if (!sum) return 21;
  if (!two_pictures()) return 24;
#ifdef HOST_BUILD
  printf("%08x\n",sum & 0x7fffffff);
  return 0;
#else
  return sum & 0x7fffffff;
#endif
}
