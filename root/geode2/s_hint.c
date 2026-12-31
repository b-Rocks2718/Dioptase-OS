/* The first minutes of a new world (s_hint.h): a key as a small picture, when it is first of
 * use, and never again once it has been pressed. No words; the picture beside the key is what
 * the key is for just now: the block one looks at, the thing in the hand, the bed one needs.
 *
 * One at a time. Whoever does a thing by themselves is not shown it, and what is no longer of
 * use goes and comes back when it is. Creative play has four of its own: flying, the pack, the
 * hands for large things and taking back. The settings have a switch for it. */
#include "s_ui.h"
#include "s_hint.h"
#include "s_mob.h"
#include "s_make.h"
#include "icons.h"
#include "assets.h"

#define FIRST_WALK 1
#define FIRST_DIG 2
#define FIRST_PACK 3
#define FIRST_MAKE 4
#define FIRST_PUT 5
#define FIRST_BELT 6
#define FIRST_JUMP 7
#define FIRST_NIGHT 8
#define FIRST_USE 9
#define FIRST_ROOT 10
#define FIRST_BELL 11
#define FIRST_EAT 12
#define FIRST_STRIKE 13
#define FIRST_DODGE 14
#define FIRST_MAP 15
#define FIRST_RUN 16
#define FIRST_HEART 17
#define FIRST_FLY 18
#define FIRST_HANDS 19
#define FIRST_BACK 20
#define FIRSTS 21

int hints_wanted = 1;

static int now;                      /* the one that is shown, or 0 */
static int now_time;                 /* ticks since it came */
static int gone_time;                /* ticks since the last one went */
static int wait[FIRSTS];              /* ticks it has been of use without being followed */
static int walked;                   /* ticks one has been walking */
static int pushed;                   /* ticks one walks against something */
#define BLOCKS_BY_HAND 9             /* whoever has put so many one by one is glad to hear of a quicker way */
static int put_before;               /* in creative play: how many had been put when this began */
static int was_item;
static int aimed;                    /* the block that is looked at, or 0 */
#define PAUSE 50                     /* ticks between two of them */
#define PATIENCE 1500                /* whoever has not followed one for so long does not want to */
#define SEEN 300                     /* ticks for one that only shows something */
#define NIGHT_LONG 420

static int known(int h){ return sb.hints >> h & 1; }

static void done(int h){
  sb.hints |= 1 << h;
  if (now == h){
    now = 0;
    gone_time = 0;
  }
}

/* Something of the pack that can be eaten, or 0; best what is in the hand. */
static int food(void){
  struct Stack* s = pack_hand();
  if (s->count && item_info(s->item)->kind == KIND_FOOD) return s->item;
  for (int i = 0; i < PACK; ++i) if (sb.pack[i].count && sb.pack[i].item != ITEM_DEW && item_info(sb.pack[i].item)->kind == KIND_FOOD) return sb.pack[i].item;
  return 0;
}

/* How many different things lie on the belt. */
static int on_belt(void){
  int n = 0;
  for (int i = 0; i < BELT; ++i) n += sb.pack[i].count > 0;
  return n;
}

