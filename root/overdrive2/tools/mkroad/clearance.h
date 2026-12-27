/* A road needs three clear metres even when a hillside crosses it between
 * samples. Reuse the shadow tree builder for a temporary index of detailed
 * paving. Intersect in plan using the exact rounded vertices, then clip
 * to the open vertical interval. Overpasses above it remain legal. */
#define CLEARANCE_M 3
#define MAX_CLIPPED 8 /* triangle plus at most one vertex for each of five planes */

/* Keep positive distances. The intersection point belongs to both sides. */
static int clip_positive(V *p,int n,V normal,double offset){
  V out[MAX_CLIPPED];
  int count=0;
  V a=p[n-1];
  double da=dot(a,normal)+offset;
  for (int i=0;i<n;i++){
    V b=p[i];
    double db=dot(b,normal)+offset;
    if ((da>0)!=(db>0)) out[count++]=add(a,mul(sub(b,a),da/(da-db)));
    if (db>0) out[count++]=b;
    a=b; da=db;
  }
  memcpy(p,out,count*sizeof *p);
  return count;
}

/* Local coordinates keep the half-plane tests accurate on long roads. */
static int obstructs(Triangle road,V *tri,V *where){
  V n=cross(road.a,road.b);
  if (!n.z) return 0;
  V p[MAX_CLIPPED],q[3]={{0},road.a,road.b};
  for (int i=0;i<3;i++) p[i]=sub(tri[i],road.p);
  int count=3;
  for (int i=0;i<3;i++){
    V d=sub(q[(i+1)%3],q[i]);
    V inward=mul((V){-d.y,d.x,0},n.z>0 ? 1 : -1);
    count=clip_positive(p,count,inward,-dot(inward,q[i]));
    if (count<3) return 0;
  }
  n=mul(n,1/n.z);
  count=clip_positive(p,count,n,0);
  if (count<3) return 0;
  count=clip_positive(p,count,mul(n,-1),CLEARANCE_M);
  if (count<3) return 0;
  double area=0;
  V centre={0};
  for (int i=0;i<count;i++){
    area+=cross(p[i],p[(i+1)%count]).z;
    centre=add(centre,p[i]);
  }
  *where=add(road.p,mul(centre,1./count));
  return fabs(area)*U*U>=1;
}

/* The tree holds road triangles, so search down from terrain by three metres. */
static int above_road(int id,V *p,V lo,V hi,V *where){
  Node b=tree.v[id];
  if (lo.x>=b.hi.x || lo.y>=b.hi.y || lo.z>=b.hi.z ||
      hi.x<=b.lo.x || hi.y<=b.lo.y || hi.z<=b.lo.z) return 0;
  if (!b.n) return above_road(b.left,p,lo,hi,where) || above_road(b.right,p,lo,hi,where);
  for (int i=b.first;i<b.first+b.n;i++) if (obstructs(triangles.v[i],p,where)) return 1;
  return 0;
}

/* Attach a station to each bad terrain face. A single road cutting
 * through a hillside can need repairs at both ends of the same bend. */
static void obstruction(V p,int chunk,int face,const char *name){
  double best=INFINITY;
  int edge=0,sample_id=0;
  for (int i=0;i<edges.n;i++){
    struct Edge e=edges.v[i];
    for (int k=0;k<e.count;k++){
      double d=len(sub(place(samples.v+e.first+k),p));
      if (d<best){ best=d; edge=i; sample_id=k; }
    }
  }
  line=sample_lines.v[edges.v[edge].first+sample_id];
  fprintf(stderr,"%s:%d: terrain %s in chunk %d face %d over edge %d %s near %d m at (%.2f, %.2f, %.2f), keep %d m clear\n",
          source,line,name,chunk,face,edge,edge_name(edge),sample_id*SAMPLE_M,p.x,p.y,p.z,CLEARANCE_M);
}

/* Build and consume the temporary tree before any lighting worker starts.
 * Reset both counts so the shadow pass can reuse the storage. */
static void clearance(void){
  /* Limit the expensive nearest-station search on badly broken input. */
  const int details=32;
  int errors=0;
  for (int pass=0;pass<2;pass++){
    for (int i=0;i<chunks.n;i++){
      struct Chunk *c=chunks.v+i;
      for (int j=c->first_face;j<c->first_face+c->faces;j++){
        struct Face f=faces.v[j];
        if (!!(f.flags&FACE_ROAD)==pass) continue;
        int off=tex.v[f.tex];
        const char *name=off<0?"":names.v+off;
        if (pass && strcmp(name,"rock") && strcmp(name,"rock_wet") &&
            strcmp(name,"grass") && strcmp(name,"grass_dry") && strcmp(name,"sand")) continue;
        for (int k=2;k<=3;k++){
          if (k==3 && f.corner[2]==f.corner[3]) break;
          V p[]={corner_place(c,f.corner[0]),corner_place(c,f.corner[k-1]),corner_place(c,f.corner[k])};
          if (!pass){
            Triangle t={p[0],sub(p[1],p[0]),sub(p[2],p[0]),mul(add(p[0],add(p[1],p[2])),1./3),0,0};
            PUSH(triangles,t);
          } else {
            V lo=lower(p[0],lower(p[1],p[2])),hi=upper(p[0],upper(p[1],p[2])),where;
            lo.z-=CLEARANCE_M;
            if (above_road(0,p,lo,hi,&where)){
              if (errors<details) obstruction(where,i,j,name);
              errors++;
              break; /* Both triangles name the same offending face. */
            }
          }
        }
      }
    }
    if (!pass){
      if (!triangles.n) return;
      branch(0,triangles.n);
    }
  }
  if (errors) fail("terrain clearance failed for %d face%s (reported %d)",
                   errors,errors==1?"":"s",errors<details?errors:details);
  triangles.n=tree.n=0;
}
