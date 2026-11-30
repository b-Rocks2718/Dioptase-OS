/*
 * OVERDRIVE 3-Core Parallel Horizontal-Band Renderer.
 *
 * Uses Dioptase-OS shared file-backed mmap (unlinked immediately so dirty
 * pages never flush to SD disk) + fork() + pin_core() to parallelize
 * rasterization and framebuffer blitting across 3 CPU cores while Core 3
 * runs the 25 kHz audio synthesizer.
 *
 * Shared mapping layout (225,280 bytes = 55 pages):
 *   [0,      155648): 320x236 16-bit back buffer (g_backbuf)
 *   [155648, 196608): live track segments (g_segs, MAX_SEGS entries)
 *   [196608, 225280): struct ParallelShare (sync counters + RenderScene)
 *
 * Falls back transparently to single-core rendering on HOST_TEST or if
 * fewer than 3 CPU cores are available.
 */

#include "overdrive.h"

#ifdef HOST_TEST

static unsigned short g_backbuf_local[VIEW_PIXELS];
unsigned short* g_backbuf = NULL;
int g_parallel_active = 0;

void parallel_init(void) { g_backbuf = g_backbuf_local; g_parallel_active = 0; }
void parallel_shutdown(void) {}
void parallel_render_frame(struct RenderScene* sc, int is_garage) {
  if (is_garage) {
    render_garage_band(sc, g_backbuf, 0, VIEW_H);
  } else {
    render_band(sc, g_backbuf, 0, VIEW_H);
    render_overlays(sc, g_backbuf);
  }
}

#else

#include "../crt/sys.h"
#include "../crt/unistd.h"
#include "../crt/fcntl.h"
#include "../crt/atomic.h"

#define NUM_WORKERS 2
#define SHM_BACK_OFF  0
#define SHM_SEGS_OFF  155648   /* 38 * 4096 */
#define SHM_CTRL_OFF  196608   /* 48 * 4096 */
#define SHM_TOTAL_SZ  225280   /* 55 * 4096 */
#define WORKER_TIMEOUT_FRAMES 120
#define WORKER_POLL_SPINS 65536

struct ParallelShare {
  int frame_seq;
  int done_seq[NUM_WORKERS];
  int blit_seq;
  int blit_done[NUM_WORKERS];
  int quit;
  volatile unsigned heartbeat;
  int is_garage;
  int seg_count;
  int minimap_gen;
  int y_split[4];          /* Render splits: [0]=0, [1]=band0 end, [2]=band1 end, [3]=VIEW_H */
  int b_split[4];          /* Equal-height blit splits: [0]=0, [1]=79, [2]=158, [3]=VIEW_H */
  struct MinimapPt minimap[MINIMAP_PTS];
  struct RenderScene scene;
};

static unsigned short g_backbuf_local[VIEW_PIXELS];
unsigned short* g_backbuf = NULL;
int g_parallel_active = 0;

static unsigned char* g_shm = NULL;
static struct ParallelShare* g_share = NULL;
static int g_worker_child[NUM_WORKERS] = { -1, -1 };

