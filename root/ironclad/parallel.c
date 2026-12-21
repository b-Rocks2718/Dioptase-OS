#include "ironclad.h"
#include "../crt/sys.h"
#include "../crt/atomic.h"
#include "../crt/stdlib.h"
#include "../crt/string.h"

/*
 * Multi-core work-stealing 3D band scheduler.
 *
 * Concurrency & memory-model contract (AGENTS.md):
 *   - Dioptase memory ordering is sequentially consistent.
 *   - RenderShare lives in an unlinked file-backed MMAP_SHARED mapping so
 *     the game process (Core 0) and up to two render worker processes
 *     (pinned to Cores 1 and 2 via pin_core) share live page-cache pages.
 *   - Game process writes scene geometry into RenderShare, resets next_band=0,
 *     and atomically stores a new positive frame_seq.
 *   - Workers and the game process claim bands [0, NUM_BANDS) via hardware
 *     atomic fetch-add (__atomic_fetch_add -> fada) on RenderShare.next_band.
 *   - Each process rasterizes into its own private anonymous-mapped 320x20
 *     cbuf/zbuf (6.25 pages, fitting comfortably in the 16-entry TLB) and
 *     burst-copies its finished band rows into its disjoint slice of pixel_fb.
 *   - Workers publish completion via __atomic_store_n(&done_seq[w], seq) and
 *     auto-exit if quit is set or parent heartbeat goes stale (>180 frames).
 */

#define BAND_BUF_MAP_BYTES (7 * 4096)
#define WORKER_POLL_CHECK 16384
#define WORKER_SPIN_FRAMES 6
#define HEARTBEAT_STALE_FRAMES 180
#define FRAME_WAIT_TIMEOUT 90

static unsigned short* local_cbuf;
static unsigned short* local_zbuf;
static int worker_descs[RENDER_WORKERS];
static int active_workers;
static bool workers_enabled = true;

/* Allocate page-aligned private band color & 1/z scratch buffers. */
static bool alloc_local_band_bufs(void) {
  void* mem = mmap(BAND_BUF_MAP_BYTES, MMAP_ANON, 0, MMAP_READ | MMAP_WRITE);
  if (mem == (void*)-1 || mem == NULL) return false;
  local_cbuf = (unsigned short*)mem;
  local_zbuf = local_cbuf + BAND_PIXELS;
  return true;
}

/* Main loop executed by a forked render worker process on Core 2 or 3. */
static void worker_loop(int worker_id, volatile short* pixel_fb) {
  if (pin_core(worker_id + 2) < 0) {
    /* Machine has fewer cores than needed for this worker; exit cleanly. */
    exit(0);
  }
  request_priority(DIOPTASE_PRIORITY_HIGH);

  if (!alloc_local_band_bufs()) {
    exit(1);
  }

  int last_seq = 0;
  int idle_spins = 0;
  unsigned last_frame_vga = get_vga_frame_counter();

  for (;;) {
    if (__atomic_load_n(&g_share->quit) != 0) {
      exit(0);
    }

    int seq = __atomic_load_n(&g_share->frame_seq);
    if (seq != last_seq && seq > 0) {
      last_seq = seq;
      idle_spins = 0;

      for (;;) {
        int band = __atomic_fetch_add(&g_share->next_band, 1);
        if (band >= NUM_BANDS) break;
        rasterize_one_band(g_share, band, local_cbuf, local_zbuf, pixel_fb);
      }
      __atomic_store_n(&g_share->done_seq[worker_id], seq);
      last_frame_vga = get_vga_frame_counter();
      continue;
    }

    ++idle_spins;
    if ((idle_spins & (WORKER_POLL_CHECK - 1)) == 0) {
      unsigned now = get_vga_frame_counter();
      unsigned hb = (unsigned)__atomic_load_n(&g_share->heartbeat);
      if ((int)(now - hb) > HEARTBEAT_STALE_FRAMES) {
        exit(0);
      }
      if ((int)(now - last_frame_vga) > WORKER_SPIN_FRAMES) {
        sleep(1);
      }
    }
  }
}

