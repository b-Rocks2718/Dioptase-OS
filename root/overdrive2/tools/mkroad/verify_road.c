/* Compare the host build of the game's fixed point frame against the
 * continuous cylinder. Exercise the smallest curl code, both signs, a
 * banked overhang and travel through the seam without crossing an end. */
#include "../../road.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* This test supplies samples directly and never maps a texture atlas. */
void textures_for(char *names,int *offsets,int count){
  (void)names; (void)offsets; (void)count;
}

/* Fail with the point and component which depart from the reference. */
static void check(const char *item,int code,double x,double actual,double expected,double limit){
  if (fabs(actual-expected)>limit){
    fprintf(stderr,"road %s at curl %d/16384, across %.6f: expected %.8f, got %.8f\n",
            item,code,x,expected,actual);
    exit(1);
  }
}

/* Four-metre straight with positive y forward and a vertical normal. */
int main(void){
  struct Edge edges[2]={{.count=2},{.count=2}};
  struct Sample samples[2]={{.ahead={0,DIR_ONE},.up={0,0,DIR_ONE},.left=2400,.right=2400},
                            {.ahead={0,DIR_ONE},.up={0,0,DIR_ONE},.left=2401,.right=2399,.y=4*UNITS_PER_M}};
  struct Spot at={.along=M(2)};
  struct Lie lie;
  g_region.edges=edges;
  g_region.samples=samples;
  edges[0].flags=EDGE_WIDE;
  road_lie(&lie,&at);
  check("wide left",0,0,lie.left_side,M(300)+4096,0);
  check("wide right",0,0,lie.right_side,M(300)-4096,0);
  edges[0].flags=0;
  road_lie(&lie,&at);
  check("ordinary left",0,0,lie.left_side,2400*256+128,0);
  int codes[]={0,1,-1,9,512,-2048,2048,8192};
  for (int i=0;i<8;i++){
    int code=codes[i];
    samples[0].curl=samples[1].curl=code;
    double k=code/16384.;
    for (int j=-100;j<=100;j++){
      at.across=(int)(FIX_ONE*j*.01*fmin(100,code?acos(-1.)/fabs(k):100));
      at.over=M(2);
      double x=at.across/65536., angle=k*x;
      road_lie(&lie,&at);
      check("x",code,x,lie.x/65536.,code?sin(angle)*(1/k-2):x,.0002);
      check("z",code,x,lie.z/65536.,code?(1-cos(angle))/k+2*cos(angle):2,.0002);
      check("right z",code,x,lie.right[2]/16384.,sin(angle),.00005);
      check("up z",code,x,lie.up[2]/16384.,cos(angle),.00005);
    }
  }
  samples[0].curl=0; samples[1].curl=1;
  at.across=M(80); at.over=0;
  road_lie(&lie,&at);
  check("shallow interpolation",1,80,lie.z/65536.,32768*(1-cos(80./32768)),.00005);
  edges[0].flags=EDGE_PIPE;
  samples[0].curl=samples[1].curl=2048;
  for (int j=0;j<2;j++) samples[j].left=samples[j].right=6434;
  at.across=6434*256+M(1);
  check("lateral wrap status",2048,0,road_cross(&at),0,0);
  check("wrapped across",2048,0,at.across,M(1)-6434*256,0);
  at.across-=M(2);
  road_cross(&at);
  check("reverse seam",2048,0,at.across,6434*256-M(1),0);
  struct Spot other=at;
  other.across=-at.across;
  int delta;
  road_gap(&at,&other,&delta);
  check("short way around",2048,0,delta,M(2),0);
  edges[0].link[1][0]=(struct EdgeLink){1,0,-6434,6434,0,0};
  at.along=M(5);
  check("end of pipe",2048,0,road_cross(&at),1,0);
  check("following edge",2048,0,at.edge,1,0);
  puts("road frame checks passed");
  return 0;
}
