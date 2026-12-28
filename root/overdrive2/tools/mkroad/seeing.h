/* Draw six faces of a small depth cube from twelve eyes per group. Keep
 * separate unions for the two halves, so that borrowing the nearest half
 * across each boundary cannot propagate indefinitely along the road. */
#define SIDE 64
/* These limits apply to ordinary scenery in all directions together.
 * A Thing gets its own slot. The shared renderer has a private fallback. */
#define NEAR_LIMIT 140
#define POOR_LIMIT 240
#define CUTOUT_METRES 350 /* retain thin silhouettes even after an early switch to poor meshes */
#define DEFAULT_RICH 180 /* a metre is about one pixel at this distance */
#define PROTECTED_METRES 250 /* Builders check this radius for missing scenery. */
#define QUICK_RANGE 700
#define MIN_PIXELS 12
/* From midpoint to endpoint, plus clearance for the camera. */
#define CLOSE_RANGE (GROUP_SAMPLES*SAMPLE_M/2+5)

/* Tangent-plane raster with reciprocal depth and the winning chunk number. */
typedef struct { float depth[SIDE*SIDE]; int owner[SIDE*SIDE]; } View;
/* Metadata shared between classification and the report. */
typedef struct { int edge,begin,end,dropped[2],close_drops; V center; } Stretch;
ARRAY(Stretch, stretches);
/* World extents used many times per viewpoint. */
typedef struct { V center; double radius; int cutouts,film_levels; } Bound;
static Bound *bounds;
/* One byte per chunk per stretch. Bits 0 and 1 hold the half unions. */
static unsigned char *visible;

/* Transform to a face of the cube. The sign of the transverse axes does
 * not matter because all winding tests happen in world coordinates. */
static inline V turn(V d,int side){
  int k=side/2;
  return (V){coord(d,(k+1)%3),coord(d,(k+2)%3),coord(d,k)*(side%2?-1:1)};
}

/* Clip against a plane in front of the eye before division. Screen clipping
 * is deferred to the scan bounds. A clipped triangle has at most four points.
 * In test mode report the first visible pixel without writing depth. */
static inline int raster_grid(float *depths,int *owners_at,int width,int height,int id,V a,V b,V c,int test){
  const double plane=.05;
  V input[3]={a,b,c},p[4];
  int n=0;
  double low=height,high=0;
  for (int k=0;k<3;k++){
    V x=input[k],y=input[(k+1)%3];
    if (x.z>=plane) p[n++]=x;
    if ((x.z>=plane)!=(y.z>=plane))
      p[n++]=add(x,mul(sub(y,x),(plane-x.z)/(y.z-x.z)));
  }
  if (n<3) return 0;
  for (int i=0;i<n;i++){
    double inv=1/p[i].z;
    p[i]=(V){(1+p[i].x*inv)*(width/2)-.5,(1+p[i].y*inv)*(height/2)-.5,inv};
    if (p[i].y<low) low=p[i].y;
    if (p[i].y>high) high=p[i].y;
  }
  for (int y=low>0?(int)ceil(low):0;y<high && y<height;y++){
    V ends[2];
    int count=0;
    for (int i=0;i<n;i++){
      V x=p[i],z=p[(i+1)%n];
      if ((x.y<=y)==(z.y<=y)) continue;
      ends[count++]=add(x,mul(sub(z,x),(y-x.y)/(z.y-x.y)));
      if (count==2) break;
    }
    if (count<2) continue;
    int left=ends[0].x>ends[1].x;
    V l=ends[left],r=ends[1-left];
    if (r.x<=l.x || r.x<0 || l.x>=width) continue;
    int x=l.x>0?(int)ceil(l.x):0;
    double step=(r.z-l.z)/(r.x-l.x),depth=l.z+(x-l.x)*step;
    for (;x<=r.x && x<width;x++,depth+=step){
      int at=y*width+x;
      if (depth>depths[at]){
        if (test) return 1;
        depths[at]=depth;
        owners_at[at]=id;
      }
    }
  }
  return 0;
}

/* Cube probes cover a square ninety-degree sector. */
static int raster(View *view,int id,V a,V b,V c,int test){
  return raster_grid(view->depth,view->owner,SIDE,SIDE,id,a,b,c,test);
}

