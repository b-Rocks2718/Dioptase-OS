/* The worker processes and their one order at a time.
 *
 * The main process and up to three workers, each pinned to a core of its own, share
 * struct Crew. An order is posted by filling in its fields and then raising `post`;
 * memory is sequentially consistent (docs/ISA.md), so a worker that sees the new post
 * sees the fields. Workers claim pieces of the order by atomic increment of `next` and
 * report by storing the order's number in their slot of `done`. The main process posts
 * again only when every slot holds the current number, so the fields never change under
 * a worker.
 *
 * A picture has three rounds, and nobody begins one before the last is complete: the
 * pieces of the fan, each with the models in it; the rows of the picture, made from the
 * fan, with what lies over them; and the copy to the screen. The main process, when the
 * next frame is ready before this picture is drawn, helps with the first two.
 *
 * The display reads the framebuffer once per refresh and then counts the refresh, so a
 * copy that starts right after the count changes cannot be seen half done. If drawing
 * took longer than a refresh the copy starts at once: better a rare torn picture than
 * half the rate.
 *
 * A worker without an order looks for a piece of the long job that is to be done
 * between pictures (`later`). A picture that is posted meanwhile waits for one piece at
 * most.
 *
 * Everything here runs in user mode. Workers make no system calls while there is work,
 * except to read the refresh counter and the time. Should the main process be killed,
 * they end by themselves after LOST_FRAMES refreshes. */
#include "../crt/sys.h"
#include "../crt/atomic.h"
#include "../crt/unistd.h"
#include "geo.h"
#include "plat.h"
#include "crew.h"
#include "win.h"

#define ORDER_DRAW 1
#define ORDER_JOB 2
#define ORDER_QUIT 3

#define BAND 8                       /* rows claimed at a time */
#define BANDS 30                     /* of them, the last one half empty */
#define SPINS 4096                   /* polls between two looks at the clock */
#define NAP_FRAMES 3                 /* idle this long, a worker starts to sleep */
#define LOST_FRAMES 1800             /* nothing happens for 30 s: the main process died */

/* What the processes tell one another, in shared memory. */
struct Crew {
  int post;                          /* number of the current order */
  int order;
  int which;                         /* the frame; or the job */
  int step;
  int next;                          /* first piece nobody has claimed */
  int pieces;
  int drawn;                         /* pieces that are finished */
  int rows_next;                     /* the same for the rows */
  int rows_done;
  int first;                         /* workers that have seen that the picture is complete */
  int copy_next;
  int go;                            /* order whose copying has begun */
  int shown;                         /* refresh the last picture was shown after */
  int count;                         /* pictures shown */
  int started;                       /* time the order was posted, in jiffies */
  int busy;                          /* jiffies spent drawing */
  int done[CREW_MAX];
  /* The job between pictures. */
  int later;                         /* which; 0 for none */
  int later_step;
  int later_pieces;
  int later_next;
  int later_done;
  int late[6];                       /* pictures by the refreshes they took, 1, 2, more; with tiles missing 3 on */
  int at_x;                          /* where the window was when the picture was posted */
  int at_z;
  int missing;                       /* tiles that were, then */
  int hurry;                         /* pieces between pictures that each worker owes after this one */
};

static struct Crew* crew;
static struct Frame* frames[2];
static unsigned short* pictures[2];
static unsigned short* screen;
static int workers;                  /* forked ones */
static int child[CREW_MAX];
static int current;                  /* the frame being filled in */

void land_rows(int seed, int z0, int z1);