/* Create shared RenderShare mapping and fork render workers onto Cores 2..3. */
int parallel_init(volatile short* pixel_fb) {
  active_workers = 0;
  for (int i = 0; i < RENDER_WORKERS; ++i) worker_descs[i] = -1;

  if (!alloc_local_band_bufs()) return -1;

  unsigned shm_bytes = ((unsigned)sizeof(struct RenderShare) + 4095u) & ~4095u;
  char* shm_name = ".ironclad_shm";
  unlink(shm_name);

  int fd = open(shm_name);
  bool mapped_shared = false;
  if (fd >= 0) {
    static unsigned char zero_chunk[1024];
    unsigned written = 0;
    bool write_ok = true;
    while (written < shm_bytes) {
      unsigned step = shm_bytes - written;
      if (step > 1024u) step = 1024u;
      if (write(fd, zero_chunk, step) != (int)step) {
        write_ok = false;
        break;
      }
      written += step;
    }
    if (write_ok) {
      void* p = mmap(shm_bytes, fd, 0, MMAP_SHARED | MMAP_READ | MMAP_WRITE);
      if (p != (void*)-1 && p != NULL) {
        g_share = (struct RenderShare*)p;
        mapped_shared = true;
      }
    }
    close(fd);
    unlink(shm_name);
  }

  if (!mapped_shared) {
    /* Fallback to private anonymous memory if cwd is not writable. */
    void* p = mmap(shm_bytes, MMAP_ANON, 0, MMAP_READ | MMAP_WRITE);
    if (p == (void*)-1 || p == NULL) return -1;
    g_share = (struct RenderShare*)p;
  }

  memset(g_share, 0, sizeof(struct RenderShare));
  g_share->biome_id = -1;
  __atomic_store_n(&g_share->heartbeat, (int)get_vga_frame_counter());

  request_priority(DIOPTASE_PRIORITY_HIGH);

  if (mapped_shared) {
    for (int w = 0; w < RENDER_WORKERS; ++w) {
      /* Probe whether target core exists before spawning worker. */
      if (pin_core(w + 2) < 0) {
        pin_core(-1);
        break;
      }
      pin_core(-1);

      int child = fork();
      if (child == 0) {
        worker_loop(w, pixel_fb);
        exit(0);
      } else if (child > 0) {
        worker_descs[w] = child;
        active_workers++;
      }
    }
  }

  /* Pin main game process to Core 1 (leaving Core 0 for audio + OS IRQs),
   * falling back to Core 0 on single-core machines. */
  if (pin_core(1) < 0) {
    pin_core(0);
  }

  workers_enabled = (active_workers > 0);
  return 0;
}

/* Refresh worker watchdog heartbeat during paused or map overlay states. */
void parallel_touch_heartbeat(void) {
  if (g_share != NULL) {
    __atomic_store_n(&g_share->heartbeat, (int)get_vga_frame_counter());
  }
}

/* Stop and reap any live render worker child processes cleanly. */
void parallel_shutdown(void) {
  if (g_share != NULL) {
    __atomic_store_n(&g_share->quit, 1);
  }
  for (int i = 0; i < RENDER_WORKERS; ++i) {
    if (worker_descs[i] >= 0) {
      signal_child(worker_descs[i], SIGNAL_TERMINATE);
      wait_child(worker_descs[i]);
      worker_descs[i] = -1;
    }
  }
  active_workers = 0;
}

/* Dispatch all 10 viewport bands across active workers + main core and sync. */
void parallel_render_bands(volatile short* pixel_fb, bool use_workers) {
  render3d_finalize_bins();
  __atomic_store_n(&g_share->heartbeat, (int)get_vga_frame_counter());

  if (!use_workers || !workers_enabled || active_workers <= 0) {
    for (int b = 0; b < NUM_BANDS; ++b) {
      rasterize_one_band(g_share, b, local_cbuf, local_zbuf, pixel_fb);
    }
    return;
  }

  __atomic_store_n(&g_share->next_band, 0);
  int seq = g_share->frame_seq + 1;
  if (seq <= 0) seq = 1;
  __atomic_store_n(&g_share->frame_seq, seq);

  /* Main core steals bands alongside the workers until all 10 are claimed. */
  for (;;) {
    int band = __atomic_fetch_add(&g_share->next_band, 1);
    if (band >= NUM_BANDS) break;
    rasterize_one_band(g_share, band, local_cbuf, local_zbuf, pixel_fb);
  }

  /* Wait for registered worker slots to finish their final band. */
  unsigned start_frame = get_vga_frame_counter();
  for (int w = 0; w < RENDER_WORKERS; ++w) {
    if (worker_descs[w] < 0) continue;
    int spins = 0;
    while (__atomic_load_n(&g_share->done_seq[w]) != seq) {
      if ((++spins & 2047) == 0) {
        if ((int)(get_vga_frame_counter() - start_frame) > FRAME_WAIT_TIMEOUT) {
          /* Stop stalled workers cleanly before falling back to solo mode. */
          parallel_shutdown();
          workers_enabled = false;
          return;
        }
      }
    }
  }
}

/* Enable or disable multi-core worker dispatch (toggled with '['). */
void parallel_set_enabled(bool en) {
  workers_enabled = en && (active_workers > 0);
}

/* Report whether multi-core worker dispatch is currently active. */
bool parallel_is_enabled(void) {
  return workers_enabled && (active_workers > 0);
}

/* Total number of cores rendering the 3D viewport (1 + active workers). */
int parallel_worker_count(void) {
  return parallel_is_enabled() ? (1 + active_workers) : 1;
}
