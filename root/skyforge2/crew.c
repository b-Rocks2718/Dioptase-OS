/* The parent builds the next frame, its projected lists and the plan for
 * the land while the children render the published bank. It then helps them
 * finish. One ring and screen suffice because only one order draws.
 *
 * An order has three stages with a barrier behind each: the rays, bands of the
 * screen (from ring to picture, then all that is drawn over it), the copy. The land
 * is no stage: new tiles, columns of the sky and a patch of the shadows are
 * done by whoever would wait at a barrier, and what is left after the copy. The
 * rays do not reach tiles that are only coming. After a cut there is nothing
 * old to look at, so then the land comes first, behind a barrier of its own,
 * but no more of it than one has to see at once (relief.c). While a page covers the
 * whole picture (Frame.covered) no rays are cast at all: then a cut costs no picture
 * any time, and crew_settled says when the land behind the page is ready.
 *
 * These are pinned user processes with inherited shared mappings. They
 * never change the MMU or mask interrupts. A partial fork is acceptable,
 * including no children. The host runs the same stages synchronously. */
#include "crew.h"
#include "effort.h"
#include "land_load.h"
#include "plat.h"
#ifndef HOST_BUILD
#include "../crt/sys.h"
#include "../crt/atomic.h"
#include "../crt/unistd.h"
#define TAKE(p) __atomic_fetch_add(p, 1)
#define READ(p) __atomic_load_n(p)
#else
#define TAKE(p) ((*(p))++)
#define READ(p) (*(p))
#endif

#define WORKERS 3
#define RAY_JOB 8
#define BAND_JOB 16                  /* one row of interpolation squares */
#define BANDS ((VIEW_H + BAND_JOB - 1) / BAND_JOB)
#define COPY_JOB 8
#define COPIES ((VIEW_H + COPY_JOB - 1) / COPY_JOB)
#define SPINS 4096
#define FIRST_REDUCTION 4            /* until the load is known: better a little coarse than slow at first */
#define LOST_FRAMES 1800             /* abandon a stalled barrier after 30 seconds */

/* All mutable synchronization words are aligned 32-bit sequentially consistent
 * atomics. Only the parent resets counters, after acquiring all done stores. */
struct Crew {
  int cut;                           /* the rays must wait for the land */
  int covered;                       /* nobody sees the land in this order */
  int bank;                          /* immutable from post to last child acknowledgement */
  int depth;                         /* one dive decision before the next game beat */
  int hands;
  int post;
  int quit;
  int unpack;
  int tiles;
  int sky;
  int columns;
  int reduction;
  unsigned epoch;                    /* skips eight on a cut, invalidating distant samples */
  int done[WORKERS];
  int next[STAGES];
  int finished[STAGES];
  int ready[STAGES];                 /* released only after all claimed jobs finish */
  int ticks[STAGES];
  int began;
  int shown;
  int count;
  struct Frame frame[2];
};

static struct Crew* team;
static int writing;                  /* parent-private slot for the next order */
static int pending;                  /* parent owes help and reclamation */
static struct Effort budget;         /* parent only, read after the last completion */
static int previous_cost;
static int dive;                     /* the last decision about air or water */
static struct Hour painted;          /* the light that the sky was painted in when it was last new all round */
static int sky_owed;                 /* columns that are still in another light */
static int ignore_cost;
#ifndef HOST_BUILD
static int children[WORKERS];
static unsigned short* screen;

/* A lost parent must not leave three spinning cores. The counter is read
 * through the CRT, never by mapping the page containing the other devices. */
static void await(int* word, int value){
  unsigned since = get_vga_frame_counter();
  int spins = 0;
  while (__atomic_load_n(word) != value){
    if (++spins == SPINS){
      spins = 0;
      if (get_vga_frame_counter() - since > LOST_FRAMES) exit(1);
    }
  }
}
#endif

