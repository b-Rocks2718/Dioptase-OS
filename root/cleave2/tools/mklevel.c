/* mklevel: turns a region described in text, as tools/carve.py writes it, into
 * the binary file the game loads. Runs on the development machine only.
 *
 *   mklevel NAME.txt data/NAME.lvl [-fast]
 *
 * It cuts the empty cells into convex boxes with openings between them, packs
 * the walls into a texture atlas, and bakes the light: direct light from every
 * lamp tile and sky window with soft shadows, the sun, then several bounces of
 * coloured indirect light; and all of that a second time if the region has
 * lamps that come on later.
 *
 * Text format, one directive a line, # starts a comment:
 *   title TEXT
 *   size NX NY NZ
 *   exposure F                  scales all light before it is encoded
 *   ambient R G B               light that reaches everything
 *   detail D                    density of ordinary walls, -1 or 0 (level_format.h)
 *   plumb DIR|own               which way is up here, or that everybody has their own
 *   style N                     what machines look like: 1 hotel, 2 wheel, 3 station, 4 kernel
 *   lit SIGNAL                  this signal switches from the first to the second set of lamps
 *   sky N ZR ZG ZB HR HG HB     painted sky N; light from its zenith and its horizon
 *   turn DIR F                  the sky turns about that axis, F degrees a second
 *   sun X Y Z R G B SIZE        the way to the sun, its light, and its radius in degrees
 *   mat I tex=N dens=D kind=K cut=C self=S refl=R,G,B emit=R,G,B emit2=R,G,B
 *   layer Z                     followed by NY rows, north first, two characters a cell:
 *                               .. space, ** glass, || bars, or a material in hexadecimal
 *   paint X0 Y0 Z0 X1 Y1 Z1 FACE I     repaints wall faces (FACE: +x..-z, the
 *                               side of the solid cell that shows)
 *   split AXIS AT               no box crosses this plane
 *   glow X Y Z R G B [2]        a small light with no lamp to show for it; 2: second set only
 *   trace SIGNAL FACE X,Y,Z X,Y,Z ...  a dotted line painted on walls
 *   decal FACE PIC X Y Z [sig=NAME|when=NAME] [rot=N] [scale=N] [ink=HEX]
 *                               a picture; shows PIC + the value of its signal, or
 *                               is there only while that is on
 *   TYPE key=value ...          a thing of the game, see entity_types below */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../level_format.h"

#define MAXD 64
#define MAXZ 48
#define MAXBOX 500
#define MAXOPEN 6000
#define MAXSURF 3000
#define MAXENT 200             /* MAX_THINGS of world.h */
#define MAXDECAL MAX_DECALS
#define MAXSIG 128             /* MAX_SIGNALS */
#define MAXLINK 64
#define BORDER 4                /* texels kept around each wall in the atlas */
#define MAX_COLS (ATLAS_COLS - 2 * BORDER)
#define SKY_CELLS 7             /* side of the hidden box that has the sky painted on it */
#define SKY_X 240               /* where it is, outside of every region */

static int nx, ny, nz;
static unsigned char solid[MAXZ][MAXD][MAXD];       /* material of a solid cell, 0 for space */
static unsigned char cls[MAXZ][MAXD][MAXD];
static unsigned char face[MAXZ][MAXD][MAXD][6];     /* material that each side of it shows */
static short boxof[MAXZ][MAXD][MAXD];

static struct LevelMat mats[MAX_MATS];
static float refl[MAX_MATS][3];
static float emit[2][MAX_MATS][3];
static struct LevelBox boxes[MAXBOX + 1];
static int nbox;
static struct LevelOpening opens[MAXOPEN];
static int nopen;
static struct LevelSurface surfs[MAXSURF];
static int nsurf;
static struct LevelEntity ents[MAXENT];
static int nent;
static struct LevelDecal decals[MAXDECAL];
static int ndecal;
static struct LevelLink links[MAXLINK];
static int nlink;
static unsigned char* tiles;
static int ntiles;
static int atlas_rows;

static float (*direct)[3];      /* per luxel, all surfaces in a row */
static float (*total)[3];
static float (*next)[3];
static int nlux;

static char title[32];
static float exposure = 1.0f;
static float ambient[3];
static float glow_pos[64][3], glow_col[64][3];
static int glow_set[64];
static int nglow;
static int fast;
static int detail;
static int plumb = 4;
static int lit;
static int style;
static int sky;                 /* 1 + number of the painted sky */
static int sky_axis, sky_speed; /* as in the header */
static float sky_top[3], sky_low[3];
static float sun_dir[3], sun_col[3], sun_size;
static int has_sun;
static int nsplit;
static int split_axis[64], split_at[64];
static int set;                 /* of lamps, that is being baked */

static char sig_names[MAXSIG][24];
static int nsig = 1;

static const int axis_of[6] = {0, 0, 1, 1, 2, 2};
static const int sign_of[6] = {1, -1, 1, -1, 1, -1};

/* Stop with a message that names the file and line at fault. */
static const char* src_name;
static int src_line;
static void fail(const char* what, const char* detail){
  fprintf(stderr, "mklevel: %s:%d: %s%s%s\n", src_name, src_line, what, detail ? ": " : "", detail ? detail : "");
  exit(1);
}

/* Index of a direction written +x .. -z. */
static int dir_of(const char* s){
  if ((s[0] == '+' || s[0] == '-') && s[1] >= 'x' && s[1] <= 'z') return (s[1]-'x')*2 + (s[0]=='-');
  fail("not a direction (+x .. -z)", s);
  return 0;
}

/* Number of the signal called name, making a new one if it is not known. */
static int signal_of(const char* name){
  for (int i = 1; i < nsig; i++) if (!strcmp(sig_names[i], name)) return i;
  if (nsig == MAXSIG) fail("too many signals", name);
  snprintf(sig_names[nsig], sizeof sig_names[0], "%s", name);
  return nsig++;
}

/* One line of the entity vocabulary: directive name and ENT_ number. */
static const struct { const char* name; int type; } entity_types[] = {
  {"start", ENT_START}, {"done", ENT_DONE}, {"door", ENT_DOOR}, {"plate", ENT_PLATE},
  {"pedestal", ENT_PEDESTAL}, {"box", ENT_BOX}, {"flush", ENT_FLUSH}, {"emitter", ENT_EMITTER},
  {"receiver", ENT_RECEIVER}, {"bus", ENT_BUS}, {"lift", ENT_LIFT}, {"pad", ENT_PAD},
  {"trigger", ENT_TRIGGER}, {"cleft", ENT_CLEFT}, {"tool", ENT_TOOL}, {"prop", ENT_PROP},
  {"logic", ENT_LOGIC}, {"pair", ENT_PAIR}, {"gate", ENT_GATE}, {"plumb_bob", ENT_PLUMB},
  {"still", ENT_STILL}, {"fork", ENT_FORK}, {"join", ENT_JOIN}, {"bench", ENT_BENCH},
  {"motes", ENT_MOTES}, {"soul", ENT_SOUL}, {"call", ENT_CALL},
  {"keep", ENT_KEEP}, {"panel", ENT_PANEL}, {"hush", ENT_HUSH}, {0, 0}
};

