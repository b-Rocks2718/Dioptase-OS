/* Measure the renderer's full-screen reference path in both directions.
 * Use the road camera without traffic and the game's regional starting light.
 * Each row comes directly from g_count after the last pass of picture_draw. */
#include "../host/host.h"
#include "../../span.h"
#include "../../plat.h"
#include "../../frame.h"
#include "../../figure.h"

#include "../../night.h"

/* night.c reads only the region and progress from the saved game.
 * Start each sweep with no progress, as on a fresh entry to a region. */
struct State st;
struct Hour g_hour;
#define STEP_M 50
static struct Frame frame;
static unsigned short picture[VIEW_W*VIEW_H],depth[VIEW_W*VIEW_H];
static unsigned by_tex[TEXTURES_MAX][2];

/* Distance to the nearest point on the bounding sphere. Keep separate
 * totals so a large invisible mesh weighs more than a single poster. */
static unsigned depth_cost[5][4];

/* Called by the direct host renderer for every submitted chunk. */
void cost_chunk(struct Chunk *c,int poor,int pixels){
  struct Camera *eye=&frame.scene.cam;
  int d=fx_hypot3(c->x-TO_UNITS(eye->x),c->y-TO_UNITS(eye->y),c->z-TO_UNITS(eye->z))-c->reach;
  int bucket=(d>=60*UNITS_PER_M)+(d>=120*UNITS_PER_M)+(d>=180*UNITS_PER_M)+(d>=300*UNITS_PER_M);
  unsigned *row=depth_cost[bucket];
  int faces=poor?c->poor_faces:c->faces;
  int corners=poor?c->poor_corners:c->corners;
  row[0]+=faces;
  row[1]+=corners;
  if (!pixels){
    row[2]+=faces;
    row[3]+=corners;
  }
}

/* Attribute submitted faces by material. Reuse the renderer's sphere test
 * and reject a changed accounting convention rather than report false totals. */
static int materials(struct Camera* cam){
  struct Edge* e=g_region.edges+cam->edge;
  int sample=fx_clamp(cam->along/M(SAMPLE_M),0,e->count-2);
  struct Group* g=g_region.groups+e->group+sample/GROUP_SAMPLES;
  int total=0;
  for (int i=0;i<g->count;i++){
    struct Chunk* c=g_region.chunks+(unsigned short)g_region.see[g->first+i];
    int far=i>=g->count-g->poor;
    if (!chunk_visible(c,far)) continue;
    int count=far?c->poor_faces:c->faces;
    struct Face* f=g_region.faces+(far?c->first_poor:c->first_face);
    total+=count;
    for (int k=0;k<count;k++) by_tex[f[k].tex][far]++;
  }
  return total;
}

/* Pitch and roll follow the road, including inverted parts of a loop. */
static int measure(int edge,int metres,int reverse){
  struct Spot at={edge,M(metres),0,M(2),reverse?ANGLE_HALF:0};
  struct Lie l;
  struct Camera* c=&frame.scene.cam;
  int ahead[3],right[3];
  road_lie(&l,&at);
  lie_axes(&l,at.yaw,ahead,right);
  c->edge=edge; c->along=at.along; c->focal=FOCAL;
  c->x=l.x; c->y=l.y; c->z=l.z;
  for (int i=0;i<3;i++){
    c->ahead[i]=ahead[i]; c->right[i]=right[i]; c->up[i]=l.up[i];
  }
  picture_draw(&frame,0,VIEW_H);
  int faces=materials(c);
  if (faces!=g_count.faces){
    printf("edge %d at %d m: expected %d faces from renderer, attributed %d\n",edge,metres,g_count.faces,faces);
    return 1;
  }
  printf("view %d %d %d %d %d %d %d %d %d %s\n",edge,metres,reverse,
         g_count.chunks,g_count.poor,g_count.corners,g_count.faces,g_count.shown,g_count.pixels,
         g_region.edges[edge].name<0 ? "-" : region_name(g_region.edges[edge].name));
  return 0;
}

/* Load one mapped region. The Python driver formats the rows and ranks them. */
int main(int argc,char** argv){
  if ((argc!=3 && (argc!=4 || strcmp(argv[3],"-day"))) || strlen(argv[1])>=450 || strlen(argv[2])>=450){
    printf("expected cost REGION.road ROOT [-day] with paths shorter than 450 bytes\n");
    return 2;
  }
  host_root=argv[2];
  fx_init();
  glow_init();
  if (pictures_load("/overdrive2/data/pictures.tex")){
    printf("cannot read pictures under %s\n",host_root);
    return 2;
  }
  int bytes=0;
  void* raw=plat_map_file(argv[1],&bytes);
  if (region_take_over(raw,bytes)){
    printf("cannot read OVD2 road %s (%d bytes)\n",argv[1],bytes);
    return 2;
  }
  memset(frame.scene.style,16,sizeof frame.scene.style);
  g_pic=picture; g_deep=depth;
  /* The seven road panoramas have the same indices as their regions. */
  st.region=g_region.head->horizon;
  hour_of(&frame.scene.hour,argc==4 ? HOUR_DAY : night_hour());
  if (draw_init() || picture_init() || figures_load()){
    printf("renderer initialization failed under %s\n",host_root);
    return 2;
  }
  for (int i=0;i<g_region.head->nedge;i++){
    for (int m=0;m<=edge_length(i)/FIX_ONE;m+=STEP_M){
      if (measure(i,m,0) || measure(i,m,1)) return 1;
    }
  }
  for (int i=0;i<5;i++){
    unsigned *row=depth_cost[i];
    printf("depth %u %u %u %u\n",row[0],row[1],row[2],row[3]);
  }
  int* offsets=(int*)((char*)raw+g_region.head->at_tex);
  for (int i=0;i<g_region.head->ntex;i++)
    printf("tex %u %u %s\n",by_tex[i][0],by_tex[i][1],offsets[i]<0 ? "-" : region_name(offsets[i]));
  return 0;
}