/* Has this one a use at this moment? */
static int of_use(int h){
  int x;
  int y;
  int z;
  /* Before a guardian one has other things to look at than a map. */
  if (guard_awake() && h != FIRST_JUMP && h != FIRST_STRIKE && h != FIRST_DODGE && h != FIRST_EAT) return 0;
  if (h == FIRST_WALK) return 1;
  if (h == FIRST_DIG) return known(FIRST_WALK) && aimed && hand_time(aimed) > 0 && (g_blocks[aimed].dig == DIG_WOOD || wait[FIRST_WALK] == 0 || sb.ticks > 1500);
  if (h == FIRST_PACK) return on_belt() > 0 && (sb.count[COUNT_DUG] > 3 || make_have(ANY_LOG) > 0);
  if (h == FIRST_PUT) return pack_hand()->count > 1 && pack_hand()->item < 256 && (g_blocks[pack_hand()->item].flags & BF_SOLID) && aimed && known(FIRST_PACK);
  if (h == FIRST_BELT) return on_belt() > 2 && known(FIRST_PUT);
  if (h == FIRST_JUMP) return pushed > 14 || pl.wet == 2;
  if (h == FIRST_NIGHT) return sky_night() > 70 && win_realm == SB_SURFACE;
  if (h == FIRST_USE) return aimed == BLOCK_BENCH || aimed == BLOCK_KILN || aimed == BLOCK_ANVIL || aimed == BLOCK_CHEST || aimed == BLOCK_DOOR || aimed == BLOCK_BED;
  if (h == FIRST_ROOT) return sb.hearts >> HEART_GREEN & 1;
  if (h == FIRST_BELL) return sb.hearts >> HEART_VIOLET & 1;
  if (h == FIRST_EAT) return sb.health * 2 <= sb.most && food() > 0;
  if (h == FIRST_STRIKE) return mob_near(6, &x, &y, &z) >= 0;
  if (h == FIRST_DODGE) return mob_attackers > 0 && sb.count[COUNT_BEATEN] > 0;
  if (h == FIRST_MAP) return sb.count[COUNT_WAY] > 160 && known(FIRST_PACK);
  if (h == FIRST_RUN) return walked > 500;
  if (h == FIRST_HEART) return heart_near() >= 0;
  if (h == FIRST_FLY) return !pl.flying && sb.ticks > 260;
  if (h == FIRST_HANDS) return sb.count[COUNT_PUT] - put_before > BLOCKS_BY_HAND || (known(FIRST_PACK) && known(FIRST_FLY));
  if (h == FIRST_BACK) return known(FIRST_HANDS) && sb.count[COUNT_PUT] - put_before > 0;
  return 0;
}

/* What is most pressing comes first. */
static short order[FIRSTS] = {FIRST_HEART, FIRST_JUMP, FIRST_STRIKE, FIRST_DODGE, FIRST_EAT, FIRST_NIGHT, FIRST_USE, FIRST_ROOT, FIRST_BELL, FIRST_WALK, FIRST_DIG, FIRST_PACK, FIRST_PUT, FIRST_BELT, FIRST_RUN, FIRST_MAP, 0, 0, 0, 0, 0};

/* The same for creative play. */
static short order_creative[5] = {FIRST_FLY, FIRST_PACK, FIRST_HANDS, FIRST_BACK, 0};

/* Whoever does something has understood it. */
static void watch(struct Input* in){
  if (sb.mode == SB_CREATIVE){
    if (pl.flying) done(FIRST_FLY);
    if (pack_open()) done(FIRST_PACK);
    if ((in->pressed & IN_BUILD) && !known(FIRST_HANDS)){
      done(FIRST_HANDS);
      put_before = sb.count[COUNT_PUT];
    }
    if (in->pressed & IN_UNDO) done(FIRST_BACK);
    return;
  }
  int walks = in->held & (IN_FORWARD | IN_BACK | IN_LEFT | IN_RIGHT);
  walked = walks ? walked + 1 : 0;
  if (walked > 40) done(FIRST_WALK);
  if (walks && (in->held & IN_RUN)) done(FIRST_RUN);
  if (sb.count[COUNT_DUG] > 0) done(FIRST_DIG);
  if (pack_open()) done(FIRST_PACK);
  if (sb.count[COUNT_MADE] > 0) done(FIRST_MAKE);
  if (sb.count[COUNT_PUT] > 0) done(FIRST_PUT);
  if (in->slot || in->scroll) done(FIRST_BELT);
  if (in->pressed & IN_JUMP) done(FIRST_JUMP);
  if ((in->pressed & IN_USE) && of_use(FIRST_USE)) done(FIRST_USE);
  if (known(FIRST_ROOT) == 0 && of_use(FIRST_ROOT) && (in->pressed & IN_ROOT)) done(FIRST_ROOT);
  if (known(FIRST_BELL) == 0 && of_use(FIRST_BELL) && (in->pressed & IN_BELL)) done(FIRST_BELL);
  if (fight_on()) done(FIRST_STRIKE);
  if (fight_dodges()) done(FIRST_DODGE);
  if (map_open()) done(FIRST_MAP);
  if (guard_awake()) done(FIRST_HEART);
  int item = pack_hand()->count ? pack_hand()->item : 0;
  if ((in->held & IN_PUT) && item && item_info(item)->kind == KIND_FOOD && hand_progress() > 100) done(FIRST_EAT);
  was_item = item;
}