static int q16(double v){ return (int)floor(v * 65536.0 + 0.5); }

static int cell_empty(int x, int y, int z){
  return x >= 0 && y >= 0 && z >= 0 && x < nx && y < ny && z < nz && solid[z][y][x] == 0;
}

struct PendingPaint { int lo[3], hi[3], dir, mat; };
struct PendingDecal { double p[3]; int dir, pic, sig, rot, scale, ink, when; };
static struct PendingPaint paints[2000];
static int npaint;
static struct PendingDecal pdecals[MAXDECAL];
static int npdecal;

#define MAXLINES 12000
static char (*raw_lines)[512];
static int nraw;

static void triple(const char* v, float* to){
  if (sscanf(v, "%f,%f,%f", to, to+1, to+2) != 3) fail("three numbers expected", v);
}

static void parse_place(const char* v, double* p){
  if (sscanf(v, "%lf,%lf,%lf", p, p+1, p+2) != 3) fail("not a place", v);
}

static int mat_index(const char* v){
  int m = atoi(v);
  if (m < 1 || m >= MAX_MATS) fail("not a material", v);
  return m;
}

/* A material: how it looks and what it does to light. */
static void read_mat(char** tok, int nt){
  int m = mat_index(tok[1]);
  int given = 0;
  for (int k = 2; k < nt; k++){
    char* eq = strchr(tok[k], '='); if (!eq) fail("expected key=value", tok[k]);
    *eq = 0; char* v = eq+1;
    if (!strcmp(tok[k], "tex")) mats[m].tex = atoi(v);
    else if (!strcmp(tok[k], "dens")) mats[m].dens = atoi(v);
    else if (!strcmp(tok[k], "kind")) mats[m].kind = atoi(v);
    else if (!strcmp(tok[k], "cut")) mats[m].cut = atoi(v);
    else if (!strcmp(tok[k], "self")) mats[m].self = atoi(v);
    else if (!strcmp(tok[k], "refl")) triple(v, refl[m]);
    else if (!strcmp(tok[k], "emit")) triple(v, emit[0][m]);
    else if (!strcmp(tok[k], "emit2")){ triple(v, emit[1][m]); given = 1; }
    else fail("unknown property of a material", tok[k]);
  }
  if (!given) memcpy(emit[1][m], emit[0][m], sizeof emit[0][m]);
}

/* The rows of a layer, which begin at line i. */
static void read_layer(int z, int i){
  if (!nx) fail("size has to come before the first layer", 0);
  if (z < 0 || z >= nz) fail("no such layer", raw_lines[i-1]);
  for (int r = 0; r < ny; r++){
    char* s = raw_lines[i + r];
    int y = ny-1-r;
    src_line = i + r + 1;
    if ((int)strlen(s) != 2 * nx) fail("map row is not as wide as the region", s);
    for (int x = 0; x < nx; x++){
      char two[3] = {s[2*x], s[2*x+1], 0};
      cls[z][y][x] = CELL_AIR;
      solid[z][y][x] = 0;
      if (!strcmp(two, "**")) cls[z][y][x] = CELL_GLASS;
      else if (!strcmp(two, "||")) cls[z][y][x] = CELL_BARS;
      else if (strcmp(two, "..")){
        int m = strtol(two, 0, 16);
        if (m < 1 || m >= MAX_MATS) fail("unknown cell", two);
        solid[z][y][x] = m;
      }
    }
  }
}

static void read_entity(char** tok, int nt){
  int type = 0;
  for (int k = 0; entity_types[k].name; k++) if (!strcmp(entity_types[k].name, tok[0])) type = entity_types[k].type;
  if (!type) fail("unknown directive", tok[0]);
  if (nent == MAXENT) fail("too many things", 0);
  struct LevelEntity* e = &ents[nent++];
  memset(e, 0, sizeof *e);
  e->type = type;
  e->up = 4;
  double p[3] = {0,0,0}, size[3] = {0,0,0};
  int nin = 0;
  for (int k = 1; k < nt; k++){
    char* eq = strchr(tok[k], '='); if (!eq) fail("expected key=value", tok[k]);
    *eq = 0; char* v = eq+1;
    if (!strcmp(tok[k], "at")) parse_place(v, p);
    else if (!strcmp(tok[k], "size")) parse_place(v, size);
    else if (!strcmp(tok[k], "id")) e->id = signal_of(v);
    else if (!strcmp(tok[k], "in")){
      for (char* t = strtok(v, ","); t; t = strtok(0, ",")){
        if (nin == 4) fail("more than four inputs", 0);
        e->in[nin++] = t[0] == '!' ? -signal_of(t+1) : signal_of(t);
      }
    } else if (!strcmp(tok[k], "dir")) e->dir = dir_of(v);
    else if (!strcmp(tok[k], "up")) e->up = dir_of(v);
    else if (!strcmp(tok[k], "scale")) e->scale = atoi(v);
    else if (!strcmp(tok[k], "ev")) e->event = atoi(v);
    else if (!strcmp(tok[k], "while")) e->p[6] = 1 + signal_of(v);     /* props and souls */
    else if (tok[k][0] == 'p' && tok[k][1] >= '0' && tok[k][1] < '0' + ENT_PARAMS && !tok[k][2]){
      e->p[tok[k][1]-'0'] = strchr(v, '.') ? q16(atof(v)) : (int)strtol(v, 0, 0);
    } else if (!strcmp(tok[k], "to")){
      double q[3]; parse_place(v, q);
      for (int a = 0; a < 3; a++) e->p[a] = q16(q[a]);
    } else fail("unknown key", tok[k]);
  }
  for (int a = 0; a < 3; a++){ e->pos[a] = q16(p[a]); e->size[a] = q16(size[a]); }
}

