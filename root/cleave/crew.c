/* The worker processes and their one order at a time.
 *
 * The main process and up to three workers, each pinned to a core of its own,
 * share struct Crew. An order is posted by filling in its fields and then
 * raising `post`; memory is sequentially consistent (docs/ISA.md), so a worker
 * that sees the new post sees the fields. Workers claim pieces of the order by
 * atomic increment of `next`, and report by storing the order's number in
 * their slot of `done`. The main process posts again only when every slot
 * holds the current number, so the fields never change under a worker.
 *
 * The main process has time left when the display list of the next picture is
 * ready before the current one is drawn. It spends that on bands of the current
 * one like a worker, and the workers wait for the bands it has claimed as for
 * their own; but it does not wait for the refresh with them and copies nothing.
 *
 * A picture is drawn into memory and copied to the screen in one go. The
 * display reads the framebuffer once per refresh and then counts the refresh,
 * so a copy that starts right after the count changes cannot be seen half
 * done. If drawing took longer than a refresh the copy starts at once: better
 * a rare torn frame than halving the frame rate.
 *
 * Everything here runs in user mode. Workers make no system calls while there
 * is work, except to read the refresh counter and the time.
 *
 * Should the main process be killed, the workers end by themselves after
 * LOST_FRAMES refreshes, whether they wait for an order or for a band. */
#include "../crt/sys.h"
#include "../crt/atomic.h"
#include "../crt/unistd.h"
#include "fx.h"
#include "plat.h"
#include "level.h"
#include "surf.h"
#include "render.h"
#include "raster.h"
#include "models.h"
#include "tool.h"
#include "crew.h"

#define ORDER_DRAW 1
#define ORDER_PAINT 2                /* walls of the chamber: surf_job */
#define ORDER_WALLS 3                /* once at the start: surf_prepare */
#define ORDER_THINGS 4               /* and models_prepare */
#define ORDER_TOOL 5                 /* and tool_prepare */
#define ORDER_QUIT 6

#define BAND 8                       /* rows claimed at a time */
#define BANDS 30                     /* of them, the last one half empty */
#define SPINS 4096                   /* polls between two looks at the clock */
#define NAP_FRAMES 3                 /* idle this long, a worker starts to sleep */
#define LOST_FRAMES 1800             /* nothing happens for 30 s: the main process died;
                                        between two chambers there can be 15 s without
                                        an order */

struct Crew {
  int post;                          /* number of the current order */
  int order;
  int which;                         /* display list and picture */
  int next;                          /* first piece nobody has claimed */
  int pieces;
  int drawn;                         /* bands of the picture that are finished */
  int first;                         /* workers that have seen that it is complete */
  int copy_next;                     /* first strip of the screen not yet claimed */
  int go;                            /* order whose copying has begun */
  int shown;                         /* refresh the last picture was shown after */
  int count;                         /* pictures shown */
  int started;                       /* time the order was posted, in jiffies */
  int busy;                          /* jiffies spent drawing, for crew_busy */
  int done[CREW_MAX];
};

static struct Crew* crew;
static struct Frame* frames[2];
static unsigned short* pictures[2];
static unsigned short* screen;
static int workers;                  /* forked ones */
static int child[CREW_MAX];
static int current;                  /* display list being filled */

/* Draw bands of the current picture until all are claimed. */
static void draw_bands(void){
  int i;
  struct Frame* f = frames[crew->which];
  unsigned short* pic = pictures[crew->which];
  while ((i = __atomic_fetch_add(&crew->next, 1)) < BANDS){
    raster_rows(f, pic, i*BAND, fx_min((i+1)*BAND, SCR_H));
    __atomic_fetch_add(&crew->drawn, 1);
  }
}

/* Spin until a word has the value that somebody else is about to give it. */
static void await(int* word, int value){
  int spins = 0;
  int since = -1;                    /* refresh it was at the first look at the clock */
  while (__atomic_load_n(word) != value){
    if (++spins < SPINS) continue;
    int now = get_vga_frame_counter();
    spins = 0;
    if (since < 0) since = now;
    else if (now - since > LOST_FRAMES) exit(0);
  }
}

