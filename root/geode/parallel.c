#include "../crt/sys.h"
#include "../crt/atomic.h"
#include "game.h"
#include "plat.h"

/*
 * Parallel rendering: the game process and three forked workers render a
 * frame together. Two workers have a core each, like the game process; the
 * third shares its core with the synthesizer and the system (game.h,
 * "Cores") and is called the shared worker below.
 *
 * Shared memory: the fan, the render tables, and struct Share below come
 * from plat_shared_alloc, which fork keeps shared. Everything else, the
 * world arrays included, is copied by fork and private to each process.
 * Workers therefore start with the world as it was at parallel_start and
 * keep it current by replaying the edit log.
 *
 * A frame is the items of its view (geode.h: eight fan columns of one band
 * each, forty of them looking level and more the steeper the pitch), and
 * items are independent. Each renderer claims the next unrendered item with
 * an atomic increment of next_item, renders it, and counts it in
 * items_done, until none are left: whatever an item costs, nobody waits
 * while there is work. When all are counted the frame is presented the
 * same way, a group of UI_GROUP_ROWS view rows at a time claimed through
 * next_group (present_groups): the sky's sun and stars go into the fan
 * (sky.c), the picture comes from the fan (render_present), and the outline
 * of the aimed block and then the interface go over it (the frame's display
 * list: ui.h). A group is put together in a picture of the process's own
 * and copied to the screen when whole, so the display never shows the
 * interface missing or half drawn. (Even rows with none of the interface
 * on them go by way of the picture: the copy stores whole words. Emulators
 * built before the VGA buffers became lock-free storage took a lock, shared
 * with every device access of every core, for each store to the
 * framebuffer; there the count of those stores decides the frame rate.)
 *
 * Protocol, per frame, driven by the game process:
 *   1. help present the last frame once that is rendered, and wait until
 *      every worker's done_seq equals frame_seq: the last frame is on the
 *      screen (parallel_finish);
 *   2. publish the camera, the view to use, and the frame's details, reset
 *      the item counters, and increment frame_seq;
 *   3. render items, but leave the last `reserve` fortieths of them to the
 *      workers, and return to the game loop, which runs the game and
 *      prepares the next frame (its view goes into the buffer not in use:
 *      tables.c) while the workers finish this one.
 * A worker spins on frame_seq, applies the edits logged before the frame
 * was published (edit_limit: the game process is already logging the next
 * frame's while this one is drawn, and a frame drawn by four processes must
 * be of one world), renders items until none are left, waits for items_done
 * to reach the frame's count, presents groups until none are left, and
 * publishes done_seq (so when every renderer is past presenting, every
 * group is on the screen).
 * It spins rather than
 * sleeps because a blocked worker can wait a timer tick before an idle core
 * picks it up, which costs more than the frame.
 *
 * Ordering: the architecture's memory model is sequentially consistent
 * (AGENTS.md), and the counters are only changed with atomic adds or by the
 * game process while every worker is idle between frames. So a worker that
 * sees the new frame_seq sees everything published before it, a renderer
 * that sees items_done reach the count sees every item's pixels and every
 * renderer's note of the rows it left unfilled (written before its last
 * item is counted), and the game process that sees done_seq sees a finished
 * screen.
 *
 * The shared worker can lose its core to the synthesizer for a few
 * milliseconds at any moment, and a frame waits for every claimed item to be
 * rendered and every claimed group to be shown. So it does not take the last
 * of either (SHARED_LEAVE_*): the renderers with cores of their own always
 * have more left to do than it could be held up for.
 *
 * That holds while the shared worker gets a fair part of a core as fast as
 * the others. Where it does not (an emulator whose core 0 runs at a third of
 * the others' speed: game.h, "Cores"), every item it claims holds the frame
 * up, and four renderers are slower than three. So it measures its speed
 * against theirs, by the items the others finish while it renders one
 * (render_items): three if it were as fast as each of them. If that stays
 * above SHARED_SLOW_RATIO it retires: it sets shared_retired, publishes its
 * done_seq one last time, and exits. The game process looks at
 * shared_retired each time its wait for the workers ends, which the flag's
 * being set before that last done_seq guarantees is in time, and from then
 * on neither waits for the shared worker nor forks another for a later
 * world.
 *
 * Balance: `reserve` is how much of a frame the game process leaves, to make
 * up for the time it spends running the game. If the frame is already
 * rendered when it comes back for the next one, it was the one holding
 * things up and leaves a fortieth more next time; if it has to wait a while
 * for that, a fortieth less. Presenting needs no such thing: the game
 * process takes what groups are left when it gets there.
 *
 * Lifetime: each batch of workers belongs to an epoch. The game process
 * moves the epoch on to dismiss them (on exit, before it builds another
 * world and forks new ones, or when it gives up on a batch that has stopped
 * answering), and refreshes a heartbeat every frame and while it waits for
 * them; a worker exits when the epoch is no longer its own or the heartbeat
 * goes stale (the game process died). A worker looks at the epoch wherever
 * it could have been held up for long: while it waits, when it wakes to a
 * frame, before each item, and before it presents or reports. One that
 * stalled through its batch's dismissal therefore leaves when it resumes,
 * instead of joining the frames of the batch that replaced it.
 */

