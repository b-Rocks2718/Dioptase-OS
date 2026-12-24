/* The worker processes; see crew.h.
 *
 * A picture goes through these stages: matter; light; finishing the light, in
 * pieces; painting the world and the creatures in it, in bands of rows; specks
 * on top; waiting for a refresh; and copying to the screen in strips. Pieces,
 * bands and strips are shared out, the other stages are one process's work.
 * Matter and light build on the picture before and are done strictly in order.
 * Between pictures, the pieces of crew_share are given out in the same way.
 * Three pictures can be on their way at the same time: one waits for its refresh,
 * one is painted, and matter and light of the next are worked out.
 *
 * What there is to do is written down in struct Crew, and whoever has nothing to
 * do takes the next piece of work from it: first matter and light, whichever
 * picture they are for, because one process at a time works on them and all that
 * comes after waits for it; then the rest, for the oldest picture first. All of
 * it is read and changed only by the holder of crew->lock, a word that is
 * swapped atomically; nobody holds it for longer than it takes to pick or to
 * report a piece of work, and nobody makes a system call or works while holding
 * it. Memory is sequentially consistent (docs/ISA.md), so whoever is given a
 * piece of work sees all that was written before it became available. The words
 * `changes`, `moved`, `painted`, `shown`, `hurry` and `quit` may be read without the
 * lock.
 *
 * While all pictures come in time, the main process begins the next scene when the
 * one before the last has just appeared: the earlier it began, the older would be
 * what the player did, once it is seen. When pictures come late it begins as soon
 * as somebody works at the light of the last one, so that nobody runs out of work.
 * While it waits it helps with what is soon done.
 *
 * The display reads the framebuffer once per refresh and then counts the
 * refresh, so a copy that starts right after the count has changed cannot be
 * seen half done.
 *
 * Everything here runs in user mode. Each worker is pinned to a core of its own.
 * Should the main process be killed, the workers end by themselves after some minutes
 * without work. Should they be gone although it lives, it notices that nobody moves
 * matter or spreads light, and starts new ones. Both count how often they have waited,
 * not refreshes: the machine may stand still for hours, and that counter jump. */
#include "../crt/sys.h"
#include "../crt/atomic.h"
#include "../crt/unistd.h"
#include "plat.h"
#include "sound.h"
#include "num.h"
#include "world.h"
#include "scene.h"
#include "skin.h"
#include "loops.h"
#include "crew.h"

#define BAND 16                      /* rows given out at a time, at most SKIN_BAND */
#define BANDS 15                     /* the last one is not full */
#define SPINS 256                    /* looks at `changes` between two looks at the clock */
#define NAP_FRAMES 6                 /* idle this long, a worker starts to sleep, */
#define NAP 3                        /* so many jiffies at a time, */
#define NAPS_MOST 300000             /* and after five minutes of that the main process must have died */
#define PAUSES_MOST 200000           /* nothing was done for so long, some seconds: the workers must have died */
#define HURRY 240                    /* after a late picture this many scenes are begun early */

/* Stages of a picture. */
#define STAGE_MATTER 0               /* waits for somebody to move its matter */
#define STAGE_MOVING 1               /* somebody does that */
#define STAGE_LIGHT 2                /* waits for somebody to spread its light */
#define STAGE_SPREADING 3            /* somebody does that */
#define STAGE_FINISH 4               /* pieces of light are finished */
#define STAGE_PAINT 5                /* bands are painted */
#define STAGE_SPECKS 6               /* somebody draws specks on top */
#define STAGE_READY 7                /* waits for a refresh */
#define STAGE_COPY 8                 /* strips are copied */

/* How far a picture has come: its stage, and what of the stage is given out. */
struct Job {
  int stage;
  int next;                          /* first band or strip nobody has taken */
  int done;                          /* bands or strips finished */
};

/* What all processes know about the work. Shared memory; see the top of the file for
 * who may touch it. */
struct Crew {
  int lock;
  int changes;                       /* goes up whenever there may be new work */
  int quit;
  int posted;                        /* newest picture handed over */
  int moved;                         /* newest picture whose matter is done */
  int lit;                           /* newest picture whose light is finished */
  int painted;                       /* newest picture that needs its scene no more, as all before it */
  int shown;                         /* newest picture completely on the screen */
  int refresh;                       /* refresh after which the last copy began */
  int hurry;                         /* scenes still to be begun early */
  void (*share)(int number);         /* what crew_share has given out, */
  int share_next;                    /* its first piece nobody has taken, */
  int share_end;
  int share_done;                    /* and how many are finished */
  struct Job job[SCENES];
};

