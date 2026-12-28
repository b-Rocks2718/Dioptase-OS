/*
 * GEODE 2 in user mode as init, with no video, sound or input session.
 * Play the host tours at full speed and compare state every 256 ticks and at
 * the end. A different sum catches disagreements in arithmetic, scheduling
 * or saved state that would not necessarily change a single screenshot.
 * Check the lift grating and the rows surrounding a worker's output.
 * Finally stop all workers and give both renderers the same lit world.
 * bench_selftest compares the entire colour and depth fans and every pixel,
 * including unused fan entries that another worker might own in normal play.
 */
#include "../../../root/crt/print.h"
#include "../../../root/crt/sys.h"
#include "../../../root/geode2/game.h"
#include "../../../root/geode2/blocks.h"
#include "../../../root/geode2/plat.h"
#include "../../../root/geode2/assets.h"
#include "../../../root/geode2/frame.h"
#include "../../../root/geode2/crew.h"
#include "../../../root/geode2/body.h"
#include "../../../root/geode2/bench.h"
#include "../../../root/geode2/replay.h"
#include "../../../root/geode2/win.h"
#include "../../../root/geode2/far.h"

/* Name the first failed allocation or file before the workers start. */
static int check(char* part, int result){
  if (!result) return 0;
  int args[2];
  args[0] = (int)part;
  args[1] = result;
  printf("***FAIL geode2 guest: %s expected 0, got %d\n", args);
  return 1;
}

/* Keep the measured time in the raw log, separate from the stable verdict. */
static void elapsed(char* part, unsigned begin){
  int args[2];
  args[0] = (int)part;
  args[1] = get_current_jiffies() - begin;
  printf("geode2 guest %s: %d jiffies\n", args);
}

/* Each recording starts at its own door and owns a fresh save. */
static int play_record(char* path){
  unsigned begin = get_current_jiffies();
  int at = replay_play(path);
  elapsed(path, begin);
  if (!at) return 0;
  int args[2];
  args[0] = (int)path;
  args[1] = at;
  if (at < 0) printf("***FAIL geode2 guest: %s expected readable recording and world, got %d\n", args);
  else printf("***FAIL geode2 guest: %s expected matching state, first mismatch before tick %d\n", args);
  return 1;
}

/* Exercise the lift grille at eye level and tilted. Present only a middle
 * strip as a worker would. Both sides must leave every other row intact. */
static int grille(int pitch, unsigned short* ref, unsigned short* pic){
  struct Camera cam;
  cam.x = 120 * FIX_ONE + FIX_HALF;
  cam.y = 32 * FIX_ONE + FIX_HALF;
  cam.z = 224 * FIX_ONE + FIX_HALF;
  cam.yaw = 0;
  cam.pitch = pitch;
  g_view = tables_view(cam.y, cam.pitch);
  tables_sky(g_view);
  g_sky_pix = g_view->sky;
  int first = 3;
  int end = VIEW_H - 4;
  for (int plain = 1; plain >= 0; --plain){
    unsigned short* out = plain ? ref : pic;
    g_render_plain = plain;
    fill_words((unsigned*)out, 0x55555555, VIEW_W * VIEW_H / 2);
    fill_words((unsigned*)g_fan, 0x55555555, FAN_BYTES / 4);
    fill_words((unsigned*)g_depth, 0xAAAAAAAA, FAN_BYTES / 4);
    render_begin(&cam);
    for (int i = 0; i < g_view->item_count; ++i) render_item(i);
    render_present(out, first, end);
  }
  for (int i = 0; i < VIEW_W * VIEW_H; ++i){
    int y = i / VIEW_W;
    int expected = y < first || y >= end ? 0x5555 : ref[i];
    if (ref[i] != expected || pic[i] != expected){
      int args[6];
      args[0] = pitch;
      args[1] = i % VIEW_W;
      args[2] = y;
      args[3] = expected;
      args[4] = ref[i];
      args[5] = pic[i];
      printf("***FAIL geode2 Works pitch %d pixel (%d,%d): expected %x, C %x, asm %x\n", args);
      return 1;
    }
  }
  return 0;
}

