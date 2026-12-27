/* The worker processes.
 *
 * The main process and up to three workers, each pinned to a core of its own, share struct
 * Crew. An order is posted by filling in its fields and then raising `post`; memory is
 * sequentially consistent, so a worker that sees the new post sees the fields.
 * It reports by storing the order's number in its slot of `done`, and the main process posts
 * again only when every slot holds the current number, so the fields never change under a
 * worker.
 *
 * A picture is cut into as many bands of rows as there are processes, and each draws its own
 * from beginning to end. How high the bands are follows from how long each took for the one
 * before: whoever was late gets fewer rows. The main process gets the topmost band, which is
 * the smallest, because it has the game to think about as well, and draws it when that is
 * done.
 *
 * The display reads the framebuffer once per refresh and then counts the refresh, so a copy
 * that starts right after the count changes cannot be seen half done. If drawing took longer
 * than a refresh the copy starts at once: better a rare torn picture than half the rate.
 *
 * Everything here runs in user mode. Workers make no system calls while there is work,
 * except to read the refresh counter and the time. Should the main process be killed, they
 * end by themselves after LOST_FRAMES refreshes. */
#include "../crt/sys.h"
#include "../crt/atomic.h"
#include "../crt/unistd.h"
#include "../crt/string.h"
#include "fx.h"
#include "plat.h"
#include "crew.h"

#define ORDER_DRAW 1
#define ORDER_REGION 2
#define ORDER_QUIT 3

#define SPINS 4096                   /* polls between two looks at the clock */
#define NAP_FRAMES 3                 /* idle this long, a worker starts to sleep */
#define LOST_FRAMES 1800             /* nothing happens for 30 s: the main process died */
#define HANDS 4                      /* CREW_MAX + 1 */
#define EDGES 5                      /* and one more */
#define COPY_ROWS 8                  /* copied to the screen at a time */
#define COPIES 30
#define BAND_LEAST 12                /* rows */
#define PATH_MAX 64

/* What the processes tell one another, in shared memory. */
struct Crew {
  int hands;                         /* main process and successful forks */
  int post;                          /* number of the current order */
  int order;
  int which;                         /* the frame */
  int drawn;                         /* bands that are finished */
  int first;                         /* those who have seen that the picture is complete */
  int copy_next;
  int go;                            /* order whose copying has begun */
  int shown;                         /* refresh the last picture was shown after */
  int count;                         /* pictures shown */
  int started;                       /* time the order was posted, in jiffies */
  int busy;                          /* jiffies spent drawing */
  int dark;
  int done[CREW_MAX];
  int edge[EDGES];                   /* the first row of each band */
  int took[HANDS];                   /* jiffies its owner needed for it, main process first */
  char path[PATH_MAX];
};

static struct Crew* crew;
static struct Frame* frames[2];
static unsigned short* pictures[2];
static unsigned short* depths;
static unsigned short* screen;
static int workers;                  /* forked ones */
static int child[CREW_MAX];
static int current;                  /* the frame being filled in */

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

/* Draw band `who` of the picture, and help to show it when all are complete. */
static void draw_band(int who){
  int i;
  int hands = crew->hands;
  int began = get_current_jiffies();
  g_pic = pictures[crew->which];
  g_deep = depths;
  picture_draw(frames[crew->which], crew->edge[who], crew->edge[who + 1]);
  crew->took[who] = get_current_jiffies() - began;
  __atomic_fetch_add(&crew->drawn, 1);
  await(&crew->drawn, hands);
  /* The first to see that it is complete decides when to copy. */
  if (__atomic_fetch_add(&crew->first, 1) == 0){
    int shown = crew->shown;
    crew->busy += get_current_jiffies() - crew->started;
    while ((int)get_vga_frame_counter() == shown);
    crew->shown = get_vga_frame_counter();
    crew->count++;
    __atomic_store_n(&crew->go, crew->post);
  } else await(&crew->go, crew->post);
  while ((i = __atomic_fetch_add(&crew->copy_next, 1)) < COPIES){
    int at = i * COPY_ROWS * VIEW_W;
    int rows = fx_min(COPY_ROWS, VIEW_H - i * COPY_ROWS);
    copy_words((unsigned*)(screen + at), (unsigned*)(g_pic + at), (unsigned)(rows * VIEW_W / 2));
  }
}