#define EDIT_LOG 4096
/* An edit log entry: a block to set, or with `type` EDIT_BOX_MIN and then
 * EDIT_BOX_MAX, the two corners (x, z) of a box of columns to relight. */
struct Edit {
  unsigned char x;
  unsigned char y;
  unsigned char z;
  unsigned char type;
};
#define EDIT_BOX_MIN 254
#define EDIT_BOX_MAX 255

/* The processes that render: the game process, then the workers. */
#define RENDERERS 4                 /* WORKERS + 1 */
/* The worker that shares the synthesizer's core, and what it leaves of each
 * frame to the others (see above): it claims an item only while more than
 * this many are unclaimed, and likewise a group of rows to present. A view
 * has from 40 items (level) to a few hundred, and UI_GROUPS groups. */
#define SHARED_WORKER 2             /* WORKERS - 1 */
#define SHARED_LEAVE_ITEMS 8
#define SHARED_LEAVE_GROUPS 3
/* The shared worker judges its speed over spans of this many frames, and
 * retires after SHARED_SLOW_SPANS spans in a row in which the other
 * renderers finished more than SHARED_SLOW_RATIO items for each of its own
 * (see above). Measured over about 120 spans in four kinds of view: 4.6 to
 * 6.7 beside the synthesizer on a core as fast as the others; 9 to 12
 * looking level on a core a third as fast (the forty items of such a frame
 * are all the others can finish), and 19 to 28 in views with more items. */
#define SHARED_WATCH_FRAMES 32
#define SHARED_SLOW_RATIO 8
#define SHARED_SLOW_SPANS 2

/* The frame state every renderer shares (see the protocol above). Written
 * by the game process between frames, except the three counters of items
 * and groups, which every renderer adds to atomically; sky_from[i] and
 * sky_until[i], which renderer i sets; done_seq[i], which worker i sets;
 * and shared_retired, which the shared worker sets once and nothing
 * clears. */
struct Share {
  int frame_seq;                    /* frames published */
  int done_seq[WORKERS];            /* last frame each worker finished putting on the screen */
  int epoch;                        /* workers of an older epoch exit */
  int shared_retired;               /* the shared worker found itself too slow and left for good */
  unsigned heartbeat;               /* display frame counter at the last publish */
  int items;                        /* items in this frame (0 for one that only carries edits) */
  int next_item;                    /* items claimed in this frame; runs past `items` at the end */
  int items_done;                   /* items rendered in this frame */
  int next_group;                   /* groups of rows claimed for presenting; runs past UI_GROUPS */
  int edits_only;                   /* this "frame" only brings the workers' worlds up to date */
  /* Where each renderer's items left the fan unfilled (render_unfilled). */
  int sky_from[RENDERERS];
  int sky_until[RENDERERS];
  struct UiList ui;                 /* the interface to draw over the published frame */
  struct View* view;                /* the view of the published frame (tables.c has two) */
  struct Camera cam;
  struct FrameInfo info;
  int edit_seq;                     /* edits appended so far */
  /* edit_seq as it was when the frame was published: a worker applies the
   * edits before this one, and no later ones, before it renders the frame. */
  int edit_limit;
  struct Edit edits[EDIT_LOG];      /* a ring: entry n is edits[n % EDIT_LOG] */
};

