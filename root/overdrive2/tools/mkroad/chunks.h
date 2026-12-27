/* Keep each chunk's corners adjacent, with a prefix sufficient to draw its
 * distant version. Changing texture or UV never introduces a lighting seam.
 * If the byte indices would overflow, partition by face centre and retry. */
#define CORNER_LIMIT UCHAR_MAX
static int sort_axis;
ARRAY(V, normals);
ARRAY(int, landmarks);
ARRAY(int, owners); /* Thing index or NONE, parallel to the emitted chunks. */

/* Keep the order deterministic even when several faces have the same centre. */
static int by_center(const void *a,const void *b){
  const Prim *p=a,*q=b;
  double d=coord(p->mid,sort_axis)-coord(q->mid,sort_axis);
  return d==0 ? p->line-q->line : d<0 ? -1 : 1;
}

/* Measure thickness perpendicular to every edge of a convex face. Using
 * area divided by length would halve the apparent width of triangles. */
static int substantial(const Prim *p){
  double longest=0;
  for (int i=0;i<p->n;i++){
    V edge=sub(p->p[(i+1)%p->n],p->p[i]);
    if (!len(edge)) continue;
    longest=fmax(longest,len(edge));
    V side=unit(cross(edge,p->normal));
    double lo=0,hi=0;
    for (int k=0;k<p->n;k++){
      double d=dot(side,sub(p->p[k],p->p[i]));
      lo=fmin(lo,d); hi=fmax(hi,d);
    }
    if (hi-lo<.3) return 0;
  }
  return longest>=1;
}

/* Additional distinct normals at a shared vertex, local to one attempt.
 * Compare every pair so two opposite 30 degree slopes cannot merge merely
 * because an intermediate flat face happened to be indexed first. */
typedef struct { V normal; int next; } Incident;
ARRAY(Incident, incident);
#define CREASE_COS (cos(40*PI/180))

/* Accumulate indices locally so a failed attempt writes nothing. */
typedef struct {
  V p[CORNER_LIMIT],normal[CORNER_LIMIT];
  int first[CORNER_LIMIT],count;
} Mesh;

/* Sharp edges have separate lighting even at the same file coordinate. */
static int vertex(Mesh *m,V p,V n){
  p=(V){world(p.x),world(p.y),world(p.z)};
  for (int i=0;i<m->count;i++){
    V q=m->p[i];
    if (q.x!=p.x || q.y!=p.y || q.z!=p.z || dot(m->normal[i],n)<CREASE_COS) continue;
    int same=dot(m->normal[i],n)>1-1e-12;
    int j=m->first[i];
    for (;j>=0;j=incident.v[j].next){
      double cosine=dot(incident.v[j].normal,n);
      if (cosine<CREASE_COS) break;
      if (cosine>1-1e-12) same=1;
    }
    if (j>=0) continue;
    if (!same){
      PUSH(incident,(Incident){n,m->first[i]});
      m->first[i]=incident.n-1;
    }
    return i;
  }
  if (m->count==CORNER_LIMIT) return NONE;
  int i=m->count++;
  m->p[i]=p; m->normal[i]=n; m->first[i]=NONE;
  return i;
}

/* Index the poor faces first. Identical near and far runs share file storage. */
static int assemble(struct Chunk *c,Prim *p,int n,Mesh *m){
  incident.n=0;
  int start=faces.n;
  for (int far=1;far>=0;far--){
    int first=faces.n;
    for (int i=0;i<n;i++){
      Prim *q=p+i;
      if (!q->n || (far ? !q->far : q->layer==2)) continue;
      line=q->line;
      struct Face f={.flags=q->flags,.tex=q->texture};
      for (int j=0;j<4;j++){
        int k=j<q->n ? j : 2;
        int ix=vertex(m,q->p[k],q->normal);
        if (ix<0 || faces.n-first==SHRT_MAX){ faces.n=start; return 0; }
        f.corner[j]=ix;
        f.u[j]=quant(q->u[k],UV,SHRT_MIN,SHRT_MAX,"u texel");
        f.v[j]=quant(q->v[k],UV,SHRT_MIN,SHRT_MAX,"v texel");
      }
      PUSH(faces,f);
    }
    if (far){
      c->poor_corners=m->count;
      c->first_poor=first; c->poor_faces=faces.n-first;
    } else {
      c->corners=m->count;
      c->first_face=first; c->faces=faces.n-first;
      if (c->faces && c->faces==c->poor_faces &&
          !memcmp(faces.v+first,faces.v+start,c->faces*sizeof *faces.v)){
        c->first_face=start; faces.n=first;
      }
    }
  }
  return 1;
}

