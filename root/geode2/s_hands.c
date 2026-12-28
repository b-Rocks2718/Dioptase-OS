/* The sandbox hand. Each picture turns around the grip, so walking, landing
 * and reaching can move all the poses alike. Choose a tool once per stroke:
 * the block may already be gone when the head comes down. */
#include "sand.h"
#include "body.h"
#include "s_held.h"

/* A run of pictures in sandheld.dat, with an optional item in the palm. */
struct Grip {
  int first;
  int grade;
  int item;
};

static struct Grip shown;
static struct Grip digging;
static int pose;
static int lowered;                  /* ticks down from the ready position */
static int stride;                   /* one cycle for two steps */
static int sway;
static int landing;
static int last_vy;
static int reach;
#define CHANGE 4                     /* ticks each way to change equipment */
#define REACH_TIME 10

/* Bare hands at grade zero. Creative digging has the best tool from the start. */
static void tool(struct Grip* g){
  int type = BLOCK_AIR;
  if (pl.aim){
    if (pl.aim_body >= 0) type = BODY_AT(&bodies[pl.aim_body], pl.aim_x, pl.aim_y, pl.aim_z);
    else type = world_get(pl.aim_x, pl.aim_y, pl.aim_z);
  }
  int which = g_blocks[type].spare[0];
  g->grade = sb.mode == SB_CREATIVE ? HEAD_GRADES : sb.tools;
  g->item = 0;
  g->first = SH_FIST;
  if (!g->grade) return;
  if (which == TOOL_PICK) g->first = SH_PICK;
  if (which == TOOL_AXE) g->first = SH_AXE;
  if (which == TOOL_SPADE) g->first = SH_SPADE;
}

/* A weapon has a picture of its own even when the belt holds a block. */
static int weapon_picture(int kind){
  if (kind == KIND_SWORD) return SH_SWORD;
  if (kind == KIND_HAMMER) return SH_HAMMER;
  if (kind == KIND_SPEAR) return SH_SPEAR;
  if (kind == KIND_BOW) return SH_BOW;
  if (kind == KIND_THROWN) return SH_THROW;
  return SH_FIST;
}

/* Combat and digging take the hand at once. Otherwise lower it to change
 * items, reversing smoothly if the player changes back halfway through. */
static void choose(void){
  int kind;
  pose = 0;
  if (fight_pose(&kind, &pose)){
    shown.first = weapon_picture(kind);
    shown.grade = fight_grade();
    shown.item = 0;
    lowered = 0;
    return;
  }
  if (pl.swing && !fight_on()){
    /* The digger in s_hand.c counts a 14-tick stroke. Contact is tick six. */
    static unsigned char swing[14] = {0,1,1,2,2,2,3,4,4,5,5,6,6,6};
    if (pl.swing == 1) tool(&digging);
    shown = digging;
    pose = swing[pl.swing];
    lowered = 0;
    return;
  }
  struct Stack* s = pack_hand();
  struct Grip next;
  if (!s->count) tool(&next);
  else {
    struct ItemInfo* it = item_info(s->item);
    next.first = weapon_picture(it->kind);
    next.grade = it->grade;
    next.item = 0;
    if (next.first == SH_FIST || next.first == SH_THROW){
      next.first = SH_PALM;
      next.item = s->item;
    }
  }
  if (sb.ticks == 1){
    shown = next;
    lowered = 0;
  } else if (shown.first != next.first || shown.item != next.item || shown.grade != next.grade){
    lowered += 1;
    if (lowered >= CHANGE){
      shown = next;
      lowered = CHANGE;
    }
  } else if (lowered) lowered -= 1;
}

/* Advance motion only on ticks, even when one picture spans several ticks. */
void hands_sand_tick(void){
  choose();
  if (sb.ticks == 1){
    landing = 0;
    reach = 0;
    last_vy = 0;
    sway = 0;
    stride = 0;
  }
  int speed = pl.ground ? fx_near_hypot(pl.vx, pl.vz) : 0;
  stride = (stride + (speed >> 5)) & ANGLE_MASK;
  sway += (fx_min(speed, 8192) - sway) / 4;
  if (pl.ground && last_vy < -2000) landing = fx_min(-last_vy / 1100, 10);
  else if (landing) landing -= 1;
  last_vy = pl.vy;
  if (hands_reach){
    reach = REACH_TIME;
    hands_reach = 0;
  } else if (reach) reach -= 1;
}

/* Place either the grip or its contents at their common light level. */
static void layer(struct Frame* f, int kind, int what, int x, int y, int dark){
  if (f->flats >= FLATS_MAX) return;
  struct Flat* t = &f->flat[f->flats++];
  t->kind = (short)kind;
  t->what = (short)what;
  t->x = (short)x;
  t->y = (short)y;
  t->w = 0;
  t->h = 0;
  t->colour = (short)fx_clamp(shown.grade, 1, HEAD_GRADES);
  t->fade = (short)dark;
}

/* The hilt follows through past the point of contact. Keep the cuff below
 * the bottom of the view even on the highest stroke. */
void hands_sand_draw(struct Frame* f){
  static short across[7] = {0, 8, 13, -46, -62, -38, -13};
  static short down[7] = {0, -8, -16, -19, -2, 11, 7};
  static short bow_x[5] = {-12, -30, -43, -55, -36};
  if (pl.lost || pack_open() || map_open() || pl.steers) return;
  int x = 269 + (fx_sin(stride) * (sway >> 5) >> 22);
  int y = 196 + landing + (fx_sin(stride * 2) * (sway >> 5) >> 22);
  y += fx_sin(g_ticks * 21) >> 15;
  if (shown.first == SH_BOW){
    x += bow_x[pose];
    y -= pose ? 22 : 8;
  } else if (shown.first == SH_SPEAR && (pose == 3 || pose == 4)){
    /* Thrust along the bright line of the lunge instead of sweeping sideways. */
    x -= pose == 3 ? 61 : 69;
    y -= pose == 3 ? 25 : 28;
  } else if (shown.first == SH_THROW || reach){
    x -= 44;
    y -= 15;
  } else if (shown.item && item_info(shown.item)->kind == KIND_FOOD && !pl.dig){
    int bite = hand_progress();
    x -= fx_min(bite, 160) / 2;
    y -= fx_min(bite, 120) / 6 + (fx_sin(bite * 48) >> 14);
  } else {
    x += across[pose];
    y += down[pose];
  }
  y += lowered * 24;
  int light = light_here(pl.x >> FIX_SHIFT, (pl.y + FIX_ONE) >> FIX_SHIFT, pl.z >> FIX_SHIFT);
  int dark = fx_clamp(5 - light / 36, 0, 4);
  layer(f, FLAT_SAND_HELD, reach ? SH_THROW : shown.first + pose, x, y, dark);
  if (!reach && shown.item) layer(f, FLAT_IN_PALM, shown.item, x - 5, y - 19, dark);
}
