/* Offline lane clearance. Use the actual game's road_lie, including its
 * bank, inverted axes and lateral curl. Inspect authored near faces before
 * splitting and packing, when every hit still has a raw line and kit tag.
 * Reuse the shadow tree only in this separate, single-threaded invocation. */
#define SHOULDER .8
#define VERGE .4
#define VERGE_HEIGHT 1.2
#define STATION_STEP 2
#define LOW .5
#define HIGH 1.3
#define EYE 2.6

/* road.c also defines the file loader. Here the parser supplies the tables. */
void textures_for(char *n,int *offsets,int count){
  (void)n; (void)offsets; (void)count;
}

/* One diagnostic per original face and edge. Keep all lateral and
 * longitudinal extremes, even for faces cut by many parallel probes. */
typedef struct { int piece,edge; double from,to,left,right,low,high; } Contact;
static Contact *contact;
ARRAY(int, found_faces);

/* One sample's road coordinates and local vertical in world space. */
typedef struct { double s,x,margin; V p,up; } Station;

/* Sample with zero height. Add the local up offset after turning the
 * lateral arc, exactly as when placing the eye on a curved road. */
static Station station_at(int edge,double s,double x){
  struct Spot spot={edge,lround(s*FIX_ONE),lround(x*FIX_ONE),0,0};
  struct Lie l;
  road_lie(&l,&spot);
  double margin=fmin(l.left_side/(double)FIX_ONE+x,l.right_side/(double)FIX_ONE-x)-SHOULDER;
  return (Station){s,x,margin,mul((V){l.x,l.y,l.z},1./FIX_ONE),mul((V){l.up[0],l.up[1],l.up[2]},1./DIR_ONE)};
}

/* A closed box shelters only the part of a face actually inside it.
 * Allow one centimetre for the two different input roundings. */
static int solid_at(int edge,double s,double x,double h){
  for (int i=0;i<blocks.n;i++){
    struct Block b=blocks.v[i];
    if (b.edge>edge) break;
    if (b.edge==edge && fabs(b.along-s*U)<=b.half+.01*U && fabs(b.across-x*U)<=b.wide+.01*U &&
        h*U>=b.low-.01*U && h*U<=b.high+.01*U) return 1;
  }
  return 0;
}

/* Distances on either of the two sides of a finite segment count. */
static int cut(V p,V d,V v,V a,V b,double *where){
  V h=cross(d,b),s=sub(p,v);
  double det=dot(a,h);
  if (fabs(det)<1e-10) return 0;
  double u=dot(s,h)/det;
  if (u< -1e-8 || u>1.00000001) return 0;
  V q=cross(s,a);
  double w=dot(d,q)/det;
  if (w< -1e-8 || u+w>1.00000001) return 0;
  *where=dot(b,q)/det;
  return *where>=-1e-8 && *where<=1.00000001;
}

/* A run between successive samples. The two lower rails are the body
 * tests. The space up to eye height must also clear thin overhead beams. */
typedef struct { Station a,b; V p[3],q[3],lo,hi; } Run;

/* Barycentric UV at the actual intersection. A rectangular cut-out can
 * span the road while all its nonzero pixels lie beyond the shoulder. */
static int transparent(const Triangle *t,V hit){
  Prim *p=prim.v+t->face;
  int texid=p->texture, size=mask_size[texid];
  if (!(p->flags&FACE_CLEAR) || !size) return 0;
  int k=t->corner;
  V d=sub(hit,t->p),n=cross(t->a,t->b);
  double area2=dot(n,n);
  if (area2<1e-18) return 1;
  double a=dot(cross(d,t->b),n)/area2,b=dot(cross(t->a,d),n)/area2;
  double x=(1-a-b)*p->u[0]+a*p->u[k]+b*p->u[k+1];
  double y=(1-a-b)*p->v[0]+a*p->v[k]+b*p->v[k+1];
  if (!isfinite(x) || !isfinite(y)) return 0;
  int u=floor(fmod(x,size)),v=floor(fmod(y,size));
  return !mask[texid][(v&(size-1))*size+(u&(size-1))];
}