/* One job of the land, if there is one left. A tile, a column of the sky and a patch of the shadows each have one
 * writer. The rays may read them meanwhile: whole words, old or new. */
static int land_job(struct Frame* f){
  if (READ(&team->next[LAND_STAGE]) >= team->tiles + team->columns) return 0;
  int i = TAKE(&team->next[LAND_STAGE]);
  if (i >= team->tiles + team->columns) return 0;
  if (i < team->columns) sky_range(&f->hour, (team->sky + i) % RING_TURN, 1, f->time);
  else relief_job(i - team->columns);
  return 1;
}

/* Report all jobs this hand has finished in one SC addition. A hand
 * with no jobs contributes nothing. The last job owner acquires every
 * preceding completion, records time and releases the next stage. Thus
 * even a single child can make progress while the parent is in the game.
 * Each stage has at least one job, including an empty high-view ray job.
 * Whoever has to wait for the others works on the land. Nobody waits for
 * the end of the copy but the parent, in reclaim. */
static void finish(struct Frame* f, int stage, int done, int jobs){
#ifndef HOST_BUILD
  if (!done || __atomic_fetch_add(&team->finished[stage], done) + done != jobs){
    if (stage == COPY_STAGE) return;
    if (stage != LAND_STAGE) while (!__atomic_load_n(&team->ready[stage]) && land_job(f));
    await(&team->ready[stage], 1);
    return;
  }
#endif
  if (stage == LAND_STAGE) relief_survey(team->bank, 1);
  int now = plat_clock();
#ifndef HOST_BUILD
  __atomic_store_n(&team->ticks[stage], team->ticks[stage] + now - team->began);
  if (stage == BAND_STAGE){
    /* One owner gates the copy on a fresh VGA count. No write to the
     * device and no assumption about the exact instant of scanout. */
    while ((int)get_vga_frame_counter() == team->shown);
    team->shown = get_vga_frame_counter();
    now = plat_clock();
  }
  if (stage == COPY_STAGE) TAKE(&team->count);
  team->began = now;
  __atomic_store_n(&team->ready[stage], 1);
#else
  (void)f;
  (void)done;
  (void)jobs;
  team->ticks[stage] += now - team->began;
  team->began = now;
  if (stage == COPY_STAGE) ++team->count;
#endif
}

/* Each claim owns a disjoint column range, tile or row band. A late hand
 * still builds its private view before it touches the ring or the warp.
 * A band is drawn over as soon as it is warped, while it is at hand: nothing
 * reads another band's pixels or depths.
 * The inherited framebuffer maps physical 0x7fc0000..0x7fe57ff. Copy only
 * the first 236 rows of 0x0BGR pixels. A late copy can tear. */
static void draw(void){
  struct Frame* f = &team->frame[team->bank];
  int i, done = 0;
  picture_bank(team->bank);
  relief_bank(team->bank);
  relief_hour(&f->hour);
  if (team->cut && !READ(&team->ready[LAND_STAGE])){
    while (land_job(f)) ++done;
    finish(f, LAND_STAGE, done, team->tiles + team->columns);
  }
  if (!READ(&team->ready[BAND_STAGE])){
    int seen = !team->covered;
    if (seen){
      march_quality(team->reduction, team->epoch);
      march_dive(&f->cam, team->depth, 1);
      march_begin(&f->cam, &f->hour, f->time);
    }
    int jobs = seen && g_columns ? (g_columns + RAY_JOB - 1) / RAY_JOB : 1;
    done = 0;
    while ((i = TAKE(&team->next[RAY_STAGE])) < jobs){
      if (seen && g_columns) march_columns(i * RAY_JOB, fx_min((i + 1) * RAY_JOB, g_columns));
      ++done;
    }
    finish(f, RAY_STAGE, done, jobs);
    done = 0;
    while ((i = TAKE(&team->next[BAND_STAGE]) * BAND_JOB) < VIEW_H){
      int end = fx_min(i + BAND_JOB, VIEW_H);
      if (seen) warp_rows(&f->cam, i, end);
      picture_draw(f, i, end);
      ++done;
    }
    finish(f, BAND_STAGE, done, BANDS);
  }
  done = 0;
#ifndef HOST_BUILD
  while ((i = TAKE(&team->next[COPY_STAGE]) * COPY_JOB) < VIEW_H){
    int at = i * VIEW_W;
    int rows = fx_min(COPY_JOB, VIEW_H - i);
    copy_words((unsigned*)(screen + at), (unsigned*)(g_pic + at), rows * VIEW_W / 2);
    ++done;
  }
#endif
  finish(f, COPY_STAGE, done, COPIES);
  while (land_job(f));
}