static void read_all(void){
  for (int i = 0; i < nraw; i++){
    src_line = i+1;
    char buf[512]; strcpy(buf, raw_lines[i]);
    if (!strncmp(buf, "layer ", 6)){
      if (i + ny >= nraw) fail("rows are missing", 0);
      read_layer(atoi(buf+6), i+1);
      i += ny;
      continue;
    }
    if (buf[0] == '#') continue;
    char* hash = strstr(buf, " # "); if (hash) *hash = 0;
    char* tok[64]; int nt = 0;
    for (char* t = strtok(buf, " \t"); t && nt < 64; t = strtok(0, " \t")) tok[nt++] = t;
    if (!nt) continue;
    if (!strcmp(tok[0], "title")){
      char* p = raw_lines[i]+5; while (*p == ' ') p++;
      snprintf(title, sizeof title, "%s", p);
    } else if (!strcmp(tok[0], "size")){
      if (nt != 4) fail("size needs three numbers", 0);
      nx = atoi(tok[1]); ny = atoi(tok[2]); nz = atoi(tok[3]);
      if (nx < 1 || ny < 1 || nz < 1 || nx > MAXD || ny > MAXD || nz > MAXZ) fail("size is out of range", raw_lines[i]);
    } else if (!strcmp(tok[0], "exposure")) exposure = atof(tok[1]);
    else if (!strcmp(tok[0], "detail")) detail = atoi(tok[1]);
    else if (!strcmp(tok[0], "plumb")) plumb = strcmp(tok[1], "own") ? dir_of(tok[1]) : -1;
    else if (!strcmp(tok[0], "lit")) lit = signal_of(tok[1]);
    else if (!strcmp(tok[0], "style")) style = atoi(tok[1]);
    else if (!strcmp(tok[0], "ambient")) for (int a = 0; a < 3; a++) ambient[a] = atof(tok[1+a]);
    else if (!strcmp(tok[0], "sky")){
      if (nt != 8) fail("sky needs a number and two colours", 0);
      sky = atoi(tok[1]) + 1;
      for (int a = 0; a < 3; a++){ sky_top[a] = atof(tok[2+a]); sky_low[a] = atof(tok[5+a]); }
    } else if (!strcmp(tok[0], "turn")){
      if (nt != 3) fail("turn needs an axis and degrees a second", 0);
      sky_axis = dir_of(tok[1]);
      sky_speed = (int)floor(atof(tok[2]) * 65536 / 360 / 60 * 256 + 0.5);
    } else if (!strcmp(tok[0], "sun")){
      if (nt != 8) fail("sun needs a direction, a colour and a size", 0);
      for (int a = 0; a < 3; a++){ sun_dir[a] = atof(tok[1+a]); sun_col[a] = atof(tok[4+a]); }
      float l = sqrtf(sun_dir[0]*sun_dir[0] + sun_dir[1]*sun_dir[1] + sun_dir[2]*sun_dir[2]);
      for (int a = 0; a < 3; a++) sun_dir[a] /= l;
      sun_size = tanf(atof(tok[7]) * 3.14159f/180);
      has_sun = 1;
    } else if (!strcmp(tok[0], "mat")) read_mat(tok, nt);
    else if (!strcmp(tok[0], "split")){
      if (nsplit == 64) fail("too many splits", 0);
      split_axis[nsplit] = tok[1][0] - 'x'; split_at[nsplit++] = atoi(tok[2]);
    } else if (!strcmp(tok[0], "glow")){
      if (nt != 7 && nt != 8) fail("glow needs x y z r g b", 0);
      if (nglow == 64) fail("too many glows", 0);
      for (int a = 0; a < 3; a++){ glow_pos[nglow][a] = atof(tok[1+a]); glow_col[nglow][a] = atof(tok[4+a]); }
      glow_set[nglow++] = nt == 8;
    } else if (!strcmp(tok[0], "paint")){
      if (nt != 9) fail("paint needs x0 y0 z0 x1 y1 z1 face material", 0);
      if (npaint == 2000) fail("too many paints", 0);
      struct PendingPaint* p = &paints[npaint++];
      for (int a = 0; a < 3; a++){ p->lo[a] = atoi(tok[1+a]); p->hi[a] = atoi(tok[4+a]); }
      p->dir = dir_of(tok[7]); p->mat = mat_index(tok[8]);
    } else if (!strcmp(tok[0], "trace")){
      int sig = signal_of(tok[1]); int d = dir_of(tok[2]);
      double a[3], b[3]; parse_place(tok[3], a);
      for (int k = 4; k < nt; k++){
        parse_place(tok[k], b);
        double len = sqrt((b[0]-a[0])*(b[0]-a[0])+(b[1]-a[1])*(b[1]-a[1])+(b[2]-a[2])*(b[2]-a[2]));
        int n = (int)(len*4 + 0.5); if (n < 1) n = 1;
        for (int j = 0; j < n; j++){
          if (npdecal == MAXDECAL) fail("too many decals", 0);
          struct PendingDecal* q = &pdecals[npdecal++];
          for (int e = 0; e < 3; e++) q->p[e] = a[e] + (b[e]-a[e])*(j+0.5)/n;
          q->dir = d; q->pic = 0; q->sig = sig; q->rot = 0; q->scale = 2; q->ink = 0; q->when = 0;
        }
        memcpy(a, b, sizeof a);
      }
    } else if (!strcmp(tok[0], "decal")){
      if (nt < 6) fail("decal needs face pic x y z", 0);
      if (npdecal == MAXDECAL) fail("too many decals", 0);
      struct PendingDecal* q = &pdecals[npdecal++];
      q->dir = dir_of(tok[1]); q->pic = atoi(tok[2]);
      for (int e = 0; e < 3; e++) q->p[e] = atof(tok[3+e]);
      q->sig = 0; q->rot = 0; q->scale = 2; q->ink = 0; q->when = 0;
      for (int k = 6; k < nt; k++){
        if (!strncmp(tok[k], "sig=", 4)) q->sig = signal_of(tok[k]+4);
        else if (!strncmp(tok[k], "when=", 5)){ q->sig = signal_of(tok[k]+5); q->when = 1; }
        else if (!strncmp(tok[k], "rot=", 4)) q->rot = atoi(tok[k]+4);
        else if (!strncmp(tok[k], "scale=", 6)) q->scale = (int)(2*atof(tok[k]+6) + 0.5);
        else if (!strncmp(tok[k], "ink=", 4)) q->ink = strtol(tok[k]+4, 0, 16);
        else fail("unknown decal option", tok[k]);
      }
    } else read_entity(tok, nt);
  }
}

/* ---- Boxes ---- */

/* The most cells a side of a box may have, for its walls to fit an atlas row. */
static int longest(void){ return MAX_COLS / TEXELS_PER_M(detail); }

/* Whether a plane that no box may cross lies between cells i - 1 and i. */
static unsigned char wall_at[3][MAXD + 1];

/* Largest box of still-unassigned cells of one class, by volume. */
static int largest_box(int* lo, int* hi){
  int best = 0;
  int most = longest();
  static int height[MAXD][MAXD];
  for (int c = 0; c <= CELL_BARS; c++)
  for (int z0 = 0; z0 < nz; z0++)
  for (int z1 = z0+1; z1 <= nz && z1-z0 <= most; z1++){
    if (z1 > z0+1 && wall_at[2][z1-1]) break;
    int any = 0;
    for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++){
      int ok = 1;
      for (int z = z0; z < z1 && ok; z++) ok = !solid[z][y][x] && cls[z][y][x] == c && boxof[z][y][x] == -1;
      height[y][x] = ok ? (y && !wall_at[1][y] ? height[y-1][x] : 0) + 1 : 0;
      any |= ok;
    }
    if (!any) break;
    for (int y = 0; y < ny; y++) for (int x0 = 0; x0 < nx; x0++){
      int h = most;
      for (int x1 = x0; x1 < nx && x1-x0 < most; x1++){
        if (x1 > x0 && wall_at[0][x1]) break;
        if (height[y][x1] < h) h = height[y][x1];
        if (!h) break;
        int v = (x1-x0+1)*h*(z1-z0);
        if (v > best){
          best = v;
          lo[0]=x0; hi[0]=x1+1; lo[1]=y-h+1; hi[1]=y+1; lo[2]=z0; hi[2]=z1;
        }
      }
    }
  }
  return best;
}

