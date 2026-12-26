/* A region and its pictures for the test programs; see stage.h. */
#include "host.h"
#include "../../fx.h"
#include "../../plat.h"
#include "../../level.h"
#include "../../surf.h"
#include "../../render.h"
#include "../../scene.h"
#include "../../clefts.h"
#include "../../world.h"
#include "../../models.h"
#include "../../things.h"
#include "../../tool.h"
#include "stage.h"

struct Frame* stage_frame;
unsigned short* stage_picture;
int stage_split;

static int drawing;
static int walls;
static int pics;

int stage_init(int pictures){
  walls = level_init() ? -1 : surf_init();
  pics = models_init();
  int tools = tool_init();
  if (walls < 0 || pics < 0 || tools < 0){
    printf("cannot read the pictures in %s/data\n", host_root);
    return -1;
  }
  props_load();
  drawing = pictures;
  if (!pictures) return 0;
  for (int i = 0; i < pics; i++) models_prepare(i);
  for (int i = 0; i < tools; i++) tool_prepare(i);
  stage_frame = calloc(1, sizeof(struct Frame));
  stage_picture = calloc(SCR_W * 240, 2);
  return 0;
}

int stage_paint(int slot){
  if (!drawing) return 0;
  if (slots[slot].h->sky){
    char name[64];
    sprintf(name, "/cleave2/data/sky%d.dat", slots[slot].h->sky - 1);
    if (plat_read_file(name, surf_sky[slot], SKY_BYTES) != SKY_BYTES) printf("cannot read %s\n", name);
  }
  if (surf_begin(slot) < 0) return -1;
  for (int i = 0; i < surf_lists[slot].njobs; i++) surf_job(slot, i);
  return 0;
}

int stage_load(char* path){
  world_close(0);
  if (level_read(0, 0, path) || stage_paint(0)) return -1;
  cleft_windows(0);
  world_alone = 1;
  world_new();
  world_open(0);
  world_enter(0);
  things_reset();
  tool_reset();
  return 0;
}

/* Paint the walls anew if the lamps have been switched, as stream.c does it. */
static void follow_lamps(int slot){
  int lit = slots[slot].h->lit;
  int on = lit && worlds[slot].signal[lit];
  if (!lit || on == slots[slot].lamps) return;
  surf_relight(slot, on);
  for (int i = 0; i < surf_lists[slot].njobs; i++) surf_job(slot, i);
}

void stage_draw(int* pos, int up, int yaw, int pitch, int roll, int player){
  struct Eye e;
  for (int k = 0; k < SLOTS; k++) if (slots[k].nx) follow_lamps(k);
  scene_sky(sky_ticks);
  scene_eye(&e, pos, up, yaw, pitch, roll);
  scene_build(stage_frame, &e);
  if (player && nyou > 1){
    int at[3];
    world_camera(1 - eyes, at, &up, &yaw, &pitch, &roll);
    scene_eye(&e, at, up, yaw, pitch, roll);
    scene_inset(stage_frame, &e);
    stage_frame->other = you[1 - eyes].number;
  }
  stage_frame->split = stage_split;
  things_draw(stage_frame, player);
  tool_show(stage_frame, player);
  for (int k = 0; k < SLOTS; k++) if (slots[k].nx) surf_signals(k, worlds[k].signal, 1000);
  for (int i = 0; i < SCR_W*240; i++) stage_picture[i] = 0xF0F;
  raster_rows(stage_frame, stage_picture, 0, SCR_H);
}

void stage_look(void){
  int pos[3], up, yaw, pitch, roll;
  world_camera(eyes, pos, &up, &yaw, &pitch, &roll);
  stage_draw(pos, up, yaw, pitch, roll, 1);
}
