/* What is shown over the picture while one plays (sand.h). Nothing stays that is not needed:
 * the belt and one's health; all else comes when something has happened, and goes. */
#include "s_ui.h"
#include "s_pack.h"
#include "s_hint.h"
#include "s_lore.h"
#include "s_kit.h"
#include "s_dawn.h"
#include "s_end.h"
#include "body.h"
#include "icons.h"
#include "assets.h"
#include "s_mob.h"

#define BELT_X 75                    /* of its first place: (VIEW_W - 9 * UI_PITCH + 1) / 2 */
#define BELT_Y 212
#define HEALTH_Y 194
#define NAME_TIME 80                 /* ticks a name is shown, and what one has got */
#define GOT_TIME 150
#define GOTS 5
#define SHAKE_TIME 22
#define LOW 4                        /* points at which one's heart is heard */
#define BEAT 50                      /* ticks */

/* What has come into the pack a moment ago, or has been taken out of it. */
struct Got {
  int item;
  int count;                         /* below 0: it is gone */
  int time;                          /* ticks it is still to be seen */
};
static struct Got gots[GOTS];
static int was_health;
static int shake;
static int lost_from;                /* the health before the blow: these crystals flash */
static int named;                    /* the item whose name is shown */
static int name_time;
static int was_slot;
static int beat;
static int struck_yaw;               /* where the last blow has come from, in the world: 4096 to the turn */
static int struck_time;
static int boss_heart;               /* a guardian is fought: which, and what is left of it */
static int boss_life;
static int boss_most;
static int boss_time;
static int boss_shown;               /* the bar itself, 0 .. BAR_W */
static int boss_white;               /* and the piece just lost, which is still white: so far it goes, */
static int boss_wait;                /* and stays for so many ticks */
#define WHITE_STAYS 34
#define BAR_W 120

void sand_hud_got(int item, int count){
  int at = -1;
  /* Whoever has the pack open sees it come. */
  if (pack_open()) return;
  for (int i = 0; i < GOTS; ++i) if (gots[i].time && gots[i].item == item && gots[i].count < 0 == count < 0) at = i;
  if (at < 0){
    /* The oldest one makes room: they stand in the order in which they came. */
    for (int i = GOTS - 1; i > 0; --i) gots[i] = gots[i - 1];
    at = 0;
    gots[0].item = item;
    gots[0].count = 0;
  }
  gots[at].count += count;
  gots[at].time = GOT_TIME;
}

void sand_hud_guard(int heart, int life, int most){
  boss_heart = heart;
  boss_life = life;
  boss_most = fx_max(most, 1);
  boss_time = 40;
}

static int steers_for;               /* ticks one has held the helm, */
static int by_helm_for;              /* and stood beside it without */

void sand_hud_tick(void){
  steers_for = pl.steers ? steers_for + 1 : 0;
  by_helm_for = pl.helm >= 0 && !pl.steers ? by_helm_for + 1 : 0;
  for (int i = 0; i < GOTS; ++i) if (gots[i].time > 0) gots[i].time -= 1;
  if (sb.health < was_health){
    shake = SHAKE_TIME;
    lost_from = was_health;
  }
  was_health = sb.health;
  if (shake > 0) shake -= 1;
  if (struck_time > 0) struck_time -= 1;
  int item = pack_hand()->count ? pack_hand()->item : 0;
  if (item != named || sb.slot != was_slot) name_time = item ? NAME_TIME : 0;
  named = item;
  was_slot = sb.slot;
  if (name_time > 0) name_time -= 1;
  chart_look();
  lore_look();
  beat = sb.mode == SB_SURVIVAL && sb.health <= LOW && !pl.lost ? (beat + 1) % BEAT : 0;
  if (boss_time > 0 && --boss_time == 0) boss_shown = boss_white = 0;
  if (boss_time){
    int to = fx_max(boss_life, 0) * BAR_W / boss_most;
    if (to < boss_shown) boss_wait = WHITE_STAYS;
    boss_shown = to > boss_shown ? fx_min(to, boss_shown + 2) : to;
    if (boss_wait > 0) boss_wait -= 1;
    else boss_white -= 2;
    boss_white = fx_max(boss_white, boss_shown);
  }
}

/* ---- the middle of the picture ---- */

