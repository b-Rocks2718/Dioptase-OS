/* Simplify only the distant mesh, after the bake and the visibility union.
 * Never edit a face in place since both detail levels can share a run.
 * Rebuild the prefix of corners needed by the surviving distant faces. */
#define DETAIL_RANGE 150
#define DETAIL_PIXELS 1.5
#define STRAIGHT_ERROR .02 /* metres at the removed seam */
#define LIGHT_ERROR 6      /* below one 4-bit display step */
#define TEXEL_ERROR (UV/8)
static int joined_quads,thin_faces;
ARRAY(struct Face, packed_faces);
ARRAY(struct Corner, packed_corners);

/* Measure the fraction along a straight outer edge at a removable vertex.
 * Only discard a lighting sample which interpolation can reproduce. */
static double fraction(struct Chunk *c,int a,int b,int d){
  V p=corner_place(c,a),v=sub(corner_place(c,d),p),w=sub(corner_place(c,b),p);
  double vv=dot(v,v);
  if (!vv) return -1;
  double t=dot(v,w)/vv;
  if (t<=0 || t>=1 || len(sub(w,mul(v,t)))>STRAIGHT_ERROR) return -1;
  const struct Corner *q=corners.v+c->first_corner;
  const unsigned char *x=(const unsigned char*)(q+a),*y=(const unsigned char*)(q+b);
  const unsigned char *z=(const unsigned char*)(q+d);
  for (size_t i=offsetof(struct Corner,lamp_r);i<sizeof *q;i++)
    if (fabs(y[i]-(x[i]+t*(z[i]-x[i])))>LIGHT_ERROR) return -1;
  return t;
}

/* The shared edge of A runs from i to i+1. B traverses it in reverse,
 * from j to j+1. Both UV charts must have the same phase along that seam
 * up to a common whole tile, and continue linearly across both outer edges. */
static int continuous(short *out,const short *a,const short *b,int i,int j,double t,double u){
  int shift=a[i]-b[(j+1)%4];
  if (shift%(TILE*UV) || a[(i+1)%4]-b[j]!=shift) return 0;
  int q[]={a[(i+3)%4],b[(j+2)%4]+shift,b[(j+3)%4]+shift,a[(i+2)%4]};
  if (fabs(q[0]+t*(q[1]-q[0])-a[i])>TEXEL_ERROR ||
      fabs(q[3]+u*(q[2]-q[3])-a[(i+1)%4])>TEXEL_ERROR) return 0;
  int lo=q[0],hi=q[0];
  for (int k=1;k<4;k++){
    if (q[k]<lo) lo=q[k];
    if (q[k]>hi) hi=q[k];
  }
  int step=TILE*UV;
  int offset=(int)ceil((hi-SHRT_MAX)/(double)step)*step;
  if (lo-offset<SHRT_MIN) return 0;
  if (lo>=SHRT_MIN && hi<=SHRT_MAX) offset=0;
  for (int k=0;k<4;k++) out[k]=q[k]-offset;
  return 1;
}

/* Recover a single flat quad only across a complete, oppositely wound seam.
 * The outer corners and per-face attributes remain the original samples. */
static int join_pair(struct Chunk *c,struct Face *a,const struct Face *b){
  if (a->tex!=b->tex || a->flags!=b->flags || (a->flags&FACE_FILM) ||
      a->corner[2]==a->corner[3] || b->corner[2]==b->corner[3]) return 0;
  for (int i=0;i<4;i++) for (int j=0;j<4;j++){
    if (a->corner[i]!=b->corner[(j+1)%4] || a->corner[(i+1)%4]!=b->corner[j]) continue;
    struct Face f={.tex=a->tex,.flags=a->flags};
    unsigned char *ix=f.corner;
    ix[0]=a->corner[(i+3)%4]; ix[1]=b->corner[(j+2)%4];
    ix[2]=b->corner[(j+3)%4]; ix[3]=a->corner[(i+2)%4];
    double t=fraction(c,ix[0],a->corner[i],ix[1]);
    double u=fraction(c,ix[3],a->corner[(i+1)%4],ix[2]);
    if (t<0 || u<0) return 0;
    V p=corner_place(c,ix[0]),v=sub(corner_place(c,ix[1]),p);
    V n=unit(cross(v,sub(corner_place(c,ix[3]),p)));
    if (!dot(n,n) || fabs(dot(n,sub(corner_place(c,ix[2]),p)))>STRAIGHT_ERROR) return 0;
    if (!continuous(f.u,a->u,b->u,i,j,t,u) || !continuous(f.v,a->v,b->v,i,j,t,u)) return 0;
    *a=f;
    return 1;
  }
  return 0;
}

/* Bound thickness by perpendicular spread about each edge in world space.
 * Protect the driving surface and any face carrying an active film. */