/* Record coordinates in the local road frame, never world height. */
static void mark_hit(int edge,const Triangle *t,Run *r,double u,double height,V hit){
  int face=t->face;
  /* Ignore only low intrusions at the outside of the tested strip. */
  if (height<VERGE_HEIGHT && r->a.margin+u*(r->b.margin-r->a.margin)<VERGE-1e-6) return;
  if (transparent(t,hit)) return;
  double s=r->a.s+u*(r->b.s-r->a.s),x=r->a.x+u*(r->b.x-r->a.x);
  if (height>=EYE-1e-6 || solid_at(edge,s,x,height)) return;
  Contact *c=contact+face;
  if (c->edge!=edge){
    *c=(Contact){c->piece,edge,s,s,x,x,height,height};
    PUSH(found_faces,face);
  } else {
    c->from=fmin(c->from,s); c->to=fmax(c->to,s);
    c->left=fmin(c->left,x); c->right=fmax(c->right,x);
    c->low=fmin(c->low,height); c->high=fmax(c->high,height);
  }
}

/* A thin suspended plate can lie entirely between two vertical probes.
 * Intersect its edges with both triangles of the swept headroom too. */
static void test_run(int edge,Run *r,const Triangle *t){
  int owner=pieces.v[contact[t->face].piece].owner;
  if (owner>=0 && things.v[owner].kind==THING_GATE) return;
  double u;
  for (int k=0;k<2;k++){
    V d=sub(r->q[k],r->p[k]);
    if (cut(r->p[k],d,t->p,t->a,t->b,&u))
      mark_hit(edge,t,r,u,k?HIGH:LOW,add(r->p[k],mul(d,u)));
    V *p=k?r->q:r->p;
    d=sub(p[2],p[0]);
    if (cut(p[0],d,t->p,t->a,t->b,&u))
      mark_hit(edge,t,r,k,LOW+(EYE-LOW)*u,add(p[0],mul(d,u)));
  }
  V v[]={t->p,add(t->p,t->a),add(t->p,t->b)};
  V a=r->p[0],along=sub(r->q[0],a),up=sub(r->p[2],a),diag=sub(r->q[2],a);
  for (int i=0;i<3;i++){
    V d=sub(v[(i+1)%3],v[i]);
    if (!cut(v[i],d,a,along,diag,&u) && !cut(v[i],d,a,diag,up,&u)) continue;
    V delta=sub(add(v[i],mul(d,u)),a);
    double at=fmin(1,fmax(0,dot(delta,along)/fmax(1e-12,dot(along,along))));
    V vertical=add(mul(r->a.up,1-at),mul(r->b.up,at));
    double height=LOW+dot(sub(delta,mul(along,at)),vertical)/dot(vertical,vertical);
    mark_hit(edge,t,r,at,height,add(a,delta));
  }
}

/* Reject whole subtrees before testing the three-dimensional probe. */
static int separate(V lo,V hi,V a,V b){
  return lo.x>b.x || lo.y>b.y || lo.z>b.z || hi.x<a.x || hi.y<a.y || hi.z<a.z;
}

/* Visit every intersected face, even behind an earlier obstruction. */
static void inspect(int id,int edge,Run *r){
  Node *n=tree.v+id;
  if (separate(r->lo,r->hi,n->lo,n->hi)) return;
  if (!n->n){ inspect(n->left,edge,r); inspect(n->right,edge,r); return; }
  for (int i=n->first;i<n->first+n->n;i++){
    Triangle *t=triangles.v+i;
    V a=add(t->p,t->a),b=add(t->p,t->b);
    if (!separate(r->lo,r->hi,lower(t->p,lower(a,b)),upper(t->p,upper(a,b)))) test_run(edge,r,t);
  }
}