void hint_tick(struct Input* in){
  if (g_ticks % 20 == 0 && !pack_open()) make_count();
  aimed = pl.aim && pl.aim_body < 0 ? world_get(pl.aim_x, pl.aim_y, pl.aim_z) : 0;
  int speed = fx_abs(pl.vx) + fx_abs(pl.vz);
  pushed = (in->held & IN_FORWARD) && pl.ground && speed < 1200 ? pushed + 1 : 0;
  if (put_before < 0) put_before = sb.count[COUNT_PUT];
  watch(in);
  now_time += 1;
  gone_time += 1;
  if (now && (!of_use(now) || pl.lost)){
    /* It may come back. But one that leaves at once would only flicker. */
    if (now_time < 40 && !pl.lost) return;
    now = 0;
    gone_time = 0;
  }
  if (now){
    wait[now] += 1;
    if (wait[now] > (now == FIRST_NIGHT ? NIGHT_LONG : now == FIRST_ROOT || now == FIRST_BELL ? SEEN * 2 : PATIENCE)) done(now);
    return;
  }
  if (gone_time < PAUSE || sb.ticks < 70 || pl.lost || !hints_wanted) return;
  for (int i = 0; ; ++i){
    int h = sb.mode == SB_CREATIVE ? order_creative[i] : order[i];
    if (!h) return;
    if (known(h) || !of_use(h)) continue;
    now = h;
    now_time = 0;
    if (now != FIRST_WALK) audio_effect(SFX_MENU_MOVE, 60);
    return;
  }
}

void hint_clear(void){
  now = 0;
  put_before = -1;
  gone_time = 0;
  walked = 0;
  for (int i = 0; i < FIRSTS; ++i) wait[i] = 0;
}

int hint_shown(void){ return now; }

int hint_make(void){ return hints_wanted && sb.mode == SB_SURVIVAL && !known(FIRST_MAKE); }

/* ---- a picture ---- */

/* The pictures stand beside each other; first they are counted, then drawn from the middle. */
#define KEY 0                        /* of icons.h */
#define SIGN 1                       /* of s_icons.h */
#define THING 2
#define GAP 3
static short part_kind[12];
static short part_what[12];
static int parts;
static void part(int kind, int what){
  part_kind[parts] = (short)kind;
  part_what[parts++] = (short)what;
}

static int key_width(int icon){ return (int)(ICON_AT(icon)[0] & 0xFFFF); }
static int key_height(int icon){ return (int)(ICON_AT(icon)[0] >> 16); }
static int part_width(int i){
  return part_kind[i] == KEY ? key_width(part_what[i]) : part_kind[i] == SIGN ? ui_sign_width(part_what[i]) : part_kind[i] == THING ? 16 : part_what[i];
}

