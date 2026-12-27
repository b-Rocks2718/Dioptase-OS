/* Bake daylight and coloured local light separately so the hour can change.
 * Each worker owns complete chunks or road samples. The input tables, tree
 * and ray patterns are immutable. A sequentially consistent counter assigns
 * disjoint outputs and joins publish the completed pass. */
#include <stdatomic.h>
#include <pthread.h>
#define WORKERS 3
#define SKY_RAYS 32
#define DISC_RAYS 4
static atomic_int next_job;
static int job_count;
static void (*job)(int);

/* Drain the current pass, also on the thread which launched it. */
static void *worker(void *unused){
  (void)unused;
  for (int i;(i=atomic_fetch_add(&next_job,1))<job_count;) job(i);
  return NULL;
}

/* A failed creation only reduces concurrency. Never proceed past a failed join. */
static void parallel(int n,void (*fn)(int)){
  pthread_t pool[WORKERS-1];
  int count=0;
  next_job=0; job_count=n; job=fn;
  while (count<WORKERS-1 && !pthread_create(pool+count,NULL,worker,NULL)) count++;
  worker(NULL);
  for (int i=0;i<count;i++){
    int error=pthread_join(pool[i],NULL);
    if (error) fail("joining compiler worker %d: %s",i,strerror(error));
  }
}

/* Stable tangent frame for a disc or hemisphere around n. */
static V tangent(V n){
  return unit(cross(fabs(n.x)<.8?(V){1,0,0}:(V){0,1,0},n));
}
static V sky_pattern[SKY_RAYS],discs[2][DISC_RAYS];

/* Uniform area on the tangent disc projects to a cosine-weighted hemisphere.
 * The small suns use four rays half a degree either side of the centre. */
static void patterns(void){
  for (int i=0;i<SKY_RAYS;i++){
    double r=sqrt((i+.5)/SKY_RAYS),a=i*PI*(3-sqrt(5));
    sky_pattern[i]=(V){r*cos(a),r*sin(a),sqrt(1-r*r)};
  }
  for (int j=0;j<2;j++){
    V a=tangent(sun[j]),b=cross(sun[j],a);
    for (int i=0;i<DISC_RAYS;i++){
      double angle=i*2*PI/DISC_RAYS;
      V side=add(mul(a,cos(angle)),mul(b,sin(angle)));
      discs[j][i]=unit(add(sun[j],mul(side,tan(.5*PI/180))));
    }
  }
}

/* Saturate positive linear light after summation, keeping dim contributions. */
static unsigned char channel(double x){return (unsigned char)round(fmin(255,fmax(0,x)));}

/* The white reference is 128 at one metre. A softened inverse square is
 * multiplied by a squared window, normalised at one metre for reach > 1. */
static V direct(V p,V n,int style){
  V total={0};
  const double r=.15/sqrt(3.);
  const V ball[4]={{r,r,r},{-r,-r,r},{-r,r,-r},{r,-r,-r}};
  for (int i=0;i<lights.n;i++){
    const Light *l=lights.v+i;
    if ((style>=0 && l->style!=style) || l->power==0) continue;
    V d=sub(l->p,p);
    double d2=dot(d,d),r2=l->reach*l->reach;
    if (d2>=r2 || d2==0) continue;
    double cosine=dot(d,n)/sqrt(d2);
    if (cosine<=0) continue;
    double window=(r2-d2)/(r2>1 ? r2-1 : r2);
    double power=l->power*2/(1+d2)*window*window*cosine;
    if (!fast){
      int lit=0;
      V bias=mul(n,.018);
      for (int j=0;j<4;j++)
        lit+=open_ray(add(p,bias),add(sub(d,bias),ball[j]),.999);
      power*=lit*.25;
    }
    total=add(total,mul(l->rgb,power*(128./255)));
  }
  return total;
}

/* Only directions above the world horizon can see sky, even on a loop. */
static void shade(struct Corner *q,V p,V n,int style){
  V lamps_here=direct(p,n,style);
  q->lamp_r=channel(lamps_here.x); q->lamp_g=channel(lamps_here.y); q->lamp_b=channel(lamps_here.z);
  p=add(p,mul(n,.018));
  if (fast) q->sky=channel(255*(1+n.z)*.5);
  else {
    V a=tangent(n),b=cross(n,a);
    int visible=0;
    for (int j=0;j<SKY_RAYS;j++){
      V v=sky_pattern[j];
      V d=add(mul(n,v.z),add(mul(a,v.x),mul(b,v.y)));
      if (d.z>0 && open_ray(p,d,1e6)) visible++;
    }
    q->sky=channel(255.*visible/SKY_RAYS);
  }
  for (int j=0;j<2;j++){
    double cosine=dot(n,sun[j]);
    int lit=0;
    if (sun[j].z>=0 && cosine>0){
      for (int k=0;k<DISC_RAYS;k++) lit+=fast || open_ray(p,discs[j][k],1e6);
    }
    unsigned char value=channel(255.*cosine*lit/DISC_RAYS);
    if (j) q->dawn=value;
    else q->dusk=value;
  }
}

