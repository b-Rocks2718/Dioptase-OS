/* mklevel: turns a chamber drawn in text, as tools/chambers.py writes it, into
 * the binary file the game loads. Runs on the development machine only.
 *
 *   mklevel NAME.txt data/NAME.lvl [-fast]
 *
 * It cuts the empty cells into convex boxes with openings between them, packs
 * the walls into a texture atlas, and bakes the light: direct light from every
 * lamp tile with soft shadows, then several bounces of coloured indirect light.
 *
 * Text format, one directive a line, # starts a comment outside the map:
 *   title TEXT
 *   exposure F                  scales all light before it is encoded
 *   ambient R G B               light that reaches everything
 *   lamp MAT R G B              light given off by a material
 *   layer A[-B]                 followed by one row of cells per line, north first
 *   paint X0 Y0 Z0 X1 Y1 Z1 FACE MAT   repaints wall faces (FACE: +x..-z, the
 *                               side of the solid cell that shows)
 *   glow X Y Z R G B            a small light with no lamp to show for it
 *   trace SIGNAL FACE X,Y,Z X,Y,Z ...  a dotted line painted on walls
 *   decal FACE PIC X Y Z [sig=NAME] [rot=N] [scale=N] [ink=HEX]
 *                               a picture; shows PIC + the value of its signal
 *   TYPE key=value ...          a game object, see entity_types below
 *
 * In the map, lower case letters and digits are empty cells that name a place:
 * at=k puts an object at the middle of the floor of all cells marked k, and the
 * extent of the mark becomes its default size. */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../level_format.h"

#define MAXD 48
#define MAXZ 24
#define MAXBOX 250
#define MAXOPEN 2000
#define MAXSURF 1200
#define MAXENT 200
#define MAXDECAL 1200
#define MAXSIG 64
#define BORDER 4                /* texels kept around each wall in the atlas */
#define MAX_BOX_SIDE 15         /* so a wall with its border fits an atlas row */

static int nx, ny, nz;
static unsigned char solid[MAXZ][MAXD][MAXD];     /* material, 0 where empty */
static unsigned char cls[MAXZ][MAXD][MAXD];       /* CELL_* of empty cells */
static unsigned char face[MAXZ][MAXD][MAXD][6];   /* material shown on each side */
static int boxof[MAXZ][MAXD][MAXD];               /* box index of empty cells, -1 solid */

static struct LevelBox boxes[MAXBOX];
static int nbox;
static struct LevelOpening opens[MAXOPEN];
static int nopen;
static struct LevelSurface surfs[MAXSURF];
static int nsurf;
static struct LevelEntity ents[MAXENT];
static int nent;
static struct LevelDecal decals[MAXDECAL];
static int ndecal;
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
static int nglow;
static int fast;

static char sig_names[MAXSIG][24];
static int nsig = 1;

/* Colour a material reflects, and the light it gives off. */
static float albedo[MAT_COUNT][3] = {
  {0,0,0}, {.80f,.81f,.80f}, {.16f,.17f,.19f}, {.36f,.38f,.40f}, {.9f,.9f,.9f},
  {.10f,.55f,.40f}, {.01f,.02f,.03f}, {.45f,.36f,.10f}, {.62f,.63f,.62f}, {.9f,.8f,.6f},
  {.22f,.23f,.25f}, {.25f,.24f,.24f}
};
static float emission[MAT_COUNT][3] = {
  {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0}, {9.0f,9.4f,9.8f},
  {.12f,1.3f,.9f}, {0,0,0}, {0,0,0}, {0,0,0}, {10.0f,6.0f,2.4f},
  {0,0,0}, {0,0,0}
};

static const int axis_of[6] = {0, 0, 1, 1, 2, 2};
static const int sign_of[6] = {1, -1, 1, -1, 1, -1};

/* Stop with a message that names the file and line at fault. */
static const char* src_name;
static int src_line;
static void fail(const char* what, const char* detail){
  fprintf(stderr, "mklevel: %s:%d: %s%s%s\n", src_name, src_line, what, detail ? ": " : "", detail ? detail : "");
  exit(1);
}

