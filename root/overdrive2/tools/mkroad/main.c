/* Host-side road compiler. Read into growable arrays, resolve names after all
 * definitions, then assemble the mapped tables in road_format.h order.
 * All geometry is in metres until the last rounding to the game's lattice. */
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../../draw.h"
#include "../../texture.h"
#include "../../things.h"

_Static_assert(sizeof(struct RoadHeader)==164 && sizeof(struct Edge)==96 &&
               sizeof(struct Sample)==40 && sizeof(struct Chunk)==48 &&
               sizeof(struct Corner)==12 && sizeof(struct Face)==24 &&
               sizeof(struct Group)==8 && sizeof(struct Lamp)==12 &&
               sizeof(struct Block)==20 && sizeof(struct Thing)==52,
               "host layout differs from road_format.h");
#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error mkroad requires a little-endian development host
#endif
#define THING_TURN 4096 /* Thing.yaw uses a sixteenth of the game angle resolution. */
#define U UNITS_PER_M
#define UV 32 /* 11.5 texels */
#define PI 3.14159265358979323846
#define HIDEABLE (sizeof(((struct Scene*)0)->hidden)*CHAR_BIT)
#define ARRAY(T, name) static struct { T *v; int n, cap; } name
#define PUSH(a, ...) do { if ((a).n==(a).cap) { \
    (a).v=grow((a).v,&(a).cap,sizeof(*(a).v)); } \
    (a).v[(a).n++]=(__VA_ARGS__); } while(0)

static const char *source;
static int line, fast;
static struct RoadHeader head={.magic=ROAD_MAGIC,.version=ROAD_VERSION};
ARRAY(struct Edge, edges);
ARRAY(struct Sample, samples);
ARRAY(struct Chunk, chunks);
ARRAY(struct Corner, corners);
ARRAY(struct Face, faces);
ARRAY(struct Group, groups);
ARRAY(short, see);
ARRAY(struct Lamp, lamps);
ARRAY(struct Block, blocks);
ARRAY(struct Thing, things);
ARRAY(char, names);
ARRAY(int, tex);

/* Preserve the original record number through deferred validation. */
#define fail(...) do { fprintf(stderr,"%s:%d: ",source,line); \
  fprintf(stderr,__VA_ARGS__); fputc('\n',stderr); exit(1); } while(0)

/* Bound allocations well below the signed file-offset limit. */
static void *grow(void *p,int *cap,size_t size){
  if (*cap>INT_MAX/2) fail("cannot double a table of %d entries",*cap);
  int n=*cap ? *cap*2 : 64;
  if ((size_t)n>INT_MAX/size) fail("table of %d entries exceeds the file limit",n);
  *cap=n;
  p=realloc(p,n*size);
  if (!p) fail("cannot reserve %zu bytes for table",n*size);
  return p;
}