/* No job shares a block with another, including its stamp bases. */
static void unpack(void){
  int i;
  while ((i = TAKE(&team->next[LAND_STAGE]) * 16) < LAND_BLOCKS) land_unpack(i, i + 16);
}

#ifndef HOST_BUILD
/* Pinning is inherited. While idle, poll less often after three refreshes.
 * A worker acknowledges only after its last access to the current queues. */
static void serve(int id){
  int seen = 0, spins = 0;
  unsigned since = get_vga_frame_counter();
  for (;;){
    int post = __atomic_load_n(&team->post);
    if (post != seen){
      if (team->quit) exit(0);
      if (team->unpack) unpack();
      else draw();
      seen = post;
      __atomic_store_n(&team->done[id], post);
      since = get_vga_frame_counter();
      spins = 0;
    } else if (++spins == SPINS){
      unsigned idle = get_vga_frame_counter() - since;
      if (idle > LOST_FRAMES) exit(0);
      if (idle > 3) sleep(3);
      spins = 0;
    }
  }
}
#endif

/* Completion releases a stage. Acknowledgement also rules out any
 * further queue and bank reads, including by a preempted late hand. */
static void reclaim(void){
#ifndef HOST_BUILD
  for (int i = 0; i < team->hands - 1; ++i) await(&team->done[i], team->post);
#endif
}

/* Join the live order, then restore the parent's unposted bank. */
void crew_wait(void){
  if (!pending) return;
  draw();
  reclaim();
  relief_survey(team->bank, 0);
  pending = 0;
  picture_bank(writing);
  relief_bank(writing);
}

/* Only the parent may fill this frame. Its lists are selected as well. */
struct Frame* crew_frame(void){ return &team->frame[writing]; }

/* A page may read the completed screen until the next publication. */
unsigned short* crew_picture(void){
  crew_wait();
  return g_pic;
}

/* Count complete copies only. */
int crew_shown(void){ return READ(&team->count); }

/* Per-stage timing for the benchmark, updated by the last job owner. */
int crew_time(int stage){ return READ(&team->ticks[stage]); }

/* Sum drawing time without refresh waits or copies. */
int crew_busy(void){ return crew_time(LAND_STAGE) + crew_time(RAY_STAGE) + crew_time(BAND_STAGE); }

/* After land_open and crew_start, before any game or renderer reads the map.
 * Acquire the last done store before the parent takes ownership again. */
void crew_unpack(void){
  crew_wait();
  relief_forget();
  team->next[LAND_STAGE] = 0;
  team->unpack = 1;
#ifndef HOST_BUILD
  __atomic_store_n(&team->post, team->post + 1);
#endif
  unpack();
  reclaim();
  team->unpack = 0;
}

#define SKY_COLUMNS 4
#define SKY_CATCHES_UP 24
#define SKY_HIDDEN 64
#define SKY_BEFORE 576               /* half the turn */
#define STILL 8

/* Whether the land and the sky round the last eye are complete, so that a page may open its shutters. */
int crew_settled(void){ return relief_settled() && sky_owed <= RING_TURN - SKY_BEFORE; }