static struct Share* share;
/* The workers the game process waits for each frame: those forked, less a
 * shared worker that has retired, or none once a batch is given up on. */
static int worker_count;
/* The current batch of workers as fork returned them, for parallel_stop to
 * collect: a child's descriptor, one of the hundred a process has
 * (docs/syscalls.md, "Process, Time, and Scheduling"), is only given back
 * by waiting for the child. `workers_lost` is set when a worker of the batch
 * stops answering (parallel_finish). */
static int worker_desc[WORKERS];
static int workers_forked;
static int workers_lost;
static int renderer;                /* this process's place in sky_from: 0 the game process, 1 + i worker i */
static int worker_epoch;            /* in a worker: the epoch of its batch */
static struct FrameInfo next_info;
static struct UiList* next_ui;
/* Fortieths of a frame's items the game process leaves to the workers (see
 * "Balance" above). */
static int reserve;
#define RESERVE_MAX 24
/* This process's picture of the view: the rows it presents are put
 * together here and copied to the screen when whole. Allocated when first
 * needed. */
static unsigned short* picture;
/* Which view rows of the frame being presented get the sky's lights drawn
 * onto them after the picture is in place (those the fan is not read for);
 * and the rows the interface's list covers, for the list of the stamp
 * ui_rows_stamp (if ui_rows_known). */
static unsigned char late_rows[VIEW_H];
static unsigned char ui_rows[VIEW_H];
static unsigned ui_rows_stamp;
static int ui_rows_known;
static int presented;               /* the game process has been through presenting the published frame */
/* edit_seq when the last frame was published, and when the last frame that
 * every worker is known to have finished was published. A worker has
 * applied the edits before the second of these for certain; the ones from
 * there on may still be waiting in the log for some worker, so the log must
 * never hold more of them than it has room for (log_edit). */
static int edits_published;
static int edits_applied;

/* Apply one logged edit to this process's world. `box` carries the first
 * corner from an EDIT_BOX_MIN entry to the EDIT_BOX_MAX that follows. */
static void apply_edit(struct Edit* e, int* box){
  if (e->type == EDIT_BOX_MIN){
    box[0] = e->x;
    box[1] = e->z;
  } else if (e->type == EDIT_BOX_MAX){
    light_relight_box(box[0], box[1], e->x, e->z);
  } else {
    world_set(e->x, e->y, e->z, e->type);
  }
}

/* Have every worker apply the edits logged so far, without drawing a frame. */
static void flush_edits(void){
  parallel_finish();
  if (worker_count == 0) return;
  share->edits_only = 1;
  share->items = 0;
  share->next_item = 0;
  share->items_done = 0;
  share->heartbeat = get_vga_frame_counter();
  edits_published = share->edit_seq;
  share->edit_limit = share->edit_seq;
  share->frame_seq += 1;
  presented = 0;
  parallel_finish();
  share->edits_only = 0;
}

/* Append an entry to the log. Only the game process calls this. The log is
 * a ring the workers read at the start of each frame, so entries a worker
 * has not applied must never be overwritten: when the edits no worker is
 * known to have applied are about to fill it (a pile of blast charges going
 * off together), the workers are made to catch up first. The count runs from
 * the last frame all of them finished, not from the last one published: the
 * game is back here logging edits while that one is still being drawn, and
 * a slow worker may not have begun it. */
static void log_edit(int x, int y, int z, int type){
  if (share == NULL) return;
  if (worker_count > 0 && share->edit_seq - edits_applied >= EDIT_LOG - 1) flush_edits();
  struct Edit* e = &share->edits[share->edit_seq & (EDIT_LOG - 1)];
  e->x = (unsigned char)x;
  e->y = (unsigned char)y;
  e->z = (unsigned char)z;
  e->type = (unsigned char)type;
  share->edit_seq += 1;
}