/* Material of a map character, or -1 if it is not a wall. */
static int mat_of_char(int ch){
  switch (ch){
    case '#': return MAT_CERAMIC;
    case '%': return MAT_BASALT;
    case '=': return MAT_STEEL;
    case 'L': return MAT_LAMP;
    case 'C': return MAT_CRYSTAL;
    case '_': return MAT_VOID;
    case 'X': return MAT_HAZARD;
    case '+': return MAT_FLOOR;
    case 'A': return MAT_AMBER;
    case ':': return MAT_GRATE;
    case 'P': return MAT_PIPES;
  }
  return -1;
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

/* Places named by map characters. */
static int mark_seen[128];
static int mark_lo[128][3], mark_hi[128][3];

static void note_mark(int ch, int x, int y, int z){
  int p[3] = {x, y, z};
  if (!mark_seen[ch]){
    mark_seen[ch] = 1;
    for (int a = 0; a < 3; a++){ mark_lo[ch][a] = p[a]; mark_hi[ch][a] = p[a]+1; }
    return;
  }
  for (int a = 0; a < 3; a++){
    if (p[a] < mark_lo[ch][a]) mark_lo[ch][a] = p[a];
    if (p[a]+1 > mark_hi[ch][a]) mark_hi[ch][a] = p[a]+1;
  }
}

/* One line of the entity vocabulary: directive name and ENT_ number. */
static const struct { const char* name; int type; } entity_types[] = {
  {"start", ENT_START}, {"exit", ENT_EXIT}, {"door", ENT_DOOR}, {"button", ENT_BUTTON},
  {"pedestal", ENT_PEDESTAL}, {"box", ENT_BOX}, {"flush", ENT_FLUSH}, {"emitter", ENT_EMITTER},
  {"receiver", ENT_RECEIVER}, {"bus", ENT_BUS}, {"lift", ENT_LIFT}, {"pad", ENT_PAD},
  {"trigger", ENT_TRIGGER}, {"cleft", ENT_CLEFT}, {"tool", ENT_TOOL}, {"prop", ENT_PROP},
  {"gate", ENT_GATE}, {0, 0}
};

static int q16(double v){ return (int)floor(v * 65536.0 + 0.5); }

static int cell_empty(int x, int y, int z){
  return x >= 0 && y >= 0 && z >= 0 && x < nx && y < ny && z < nz && solid[z][y][x] == 0;
}

struct PendingPaint { int lo[3], hi[3], dir, mat; };
struct PendingDecal { double p[3]; int dir, pic, sig, rot, scale, ink; };
static struct PendingPaint paints[256];
static int npaint;
static struct PendingDecal pdecals[MAXDECAL];
static int npdecal;

static char raw_lines[4096][256];
static int nraw;

/* First pass: read the map layers, so marks are known before objects use them. */
static void read_map(void){
  int z0 = -1, z1 = -1, row = 0;
  char rows[MAXD][MAXD+1];
  for (int i = 0; i <= nraw; i++){
    src_line = i+1;
    char* s = i < nraw ? raw_lines[i] : (char*)"";
    int is_row = 0;
    if (z0 >= 0 && i < nraw && s[0]){
      /* A map row starts with a wall or a gap; directives start with a word
       * followed by a space and only appear after a blank line. */
      is_row = 1;
    }
    if (is_row){
      int len = strlen(s);
      if (len > MAXD || row >= MAXD) fail("map too large", 0);
      if (nx == 0) nx = len;
      if (len != nx) fail("map row has a different width from the first", s);
      strcpy(rows[row++], s);
      continue;
    }
    if (z0 >= 0 && row > 0){
      if (ny == 0) ny = row;
      if (row != ny) fail("map layer has a different number of rows from the first", 0);
      for (int z = z0; z <= z1; z++){
        for (int r = 0; r < ny; r++){
          for (int x = 0; x < nx; x++){
            int ch = rows[r][x], y = ny-1-r;
            int m = mat_of_char(ch);
            cls[z][y][x] = CELL_AIR;
            if (m > 0) solid[z][y][x] = m;
            else {
              solid[z][y][x] = 0;
              if (ch == '*') cls[z][y][x] = CELL_GLASS;
              else if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) note_mark(ch, x, y, z);
              else if (ch != '.' && ch != ' '){ char t[2] = {(char)ch, 0}; fail("unknown map character", t); }
            }
          }
        }
        if (z+1 > nz) nz = z+1;
      }
      z0 = -1; row = 0;
    }
    if (!strncmp(s, "layer ", 6)){
      if (sscanf(s+6, "%d-%d", &z0, &z1) != 2){ z0 = atoi(s+6); z1 = z0; }
      if (z1 >= MAXZ) fail("layer too high", s);
      row = 0;
    }
  }
  if (!nz) fail("no map", 0);
}