/* Store offsets only after rounding the centre. Include lamp-only chunks in
 * culling and round the enclosing sphere outwards by construction. */
static void emit(struct Chunk c,Mesh *m,Prim *p,int n){
  int step=1<<c.scale;
  /* Snap origins to the same lattice as corners so neighbouring chunks
   * of the same scale cannot disagree at a shared vertex. */
  c.x=round(c.x/(double)step)*step;
  c.y=round(c.y/(double)step)*step;
  c.z=round(c.z/(double)step)*step;
  V center={c.x,c.y,c.z};
  c.first_corner=corners.n;
  c.first_lamp=lamps.n;
  for (int i=0;i<m->count;i++){
    V v=m->p[i];
    V r={round(v.x/step)*step,round(v.y/step)*step,round(v.z/step)*step};
    r=sub(r,center);
    struct Corner q={.x=r.x/step,.y=r.y/step,.z=r.z/step};
    if (len(r)>c.reach) c.reach=ceil(len(r));
    PUSH(corners,q); PUSH(normals,m->normal[i]);
  }
  for (int i=0;i<n;i++) if (!p[i].n){
    Light l=lights.v[p[i].light];
    V r=sub((V){world(l.p.x),world(l.p.y),world(l.p.z)},center);
    int rgb=((int)l.rgb.x>>4) | (((int)l.rgb.y>>4)<<4) | (((int)l.rgb.z>>4)<<8);
    struct Lamp lamp={r.x,r.y,r.z,rgb,l.size,l.flags};
    if (len(r)+l.size>c.reach) c.reach=ceil(len(r))+l.size;
    PUSH(lamps,lamp); c.lamps++;
  }
  PUSH(chunks,c);
}

/* Adjacent bins own independent runs in the original primitive table.
 * Merge by linking runs, leaving the shadow tree's source ranges intact. */
typedef struct {
  V lo,hi;
  Prim *p;
  int count,style,cost,lamps,first,last,next;
} Bin;
ARRAY(Bin, bins);

/* A failed indexing attempt rolls back its face run. The median gives two
 * strictly smaller children even if all their centres are coincident. */
static void partition(Piece part,Prim *p,int n,int packing){
  line=part.line;
  V lo=p->p[0],hi=lo;
  int nl=0;
  /* A small replacement next to a much larger always-visible surface
   * must not extend that entire surface past the horizon cutoff. */
  V marker_lo={INFINITY,INFINITY,INFINITY},marker_hi=mul(marker_lo,-1);
  for (int i=0;i<n;i++){
    if (!p[i].n) nl++;
    for (int j=0;j<(p[i].n?p[i].n:1);j++){
      lo=lower(lo,p[i].p[j]); hi=upper(hi,p[i].p[j]);
      if (p[i].layer==2){
        marker_lo=lower(marker_lo,p[i].p[j]);
        marker_hi=upper(marker_hi,p[i].p[j]);
      }
    }
  }
  V size=sub(hi,lo),center=mul(add(lo,hi),.5);
  struct Chunk c={.style=part.style,.x=world(center.x),.y=world(center.y),.z=world(center.z)};
  Mesh mesh={.count=0};
  int can_split=part.owner<0 && n>1;
  int start=faces.n;
  if ((can_split && !fits(size,center,nl)) || nl>SHRT_MAX || !assemble(&c,p,n,&mesh)){
    if (!can_split) fail("group cannot fit %d corners and signed short face/lamp counts",CORNER_LIMIT);
    sort_axis=size.x>size.y ? 0 : 1;
    if (size.z>coord(size,sort_axis)) sort_axis=2;
    qsort(p,n,sizeof *p,by_center);
    partition(part,p,n/2,packing);
    partition(part,p+n/2,n-n/2,packing);
    return;
  }
  if (packing && part.owner<0 && c.corners<=CORNER_LIMIT/3){
    faces.n=start;
    Bin bin={lo,hi,p,n,part.style,c.corners,nl,bins.n,bins.n,NONE};
    PUSH(bins,bin);
    return;
  }
  c.scale=grid_scale(size);
  if (c.scale>CORNER_SCALE_MAX || (c.scale && nl))
    fail("indivisible group spans %.2f m, shorten to fit signed %s offsets",len(size),nl?"lamp":"corner");
  if (chunks.n>SHRT_MAX) fail("chunk %d exceeds signed see index",chunks.n);
  if (part.owner>=0){
    if ((size_t)chunks.n>=HIDEABLE) fail("more than %zu named groups fit Scene.hidden",HIDEABLE);
    struct Thing *t=&things.v[part.owner];
    if (t->chunk>=0) fail("second group for thing %d",part.owner);
    t->chunk=chunks.n;
  }
  emit(c,&mesh,p,n);
  PUSH(owners,part.owner);
  PUSH(landmarks,isfinite(marker_lo.x) && len(sub(marker_hi,marker_lo))>40);
}