void edit_set(int x, int y, int z, int type){
  if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W || y < 0 || y >= WORLD_TOP_MAX) return;
  world_set(x, y, z, type);
  save_note(x, y, z, type);
  circuit_changed(x, y, z, type);
  log_edit(x, y, z, type);
}

void edit_relight(int x0, int z0, int x1, int z1){
  if (x0 < 0) x0 = 0;
  if (z0 < 0) z0 = 0;
  if (x1 > WORLD_W - 1) x1 = WORLD_W - 1;
  if (z1 > WORLD_W - 1) z1 = WORLD_W - 1;
  light_relight_box(x0, z0, x1, z1);
  log_edit(x0, 0, z0, EDIT_BOX_MIN);
  log_edit(x1, 0, z1, EDIT_BOX_MAX);
}

void edit_block(int x, int y, int z, int type){
  edit_set(x, y, z, type);
  edit_relight(x - LIGHT_MAX, z - LIGHT_MAX, x + LIGHT_MAX, z + LIGHT_MAX);
}

void parallel_alive(void){
  if (share != NULL) share->heartbeat = get_vga_frame_counter();
}

void parallel_set_info(struct FrameInfo* info){
  next_info = *info;
}

void parallel_set_ui(struct UiList* ui){
  next_ui = ui;
}

/* Make sure this process has its picture. Returns 0 if there is no memory
 * for it. */
static int have_picture(void){
  if (picture == NULL){
    picture = (unsigned short*)plat_alloc(VIEW_W * VIEW_H * 2);
    ui_set_view(picture);
  }
  return picture != NULL;
}

/* Copy rows [row0, row1) of the picture to the screen. */
static void show_rows(int row0, int row1){
  copy_words((char*)g_pixel_fb + row0 * VIEW_W * 2, picture + row0 * VIEW_W, (unsigned)(row1 - row0) * (VIEW_W / 2));
}

void parallel_show(struct UiList* ui){
  if (!have_picture()) return;
  render_sky(picture);
  ui_draw(ui, UI_VIEW, 0, VIEW_H);
  show_rows(0, VIEW_H);
}

/* Step the textures of animated blocks. The block table is private to each
 * process, so every renderer does this for itself from the shared clock. */
static void animate_blocks(int anim){
  int water = TEX_WATER0 + ((anim >> 4) & 3);
  int lava = TEX_LAVA0 + ((anim >> 5) & 3);
  g_blocks[BLOCK_WATER].tex_top = (unsigned char)water;
  g_blocks[BLOCK_WATER].tex_side = (unsigned char)water;
  g_blocks[BLOCK_WATER].tex_bottom = (unsigned char)water;
  g_blocks[BLOCK_LAVA].tex_top = (unsigned char)lava;
  g_blocks[BLOCK_LAVA].tex_side = (unsigned char)lava;
  g_blocks[BLOCK_LAVA].tex_bottom = (unsigned char)lava;
}

/* Get this process ready to render items of the frame `cam` and `info`
 * describe, and, with `presenting` set, to present it afterwards. */
static void begin_frame(struct Camera* cam, struct FrameInfo* info, int presenting){
  animate_blocks(info->anim);
  if (presenting){
    sky_set_frame(cam, info->time_of_day, info->daylight);
    if (info->target_on) outline_set(cam, info->target_x, info->target_y, info->target_z);
    else outline_clear();
  }
  /* Every process renders its items of a frame from the same world: the one
   * without water when the eye is under it. */
  render_set_dry(info->dry);
  render_begin(cam);
}

/* The shared worker's measure of its own speed (`watching` is set in that
 * process alone): the items it has rendered since it last judged, and the
 * items the other renderers finished while it was at each of them. */
static int watching;
static int watch_items;
static int watch_others;

/* Claim and render items of the published frame while more than `leave`
 * remain unclaimed. */
