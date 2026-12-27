/* A second pass over the finished lists only removes entries. The first
 * pass deliberately admits thin objects and borrows neighbouring views.
 * Some of these are behind a whole ridge even from above the road. */
#define KEEP_METRES 60
#define WING_HEIGHT 30
#define SWING_REACH 14
#define PAVEMENT_PREFIX 12 /* draw.c gives these road chunks first refusal on depth. */
static unsigned char *retain;

/* A moving group cannot block a permanent sightline. Keep lamp clusters
 * too, since a halo or wet reflection can extend beyond a mesh. */
static int protected_chunk(Stretch *t,struct Edge *e,int id){
  struct Chunk *c=chunks.v+id;
  if (owners.v[id]>=0 || c->lamps) return 1;
  /* Broad low-poly water and terrain can show through narrow gaps
   * without any corner in view. Keep these cheap horizon panels. */
  if (c->reach>40*U && c->poor_faces<=2) return 1;
  V centre=mul((V){c->x,c->y,c->z},1./U);
  for (int j=t->begin;j<=t->end;j++){
    struct Sample *s=samples.v+e->first+j;
    V delta=sub(centre,place(s));
    double width=fmax(s->left,s->right)/width_scale(e);
    double margin=fmax(width+2,SWING_REACH)+SAMPLE_M+WING_HEIGHT;
    double limit=KEEP_METRES+c->reach/(double)U+margin;
    if (dot(delta,delta)<=limit*limit) return 1;
  }
  return 0;
}

/* A projected vertex must fall behind a solid patch, including its
 * neighbours. This keeps slivers between pixel centres and allows for
 * the displacement of the eye between stations. */
static int exposed(const View *v,V p){
  if (p.z<=0 || fabs(p.x)>p.z || fabs(p.y)>p.z) return 0;
  int x=(1+p.x/p.z)*(SIDE/2),y=(1+p.y/p.z)*(SIDE/2);
  for (int j=y-1;j<=y+1;j++) for (int i=x-1;i<=x+1;i++){
    if (i<0 || i>=SIDE || j<0 || j>=SIDE) continue;
    if (v->depth[j*SIDE+i]*p.z<1.03) return 1;
  }
  return 0;
}

/* Only the permanent foreground can hide another chunk. An object
 * under test never occludes another candidate, even after a hit. Use
 * the actual level and corner prefix selected for this group. */
static void test_eye(struct Group g,V eye,unsigned char *keep){
  View view;
  for (int side=0;side<6;side++){
    /* Avoid rasterizing the foreground again once every candidate
     * has been seen, or when none overlaps this face of the cube. */
    int needed=0;
    for (int i=0;i<g.count && !needed;i++) if (!keep[i]){
      struct Chunk *c=chunks.v+see.v[g.first+i];
      V v=turn(sub(mul((V){c->x,c->y,c->z},1./U),eye),side);
      double r=c->reach/(double)U;
      needed=v.z+r>0 && fabs(v.x)<=v.z+2*r && fabs(v.y)<=v.z+2*r;
    }
    if (!needed) continue;
    memset(view.depth,0,sizeof view.depth);
    for (int test=0;test<2;test++) for (int i=0;i<g.count;i++){
      if (test ? keep[i]!=0 : keep[i]!=2) continue;
      int id=see.v[g.first+i];
      struct Chunk *c=chunks.v+id;
      if (owners.v[id]>=0) continue;
      double r=c->reach/(double)U;
      V v=turn(sub(mul((V){c->x,c->y,c->z},1./U),eye),side);
      if (v.z+r<=0 || fabs(v.x)>v.z+2*r || fabs(v.y)>v.z+2*r) continue;
      int poor=i>=g.count-g.poor;
      int count=poor ? c->poor_faces : c->faces;
      int first=poor ? c->first_poor : c->first_face;
      int points=poor ? c->poor_corners : c->corners;
      V p[CORNER_LIMIT];
      for (int j=0;j<points;j++){
        p[j]=turn(sub(corner_place(c,j),eye),side);
        if (test && exposed(&view,p[j])){ keep[i]=1; break; }
      }
      for (int j=0;j<count && !(test && keep[i]);j++){
        struct Face *f=faces.v+first+j;
        if (!test && (f->flags&(FACE_CLEAR|FACE_OLD|FACE_FILM))) continue;
        if (test && (f->flags&FACE_FILM)){ keep[i]=1; break; }
        V a=p[f->corner[0]];
        for (int k=2;k<=3;k++){
          if (k==3 && f->corner[2]==f->corner[3]) break;
          V b=p[f->corner[k-1]],d=p[f->corner[k]];
          if (!test && !(f->flags&FACE_BOTH) && dot(a,cross(b,d))*(side%2?-1:1)<=0) continue;
          if (raster(&view,id,a,b,d,test)){ keep[i]=1; break; }
        }
      }
    }
  }
}

