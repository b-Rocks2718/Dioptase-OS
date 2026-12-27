/* Compare the actual 32-bit renderer with and without visibility pruning.
 * Both files must come from the same raw input and simplification settings.
 * Use repeatable road positions, including stretches with no scenery removed. */
#include "../host/host.h"
#include "../../span.h"
#include "../../plat.h"
#include "../../figure.h"
#include "../../night.h"
#include "../../things.h"

struct State st;
struct Hour g_hour;
static struct Frame frame;
static struct Region full,pruned;
static unsigned short before[VIEW_H*VIEW_W],after[VIEW_H*VIEW_W],depth[VIEW_H*VIEW_W];
static int views,changed,worst,total;
static unsigned seed;

/* Use the upper bits so a cyclic choice of camera cannot lock to the road. */
static int pick(int n){
  seed=1664525u*seed+1013904223u;
  return (seed>>8)%n;
}

/* Compare colour after all passes. Give the first differing point and
 * the camera details, including the specific step of the random stream. */
static void compare(void){
  struct Camera *c=&frame.scene.cam;
  g_region=full;
  g_pic=before;
  picture_draw(&frame,0,VIEW_H);
  g_region=pruned;
  g_pic=after;
  picture_draw(&frame,0,VIEW_H);
  int n=0,first=0;
  for (int i=0;i<VIEW_W*VIEW_H;i++) if (before[i]!=after[i]){
    if (!n) first=i;
    n++;
  }
  if (n){
    if (changed<10 || n>worst)
      printf("view %d edge %d at %d m, %d different pixels, first (%d,%d) %03x to %03x\n",
             views,c->edge,c->along/FIX_ONE,n,first%VIEW_W,first/VIEW_W,before[first],after[first]);
    if (n>worst) worst=n;
    total+=n;
    changed++;
  }
  views++;
}

/* Aim down the road or back along it with a random swing. Airborne and
 * orbiting views look around more widely, down toward the road. */
static void road_view(int edge,int along,int mode){
  struct Spot spot={edge,along,0,0,0};
  struct Lie l;
  road_lie(&l,&spot);
  spot.across=pick(l.left_side+l.right_side+1)-l.left_side;
  spot.over=CM(100+pick(150));
  spot.yaw=pick(2)*ANGLE_HALF+DEGREES(pick(61)-30);
  int pitch=DEGREES(pick(15)-13);
  if (mode==1){
    spot.over=M(15+pick(16));
    pitch=-DEGREES(10+pick(28));
  } else if (mode==2){
    spot.yaw=pick(ANGLE_TURN);
    spot.across=M(pick(29)-14);
    spot.over=M(3+pick(10));
    pitch=-DEGREES(10+pick(33));
  } else if (mode==3){
    spot.over=-M(1+pick(12));
    pitch=DEGREES(15);
  }
  road_lie(&l,&spot);
  int ahead[3],right[3];
  lie_axes(&l,spot.yaw,ahead,right);
  struct Camera *c=&frame.scene.cam;
  c->edge=edge; c->along=along;
  c->x=l.x; c->y=l.y; c->z=l.z;
  c->focal=FOCAL-pick(38);
  for (int k=0;k<3;k++){
    c->ahead[k]=(ahead[k]*fx_cos(pitch)+l.up[k]*fx_sin(pitch))>>14;
    c->right[k]=right[k];
    c->up[k]=(l.up[k]*fx_cos(pitch)-ahead[k]*fx_sin(pitch))>>14;
  }
  compare();
}

/* Stand at the actual shutter position and aim toward its road sample. */
static void photographer(struct Thing *t){
  struct Camera *c=&frame.scene.cam;
  c->edge=t->edge; c->along=FROM_UNITS(t->along);
  c->x=FROM_UNITS(t->x); c->y=FROM_UNITS(t->y); c->z=FROM_UNITS(t->z)+CM(150);
  struct Spot spot={c->edge,c->along,0,CM(50),0};
  struct Lie l;
  road_lie(&l,&spot);
  int dx=l.x-c->x,dy=l.y-c->y,dz=l.z-c->z;
  int yaw=fx_atan2(dy,dx),pitch=fx_atan2(dz,fx_hypot(dx,dy));
  c->focal=fx_clamp((fx_hypot3(dx,dy,dz)/FIX_ONE)*34,150,900);
  c->ahead[0]=BYDIR(fx_cos(yaw),fx_cos(pitch));
  c->ahead[1]=BYDIR(fx_sin(yaw),fx_cos(pitch));
  c->ahead[2]=fx_sin(pitch);
  c->right[0]=fx_sin(yaw); c->right[1]=-fx_cos(yaw); c->right[2]=0;
  c->up[0]=-BYDIR(fx_cos(yaw),fx_sin(pitch));
  c->up[1]=-BYDIR(fx_sin(yaw),fx_sin(pitch));
  c->up[2]=fx_cos(pitch);
  compare();
}

/* Save each complete set of mapped pointers. Mapping the second road
 * rebinds the same texture names, so all later swaps are pointer-only. */
static void load(char *path,struct Region *out){
  int size=0;
  void *data=plat_map_file(path,&size);
  if (region_take_over(data,size)){
    printf("cannot load OVD2 road %s (%d bytes)\n",path,size);
    exit(2);
  }
  *out=g_region;
}

/* Sample each stretch twice per round. Switch regularly between the
 * longest daylight reach, entry haze and minimum drawing effort. */
int main(int argc,char **argv){
  if (argc!=6){
    printf("expected compare ROOT FULL.road PRUNED.road ROUNDS SEED\n");
    return 2;
  }
  host_root=argv[1];
  fx_init();
  glow_init();
  if (pictures_load("/overdrive2/data/pictures.tex")){
    printf("cannot read pictures under %s\n",host_root);
    return 2;
  }
  load(argv[2],&full);
  load(argv[3],&pruned);
  if (draw_init() || picture_init() || figures_load()){
    printf("renderer initialization failed under %s\n",host_root);
    return 2;
  }
  g_deep=depth;
  memset(frame.scene.style,16,sizeof frame.scene.style);
  st.region=full.head->horizon;
  seed=atoi(argv[5]);
  int rounds=atoi(argv[4]);
  for (int n=0;n<rounds;n++) for (int i=0;i<full.head->nedge;i++){
    struct Edge *e=full.edges+i;
    for (int j=0;j<e->count-1;j+=GROUP_SAMPLES){
      int a=M(j*SAMPLE_M);
      int width=fx_min(M(GROUP_SAMPLES*SAMPLE_M),edge_length(i)-a);
      frame.reduction=pick(4)==0 ? EFFORT_FULL : 0;
      hour_of(&frame.scene.hour,pick(2) ? night_hour() : HOUR_DAY);
      road_view(i,a+pick(width),0);
      frame.reduction=0;
      hour_of(&frame.scene.hour,HOUR_DAY);
      int mode=1+pick(2);
      for (int m=j;m<e->count && m<=j+GROUP_SAMPLES;m++)
        if (full.samples[e->first+m].ground==GROUND_NOTHING) mode=3;
      road_view(i,a+pick(width),mode);
    }
  }
  for (int i=0;i<full.head->nthing;i++){
    struct Thing *t=full.things+i;
    if (t->kind==THING_PHOTO && t->edge>=0) photographer(t);
  }
  printf("%s: %d views, %d changed, %d different pixels, worst %d\n",argv[3],views,changed,total,worst);
  return changed!=0;
}