/* How far two colours of the sky are apart. */
static int apart(unsigned a, unsigned b){
  return fx_abs((int)(a >> 16 & 255) - (int)(b >> 16 & 255)) + fx_abs((int)(a >> 8 & 255) - (int)(b >> 8 & 255)) +
    fx_abs((int)(a & 255) - (int)(b & 255));
}

/* The first column of the half of the sky before the eye. */
static int sky_ahead(struct Frame* f){
  int middle = (fx_atan2(f->cam.ahead[1], f->cam.ahead[0]) & ANGLE_MASK) * RING_TURN >> 16;
  return (middle - SKY_BEFORE / 2 + RING_TURN) % RING_TURN;
}

/* After a cut into another light the sky begins anew with what is before the eye. Else it goes round for ever, a few
 * columns a picture, faster while part of it is old. The first column goes to *first. */
static int sky_columns(struct Frame* f, int* first){
  static int next;
  static struct Hour last;
  static int before_eye;             /* columns left of the round before the eye */
  static int still = STILL;          /* orders since the light has last changed; it may do so every second one */
  struct Hour* h = &f->hour;
  /* While the hour moves only the half before the eye goes round, so that nobody sees where it begins. */
  if (last.sun_up != h->sun_up || last.sun_yaw != h->sun_yaw || last.sky_low != h->sky_low || last.sky_top != h->sky_top) still = 0;
  else if (still < STILL) ++still;
  last = *h;
  if (still < STILL && !f->reset){
    if (before_eye <= 0){
      next = sky_ahead(f);
      before_eye = SKY_BEFORE;
    }
    before_eye -= SKY_CATCHES_UP;
    sky_owed = RING_TURN;
  } else before_eye = 0;
  int n = f->covered ? SKY_HIDDEN : sky_owed ? SKY_CATCHES_UP : team->reduction >= 4 ? SKY_COLUMNS / 2 : SKY_COLUMNS;
  if (f->reset && (!team->epoch || painted.biome != h->biome || painted.rain != h->rain || painted.clouds != h->clouds ||
      fx_abs(painted.night - h->night) > 8 || fx_abs(painted.sun_up - h->sun_up) > DEGREES(1) ||
      fx_abs(fx_turn(painted.sun_yaw & ANGLE_MASK, h->sun_yaw & ANGLE_MASK)) > DEGREES(2) || apart(painted.glow, h->glow) > 12 ||
      apart(painted.sky_top, h->sky_top) + apart(painted.sky_middle, h->sky_middle) + apart(painted.sky_low, h->sky_low) > 24)){
    next = sky_ahead(f);
    sky_owed = RING_TURN;
    if (!f->covered) n = SKY_BEFORE;
  }
  if (!sky_owed || sky_owed == RING_TURN) painted = *h;
  *first = next;
  next = (next + n) % RING_TURN;
  sky_owed = fx_max(0, sky_owed - n);
  return n;
}

/* Parent-private travel over four orders, measured in 1/256 m. Hold the
 * fast setting for a second after a tight turn or a short burst of boost,
 * so a momentary brake does not restart both fine windows. */
static int racing(struct Frame* f){
  static int x, y, travel, count, hold;
  int dx = fx_abs((f->cam.x >> 8) - x);
  int dy = fx_abs((f->cam.y >> 8) - y);
  x = f->cam.x >> 8;
  y = f->cam.y >> 8;
  if (f->reset || f->effort_most || f->under || f->covered){
    travel = count = hold = 0;
    return 0;
  }
  int longer = dx > dy ? dx : dy;
  travel += longer + ((dx + dy - longer) * 3 >> 3);
  if (hold) --hold;
  if (++count == 4){
    if (travel >= 5 * 256) hold = 60;
    travel = count = 0;
  }
  return hold;
}

/* Everything of the next order that can be worked out while the children
 * still draw the last one. The plan and the lists are the free bank's.
 * Averages and nearby shadows are changed under the eyes of the last tiles: each
 * of those that a change touches is painted once more in this plan.
 * The light on figures is that of the shadows as they are now. */