/* Worker loop running on pinned Core 1 (id=0) or Core 2 (id=1). */
static void worker_loop(int id) {
  int last_seq = 0;
  int idle = 0;
  unsigned last_hb = g_share->heartbeat;
  unsigned stale_start = get_vga_frame_counter();

  /* Point worker's globals directly at shared mapping. */
  g_backbuf = (unsigned short*)(g_shm + SHM_BACK_OFF);
  g_segs = (struct Segment*)(g_shm + SHM_SEGS_OFF);
  pin_core(id + 1);

  int last_mm_gen = -1;
  for (;;) {
    int seq = __atomic_load_n(&g_share->frame_seq);
    if (__atomic_load_n(&g_share->quit)) {
      exit(0);
    }
    if (seq != last_seq) {
      int y0 = g_share->y_split[id];
      int y1 = g_share->y_split[id + 1];
      int b0 = g_share->b_split[id];
      int b1 = g_share->b_split[id + 1];
      g_seg_count = g_share->seg_count;
      if (g_share->is_garage) {
        render_garage_band(&g_share->scene, g_backbuf, y0, y1);
      } else {
        render_band(&g_share->scene, g_backbuf, y0, y1);
        /* Worker 0 owns rows [0, 108) containing Rearview Mirror, 2D Minimap & Countdown! */
        if (id == 0) {
          if (g_share->minimap_gen != last_mm_gen) {
            int mi;
            for (mi = 0; mi < 64; ++mi) g_minimap[mi] = g_share->minimap[mi];
            last_mm_gen = g_share->minimap_gen;
          }
          render_overlays(&g_share->scene, g_backbuf);
        }
      }
      /* Phase 1 done: atomic barrier -> Phase 2 equal-height parallel tear-free blit! */
      __atomic_store_n(&g_share->done_seq[id], seq);
      while (__atomic_load_n(&g_share->blit_seq) != seq) {
        if (__atomic_load_n(&g_share->quit)) exit(0);
      }
      if (g_pixel_fb != NULL) {
        blit_band(g_pixel_fb, g_backbuf, b0, b1);
      }
      __atomic_store_n(&g_share->blit_done[id], seq);
      last_seq = seq;
      idle = 0;
      last_hb = g_share->heartbeat;
      stale_start = get_vga_frame_counter();
    } else {
      idle++;
      if ((idle & (WORKER_POLL_SPINS - 1)) == 0) {
        unsigned now = get_vga_frame_counter();
        if (g_share->heartbeat != last_hb) {
          last_hb = g_share->heartbeat;
          stale_start = now;
        } else if ((int)(now - stale_start) > WORKER_TIMEOUT_FRAMES) {
          exit(0);
        }
        if (idle > WORKER_POLL_SPINS * 8) {
          sleep(1);
        }
      }
    }
  }
}

void parallel_init(void) {
  int fd;
  if (g_backbuf == NULL) g_backbuf = g_backbuf_local;
  int i;
  void* map;

  g_parallel_active = 0;
  /* Check if Core 2 exists (machine has >= 3 cores); otherwise stay single-core. */
  if (pin_core(2) < 0) {
    pin_core(-1);
    return;
  }
  pin_core(0);

  /* Open basename-only temp file in cwd so Dioptase unlink() immediately unlinks the inode! */
  fd = open(".ovd_shm");
  if (fd < 0) {
    pin_core(-1);
    return;
  }

  map = (void*)mmap(SHM_TOTAL_SZ, fd, 0, MMAP_SHARED | MMAP_READ | MMAP_WRITE);
  close(fd);
  unlink(".ovd_shm");
  if ((int)map == -1 || map == NULL) {
    pin_core(-1);
    return;
  }

  g_shm = (unsigned char*)map;
  /* Copy any already-generated track segments into the shared region. */
  if (g_seg_count > 0) {
    copy_words(g_shm + SHM_SEGS_OFF, g_segs, (g_seg_count * (int)sizeof(struct Segment) + 3) >> 2);
  }
  g_backbuf = (unsigned short*)(g_shm + SHM_BACK_OFF);
  g_segs = (struct Segment*)(g_shm + SHM_SEGS_OFF);
  g_share = (struct ParallelShare*)(g_shm + SHM_CTRL_OFF);
  g_share->frame_seq = 0;
  g_share->done_seq[0] = 0;
  g_share->done_seq[1] = 0;
  g_share->blit_seq = 0;
  g_share->blit_done[0] = 0;
  g_share->blit_done[1] = 0;
  g_share->quit = 0;
  g_share->heartbeat = get_vga_frame_counter();
  /* Tuned horizontal band split:
   *   Worker 0 (Core 1): [0, 108)   -- sky, parallax, far horizon + mirror area
   *   Worker 1 (Core 2): [108, 174) -- mid road, sprites, distant rivals (+ blits itself!)
   *   Main     (Core 0): [174, 236) -- near road, 86-tri player car, sparks + overlays + blit */
  g_share->minimap_gen = 0;
  g_share->y_split[0] = 0;
  g_share->y_split[1] = 108;
  g_share->y_split[2] = 170;
  g_share->y_split[3] = VIEW_H;
  g_share->b_split[0] = 0;
  g_share->b_split[1] = 79;
  g_share->b_split[2] = 158;
  g_share->b_split[3] = VIEW_H;

  for (i = 0; i < NUM_WORKERS; ++i) {
    int c = fork();
    if (c == 0) {
      worker_loop(i);
      exit(0);
    }
    if (c < 0) {
      __atomic_store_n(&g_share->quit, 1);
      for (int k = 0; k < i; ++k) {
        if (g_worker_child[k] >= 0) wait_child(g_worker_child[k]);
        g_worker_child[k] = -1;
      }
      pin_core(-1);
      return;
    }
    g_worker_child[i] = c;
  }

  g_parallel_active = 1;
}