/* A coordinate triple: "k" for a mark (floor centre) or "x,y,z". */
static void parse_place(const char* v, double* p, double* size){
  if (v[0] && !v[1]){
    int ch = (unsigned char)v[0];
    if (!mark_seen[ch]) fail("place not on the map", v);
    p[0] = (mark_lo[ch][0]+mark_hi[ch][0])/2.0;
    p[1] = (mark_lo[ch][1]+mark_hi[ch][1])/2.0;
    p[2] = mark_lo[ch][2];
    if (size) for (int a = 0; a < 3; a++) size[a] = mark_hi[ch][a]-mark_lo[ch][a];
    return;
  }
  if (sscanf(v, "%lf,%lf,%lf", p, p+1, p+2) != 3) fail("not a place", v);
}

/* Second pass: everything that is not the map. */
static void read_directives(void){
  int in_map = 0;
  for (int i = 0; i < nraw; i++){
    src_line = i+1;
    char* s = raw_lines[i];
    if (!strncmp(s, "layer ", 6)){ in_map = 1; continue; }
    if (!s[0]){ in_map = 0; continue; }
    if (in_map || s[0] == '#') continue;
    char buf[256]; strcpy(buf, s);
    char* hash = strstr(buf, " # "); if (hash) *hash = 0;
    char* tok[40]; int nt = 0;
    for (char* t = strtok(buf, " \t"); t && nt < 40; t = strtok(0, " \t")) tok[nt++] = t;
    if (!nt) continue;
    if (!strcmp(tok[0], "title")){
      char* p = s+5; while (*p == ' ') p++;
      snprintf(title, sizeof title, "%s", p);
    } else if (!strcmp(tok[0], "exposure")) exposure = atof(tok[1]);
    else if (!strcmp(tok[0], "ambient")) for (int a = 0; a < 3; a++) ambient[a] = atof(tok[1+a]);
    else if (!strcmp(tok[0], "lamp")){
      int m = mat_of_char(tok[1][0]); if (m < 0) fail("not a material", tok[1]);
      for (int a = 0; a < 3; a++) emission[m][a] = atof(tok[2+a]);
    } else if (!strcmp(tok[0], "glow")){
      if (nt != 7) fail("glow needs x y z r g b", 0);
      for (int a = 0; a < 3; a++){ glow_pos[nglow][a] = atof(tok[1+a]); glow_col[nglow][a] = atof(tok[4+a]); }
      nglow++;
    } else if (!strcmp(tok[0], "paint")){
      if (nt != 9) fail("paint needs x0 y0 z0 x1 y1 z1 face material", 0);
      struct PendingPaint* p = &paints[npaint++];
      for (int a = 0; a < 3; a++){ p->lo[a] = atoi(tok[1+a]); p->hi[a] = atoi(tok[4+a]); }
      p->dir = dir_of(tok[7]); p->mat = mat_of_char(tok[8][0]);
      if (p->mat < 0) fail("not a material", tok[8]);
    } else if (!strcmp(tok[0], "trace")){
      int sig = signal_of(tok[1]); int d = dir_of(tok[2]);
      double a[3], b[3]; parse_place(tok[3], a, 0);
      for (int k = 4; k < nt; k++){
        parse_place(tok[k], b, 0);
        double len = sqrt((b[0]-a[0])*(b[0]-a[0])+(b[1]-a[1])*(b[1]-a[1])+(b[2]-a[2])*(b[2]-a[2]));
        int n = (int)(len*4 + 0.5); if (n < 1) n = 1;
        for (int j = 0; j < n; j++){
          struct PendingDecal* q = &pdecals[npdecal++];
          for (int e = 0; e < 3; e++) q->p[e] = a[e] + (b[e]-a[e])*(j+0.5)/n;
          q->dir = d; q->pic = 0; q->sig = sig; q->rot = 0; q->scale = 1; q->ink = 0;
        }
        memcpy(a, b, sizeof a);
      }
    } else if (!strcmp(tok[0], "decal")){
      if (nt < 6) fail("decal needs face pic x y z", 0);
      struct PendingDecal* q = &pdecals[npdecal++];
      q->dir = dir_of(tok[1]); q->pic = atoi(tok[2]);
      for (int e = 0; e < 3; e++) q->p[e] = atof(tok[3+e]);
      q->sig = 0; q->rot = 0; q->scale = 1; q->ink = 0;
      for (int k = 6; k < nt; k++){
        if (!strncmp(tok[k], "sig=", 4)) q->sig = signal_of(tok[k]+4);
        else if (!strncmp(tok[k], "rot=", 4)) q->rot = atoi(tok[k]+4);
        else if (!strncmp(tok[k], "scale=", 6)) q->scale = atoi(tok[k]+6);
        else if (!strncmp(tok[k], "ink=", 4)) q->ink = strtol(tok[k]+4, 0, 16);
        else fail("unknown decal option", tok[k]);
      }
    } else {
      int type = 0;
      for (int k = 0; entity_types[k].name; k++) if (!strcmp(entity_types[k].name, tok[0])) type = entity_types[k].type;
      if (!type) fail("unknown directive", tok[0]);
      struct LevelEntity* e = &ents[nent++];
      memset(e, 0, sizeof *e);
      e->type = type;
      double p[3] = {0,0,0}, size[3] = {0,0,0};
      int nin = 0;
      for (int k = 1; k < nt; k++){
        char* eq = strchr(tok[k], '='); if (!eq) fail("expected key=value", tok[k]);
        *eq = 0; char* v = eq+1;
        if (!strcmp(tok[k], "at")) parse_place(v, p, size);
        else if (!strcmp(tok[k], "size")){ if (sscanf(v, "%lf,%lf,%lf", size, size+1, size+2) != 3) fail("size needs x,y,z", v); }
        else if (!strcmp(tok[k], "dz")) p[2] += atof(v);
        else if (!strcmp(tok[k], "dx")) p[0] += atof(v);
        else if (!strcmp(tok[k], "dy")) p[1] += atof(v);
        else if (!strcmp(tok[k], "id")) e->id = signal_of(v);
        else if (!strcmp(tok[k], "in")){
          for (char* t = strtok(v, ","); t; t = strtok(0, ",")){
            if (nin == 4) fail("more than four inputs", 0);
            e->in[nin++] = t[0] == '!' ? -signal_of(t+1) : signal_of(t);
          }
        } else if (!strcmp(tok[k], "dir")) e->dir = dir_of(v);
        else if (!strcmp(tok[k], "ev")) e->event = atoi(v);
        else if (tok[k][0] == 'p' && tok[k][1] >= '0' && tok[k][1] <= '5' && !tok[k][2]){
          e->p[tok[k][1]-'0'] = strchr(v, '.') ? q16(atof(v)) : (int)strtol(v, 0, 0);
        } else if (!strcmp(tok[k], "to")){
          double q[3]; parse_place(v, q, 0);
          for (int a = 0; a < 3; a++) e->p[a] = q16(q[a]);
        } else fail("unknown key", tok[k]);
      }
      for (int a = 0; a < 3; a++){ e->pos[a] = q16(p[a]); e->size[a] = q16(size[a]); }
    }
  }
}

