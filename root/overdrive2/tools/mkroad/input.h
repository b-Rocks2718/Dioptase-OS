/* One line per record. A first pass indexes declarations so links, blocks,
 * textures and moving groups may refer forward without retaining raw text. */
static char buffer[8192], *record, *token;
static int field;
/* Optional world-specific distances in whole metres, zero if absent.
 * The raw file can narrow the ordinary 1200 m horizon without changing
 * the mapped format or the distance used for shadow rays. */
#define RANGE 1200
static int visibility_metres,rich_metres;
ARRAY(int, edge_lines);
ARRAY(int, sample_lines);
ARRAY(int, tex_lines);
ARRAY(unsigned char, terrain_map);
/* Source position and exit slot of a link whose samples may follow. */
typedef struct { int edge,end,slot,line; } Exit;
ARRAY(Exit, exits);

static char *comment,*region_label;

/* Keep a diagnostic label outside the serialized name table. */
static char *label(const char *s){
  char *copy=malloc(strlen(s)+1);
  if (!copy) fail("cannot copy raw diagnostic tag");
  return strcpy(copy,s);
}

/* Strip comments before splitting, including comments adjacent to a number. */
static int next(FILE *f){
  while (fgets(buffer,sizeof buffer,f)){
    line++;
    if (!strchr(buffer,'\n') && !feof(f)) fail("record exceeds %zu bytes",sizeof buffer-1);
    comment=strchr(buffer,'#');
    if (comment){
      *comment++=0;
      comment+=strspn(comment," \t");
      comment[strcspn(comment,"\r\n")]=0;
    }
    if ((record=strtok(buffer," \r\n\t"))){
      field=0;
      token=strtok(NULL," \r\n\t");
      return 1;
    }
  }
  if (ferror(f)) fail("reading input: %s",strerror(errno));
  return 0;
}

/* Advance once, keeping the field index for malformed-number reports. */
static char *word(void){
  char *s=token;
  field++;
  if (!s) fail("%s: missing field %d",record,field);
  token=strtok(NULL," \r\n\t");
  return s;
}

/* Reject trailing junk and nonfinite values before doing any geometry. */
static double number(void){
  char *s=word(), *end;
  double x=strtod(s,&end);
  if (*end || !isfinite(x)) fail("%s field %d: expected finite number, got '%s'",record,field,s);
  return x;
}

/* Integer fields include masks, counts, and enum values. */
static int integer(int lo,int hi){
  char *s=word(), *end;
  long n=strtol(s,&end, strncmp(s,"0x",2)==0 ? 16 : 10);
  if (*end || n<lo || n>hi) fail("%s field %d: expected integer %d..%d, got '%s'",record,field,lo,hi,s);
  return n;
}

/* A local length in signed file units. */
static int local(int minimum){return quant(number(),U,minimum,SHRT_MAX,record);}
/* Game coordinates also have to fit in signed 16.16. */
static int world(double x){return quant(x,U,INT_MIN/256,INT_MAX/256,"world position");}
/* Unscaled triples are used for places and directions. */
static V triple(void){
  V v;
  v.x=number(); v.y=number(); v.z=number();
  return v;
}

/* Store strings by offset. Appending a name can move the entire array. */
static int name(char *s){
  if (!strcmp(s,"-")) return NONE;
  int at=names.n;
  do { PUSH(names,*s); } while (*s++);
  return at;
}

/* The three namespaces are independent and numbered in declaration order. */
enum Category { ROAD, PICTURE, OBJECT };
/* Find a symbol's name offset in the appropriate file table. */
static int symbol(enum Category k,int i){
  return k==ROAD ? edges.v[i].name : k==PICTURE ? tex.v[i] : things.v[i].name;
}
/* Prefer literal names so even a numbered route can be addressed by name. */
static int find(enum Category k,char *s,int declaring){
  int n=k==ROAD ? edges.n : k==PICTURE ? tex.n : things.n;
  const char *kind=k==ROAD ? "edge" : k==PICTURE ? "texture" : "thing";
  for (int i=0;i<n;i++){
    int off=symbol(k,i);
    if (off>=0 && !strcmp(names.v+off,s)){
      if (declaring) fail("duplicate %s name '%s'",kind,s);
      return i;
    }
  }
  if (declaring) return name(s);
  char *end;
  long i=strtol(s,&end,10);
  if (!*end && i>=0 && i<n) return i;
  fail("%s field %d: unknown %s '%s' (%d declared)",record,field,kind,s,n);
}

