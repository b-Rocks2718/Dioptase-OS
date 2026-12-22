/* roam: let the restless player (../restless.h) loose in the chambers.
 *
 *   roam [-s SEED] [-n TICKS] [-d EVERY] [-p FROM TO DIR] [CHAMBER...]
 *
 * In every chamber, or in those named by their numbers, it plays TICKS ticks
 * and draws what is seen every EVERY ticks, since strange places are also
 * places to see something strange from. What goes wrong is reported with the
 * tick and the place. -p writes the pictures of ticks FROM to TO to DIR and
 * tells where the player is and where they are going.
 *
 * Without options it does what the guest test cleave_guest does, and must end
 * with the same sum. For a search, take more ticks and other seeds, and a build
 * with the compiler's own checks for memory and arithmetic. The exit status is
 * 0 if nothing was wrong. */
#include "host.h"
#include "../../fx.h"
#include "../../level.h"
#include "../../surf.h"
#include "../../render.h"
#include "../../clefts.h"
#include "../../world.h"
#include "../../models.h"
#include "../../things.h"
#include "../../tool.h"
#include "../restless.h"

#define CHAMBERS 13

static struct Frame* frame;
static unsigned short* picture;

static double metres(int v){ return v / 65536.0; }

/* What the player sees; also as a file, if there is a name for it. */
static void draw(const char* path){
  int pos[3], yaw, pitch, roll;
  struct Eye e;
  world_camera(pos, &yaw, &pitch, &roll);
  scene_eye(&e, pos[0], pos[1], pos[2], yaw, pitch, roll);
  scene_build(frame, &e);
  things_draw(frame, 1);
  tool_show(frame, 1);
  surf_signals(w.signal, 1000);
  raster_rows(frame, picture, 0, SCR_H);
  if (path) host_png(path, picture, SCR_W, SCR_H, 2);
}

static void where(void){
  printf(" at %.3f %.3f %.3f", metres(w.me.pos[0]), metres(w.me.pos[1]), metres(w.me.pos[2]));
  for (int k = 0; k < 2; k++) if (cleft[k].open) printf(", cleft %d at %.2f %.2f %.2f in direction %d", k, metres(cleft[k].pos[0]), metres(cleft[k].pos[1]), metres(cleft[k].pos[2]), cleft[k].dir);
  printf("\n");
}

/* Returns how much went wrong. */
static int roam(int chamber, int seed, int ticks, int every, int from, int to, const char* dir){
  char path[512];
  int before;
  int troubles = 0;
  sprintf(path, "/cleave/data/c%02d.lvl", chamber);
  if (level_load(path)){
    printf("roam: cannot load %s\n", path);
    return 1;
  }
  int jobs = surf_begin(&before);
  for (int i = 0; i < jobs; i++) surf_job(i);
  restless_start(seed, chamber < 2 ? 0 : 3);
  for (int t = 1; t <= ticks; t++){
    char* what = restless_tick();
    if (what){
      troubles++;
      printf("  chamber %d seed %d tick %d: %s", chamber, seed, t, what);
      where();
    }
    int shown = t >= from && t <= to;
    if (shown){
      sprintf(path, "%s/%02d_%07d.png", dir, chamber, t);
      printf("  tick %d: moving %.3f %.3f %.3f, %d warps,", t, metres(w.me.vel[0]), metres(w.me.vel[1]), metres(w.me.vel[2]), w.warps);
      where();
    }
    if (shown || t % every == 0) draw(shown ? path : 0);
  }
  return troubles;
}

int main(int argc, char** argv){
  int seed = 1, ticks = 1000, every = 500, from = 0, to = -1, only = 0, troubles = 0;
  const char* dir = ".";
  char chosen[CHAMBERS] = {0};
  unsigned sum = 0;
  for (int i = 1; i < argc; i++){
    if (!strcmp(argv[i], "-s") && i + 1 < argc) seed = atoi(argv[++i]);
    else if (!strcmp(argv[i], "-n") && i + 1 < argc) ticks = atoi(argv[++i]);
    else if (!strcmp(argv[i], "-d") && i + 1 < argc) every = fx_max(atoi(argv[++i]), 1);
    else if (!strcmp(argv[i], "-p") && i + 3 < argc){
      from = atoi(argv[++i]);
      to = atoi(argv[++i]);
      dir = argv[++i];
    } else if (argv[i][0] >= '0' && argv[i][0] <= '9' && atoi(argv[i]) < CHAMBERS){
      chosen[atoi(argv[i])] = 1;
      only = 1;
    } else {
      printf("roam: expected options or chambers 0 to %d, not \"%s\"; tools/host/roam.c has a description\n", CHAMBERS - 1, argv[i]);
      return 2;
    }
  }
  int walls = level_init() ? -1 : surf_init();
  int things = models_init();
  int tools = tool_init();
  if (walls < 0 || things < 0 || tools < 0){
    printf("roam: cannot load the pictures in data/; run it in root/cleave\n");
    return 2;
  }
  for (int i = 0; i < walls; i++) surf_prepare(i);
  for (int i = 0; i < things; i++) models_prepare(i);
  for (int i = 0; i < tools; i++) tool_prepare(i);
  frame = calloc(1, sizeof(struct Frame));
  picture = calloc(SCR_W * SCR_H, 2);
  for (int n = 0; n < CHAMBERS; n++) if (chosen[n] || !only){
    troubles += roam(n, seed, ticks, every, from, to, dir);
    sum = sum * 31 + restless_sum;
  }
  printf("roam: seed %d, %d ticks in each chamber, %d troubles, sum %X\n", seed, ticks, troubles, sum);
  return troubles != 0;
}