/* Adjacent stretches share a boundary sample. Include both ends when
 * measuring to the sphere, so a turn at the end of the group cannot
 * hide a nearby wall. On a wide or curled road the sample represents
 * the whole driveable cross-section, as it does for the midpoint. */
static double sample_distance(Stretch *t,Bound b){
  struct Edge *e=edges.v+t->edge;
  double best=INFINITY;
  for (int j=t->begin;j<=t->end;j++){
    struct Sample *s=samples.v+e->first+j;
    V eye=(e->flags&EDGE_WIDE) || s->curl ? across_point(e,s,b.center) : place(s);
    V delta=sub(b.center,eye);
    best=fmin(best,dot(delta,delta));
  }
  return sqrt(best)-b.radius;
}

/* A builder may choose an earlier transition on a dense stretch of coast. */
static int rich_range(void){
  return rich_metres ? rich_metres : DEFAULT_RICH;
}

/* The elevation range of the vertices gives a tighter measure of screen
 * height than a sphere, particularly for sloping terrain. Keep detail under
 * the whole stretch even when a perfectly flat road has no vertical extent.
 * During the cube probes use the actual eye. For the final list d is
 * measured at the midpoint, itself one of the samples. Only scan for
 * a nearer one if the midpoint alone would exclude the detailed mesh. */
static int distant(int i,double d,V eye,Stretch *t){
  if (d<=CLOSE_RANGE) return 0;
  if (d>rich_range() && (!t || sample_distance(t,bounds[i])>rich_range())) return 1;
  struct Chunk *c=chunks.v+i;
  double lo=1,hi=-1;
  for (int j=0;j<c->corners;j++){
    V v=sub(corner_place(c,j),eye);
    double slope=v.z/len(v);
    if (slope<lo) lo=slope;
    if (slope>hi) hi=slope;
    if (FOCAL*(hi-lo)>=MIN_PIXELS) return 0;
  }
  return 1;
}

/* A subpixel glow cannot win a triangle sample. Test its centre against
 * the completed depth cube, without letting glows occlude anything. */
static void glows(const View *view,V eye,int side,unsigned char *out,int bit){
  for (int i=0;i<chunks.n;i++){
    struct Chunk *c=chunks.v+i;
    if (!c->lamps || (out[i]&bit)) continue;
    V base=sub(bounds[i].center,eye);
    if (len(base)-bounds[i].radius>RANGE && !landmarks.v[i]) continue;
    for (int j=0;j<c->lamps;j++){
      struct Lamp l=lamps.v[c->first_lamp+j];
      V v=turn(add(base,mul((V){l.x,l.y,l.z},1./U)),side);
      if (v.z<=0 || fabs(v.x)>v.z || fabs(v.y)>v.z) continue;
      int x=fmin(SIDE-1,(1+v.x/v.z)*(SIDE/2));
      int y=fmin(SIDE-1,(1+v.y/v.z)*(SIDE/2));
      if (view->depth[y*SIDE+x]*(v.z-l.size/(double)U)<=1) out[i]|=bit;
    }
  }
}

/* Only solid geometry writes depth. Keep nearby cutouts conservatively
 * because narrow signs can fall between cube samples as the car passes.
 * Named groups bypass the probes in collect and never occlude scenery. */