/* World positions and directions share the same three-axis arithmetic. */
typedef struct { double x,y,z; } V;
/* Translate a point by an offset. */
static inline V add(V a,V b){return (V){a.x+b.x,a.y+b.y,a.z+b.z};}
/* Displacement from b to a. */
static inline V sub(V a,V b){return (V){a.x-b.x,a.y-b.y,a.z-b.z};}
/* Scale without changing the original vector. */
static inline V mul(V a,double k){return (V){a.x*k,a.y*k,a.z*k};}
/* Signed projection onto a unit axis, or an unnormalised inner product. */
static inline double dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
/* In the road basis ahead cross up points to the right. */
static inline V cross(V a,V b){return (V){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
/* Euclidean distance from the origin. */
static inline double len(V v){return sqrt(dot(v,v));}
/* Leave a zero displacement at zero. */
static inline V unit(V v){double d=len(v); return d ? mul(v,1/d) : v;}
/* Convert a stored sample back to metres. */
static V place(const struct Sample *s){return mul((V){s->x,s->y,s->z},1./U);}
/* Recover the sample axis without 2.14 rounding in its length. */
static V axis(const short *v){return unit((V){v[0],v[1],v[2]});}
/* Enclose both points from below. */
static inline V lower(V a,V b){return (V){fmin(a.x,b.x),fmin(a.y,b.y),fmin(a.z,b.z)};}
/* Enclose both points from above. */
static inline V upper(V a,V b){return (V){fmax(a.x,b.x),fmax(a.y,b.y),fmax(a.z,b.z)};}
/* Pick a coordinate for spatial sorting. */
static inline double coord(V v,int k){return k==0?v.x:k==1?v.y:v.z;}
/* Fail before narrowing instead of wrapping coordinates or UVs. */
static int quant(double x,double scale,int lo,int hi,const char *field){
  double q=round(x*scale);
  if (!(q>=lo && q<=hi)) fail("%s %g outside [%g,%g]",field,x,lo/scale,hi/scale);
  return (int)q;
}

/* A light can illuminate even if it has no visible lamp record. */
typedef struct { V p,rgb; double reach,power; int style,size,flags; } Light;
/* Geometry and visible lamps travel together through spatial subdivision. */
typedef struct {
  V p[4],normal,mid;
  double u[4],v[4];
  int line,n,texture,flags,layer,light,far;
} Prim;
/* A raw chunk owns one contiguous run of primitives, possibly a named group. */
typedef struct { int first,count,style,owner,line; char *tag; } Piece;
ARRAY(Prim, prim);
ARRAY(Piece, pieces);
ARRAY(Light, lights);
static V sun[2];

/* Only the Sample.left and Sample.right fields depend on this scale. */
static int width_scale(const struct Edge *e){return e->flags&EDGE_WIDE ? WIDE_PER_M : U;}

#include "input.h"
#include "samples.h"
#define TARGET_REACH 60
#include "tessellate.h"
#include "chunks.h"
#include "trace.h"
#include "lighting.h"
#include "clearance.h"
#include "seeing.h"
#include "land.h"
#include "simplify.h"
#include "prune.h"
#include "report.h"
#include "audit.h"

/* Append an aligned section. Empty arrays still get a valid offset. */
static void section(FILE *f,const void *v,int n,size_t size,int *offset,int *count){
  if ((size_t)n*size+3>(size_t)(INT_MAX-head.bytes)) fail("region exceeds signed file offsets");
  *offset=head.bytes;
  *count=n;
  if (n && fwrite(v,size,n,f)!=(size_t)n) fail("writing table: %s",strerror(errno));
  head.bytes+=n*size;
  while(head.bytes%4){ fputc(0,f); head.bytes++; }
}

/* Publish only after the tables and final byte count are on disk. */
static void save(const char *path){
  char *tmp=malloc(strlen(path)+5);
  if (!tmp) fail("cannot allocate output path");
  sprintf(tmp,"%s.new",path);
  FILE *f=fopen(tmp,"wb");
  if (!f) fail("opening %s: %s",tmp,strerror(errno));
  head.bytes=sizeof head;
  if (fseek(f,head.bytes,SEEK_SET)) fail("reserving header in %s: %s",tmp,strerror(errno));
#define WRITE(a,b) section(f,a.v,a.n,sizeof *a.v,&head.at_##a,&head.n##b)
  WRITE(edges,edge); WRITE(samples,sample); WRITE(chunks,chunk); WRITE(corners,corner);
  WRITE(faces,face); WRITE(groups,group); WRITE(see,see); WRITE(lamps,lamp);
  WRITE(blocks,block); WRITE(things,thing); WRITE(names,name); WRITE(tex,tex);
#undef WRITE
  if (terrain_map.n){
    int count;
    section(f,terrain_map.v,terrain_map.n,1,&head.at_map,&count);
  }
  if (ferror(f)||fseek(f,0,SEEK_SET)||fwrite(&head,sizeof head,1,f)!=1||fclose(f)||rename(tmp,path))
    fail("finishing %s: %s",path,strerror(errno));
  free(tmp);
}

/* The Python front end and standalone raw fixtures use the same entry point. */
int main(int argc,char **argv){
  int simplify_far=1,prune_far=1;
  if (argc<3){
    fprintf(stderr,"usage: mkroad INPUT.raw OUTPUT.road|-audit [-fast] [-no-simplify] [-no-prune] [-coarse]\n");
    return 1;
  }
  for (int i=3;i<argc;i++){
    if (!strcmp(argv[i],"-fast")) fast=1;
    else if (!strcmp(argv[i],"-no-simplify")) simplify_far=0;
    else if (!strcmp(argv[i],"-coarse")) lit_step=9;
    else if (!strcmp(argv[i],"-no-prune")) prune_far=0;
    else { fprintf(stderr,"mkroad: expected -fast, -no-simplify, -no-prune or -coarse, got '%s'\n",argv[i]); return 1; }
  }
  source=argv[1];
  double start=seconds();
  read_raw();
  if (!strcmp(argv[2],"-audit")){ pictures(1); audit(); return 0; }
  roads();
  pictures(0);
  tessellate();
  make_chunks();
  clearance();
  double geometry=seconds();
  bake();
  double lit=seconds();
  if (!fast) close_land();
  double sealed=seconds();
  visibility();
  double seen=seconds();
  if (simplify_far) simplify();
  double refined_at=seconds();
  if (!fast && prune_far) prune();
  double pruned_at=seconds();
  report_groups();
  save(argv[2]);
  printf("%s: %d edges, %d samples, %d chunks, %d corners, %d faces, %d lamps, %d bytes\n",
         argv[2],edges.n,samples.n,chunks.n,corners.n,faces.n,lamps.n,head.bytes);
  printf("geometry %.3fs, lighting %.3fs, land %.3fs, visibility %.3fs, poor meshes %.3fs, pruning %.3fs, total %.3fs\n",
         geometry-start,lit-geometry,sealed-lit,seen-sealed,refined_at-seen,pruned_at-refined_at,seconds()-start);
  return 0;
}