static void render_items(int leave){
  volatile int* next = &share->next_item;
  volatile int* done = &share->items_done;
  int total = share->items;
  volatile int* epoch = &share->epoch;
  while (*next < total - leave){
    /* A worker that was held up past its batch's dismissal stops here. */
    if (renderer != 0 && *epoch != worker_epoch) exit(0);
    int item = __atomic_fetch_add(&share->next_item, 1);
    if (item >= total) break;
    int done_before = *done;
    render_item(item);
    /* Before the count that may complete the frame: see "Ordering". */
    render_unfilled(&share->sky_from[renderer], &share->sky_until[renderer]);
    int done_others = __atomic_fetch_add(&share->items_done, 1) - done_before;
    if (watching){
      /* The count was done_before just after this item was claimed, and
       * only the other renderers have added to it since. */
      watch_others += done_others;
      watch_items += 1;
    }
  }
}

/* Work out, for a frame whose interface is `ui` (or NULL) and whose rows
 * above `sky_from` are presented as sky alone, which rows have what drawn
 * over the picture: late_rows (the sky's lights) and ui_rows. */
static void cover_rows(struct UiList* ui, int sky_from){
  if (ui == NULL){
    for (int r = 0; r < VIEW_H; ++r) ui_rows[r] = 0;
    ui_rows_known = 0;
  } else if (!ui_rows_known || ui_rows_stamp != ui->stamp){
    for (int r = 0; r < VIEW_H; ++r) ui_rows[r] = 0;
    ui_cover(ui, ui_rows);
    ui_rows_stamp = ui->stamp;
    ui_rows_known = 1;
  }
  for (int r = 0; r < VIEW_H; ++r) late_rows[r] = 0;
  sky_cover(late_rows, sky_from);
}

/* Present rows [row0, row1) of the frame, a group of the interface's rows
 * (ui.h), every item being rendered and cover_rows done: the picture with
 * the sky's lights and the outline in it, and `ui` (unless NULL) over it,
 * onto the screen. `sky_from` and `sky_until` are the frame's rows for
 * render_present. */
static void present(struct UiList* ui, int row0, int row1, int sky_from, int sky_until){
  /* Rows above sky_from are presented without a look at the fan, so the
   * lights go into the fan only from there down, and onto the picture's
   * rows above. */
  int fan_row0 = sky_from < row0 ? row0 : sky_from;
  if (fan_row0 < row1) sky_to_fan(fan_row0, row1);
  render_present(picture, row0, row1, sky_from, sky_until);
  int late = 0;
  int covered = 0;
  for (int r = row0; r < row1; ++r){
    late |= late_rows[r];
    covered |= ui_rows[r];
  }
  if (late) sky_to_rows(picture, row0, sky_from < row1 ? sky_from : row1);
  outline_to_rows(picture, row0, row1);
  if (covered && ui != NULL) ui_draw(ui, UI_VIEW, row0, row1);
  show_rows(row0, row1);
}

/* Present groups of the published frame, every item of which is rendered,
 * while more than `leave` remain unclaimed. */
static void present_groups(int leave){
  volatile int* next = &share->next_group;
  if (*next >= UI_GROUPS - leave || !have_picture()) return;
  /* The least and the greatest of the renderers' rows are the frame's. */
  int sky_from = VIEW_H;
  int sky_until = 0;
  for (int i = 0; i < RENDERERS; ++i){
    if (share->sky_from[i] < sky_from) sky_from = share->sky_from[i];
    if (share->sky_until[i] > sky_until) sky_until = share->sky_until[i];
  }
  cover_rows(&share->ui, sky_from);
  while (*next < UI_GROUPS - leave){
    int group = __atomic_fetch_add(&share->next_group, 1);
    if (group >= UI_GROUPS) break;
    present(&share->ui, group * UI_GROUP_ROWS, (group + 1) * UI_GROUP_ROWS, sky_from, sky_until);
  }
}