static void lay_out(void){
  parts = 0;
  int item = pack_hand()->count ? pack_hand()->item : 0;
  if (now == FIRST_DIG){
    part(KEY, ICON_MOUSE_LEFT);
    part(THING, aimed ? aimed : BLOCK_LOG);
  } else if (now == FIRST_PACK){
    part(KEY, ICON_KEY_TAB);
    part(SIGN, SICON_PACK);
  } else if (now == FIRST_PUT){
    part(KEY, ICON_MOUSE_RIGHT);
    part(THING, item);
  } else if (now == FIRST_BELT){
    part(KEY, ICON_MOUSE_WHEEL);
    part(SIGN, SICON_BELT);
  } else if (now == FIRST_JUMP){
    part(KEY, ICON_KEY_SPACE);
    part(SIGN, SICON_UP);
  } else if (now == FIRST_NIGHT){
    part(SIGN, SICON_MOON);
    part(GAP, 4);
    part(THING, BLOCK_TORCH);
    part(THING, BLOCK_BED);
  } else if (now == FIRST_USE){
    part(KEY, ICON_KEY_E);
    part(THING, aimed);
  } else if (now == FIRST_ROOT || now == FIRST_BELL){
    part(SIGN, now == FIRST_ROOT ? SICON_KEY_Z : SICON_KEY_X);
    part(SIGN, now == FIRST_ROOT ? SICON_HEART_GREEN : SICON_HEART_VIOLET);
  } else if (now == FIRST_EAT){
    /* Food that is not in the hand has to come there first. */
    int at = -1;
    for (int i = PACK - 1; i >= 0; --i) if (sb.pack[i].count && sb.pack[i].item == food()) at = i;
    if (at >= BELT) part(KEY, ICON_KEY_TAB);
    else if (at >= 0 && at != sb.slot) part(SIGN, SICON_KEY_1 + at);
    part(KEY, ICON_MOUSE_RIGHT);
    part(THING, food());
    part(SIGN, SICON_CRYSTAL_FULL);
  } else if (now == FIRST_STRIKE){
    part(KEY, ICON_MOUSE_LEFT);
    part(SIGN, SICON_HARM);
  } else if (now == FIRST_DODGE){
    part(KEY, ICON_KEY_C);
    part(SIGN, SICON_DODGE);
  } else if (now == FIRST_MAP){
    part(SIGN, SICON_KEY_M);
    part(SIGN, SICON_CHART);
  } else if (now == FIRST_HEART){
    part(KEY, ICON_KEY_E);
    part(SIGN, SICON_HEART_GREEN + fx_max(heart_near(), 0));
  } else if (now == FIRST_FLY){
    part(KEY, ICON_KEY_F);
    part(SIGN, SICON_BOON_LIGHT);
  } else if (now == FIRST_HANDS){
    part(SIGN, SICON_KEY_G);
    part(SIGN, SICON_BUILD_LINE);
    part(SIGN, SICON_BUILD_WALL);
    part(SIGN, SICON_BUILD_HOLLOW);
  } else if (now == FIRST_BACK){
    part(SIGN, SICON_KEY_U);
    part(SIGN, SICON_BACK);
  } else if (now == FIRST_RUN){
    part(KEY, ICON_KEY_SHIFT);
    part(SIGN, SICON_BOON_QUICK);
  }
}

#define FIRST_Y 162                   /* the middle of the row */
static void draw_part(struct Frame* f, int i, int x, int fade){
  int what = part_what[i];
  int press = (now_time & 63) < 12;                                       /* the key goes down now and then */
  if (part_kind[i] == KEY) hud_icon(f, what, x, FIRST_Y - key_height(what) / 2 + press, fade);
  else if (part_kind[i] == SIGN) ui_sign(f, what, x, FIRST_Y - ui_sign_height(what) / 2, fade);
  else if (part_kind[i] == THING) ui_thing(f, what, 0, x, FIRST_Y - 8, fade);
}

void hint_draw(struct Frame* f){
  if (!now || pack_open() || map_open()) return;
  int fade = fx_clamp(8 - now_time / 3, 0, 8);
  if (fade == 8) return;
  int y = FIRST_Y;
  if (now == FIRST_WALK){
    ui_pane(f, 114, y - 18, 92, 36);
    int dip = now_time / 24 % 4;                                          /* one after the other */
    hud_icon(f, ICON_KEY_W, 137, y - 14 + (dip == 0), fade);
    hud_icon(f, ICON_KEY_A, 122, y + 1 + (dip == 1), fade);
    hud_icon(f, ICON_KEY_S, 137, y + 1 + (dip == 2), fade);
    hud_icon(f, ICON_KEY_D, 152, y + 1 + (dip == 3), fade);
    hud_icon(f, ICON_MOUSE, 178 + (fx_sin(now_time * 40 & ANGLE_MASK) * 4 >> 16), y - 10, fade);
    return;
  }
  lay_out();
  int wide = 4 * (parts - 1);
  for (int i = 0; i < parts; ++i) wide += part_width(i);
  int x = (VIEW_W - wide) / 2;
  ui_pane(f, x - 7, y - 13, wide + 14, 26);
  for (int i = 0; i < parts; ++i){
    draw_part(f, i, x, fade);
    x += part_width(i) + 4;
  }
}
