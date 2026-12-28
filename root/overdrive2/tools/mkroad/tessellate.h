/* Clip the sampling interval near a light, preserving both winding and
 * texture phase. Distant stand-ins need only fit the file's local offsets.
 * Bisection across opposite edges keeps a road strip made of quads. */
static int lit_step=5; /* metres; more with -coarse: light in larger tiles, fewer corners */
#define WALL_RANGE 8
#define TILE 128 /* A whole period for both picture sizes in texture.h. */
ARRAY(Prim, refined);
#define MAX_REACH 400

/* The nearest point of a circular section lies on the ray from its
 * centre through the query point, clamped to one of the lips. */
static V across_point(const struct Edge *e,const struct Sample *s,V p){
  V up=axis(s->up),r=cross(axis(s->ahead),up),d=sub(p,place(s));
  double x=dot(r,d),k=s->curl/(double)DIR_ONE;
  if (k) x=atan2(k*x,1-k*dot(up,d))/k;
  double scale=width_scale(e);
  return section_point(s,fmax(-s->left/scale,fmin(x,s->right/scale)),0);
}

/* Distance to the nearest road sample controls how much extra geometry a
 * single visible chunk may bring into the view. */
static double reach_at(V center){
  double best=INFINITY;
  for (int i=0;i<edges.n;i++){
    struct Edge *e=edges.v+i;
    for (int j=0;j<e->count;j++){
      struct Sample *s=samples.v+e->first+j;
      V d=sub((e->flags&EDGE_WIDE) || s->curl ? across_point(e,s,center) : place(s),center);
      double r2=dot(d,d);
      if (r2<best) best=r2;
    }
  }
  return fmin(MAX_REACH,fmax(TARGET_REACH,.45*sqrt(best)));
}

/* Use the finest grid which fits all axes. One step of headroom allows
 * independent rounding of the centre and the two extreme points. */
static int grid_scale(V size){
  double half=fmax(size.x,fmax(size.y,size.z))*U/2;
  int scale=0;
  while (scale<=CORNER_SCALE_MAX && half>(SHRT_MAX-1)*(1<<scale)) scale++;
  return scale;
}

/* Lamp offsets stay unscaled. Keep their entire bin on the fine grid. */
static int fits(V size,V center,int has_lamp){
  if (has_lamp && grid_scale(size)) return 0;
  double radius=len(size)/2;
  return radius<=TARGET_REACH || (radius<=MAX_REACH && radius<=reach_at(center));
}

/* Rebase a whole face by a common tile count, never each vertex separately. */
static void rebase(double *t,int n){
  double lo=t[0],hi=lo;
  for (int i=1;i<n;i++){ lo=fmin(lo,t[i]); hi=fmax(hi,t[i]); }
  if (lo>=SHRT_MIN/(double)UV && hi<=SHRT_MAX/(double)UV) return;
  double shift=round((lo+hi)/(2*TILE))*TILE;
  for (int i=0;i<n;i++) t[i]-=shift;
}

/* An edge midpoint uses the very same fraction for position and both UVs. */
static void halfway(Prim *p,int i,const Prim *q,int a,int b){
  p->p[i]=mul(add(q->p[a],q->p[b]),.5);
  p->u[i]=(q->u[a]+q->u[b])*.5;
  p->v[i]=(q->v[a]+q->v[b])*.5;
}

/* A vertical rock cut still belongs to the terrain. Use the kit's picture
 * families because the file has no separate wall or terrain flags. */
static int upright_wall(const Prim *p){
  if (fabs(p->normal.z)>.25) return 0;
  int name=tex.v[p->texture];
  if (name<0) return 1;
  const char *texture=names.v+name;
  const char *ground[]={"rock","grass","sand","land",NULL};
  for (int i=0;ground[i];i++){
    size_t n=strlen(ground[i]);
    if (!strncmp(texture,ground[i],n) && (!texture[n] || texture[n]=='_')) return 0;
  }
  return 1;
}

/* Lamp pools need five-metre samples on roads, and on upright walls up
 * to eight metres from the bulb. Terrain is lit only at authored vertices.
 * Use a conservative box test so a pool between vertices is not missed. */
static void refine(Prim p,int style,int depth){
  if (!p.n){ PUSH(refined,p); return; }
  line=p.line;
  V lo=p.p[0],hi=lo;
  int k=0;
  double length=0;
  for (int i=0;i<p.n;i++){
    lo=lower(lo,p.p[i]); hi=upper(hi,p.p[i]);
    double d=len(sub(p.p[i],p.p[(i+1)%p.n]));
    if (d>length){ length=d; k=i; }
  }
  V size=sub(hi,lo);
  p.mid=mul(add(lo,hi),.5);
  int split=!fits(size,p.mid,0);
  if (!split && length>lit_step && p.layer!=2 && !(p.flags&FACE_GLOW) &&
      ((p.flags&FACE_ROAD) || upright_wall(&p))){
    for (int i=0;i<lights.n;i++){
      Light l=lights.v[i];
      if (!l.power || l.style!=style) continue;
      V d=sub(l.p,upper(lo,lower(l.p,hi)));
      double reach=(p.flags&FACE_ROAD) ? l.reach : fmin(l.reach,WALL_RANGE);
      if (dot(d,d)<=reach*reach && reach>0){
        split=1;
        break;
      }
    }
  }
  if (!split && !(p.flags&FACE_FILM)){
    rebase(p.u,p.n); rebase(p.v,p.n);
    /* Even after centring, a span of 2048 texels needs one extra bit.
     * Split across the steepest UV edge, which can be the shortest in space. */
    double steepest=0;
    for (int i=0;i<p.n;i++){
      if (fabs(p.u[i])>1e12 || fabs(p.v[i])>1e12) fail("f: excessive texture span after rebasing");
      if (round(p.u[i]*UV)>SHRT_MAX || round(p.u[i]*UV)<SHRT_MIN ||
          round(p.v[i]*UV)>SHRT_MAX || round(p.v[i]*UV)<SHRT_MIN) split=1;
      int j=(i+1)%p.n;
      double d=fmax(fabs(p.u[i]-p.u[j]),fabs(p.v[i]-p.v[j]));
      if (d>steepest){ steepest=d; k=i; }
    }
  }
  if (!split){
    PUSH(refined,p);
    return;
  }
  if (depth>=32 || refined.n>=2000000)
    fail("f: excessive subdivision at %.2f m edge, check geometry and lamp radius",length);
  int j=(k+1)%p.n;
  Prim a=p,b=p;
  halfway(&a,j,&p,k,j);
  halfway(&b,k,&p,k,j);
  if (p.n==4){
    int r=(k+2)%4,s=(k+3)%4;
    halfway(&a,r,&p,r,s);
    halfway(&b,s,&p,r,s);
  }
  refine(a,style,depth+1);
  refine(b,style,depth+1);
}

/* Subdivide after parsing so lights in later chunks affect earlier faces. */
static void tessellate(void){
  for (int i=0;i<pieces.n;i++){
    Piece *part=pieces.v+i;
    int first=refined.n;
    for (int j=0;j<part->count;j++) refine(prim.v[part->first+j],part->style,0);
    part->first=first;
    part->count=refined.n-first;
  }
  free(prim.v);
  prim.v=refined.v; prim.n=refined.n; prim.cap=refined.cap;
}