#define AIM_LOWEST 207               /* never behind the belt: there the outline of the block says where */
static void draw_aim(struct Frame* f){
  /* One can aim further up and down than the view tilts. */
  int beyond = (pl.pitch >> 4) - f->cam.pitch;
  int y = VIEW_H / 2 - (beyond ? fx_mul(fx_div(fx_sin(beyond), fx_max(fx_cos(beyond), 6000)), FOCAL) : 0);
  int x = VIEW_W / 2;
  y = fx_min(y, AIM_LOWEST);
  int tries = pl.aim == 2 && pl.swing;
  hud_icon(f, tries || pl.refused ? ICON_AIM_NO : pl.helm >= 0 && !pl.steers ? ICON_AIM_USE : ICON_AIM, x, y, 0);
  if (tries && pl.aim_body < 0 && pl.aim_y > 1){
    int grade = g_blocks[world_get(pl.aim_x, pl.aim_y, pl.aim_z)].spare[1];
    if (grade >= 1 && grade <= 5) ui_thing(f, ITEM_TOOLS + grade - 1, 0, x + 8, y - 8, 0);
  }
  int part = pl.dig ? pl.dig * 256 / DIG_DONE : hand_progress();
  if (part <= 0) return;
  /* How far it is: dots on a ring. */
  for (int i = 0; i <= part * 12 >> 8; ++i){
    int a = i * 341 - 1024;
    hud_box(f, x + (fx_cos(a) * 9 >> 16), y + (fx_sin(a) * 9 >> 16), 2, 2, 0xDEF, 0);
  }
}

/* ---- from where it comes ---- */

/* Around the cross as on a dial, ahead is up: red where a blow has just come from; and like iron
 * in a fire, the nearer the blow the brighter, where somebody lifts an arm whom one cannot see. */
#define DIAL 47                      /* pixels from the cross */
#define DIAL_STEP 60                 /* angles from one dot to the next */
#define STRUCK_TIME 54               /* ticks a blow is shown */
#define WARNED 20                    /* blocks: nobody further away is told of */
void sand_hud_struck(int from_x, int from_z){
  int dx = from_x - pl.x;
  int dz = from_z - pl.z;
  /* What comes from nowhere, a fall, hunger for air, has no side. */
  if (fx_near_hypot(dx, dz) < 6000) return;
  struck_yaw = fx_atan2(dz >> 4, dx >> 4);
  struck_time = STRUCK_TIME;
}

/* An arc of the dial around a direction of the world, so many dots to both sides. */
static void dial(struct Frame* f, int yaw, int dots, int colour, int fade){
  int a = (yaw - (pl.yaw >> 4)) & ANGLE_MASK;
  if (fade > 7) return;
  for (int i = -dots; i <= dots; ++i){
    int b = (a + i * DIAL_STEP) & ANGLE_MASK;
    int thick = i == -dots || i == dots ? 2 : 4;
    hud_box(f, VIEW_W / 2 + (fx_sin(b) * DIAL >> FIX_SHIFT) - thick / 2, VIEW_H / 2 - (fx_cos(b) * DIAL >> FIX_SHIFT) - thick / 2, thick, thick, colour, fade);
  }
}

/* Is the middle of a creature in the picture? */
static int in_picture(struct Frame* f, struct Mob* m){
  int dx = m->x - pl.x >> 4;
  int dy = m->y + mob_kinds[m->kind].height / 2 - pl.y - pl.eye >> 4;
  int dz = m->z - pl.z >> 4;
  int a = pl.yaw >> 4;
  int p = f->cam.pitch & ANGLE_MASK;
  int level = fx_mul(dx, fx_cos(a)) + fx_mul(dz, fx_sin(a));
  int side = fx_mul(dz, fx_cos(a)) - fx_mul(dx, fx_sin(a));
  int ahead = fx_mul(level, fx_cos(p)) + fx_mul(dy, fx_sin(p));
  int high = fx_mul(dy, fx_cos(p)) - fx_mul(level, fx_sin(p));
  return ahead > 0 && (fx_abs(side) >> 4) * FOCAL < (ahead >> 4) * (VIEW_W / 2) && (fx_abs(high) >> 4) * FOCAL < (ahead >> 4) * (VIEW_H / 2 + 20);
}

static void draw_dial(struct Frame* f){
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    if (!m->kind || m->state != MS_SIGN || mob_far(m) > WARNED << FIX_SHIFT || in_picture(f, m)) continue;
    int part = fx_min(m->time * 8 / fx_max(m->sign, 1), 7);
    /* What comes up right under one's feet is on every side. */
    if (mob_far(m) < FIX_ONE * 3 / 4){
      dial(f, 0, ANGLE_COUNT / DIAL_STEP / 2, part > 5 ? 0x9EF : 0x3AF, 4 - part * 4 / 7);
      continue;
    }
    dial(f, mob_angle(m, pl.x, pl.z) + ANGLE_COUNT / 2, 3 + part / 3, part > 5 ? 0x9EF : 0x3AF, 4 - part * 4 / 7);
  }
  if (struck_time) dial(f, struck_yaw, 6, 0x23F, struck_time > 40 ? 0 : 7 - struck_time / 6);
}