void parallel_render_frame(struct RenderScene* sc, int is_garage) {
  if (!g_parallel_active) {
    if (is_garage) {
      render_garage_band(sc, g_backbuf, 0, VIEW_H);
    } else {
      render_band(sc, g_backbuf, 0, VIEW_H);
      render_overlays(sc, g_backbuf);
    }
    if (g_pixel_fb != NULL) {
      blit_band(g_pixel_fb, g_backbuf, 0, VIEW_H);
    }
    return;
  }

  /* Publish immutable scene snapshot and wake both workers simultaneously! */
  {
    static int s_last_biome = -1;
    static int s_last_segs = -1;
    g_share->heartbeat = get_vga_frame_counter();
    g_share->is_garage = is_garage;
    g_share->seg_count = g_seg_count;
    if (sc->biome != s_last_biome || g_seg_count != s_last_segs) {
      int mi;
      for (mi = 0; mi < 64; ++mi) g_share->minimap[mi] = g_minimap[mi];
      g_share->minimap_gen++;
      s_last_biome = sc->biome;
      s_last_segs = g_seg_count;
    }
  }
  copy_words(&g_share->scene, sc, ((int)sizeof(struct RenderScene) + 3) >> 2);
  {
    int seq = __atomic_load_n(&g_share->frame_seq) + 1;
    int y_main0 = g_share->y_split[2];
    int y_main1 = g_share->y_split[3];
    int b_main0 = g_share->b_split[2];
    int b_main1 = g_share->b_split[3];
    unsigned t0;
    __atomic_store_n(&g_share->frame_seq, seq);

    /* Core 0 renders bottom band (hero 3D supercar + near road) concurrently! */
    if (is_garage) {
      render_garage_band(&g_share->scene, g_backbuf, y_main0, y_main1);
    } else {
      render_band(&g_share->scene, g_backbuf, y_main0, y_main1);
    }

    /* Phase 1 barrier: wait for Worker 0 & Worker 1 with timeout protection. */
    if (__atomic_load_n(&g_share->done_seq[0]) != seq ||
        __atomic_load_n(&g_share->done_seq[1]) != seq) {
      unsigned wait_spins = 0;
      t0 = 0;
      while (__atomic_load_n(&g_share->done_seq[0]) != seq ||
             __atomic_load_n(&g_share->done_seq[1]) != seq) {
        if ((++wait_spins & 8191) == 0) {
          unsigned now = get_vga_frame_counter();
          if (t0 == 0) t0 = now;
          else if ((int)(now - t0) > WORKER_TIMEOUT_FRAMES) {
            g_parallel_active = 0;
            break;
          }
        }
      }
    }
    /* Phase 2: All 3 bands ready in g_backbuf -> equal-height 3-core tear-free blit! */
    if (g_parallel_active) {
      unsigned wait_spins = 0;
      t0 = 0;
      __atomic_store_n(&g_share->blit_seq, seq);
      if (g_pixel_fb != NULL) {
        blit_band(g_pixel_fb, g_backbuf, b_main0, b_main1);
      }
      while (__atomic_load_n(&g_share->blit_done[0]) != seq ||
             __atomic_load_n(&g_share->blit_done[1]) != seq) {
        if (__atomic_load_n(&g_share->quit)) break;
        if ((++wait_spins & 8191) == 0) {
          unsigned now = get_vga_frame_counter();
          if (t0 == 0) t0 = now;
          else if ((int)(now - t0) > WORKER_TIMEOUT_FRAMES) {
            g_parallel_active = 0;
            break;
          }
        }
      }
    } else if (g_pixel_fb != NULL) {
      blit_band(g_pixel_fb, g_backbuf, 0, VIEW_H);
    }
  }
}

void parallel_shutdown(void) {
  int i;
  if (g_share != NULL) {
    g_share->quit = 1;
  }
  for (i = 0; i < NUM_WORKERS; ++i) {
    if (g_worker_child[i] >= 0) {
      wait_child(g_worker_child[i]);
      g_worker_child[i] = -1;
    }
  }
  g_parallel_active = 0;
  pin_core(-1);
}

#endif