/* Collect names only. The second pass fills the other fields in place. */
static void declarations(FILE *f){
  while (next(f)){
    if (!strcmp(record,"edge")){
      if (edges.n>=SHRT_MAX) fail("edge index exceeds short range");
      struct Edge e={.name=find(ROAD,word(),1)};
      for (int j=0;j<2;j++) for (int k=0;k<LINKS;k++) e.link[j][k].edge=NONE;
      PUSH(edges,e); PUSH(edge_lines,line);
    } else if (!strcmp(record,"thing")){
      if (things.n>=SHRT_MAX) fail("thing index exceeds short range");
      word();
      struct Thing t={.name=find(OBJECT,word(),1),.chunk=NONE};
      PUSH(things,t);
    } else if (!strcmp(record,"tex")){
      if (tex.n>=TEXTURES_MAX) fail("more than %d textures",TEXTURES_MAX);
      int off=find(PICTURE,word(),1);
      if (off<0) fail("tex requires a picture name, got '-'");
      PUSH(tex,off); PUSH(tex_lines,line);
    }
  }
  if (!edges.n) fail("expected at least one edge");
  rewind(f);
  line=0;
}

/* The lateral coordinate is signed arc length. Elevation is measured along
 * the rotated normal, so a camera near the roof of a pipe hangs down. */
static V section_point(const struct Sample *s,double x,double h){
  V up=axis(s->up),right=cross(axis(s->ahead),up);
  double k=s->curl/(double)DIR_ONE;
  double dx=x,dz=h;
  if (k){
    double a=k*x;
    dx=sin(a)*(1/k-h);
    dz=(1-cos(a))/k+cos(a)*h;
  }
  return add(place(s),add(mul(right,dx),mul(up,dz)));
}

/* Include every extremum of each arc coordinate, not just the road lips.
 * A full pipe has identical lips and a nonzero footprint between them. */
static void section_bounds(struct Sample *s,int scale){
  double a=-s->left/(double)scale,b=s->right/(double)scale,k=s->curl/(double)DIR_ONE;
  V l=section_point(s,a,0),r=section_point(s,b,0);
  V u=axis(s->up),v=cross(axis(s->ahead),u);
  for (int j=0;j<3;j++){
    V low=lower(l,r),high=upper(l,r);
    if (k){
      double start=atan2(-coord(v,j),coord(u,j));
      for (int n=-2;n<=2;n++){
        double x=(start+PI*n)/k;
        if (x<=a || x>=b) continue;
        V p=section_point(s,x,0);
        low=lower(low,p); high=upper(high,p);
      }
    }
    int lo=world(coord(low,j)),hi=world(coord(high,j));
    if (!samples.n || lo<head.lo[j]) head.lo[j]=lo;
    if (!samples.n || hi>head.hi[j]) head.hi[j]=hi;
  }
}

/* Retain positive half-widths, including them in the map's bounds. */
static void sample(struct Edge *edge){
  int scale=width_scale(edge);
  V p=triple(), a=unit(triple()), u=unit(triple());
  if (len(a)<.99 || len(u)<.99 || fabs(dot(a,u))>.01)
    fail("s: expected perpendicular nonzero ahead and up (dot %.5g)",dot(a,u));
  u=unit(sub(u,mul(a,dot(a,u))));
  struct Sample s={.x=world(p.x),.y=world(p.y),.z=world(p.z)};
  s.left=quant(number(),scale,1,SHRT_MAX,"left width");
  s.right=quant(number(),scale,1,SHRT_MAX,"right width");
  s.ground=integer(0,GROUND_GRASS);
  s.side_left=integer(0,SIDE_WATER); s.side_right=integer(0,SIDE_WATER);
  s.lanes=integer(0,255); s.room=integer(0,ROOM_SEA);
  if (token) s.curl=quant(number(),DIR_ONE,SHRT_MIN,SHRT_MAX,"curl");
  double rate=fabs(s.curl/(double)DIR_ONE);
  double left=s.left/(double)scale,right=s.right/(double)scale;
  if ((edge->flags&EDGE_PIPE) &&
      (!rate || fabs(left-PI/rate)>.05 || fabs(right-PI/rate)>.05))
    fail("s: EDGE_PIPE requires two half circumferences, got %.3f/%.3f m at curl %.7g",left,right,rate);
  if (rate && fmax(left,right)>PI/rate+.05)
    fail("s: curl %.7g wraps a side past half circumference %.3f m",rate,PI/rate);
  for (int k=0;k<3;k++){
    s.ahead[k]=round(coord(a,k)*DIR_ONE); s.up[k]=round(coord(u,k)*DIR_ONE);
  }
  section_bounds(&s,scale);
  PUSH(samples,s); PUSH(sample_lines,line);
}