/* Worker process main loop. `last` and `applied` are the frame and edit
 * counts at the fork: the worker's world copy has exactly those edits, and
 * the game process may publish again before the worker first looks, so they
 * must not be read from the shared state here.
 * Waiting spins on the shared counter and makes a syscall only every
 * WORKER_POLL_SPINS polls: a syscall costs thousands of instructions, and a
 * worker with a core of its own is pinned alone on it, so yielding mostly
 * invites a system thread onto it. (The shared worker is the one process
 * here with company on its core, and gives way to it by its low priority.)
 * Worker SHARED_WORKER is the shared worker of the comment at the top: it
 * leaves the end of each frame to the others, and exits for good if it
 * finds itself too slow to be of use. */
#define WORKER_POLL_SPINS 16384
/* Heartbeat silence meaning the game is gone. Generous, because a false
 * alarm is fatal: a frame cannot finish without every worker. The game
 * process can be silent for seconds at a time (forking a worker copies its
 * whole world; saving writes a file). */
#define WORKER_DEAD_FRAMES 1800
#define WORKER_SPIN_FRAMES 8        /* spin this long after a frame, then doze */
/* Dozing (no frame for a while: the game is paused or in a menu), a worker
 * sleeps this long between looks at the frame counter, a few milliseconds,
 * and so takes that long to notice the next frame. */
#define WORKER_NAP_JIFFIES 8
static void worker_main(int index, int last, int applied, int epoch){
  int shared = index == SHARED_WORKER;
  request_priority(shared ? DIOPTASE_PRIORITY_LOW : DIOPTASE_PRIORITY_HIGH);
  pin_core(shared ? CORE_SYNTH : CORE_WORKER0 + index);
  renderer = 1 + index;
  worker_epoch = epoch;
  watching = shared;
  int box[2] = {0, 0};
  unsigned last_frame_time = get_vga_frame_counter();
  /* The shared worker's watch on its speed: frames in the span it is
   * measuring, and how many spans in a row it has found itself slow in. */
  int watch_frames = 0;
  int slow_spans = 0;
  int spins = 0;
  while (1){
    volatile int* seq = &share->frame_seq;
    if (*seq == last){
      volatile int* waiting_epoch = &share->epoch;
      if (*waiting_epoch != epoch) exit(0);
      spins += 1;
      if ((spins & (WORKER_POLL_SPINS - 1)) == 0){
        /* The heartbeat first, then the counter it is measured against: the
         * game process may store a newer beat at any moment, and taken in
         * the other order that would make the beat's age negative, which as
         * an unsigned number is a very old beat. The signed compare is for
         * the same reason. */
        volatile unsigned* beat = &share->heartbeat;
        unsigned seen = *beat;
        unsigned now = get_vga_frame_counter();
        if ((int)(now - seen) > WORKER_DEAD_FRAMES) exit(0);
        if (now - last_frame_time > WORKER_SPIN_FRAMES){
          sleep(WORKER_NAP_JIFFIES);
          /* One look at the counter per nap, not another round of spinning. */
          spins = WORKER_POLL_SPINS - 1;
        } else {
          yield();
        }
      }
      continue;
    }
    last = *seq;
    spins = 0;
    /* This may be long after the wait above last looked (the process was
     * not running): the batch may have been dismissed in the meantime. */
    volatile int* current = &share->epoch;
    if (*current != epoch) exit(0);
    int edits_only = share->edits_only;
    if (shared && !edits_only){
      watch_frames += 1;
      if (watch_frames > SHARED_WATCH_FRAMES){
        /* A span is complete. Slow in it, or too late for an item of any of
         * its frames? */
        if (watch_items == 0 || watch_others > SHARED_SLOW_RATIO * watch_items) slow_spans += 1;
        else slow_spans = 0;
        if (slow_spans == SHARED_SLOW_SPANS){
          /* Retire, before claiming anything of this frame. The order of
           * these two stores is what parallel_finish relies on. */
          share->shared_retired = 1;
          share->done_seq[index] = last;
          exit(0);
        }
        watch_frames = 1;
        watch_items = 0;
        watch_others = 0;
      }
    }
    int limit = share->edit_limit;
    while (applied != limit){
      apply_edit(&share->edits[applied & (EDIT_LOG - 1)], box);
      applied += 1;
    }
    if (!edits_only){
      struct Camera cam = share->cam;
      struct FrameInfo info = share->info;
      g_view = share->view;
      begin_frame(&cam, &info, 1);
      render_items(shared ? SHARED_LEAVE_ITEMS : 0);
      /* The other renderers may still be inside their last items. If the
       * game process died inside one, the count never completes: give up on
       * the same evidence as above. */
      volatile int* done = &share->items_done;
      int total = share->items;
      while (*done < total){
        if (*current != epoch) exit(0);
        spins += 1;
        if ((spins & (WORKER_POLL_SPINS - 1)) == 0){
          volatile unsigned* beat = &share->heartbeat;
          unsigned seen = *beat;
          if ((int)(get_vga_frame_counter() - seen) > WORKER_DEAD_FRAMES) exit(0);
        }
      }
      spins = 0;
      if (*current != epoch) exit(0);
      present_groups(shared ? SHARED_LEAVE_GROUPS : 0);
    }
    if (*current != epoch) exit(0);
    share->done_seq[index] = last;
    last_frame_time = get_vga_frame_counter();
  }
}

