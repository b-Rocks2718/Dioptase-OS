/* A player who knows what he fights. Every few ticks he tries out in his head what
 * would become of him if he leapt, ran or dashed this way or that, and then does
 * what looks best.
 *
 * His head is a copy of this whole process: in it the game goes on for a while as it
 * would with those keys. Two things keep him from being more than a person. What he
 * decides now is done only THINK_LATE decisions later, as with anybody who has to see
 * first and then to move; and chance falls differently in his head than in truth, so
 * that he knows what an attack that has begun will do, but not which one comes next. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../../plat.h"
#include "../../num.h"
#include "../../world.h"
#include "../../scene.h"
#include "../../land.h"
#include "../../input.h"
#include "../../stratum7_last.h"
#include "../../game.h"
#include "../../beast.h"
#include "../../thing.h"
#include "host.h"
#include "think.h"

#define THINK_EVERY 6                /* ticks from one decision to the next */
#define THINK_LATE 2                 /* decisions that are still on their way to his hands */
#define THINK_AHEAD 36               /* ticks he looks ahead from when his hands move */
#define THINK_HAND 34                /* pixels the pointer moves in a tick */
#define THINK_HEADS 2                /* copies at a time */
#define THINK_LIKES 100              /* cells: farther than this from the great one, or else from the strongest there, he goes
                                      * after it */
#define THINK_STALLS 700             /* ticks without any harm to it after which there is nothing left to fight */
#define THINK_WAITS 2500             /* ticks in a row for which the game may hold him: a longer scene is its end */
#define THINK_DARES 10               /* so many of them make a point of harm worth one more: he loses patience */

/* What he can do: keys that are held all the time, and how long leap is held; a dash
 * and a special are one short press at the beginning. */
struct Deed {
  int x;
  int y;
  int leap;
  int dash;
  int special;
  int goes_on;                       /* nothing new is pressed: he goes on with what he does */
};
static struct Deed deeds[] = {
  {0, 0, 0, 0, 0, 1},
  {0, 0, 0, 0, 0, 0}, {-1, 0, 0, 0, 0, 0}, {1, 0, 0, 0, 0, 0},
  {-1, 0, 24, 0, 0, 0}, {1, 0, 24, 0, 0, 0}, {0, 0, 24, 0, 0, 0}, {-1, 0, 5, 0, 0, 0}, {1, 0, 5, 0, 0, 0},
  {-1, 0, 0, 1, 0, 0}, {1, 0, 0, 1, 0, 0}, {-1, -1, 0, 1, 0, 0}, {1, -1, 0, 1, 0, 0}, {0, -1, 0, 1, 0, 0},
  {0, -1, 0, 0, 0, 0}, {0, 1, 0, 0, 0, 0},
  {0, 0, 0, 0, 1, 0}
};
#define DEEDS (int)(sizeof deeds / sizeof deeds[0])

static void (*step)(void);
static int doing;                    /* the deed whose keys are held */
static int since;                    /* ticks since it began */
static int unhurt;                   /* ticks since the great one last took any harm */

/* Is this one part of the fight: there to be seen, and in the picture or just outside? */
static int counts(struct Beast* b){
  if (!b->kind || ((b->kind->flags & (KIND_HIDDEN | KIND_CALM)) && !b->shown)) return 0;
  int x = (b->x >> 8) - scene->view.x;
  int y = (b->y >> 8) - scene->view.y;
  return x > -20 && y > -20 && x < SCREEN_W + 20 && y < SCREEN_H + 20;
}

/* The pointer goes to the nearest enemy that can be seen, and the colour is the one
 * that a crust in front of him wants. */
static void hands(void){
  struct Beast* best = NULL;
  int least = 0;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!counts(b)) continue;
    int far = b->far + (b->sees ? 0 : 1000);
    if (best && far >= least) continue;
    best = b;
    least = far;
  }
  int hue = heart_front();
  for (int k = 0; k < 8; k++) host_key('1' + k, hue == k && saved.hue != hue && play.time % 24 < 3);
  host_key(KEY_CLICK_LEFT, best != NULL);
  if (!best) return;
  int lead = num_min(num_max(best->far, 1) * 256 / 1450, 40);
  int px = ((best->x + best->vx * lead / 2 >> 8) - scene->view.x) * 2;
  int py = ((best->y + best->vy * lead / 2 >> 8) - scene->view.y) * 2;
  input_x += num_clamp(px - input_x, -THINK_HAND, THINK_HAND);
  input_y += num_clamp(py - input_y, -THINK_HAND, THINK_HAND);
  input_moved = host_frames;
}

/* So many ticks with the keys of a deed, which begins now unless it goes on. */
static void act(int deed, int ticks){
  if (!deeds[deed].goes_on){
    doing = deed;
    since = 0;
  }
  struct Deed* d = &deeds[doing];
  for (int i = 0; i < ticks && !play.died; i++, since++){
    hands();
    /* A key that is still down has to be let go before it can be pressed. */
    host_key(' ', since > 0 && since <= d->leap);
    host_key('v', d->dash && since > 0 && since < 4);
    host_key('c', d->special && since > 0 && since < 4);
    host_key(KEY_LEFT, d->x < 0);
    host_key(KEY_RIGHT, d->x > 0);
    host_key(KEY_UP, d->y < 0);
    host_key(KEY_DOWN, d->y > 0);
    step();
  }
}