/* ---- below ---- */

static void draw_belt(struct Frame* f){
  ui_pane(f, BELT_X - 3, BELT_Y - 3, BELT * UI_PITCH + 5, 24);
  ui_cells(f, BELT_X, BELT_Y, BELT, 1);
  for (int i = 0; i < BELT; ++i) if (sb.pack[i].count) ui_thing(f, sb.pack[i].item, sb.mode == SB_CREATIVE ? 0 : sb.pack[i].count, BELT_X + 1 + i * UI_PITCH, BELT_Y + 1, 0);
  ui_frame(f, BELT_X + sb.slot * UI_PITCH, BELT_Y, 18, 18, UI_GOLD);
}

/* Two points to a crystal. They jump when one is hit, and those that are lost flash; the last
 * two beat. */
static void draw_health(struct Frame* f){
  int wide = ui_sign_width(SICON_CRYSTAL_FULL) + 1;
  for (int i = 0; i * 2 < fx_max(sb.most, sb.health); ++i){
    int x = BELT_X - 2 + i * wide;
    int y = HEALTH_Y;
    if (shake) y += (fx_sin((shake * 700 + i * 900) & ANGLE_MASK) * shake / SHAKE_TIME) * 3 >> 16;
    else if (beat && beat < 16) y -= beat < 6 || beat > 10;
    int icon = sb.health >= i * 2 + 2 ? SICON_CRYSTAL_FULL : sb.health > i * 2 ? SICON_CRYSTAL_HALF : SICON_CRYSTAL_EMPTY;
    int gone = shake > 6 && lost_from > i * 2 && sb.health < i * 2 + 2;
    ui_sign(f, gone ? SICON_CRYSTAL_FLASH : icon, x, y, 0);
  }
}

/* Breath under water, bubbles from the right side of the belt, and what food has left. */
static void draw_right(struct Frame* f){
  int right = BELT_X + BELT * UI_PITCH;
  int breath = sand_breath();
  int y = HEALTH_Y;
  if (breath < 256){
    int wide = ui_sign_width(SICON_BUBBLE) + 1;
    int left = (breath * 9 + 255) >> 8;
    for (int i = 0; i < 9; ++i) if (i < left || (i == left && breath % 28 > 20)) ui_sign(f, i < left ? SICON_BUBBLE : SICON_BUBBLE_OUT, right - (i + 1) * wide, y + 1, 0);
    y -= 20;
  }
  for (int i = 0; i < BOONS; ++i){
    if (!sb.boon[i] || i > BOON_WARM) continue;
    right -= 18;
    /* It goes with a flicker. */
    if (sb.boon[i] < 300 && (sb.boon[i] & 15) < 5) continue;
    ui_sign(f, SICON_BOON_MOSS + i, right + 1, y - 7, 0);
    int bar = fx_clamp(sb.boon[i] * 14 / 7200 + 1, 1, 14);
    hud_box(f, right + 1, y + 10, 16, 3, 0x211, 0);
    hud_box(f, right + 2, y + 11, bar, 1, 0x8D8, 0);
  }
}

/* The hearts that are called with a key of their own, with that key. */
static void draw_hearts(struct Frame* f){
  int x = 8;
  if (sb.mode == SB_CREATIVE) return;
  if (power(HEART_GREEN)){
    ui_sign(f, SICON_HEART_GREEN, x, 199, 0);
    ui_sign(f, SICON_KEY_Z, x + 1, 217, 2);
    x += 20;
  }
  if (power(HEART_VIOLET)){
    ui_sign(f, SICON_HEART_VIOLET, x, 199, 0);
    ui_sign(f, SICON_KEY_X, x + 1, 217, 2);
  }
}

/* ---- at the sides ---- */