/* Largest box of still-unassigned cells of one class, by volume. */
static int largest_box(int* lo, int* hi){
  int best = 0;
  static int height[MAXD][MAXD];
  for (int c = 0; c <= CELL_GLASS; c++)
  for (int z0 = 0; z0 < nz; z0++)
  for (int z1 = z0+1; z1 <= nz && z1-z0 <= MAX_BOX_SIDE; z1++){
    int any = 0;
    for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++){
      int ok = 1;
      for (int z = z0; z < z1 && ok; z++) ok = !solid[z][y][x] && cls[z][y][x] == c && boxof[z][y][x] == -1;
      height[y][x] = ok ? (y ? height[y-1][x] : 0) + 1 : 0;
      any |= ok;
    }
    if (!any) break;
    for (int y = 0; y < ny; y++) for (int x0 = 0; x0 < nx; x0++){
      int h = MAX_BOX_SIDE;
      for (int x1 = x0; x1 < nx && x1-x0 < MAX_BOX_SIDE; x1++){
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

/* Material showing at a wall tile: the face of the solid cell beyond it. */
static int wall_mat(int x, int y, int z, int d){
  int p[3] = {x, y, z};
  p[axis_of[d]] += sign_of[d];
  if (p[0] < 0 || p[1] < 0 || p[2] < 0 || p[0] >= nx || p[1] >= ny || p[2] >= nz) return MAT_BASALT;
  if (!solid[p[2]][p[1]][p[0]]) return MAT_NONE;
  return face[p[2]][p[1]][p[0]][d^1];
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
    s->tiles = ntiles; s->light = nlux*3;
    nlux += (s->w*LUXELS_PER_M+1)*(s->h*LUXELS_PER_M+1);
    for (p[c] = cl; p[c] <= ch; p[c]++) for (p[b] = bl; p[b] <= bh; p[b]++) tiles[ntiles++] = wall_mat(p[0], p[1], p[2], d);
    B->surf[d] = nsurf++;
  }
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
    r[n++] = (struct Rect){surfs[i].w*TEXELS_PER_M+2*BORDER, surfs[i].h*TEXELS_PER_M+2*BORDER, i, 0};
    surfs[i].tcol = surfs[i].trow = -1;
    if (axis_of[surfs[i].dir] == 2) r[n++] = (struct Rect){surfs[i].h*TEXELS_PER_M+2*BORDER, surfs[i].w*TEXELS_PER_M+2*BORDER, i, 1};
  }
  qsort(r, n, sizeof r[0], by_height);
  static struct { int row, h, used; } shelf[MAXSURF*2]; int ns = 0;
  for (int i = 0; i < n; i++){
    int k, best = -1;
    for (k = 0; k < ns; k++){
      if (shelf[k].h < r[i].h || shelf[k].used + r[i].w > ATLAS_COLS) continue;
      if (best < 0 || shelf[k].h < shelf[best].h) best = k;
    }
    if (best < 0){
      best = ns++;
      shelf[best].row = atlas_rows; shelf[best].h = r[i].h; shelf[best].used = 2*BORDER;
      atlas_rows += r[i].h;
    }
    int col = shelf[best].used, row = shelf[best].row;
    shelf[best].used += r[i].w;
    if (r[i].turned){ surfs[r[i].surf].tcol = col; surfs[r[i].surf].trow = row; }
    else { surfs[r[i].surf].col = col; surfs[r[i].surf].row = row; }
  }
}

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

struct Lamp { float q[3]; float n[3]; float e[3]; };
static struct Lamp* lamps;
static int nlamps;
#define LAMP_SPLIT 4            /* sample points along each side of a lamp tile */

static void find_lamps(void){
  lamps = malloc(sizeof(struct Lamp) * 40000);
  for (int z = 0; z < nz; z++) for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++){
    if (solid[z][y][x]) continue;
    for (int d = 0; d < 6; d++){
      int m = wall_mat(x, y, z, d);
      if (m == MAT_NONE || emission[m][0]+emission[m][1]+emission[m][2] <= 0) continue;
      int a = axis_of[d], b = a == 0 ? 1 : 0, c = a == 2 ? 1 : 2;
      int split = m == MAT_CRYSTAL ? 2 : LAMP_SPLIT;
      for (int i = 0; i < split; i++) for (int j = 0; j < split; j++){
        struct Lamp* L = &lamps[nlamps++];
        float p[3] = {(float)x, (float)y, (float)z};
        p[a] += sign_of[d] > 0 ? 1.0f : 0.0f;
        p[b] += (i+0.5f)/split; p[c] += (j+0.5f)/split;
        memcpy(L->q, p, sizeof p);
        L->n[0] = L->n[1] = L->n[2] = 0; L->n[a] = -sign_of[d];
        for (int e = 0; e < 3; e++) L->e[e] = emission[m][e]/(split*split);
        if (nlamps == 40000) fail("too many lamp tiles", 0);
      }
    }
  }
}

