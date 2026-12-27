/* Close the backs of banks exposed by a neighbouring road. Rasterising
 * reciprocal depth casts all the chase rays together. Only the nearest
 * triangle may nominate a face. No flags change until every eye is done,
 * so probes cannot affect one another or the light bake. */
#define LAND_W 96
#define LAND_H 72
#define LAND_RAYS (LAND_W*LAND_H)
#define LAND_RANGE DEFAULT_RICH /* inspect the normal rich mesh envelope */
#define LAND_STEP (8/SAMPLE_M)
#define LAND_HITS 3 /* three grid cells in one view, roughly a ten-pixel slit */

/* Per-job scratch. Owner zero denotes a blocker, positive ids a land
 * face plus one. Votes must come from a single view. */
typedef struct {
  float depth[LAND_RAYS];
  int owner[LAND_RAYS];
  unsigned char *votes,*mark;
} Survey;
static Survey survey[WORKERS];
static unsigned char *bank_face;

/* Only natural surfaces can be candidates. In particular, road paint,
 * old scenery, props on switches and cut-outs never become double sided. */
static int land_texture(int texture){
  /* Match the bank materials in lighting.h, plus verge. In particular
   * rock_wet also dresses structures and is intentionally excluded. */
  static const char *const names_land[]={"grass","grass_dry","rock","rock_black",
                                         "sand","snow_field","ice_wall","salt","verge"};
  const char *name=region_name(tex.v[texture]);
  for (size_t i=0;i<sizeof names_land/sizeof *names_land;i++)
    if (!strcmp(name,names_land[i])) return 1;
  return 0;
}

/* World-space bounds include both triangles of a folded patch. */
static void patch_bounds(struct Chunk *c,struct Face *f,V *lo,V *hi){
  *lo=*hi=corner_place(c,f->corner[0]);
  for (int j=1;j<4;j++){
    V v=corner_place(c,f->corner[j]);
    *lo=lower(*lo,v); *hi=upper(*hi,v);
  }
}

/* Ice walls and cliff portals can use the same picture as a hill.
 * Protect faces that touch the tunnel corridor at either level of
 * detail, even when another open road looks down on the outside. */
static void protect_tunnels(void){
  for (int i=0;i<edges.n;i++){
    struct Edge *e=edges.v+i;
    for (int j=0;j<e->count;j++){
      struct Sample *s=samples.v+e->first+j;
      if (s->room!=ROOM_TUNNEL) continue;
      /* Enclose a ten-metre arch, with a two-metre margin below and
       * either side for the space between four-metre road samples. */
      V p=section_point(s,0,4);
      double width=fmax(s->left,s->right)/width_scale(e);
      double r=hypot(width+2,6);
      for (int k=0;k<chunks.n;k++){
        struct Chunk *c=chunks.v+k;
        V d=sub(p,mul((V){c->x,c->y,c->z},1./U));
        double limit=r+c->reach/(double)U;
        if (dot(d,d)>limit*limit) continue;
        for (int far=0;far<2;far++){
          int first=far?c->first_poor:c->first_face;
          int count=far?c->poor_faces:c->faces;
          for (int id=first;id<first+count;id++) if (bank_face[id]){
            V lo,hi;
            patch_bounds(c,faces.v+id,&lo,&hi);
            V q=sub(p,lower(hi,upper(lo,p)));
            if (dot(q,q)<=r*r) bank_face[id]=0;
          }
        }
      }
    }
  }
}

/* Match eye_place, including grade, banking and transverse curl.
 * The road evaluator extends the tangent at the ends of an edge. */
static V chase_point(int edge,int along,double x,double h){
  struct Spot at={edge,M(along),lround(x*FIX_ONE),lround(h*FIX_ONE),0};
  struct Lie l;
  road_lie(&l,&at);
  return mul((V){l.x,l.y,l.z},1./FIX_ONE);
}

/* The right, down, forward basis preserves clockwise winding. Scale
 * the transverse axes so the raster covers exactly the game window. */
static void chase_view(Survey *v,int edge,int along,double x,int sign,V up){
  const struct Edge *e=edges.v+edge;
  int behind=along-sign*7;
  int j=(behind+SAMPLE_M/2)/SAMPLE_M;
  j=j<0?0:j>=e->count?e->count-1:j;
  if (samples.v[e->first+j].room==ROOM_TUNNEL) return;
  V eye=chase_point(edge,behind,x,2.15);
  V aim=chase_point(edge,along+sign*6,x,.95);
  V ahead=unit(sub(aim,eye)),right=unit(cross(ahead,up)),down=cross(ahead,right);
  const double sx=2.*FOCAL/VIEW_W,sy=2.*FOCAL/VIEW_H;
  right=mul(right,sx); down=mul(down,sy);
  memset(v->depth,0,sizeof v->depth);
  for (int i=0;i<chunks.n;i++){
    struct Chunk *c=chunks.v+i;
    if (!c->faces || owners.v[i]>=0) continue;
    V delta=sub(mul((V){c->x,c->y,c->z},1./U),eye);
    double r=c->reach/(double)U,z=dot(delta,ahead);
    if (z+r<=0 || z-r>LAND_RANGE || fabs(dot(delta,right))>z+r*sqrt(1+sx*sx) ||
        fabs(dot(delta,down))>z+r*sqrt(1+sy*sy)) continue;
    V p[CORNER_LIMIT];
    for (int j=0;j<c->corners;j++){
      V d=sub(corner_place(c,j),eye);
      p[j]=(V){dot(d,right),dot(d,down),dot(d,ahead)};
    }
    for (int id=c->first_face;id<c->first_face+c->faces;id++){
      struct Face *f=faces.v+id;
      /* As for the shadow bake, cut-outs and switchable pictures
       * cannot reliably hide the hillside behind them. */
      if (f->flags&(FACE_CLEAR|FACE_OLD)) continue;
      V a=p[f->corner[0]];
      for (int k=2;k<=3;k++){
        if (f->corner[k]==f->corner[k-1]) break;
        V b=p[f->corner[k-1]],d=p[f->corner[k]];
        int candidate=bank_face[id] && dot(a,cross(b,d))<0;
        raster_grid(v->depth,v->owner,LAND_W,LAND_H,candidate?id+1:0,a,b,d,0);
      }
    }
  }
  for (int i=0;i<LAND_RAYS;i++) if (v->depth[i]>1./LAND_RANGE && v->owner[i]){
    int id=v->owner[i]-1;
    if (!v->mark[id] && ++v->votes[id]>=LAND_HITS) v->mark[id]=1;
  }
  for (int i=0;i<LAND_RAYS;i++) if (v->depth[i]>0 && v->owner[i]) v->votes[v->owner[i]-1]=0;
}