static void draw_gots(struct Frame* f){
  int y = 186;
  for (int i = 0; i < GOTS; ++i){
    struct Got* g = &gots[i];
    if (!g->time) continue;
    int fade = fx_clamp(8 - g->time / 4, 0, 8);
    int in = fx_max(g->time - GOT_TIME + 8, 0) * 3;                      /* it slides in from the side */
    if (fade < 8){
      ui_thing(f, g->item, 0, VIEW_W - 22 + in, y, fade);
      int n = fx_min(fx_abs(g->count), 999);
      int x = VIEW_W - 25 - ui_number_width(n) + in;
      if (fade < 4) ui_number(f, n, x, y + 5, g->count < 0);
      if (fade < 4 && g->count < 0) hud_box(f, x - 5, y + 7, 3, 1, 0x68F, 0);
    }
    y -= 19;
  }
}

/* A guardian: its heart, and what is left of it, high in the middle. */
static void draw_guard(struct Frame* f){
  static short colours[8] = {0x8C5, 0xEA4, 0xFED, 0x5DF, 0xE6A, 0x45F, 0xCAF, 0xA79};
  if (!boss_time) return;
  int x = (VIEW_W - BAR_W) / 2;
  hud_box(f, x - 2, 12, BAR_W + 4, 8, 0x211, 0);
  hud_box(f, x, 14, BAR_W, 4, 0x433, 0);
  if (boss_white > boss_shown) hud_box(f, x + boss_shown, 14, boss_white - boss_shown, 4, 0xFFF, 0);
  hud_box(f, x, 14, boss_shown, 4, colours[boss_heart & 7], 0);
  hud_box(f, x, 14, boss_shown, 1, 0xFFF, 4);
  ui_sign(f, SICON_HEART_GREEN + (boss_heart & 7), x - 20, 8, 0);
}

/* ---- flying and steering ---- */

#define HELM_Y 168                   /* over the crystals of health */
#define HELM_TOLD 480                /* ticks for which all keys of the helm are shown */
static int key_at(struct Frame* f, int icon, int x){
  unsigned size = ICON_AT(icon)[0];
  hud_icon(f, icon, x, HELM_Y + 11 - (int)(size >> 16) / 2, 0);
  return x + (int)(size & 0xFFFF) + 2;
}
static int sign_at(struct Frame* f, int sign, int x){
  ui_sign(f, sign, x, HELM_Y + 11 - ui_sign_height(sign) / 2, 0);
  return x + ui_sign_width(sign) + 8;
}

/* A wing beside the belt says that one flies; a wheel there, that the keys move the ship, and which
 * one lets go of it. In the first seconds at the helm it is all of them. */
static void draw_moves(struct Frame* f){
  if (pl.flying && !pl.steers) ui_sign(f, SICON_BOON_LIGHT, 56, 221, 0);
  if (by_helm_for > 0 && by_helm_for < HELM_TOLD){
    ui_pane(f, 138, HELM_Y, 44, 22);
    key_at(f, ICON_KEY_E, 144);
    ui_thing(f, BLOCK_HELM, 0, 161, HELM_Y + 3, 0);
  }
  if (!steers_for) return;
  if (steers_for > HELM_TOLD){
    ui_thing(f, BLOCK_HELM, 0, 40, 217, 0);
    hud_icon(f, ICON_KEY_E, 57, 218, 0);
    return;
  }
  ui_pane(f, 66, HELM_Y, 190, 22);
  int x = key_at(f, ICON_KEY_W, 73);
  x = key_at(f, ICON_KEY_A, x);
  x = key_at(f, ICON_KEY_S, x);
  x = key_at(f, ICON_KEY_D, x) + 6;
  x = key_at(f, ICON_KEY_SPACE, x);
  x = sign_at(f, SICON_UP, x);
  x = key_at(f, ICON_KEY_C, x);
  x = sign_at(f, SICON_DOWN, x);
  x = key_at(f, ICON_KEY_E, x);
  sign_at(f, SICON_CROSS, x);
}

void sand_hud_draw(struct Frame* f){
  if (pl.lost || pack_open() || map_open() || lore_open() || dawn_shown() || end_shown()) return;
  draw_aim(f);
  draw_dial(f);
  kit_draw(f);
  draw_belt(f);
  draw_moves(f);
  if (sb.mode == SB_SURVIVAL) draw_health(f);
  draw_right(f);
  draw_hearts(f);
  draw_gots(f);
  draw_guard(f);
  guard_hud(f);
  hint_draw(f);
  lore_news(f);
  if (name_time){
    char* name = item_name(named);
    int y = sb.mode == SB_SURVIVAL ? 176 : 192;
    hud_text(f, (VIEW_W - hud_width(name)) / 2, y, name, fx_clamp(8 - name_time / 2, 0, 8));
  }
}