/* Wait for ownership of all rows before using the renderer in init alone. */
static int check_lift(void){
  crew_wait();
  crew_settle();
  int block = world_get(124, 32, 224);
  if (block != BLOCK_GRATING){
    int args[2];
    args[0] = BLOCK_GRATING;
    args[1] = block;
    printf("***FAIL geode2 Works (124,32,224): expected grating %d, got %d\n", args);
    return 1;
  }
  unsigned short* pic = (unsigned short*)plat_alloc(VIEW_W * VIEW_H * 2);
  unsigned short* ref = (unsigned short*)plat_alloc(VIEW_W * VIEW_H * 2);
  if (!pic || !ref){
    puts("***FAIL geode2 Works: expected two picture buffers, allocation returned null\n");
    return 1;
  }
  return grille(0, ref, pic) || grille(-240, ref, pic);
}

/* A bell drives the glow curve while footsteps affect only the lamp.
 * Neither that curve nor the identity of the mount is in replay_sum. */
static int check_bell(void){
  for (int i = 1; i < sizeof(g_lighting->glow); ++i){
    if (g_lighting->glow[i]) return 0;
  }
  puts("***FAIL geode2 Hush: expected an active bell ring at the end, got zero glow\n");
  return 1;
}

/* The drift excerpt must end on a moving body of the right kind. */
static int check_ride(void){
  int kind = pl.on_body < 0 ? -1 : bodies[pl.on_body].kind;
  if (kind == BODY_WHALE) return 0;
  int args[2];
  args[0] = BODY_WHALE;
  args[1] = kind;
  printf("***FAIL geode2 Drift: expected rider on body kind %d, got %d\n", args);
  return 1;
}

/* The normal crew publishes completed jobs before returning to init.
 * Synchronous lighting makes the tick boundary match the host player. */
int main(void){
  unsigned start = get_current_jiffies();
  fx_init();
  if (check("world", world_init()) || check("window", win_init()) ||
      check("far land", far_init()) || check("light", light_init()) ||
      check("tables", tables_init()) || check("render", render_init()) ||
      check("textures.dat", textures_load(SET_STORY, "/geode2/data/textures.dat")) ||
      check("sand.dat", textures_load(SET_SAND, "/geode2/data/sand.dat")) ||
      check("models.dat", models_load("/geode2/data/models.dat")) ||
      check("icons.dat", icons_load("/geode2/data/icons.dat")) ||
      check("held.dat", held_load("/geode2/data/held.dat")) ||
      check("overlay", overlay_init()) || check("body", body_init()) ||
      check("crew", crew_init())) return 1;
  plat_shared_touch();
  plat_shared_forget();
  crew_start();
  crew_prompt = 1;
  elapsed("startup", start);
  int failed = play_record("/records/underwood.rep");
  int works = play_record("/records/works.rep");
  failed |= works;
  unsigned lift = get_current_jiffies();
  int drawing = works || check_lift();
  elapsed("lift", lift);
  failed |= play_record("/records/ember.rep");
  failed |= play_record("/records/hush.rep") || check_bell();
  failed |= play_record("/records/drift.rep") || check_ride();
  int sea = play_record("/records/still_sea.rep");
  crew_stop();
  if (!failed && !sea) puts("*** geode2: host recordings agree on the guest\n");
  if (sea) return 1;
  unsigned begin = get_current_jiffies();
  if (check("Still Sea renderer comparison", bench_selftest("12"))) return 1;
  elapsed("views", begin);
  if (drawing) return 1;
  puts("*** geode2: assembly and C draw the same views\n");
  elapsed("total", start);
  if (!failed) puts("***PASS geode2 guest\n");
  return failed;
}