static void make_boxes(void){
  for (int i = 0; i < nsplit; i++) if (split_at[i] >= 0 && split_at[i] <= MAXD) wall_at[split_axis[i]][split_at[i]] = 1;
  for (int z = 0; z < nz; z++) for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) boxof[z][y][x] = -1;
  int lo[3], hi[3];
  while (largest_box(lo, hi)){
    if (nbox == MAXBOX) fail("too many boxes", 0);
    struct LevelBox* b = &boxes[nbox];
    memset(b, 0, sizeof *b);
    for (int a = 0; a < 3; a++){ b->lo[a] = lo[a]; b->hi[a] = hi[a]; }
    b->cls = cls[lo[2]][lo[1]][lo[0]];
    for (int z = lo[2]; z < hi[2]; z++) for (int y = lo[1]; y < hi[1]; y++) for (int x = lo[0]; x < hi[0]; x++) boxof[z][y][x] = nbox;
    nbox++;
  }
}

static void make_openings(void){
  for (int i = 0; i < nbox; i++){
    boxes[i].open0 = nopen;
    for (int j = 0; j < nbox; j++){
      if (i == j) continue;
      for (int d = 0; d < 6; d++){
        int a = axis_of[d];
        int touch = sign_of[d] > 0 ? boxes[i].hi[a] == boxes[j].lo[a] : boxes[i].lo[a] == boxes[j].hi[a];
        if (!touch) continue;
        struct LevelOpening o;
        o.dir = d; o.to = j;
        int ok = 1;
        for (int e = 0; e < 3; e++){
          if (e == a){ o.lo[e] = o.hi[e] = sign_of[d] > 0 ? boxes[i].hi[a] : boxes[i].lo[a]; continue; }
          o.lo[e] = boxes[i].lo[e] > boxes[j].lo[e] ? boxes[i].lo[e] : boxes[j].lo[e];
          o.hi[e] = boxes[i].hi[e] < boxes[j].hi[e] ? boxes[i].hi[e] : boxes[j].hi[e];
          if (o.lo[e] >= o.hi[e]) ok = 0;
        }
        if (!ok) continue;
        if (nopen == MAXOPEN) fail("too many openings", 0);
        opens[nopen++] = o;
        boxes[i].nopen++;
      }
    }
  }
}

/* ---- Walls ---- */

/* Material showing at a wall tile: the face of the solid cell beyond it. */
static int wall_mat(int x, int y, int z, int d){
  int p[3] = {x, y, z};
  p[axis_of[d]] += sign_of[d];
  if (p[0] < 0 || p[1] < 0 || p[2] < 0 || p[0] >= nx || p[1] >= ny || p[2] >= nz) fail("space reaches the edge of the region", 0);
  if (!solid[p[2]][p[1]][p[0]]) return MAT_NONE;
  return face[p[2]][p[1]][p[0]][d^1];
}

/* The density of a wall: as fine as its finest material asks for, if that fits
 * into a row of the atlas. */
static int pick_density(const struct LevelSurface* s){
  int want = detail;
  for (int i = 0; i < s->w * s->h; i++){
    int m = tiles[s->tiles + i];
    if (m && mats[m].kind == MATK_WALL && mats[m].dens > want) want = mats[m].dens;
  }
  int side = s->w;
  if (axis_of[s->dir] == 2 && s->h > side) side = s->h;
  while (want > detail && side * TEXELS_PER_M(want) > MAX_COLS) want--;
  return want;
}

static void make_surfaces(void){
  tiles = malloc(1 << 20);
  for (int i = 0; i < nbox; i++) for (int d = 0; d < 6; d++){
    struct LevelBox* B = &boxes[i];
    int a = axis_of[d];
    int b = a == 0 ? 1 : 0, c = a == 2 ? 1 : 2;
    int bl = 999, bh = -1, cl = 999, ch = -1;
    int p[3]; p[a] = sign_of[d] > 0 ? B->hi[a]-1 : B->lo[a];
    for (p[c] = B->lo[c]; p[c] < B->hi[c]; p[c]++) for (p[b] = B->lo[b]; p[b] < B->hi[b]; p[b]++){
      if (wall_mat(p[0], p[1], p[2], d) == MAT_NONE) continue;
      if (p[b] < bl) bl = p[b];
      if (p[b] > bh) bh = p[b];
      if (p[c] < cl) cl = p[c];
      if (p[c] > ch) ch = p[c];
    }
    if (bh < 0){ B->surf[d] = -1; continue; }
    if (nsurf == MAXSURF) fail("too many walls", 0);
    struct LevelSurface* s = &surfs[nsurf];
    memset(s, 0, sizeof *s);
    s->box = i; s->dir = d; s->b = b; s->c = c;
    s->b0 = bl; s->c0 = cl; s->w = bh-bl+1; s->h = ch-cl+1;
    s->tiles = ntiles;
    for (p[c] = cl; p[c] <= ch; p[c]++) for (p[b] = bl; p[b] <= bh; p[b]++) tiles[ntiles++] = wall_mat(p[0], p[1], p[2], d);
    s->dens = pick_density(s);
    s->light = nlux*3;
    nlux += (s->w*LUXELS_PER_M(s->dens)+1)*(s->h*LUXELS_PER_M(s->dens)+1);
    B->surf[d] = nsurf++;
  }
}