/* Workers stride through the stations and write only their own scratch.
 * All road, mask and mesh tables are read-only until parallel joins. */
static void survey_roads(int job_id){
  Survey *v=survey+job_id;
  for (int i=0;i<edges.n;i++){
    struct Edge *e=edges.v+i;
    for (int j=job_id*LAND_STEP;j<e->count;j+=WORKERS*LAND_STEP){
      struct Sample *s=samples.v+e->first+j;
      if (s->room==ROOM_TUNNEL) continue;
      double left=s->left/(double)width_scale(e),right=s->right/(double)width_scale(e);
      int lanes=(left+right>=20 || (e->flags&EDGE_WIDE))?1:0;
      for (int lane=-lanes;lane<=lanes;lane++){
        double x=lane<0?-.75*left:lane*.75*right;
        V up=sub(section_point(s,x,1),section_point(s,x,0));
        for (int sign=-1;sign<=1;sign+=2)
          chase_view(v,i,j*SAMPLE_M,x,sign,up);
      }
    }
  }
}

/* The two diagonals give the mean orientation of a folded quad, and
 * a triangle repeats its last corner. */
static V bank_normal(struct Chunk *c,struct Face *f){
  V a=sub(corner_place(c,f->corner[2]),corner_place(c,f->corner[0]));
  V b=sub(corner_place(c,f->corner[3]),corner_place(c,f->corner[1]));
  return unit(cross(a,b));
}

/* Poor meshes often share one chunk across unrelated banks. Restrict
 * matching to faces that cover the same patch of ground. */
static int same_bank(struct Chunk *c,struct Face *a,struct Face *b){
  if (dot(bank_normal(c,a),bank_normal(c,b))<.9) return 0;
  V lo,hi,low,high;
  patch_bounds(c,a,&lo,&hi);
  patch_bounds(c,b,&low,&high);
  V gap=upper(sub(lo,high),sub(low,hi));
  return gap.x<1 && gap.y<1 && gap.z<1;
}

/* Join the per-job unions, then match the same material and slope in
 * the poor mesh. Shared face runs need only one change. */
static void close_land(void){
  g_region.edges=edges.v; g_region.samples=samples.v; g_region.names=names.v;
  fx_init();
  unsigned char material[TEXTURES_MAX]={0};
  for (int i=0;i<tex.n;i++) material[i]=land_texture(i);
  size_t size=faces.n+1;
  bank_face=calloc(size,1);
  if (!bank_face) fail("cannot allocate %zu land flags",size);
  int candidates=0;
  for (int i=0;i<faces.n;i++){
    struct Face *f=faces.v+i;
    if (!material[f->tex] || (f->flags&~FACE_WET)) continue;
    bank_face[i]=1; candidates++;
  }
  if (candidates){
    protect_tunnels();
    for (int j=0;j<WORKERS;j++){
      survey[j].votes=calloc(size,1);
      survey[j].mark=calloc(size,1);
      if (!survey[j].votes || !survey[j].mark) fail("cannot reserve %zu land survey votes",size);
    }
    parallel(WORKERS,survey_roads);
  }
  int rich=0,poor=0;
  for (int i=0;candidates && i<chunks.n;i++){
    struct Chunk *c=chunks.v+i;
    for (int id=c->first_face;id<c->first_face+c->faces;id++){
      int seen=0;
      for (int j=0;j<WORKERS;j++) seen|=survey[j].mark[id];
      if (!seen) continue;
      struct Face *f=faces.v+id;
      f->flags|=FACE_BOTH; rich++;
      if (c->first_face==c->first_poor) continue;
      for (int k=c->first_poor;k<c->first_poor+c->poor_faces;k++){
        struct Face *q=faces.v+k;
        if (bank_face[k] && q->tex==f->tex && !(q->flags&FACE_BOTH) && same_bank(c,f,q)){
          q->flags|=FACE_BOTH; poor++;
        }
      }
    }
  }
  printf("land backs: %d detailed faces and %d additional poor faces made two-sided\n",rich,poor);
  for (int j=0;j<WORKERS;j++){ free(survey[j].votes); free(survey[j].mark); }
  free(bank_face);
}