int parallel_start(void){
  if (share == NULL){
    share = (struct Share*)plat_shared_alloc(sizeof(struct Share));
    if (share == NULL) return 0;
  }
  share->heartbeat = get_vga_frame_counter();
  for (int i = 0; i < WORKERS; ++i) share->done_seq[i] = share->frame_seq;
  worker_count = 0;
  reserve = 2;
  presented = 1;
  share->edits_only = 0;
  edits_published = share->edit_seq;
  edits_applied = share->edit_seq;
  share->edit_limit = share->edit_seq;
  int frame_at_fork = share->frame_seq;
  int edits_at_fork = share->edit_seq;
  workers_forked = 0;
  workers_lost = 0;
  /* A shared worker that retired is not tried again: the core it found too
   * slow is no faster for the next world. */
  int wanted = share->shared_retired ? SHARED_WORKER : WORKERS;
  for (int i = 0; i < wanted; ++i){
    int pid = fork();
    if (pid == 0){
      worker_main(i, frame_at_fork, edits_at_fork, share->epoch);
      exit(0);
    }
    if (pid < 0) break;
    worker_desc[workers_forked] = pid;
    workers_forked += 1;
    worker_count += 1;
    share->heartbeat = get_vga_frame_counter();
  }
  /* If a fork failed, the workers before it carry on: any number of them
   * can share a frame, and the shared worker is the last to be forked. */
  return worker_count;
}

void parallel_stop(void){
  if (share == NULL) return;
  parallel_finish();
  share->epoch += 1;
  worker_count = 0;
  /* Collect the workers, which gives their child descriptors back. Each is
   * idle between frames (parallel_finish) and exits as soon as it sees the
   * epoch, a dozing one within WORKER_NAP_JIFFIES; a shared worker that
   * retired has exited already. A batch that stopped answering is left
   * alone: waiting for one of its workers could wait for ever. */
  if (!workers_lost){
    for (int i = 0; i < workers_forked; ++i) wait_child(worker_desc[i]);
  }
  workers_forked = 0;
}

/* Workers that have not finished a frame after this many display frames
 * (ten seconds) are given up on. That is far longer than a frame can take,
 * and well short of the silence the workers and the synthesizer take for
 * the game's death (WORKER_DEAD_FRAMES, and ALIVE_FRAMES in audio.c), which
 * a wait counted in polls was not on a slow machine. */
#define WAIT_FRAMES 600
/* The clock is looked at once in this many polls of a wait. */
#define WAIT_CLOCK_POLLS 65536
/* Waiting longer than this many polls for the workers means the game process
 * could have rendered another item in the time. */
#define WAIT_POLLS_LONG 4000

/* Count one more poll of a wait for the workers. Once in WAIT_CLOCK_POLLS
 * polls it also looks at the clock: it renews the heartbeat, so that the
 * workers still running do not take the wait for the game's death, and if
 * the wait has gone on for WAIT_FRAMES since the first such look (`start`)
 * it gives the batch up (the epoch moves on, so that its workers exit when
 * they next look) and returns 1. A wait of ordinary length never gets as
 * far as the clock, which costs a system call. */