/* Global positions permit continuity at a split chunk or a material seam. */
static V corner_place(const struct Chunk *c,int i){
  const struct Corner *q=corners.v+c->first_corner+i;
  int step=1<<c->scale;
  return mul((V){c->x+q->x*step,c->y+q->y*step,c->z+q->z*step},1./U);
}

/* Coincident corners on different chunks are linked only while smoothing. */
typedef struct { V p; int id; } Join;

/* Sort on the exact 1/256 metre lattice. */
static int join_order(const void *a,const void *b){
  const Join *p=a,*q=b;
  for (int k=0;k<3;k++){
    double d=coord(p->p,k)-coord(q->p,k);
    if (d) return d>0 ? 1 : -1;
  }
  return p->id-q->id;
}

/* Add areas once per near face. Keep far substitutes from tilting the
 * normals of road corners, and honour a hard crease across chunk borders. */
static void smooth(void){
  if (!corners.n) return;
  Join *order=malloc(corners.n*sizeof *order);
  V *sum=calloc(corners.n,sizeof *sum);
  if (!order || !sum) fail("cannot reserve normal data for %d corners",corners.n);
  for (int i=0;i<chunks.n;i++){
    struct Chunk *c=chunks.v+i;
    Join *v=order+c->first_corner;
    for (int j=0;j<c->corners;j++) v[j]=(Join){corner_place(c,j),c->first_corner+j};
    for (int j=0;j<c->faces;j++){
      unsigned char *ix=faces.v[c->first_face+j].corner;
      V a=sub(v[ix[3]].p,v[ix[1]].p),b=sub(v[ix[2]].p,v[ix[0]].p);
      V normal=cross(a,b);
      for (int k=0;k<(ix[2]==ix[3]?3:4);k++){
        int id=v[ix[k]].id;
        sum[id]=add(sum[id],normal);
      }
    }
  }
  qsort(order,corners.n,sizeof *order,join_order);
  for (int i=0,end;i<corners.n;i=end){
    for (end=i+1;end<corners.n && !len(sub(order[end].p,order[i].p));end++);
    for (int j=i;j<end;j++){
      int id=order[j].id;
      V normal={0};
      for (int k=i;k<end;k++){
        V other=sum[order[k].id];
        if (dot(normals.v[id],other)>=CREASE_COS*len(other)) normal=add(normal,other);
      }
      if (len(normal)>0) normals.v[id]=unit(normal);
    }
  }
  free(order); free(sum);
}

#define BURIED 1.5                   /* metres that ground lies under a bank at most */
#define EARTHLIGHT 40                /* of 255: open land is never black, however much stands around it */
#define HANGS 9.                     /* metres of air under a deck that gets as much from the land below */

/* A sample measures the light of the lamps at the road centre, all styles at full power. The sky is not
 * part of it: how bright that is depends on the hour, and the game adds it. */