/* road_cross adds shift in the departing frame and then reverses if needed. */
static void link_record(void){
  int from=find(ROAD,word(),0);
  struct Edge *e=edges.v+from;
  int end=integer(0,1), i=0;
  while (i<LINKS && e->link[end][i].edge>=0) i++;
  if (i==LINKS) fail("link: end %d already has %d exits",end,LINKS);
  struct EdgeLink *l=&e->link[end][i];
  l->edge=find(ROAD,word(),0); l->into=integer(0,1);
  l->turned=end==l->into;
  PUSH(exits,(Exit){from,end,i,line});
  l->from=local(SHRT_MIN); l->to=local(SHRT_MIN); l->shift=local(SHRT_MIN);
  if (l->to<l->from) fail("link: FROM %g exceeds TO %g",l->from/(double)U,l->to/(double)U);
}

/* Face winding is clockwise from the front, hence the reversed cross. */
static void face_record(Piece *piece){
  Prim p={.line=line};
  p.texture=find(PICTURE,word(),0); p.flags=integer(0,FACE_CLEAR|FACE_BOTH|FACE_GLOW|FACE_WET|FACE_ROAD|FACE_FILM|FACE_OLD|FACE_WINDOWS);
  p.layer=integer(0,2); p.n=integer(3,4);
  for (int i=0;i<p.n;i++){
    p.p[i]=triple(); p.u[i]=number(); p.v[i]=number();
    for (int k=0;k<3;k++) world(coord(p.p[i],k));
    p.mid=add(p.mid,mul(p.p[i],1./p.n));
  }
  p.normal=unit(cross(sub(p.p[p.n-1],p.p[1]),sub(p.p[2],p.p[0])));
  if (len(p.normal)<.99) fail("f: %d vertices enclose no area",p.n);
  PUSH(prim,p); piece->count++;
}

/* The invisible form affects the bake but consumes no chunk lamp slot. */
static void light_record(Piece *piece,int visible){
  Light l={.p=triple(),.style=piece->style};
  l.rgb.x=integer(0,255); l.rgb.y=integer(0,255); l.rgb.z=integer(0,255);
  for (int k=0;k<3;k++) world(coord(l.p,k));
  if (visible){
    l.size=local(0); l.flags=integer(0,LAMP_BLINKS|LAMP_ANSWERS|LAMP_ROW);
    Prim p={.mid=l.p,.p={l.p},.light=lights.n,.line=line};
    PUSH(prim,p); piece->count++;
  }
  l.reach=number(); l.power=number();
  if (l.reach<0 || l.power<0) fail("%s: negative reach %g or power %g",record,l.reach,l.power);
  PUSH(lights,l);
}

/* Keep targets as strings. A target can refer outside this region. */
static void thing_record(struct Thing *t){
  t->kind=integer(0,SHRT_MAX); word(); t->target=name(word());
  char *s=word();
  t->edge=!strcmp(s,"-1") ? NONE : find(ROAD,s,0);
  t->along=world(number()); t->across=local(SHRT_MIN); t->over=local(SHRT_MIN);
  t->x=world(number()); t->y=world(number()); t->z=world(number());
  t->yaw=(int)round(remainder(number(),360.)*THING_TURN/360.) & (THING_TURN-1);
  for (int i=0;i<8;i++) t->p[i]=integer(SHRT_MIN,SHRT_MAX);
}

/* A block can name a thing independently of its drawing group. */
static void block_record(void){
  struct Block b={.edge=find(ROAD,word(),0)};
  b.kind=integer(0,BLOCK_LIGHT); b.along=world(number()); b.half=local(0);
  b.across=local(SHRT_MIN); b.wide=local(0); b.low=local(SHRT_MIN); b.high=local(SHRT_MIN);
  if (b.low>b.high) fail("block: LOW %g exceeds HIGH %g",b.low/(double)U,b.high/(double)U);
  char *s=word();
  b.thing=!strcmp(s,"-") ? NONE : find(OBJECT,s,0);
  PUSH(blocks,b);
}