/* The rectangles of sky and mirror in the walls, as large as they can be. */
static void make_links(void){
  for (int i = 0; i < nsurf; i++){
    struct LevelSurface* s = &surfs[i];
    static unsigned char done[MAXD * MAXD];
    memset(done, 0, sizeof done);
    for (int y = 0; y < s->h; y++) for (int x = 0; x < s->w; x++){
      int m = tiles[s->tiles + y*s->w + x];
      if (done[y*s->w + x] || !m || (mats[m].kind != MATK_SKY && mats[m].kind != MATK_MIRROR)) continue;
      int x1 = x, y1 = y;
      while (x1 < s->w && tiles[s->tiles + y*s->w + x1] == m && !done[y*s->w + x1]) x1++;
      for (int ok = 1; ok && y1 < s->h;){
        for (int k = x; k < x1; k++) if (tiles[s->tiles + y1*s->w + k] != m || done[y1*s->w + k]) ok = 0;
        if (ok) y1++;
      }
      for (int v = y; v < y1; v++) for (int u = x; u < x1; u++) done[v*s->w + u] = 1;
      if (nlink == MAXLINK) fail("too many windows to the sky and mirrors", 0);
      struct LevelLink* l = &links[nlink++];
      struct LevelBox* B = &boxes[s->box];
      int a = axis_of[s->dir];
      memset(l, 0, sizeof *l);
      l->kind = mats[m].kind;
      l->box = s->box; l->dir = s->dir;
      l->lo[a] = l->hi[a] = sign_of[s->dir] > 0 ? B->hi[a] : B->lo[a];
      l->lo[s->b] = s->b0 + x; l->hi[s->b] = s->b0 + x1;
      l->lo[s->c] = s->c0 + y; l->hi[s->c] = s->c0 + y1;
      l->to = l->kind == MATK_SKY ? nbox : s->box;
      l->veil = mats[m].self ? mats[m].self : 16;
      if (l->kind == MATK_SKY && !sky) fail("a window to the sky, but no sky", 0);
    }
  }
}

/* The hidden box whose walls are the painted sky. */
static void make_sky(void){
  struct LevelBox* B = &boxes[nbox];
  int m = 0;
  for (int i = 1; i < MAX_MATS; i++) if (mats[i].kind == MATK_SKY) m = i;
  if (!sky || !m) return;
  memset(B, 0, sizeof *B);
  B->open0 = nopen;
  for (int a = 0; a < 3; a++){ B->lo[a] = a ? 0 : SKY_X; B->hi[a] = B->lo[a] + SKY_CELLS; }
  for (int d = 0; d < 6; d++){
    int a = axis_of[d];
    struct LevelSurface* s = &surfs[nsurf];
    memset(s, 0, sizeof *s);
    s->box = nbox; s->dir = d;
    s->b = a == 0 ? 1 : 0; s->c = a == 2 ? 1 : 2;
    s->b0 = B->lo[s->b]; s->c0 = B->lo[s->c]; s->w = s->h = SKY_CELLS;
    s->tiles = ntiles;
    for (int i = 0; i < SKY_CELLS * SKY_CELLS; i++) tiles[ntiles++] = m;
    B->surf[d] = nsurf++;
  }
  nbox++;
}

/* Atlas packing: shelves, tallest first. Floors and ceilings get a second,
 * transposed copy, so the renderer can always walk along atlas rows. */
struct Rect { int w, h, surf, turned; };
static int by_height(const void* pa, const void* pb){
  const struct Rect* a = pa; const struct Rect* b = pb;
  if (a->h != b->h) return b->h - a->h;
  if (a->w != b->w) return b->w - a->w;
  return a->surf - b->surf;
}
/* Walls start at multiples of 8 texels, so that all levels start at whole
 * words, with a gap of 8 between them that holds the borders of both. */
static void pack_atlas(void){
  atlas_rows = 2*BORDER;
  static struct Rect r[MAXSURF*2]; int n = 0;
  for (int i = 0; i < nsurf; i++){
    int t = TEXELS_PER_M(surfs[i].dens);
    r[n++] = (struct Rect){surfs[i].w*t+2*BORDER, surfs[i].h*t+2*BORDER, i, 0};
    surfs[i].tcol = surfs[i].trow = -1;
    if (axis_of[surfs[i].dir] == 2) r[n++] = (struct Rect){surfs[i].h*t+2*BORDER, surfs[i].w*t+2*BORDER, i, 1};
  }
  qsort(r, n, sizeof r[0], by_height);
  static struct { int row, h, used; } shelf[MAXSURF*2]; int ns = 0;
  for (int i = 0; i < n; i++){
    int k, best = -1;
    if (r[i].w > ATLAS_COLS) fail("a wall is too wide for the atlas", 0);
    for (k = 0; k < ns; k++){
      if (shelf[k].h < r[i].h || shelf[k].used + r[i].w > ATLAS_COLS) continue;
      if (best < 0 || shelf[k].h < shelf[best].h) best = k;
    }
    if (best < 0){
      best = ns++;
      shelf[best].row = atlas_rows; shelf[best].h = r[i].h; shelf[best].used = 2*BORDER;
      if (shelf[best].used + r[i].w > ATLAS_COLS) shelf[best].used = ATLAS_COLS - r[i].w;
      atlas_rows += r[i].h;
    }
    int col = shelf[best].used, row = shelf[best].row;
    shelf[best].used += r[i].w;
    if (r[i].turned){ surfs[r[i].surf].tcol = col; surfs[r[i].surf].trow = row; }
    else { surfs[r[i].surf].col = col; surfs[r[i].surf].row = row; }
  }
}

/* ---- Light ---- */

/* March a ray through the cells. Returns 0 if it travels maxt metres freely,
 * otherwise the wall tile it hits: last empty cell, side, and distance. */
struct Hit { int cell[3], dir; float t; };
static int cast(const float* o, const float* d, float maxt, struct Hit* hit){
  int c[3], step[3]; float tmax[3], tdelta[3];
  for (int a = 0; a < 3; a++){
    c[a] = (int)floorf(o[a]);
    if (d[a] > 1e-9f){ step[a] = 1; tdelta[a] = 1/d[a]; tmax[a] = (c[a]+1-o[a])/d[a]; }
    else if (d[a] < -1e-9f){ step[a] = -1; tdelta[a] = -1/d[a]; tmax[a] = (c[a]-o[a])/d[a]; }
    else { step[a] = 0; tdelta[a] = 1e30f; tmax[a] = 1e30f; }
  }
  for (;;){
    int a = tmax[0] < tmax[1] ? (tmax[0] < tmax[2] ? 0 : 2) : (tmax[1] < tmax[2] ? 1 : 2);
    if (tmax[a] >= maxt) return 0;
    int n[3] = {c[0], c[1], c[2]}; n[a] += step[a];
    if (!cell_empty(n[0], n[1], n[2])){
      if (hit){ memcpy(hit->cell, c, sizeof c); hit->dir = a*2 + (step[a] < 0); hit->t = tmax[a]; }
      return 1;
    }
    c[a] = n[a]; tmax[a] += tdelta[a];
  }
}

struct Lamp { float q[3]; float n[3]; float e[3]; int sky; };
static struct Lamp* lamps;
static int nlamps;
#define MAXLAMPS 60000
#define MANY_LAMPS 6000         /* from here on tiles are sampled at fewer points */

/* The light the sky sends down a direction. */
static void sky_light(float up, float* out){
  float k = up < 0 ? 0 : sqrtf(up);
  for (int e = 0; e < 3; e++) out[e] = sky_low[e] + (sky_top[e]-sky_low[e])*k;
}

