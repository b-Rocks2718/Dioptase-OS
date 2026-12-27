/* A static tree of opaque triangles for lamp, sun and sky rays. Never cast a
 * permanent shadow from a moving group, a cut-out or a distant substitute.
 * Nodes and triangle ranges become immutable before workers start. */
/* The lane audit uses face and corner to sample the original texture. */
typedef struct { V p,a,b,mid; int face,corner; } Triangle;
/* Interior boxes have children, leaves a contiguous range of triangles. */
typedef struct { V lo,hi; int first,n,left,right; } Node;
ARRAY(Triangle, triangles);
ARRAY(Node, tree);

/* Assign each triangle to exactly one side of the longest centroid axis. */
static int triangle_order(const void *a,const void *b){
  const Triangle *p=a,*q=b;
  double d=coord(p->mid,sort_axis)-coord(q->mid,sort_axis);
  return (d>0)-(d<0);
}

/* Median splits bound recursion even for a street of identical boxes. */
static int branch(int first,int n){
  int id=tree.n;
  Triangle *t=triangles.v+first;
  Node box={.first=first,.n=n,.lo=t->p,.hi=t->p};
  V l=t->mid,h=l;
  for (int i=0;i<n;i++){
    V p=t[i].p,a=add(p,t[i].a),b=add(p,t[i].b);
    box.lo=lower(box.lo,lower(p,lower(a,b)));
    box.hi=upper(box.hi,upper(p,upper(a,b)));
    l=lower(l,t[i].mid); h=upper(h,t[i].mid);
  }
  PUSH(tree,box);
  if (n>8){
    V size=sub(h,l);
    sort_axis=size.x>size.y ? 0 : 1;
    if (size.z>coord(size,sort_axis)) sort_axis=2;
    qsort(t,n,sizeof *t,triangle_order);
    box.left=branch(first,n/2);
    box.right=branch(first+n/2,n-n/2);
    box.n=0;
    tree.v[id]=box;
  }
  return id;
}

/* Use the same diagonal as the renderer, including on twisted road quads. */
static void build_tree(void){
  for (int i=0;i<pieces.n;i++){
    Piece part=pieces.v[i];
    if (part.owner>=0) continue;
    for (int j=0;j<part.count;j++){
      Prim *p=prim.v+part.first+j;
      if (p->layer==2 || (p->flags&(FACE_CLEAR|FACE_OLD))) continue;
      for (int k=2;k<p->n;k++){
        Triangle t={.p=p->p[0],.a=sub(p->p[k-1],p->p[0]),.b=sub(p->p[k],p->p[0])};
        t.mid=add(t.p,mul(add(t.a,t.b),1./3));
        PUSH(triangles,t);
      }
    }
  }
  if (triangles.n) branch(0,triangles.n);
}

/* Intersect the finite ray against three slabs, then test both sides of
 * each leaf triangle using barycentric coordinates. Stop at the first hit. */
static int hits(int id,V p,V d,V inv,double limit){
  const Node *b=tree.v+id;
  double enter=0,leave=limit;
  for (int k=0;k<3;k++){
    double x=coord(p,k),v=coord(inv,k);
    double a=(coord(b->lo,k)-x)*v,c=(coord(b->hi,k)-x)*v;
    if (v<0){double temp=a; a=c; c=temp;}
    if (a>enter) enter=a;
    if (c<leave) leave=c;
    if (enter>leave) return 0;
  }
  if (!b->n) return hits(b->left,p,d,inv,limit) || hits(b->right,p,d,inv,limit);
  for (int i=0;i<b->n;i++){
    const Triangle *t=triangles.v+b->first+i;
    V h=cross(d,t->b),s=sub(p,t->p);
    double det=dot(t->a,h);
    if (fabs(det)<1e-10) continue;
    double u=dot(s,h)/det;
    if (u<0 || u>1) continue;
    V q=cross(s,t->a);
    double v=dot(d,q)/det;
    if (v<0 || v+u>1) continue;
    double dist=dot(t->b,q)/det;
    if (dist>.001 && dist<limit) return 1;
  }
  return 0;
}

/* A large finite reciprocal also handles origins on axis-aligned slabs. */
static int open_ray(V p,V d,double limit){
  V inv={d.x?1/d.x:1e30,d.y?1/d.y:1e30,d.z?1/d.z:1e30};
  return !tree.n || !hits(0,p,d,inv,limit);
}