/* What all enemies together have left. A great one's life counts only up to a point,
 * so that the others are not forgotten. */
static int lives(void){
  int sum = 0;
  for (int i = 0; i < BEASTS; i++) if (beasts[i].kind && !(beasts[i].kind->flags & KIND_CALM)) sum += num_min(beasts[i].life, 4000);
  return sum;
}

/* How far away is whoever is to be fought: the great one, or else the strongest of those that are not far; 0 if there
 * is nobody. */
#define THINK_SEEKS 420              /* cells */
static int foe_far(void){
  struct Beast* best = NULL;
  if (thing_boss >= 0) return beasts[thing_boss].far;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (b->kind && !(b->kind->flags & KIND_CALM) && b->far < THINK_SEEKS && (!best || b->life > best->life)) best = b;
  }
  return best ? best->far : 0;
}

/* What he would think of a deed, worked out in a copy of the process: the flame that
 * is left, in sixteenths of a point, is worth most, the harm he does a little less. */
static int judge(int* late, int deed){
  int flame = play.flame;
  int life = lives();
  int worst = 0;
  host_paint = 0;
  host_hear(NULL);
  host_save = NULL;
  num_seed ^= 0x5BD1E995;
  for (int i = 0; i < THINK_LATE; i++) act(late[i], THINK_EVERY);
  act(deed, THINK_AHEAD);
  if (play.died) return -30000;
  worst = play.flame - flame;
  /* Where there is no way to turn he does not like to be. */
  int close = 0;
  for (int i = 0; i < BEASTS; i++) if (counts(&beasts[i]) && beasts[i].far < 40) close += 40 - beasts[i].far;
  int away = num_max(foe_far() - THINK_LIKES, 0) / 2;
  return worst * 8 + num_clamp(life - lives(), -400, 1200) * (6 + unhurt / THINK_DARES) - close * 2 - away - (wick.mode == HERO_FLIES ? 12 : 0);
}

/* The deed that turns out best when each is tried out in a copy of the game. The
 * copies are processes, a few at a time. late: what is still on its way from his head
 * to his hands, which happens first whatever he decides now. */
static int decide(int* late){
  int best = 0;
  int most = -1000000;
  int pipes[THINK_HEADS][2];
  pid_t heads[THINK_HEADS];
  fflush(stdout);
  for (int i = 0; i < DEEDS; i += THINK_HEADS){
    int n = num_min(THINK_HEADS, DEEDS - i);
    for (int k = 0; k < n; k++){
      if (pipe(pipes[k])) exit(3);
      heads[k] = fork();
      if (heads[k] < 0) exit(3);
      if (heads[k]) continue;
      int value = judge(late, i + k);
      _exit(write(pipes[k][1], &value, sizeof value) != sizeof value);
    }
    for (int k = 0; k < n; k++){
      int value = -1000000;
      int how;
      close(pipes[k][1]);
      if (read(pipes[k][0], &value, sizeof value) != sizeof value) value = -1000000;
      close(pipes[k][0]);
      waitpid(heads[k], &how, 0);
      if (value > most) best = i + k, most = value;
    }
  }
  return best;
}

void think(int n, void (*tick)(void)){
  int late[THINK_LATE] = {0};
  int began = play.time;
  int had = play.flame;
  int least = play.flame;
  int alone = 0;
  int held = 0;
  int life = 0;
  int aim = saved.aim;
  saved.aim = 1;                     /* he plays with the mouse, whatever was used before */
  step = tick;
  doing = 1;
  since = 0;
  unhurt = 0;
  while (play.time - began < n && !play.died && alone < 200 && unhurt < THINK_STALLS){
    if (play.held){
      if (++held > THINK_WAITS) break;
      act(1, 1);
      alone = 0;
      continue;
    }
    held = 0;
    int next = decide(late);
    act(late[0], THINK_EVERY);
    for (int i = 0; i + 1 < THINK_LATE; i++) late[i] = late[i + 1];
    late[THINK_LATE - 1] = next;
    least = num_min(least, play.flame);
    int seen = thing_boss >= 0;
    int now = seen ? beasts[thing_boss].life : 0;
    unhurt = now && now == life ? unhurt + THINK_EVERY : 0;
    life = now;
    for (int i = 0; i < BEASTS; i++) seen |= beasts[i].kind && !(beasts[i].kind->flags & KIND_CALM) && counts(&beasts[i]);
    alone = seen ? 0 : alone + THINK_EVERY;
  }
  for (int i = 0; i < 256; i++) host_key(i, 0);
  saved.aim = aim;
  printf("think: %d ticks, flame %d to %d, at least %d%s, boss %d\n", play.time - began, had >> 4, play.flame >> 4, least >> 4, play.died ? ", LOST" : "", thing_boss >= 0 ? beasts[thing_boss].life : -1);
}