static void cube(V eye,unsigned char *out,int bit){
  View view;
  for (int side=0;side<6;side++){
    memset(view.depth,0,sizeof view.depth);
    /* First complete the opaque depth buffer. Then let distant cutouts claim
     * visibility only where they pass depth, leaving the buffer unchanged.
     * A tree behind a hill cannot displace the hill under the group caps. */
    for (int test=0;test<2;test++){
      for (int i=0;i<chunks.n;i++){
        Bound b=bounds[i];
        if (owners.v[i]>=0) continue;
        if (test && (!b.cutouts || (out[i]&bit))) continue;
        V delta=sub(b.center,eye),v=turn(delta,side);
        if (v.z+b.radius<=0 || fabs(v.x)>v.z+2*b.radius || fabs(v.y)>v.z+2*b.radius) continue;
        double d=len(delta)-b.radius;
        if (d>RANGE && !landmarks.v[i]) continue;
        struct Chunk *c=chunks.v+i;
        if (d<24 || (b.cutouts && d<=CUTOUT_METRES)) out[i]|=bit;
        int poor=distant(i,d,eye,NULL);
        int count=poor ? c->poor_faces : c->faces;
        int first=poor ? c->first_poor : c->first_face;
        if (!count) continue;
        V p[CORNER_LIMIT];
        int points=poor ? c->poor_corners : c->corners;
        for (int j=0;j<points;j++) p[j]=turn(sub(corner_place(c,j),eye),side);
        for (int j=0;j<count;j++){
          if (test && (out[i]&bit)) break;
          struct Face *f=faces.v+first+j;
          if (!!(f->flags&(FACE_CLEAR|FACE_OLD))!=test) continue;
          V a=p[f->corner[0]];
          for (int k=2;k<=3;k++){
            if (k==3 && f->corner[2]==f->corner[3]) break;
            V b1=p[f->corner[k-1]],c1=p[f->corner[k]];
            /* Clockwise fronts have positive triple product before reflection. */
            if (!(f->flags&FACE_BOTH) && dot(a,cross(b1,c1))*(side%2?-1:1)<=0) continue;
            if (raster(&view,i,a,b1,c1,test)){ out[i]|=bit; break; }
          }
        }
      }
    }
    glows(&view,eye,side,out,bit);
    for (int k=0;k<SIDE*SIDE;k++) if (view.depth[k]>0) out[view.owner[k]]|=bit;
  }
}

/* Probe both verges and the middle at four stations, alternating the eye
 * heights to cover the chase camera and a low driving position. */
static void probe(int g){
  Stretch t=stretches.v[g];
  struct Edge e=edges.v[t.edge];
  const double heights[]={.6,2.2,5};
  for (int j=0;j<4;j++){
    int index=t.begin+((t.end-t.begin)*j+1)/3;
    struct Sample *s=samples.v+e.first+index;
    double lo=-s->left/(double)width_scale(&e)-1,hi=s->right/(double)width_scale(&e)+1;
    /* Wide flats need intermediate eyes between the centre and either verge. */
    int steps=(e.flags&EDGE_WIDE) ? (int)ceil(fmax(-lo,hi)/TARGET_REACH) : 1;
    if (s->curl){
      double arc=fmax(-lo,hi)*fabs(s->curl/(double)DIR_ONE);
      steps=fmax(steps,ceil(arc/(PI/4)));
    }
    for (int k=-steps;k<=steps;k++){
      double across=(k<0 ? -lo : hi)*k/steps;
      V eye=section_point(s,across,heights[(k+steps+j)%3]);
      cube(eye,visible+(size_t)g*chunks.n,1<<(j/2));
    }
  }
}

/* Which adjacent halves to borrow, including every exit at a fork. */
typedef struct { int group,mask; } Neighbour;

/* Looking through an end-to-end link reverses the half to import. */
static int adjacent(int g,Neighbour *list){
  Stretch t=stretches.v[g];
  struct Edge *e=edges.v+t.edge;
  int n=0;
  for (int end=0;end<2;end++){
    if (end ? t.end<e->count-1 : t.begin>0){
      list[n++]=(Neighbour){g+(end?1:-1),end?1:2};
      continue;
    }
    for (int i=0;i<LINKS;i++){
      struct EdgeLink l=e->link[end][i];
      if (l.edge<0) continue;
      struct Edge *other=edges.v+l.edge;
      int to=other->group+(l.into?(other->count-2)/GROUP_SAMPLES:0);
      list[n++]=(Neighbour){to,l.into?2:1};
    }
  }
  return n;
}

/* The cap is applied by projected size, then each run is sorted by distance. */
typedef struct { int id,poor; double d,score; } Seen;

/* Use the chunk number as a stable tie breaker. */
static int distance_order(const void *a,const void *b){
  const Seen *p=a,*q=b;
  if (p->poor!=q->poor) return p->poor-q->poor;
  return p->d==q->d ? p->id-q->id : p->d<q->d ? -1 : 1;
}

/* Whether a piece is level ground and nothing else, without any road. A tile of sea or of a quay has so large a sphere
 * that it would come before the road that lies on it, and be painted only to be painted over. */