/* Collision scans expect one ordered range per edge. */
static int block_order(const void *a,const void *b){
  const struct Block *p=a,*q=b;
  return p->edge!=q->edge ? p->edge-q->edge : p->along-q->along;
}

/* A row holds one digit per cell. Keep both the table size and the
 * record length bounded even for a malformed hand-written map. */
static void map_record(FILE *f){
  if (head.map_w) fail("map: expected only one terrain raster");
  head.map_w=integer(1,ROAD_MAP_LIMIT);
  head.map_h=integer(1,ROAD_MAP_LIMIT);
  head.map_step=integer(1,ROAD_MAP_MAX_STEP);
  head.map_x=world(number());
  head.map_y=world(number());
  if (token) fail("map: unexpected field '%s'",token);
  for (int y=0;y<head.map_h;y++){
    if (!next(f) || strcmp(record,"cells"))
      fail("map: expected cells for row %d of %d",y+1,head.map_h);
    char *row=word();
    if ((int)strlen(row)!=head.map_w || token)
      fail("cells: expected one row of %d digits, got '%s'%s",head.map_w,row,token?" and extra fields":"");
    for (int x=0;x<head.map_w;x++){
      if (row[x]<'0' || row[x]>'7') fail("cells: expected 0..7 at column %d, got '%c'",x+1,row[x]);
      PUSH(terrain_map,row[x]-'0');
    }
  }
}

/* Enforce contiguous runs of samples and reject stray geometry. */
static void read_raw(void){
  FILE *f=fopen(source,"r");
  if (!f) fail("opening raw region: %s",strerror(errno));
  declarations(f);
  int ne=0,nt=0,left=0,region=0,solar=0;
  Piece *piece=NULL;
  while (next(f)){
    if (left){
      if (strcmp(record,"s")) fail("expected %d more samples, got '%s'",left,record);
      sample(edges.v+ne-1); left--;
    } else if (!strcmp(record,"region")){
      if (region++) fail("expected one region declaration");
      region_label=label(word());
      if (token && !strcmp(token,"sea")) word();
      else head.horizon=integer(0,INT_MAX);
    } else if (!strcmp(record,"visibility")){
      if (visibility_metres) fail("visibility: expected only one scenery range");
      visibility_metres=integer(1,RANGE);
    } else if (!strcmp(record,"rich")){
      if (rich_metres) fail("rich: expected only one detail range");
      rich_metres=integer(1,RANGE);
    } else if (!strcmp(record,"sun")){
      if (solar++) fail("sun: expected at most one pair of sun positions");
      for (int i=0;i<2;i++){
        double a=number()*PI/180,b=number()*PI/180;
        sun[i]=(V){cos(a)*cos(b),sin(a)*cos(b),sin(b)};
      }
    } else if (!strcmp(record,"tex")) word();
    else if (!strcmp(record,"map")) map_record(f);
    else if (!strcmp(record,"edge")){
      struct Edge *e=&edges.v[ne++];
      word(); e->flags=integer(0,EDGE_CLOSED|EDGE_SECRET|EDGE_OLD|EDGE_WIDE|EDGE_PIPE); e->first=samples.n;
      e->count=left=integer(2,1+INT_MAX/(FIX_ONE*SAMPLE_M));
    } else if (!strcmp(record,"link")) link_record();
    else if (!strcmp(record,"chunk") || !strcmp(record,"group")){
      Piece p={.first=prim.n,.owner=NONE,.line=line};
      if (*record=='g') p.owner=find(OBJECT,word(),0);
      else p.style=integer(0,255);
      if (comment && *comment) p.tag=label(comment);
      PUSH(pieces,p); piece=&pieces.v[pieces.n-1];
    } else if (!strcmp(record,"f") || !strcmp(record,"lamp") || !strcmp(record,"light")){
      if (!piece) fail("%s requires a preceding chunk or group",record);
      if (*record=='f') face_record(piece);
      else light_record(piece,!strcmp(record,"lamp"));
    } else if (!strcmp(record,"thing")) thing_record(&things.v[nt++]);
    else if (!strcmp(record,"block")) block_record();
    else fail("unknown record '%s'",record);
    if (token) fail("%s: unexpected field %d '%s'",record,field+1,token);
  }
  if (left) fail("end of file with %d samples missing",left);
  if (!region) fail("missing region declaration");
  if (blocks.n) qsort(blocks.v,blocks.n,sizeof *blocks.v,block_order);
  fclose(f);
}