static int prepare(struct Frame* f){
  relief_hour(&f->hour);
  relief_time(f->time);
  int fast = racing(f);
  relief_budget(f->covered ? RELIEF_HIDDEN : fast ? 4 : f->effort_most ? 0 : team->reduction >= 4 ? 3 : team->reduction ? 2 : 1);
  int cut = f->reset ? f->covered ? RELIEF_CUT_HIDDEN : RELIEF_CUT : 0;
  int tiles = relief_prepare(&f->cam, cut, cut != RELIEF_CUT);
  picture_prepare(f);
  return tiles;
}

/* Publish the parent's frame. It takes the last picture's place at the
 * children as soon as that is on the screen. A cut waits first, since it
 * paints much of the land at once, and is finished before the game may go on.
 * It keeps the detail that the load allows, and does not count for it. */
void crew_draw(void){
  struct Frame* f = crew_frame();
  int cut = f->reset && !f->covered, pinned = f->effort_most || f->covered;
  if (cut) crew_wait();
  /* The parent helps with older orders in between, which leaves their side of the water behind. */
  march_dive(&f->cam, dive, 1);
  dive = march_dive(&f->cam, f->under, f->reset);
  int tiles = prepare(f), sky;
  int columns = sky_columns(f, &sky);
  crew_wait();
  for (int i = 0; i < STAGES; ++i){
    team->next[i] = 0;
    team->finished[i] = 0;
    team->ready[i] = 0;
  }
  team->began = plat_clock();
  team->bank = writing;
  team->cut = cut;
  team->covered = f->covered;
  team->depth = dive;
  int cost = crew_busy();
  if (pinned) team->reduction = 0;
  else team->reduction = f->reset || ignore_cost ? budget.reduction : adapt(&budget, cost - previous_cost, 0);
  team->epoch += f->reset || pinned ? 8 : 1;
  ignore_cost = f->reset || pinned;
  previous_cost = cost;
  team->tiles = tiles;
  team->sky = sky;
  team->columns = columns;
  /* Release the immutable order. Keep single-hand rendering synchronous. */
  pending = 1;
#ifndef HOST_BUILD
  __atomic_store_n(&team->post, team->post + 1);
  if (team->hands > 1){
    writing ^= 1;
    picture_bank(writing);
    relief_bank(writing);
    if (!cut) return;
  }
#endif
  crew_wait();
}

/* Allocate the renderer and map the display before any fork. */
int crew_init(void){
  team = (struct Crew*)plat_shared_pages(sizeof(struct Crew));
  g_pic = (unsigned short*)plat_shared_pages(VIEW_W * VIEW_H * 2);
  g_deep = (unsigned short*)plat_shared_pages(VIEW_W * VIEW_H * 2);
  if (!team || !g_pic || !g_deep || relief_init() || sky_init() || march_init() || figures_load()) return -1;
#ifndef HOST_BUILD
  screen = (unsigned short*)get_pixel_fb();
  if ((int)screen == -1) return -1;
#endif
  team->hands = 1;
  writing = pending = 0;
  budget.reduction = FIRST_REDUCTION;
  picture_bank(writing);
  relief_bank(writing);
  return 0;
}

/* Each child inherits a different core. The first post publishes the final
 * number of hands. A failed pin or fork just leaves fewer workers. */
void crew_start(void){
#ifndef HOST_BUILD
  for (int i = 0; i < WORKERS; ++i){
    if (pin_core(i + 1) < 0) break;
    int pid = fork();
    if (!pid) serve(i);
    if (pid < 0) break;
    children[i] = pid;
    ++team->hands;
  }
  pin_core(0);
#endif
}

/* Stop only between pictures, with the shared mappings still live. */
void crew_stop(void){
  crew_wait();
#ifndef HOST_BUILD
  team->quit = 1;
  __atomic_store_n(&team->post, team->post + 1);
  for (int i = 0; i < team->hands - 1; ++i) wait_child(children[i]);
#endif
}