/* Take over a region. */
static void take_region(void){
  region_load(crew->path);
  draw_tables(crew->dark & 255, crew->dark >> 8 & 255, crew->dark >> 16 & 255);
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
      if (crew->order == ORDER_REGION) region_load(crew->path);
      else draw_band(id + 1);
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
  for (int i = 0; i < workers; i++) while (__atomic_load_n(&crew->done[i]) != crew->post) sleep(1);
}

/* Post an order whose fields are set. */
static void post(int order){
  crew->order = order;
  crew->drawn = 0;
  crew->first = 0;
  crew->copy_next = 0;
  crew->started = get_current_jiffies();
  __atomic_store_n(&crew->post, crew->post + 1);
}

struct Frame* crew_frame(void){ return frames[current]; }

/* Move the borders between the bands so that all would have needed the same time for the
 * last picture; a third of the way at once, for pictures differ. */
static void bands_set(void){
  int hands = crew->hands;
  int rate[HANDS];                   /* rows a time, times 1024 */
  int sum = 0;
  int from[EDGES];
  for (int i = 0; i < hands; ++i){
    int rows = crew->edge[i + 1] - crew->edge[i];
    rate[i] = rows * 1024 / (crew->took[i] + 1);
    from[i] = rows;
    sum += rate[i];
  }
  if (sum <= 0) return;
  int at = 0;
  for (int i = 0; i < hands - 1; ++i){
    int want = VIEW_H * (rate[i] >> 2) / ((sum >> 2) + 1);
    int rows = from[i] + (want - from[i]) / 3;
    if (rows < BAND_LEAST) rows = BAND_LEAST;
    at += rows;
    if (at > VIEW_H - BAND_LEAST * (hands - 1 - i)) at = VIEW_H - BAND_LEAST * (hands - 1 - i);
    crew->edge[i + 1] = at;
  }
}

void crew_draw(void){
  crew_wait();
  if (crew->count) bands_set();
  crew->which = current;
  post(ORDER_DRAW);
  current = 1 - current;
  draw_band(0);
}

void crew_region(char* path, int dark){
  int i = 0;
  crew_wait();
  for (; path[i] && i < PATH_MAX - 1; ++i) crew->path[i] = path[i];
  crew->path[i] = 0;
  crew->dark = dark;
  take_region();
  post(ORDER_REGION);
  crew_wait();
}

int crew_shown(void){ return crew->count; }
int crew_busy(void){ return crew->busy; }
int crew_rows(int who){ return crew->edge[who + 1] - crew->edge[who]; }
unsigned short* crew_picture(void){ return pictures[crew->which & 1]; }

int crew_init(void){
  crew = (struct Crew*)plat_shared_pages(sizeof(struct Crew));
  depths = (unsigned short*)plat_shared_pages(VIEW_W * VIEW_H * 2);
  for (int i = 0; i < 2; ++i){
    frames[i] = (struct Frame*)plat_shared_pages(sizeof(struct Frame));
    pictures[i] = (unsigned short*)plat_shared_pages(VIEW_W * VIEW_H * 2);
    if (!frames[i] || !pictures[i]) return -1;
  }
  if (!crew || !depths) return -1;
  screen = (unsigned short*)get_pixel_fb();
  return (int)screen == -1 ? -1 : 0;
}

/* Start once in user mode before posting any orders. Each successful
 * fork has its own copy of workers, so only the parent can count them.
 * The first atomic post publishes hands and edges to every child. No
 * worker reads them before seeing that post, even on a partial fork. */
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
  crew->hands = workers + 1;
  for (int i = 0; i <= workers; ++i) crew->edge[i] = VIEW_H * i / (workers + 1);
  crew->edge[workers + 1] = VIEW_H;
}

void crew_stop(void){
  crew_wait();
  post(ORDER_QUIT);
  for (int i = 0; i < workers; i++) wait_child(child[i]);
  workers = 0;
}
