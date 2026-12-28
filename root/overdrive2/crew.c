/* The worker processes.
 *
 * The main process and up to three workers, each pinned to a core of its own, share struct
 * Crew. An order is posted by filling in its fields and then raising `post`; memory is
 * sequentially consistent, so a worker that sees the new post sees the fields.
 * It reports by storing the order's number in its slot of `done`, and the main process posts
 * again only when every slot holds the current number, so the fields never change under a
 * worker.
 *
 * A picture is cut into eight bands of rows, and whoever is ready takes the next one. Three
 * large ones keep the workers busy while the main process still runs the game, the fourth is
 * for it, and smaller and smaller ones fill what is left at the end, so nobody stands about
 * for long. How high the bands are follows from how long each took in the picture before: they
 * move until each has its share.
 *
 * The main process does not wait for a picture that it has posted. While the workers begin
 * with it, it runs the next beats of the game and fills in the other frame; only then does it
 * come back, takes a band if there is one left, and shows the picture together with the
 * others (crew_wait). So the game costs no time in which the workers stand still.
 * What has to be done before anybody draws, projecting chunks and cars, is a row of jobs
 * that whoever is there takes; the count of finished jobs, not of processes, says when all
 * is ready, because the main process may come much later. A frame that shows something which
 * lies in shared memory outside of it (a film, the map's sheet, a photograph) sets
 * effort_most, and is finished before the game goes on.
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
#include "span.h"
#include "effort.h"

#define ORDER_DRAW 1
#define ORDER_REGION 2
#define ORDER_QUIT 3

#define SPINS 4096                   /* polls between two looks at the clock */
#define NAP_FRAMES 3                 /* idle this long, a worker starts to sleep */
#define LOST_FRAMES 1800             /* nothing happens for 30 s: the main process died */
#define HANDS 4                      /* CREW_MAX + 1 */
#define STRIPS 8                     /* bands of a picture: more than hands, but each costs something by itself, */
#define EDGES 9                      /* and one more */
#define COPY_ROWS 8                  /* copied to the screen at a time */
#define COPIES 30
#define BAND_LEAST 8                 /* rows */
#define PATH_MAX 64