/* Do a share of the current order. */
static void work(void){
  int i;
  int order = crew->order;
  if (order != ORDER_DRAW){
    if (order == ORDER_PAINT){
      level_bind();
      surf_bind();
    }
    while ((i = __atomic_fetch_add(&crew->next, 1)) < crew->pieces){
      if (order == ORDER_PAINT) surf_job(i);
      else if (order == ORDER_WALLS) surf_prepare(i);
      else if (order == ORDER_THINGS) models_prepare(i);
      else tool_prepare(i);
    }
    return;
  }
  draw_bands();
  await(&crew->drawn, BANDS);
  /* The first to see that it is complete decides when to copy. */
  if (__atomic_fetch_add(&crew->first, 1) == 0){
    int shown = crew->shown;
    crew->busy += get_current_jiffies() - crew->started;
    while ((int)get_vga_frame_counter() == shown);
    crew->shown = get_vga_frame_counter();
    crew->count++;
    __atomic_store_n(&crew->go, crew->post);
  } else {
    await(&crew->go, crew->post);
  }
  unsigned short* pic = pictures[crew->which];
  while ((i = __atomic_fetch_add(&crew->copy_next, 1)) < BANDS){
    int at = i * BAND * SCR_W;
    copy_rows(screen + at, pic + at, fx_min(BAND, SCR_H - i * BAND) * 10);
  }
}

/* A worker's life. */
static void serve(int id){
  int seen = 0;
  int spins = 0;
  int since = get_vga_frame_counter();
  pin_core(id + 1);
  while (1){
    int post = __atomic_load_n(&crew->post);
    if (post != seen){
      seen = post;
      if (crew->order == ORDER_QUIT) exit(0);
      work();
      __atomic_store_n(&crew->done[id], post);
      since = get_vga_frame_counter();
      spins = 0;
    } else if (++spins >= SPINS){
      int idle = (int)get_vga_frame_counter() - since;
      spins = 0;
      if (idle > LOST_FRAMES) exit(0);
      if (idle > NAP_FRAMES) sleep(3);
    }
  }
}

void crew_wait(void){
  if (workers && crew->order == ORDER_DRAW) draw_bands();
  for (int i = 0; i < workers; i++) while (__atomic_load_n(&crew->done[i]) != crew->post) sleep(1);
}

/* Post an order whose fields are set, and without workers carry it out. Its
 * pieces are counted from `first`. */
static void post(int order, int first){
  crew->order = order;
  crew->next = first;
  crew->drawn = 0;
  crew->first = 0;
  crew->copy_next = 0;
  crew->started = get_current_jiffies();
  __atomic_store_n(&crew->post, crew->post + 1);
  if (!workers && order != ORDER_QUIT) work();
}

struct Frame* crew_frame(void){
  return frames[current];
}

void crew_draw(void){
  crew_wait();
  crew->which = current;
  post(ORDER_DRAW, 0);
  current = 1 - current;
}

/* Have jobs first..end of a kind done. */
static void run(int order, int first, int end){
  crew_wait();
  crew->pieces = end;
  post(order, first);
  crew_wait();
}

void crew_prepare(int walls, int things, int tool){
  run(ORDER_WALLS, 0, walls);
  run(ORDER_THINGS, 0, things);
  run(ORDER_TOOL, 0, tool);
}

void crew_paint(int before, int jobs){
  run(ORDER_PAINT, 0, before);
  run(ORDER_PAINT, before, jobs);
}

int crew_shown(void){ return crew->count; }

int crew_busy(void){ return crew->busy; }

void crew_blank(void){
  crew_wait();
  int* p = (int*)screen;
  for (int i = SCR_W * SCR_H / 2; i > 0; i--) *p++ = 0;
}

int crew_init(void){
  crew = (struct Crew*)plat_shared_pages(sizeof(struct Crew));
  frames[0] = (struct Frame*)plat_shared_pages(sizeof(struct Frame));
  frames[1] = (struct Frame*)plat_shared_pages(sizeof(struct Frame));
  pictures[0] = (unsigned short*)plat_shared_pages(SCR_W * 240 * 2);
  pictures[1] = (unsigned short*)plat_shared_pages(SCR_W * 240 * 2);
  if (!crew || !frames[0] || !frames[1] || !pictures[0] || !pictures[1]) return -1;
  screen = (unsigned short*)get_pixel_fb();
  return (int)screen == -1 ? -1 : 0;
}

void crew_start(void){
  int home = pin_core(-1);
  workers = 0;
  for (int i = 0; i < CREW_MAX; i++){
    if (pin_core(i + 1) < 0) break;
    int c = fork();
    if (c == 0){
      serve(i);
      exit(0);
    }
    if (c < 0) break;
    child[workers++] = c;
  }
  if (home >= 0) pin_core(0);
}

void crew_stop(void){
  crew_wait();
  post(ORDER_QUIT, 0);
  for (int i = 0; i < workers; i++) wait_child(child[i]);
  workers = 0;
}