static void find_lamps(void){
  if (!lamps) lamps = malloc(sizeof(struct Lamp) * MAXLAMPS);
  int count = 0;
  for (int pass = 0; pass < 2; pass++){
    int split_all = count * 16 < MANY_LAMPS ? 4 : count * 4 < MANY_LAMPS ? 2 : 1;
    if (fast && split_all > 2) split_all = 2;
    nlamps = 0;
    for (int z = 0; z < nz; z++) for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++){
      if (solid[z][y][x]) continue;
      for (int d = 0; d < 6; d++){
        int p1[3] = {x, y, z}; p1[axis_of[d]] += sign_of[d];
        if (cell_empty(p1[0], p1[1], p1[2])) continue;
        int m = wall_mat(x, y, z, d);
        float* e = emit[set][m];
        int is_sky = mats[m].kind == MATK_SKY;
        if (m == MAT_NONE || (!is_sky && e[0]+e[1]+e[2] <= 0)) continue;
        if (!pass){ count++; continue; }
        int a = axis_of[d], b = a == 0 ? 1 : 0, c = a == 2 ? 1 : 2;
        int split = split_all;
        if (e[0]+e[1]+e[2] < 4 && !is_sky && split > 2) split = 2;
        for (int i = 0; i < split; i++) for (int j = 0; j < split; j++){
          if (nlamps == MAXLAMPS) fail("too many lamp tiles", 0);
          struct Lamp* L = &lamps[nlamps++];
          float p[3] = {(float)x, (float)y, (float)z};
          p[a] += sign_of[d] > 0 ? 1.0f : 0.0f;
          p[b] += (i+0.5f)/split; p[c] += (j+0.5f)/split;
          memcpy(L->q, p, sizeof p);
          L->n[0] = L->n[1] = L->n[2] = 0; L->n[a] = -sign_of[d];
          L->sky = is_sky;
          for (int k = 0; k < 3; k++) L->e[k] = (is_sky ? 1 : e[k])/(split*split);
        }
      }
    }
  }
}

/* Light arriving at p with normal n straight from the lamps, the sky, the sun
 * and the glows. */
static void light_direct(const float* p, const float* n, float* out){
  out[0] = out[1] = out[2] = 0;
  float o[3] = {p[0]+n[0]*0.004f, p[1]+n[1]*0.004f, p[2]+n[2]*0.004f};
  for (int i = 0; i < nlamps; i++){
    const struct Lamp* L = &lamps[i];
    float v[3] = {L->q[0]-p[0], L->q[1]-p[1], L->q[2]-p[2]};
    float cp = v[0]*n[0]+v[1]*n[1]+v[2]*n[2];
    if (cp <= 0) continue;
    float cq = -(v[0]*L->n[0]+v[1]*L->n[1]+v[2]*L->n[2]);
    if (cq <= 0) continue;
    float d2 = v[0]*v[0]+v[1]*v[1]+v[2]*v[2];
    float f = cp*cq/(d2*(3.14159f*d2 + 1.0f/16));
    float e[3] = {L->e[0], L->e[1], L->e[2]};
    if (L->sky){
      float s[3]; sky_light(v[2]/sqrtf(d2), s);
      for (int k = 0; k < 3; k++) e[k] *= s[k];
    }
    if (f*(e[0]+e[1]+e[2]) < 1e-6f) continue;
    if (cast(o, v, 0.998f, 0)) continue;
    for (int k = 0; k < 3; k++) out[k] += e[k]*f;
  }
  if (has_sun){
    float cs = n[0]*sun_dir[0]+n[1]*sun_dir[1]+n[2]*sun_dir[2];
    int rays = fast ? 1 : 12, seen = 0;
    /* Two axes across the way to the sun, for its disc. */
    float u[3] = {-sun_dir[1], sun_dir[0], 0};
    float l = sqrtf(u[0]*u[0]+u[1]*u[1]); if (l < 1e-3f){ u[0] = 1; u[1] = 0; l = 1; }
    u[0] /= l; u[1] /= l;
    float w[3] = {sun_dir[1]*u[2]-sun_dir[2]*u[1], sun_dir[2]*u[0]-sun_dir[0]*u[2], sun_dir[0]*u[1]-sun_dir[1]*u[0]};
    if (cs > 0) for (int k = 0; k < rays; k++){
      float r = rays == 1 ? 0 : sun_size*sqrtf((k+0.5f)/rays), t = k*2.39996f;
      float d[3]; for (int e = 0; e < 3; e++) d[e] = sun_dir[e] + r*(u[e]*cosf(t)+w[e]*sinf(t));
      struct Hit h;
      if (cast(o, d, 1000, &h) && mats[wall_mat(h.cell[0], h.cell[1], h.cell[2], h.dir)].kind == MATK_SKY) seen++;
    }
    for (int e = 0; e < 3; e++) out[e] += sun_col[e]*cs*seen/rays * (cs > 0);
  }
  for (int i = 0; i < nglow; i++){
    if (glow_set[i] > set) continue;
    /* A glow is a ball of 0.3 m radius, sampled at its middle and six points. */
    static const float off[7][3] = {{0,0,0},{.3f,0,0},{-.3f,0,0},{0,.3f,0},{0,-.3f,0},{0,0,.3f},{0,0,-.3f}};
    for (int k = 0; k < 7; k++){
      float v[3]; for (int e = 0; e < 3; e++) v[e] = glow_pos[i][e]+off[k][e]-p[e];
      float cp = v[0]*n[0]+v[1]*n[1]+v[2]*n[2];
      if (cp <= 0) continue;
      float d2 = v[0]*v[0]+v[1]*v[1]+v[2]*v[2];
      if (cast(o, v, 0.999f, 0)) continue;
      float f = cp/(sqrtf(d2)*(d2+0.25f))/7;
      for (int e = 0; e < 3; e++) out[e] += glow_col[i][e]*f;
    }
  }
}

/* What a ray that hit a wall sees: the light the wall reflects. */
static void reflected(const float* o, const float* d, const struct Hit* h, float* out){
  int bi = boxof[h->cell[2]][h->cell[1]][h->cell[0]];
  const struct LevelSurface* s = &surfs[boxes[bi].surf[h->dir]];
  float pb = o[s->b]+d[s->b]*h->t - s->b0, pc = o[s->c]+d[s->c]*h->t - s->c0;
  int tb = h->cell[s->b]-s->b0, tc = h->cell[s->c]-s->c0;
  int m = tiles[s->tiles + tc*s->w + tb];
  int k = LUXELS_PER_M(s->dens);
  float x = pb*k, y = pc*k;
  int W = s->w*k, H = s->h*k;
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x > W-0.001f) x = W-0.001f;
  if (y > H-0.001f) y = H-0.001f;
  int xi = (int)x, yi = (int)y; float fx = x-xi, fy = y-yi;
  float (*L)[3] = total + s->light/3 + yi*(W+1) + xi;
  for (int e = 0; e < 3; e++){
    float v = (L[0][e]*(1-fx)+L[1][e]*fx)*(1-fy) + (L[W+1][e]*(1-fx)+L[W+2][e]*fx)*fy;
    out[e] = v*refl[m][e];
  }
}