/* Prefer the tightest enclosing box. Grow pairs in rounds to avoid long
 * strips which cost a whole strip of scenery for a single visible corner.
 * Cost is an upper bound because indexing shares vertices across seams. */
static void pack(void){
  for (int changed=1;changed;){
    changed=0;
    for (int i=0;i<bins.n;i++){
      Bin *a=bins.v+i;
      if (a->first<0) continue;
      int best=NONE;
      double score=INFINITY;
      for (int j=i+1;j<bins.n;j++){
        Bin *b=bins.v+j;
        if (b->first<0 || a->style!=b->style || a->cost+b->cost>CORNER_LIMIT ||
            a->lamps+b->lamps>SHRT_MAX) continue;
        V lo=lower(a->lo,b->lo),hi=upper(a->hi,b->hi),size=sub(hi,lo);
        double d=dot(size,size);
        if (d>=score || d>4*MAX_REACH*MAX_REACH) continue;
        /* Do not couple two unrelated, widely separated objects. */
        V gap=upper((V){0},sub(upper(a->lo,b->lo),lower(a->hi,b->hi)));
        if (len(gap)>fmax(8,len(size)*.2)) continue;
        if (!fits(size,mul(add(lo,hi),.5),a->lamps+b->lamps)) continue;
        best=j;
        score=d;
      }
      if (best<0) continue;
      Bin *b=bins.v+best;
      a->lo=lower(a->lo,b->lo); a->hi=upper(a->hi,b->hi);
      a->cost+=b->cost; a->lamps+=b->lamps;
      bins.v[a->last].next=b->first;
      a->last=b->last;
      b->first=NONE;
      changed=1;
    }
  }
  ARRAY(Prim, joined);
  for (int i=0;i<bins.n;i++){
    Bin *b=bins.v+i;
    if (b->first<0) continue;
    joined.n=0;
    for (int j=b->first;j>=0;j=bins.v[j].next){
      Bin run=bins.v[j];
      for (int k=0;k<run.count;k++) PUSH(joined,run.p[k]);
    }
    Piece part={.owner=NONE,.style=b->style,.line=b->p->line};
    partition(part,joined.v,joined.n,0);
  }
  free(joined.v); free(bins.v);
}

/* Decide far membership before regrouping. A hand-made replacement in one
 * source piece must never suppress an unrelated neighbour's automatic mesh. */
static void make_chunks(void){
  for (int named=1;named>=0;named--) for (int i=0;i<pieces.n;i++){
    Piece part=pieces.v[i];
    if ((part.owner>=0)!=named || !part.count) continue;
    Prim *p=prim.v+part.first;
    int automatic=1;
    for (int j=0;j<part.count;j++) if (p[j].layer==2) automatic=0;
    /* Named gates and films need their always-visible faces even when
     * they are thinner than the automatic cutoff for static scenery. */
    for (int j=0;j<part.count;j++){
      int keep=part.owner>=0 && p[j].layer==1;
      p[j].far=p[j].n && (automatic ? keep || substantial(p+j) : p[j].layer!=0);
    }
    partition(part,p,part.count,1);
  }
  pack();
}