static int wait_poll(int* polls, unsigned* start){
  *polls += 1;
  if ((*polls & (WAIT_CLOCK_POLLS - 1)) != 0) return 0;
  unsigned now = get_vga_frame_counter();
  share->heartbeat = now;
  if (*polls == WAIT_CLOCK_POLLS) *start = now;
  if ((int)(now - *start) <= WAIT_FRAMES) return 0;
  share->epoch += 1;
  worker_count = 0;
  workers_lost = 1;
  return 1;
}

void parallel_finish(void){
  if (worker_count == 0) return;
  int seq = share->frame_seq;
  int polls = 0;
  unsigned start = 0;
  if (!presented){
    /* Help present the frame, once it is rendered. */
    volatile int* done = &share->items_done;
    int total = share->items;
    while (*done < total){
      if (wait_poll(&polls, &start)) return;
    }
    if (!share->edits_only) present_groups(0);
    presented = 1;
  }
  int waited = polls;
  for (int i = 0; i < worker_count; ++i){
    volatile int* done = &share->done_seq[i];
    while (*done != seq){
      if (wait_poll(&polls, &start)) return;
    }
  }
  /* Every worker has finished the frame, and with it applied the edits
   * that were published with it. */
  edits_applied = edits_published;
  /* A shared worker that retired said so before the done_seq that ended the
   * wait above, so this is seen before the next frame would wait for it. It
   * is the last worker: the count drops to those before it. */
  volatile int* retired = &share->shared_retired;
  if (worker_count > SHARED_WORKER && *retired) worker_count = SHARED_WORKER;
  /* Balance on the wait for the rendering alone: after it everyone has rows
   * to present. */
  if (waited == 0){
    if (reserve < RESERVE_MAX) reserve += 1;
  } else if (waited > WAIT_POLLS_LONG && reserve > 0){
    reserve -= 1;
  }
}

void parallel_frame(struct Camera* cam){
  if (worker_count == 0){
    /* Alone: render everything, then present it. */
    static unsigned alone_stamp;
    int sky_from;
    int sky_until;
    begin_frame(cam, &next_info, 1);
    for (int item = 0; item < g_view->item_count; ++item) render_item(item);
    render_unfilled(&sky_from, &sky_until);
    if (!have_picture()) return;
    if (next_ui != NULL){
      /* A stamp of its own every frame: nothing compares this list with the
       * last, so nothing may be drawn from a record of it. */
      alone_stamp += 1;
      next_ui->stamp = alone_stamp;
    }
    cover_rows(next_ui, sky_from);
    for (int group = 0; group < UI_GROUPS; ++group){
      present(next_ui, group * UI_GROUP_ROWS, (group + 1) * UI_GROUP_ROWS, sky_from, sky_until);
    }
    return;
  }
  share->cam = *cam;
  share->info = next_info;
  /* The list's stamp moves on only when what it draws changes: the
   * presenters go by it (ui.h). */
  if (next_ui == NULL){
    if (share->ui.count != 0) share->ui.stamp += 1;
    share->ui.count = 0;
    share->ui.text_used = 0;
  } else {
    if (!ui_same(&share->ui, next_ui)){
      ui_copy(&share->ui, next_ui);
      share->ui.stamp += 1;
    }
    share->ui.anim = next_ui->anim;
  }
  share->view = g_view;
  share->items = g_view->item_count;
  share->next_item = 0;
  share->items_done = 0;
  share->next_group = 0;
  for (int i = 0; i < RENDERERS; ++i){
    /* A renderer that gets no item of this frame leaves these as they are. */
    share->sky_from[i] = VIEW_H;
    share->sky_until[i] = 0;
  }
  share->heartbeat = get_vga_frame_counter();
  edits_published = share->edit_seq;
  share->edit_limit = share->edit_seq;
  share->frame_seq += 1;
  presented = 0;
  begin_frame(cam, &next_info, 1);
  render_items(reserve * share->items / 40);
}