static int slab(int id){
  struct Chunk *c=chunks.v+id;
  if (!c->faces || c->lamps) return 0;
  for (int i=0;i<c->faces;i++){
    struct Face *f=faces.v+c->first_face+i;
    if (f->flags&FACE_ROAD) return 0;
    struct Corner *a=corners.v+c->first_corner+f->corner[0],*b=corners.v+c->first_corner+f->corner[1],*d=corners.v+c->first_corner+f->corner[2];
    double ux=b->x-a->x,uy=b->y-a->y,uz=b->z-a->z,vx=d->x-a->x,vy=d->y-a->y,vz=d->z-a->z;
    double nx=uy*vz-uz*vy,ny=uz*vx-ux*vz,nz=ux*vy-uy*vx;
    if (nz*nz<.81*(nx*nx+ny*ny+nz*nz)) return 0;             /* steeper than about 25 degrees */
  }
  return 1;
}

/* Keep the driveable foreground before large tiles on the horizon. */
static int largest_first(const void *a,const void *b){
  const Seen *p=a,*q=b;
  if ((p->d<=PROTECTED_METRES)!=(q->d<=PROTECTED_METRES)) return p->d<=PROTECTED_METRES?-1:1;
  return p->score==q->score ? distance_order(a,b) : p->score>q->score ? -1 : 1;
}

/* The driver can be hundreds of metres off the centre of a wide edge.
 * Use the nearest point across the stretch when choosing detail and range. */
static V nearest_eye(Stretch *t,V p){
  struct Edge *e=edges.v+t->edge;
  struct Sample *s=samples.v+e->first+(t->begin+t->end)/2;
  return (e->flags&EDGE_WIDE) || s->curl ? across_point(e,s,p) : t->center;
}

/* film_near uses the thing position and a horizontal distance, even on
 * stacked roads. A square encloses its trigger. Include each verge and
 * one sample interval to cover travel between the sampled sections. */
static int film_in_range(Stretch *t,int owner){
  struct Thing *film=things.v+owner;
  if (film->kind!=THING_FILM) return 0;
  struct Edge *e=edges.v+t->edge;
  for (int j=t->begin;j<=t->end;j++){
    struct Sample *s=samples.v+e->first+j;
    double radius=film->p[1]+SAMPLE_M+fmax(s->left,s->right)/width_scale(e);
    if (abs(film->x-s->x)<=radius*U && abs(film->y-s->y)<=radius*U) return 1;
  }
  return 0;
}

/* A world with permanent fog can discard even its large landmarks.
 * Require the whole sphere to lie beyond every sample and verge.
 * Allow for one interval of travel and the highest probe above the road,
 * including rolled sections where this height extends horizontally. */
static int beyond_visibility(Stretch *t,Bound b){
  struct Edge *e=edges.v+t->edge;
  for (int j=t->begin;j<=t->end;j++){
    struct Sample *s=samples.v+e->first+j;
    double width=fmax(s->left,s->right)/width_scale(e);
    double limit=visibility_metres+b.radius+width+1+5+SAMPLE_M;
    V delta=sub(b.center,place(s));
    if (dot(delta,delta)<=limit*limit) return 0;
  }
  return 1;
}