/* Light arriving at p with normal n straight from the lamps and glows. */
static void light_direct(const float* p, const float* n, float* out){
  out[0] = out[1] = out[2] = 0;
  for (int i = 0; i < nlamps; i++){
    const struct Lamp* L = &lamps[i];
    float v[3] = {L->q[0]-p[0], L->q[1]-p[1], L->q[2]-p[2]};
    float cp = v[0]*n[0]+v[1]*n[1]+v[2]*n[2];
    if (cp <= 0) continue;
    float cq = -(v[0]*L->n[0]+v[1]*L->n[1]+v[2]*L->n[2]);
    if (cq <= 0) continue;
    float d2 = v[0]*v[0]+v[1]*v[1]+v[2]*v[2];
    float f = cp*cq/(d2*(3.14159f*d2 + 1.0f/16));
    if (f*(L->e[0]+L->e[1]+L->e[2]) < 1e-6f) continue;
    float o[3] = {p[0]+n[0]*0.004f, p[1]+n[1]*0.004f, p[2]+n[2]*0.004f};
    if (cast(o, v, 0.998f, 0)) continue;
    for (int e = 0; e < 3; e++) out[e] += L->e[e]*f;
  }
  for (int i = 0; i < nglow; i++){
    /* A glow is a ball of 0.3 m radius, sampled at its middle and six points. */
    static const float off[7][3] = {{0,0,0},{.3f,0,0},{-.3f,0,0},{0,.3f,0},{0,-.3f,0},{0,0,.3f},{0,0,-.3f}};
    for (int k = 0; k < 7; k++){
      float v[3]; for (int e = 0; e < 3; e++) v[e] = glow_pos[i][e]+off[k][e]-p[e];
      float cp = v[0]*n[0]+v[1]*n[1]+v[2]*n[2];
      if (cp <= 0) continue;
      float d2 = v[0]*v[0]+v[1]*v[1]+v[2]*v[2];
      float o[3] = {p[0]+n[0]*0.004f, p[1]+n[1]*0.004f, p[2]+n[2]*0.004f};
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
  float x = pb*LUXELS_PER_M, y = pc*LUXELS_PER_M;
  int W = s->w*LUXELS_PER_M, H = s->h*LUXELS_PER_M;
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x > W-0.001f) x = W-0.001f;
  if (y > H-0.001f) y = H-0.001f;
  int xi = (int)x, yi = (int)y; float fx = x-xi, fy = y-yi;
  float (*L)[3] = total + s->light/3 + yi*(W+1) + xi;
  for (int e = 0; e < 3; e++){
    float v = (L[0][e]*(1-fx)+L[1][e]*fx)*(1-fy) + (L[W+1][e]*(1-fx)+L[W+2][e]*fx)*fy;
    out[e] = v*albedo[m][e];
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
  p[s->b] = s->b0 + (float)i/LUXELS_PER_M; p[s->c] = s->c0 + (float)j/LUXELS_PER_M;
  int ax[2] = {s->b, s->c};
  for (int k = 0; k < 2; k++){
    if (p[ax[k]] < B->lo[ax[k]]+0.03f) p[ax[k]] = B->lo[ax[k]]+0.03f;
    if (p[ax[k]] > B->hi[ax[k]]-0.03f) p[ax[k]] = B->hi[ax[k]]-0.03f;
  }
  /* Just inside the box, so the ray starts in an empty cell. */
  p[a] -= sign_of[s->dir]*0.001f;
}

static void bake(void){
  direct = calloc(nlux, sizeof *direct); total = calloc(nlux, sizeof *total); next = calloc(nlux, sizeof *next);
  find_lamps();
  #pragma omp parallel for schedule(dynamic)
  for (int i = 0; i < nsurf; i++){
    const struct LevelSurface* s = &surfs[i];
    float n[3] = {0,0,0}; n[axis_of[s->dir]] = -sign_of[s->dir];
    for (int y = 0; y <= s->h*LUXELS_PER_M; y++) for (int x = 0; x <= s->w*LUXELS_PER_M; x++){
      float p[3]; luxel_point(s, x, y, p);
      float (*L)[3] = &direct[s->light/3 + y*(s->w*LUXELS_PER_M+1) + x];
      light_direct(p, n, *L);
      for (int e = 0; e < 3; e++) (*L)[e] += ambient[e];
    }
  }
  memcpy(total, direct, nlux*sizeof *total);
  int bounces = fast ? 2 : 5;
  make_hemisphere(fast ? 10 : 24);
  for (int k = 0; k < bounces; k++){
    if (k == bounces-1 && !fast) make_hemisphere(36);
    #pragma omp parallel for schedule(dynamic)
    for (int i = 0; i < nsurf; i++){
      const struct LevelSurface* s = &surfs[i];
      for (int y = 0; y <= s->h*LUXELS_PER_M; y++) for (int x = 0; x <= s->w*LUXELS_PER_M; x++){
        float p[3], g[3]; luxel_point(s, x, y, p);
        gather(p, s->dir^1, g);
        int at = s->light/3 + y*(s->w*LUXELS_PER_M+1) + x;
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

static unsigned char* out; static int nout;
static int put(const void* p, int n){
  int at = nout; memcpy(out+nout, p, n); nout += n; while (nout & 3) out[nout++] = 0; return at;
}

int main(int argc, char** argv){
  if (argc < 3){ fprintf(stderr, "usage: mklevel in.txt out.lvl [-fast]\n"); return 2; }
  fast = argc > 3 && !strcmp(argv[3], "-fast");
  src_name = argv[1];
  FILE* f = fopen(argv[1], "r"); if (!f){ perror(argv[1]); return 1; }
  while (nraw < 4096 && fgets(raw_lines[nraw], 256, f)){
    int n = strlen(raw_lines[nraw]);
    while (n && (raw_lines[nraw][n-1] == '\n' || raw_lines[nraw][n-1] == '\r')) raw_lines[nraw][--n] = 0;
    nraw++;
  }
  fclose(f);
  read_map();
  for (int z = 0; z < nz; z++) for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) for (int d = 0; d < 6; d++) face[z][y][x][d] = solid[z][y][x];
  read_directives();
  for (int i = 0; i < npaint; i++){
    struct PendingPaint* p = &paints[i];
    for (int z = p->lo[2]; z < p->hi[2]; z++) for (int y = p->lo[1]; y < p->hi[1]; y++) for (int x = p->lo[0]; x < p->hi[0]; x++)
      if (x >= 0 && y >= 0 && z >= 0 && x < nx && y < ny && z < nz && solid[z][y][x]) face[z][y][x][p->dir] = p->mat;
  }
  make_boxes(); make_openings(); make_surfaces(); pack_atlas();
  for (int i = 0; i < npdecal; i++){
    struct PendingDecal* q = &pdecals[i];
    int a = axis_of[q->dir]; float o[3] = {q->p[0], q->p[1], q->p[2]}, d[3] = {0,0,0};
    /* Step back from the wall, then look at it. */
    o[a] -= sign_of[q->dir]*0.3f; d[a] = sign_of[q->dir];
    struct Hit h;
    int c[3] = {(int)floorf(o[0]), (int)floorf(o[1]), (int)floorf(o[2])};
    if (!cell_empty(c[0], c[1], c[2]) || !cast(o, d, 1.5f, &h)){
      fprintf(stderr, "mklevel: %s: decal %d at %.2f,%.2f,%.2f touches no wall\n", src_name, i, q->p[0], q->p[1], q->p[2]); continue;
    }
    int si = boxes[boxof[h.cell[2]][h.cell[1]][h.cell[0]]].surf[h.dir];
    struct LevelSurface* s = &surfs[si];
    if (ndecal == MAXDECAL) fail("too many decals", 0);
    struct LevelDecal* D = &decals[ndecal++];
    memset(D, 0, sizeof *D);
    D->surf = si; D->pic = q->pic; D->signal = q->sig; D->rot = q->rot; D->scale = q->scale; D->ink = q->ink;
    D->b = (int)floor((q->p[s->b]-s->b0)*TEXELS_PER_M+0.5); D->c = (int)floor((q->p[s->c]-s->c0)*TEXELS_PER_M+0.5);
    D->flip = q->dir == 0 || q->dir == 3;
  }
  bake();
  out = calloc(1, 16 << 20);
  struct LevelHeader H; memset(&H, 0, sizeof H);
  nout = sizeof H;
  H.magic = LEVEL_MAGIC; H.version = LEVEL_VERSION; H.nx = nx; H.ny = ny; H.nz = nz;
  H.nbox = nbox; H.nopen = nopen; H.nsurf = nsurf; H.nent = nent; H.ndecal = ndecal; H.atlas_rows = atlas_rows;
  memcpy(H.title, title, 31);
  unsigned char* cells = malloc(nx*ny*nz);
  for (int z = 0; z < nz; z++) for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) cells[(z*ny+y)*nx+x] = boxof[z][y][x]+1;
  H.off_cells = put(cells, nx*ny*nz);
  H.off_boxes = put(boxes, nbox*sizeof boxes[0]);
  H.off_opens = put(opens, nopen*sizeof opens[0]);
  H.off_surfs = put(surfs, nsurf*sizeof surfs[0]);
  H.off_tiles = put(tiles, ntiles);
  unsigned char* lb = malloc(nlux*3);
  for (int i = 0; i < nlux; i++) for (int e = 0; e < 3; e++) lb[i*3+e] = encode(total[i][e]);
  H.off_light = put(lb, nlux*3);
  /* Ambient cubes for whatever moves, one per cell; solid cells copy nothing
   * and stay black, the game never asks for them. */
  unsigned char* pr = calloc(nx*ny*nz, 18);
  make_hemisphere(fast ? 6 : 14);
  #pragma omp parallel for schedule(dynamic)
  for (int z = 0; z < nz; z++) for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++){
    if (solid[z][y][x]) continue;
    for (int d = 0; d < 6; d++){
      float p[3] = {x+0.5f, y+0.5f, z+0.5f}, n[3] = {0,0,0}, a[3], g[3]; n[axis_of[d]] = sign_of[d];
      light_direct(p, n, a); gather(p, d, g);
      for (int e = 0; e < 3; e++) pr[((z*ny+y)*nx+x)*18+d*3+e] = encode(a[e]+g[e]+ambient[e]);
    }
  }
  H.off_probes = put(pr, nx*ny*nz*18);
  H.off_ents = put(ents, nent*sizeof ents[0]);
  H.off_decals = put(decals, ndecal*sizeof decals[0]);
  H.bytes = nout;
  memcpy(out, &H, sizeof H);
  f = fopen(argv[2], "wb"); if (!f){ perror(argv[2]); return 1; }
  fwrite(out, 1, nout, f); fclose(f);
  int area = 0; for (int i = 0; i < ntiles; i++) area += tiles[i] != MAT_NONE;
  double mean = 0; for (int i = 0; i < nlux*3; i++) mean += lb[i];
  printf("%s: %dx%dx%d, %d boxes, %d openings, %d walls (%d m2), atlas %d rows (%d KiB), %d luxels, mean light %.0f, %d objects, %d decals, %d bytes\n",
    argv[2], nx, ny, nz, nbox, nopen, nsurf, area, atlas_rows, atlas_rows*3/2, nlux, mean/(nlux*3), nent, ndecal, nout);
  for (int i = 1; i < nsig; i++) printf("  signal %d = %s\n", i, sig_names[i]);
  return 0;
}