/* Each interval is short, so its endpoints can have different axes. */
static void sweep_run(int edge,Station a,Station b){
  Run r={.a=a,.b=b};
  double heights[]={LOW,HIGH,EYE};
  for (int i=0;i<3;i++){
    r.p[i]=add(a.p,mul(a.up,heights[i]));
    r.q[i]=add(b.p,mul(b.up,heights[i]));
  }
  r.lo=lower(lower(r.p[0],r.p[2]),lower(r.q[0],r.q[2]));
  r.hi=upper(upper(r.p[0],r.p[2]),upper(r.q[0],r.q[2]));
  inspect(0,edge,&r);
}

/* A block is visible if its sampled footprint comes within one metre
 * of a non-paving triangle. Include the closed gate's own faces. */
static int visible_solid(int id,V p){
  Node *n=tree.v+id;
  V radius={1,1,1};
  if (separate(sub(p,radius),add(p,radius),n->lo,n->hi)) return 0;
  if (!n->n) return visible_solid(n->left,p) || visible_solid(n->right,p);
  for (int i=n->first;i<n->first+n->n;i++){
    Triangle *t=triangles.v+i;
    V normal=unit(cross(t->a,t->b));
    double u;
    if (cut(sub(p,normal),mul(normal,2),t->p,t->a,t->b,&u) &&
        !transparent(t,add(p,mul(normal,2*u-1)))) return 1;
    V v[]={t->p,add(t->p,t->a),add(t->p,t->b)};
    for (int j=0;j<3;j++){
      V d=sub(v[(j+1)%3],v[j]),r=sub(p,v[j]);
      V diff=sub(r,mul(d,fmax(0,fmin(1,dot(r,d)/fmax(dot(d,d),1e-12)))));
      if (dot(diff,diff)<=1 && !transparent(t,sub(p,diff))) return 1;
    }
  }
  return 0;
}

/* A thin pole often occupies just the centre of a cut-out. Sample
 * that centre even when its box fits between adjacent grid lines. */
static double next_probe(double at,double low,double high){
  double middle=(low+high)*.5;
  return fmin(at+1,at<middle?middle:high);
}

/* The car tests blocks from its foot through one metre above it.
 * Start the reverse search just above one metre whenever possible
 * so the bare ground under a tall invisible wall cannot excuse it. */
static void check_box(int id){
  struct Block b=blocks.v[id];
  if (b.kind!=BLOCK_HARD || b.high<=0 || b.low>U) return;
  /* Permanent figures (vehicles, crates etc.) are drawn by the game
   * from a different model table. Event-only figures can be absent. */
  for (int i=0;i<things.n;i++){
    struct Thing *t=things.v+i;
    if (t->kind==THING_FIGURE && !t->p[4] && t->edge==b.edge &&
        abs(t->along-b.along)<=b.half+U && abs(t->across-b.across)<=b.wide+U &&
        t->over>=b.low-U && t->over<=b.high+U) return;
  }
  double start=fmax(0,(b.along-b.half)/(double)U);
  double end=fmin(edge_length(b.edge)/(double)FIX_ONE,(b.along+b.half)/(double)U);
  double first=-1,across=0;
  for (double s=start;s<=end;s=next_probe(s,start,end)){
    struct Spot spot={b.edge,lround(s*FIX_ONE),0,0,0};
    struct Lie l;
    road_lie(&l,&spot);
    double lo=fmax(-l.left_side/(double)FIX_ONE+SHOULDER,(b.across-b.wide)/(double)U);
    double hi=fmin(l.right_side/(double)FIX_ONE-SHOULDER,(b.across+b.wide)/(double)U);
    for (double x=lo;x<=hi;x=next_probe(x,lo,hi)){
      if (first<0){first=s;across=x;}
      Station q=station_at(b.edge,s,x);
      double top=fmin(EYE,b.high/(double)U);
      for (double h=fmin(top,fmax(1.01,b.low/(double)U));h<=top;h=fmin(h+1,top)){
        if (tree.n && visible_solid(0,add(q.p,mul(q.up,h)))) return;
        if (h==top) break;
      }
      if (x==hi) break;
    }
    if (s==end) break;
  }
  if (first>=0) printf("%s %s %.2f %.2f invisible block %d, centre %.2f %.2f, no face within 1 m\n",
      region_label,edge_name(b.edge),first,across,id,b.along/(double)U,b.across/(double)U);
}