static float hemi[4096][3];
static int nhemi;

static void make_hemisphere(int side){
  nhemi = 0;
  for (int i = 0; i < side; i++) for (int j = 0; j < side*2; j++){
    float u = (i+0.5f)/side, a = 6.2831853f*(j+0.5f+(i&1)*0.5f)/(side*2);
    float r = sqrtf(u);
    hemi[nhemi][0] = r*cosf(a); hemi[nhemi][1] = r*sinf(a); hemi[nhemi][2] = sqrtf(1-u); nhemi++;
  }
}

static void gather(const float* p, int d_in, float* out){
  /* d_in: direction the wall faces, i.e. of its normal. */
  int a = axis_of[d_in], b = (a+1)%3, c = (a+2)%3; float sg = sign_of[d_in];
  float sum[3] = {0,0,0};
  float o[3] = {p[0], p[1], p[2]}; o[a] += sg*0.004f;
  for (int i = 0; i < nhemi; i++){
    float d[3]; d[a] = sg*hemi[i][2]; d[b] = hemi[i][0]; d[c] = hemi[i][1];
    struct Hit h; float v[3];
    if (!cast(o, d, 1000, &h)) continue;
    reflected(o, d, &h, v);
    sum[0] += v[0]; sum[1] += v[1]; sum[2] += v[2];
  }
  for (int e = 0; e < 3; e++) out[e] = sum[e]/nhemi;
}

static void luxel_point(const struct LevelSurface* s, int i, int j, float* p){
  const struct LevelBox* B = &boxes[s->box];
  int a = axis_of[s->dir];
  p[a] = sign_of[s->dir] > 0 ? B->hi[a] : B->lo[a];
  p[s->b] = s->b0 + (float)i/LUXELS_PER_M(s->dens); p[s->c] = s->c0 + (float)j/LUXELS_PER_M(s->dens);
  int ax[2] = {s->b, s->c};
  for (int k = 0; k < 2; k++){
    if (p[ax[k]] < B->lo[ax[k]]+0.03f) p[ax[k]] = B->lo[ax[k]]+0.03f;
    if (p[ax[k]] > B->hi[ax[k]]-0.03f) p[ax[k]] = B->hi[ax[k]]-0.03f;
  }
  /* Just inside the box, so the ray starts in an empty cell. */
  p[a] -= sign_of[s->dir]*0.001f;
}

static int is_painted_sky(const struct LevelSurface* s){ return boxes[s->box].lo[0] == SKY_X; }

static void bake(void){
  memset(direct, 0, nlux*sizeof *direct);
  find_lamps();
  #pragma omp parallel for schedule(dynamic)
  for (int i = 0; i < nsurf; i++){
    const struct LevelSurface* s = &surfs[i];
    if (is_painted_sky(s)) continue;
    int k = LUXELS_PER_M(s->dens);
    float n[3] = {0,0,0}; n[axis_of[s->dir]] = -sign_of[s->dir];
    for (int y = 0; y <= s->h*k; y++) for (int x = 0; x <= s->w*k; x++){
      float p[3]; luxel_point(s, x, y, p);
      float (*L)[3] = &direct[s->light/3 + y*(s->w*k+1) + x];
      light_direct(p, n, *L);
      for (int e = 0; e < 3; e++) (*L)[e] += ambient[e];
    }
  }
  memcpy(total, direct, nlux*sizeof *total);
  int bounces = fast ? 2 : 5;
  make_hemisphere(fast ? 8 : 24);
  for (int b = 0; b < bounces; b++){
    if (b == bounces-1 && !fast) make_hemisphere(36);
    #pragma omp parallel for schedule(dynamic)
    for (int i = 0; i < nsurf; i++){
      const struct LevelSurface* s = &surfs[i];
      if (is_painted_sky(s)) continue;
      int k = LUXELS_PER_M(s->dens);
      for (int y = 0; y <= s->h*k; y++) for (int x = 0; x <= s->w*k; x++){
        float p[3], g[3]; luxel_point(s, x, y, p);
        gather(p, s->dir^1, g);
        int at = s->light/3 + y*(s->w*k+1) + x;
        for (int e = 0; e < 3; e++) next[at][e] = direct[at][e] + g[e];
      }
    }
    float (*t)[3] = total; total = next; next = t;
  }
}

/* Light to a byte: exposure, a soft shoulder, then the display's gamma. The
 * texture is stored gamma encoded too, so the game multiplies the two and gets
 * the encoded product. */
static int encode(float v){
  v *= exposure;
  v = v*(1+v*0.11f)/(1+v*0.75f);
  float g = powf(v < 0 ? 0 : v, 1/2.2f)*255.0f;
  return g > 255 ? 255 : (int)(g+0.5f);
}

/* ---- The file ---- */

static unsigned char* out; static int nout;
static int put(const void* p, int n){
  int at = nout; memcpy(out+nout, p, n); nout += n; while (nout & 3) out[nout++] = 0; return at;
}

static unsigned char* encode_light(void){
  unsigned char* lb = malloc(nlux*3 + 1);
  for (int i = 0; i < nlux; i++) for (int e = 0; e < 3; e++) lb[i*3+e] = encode(total[i][e]);
  return lb;
}

/* Ambient cubes for whatever moves, one per empty cell. */
static int nprobe;
static unsigned char* find_probes(const unsigned short* at){
  unsigned char* pr = calloc(nprobe, 18);
  make_hemisphere(fast ? 6 : 14);
  #pragma omp parallel for schedule(dynamic)
  for (int z = 0; z < nz; z++) for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++){
    if (solid[z][y][x]) continue;
    for (int d = 0; d < 6; d++){
      float p[3] = {x+0.5f, y+0.5f, z+0.5f}, n[3] = {0,0,0}, a[3], g[3]; n[axis_of[d]] = sign_of[d];
      light_direct(p, n, a); gather(p, d, g);
      for (int e = 0; e < 3; e++) pr[at[(z*ny+y)*nx+x]*18+d*3+e] = encode(a[e]+g[e]+ambient[e]);
    }
  }
  return pr;
}

