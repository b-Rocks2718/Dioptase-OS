/* Check an asymmetric picture across a page corner in all four windows. Verify
 * rotation, colour, wall, deferred visibility and cutting one coarse cell. */
#include "../host/host.h"
#include "../../land.h"
#include "../../land_load.h"
#include "../../stamp.h"

#define TEST_SIDE 16
#define ORIGIN 124

/* Map turned metre pixels back to the fixture's eight by six source array. */
static int expected(int turn, int x, int y){
  if (turn == 0) return y*8+x;
  if (turn == 1) return (5-x)*8+y;
  if (turn == 2) return (5-y)*8+7-x;
  return x*8+7-y;
}

/* Check a row including clear space on both sides. */
static int picture(int turn, int cut){
  struct StampCell row[TEST_SIDE * 4];
  int ox = ORIGIN + turn*128;
  int width = turn & 1 ? 6 : 8;
  int depth = turn & 1 ? 8 : 6;
  for (int k = 0; k < 4; ++k){
    int n = TEST_SIDE * 4 >> k;
    for (int j = 0; j < n; ++j){
      int y = (ORIGIN-4)*4/(1<<k)+j;
      int any = stamp_row(k, (ox-4)*4/(1<<k), y, n, row);
      for (int i = 0; i < n; ++i){
        int u = ((2*i+1)*(1<<k)>>3)-4, v = ((2*j+1)*(1<<k)>>3)-4;
        int pixel = expected(turn,u,v);
        int painted = u >= 0 && u < width && v >= 0 && v < depth &&
                      !(cut && u < 4 && v < 4) && pixel != 0;
        int height = any ? row[i].height : 0;
        if (height != (painted ? HEIGHT(200)+pixel*8 : 0) ||
            (painted && (row[i].colour != (unsigned)(pixel+1) || row[i].wall != pixel))){
          printf("stamp_check: turn %d window %d pixel %d,%d expected index %d, got height %d\n",
                 turn,k,u,v,painted ? pixel : -1,height);
          return 1;
        }
      }
    }
  }
  return 0;
}

/* Four pictures, one for each quarter turn. */
int main(int argc, char** argv){
  if (argc != 2){ printf("usage: stamp_check GAME\n"); return 1; }
  host_root = argv[1];
  if (land_init() || land_open()) return 1;
  land_unpack(0,LAND_BLOCKS);
  for (int turn = 0; turn < 4; ++turn){
    if (picture(turn,0)) return 1;
    stamp_gone(LAND_AT((ORIGIN+turn*128)/4,ORIGIN/4));
    if (picture(turn,1)) return 1;
  }
  return 0;
}