/* What the processes tell one another, in shared memory. */
struct Crew {
  int hands;                         /* main process and successful forks */
  int post;                          /* number of the current order */
  int order;
  int which;                         /* the frame */
  int next_chunk;                    /* sequentially consistent job allocator */
  int prepared;                      /* finished jobs; all writes of a job precede its count */
  int next_band;                     /* the next one to be drawn */
  int drawn;                         /* bands that are finished */
  int first;                         /* those who have seen that the picture is complete */
  int copy_next;
  int go;                            /* order whose copying has begun */
  int shown;                         /* refresh the last picture was shown after */
  int count;                         /* pictures shown */
  int started;                       /* time the order was posted, in jiffies */
  int duration;                      /* one completed order, excluding the display wait */
  int busy;                          /* jiffies spent drawing: those of the slowest band of each picture, */
  int even;                          /* and of all bands together, a quarter of them each */
  int done[CREW_MAX];
  int edge[EDGES];                   /* the first row of each band */
  int took[STRIPS];                  /* jiffies that it needed */
  int spent[HANDS];                  /* and what each process has worked for this picture, the game's beats included */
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
static int pending;                  /* the main process still has to draw its band of the last order */
static int thought;                  /* jiffies the game has taken since that was posted */
static int thinks;                   /* since when it does, 0: it does not */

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

/* Do a share of the picture as process `who`, and help to show it when all is complete. */
static void draw_share(int who){
  int i;
  int hands = crew->hands;
  int began = get_current_jiffies();
  g_pic = pictures[crew->which];
  g_deep = depths;
  /* Every worker is already in user mode with the shared pool mapped.
   * One fetch-add owns each job. All writes of a job happen before its
   * owner's sequentially consistent addition to prepared. Reaching the
   * number of all jobs therefore publishes every slot to all readers,
   * whoever has done them. No process can reuse a slot until the parent
   * has acquired all done acknowledgements. */
  if (hands > 1){
    int all;
    int did = draw_prepare(frames[crew->which],0,STRIPS,crew->edge,&crew->next_chunk,&all);
    if (did) __atomic_fetch_add(&crew->prepared,did);
    await(&crew->prepared,all);
    /* The writes of a band precede the addition for it, too, and a process that has got none adds nothing. */
    did = 0;
    int from = get_current_jiffies();
    while ((i = __atomic_fetch_add(&crew->next_band,1)) < STRIPS){
      draw_band_is(i);
      picture_draw(frames[crew->which], crew->edge[i], crew->edge[i + 1]);
      int now = get_current_jiffies();
      crew->took[i] = now - from;
      from = now;
      ++did;
    }
    crew->spent[who] = from - began + (who ? 0 : thought);
    if (did) __atomic_fetch_add(&crew->drawn, did);
  } else {
    picture_draw(frames[crew->which], 0, VIEW_H);
    crew->spent[0] = get_current_jiffies() - began;
    crew->drawn = STRIPS;
  }
  await(&crew->drawn, STRIPS);
  /* The first to see that it is complete decides when to copy. */
  if (__atomic_fetch_add(&crew->first, 1) == 0){
    int shown = crew->shown;
    crew->duration = 0;
    int sum = 0;
    for (i = 0; i < hands; ++i){
      crew->duration = fx_max(crew->duration, crew->spent[i]);
      sum += crew->spent[i];
    }
    crew->even += sum / hands;
    crew->busy += crew->duration;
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
  int bytes = 0;
  void* data = plat_map_file(crew->path,&bytes);
  if (region_take_over(data,bytes)){
    int args[2];
    args[0] = (int)crew->path;
    args[1] = bytes;
    plat_log("overdrive2 crew: cannot open region %s (%d bytes)\n", args);
    g_region.head = NULL;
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
      if (crew->order == ORDER_REGION) take_region();
      else draw_share(id + 1);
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

void crew_thinks(void){ thinks = get_current_jiffies(); }

/* Do our own share of the last picture, if that is still to be done. Then
 * acquire completion before the next order can overwrite shared state. */
void crew_wait(void){
  if (pending){
    pending = 0;
    draw_share(0);
  }
  /* As a rule they are just copying their last rows: to sleep at once would cost a whole jiffy in every picture. */
  int spins = 0;
  for (int i = 0; i < workers; i++) while (__atomic_load_n(&crew->done[i]) != crew->post) if (++spins > SPINS) sleep(1);
}

/* Post an order whose fields are set. */
static void post(int order){
  crew->order = order;
  crew->next_chunk = 0;
  crew->prepared = 0;
  crew->drawn = 0;
  crew->next_band = 0;
  for (int i = 0; i < HANDS; ++i) crew->spent[i] = 0;
  crew->first = 0;
  crew->copy_next = 0;
  crew->started = get_current_jiffies();
  __atomic_store_n(&crew->post, crew->post + 1);
}

/* The unposted buffer belongs solely to the game. */
struct Frame* crew_frame(void){ return frames[current]; }

/* How much of the work, in hundredths, lies in each band and those above it.
 * Three hands begin at once and a fourth comes later by a tenth of the whole;
 * bands take an eighth more or less than expected. Equal bands would end a
 * sixth later, as the last one is often begun when all others have nothing
 * left to do. */
static int shares[STRIPS] = {23,46,69,82,90,95,98,100};

/* The horizon can cost several times as much per row as the open sky
 * or foreground road. Move each boundary by the time surplus of *all*
 * bands above it, using the denser neighbour to price a row. Damping
 * and a small step limit keep a passing car from upsetting every band.
 * Only the posting process changes these limits, after all prior done
 * stores have been acquired and before the next post publishes them. */
static void bands_set(void){
  int hands = STRIPS;
  int cost[STRIPS];
  int sum = 0;
  int before = 0;
  for (int i = 0; i < hands; ++i){
    int rows = crew->edge[i+1]-crew->edge[i];
    cost[i] = (crew->took[i]+1)*256/rows;
    sum += crew->took[i];
  }
  for (int i = 0; i < hands-1; ++i){
    before += crew->took[i];
    int spare = sum*shares[i]-before*100;
    int dense = fx_max(cost[i],cost[i+1]);
    int shift = spare*96/(100*dense);
    int at = crew->edge[i+1]+fx_clamp(shift,-5,5);
    crew->edge[i+1] = fx_clamp(at,crew->edge[i]+BAND_LEAST,VIEW_H-BAND_LEAST*(hands-1-i));
  }
}

static struct Budget budget;
static int previous;

/* Parent only, after crew_wait acquires all done stores. The first
 * finisher published duration before go, hence before all done stores.
 * Both frames are stable here. At 60 beats/s a quarter metre per beat
 * is 15 m/s. Test camera travel, including a sideways slide. */
static void choose_effort(struct Frame* f){
  struct Frame* last = frames[crew->which];
  int beats = f->scene.time-last->scene.time;
  int moving = 0;
  if (previous && beats > 0 && beats <= 4){
    struct Camera* a = &f->scene.cam;
    struct Camera* b = &last->scene.cam;
    int dx = (a->x >> 10)-(b->x >> 10);
    int dy = (a->y >> 10)-(b->y >> 10);
    int dz = (a->z >> 10)-(b->z >> 10);
    int limit = beats*16;
    moving = fx_abs(dx) > limit || fx_abs(dy) > limit || fx_abs(dz) > limit
      || dx*dx+dy*dy+dz*dz > limit*limit;
  }
  f->reduction = effort_next(&budget,crew->duration,beats,moving,
    !previous || f->effort_most || last->effort_most);
  previous = 1;
}

/* Finish the picture before, then publish the complete frame. The workers begin with it at once. */
void crew_draw(void){
  thought = thinks ? get_current_jiffies() - thinks : 0;
  thinks = 0;
  crew_wait();
  if (crew->count) bands_set();
  struct Frame* f = frames[current];
  choose_effort(f);
  crew->which = current;
  post(ORDER_DRAW);
  pending = 1;
  current = 1 - current;
  thought = 0;
  /* Alone, or with something in shared memory that the game changes: now. */
  if (!workers || f->effort_most) crew_wait();
}

/* After all workers finish, make every process map the same file. */
void crew_region(char* path, int dark){
  int i = 0;
  crew_wait();
  for (; path[i] && i < PATH_MAX - 1; ++i) crew->path[i] = path[i];
  crew->path[i] = 0;
  /* The old dark colour is superseded by Frame.scene.hour, per picture. */
  (void)dark;
  previous = 0;
  take_region();
  post(ORDER_REGION);
  crew_wait();
}

/* Count complete presentations across region changes. */
int crew_shown(void){ return crew->count; }
/* Accumulate drawing time excluding the wait for refresh. */
int crew_busy(void){ return crew->busy; }
/* The same if every process had worked equally long: how far this is below crew_busy says what a better division would gain. */
int crew_even(void){ return crew->even; }
/* The most recent completed buffer is stable after crew_wait. */
unsigned short* crew_picture(void){ return pictures[crew->which & 1]; }

/* Allocate both frames and all disjoint pixel bands before fork. */
int crew_init(void){
  crew = (struct Crew*)plat_shared_pages(sizeof(struct Crew));
  depths = (unsigned short*)plat_shared_pages(VIEW_W * VIEW_H * 2);
  for (int i = 0; i < 2; ++i){
    frames[i] = (struct Frame*)plat_shared_pages(sizeof(struct Frame));
    pictures[i] = (unsigned short*)plat_shared_pages(VIEW_W * VIEW_H * 2);
    if (!frames[i] || !pictures[i]) return -1;
  }
  if (!crew || !depths || draw_pool()) return -1;
  /* Ordinary lamp styles start at full power until the game dims them. */
  for (int i = 0; i < 2; ++i) memset(frames[i]->scene.style,16,sizeof(frames[i]->scene.style));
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
  for (int i = 1; i <= STRIPS; ++i) crew->edge[i] = VIEW_H * shares[i-1] / 100;
}

/* Quit only between orders, then reap every child. */
void crew_stop(void){
  crew_wait();
  post(ORDER_QUIT);
  for (int i = 0; i < workers; i++) wait_child(child[i]);
  workers = 0;
}