/* A piece of work. */
#define DO_NOTHING 0
#define DO_MATTER 1
#define DO_LIGHT 2
#define DO_PIECE 3
#define DO_BAND 4
#define DO_SPECKS 5
#define DO_STRIP 6
#define DO_SHARE 7
struct Work {
  int kind;
  int number;                        /* of the picture */
  int piece;
};

static struct Crew* crew;
static unsigned short* pictures[SCENES];
static unsigned short* screen;
static int workers;
static int child[CREW_MAX];

/* Take the lock, however long it takes. Nobody keeps it for more than a moment. */
static void lock(void){
  while (__atomic_exchange_n(&crew->lock, 1)) while (__atomic_load_n(&crew->lock)) {}
}

/* Give it back. */
static void unlock(void){
  __atomic_store_n(&crew->lock, 0);
}

/* Take the next piece of work; now is the refresh counter, read just before.
 * waits: whoever asks is the main process and waits for a scene, which it would come
 * to too late after matter or light. Those it leaves to the workers, if there are
 * any: one of them does nothing else then, and the rest is shared by the others. */
static void take(struct Work* w, int now, int waits){
  w->kind = DO_NOTHING;
  lock();
  if (crew->share_next < crew->share_end){
    w->kind = DO_SHARE;
    w->piece = crew->share_next++;
  }
  int brief = waits && workers;
  for (int n = crew->shown + 1; n <= crew->posted && w->kind == DO_NOTHING && !brief; n++){
    struct Job* job = &crew->job[n % SCENES];
    w->number = n;
    if (job->stage == STAGE_MATTER && crew->moved == n - 1){
      job->stage = STAGE_MOVING;
      w->kind = DO_MATTER;
    } else if (job->stage == STAGE_LIGHT && crew->lit == n - 1){
      job->stage = STAGE_SPREADING;
      w->kind = DO_LIGHT;
    }
  }
  for (int n = crew->shown + 1; n <= crew->posted && w->kind == DO_NOTHING; n++){
    struct Job* job = &crew->job[n % SCENES];
    w->number = n;
    if (job->stage == STAGE_READY && crew->shown == n - 1 && now != crew->refresh){
      if (now - crew->refresh > 1) crew->hurry = HURRY;
      crew->refresh = now;
      job->stage = STAGE_COPY;
      job->next = 0;
      job->done = 0;
      crew->changes++;
    }
    if (job->stage == STAGE_FINISH && job->next < LIGHT_PIECES){
      w->piece = job->next++;
      w->kind = DO_PIECE;
    } else if (job->stage == STAGE_PAINT && job->next < BANDS){
      w->piece = job->next++;
      w->kind = DO_BAND;
    } else if (job->stage == STAGE_COPY && job->next < BANDS){
      w->piece = job->next++;
      w->kind = DO_STRIP;
    }
  }
  unlock();
}

/* Go on to the next stage. Called with the lock held. */
static void advance(struct Job* job, int stage){
  job->stage = stage;
  job->next = 0;
  job->done = 0;
  crew->changes++;
}

/* Report a piece of work as finished. Returns 1 if the specks are to be drawn
 * next, which whoever finished the last band does at once. */
static int finish(struct Work* w){
  int specks = 0;
  lock();
  if (w->kind == DO_SHARE){
    crew->share_done++;
    unlock();
    return 0;
  }
  struct Job* job = &crew->job[w->number % SCENES];
  if (w->kind == DO_MATTER){
    crew->moved = w->number;
    advance(job, STAGE_LIGHT);
  } else if (w->kind == DO_LIGHT){
    advance(job, STAGE_FINISH);
  } else if (w->kind == DO_PIECE){
    if (++job->done == LIGHT_PIECES){
      crew->lit = w->number;
      advance(job, STAGE_PAINT);
    }
  } else if (w->kind == DO_BAND){
    if (++job->done == BANDS){
      advance(job, STAGE_SPECKS);
      specks = 1;
    }
  } else if (w->kind == DO_SPECKS){
    advance(job, STAGE_READY);
    /* A picture can be finished before an older one. */
    while (crew->painted < crew->posted && crew->job[(crew->painted + 1) % SCENES].stage >= STAGE_READY) crew->painted++;
  } else if (++job->done == BANDS){
    crew->shown = w->number;
    crew->changes++;
  }
  unlock();
  return specks;
}

/* Do one piece of work, if there is any; waits as for take. Returns whether there
 * was. */