static void place_decals(void){
  for (int i = 0; i < npdecal; i++){
    struct PendingDecal* q = &pdecals[i];
    int a = axis_of[q->dir]; float o[3] = {q->p[0], q->p[1], q->p[2]}, d[3] = {0,0,0};
    /* Step back from the wall, then look at it. */
    o[a] -= sign_of[q->dir]*0.3f; d[a] = sign_of[q->dir];
    struct Hit h;
    int c[3] = {(int)floorf(o[0]), (int)floorf(o[1]), (int)floorf(o[2])};
    if (!cell_empty(c[0], c[1], c[2]) || !cast(o, d, 1.5f, &h)){
      fprintf(stderr, "mklevel: %s: decal %d (picture %d) at %.2f,%.2f,%.2f touches no wall\n", src_name, i, q->pic, q->p[0], q->p[1], q->p[2]); continue;
    }
    int si = boxes[boxof[h.cell[2]][h.cell[1]][h.cell[0]]].surf[h.dir];
    struct LevelSurface* s = &surfs[si];
    if (ndecal == MAXDECAL) fail("too many decals", 0);
    struct LevelDecal* D = &decals[ndecal++];
    int t = TEXELS_PER_M(s->dens);
    memset(D, 0, sizeof *D);
    D->surf = si; D->pic = q->pic; D->signal = q->sig; D->rot = q->rot; D->ink = q->ink; D->when = q->when;
    /* In half texels per texel of the picture: q->scale counts at 32 to the metre. */
    D->scale = q->scale * t / 32; if (D->scale < 1) D->scale = 1;
    D->b = (int)floor((q->p[s->b]-s->b0)*t+0.5); D->c = (int)floor((q->p[s->c]-s->c0)*t+0.5);
    D->flip = q->dir == 0 || q->dir == 3;
  }
}

int main(int argc, char** argv){
  if (argc < 3){ fprintf(stderr, "usage: mklevel in.txt out.lvl [-fast]\n"); return 2; }
  fast = argc > 3 && !strcmp(argv[3], "-fast");
  src_name = argv[1];
  raw_lines = calloc(MAXLINES, sizeof *raw_lines);
  FILE* f = fopen(argv[1], "r"); if (!f){ perror(argv[1]); return 1; }
  while (fgets(raw_lines[nraw], sizeof *raw_lines, f)){
    int n = strlen(raw_lines[nraw]);
    while (n && (raw_lines[nraw][n-1] == '\n' || raw_lines[nraw][n-1] == '\r')) raw_lines[nraw][--n] = 0;
    if (++nraw == MAXLINES) fail("too many lines", 0);
  }
  fclose(f);
  read_all();
  if (!nz) fail("no map", 0);
  for (int z = 0; z < nz; z++) for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) for (int d = 0; d < 6; d++) face[z][y][x][d] = solid[z][y][x];
  for (int i = 0; i < npaint; i++){
    struct PendingPaint* p = &paints[i];
    for (int z = p->lo[2]; z < p->hi[2]; z++) for (int y = p->lo[1]; y < p->hi[1]; y++) for (int x = p->lo[0]; x < p->hi[0]; x++)
      if (x >= 0 && y >= 0 && z >= 0 && x < nx && y < ny && z < nz && solid[z][y][x]) face[z][y][x][p->dir] = p->mat;
  }
  make_boxes(); make_openings(); make_surfaces(); make_links(); make_sky(); pack_atlas(); place_decals();
  direct = calloc(nlux, sizeof *direct); total = calloc(nlux, sizeof *total); next = calloc(nlux, sizeof *next);
  bake();

  out = calloc(1, 32 << 20);
  struct LevelHeader H; memset(&H, 0, sizeof H);
  nout = sizeof H;
  H.magic = LEVEL_MAGIC; H.version = LEVEL_VERSION; H.nx = nx; H.ny = ny; H.nz = nz;
  if (atlas_rows > ATLAS_ROWS_MAX){
    fprintf(stderr, "mklevel: %s: its walls take %d rows of the atlas, and there is room for %d; use fewer of them, or less density\n", argv[1], atlas_rows, ATLAS_ROWS_MAX);
    return 1;
  }
  H.nbox = nbox; H.nopen = nopen; H.nsurf = nsurf; H.nent = nent; H.ndecal = ndecal; H.nlink = nlink; H.atlas_rows = atlas_rows;
  H.plumb = plumb; H.lit = lit; H.sky = sky; H.style = style; H.sky_axis = sky_axis; H.sky_speed = sky_speed;
  memcpy(H.title, title, 31);
  memcpy(H.mat, mats, sizeof mats);
  unsigned short* cells = malloc(nx*ny*nz*2);
  unsigned short* at = malloc(nx*ny*nz*2);
  for (int z = 0; z < nz; z++) for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++){
    int i = (z*ny+y)*nx+x;
    cells[i] = boxof[z][y][x]+1;
    /* A solid cell has none; the game asks for one only by mistake. */
    at[i] = solid[z][y][x] ? 0 : nprobe++;
  }
  if (nprobe > 65535) fail("too many empty cells", 0);
  H.nprobe = nprobe;
  H.off_cells = put(cells, nx*ny*nz*2);
  H.off_probe_at = put(at, nx*ny*nz*2);
  H.off_boxes = put(boxes, nbox*sizeof boxes[0]);
  H.off_opens = put(opens, nopen*sizeof opens[0]);
  H.off_tiles = put(tiles, ntiles);
  unsigned char* lb = encode_light();
  H.off_light = put(lb, nlux*3);
  H.off_probes = put(find_probes(at), nprobe*18);
  int changed = 0;
  if (lit){
    set = 1;
    bake();
    unsigned char* second = encode_light();
    for (int i = 0; i < nsurf; i++){
      struct LevelSurface* s = &surfs[i];
      if (is_painted_sky(s)) continue;
      int n = (s->w*LUXELS_PER_M(s->dens)+1)*(s->h*LUXELS_PER_M(s->dens)+1)*3, most = 0;
      for (int k = 0; k < n; k++){ int v = abs(second[s->light+k] - lb[s->light+k]); if (v > most) most = v; }
      if (most < 4) continue;
      s->light2 = put(second + s->light, n) - H.off_light;
      changed++;
    }
    H.off_probes2 = put(find_probes(at), nprobe*18);
  }
  H.off_surfs = put(surfs, nsurf*sizeof surfs[0]);
  H.off_ents = put(ents, nent*sizeof ents[0]);
  H.off_decals = put(decals, ndecal*sizeof decals[0]);
  H.off_links = put(links, nlink*sizeof links[0]);
  H.bytes = nout;
  memcpy(out, &H, sizeof H);
  f = fopen(argv[2], "wb"); if (!f){ perror(argv[2]); return 1; }
  fwrite(out, 1, nout, f); fclose(f);
  int area = 0; for (int i = 0; i < ntiles; i++) area += tiles[i] != MAT_NONE;
  double mean = 0; for (int i = 0; i < nlux*3; i++) mean += lb[i];
  printf("%s: %dx%dx%d, %d boxes, %d openings, %d walls (%d m2, %d change), %d windows, atlas %d rows (%d KiB), %d luxels, mean light %.0f, %d things, %d decals, %d KiB\n",
    argv[2], nx, ny, nz, nbox, nopen, nsurf, area, changed, nlink, atlas_rows, atlas_rows*3/2, nlux, mean/(nlux*3), nent, ndecal, nout >> 10);
  for (int i = 1; i < nsig; i++) printf("  signal %d = %s\n", i, sig_names[i]);
  return 0;
}