/* Do one piece of a long job. */
static void job_piece(int job, int step, int piece){
  blocks_follow();
  win_follow();
  if (job == JOB_LIGHT) light_piece(step, piece);
  else if (job == JOB_COLUMNS) world_rows(piece * 8, piece * 8 + 8);
  else if (job == JOB_FACES){
    win_faces_begin(1);
    light_day(piece * 2, piece * 2 + 2);
    light_faces(piece * 2, piece * 2 + 2);
    win_faces_end();
  } else if (job == JOB_SHADE) tables_shade(piece * 4, piece * 4 + 4, step);
  else if (job == JOB_RELIGHT) light_work();
  else if (job == JOB_LAND) land_rows(step, piece * 8, piece * 8 + 8);
  else if (job == JOB_TILE) win_piece(step, piece);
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

/* A share of the picture: pieces of the fan, then rows. */
static void draw_share(void){
  int i;
  struct Frame* f = frames[crew->which];
  unsigned short* pic = pictures[crew->which];
  blocks_follow();
  win_at(crew->at_x, crew->at_z);
  g_view = f->view;
  g_sky_pix = f->view->sky;
  /* The same immutable setting for every piece, even on the main
   * process. The view may be reused by the next frame, so it cannot
   * hold a changing per-picture choice. */
  g_render_step = f->detail;
  if (f->still == STILL_AGAIN){
    /* Behind a page: the world as it was a moment ago. */
    while ((i = __atomic_fetch_add(&crew->rows_next, 1)) < BANDS){
      overlay_still(f, pic, i * BAND, fx_min((i + 1) * BAND, VIEW_H));
      __atomic_fetch_add(&crew->rows_done, 1);
    }
    return;
  }
  render_begin(&f->cam);
  models_begin(f);
  while ((i = __atomic_fetch_add(&crew->next, 1)) < crew->pieces){
    render_item(i);
    models_item(i);
    __atomic_fetch_add(&crew->drawn, 1);
  }
  await(&crew->drawn, crew->pieces);
  overlay_begin(f);
  while ((i = __atomic_fetch_add(&crew->rows_next, 1)) < BANDS){
    render_present(pic, i * BAND, fx_min((i + 1) * BAND, VIEW_H));
    overlay_rows(f, pic, i * BAND, fx_min((i + 1) * BAND, VIEW_H));
    __atomic_fetch_add(&crew->rows_done, 1);
  }
}

/* Do a share of the current order. */
static void work(void){
  int i;
  if (crew->order == ORDER_JOB){
    while ((i = __atomic_fetch_add(&crew->next, 1)) < crew->pieces) job_piece(crew->which, crew->step, i);
    return;
  }
  draw_share();
  await(&crew->rows_done, BANDS);
  /* The first to see that it is complete decides when to copy. */
  if (__atomic_fetch_add(&crew->first, 1) == 0){
    int shown = crew->shown;
    crew->busy += get_current_jiffies() - crew->started;
    while ((int)get_vga_frame_counter() == shown);
    crew->shown = get_vga_frame_counter();
    crew->late[fx_min(crew->shown - shown, 3) - 1 + (crew->missing ? 3 : 0)] += 1;
    crew->count++;
    __atomic_store_n(&crew->go, crew->post);
  } else await(&crew->go, crew->post);
  unsigned short* pic = pictures[crew->which];
  while ((i = __atomic_fetch_add(&crew->copy_next, 1)) < BANDS){
    int at = i * BAND * VIEW_W;
    copy_words((unsigned*)(screen + at), (unsigned*)(pic + at), (unsigned)(fx_min(BAND, VIEW_H - i * BAND) * VIEW_W / 2));
  }
}

/* Do one piece of the job between pictures. Returns 0 if there is none to be had. */
static int later_job(void){
  int job = __atomic_load_n(&crew->later);
  if (job == 0 || crew->later_next >= crew->later_pieces) return 0;
  int i = __atomic_fetch_add(&crew->later_next, 1);
  if (i >= crew->later_pieces) return 0;
  /* If a new job has begun since the first look, the piece is one of that: its fields
   * are there, and in a moment its number is. */
  while ((job = __atomic_load_n(&crew->later)) == 0);
  job_piece(job, crew->later_step, i);
  __atomic_fetch_add(&crew->later_done, 1);
  return 1;
}

/* A piece of anything that is done between pictures: tiles and light of the endless world
 * (win.c) most of the time, but in every fourth turn the job comes first. */
static int later_piece(void){
  static unsigned turn;
  turn += 1;
  if ((turn & 3) == 0 && later_job()) return 1;
  return win_work() || ((turn & 3) && later_job());
}

int crew_alone(void){ return !workers; }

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
      int owed = crew->order == ORDER_DRAW ? crew->hurry : 0;
      work();
      __atomic_store_n(&crew->done[id], post);
      /* The next picture may be posted already. The others begin it alone. */
      while (owed > 0 && later_piece()) owed -= 1;
      since = get_vga_frame_counter();
      spins = 0;
    } else if (later_piece()){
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
  if (workers && crew->order == ORDER_DRAW && crew->post){
    draw_share();
    win_follow();
  }
  for (int i = 0; i < workers; i++) while (__atomic_load_n(&crew->done[i]) != crew->post) sleep(1);
}

/* Post an order whose fields are set, and without workers carry it out. */
static void post(int order){
  crew->order = order;
  crew->next = 0;
  crew->drawn = 0;
  crew->rows_next = 0;
  crew->rows_done = 0;
  crew->first = 0;
  crew->copy_next = 0;
  crew->started = get_current_jiffies();
  __atomic_store_n(&crew->post, crew->post + 1);
  if (!workers && order != ORDER_QUIT) work();
}