static int subpixel(struct Chunk *c,const struct Face *f,double distance){
  if (distance<=DETAIL_RANGE || (f->flags&(FACE_ROAD|FACE_FILM))) return 0;
  int n=f->corner[2]==f->corner[3]?3:4;
  V v[4];
  for (int i=0;i<n;i++) v[i]=corner_place(c,f->corner[i]);
  for (int i=0;i<n;i++){
    V d=unit(sub(v[(i+1)%n],v[i]));
    if (!dot(d,d)) continue;
    double width=0;
    for (int k=0;k<n;k++) width=fmax(width,len(cross(d,sub(v[k],v[i]))));
    if (FOCAL*width<DETAIL_PIXELS*distance) return 1;
  }
  return 0;
}

/* Find a lower bound on distance from every possible eye in each group
 * using this poor mesh. Enlarge the sample radius to cover travel between
 * samples, one metre beyond either verge, and five metres above it. */
static double *poor_ranges(void){
  double *ranges=calloc(chunks.n+1,sizeof *ranges);
  if (!ranges) fail("cannot allocate distance table for %d chunks",chunks.n);
  for (int j=0;j<chunks.n;j++) ranges[j]=INFINITY;
  for (int i=0;i<groups.n;i++){
    Stretch t=stretches.v[i];
    struct Edge *e=edges.v+t.edge;
    struct Group g=groups.v[i];
    for (int k=g.count-g.poor;k<g.count;k++){
      int j=see.v[g.first+k];
      struct Chunk c=chunks.v[j];
      V center=mul((V){c.x,c.y,c.z},1./U);
      for (int m=t.begin;m<=t.end && ranges[j]>DETAIL_RANGE;m++){
        struct Sample *s=samples.v+e->first+m;
        double width=fmax(s->left,s->right)/width_scale(e);
        double d=len(sub(place(s),center))-c.reach/(double)U-width-1-5-SAMPLE_M;
        ranges[j]=fmin(ranges[j],d);
      }
    }
  }
  return ranges;
}

/* Pack first use of each corner, visiting the smaller mesh first. */
static void copy_mesh(struct Face *in,int n,int base,int *map,int first){
  for (int i=0;i<n;i++){
    struct Face f=in[i];
    for (int k=0;k<4;k++){
      int ix=f.corner[k];
      if (map[ix]<0){
        map[ix]=packed_corners.n-first;
        PUSH(packed_corners,corners.v[base+ix]);
      }
      f.corner[k]=map[ix];
    }
    PUSH(packed_faces,f);
  }
}

/* A run shared by both levels is copied only if the poor version changes.
 * Face order in the near run and all of its attributes are preserved. */
static void simplify(void){
  double *range=poor_ranges();
  ARRAY(struct Face, work);
  for (int i=0;i<chunks.n;i++){
    struct Chunk *c=chunks.v+i;
    work.n=0;
    for (int j=0;j<c->poor_faces;j++){
      struct Face f=faces.v[c->first_poor+j];
      /* Keep thin moving faces even where a neighbouring wall fills the
       * view. A change of game state can expose the whole gate. */
      if (owners.v[i]<0 && isfinite(range[i]) && subpixel(c,&f,range[i])){ thin_faces++; continue; }
      /* A successful join can expose a new full edge to an earlier quad. */
      for (int k=work.n-1;k>=0;k--){
        if (!join_pair(c,&f,work.v+k)) continue;
        work.v[k]=work.v[--work.n];
        joined_quads++;
        k=work.n;
      }
      PUSH(work,f);
    }
    int map[CORNER_LIMIT],base=c->first_corner,near=c->first_face;
    for (int k=0;k<c->corners;k++) map[k]=NONE;
    c->first_corner=packed_corners.n;
    c->first_poor=packed_faces.n; c->poor_faces=work.n;
    copy_mesh(work.v,work.n,base,map,c->first_corner);
    c->poor_corners=packed_corners.n-c->first_corner;
    if (c->faces && work.n==c->faces && !memcmp(work.v,faces.v+near,work.n*sizeof *work.v)){
      c->first_face=c->first_poor;
    } else {
      c->first_face=packed_faces.n;
      if (c->faces) copy_mesh(faces.v+near,c->faces,base,map,c->first_corner);
    }
    c->corners=packed_corners.n-c->first_corner;
  }
  /* Thin-only meshes may have vanished. Compact their list entries too,
   * retaining lamp-only entries and the original front-to-back order. */
  int out=0;
  for (int i=0;i<groups.n;i++){
    struct Group *g=groups.v+i;
    int first=g->first,near=g->count-g->poor;
    g->first=out;
    for (int k=0;k<g->count;k++){
      int j=see.v[first+k];
      if (k>=near && !chunks.v[j].poor_faces && !chunks.v[j].lamps) continue;
      see.v[out++]=j;
    }
    g->count=out-g->first;
    g->poor=g->count-near;
  }
  see.n=out;
  free(range); free(work.v); free(corners.v); free(faces.v);
  corners.v=packed_corners.v; corners.n=packed_corners.n; corners.cap=packed_corners.cap;
  faces.v=packed_faces.v; faces.n=packed_faces.n; faces.cap=packed_faces.cap;
  printf("poor meshes: %d quad joins, %d subpixel faces omitted\n",joined_quads,thin_faces);
}