/* The neighbouring probes are immutable throughout this pass. */
static void collect(int g,Seen *list){
  Stretch *t=stretches.v+g;
  Neighbour neighbour[2*LINKS];
  int count=adjacent(g,neighbour),n=0;
  /* All projection surfaces use the same live page, including fixed
   * walls that share a chunk with scenery and have no hide bit. */
  int showing=0;
  for (int i=0;i<things.n && !showing;i++) showing=film_in_range(t,i);
  for (int i=0;i<chunks.n;i++){
    Bound b=bounds[i];
    V eye=nearest_eye(t,b.center);
    double d=len(sub(b.center,eye))-b.radius;
    int owner=owners.v[i];
    int screen=showing && b.film_levels;
    if (!screen && (fast ? d>QUICK_RANGE : d>RANGE && !landmarks.v[i])) continue;
    if (!fast && owner<0 && !screen){
      int seen=visible[(size_t)g*chunks.n+i];
      for (int j=0;j<count && !seen;j++){
        Neighbour a=neighbour[j];
        seen=visible[(size_t)a.group*chunks.n+i]&a.mask;
      }
      if (!seen) continue;
    }
    if (visibility_metres && owner<0 && !screen && beyond_visibility(t,b)) continue;
    struct Chunk *c=chunks.v+i;
    int poor=distant(i,d,add(eye,(V){0,0,2}),t);
    /* A thin gate can lack an automatic distant mesh. Keep its other
     * level so an active barrier never loses its only visible face. */
    if (screen && !(b.film_levels&(1<<poor))) poor=!poor;
    else if (owner>=0 && !(poor ? c->poor_faces : c->faces) && !c->lamps) poor=!poor;
    if (!(poor ? c->poor_faces : c->faces) && !c->lamps) continue;
    /* Rank the road beneath either end of the stretch ahead of large
     * pieces on the horizon. Keep sorting each run by the midpoint. */
    double near=d<=2*CLOSE_RANGE ? sample_distance(t,b) : d;
    double score=(b.radius+.5)/fmax(1,near);
    list[n++]=(Seen){i,poor,d,score};
  }
  qsort(list,n,sizeof *list,largest_first);
  int scenery[2]={0};
  struct Group result={.first=see.n};
  for (int i=0;i<n;i++){
    int far=list[i].poor;
    int id=list[i].id;
    int ordinary=owners.v[id]<0 && !(showing && bounds[id].film_levels);
    if (ordinary && scenery[far]>=(far?POOR_LIMIT:NEAR_LIMIT)){
      t->dropped[far]++;
      if (list[i].d<=PROTECTED_METRES) t->close_drops++;
      continue;
    }
    scenery[far]+=ordinary;
    if (result.count==SHRT_MAX) fail("group %d exceeds signed count with film surfaces",g);
    result.poor+=far;
    list[result.count++]=list[i];
  }
  /* Tracks of the Grand Prix only: the regions of the night keep the order in which they were measured. */
  if (lit_step>5) for (int i=0;i<result.count;i++) if (!list[i].poor && slab(list[i].id)) list[i].d+=bounds[list[i].id].radius+10;
  qsort(list,result.count,sizeof *list,distance_order);
  for (int i=0;i<result.count;i++) PUSH(see,list[i].id);
  PUSH(groups,result);
}

/* Number by sample interval, so the final sample shares the last group.
 * Allocate after all edges have a group number to permit forward links. */
static void visibility(void){
  for (int j=0;j<edges.n;j++){
    struct Edge *e=edges.v+j;
    line=edge_lines.v[j];
    if (stretches.n>SHRT_MAX) fail("group index %d exceeds short range",stretches.n);
    e->group=stretches.n;
    for (int k=0;k<e->count-1;k+=GROUP_SAMPLES){
      int last=k+GROUP_SAMPLES<e->count?k+GROUP_SAMPLES:e->count-1;
      Stretch t={.edge=j,.begin=k,.end=last,.center=place(samples.v+e->first+(k+last)/2)};
      PUSH(stretches,t);
    }
  }
  bounds=calloc(chunks.n+1,sizeof *bounds);
  Seen *list=malloc((chunks.n+1)*sizeof *list);
  if (!bounds || !list) fail("cannot reserve visibility bounds for %d chunks",chunks.n);
  for (int i=0;i<chunks.n;i++){
    struct Chunk c=chunks.v[i];
    bounds[i]=(Bound){mul((V){c.x,c.y,c.z},1./U),c.reach/(double)U,0,0};
    for (int far=0;far<2;far++){
      int n=far ? c.poor_faces : c.faces;
      int start=far ? c.first_poor : c.first_face;
      for (int j=0;j<n;j++){
        int flags=faces.v[start+j].flags;
        if (flags&(FACE_CLEAR|FACE_OLD)) bounds[i].cutouts=1;
        if (flags&FACE_FILM) bounds[i].film_levels|=1<<far;
      }
    }
  }
  if (!fast && chunks.n){
    visible=calloc(stretches.n,chunks.n);
    if (!visible) fail("cannot reserve visibility masks for %d groups",stretches.n);
    parallel(stretches.n,probe);
  }
  for (int g=0;g<stretches.n;g++) collect(g,list);
  free(visible); free(bounds); free(list);
}