struct Frame* crew_frame(void){ return frames[current]; }

/* Judge completed drawings only, after crew_wait. The main process
 * alone tracks the last elapsed drawing cost. Two slow pictures reduce
 * detail. A lower threshold and a longer run of cheap pictures restore
 * it, so that a single expensive heading does not start an oscillation.
 * Once still for three frames, restore one step per picture. */
#define SLOW_DRAW 90                 /* busy jiffies out of 100 at 30 Hz */
#define CHEAP_DRAW 62
#define SLOW_RUN 2
#define CHEAP_RUN 8
#define STILL_RUN 3
/* Choose the render detail step for the next frame from recent worker busy time and camera motion. */
static int next_detail(struct Camera* eye){
  static unsigned previous_busy;
  static int slow;
  static int cheap;
  static int still;
  struct Frame* last = frames[1 - current];
  struct Camera* old = &last->cam;
  int step = last->detail;
  unsigned took = (unsigned)crew->busy - previous_busy;
  previous_busy = (unsigned)crew->busy;
  if (!crew->count) return 0;
  if (eye->x == old->x && eye->y == old->y && eye->z == old->z &&
      eye->yaw == old->yaw && eye->pitch == old->pitch){
    slow = 0;
    cheap = 0;
    if (still < STILL_RUN) still += 1;
    if (still == STILL_RUN && step) step -= 1;
  } else {
    still = 0;
    slow = took > SLOW_DRAW && step < DETAIL_STEPS - 1 ? slow + 1 : 0;
    cheap = took < CHEAP_DRAW && step ? cheap + 1 : 0;
    if (slow == SLOW_RUN){
      slow = 0;
      step += 1;
    } else if (cheap == CHEAP_RUN){
      cheap = 0;
      step -= 1;
    }
  }
  return step;
}

/* current selects the frame being filled. Its partner holds the last decision. */
int crew_detail(void){ return frames[1 - current]->detail; }

void crew_draw(void){
  crew_wait();
  /* The previous camera and busy count are stable. Publish the choice
   * with the rest of the frame through the existing order barrier. */
  frames[current]->detail = next_detail(&frames[current]->cam);
  crew->which = current;
  crew->pieces = frames[current]->view->item_count;
  /* This is the view in use from now on: tables_view makes the next one in the other. */
  g_view = frames[current]->view;
  g_sky_pix = g_view->sky;
  crew->hurry = win_hurry();
  crew->missing = win_waiting();
  crew->at_x = win_x;
  crew->at_z = win_z;
  post(ORDER_DRAW);
  current = 1 - current;
}

void crew_job(int job, int step, int pieces){
  if (!crew){
    /* A test that has no crew at all. */
    for (int i = 0; i < pieces; ++i) job_piece(job, step, i);
    return;
  }
  crew_wait();
  crew->which = job;
  crew->step = step;
  crew->pieces = pieces;
  post(ORDER_JOB);
  /* The main process does its share, too. */
  if (workers) work();
  crew_wait();
}

int crew_later_left(void){
  if (!crew || crew->later == 0) return 0;
  if (!workers) later_job();
  int left = crew->later_pieces - __atomic_load_n(&crew->later_done);
  if (left == 0) crew->later = 0;
  return left;
}

int crew_prompt;

void crew_later(int job, int step, int pieces){
  if (crew_prompt){
    crew_job(job, step, pieces);
    return;
  }
  crew_settle();
  crew->later_step = step;
  crew->later_done = 0;
  crew->later_pieces = pieces;
  __atomic_store_n(&crew->later_next, 0);
  __atomic_store_n(&crew->later, job);
}

void crew_settle(void){
  while (crew_later_left()) if (workers) sleep(1);
}

int crew_shown(void){ return crew->count; }
int crew_busy(void){ return crew->busy; }
int* crew_late(void){ return crew->late; }
unsigned short* crew_picture(void){ return pictures[crew->which & 1]; }
unsigned short* crew_before(void){ return pictures[1 - (crew->which & 1)]; }

int crew_init(void){
  crew = (struct Crew*)plat_shared_pages(sizeof(struct Crew));
  for (int i = 0; i < 2; ++i){
    frames[i] = (struct Frame*)plat_shared_pages(sizeof(struct Frame));
    pictures[i] = (unsigned short*)plat_shared_pages(VIEW_W * VIEW_H * 2);
    if (!frames[i] || !pictures[i]) return -1;
    frames[i]->view = g_view;
  }
  if (!crew) return -1;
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
  post(ORDER_QUIT);
  for (int i = 0; i < workers; i++) wait_child(child[i]);
  workers = 0;
}