/* A worker owns just the bytes of its group. Probe the whole compass
 * from the chase line, both verges and above the deck. Keep the original
 * list where an eye can leave the usual road corridor entirely. */
static void prune_group(int index){
  struct Group g=groups.v[index];
  Stretch *t=stretches.v+index;
  struct Edge *e=edges.v+t->edge;
  unsigned char *keep=retain+g.first;
  memset(keep,2,g.count);
  if (e->flags&(EDGE_PIPE|EDGE_WIDE)) return;
  for (int j=t->begin;j<=t->end;j++){
    struct Sample *s=samples.v+e->first+j;
    if (s->curl || s->ground==GROUND_NOTHING) return;
  }
  for (int i=0;i<things.n;i++){
    struct Thing *a=things.v+i;
    if (a->edge!=t->edge || (a->kind!=THING_PHOTO && a->kind!=THING_RAMP)) continue;
    if (a->along>=(t->begin-1)*SAMPLE_M*U && a->along<=(t->end+1)*SAMPLE_M*U) return;
  }
  int candidates=0;
  for (int i=0;i<g.count;i++){
    if (i<PAVEMENT_PREFIX && i<g.count-g.poor) continue;
    if (protected_chunk(t,e,see.v[g.first+i])) continue;
    keep[i]=0;
    candidates++;
  }
  if (!candidates) return;
  for (int j=0;j<=4;j++){
    if (!memchr(keep,0,g.count)) break;
    struct Sample *s=samples.v+e->first+t->begin+((t->end-t->begin)*j+2)/4;
    test_eye(g,section_point(s,0,2.15),keep);
    test_eye(g,section_point(s,-s->left/(double)U-2,j%2?.8:5),keep);
    test_eye(g,section_point(s,s->right/(double)U+2,j%2?5:.8),keep);
    test_eye(g,section_point(s,0,WING_HEIGHT),keep);
    test_eye(g,section_point(s,-SWING_REACH,2),keep);
    test_eye(g,section_point(s,SWING_REACH,2),keep);
    test_eye(g,section_point(s,-SWING_REACH,j%2?WING_HEIGHT:12),keep);
    test_eye(g,section_point(s,SWING_REACH,j%2?12:WING_HEIGHT),keep);
  }
}

/* Join the workers before compacting, preserving drawing order and the
 * split between rich and poor entries. Geometry and lights stay intact. */
static void prune(void){
  if (!see.n) return;
  /* 0 still hidden, 1 exposed, 2 always retained. Only category 2
   * supplies opaque faces for the second pass. */
  retain=calloc(see.n,1);
  if (!retain) fail("cannot reserve occlusion flags for %d entries",see.n);
  parallel(groups.n,prune_group);
  int out=0;
  for (int i=0;i<groups.n;i++){
    struct Group *g=groups.v+i;
    int first=g->first,split=g->count-g->poor;
    g->first=out;
    g->poor=0;
    for (int j=0;j<g->count;j++) if (retain[first+j]){
      see.v[out++]=see.v[first+j];
      g->poor+=j>=split;
    }
    g->count=out-g->first;
  }
  printf("visibility pruning: removed %d of %d entries\n",see.n-out,see.n);
  see.n=out;
  free(retain);
}
