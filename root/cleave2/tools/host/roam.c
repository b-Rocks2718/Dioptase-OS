/* roam: let the restless player (../restless.h) loose in the regions.
 *
 *   roam [-s SEED] [-n TICKS] [-d EVERY] [-t TOOLS] [-p FROM TO DIR] [-c] [-b] LEVEL...
 *
 * In every region it plays TICKS ticks and draws what is seen every EVERY ticks,
 * since strange places are also places to see something strange from. TOOLS are
 * the ends it can open wherever it is (default 3, both). What goes wrong is
 * reported with the tick and the place. -p writes the pictures of ticks FROM to
 * TO to DIR and tells where the player is and where they are going. -c counts
 * what the player got into: sizes, ways that were up, passages. -b tries out every
 * place that the game would put somebody back to who dies: whoever is put there and
 * does nothing has to stay alive.
 *
 * The guest test cleave2_guest does the same and must end with the same sum. For
 * a search, take more ticks and other seeds, and a build with the compiler's own
 * checks for memory and arithmetic. The exit status is 0 if nothing was wrong. */
#include "host.h"
#include "../../fx.h"
#include "../../level.h"
#include "../../surf.h"
#include "../../render.h"
#include "../../clefts.h"
#include "../../world.h"
#include "../restless.h"
#include "stage.h"

static int counting;
static int backs;                    /* -b */

static double metres(int v){ return v / 65536.0; }

/* Print where everybody and the player's ends are. */
static void where(void){
  static const char* dirs[] = {"+x", "-x", "+y", "-y", "+z", "-z"};
  for (int i = 0; i < nyou; i++){
    struct Player* p = &you[i];
    printf(" %s %.3f %.3f %.3f (up %s, size %d%s)", i ? "and" : "at", metres(p->pos[0]), metres(p->pos[1]), metres(p->pos[2]), dirs[p->up], p->size, p->held ? ", held" : "");
  }
  for (int k = 0; k < 2; k++) if (cleft[k].open) printf(", cleft %d at %.2f %.2f %.2f in direction %s", k, metres(cleft[k].pos[0]), metres(cleft[k].pos[1]), metres(cleft[k].pos[2]), dirs[cleft[k].dir]);
  printf("\n");
}

#define SAFE_TICKS 30                /* as in game.c */
#define BACK_TICKS 180

/* Put them back where they stand, as after a death, and wait: true if somebody
 * dies there. Afterwards all is as it was, but nobody moves. */
static int deadly(void){
  struct Input none = {0, 0, 0};
  int died = 0;
  world_store();
  world_recall();
  for (int i = 0; i < BACK_TICKS && !died; i++){
    world_tick(&none);
    died = you[0].dead;
  }
  world_recall();
  return died;
}

/* Returns how much went wrong. */
static int roam(char* level, int seed, int clefts, int ticks, int every, int from, int to, const char* dir){
  int troubles = 0;
  int sizes[5] = {0}, ups[6] = {0}, held = 0, two = 0, deaths = 0, passed = 0, last = 0, safe = 0;
  if (stage_load(level)){
    printf("roam: cannot load %s\n", level);
    return 1;
  }
  restless_start(seed, clefts);
  for (int t = 1; t <= ticks; t++){
    char* what = restless_tick();
    if (what){
      troubles++;
      printf("  %s seed %d tick %d: %s", level, seed, t, what);
      where();
    }
    safe = backs && world_safe() ? safe + 1 : 0;
    if (safe == SAFE_TICKS){
      safe = 0;
      if (deadly()){
        troubles++;
        printf("  %s seed %d tick %d: whoever is put back here dies", level, seed, t);
        where();
      }
    }
    for (int i = 0; i < nyou; i++){
      sizes[you[i].size + 2]++;
      ups[you[i].up]++;
      held += you[i].held > 0;
    }
    two += nyou == 2;
    deaths += you[0].dead == 1;
    passed += warps > last;
    last = warps;
    int shown = t >= from && t <= to;
    if (shown){
      printf("  tick %d: moving %.3f %.3f %.3f, %d warps,", t, metres(you[eyes].vel[0]), metres(you[eyes].vel[1]), metres(you[eyes].vel[2]), warps);
      where();
    }
    if (shown || t % every == 0){
      stage_look();
      if (shown){
        char path[512];
        sprintf(path, "%s/%07d.png", dir, t);
        host_png(path, stage_picture, SCR_W, SCR_H, 2);
      }
    }
  }
  if (counting) printf("  %s: ticks at sizes -2..2: %d %d %d %d %d; with +x -x +y -y +z -z up: %d %d %d %d %d %d; held %d, two %d; %d passages, %d deaths\n",
    level, sizes[0], sizes[1], sizes[2], sizes[3], sizes[4], ups[0], ups[1], ups[2], ups[3], ups[4], ups[5], held, two, passed, deaths);
  return troubles;
}

/* Play the regions named with random controls and look for trouble after every
 * tick. The sum printed at the end is the same on the guest. */
int main(int argc, char** argv){
  int seed = 1, ticks = 1000, every = 500, clefts = 3, from = 0, to = -1, troubles = 0, regions = 0;
  const char* dir = ".";
  unsigned sum = 0;
  if (stage_init(1)) return 2;
  for (int i = 1; i < argc; i++){
    if (!strcmp(argv[i], "-c")) counting = 1;
    else if (!strcmp(argv[i], "-b")) backs = 1;
    else if (!strcmp(argv[i], "-s") && i + 1 < argc) seed = atoi(argv[++i]);
    else if (!strcmp(argv[i], "-n") && i + 1 < argc) ticks = atoi(argv[++i]);
    else if (!strcmp(argv[i], "-d") && i + 1 < argc) every = fx_max(atoi(argv[++i]), 1);
    else if (!strcmp(argv[i], "-t") && i + 1 < argc) clefts = atoi(argv[++i]);
    else if (!strcmp(argv[i], "-p") && i + 3 < argc){
      from = atoi(argv[++i]);
      to = atoi(argv[++i]);
      dir = argv[++i];
    } else {
      troubles += roam(argv[i], seed, clefts, ticks, every, from, to, dir);
      sum = sum * 31 + restless_sum;
      regions++;
    }
  }
  if (!regions){
    printf("roam: expected options and the files of regions; tools/host/roam.c has a description\n");
    return 2;
  }
  printf("roam: seed %d, %d ticks in each of %d regions, %d troubles, sum %X\n", seed, ticks, regions, troubles, sum);
  return troubles != 0;
}