static int work(int waits){
  struct Work w;
  take(&w, get_vga_frame_counter(), waits);
  if (w.kind == DO_NOTHING) return 0;
  if (w.kind == DO_SHARE){
    crew->share(w.piece);
    finish(&w);
    return 1;
  }
  int which = w.number % SCENES;
  struct Scene* s = scene_numbered(which);
  unsigned short* picture = pictures[which];
  light_use(which);
  if (w.kind == DO_MATTER){
    scene_move(s);
  } else if (w.kind == DO_LIGHT){
    if (s->forget) light_forget();
    light_solve(s->view.x, s->view.y, s->lamp, s->lamps, s->ambient);
  } else if (w.kind == DO_PIECE){
    light_finish(w.piece);
  } else {
    int from = w.piece * BAND;
    int to = num_min(from + BAND, SCREEN_H);
    if (w.kind == DO_BAND){
      scene_paint(s, picture, from, to);
    } else {
      copy_picture(screen + from * SCREEN_W, picture + from * PICTURE_W + PICTURE_X, to - from);
    }
  }
  if (finish(&w)){
    scene_draw_specks(s, picture);
    w.kind = DO_SPECKS;
    finish(&w);
  }
  return 1;
}

/* Wait a moment for something to do. */
static void pause(void){
  int seen = __atomic_load_n(&crew->changes);
  for (int i = 0; i < SPINS; i++) if (__atomic_load_n(&crew->changes) != seen) return;
}

/* A worker's life. */
static void serve(int id){
  int since = get_vga_frame_counter();
  int naps = 0;
  pin_core(id + 1);
  while (1){
    if (work(0)){
      since = -1;
      naps = 0;
      continue;
    }
    if (__atomic_load_n(&crew->quit)) exit(0);
    int now = get_vga_frame_counter();
    if (since < 0) since = now;
    if (now - since <= NAP_FRAMES) pause();
    else if (++naps > NAPS_MOST) exit(0);
    else sleep(NAP);
  }
}

/* Have those workers that live finish what they do and end, and start new ones. */
static void renew(void){
  __atomic_store_n(&crew->quit, 1);
  for (int i = 0; i < workers; i++) wait_child(child[i]);
  crew_start();
}

/* The main process waits until a word has come so far, and helps meanwhile. */
static void await(int* word, int least){
  int pauses = 0;
  while (__atomic_load_n(word) < least){
    if (work(1)) pauses = 0;
    else if (++pauses < PAUSES_MOST) pause();
    else {
      renew();
      pauses = 0;
    }
  }
}

void crew_show(void){
  int number = crew->posted + 1;
  /* Its place has to be free. */
  await(&crew->shown, number - SCENES);
  lock();
  crew->job[number % SCENES].stage = STAGE_MATTER;
  crew->posted = number;
  crew->changes++;
  unlock();
  if (__atomic_load_n(&crew->hurry)){
    __atomic_fetch_add(&crew->hurry, -1);
    await(&crew->moved, number);
  } else await(&crew->shown, number - 1);
  /* The scene that comes next was used by an older picture. */
  await(&crew->painted, number + 1 - SCENES);
  scene_turn();
}

void crew_help(void){
  if (!work(1)) pause();
}

void crew_rest(void){
  while (__atomic_load_n(&crew->shown) < crew->posted) if (!work(0)) pause();
}

void crew_share(void (*piece)(int number), int count){
  lock();
  crew->share = piece;
  crew->share_done = 0;
  crew->share_next = 0;
  crew->share_end = count;
  crew->changes++;
  unlock();
  while (__atomic_load_n(&crew->share_done) < count) if (!work(0)) pause();
}

int crew_init(void){
  crew = (struct Crew*)plat_shared_pages(sizeof(struct Crew));
  if (!crew) return -1;
  for (int i = 0; i < SCENES; i++){
    pictures[i] = (unsigned short*)plat_shared_pages(PICTURE_W * 240 * 2);
    if (!pictures[i]) return -1;
  }
  screen = (unsigned short*)get_pixel_fb();
  return (int)screen == -1 ? -1 : 0;
}

void crew_start(void){
  int home = pin_core(-1);
  workers = 0;
  crew->quit = 0;
  for (int i = 0; i < CREW_MAX; i++){
    if (pin_core(i + 1) < 0) break;
    int c = fork();
    if (c == 0){
      sound_forked();
      serve(i);
      exit(0);
    }
    if (c < 0) break;
    child[workers++] = c;
  }
  if (home >= 0) pin_core(0);
}

void crew_stop(void){
  crew_rest();
  __atomic_store_n(&crew->quit, 1);
  for (int i = 0; i < workers; i++) wait_child(child[i]);
  workers = 0;
}