static void bake_job(int i){
  if (i<chunks.n){
    struct Chunk *c=chunks.v+i;
    /* Quartered hills and roadside strips overlap. Identify their corners
     * before casting rays so a tunnel wall cannot borrow daylight outside. */
    unsigned char bank[CORNER_LIMIT + 1]={0};
    /* The middle of all faces that meet in a corner, times how many they are. */
    static _Thread_local V middle[CORNER_LIMIT + 1];
    static _Thread_local int meet[CORNER_LIMIT + 1];
    memset(middle,0,sizeof middle);
    memset(meet,0,sizeof meet);
    for (int side=0;side<2;side++){
      int count=side ? c->poor_faces : c->faces;
      int first=side ? c->first_poor : c->first_face;
      for (int k=0;k<count;k++){
        struct Face *f=faces.v+first+k;
        V m={0};
        for (int t=0;t<4;t++) m=add(m,mul(corner_place(c,f->corner[t]),.25));
        for (int t=0;t<4;t++){
          middle[f->corner[t]]=add(middle[f->corner[t]],m);
          meet[f->corner[t]]++;
        }
      }
    }
    for (int side=0;side<2;side++){
      int count=side ? c->poor_faces : c->faces;
      int first=side ? c->first_poor : c->first_face;
      for (int k=0;k<count;k++){
        struct Face *f=faces.v+first+k;
        int texture=tex.v[f->tex];
        if (texture<0 || (f->flags & (FACE_ROAD|FACE_GLOW))) continue;
        const char *material=names.v+texture;
        if (!strcmp(material,"rock") || !strcmp(material,"rock_black") || !strcmp(material,"grass") ||
            !strcmp(material,"grass_dry") || !strcmp(material,"sand") || !strcmp(material,"snow_field") ||
            !strcmp(material,"ice_wall") || !strcmp(material,"salt"))
          for (int t=0;t<4;t++) bank[f->corner[t]]=1;
      }
    }
    for (int j=0;j<c->corners;j++){
      int id=c->first_corner+j;
      struct Corner *q=corners.v+id;
      V p=corner_place(c,j),n=normals.v[id];
      shade(q,p,n,c->style);
      /* Large pieces of ground dip a little way under the bank of a road or its paving. A corner that is
       * buried there would darken the part that one sees: it takes the light over what covers it. */
      if (!fast && q->sky<90 && n.z>.15){
        struct Corner over=*q;
        V higher=p;
        higher.z+=BURIED;
        shade(&over,higher,n,c->style);
        if (over.sky>q->sky+40) *q=over;
      }
      /* A pier stands with its foot in the ground and its head in the deck: both ends of its faces are dark, and all
       * that lies between them would be, too. Such a corner takes the light that falls a little further in. */
      if (!fast && !bank[j] && q->sky<30 && fabs(n.z)<.5 && meet[j]){
        V in=sub(mul(middle[j],1./meet[j]),p);
        for (int k=1;k<=2;k++){
          struct Corner over=*q;
          shade(&over,add(p,mul(in,.2*k)),n,c->style);
          if (over.sky>q->sky+40){
            q->sky=over.sky;
            q->dawn=over.dawn;
            q->dusk=over.dusk;
            break;
          }
        }
      }
      /* The underside of a bridge gets what the land or the sea far below sends back; a ceiling does not. */
      if (!fast && !bank[j] && n.z<-.5 && q->sky<EARTHLIGHT && open_ray(add(p,mul(n,.018)),n,HANGS)) q->sky=EARTHLIGHT;
      /* On a steep cutting, going up remains in solid rock. Look outwards
       * instead. Only replace sky and sunlight, never move a lamp nearer. */
      if (!fast && bank[j] && q->sky<48){
        for (double step=BURIED;step<=4*BURIED;step*=2){
          struct Corner over=*q;
          shade(&over,add(p,mul(n,step)),n,c->style);
          if (over.sky>q->sky+40){
            q->sky=over.sky;
            q->dawn=over.dawn;
            q->dusk=over.dusk;
            break;
          }
        }
      }
    }
    if (!fast)
      for (int j=0;j<c->corners;j++)
        if (bank[j] && corners.v[c->first_corner+j].sky<EARTHLIGHT) corners.v[c->first_corner+j].sky=EARTHLIGHT;
    /* Only the visible portion of a very deep overlap needs light.
     * At a buried tip share a third of the open sky of the same face.
     * Read a snapshot so tessellation order cannot spread light further. */
    if (!fast){
      unsigned char sky[CORNER_LIMIT + 1];
      struct Corner *v=corners.v+c->first_corner;
      for (int j=0;j<c->corners;j++) sky[j]=v[j].sky;
      for (int side=0;side<2;side++){
        int count=side ? c->poor_faces : c->faces;
        int first=side ? c->first_poor : c->first_face;
        for (int j=0;j<count;j++){
          unsigned char *ix=faces.v[first+j].corner;
          int best=0;
          for (int k=0;k<4;k++) if (sky[ix[k]]>best) best=sky[ix[k]];
          for (int k=0;k<4;k++){
            int t=ix[k];
            if (bank[t] && best>=85 && v[t].sky<best/3) v[t].sky=best/3;
          }
        }
      }
    }
  } else {
    struct Sample *s=samples.v+i-chunks.n;
    struct Corner q={0};
    int count=s->curl?4:1;
    double light=0;
    int scale=U;
    if (s->curl){
      for (int k=0;k<edges.n;k++){
        struct Edge *e=edges.v+k;
        if (i-chunks.n>=e->first && i-chunks.n<e->first+e->count){ scale=width_scale(e); break; }
      }
    }
    /* A pipe has one brightness byte. Sample the floor, both walls and
     * crown, using the inward normal at each position on the arc. */
    for (int k=0;k<count;k++){
      double x=k==0 ? 0 : k==1 ? -s->left/(2.*scale) : k==2 ? s->right/(2.*scale) : s->right/(double)scale;
      V p=section_point(s,x,0),up=sub(section_point(s,x,1),p);
      shade(&q,p,up,NONE);
      light+=2*(.2126*q.lamp_r+.7152*q.lamp_g+.0722*q.lamp_b);
    }
    s->light=channel(light/count);
  }
}

/* Where two pavings overlap a single sample may lie in the shadow of the other one: take the middle of
 * three neighbours, so that a car does not go dark for a sixteenth of a second. */
static void steady(void){
  for (int k=0;k<edges.n;k++){
    struct Edge *e=edges.v+k;
    int before=samples.v[e->first].light;
    for (int i=1;i+1<e->count;i++){
      struct Sample *s=samples.v+e->first+i;
      int a=before,b=s->light,c=s[1].light;
      before=b;
      s->light=(unsigned char)(a>b ? (b>c ? b : a>c ? c : a) : (a>c ? a : b>c ? c : b));
    }
  }
}

/* Release the shadow index before allocating the visibility workspace. */
static void bake(void){
  if (!fast) build_tree();
  patterns();
  smooth();
  parallel(chunks.n+samples.n,bake_job);
  free(tree.v); free(triangles.v); free(prim.v); free(normals.v);
  steady();
}