/* Whole metres across plus the exact margins. Test transverse lines too
 * so a wall parallel to the direction of travel cannot slip between them. */
static void check_lanes(int edge){
  int end=edge_length(edge)/FIX_ONE;
  for (int s=0;s<end;s+=STATION_STEP){
    struct Lie l[2];
    double lo[2],hi[2];
    for (int k=0;k<2;k++){
      struct Spot spot={edge,M(s+k*STATION_STEP),0,0,0};
      road_lie(l+k,&spot);
      lo[k]=-l[k].left_side/(double)FIX_ONE+SHOULDER;
      hi[k]=l[k].right_side/(double)FIX_ONE-SHOULDER;
    }
    /* Probe exactly where the low-verge exemption ends. Otherwise
     * a 0.41 m intrusion can still lie between consecutive metres. */
    for (int side=0;side<2;side++){
      Station p[2];
      for (int k=0;k<2;k++){
        double x=side?hi[k]-VERGE:lo[k]+VERGE;
        p[k]=station_at(edge,s+k*STATION_STEP,fmin(hi[k],fmax(lo[k],x)));
      }
      sweep_run(edge,p[0],p[1]);
    }
    int left=floor(fmin(lo[0],lo[1])),right=ceil(fmax(hi[0],hi[1]));
    Station prev[2];
    for (int x=left;x<=right;x++){
      Station p[2];
      for (int k=0;k<2;k++){
        p[k]=station_at(edge,s+k*STATION_STEP,fmin(hi[k],fmax(lo[k],x)));
        if (x>left && (k==0 || s+STATION_STEP==end) && p[k].x>prev[k].x) sweep_run(edge,prev[k],p[k]);
        prev[k]=p[k];
      }
      sweep_run(edge,p[0],p[1]);
    }
  }
  for (int j=0;j<found_faces.n;j++){
    int i=found_faces.v[j];
    Contact c=contact[i];
    Piece p=pieces.v[c.piece];
    const char *tag=p.owner>=0?region_name(things.v[p.owner].name):p.tag?p.tag:"-";
    printf("%s %s %.2f %.2f %s %s:%d extent %.2f %.2f height %.2f..%.2f chunk %d %s\n",
           region_label,edge_name(edge),c.from,c.left,region_name(tex.v[prim.v[i].texture]),
           source,prim.v[i].line,c.to,c.right,c.low,c.high,c.piece,tag);
  }
  found_faces.n=0;
}

/* Build one tree of all geometry actually present up close. Include
 * cut-outs, two-sided faces and moving gates for the reverse check. */
static void audit(void){
  g_region.edges=edges.v; g_region.samples=samples.v; g_region.names=names.v;
  fx_init();
  contact=calloc(prim.n,sizeof *contact);
  if (!contact && prim.n) fail("cannot allocate %d face contacts",prim.n);
  for (int i=0;i<pieces.n;i++){
    Piece p=pieces.v[i];
    for (int j=p.first;j<p.first+p.count;j++){
      Prim *f=prim.v+j;
      if (f->layer==2 || (f->flags&FACE_ROAD)) continue;
      contact[j]=(Contact){.piece=i,.edge=NONE};
      for (int k=2;k<f->n;k++){
        Triangle t={.p=f->p[0],.a=sub(f->p[k-1],f->p[0]),.b=sub(f->p[k],f->p[0]),.face=j,.corner=k-1};
        t.mid=add(t.p,mul(add(t.a,t.b),1./3));
        PUSH(triangles,t);
      }
    }
  }
  if (triangles.n){
    branch(0,triangles.n);
    for (int e=0;e<edges.n;e++) check_lanes(e);
  }
  for (int i=0;i<blocks.n;i++) check_box(i);
  free(contact);
}
