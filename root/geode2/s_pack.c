/* What the player carries (sand.h). */
#include "s_ui.h"
#include "s_make.h"
#include "s_pack.h"
#include "s_hint.h"
#include "s_lore.h"
#include "icons.h"

struct Stack* pack_hand(void){ return &sb.pack[sb.slot]; }

/* Remember that this has been in the pack once: only then it is shown what can be made of it. */
static void note_had(int item){ sb.had[item >> 5 & 15] |= 1u << (item & 31); }

int pack_add(int item, int count){
  int most = item_info(item)->stack;
  int left = count;
  note_had(item);
  /* First to its like. Then what is only good to make something of goes into the pack and
   * leaves the belt to what one wants in the hand. */
  int from = item_info(item)->kind == KIND_PART ? BELT : 0;
  for (int pass = 0; pass < 2 && left; ++pass){
    for (int k = 0; k < PACK && left; ++k){
      int i = (k + (pass ? from : 0)) % PACK;
      struct Stack* s = &sb.pack[i];
      if (pass == 0 ? !s->count || s->item != item : s->count) continue;
      int n = fx_min(left, most - (pass ? 0 : s->count));
      if (n <= 0) continue;
      s->item = (short)item;
      s->count = (short)((pass ? 0 : s->count) + n);
      left -= n;
    }
  }
  if (left < count) sand_hud_got(item, count - left);
  return left;
}

/* The same, and nothing is lost: what finds no room lies at the player's feet. */
void pack_give(int item, int count){
  int left = pack_add(item, count);
  if (left > 0) loot(pl.x, pl.y + FIX_ONE, pl.z, item, left);
}

/* Something there is only one of has to find room: when there is none a stack of what there is more
 * of makes way for it, and lies at the player's feet. */
void pack_must(int item){
  if (!pack_add(item, 1)) return;
  int out = PACK - 1;
  while (out > 0 && item_info(sb.pack[out].item)->stack == 1) out -= 1;
  struct Stack was = sb.pack[out];
  sb.pack[out].item = (short)item;
  sb.pack[out].count = 1;
  sand_hud_got(item, 1);
  loot(pl.x, pl.y + FIX_ONE, pl.z, was.item, was.count);
}

int pack_count(int item){
  int n = 0;
  for (int i = 0; i < PACK; ++i) if (sb.pack[i].item == item) n += sb.pack[i].count;
  return n;
}

int pack_take(int item, int count){
  if (sb.mode == SB_CREATIVE) return 1;
  if (pack_count(item) < count) return 0;
  /* What lies on the belt goes last. */
  for (int i = PACK - 1; i >= 0 && count; --i){
    struct Stack* s = &sb.pack[i];
    if (s->item != item) continue;
    int n = fx_min(count, s->count);
    s->count -= n;
    count -= n;
    if (!s->count) s->item = 0;
  }
  return 1;
}

void pack_pick(int type){
  int item = g_blocks[type].gives ? g_blocks[type].gives : type == BLOCK_BED_HEAD ? BLOCK_BED : type;
  if (item <= 0) return;
  for (int i = 0; i < BELT; ++i) if (sb.pack[i].count && sb.pack[i].item == item){
    sb.slot = i;
    return;
  }
  int to = sb.slot;
  for (int i = BELT - 1; i >= 0 && sb.pack[to].count; --i) if (!sb.pack[i].count) to = i;
  if (sb.mode == SB_CREATIVE){
    sb.pack[to].item = (short)item;
    sb.pack[to].count = 1;
    note_had(item);
    sb.slot = to;
    return;
  }
  for (int i = BELT; i < PACK; ++i) if (sb.pack[i].count && sb.pack[i].item == item){
    struct Stack was = sb.pack[to];
    sb.pack[to] = sb.pack[i];
    sb.pack[i] = was;
    sb.slot = to;
    return;
  }
}

int charm_worn(int charm){
  for (int i = WORN_CHARM; i < WORN; ++i) if (sb.worn[i].count && sb.worn[i].item == ITEM_CHARM + charm) return 1;
  return 0;
}

int pack_best(int kind){
  int best = 0;
  for (int i = 0; i < PACK; ++i){
    struct ItemInfo* it = item_info(sb.pack[i].item);
    if (sb.pack[i].count && it->kind == kind) best = fx_max(best, it->grade);
  }
  return best;
}

/* ---- the page ----
 *
 * On the left what one wears, the hearts one has won, the pack and the belt; on the right what
 * can be made, or the chest one stands at. A line below says what the pointer is on. */

#define BASE_Y 30
#define LEFT_X 5
#define LEFT_W 182
#define RIGHT_X 190
#define RIGHT_W 125
#define PANE_H 152
#define LINE_Y 185                   /* BASE_Y + PANE_H + 3 */
#define LINE_H 21
#define IN_X 11                      /* the first place of the left pane */
#define WORN_Y 36
#define HEARTS_Y 61
#define PACK_Y 87
#define BELT_Y 158
#define MAKE_X 196
#define TABS_Y 36
#define LIST_Y 57
#define LIST_COLUMNS 6
#define LIST_ROWS 5
#define LISTED 30                    /* LIST_COLUMNS * LIST_ROWS */
#define PARTS_Y 155
#define CHEST_Y 60
#define CHEST 24

/* What can be clicked. */
#define AT_PACK 0
#define AT_WORN 40
#define AT_CHEST 60
#define AT_LIST 100
#define AT_TAB 200
#define AT_STOW 220
#define AT_SORT 221
#define AT_LORE 223
#define AT_SORT_CHEST 222
#define AT_TOOLS 230
#define AT_LANTERN 231
#define AT_HEART 240

static int shown;
static struct Stack carried;         /* hangs on the pointer */
static struct Stack chest[CHEST];
static struct Where chest_at;        /* realm -1: none is open */
static int tab;                      /* TAB_*, as it was left */
static short list[200];              /* the recipes in it */
static int list_count;
static int list_top;                 /* the first row that is seen */
static int looked;                   /* the recipe whose parts are shown, or -1 */
static int new_item;                 /* what has just been made, for a flash of its place */
static int new_time;

/* Has one a weapon or a coat of this kind already that is as good? Then it is no use among what
 * can be made now, where a click too many would make a second one. */
static int outdone(int item){
  struct ItemInfo* it = item_info(item);
  if (it->kind == KIND_COAT) return fx_max(pack_best(KIND_COAT), sb.worn[WORN_COAT].count ? item_info(sb.worn[WORN_COAT].item)->grade : 0) >= it->grade;
  return it->kind >= KIND_SWORD && it->kind <= KIND_BOW && pack_best(it->kind) >= it->grade;
}

/* Which recipes stand in the list. What can be made as one stands there stays while the page
 * is open, though the parts may run out: nothing moves under the pointer. */
static void make_list(int keep){
  make_count();
  if (!keep) list_count = 0;
  int before = list_count;
  for (int i = 0; i < recipe_count && list_count < 200; ++i){
    struct Recipe* r = recipe_at(i);
    if (tab == TAB_NOW ? !make_near(r->at) || !make_times(r) || !make_known(r) || outdone(r->makes) : r->tab != tab || !make_known(r)) continue;
    int there = 0;
    for (int k = 0; k < before && !there; ++k) there = list[k] == i;
    if (!there) list[list_count++] = (short)i;
  }
  if (!keep){
    list_top = 0;
    looked = list_count ? list[0] : -1;
  }
}

static void chest_keep(void){
  unsigned words[CHEST];
  int any = 0;
  if (chest_at.realm < 0) return;
  for (int i = 0; i < CHEST; ++i){
    words[i] = chest[i].count ? (unsigned)chest[i].item | (unsigned)chest[i].count << 16 : 0;
    any |= chest[i].count;
  }
  keep_note(chest_at.X, chest_at.y, chest_at.Z, NOTE_CHEST, words, any ? CHEST : 0);
}

void pack_show(int with, int x, int y, int z){
  shown = 1;
  chest_at.realm = -1;
  carried.count = 0;
  new_time = 0;
  if (with == BLOCK_CHEST){
    unsigned words[KEEP_WORDS];
    where_is(&chest_at, x, y, z);
    int n = keep_noted(chest_at.X, y, chest_at.Z, NOTE_CHEST, words);
    for (int i = 0; i < CHEST; ++i){
      chest[i].item = (short)(i < n ? words[i] & 0xFFFF : 0);
      chest[i].count = (short)(i < n ? words[i] >> 16 : 0);
    }
  } else if (with) tab = TAB_NOW;
  ui_open(0);
  if (sb.mode == SB_CREATIVE && with != BLOCK_CHEST) all_show();
  else make_list(0);
  audio_effect(with == BLOCK_CHEST ? SFX_CHEST_OPEN : with == BLOCK_KILN ? SFX_KILN_USE : SFX_MENU_OPEN, with ? 180 : 110);
}

void pack_hide(void){
  if (shown && carried.count){
    /* What hangs on the pointer finds a place, or lies at one's feet. */
    int left = pack_add(carried.item, carried.count);
    if (left) loot(pl.x, pl.y + FIX_ONE, pl.z, carried.item, left);
  }
  carried.count = 0;
  if (shown && chest_at.realm >= 0) audio_effect(SFX_CHEST_CLOSE, 180);
  shown = 0;
  chest_at.realm = -1;
}

int pack_open(void){ return shown; }

void chest_spill(int x, int y, int z){
  unsigned words[KEEP_WORDS];
  int n = keep_noted(win_x + x, y, win_z + z, NOTE_CHEST, words);
  for (int i = 0; i < n; ++i) if (words[i] >> 16) loot((x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + FIX_HALF, (z << FIX_SHIFT) + FIX_HALF, (int)(words[i] & 0xFFFF), (int)(words[i] >> 16));
  if (n) keep_note(win_x + x, y, win_z + z, NOTE_CHEST, NULL, 0);
}

/* ---- moving things ---- */

/* The stack a target stands for, or NULL. */
static struct Stack* place(int id){
  if (id >= AT_PACK && id < AT_PACK + PACK) return &sb.pack[id];
  if (id >= AT_WORN && id < AT_WORN + WORN) return &sb.worn[id - AT_WORN];
  if (id >= AT_CHEST && id < AT_CHEST + CHEST && chest_at.realm >= 0) return &chest[id - AT_CHEST];
  return NULL;
}

/* May this lie there? Only a coat is worn as a coat. */
static int fits(int id, int item){
  if (id < AT_WORN || id >= AT_WORN + WORN) return 1;
  int kind = item_info(item)->kind;
  if (id == AT_WORN + WORN_COAT) return kind == KIND_COAT;
  /* The same charm twice does no more than once. */
  return kind == KIND_CHARM && !charm_worn(item - ITEM_CHARM);
}

/* Move up to n from one stack to another, as far as there is room: how many went. */
static int pour(struct Stack* from, struct Stack* to, int n){
  if (to->count && to->item != from->item) return 0;
  n = fx_min(fx_min(n, from->count), item_info(from->item)->stack - (to->count ? to->count : 0));
  if (n <= 0) return 0;
  to->count = (short)((to->count ? to->count : 0) + n);
  to->item = from->item;
  from->count -= n;
  if (!from->count) from->item = 0;
  return n;
}

/* Spread a stack over places [first, last): on like things first, then where nothing is. */
static void pour_over(struct Stack* from, struct Stack* places, int first, int last){
  for (int i = first; i < last && from->count; ++i) if (places[i].count && places[i].item == from->item) pour(from, &places[i], from->count);
  for (int i = first; i < last && from->count; ++i) if (!places[i].count) pour(from, &places[i], from->count);
}

/* Before the world is saved: what hangs on the pointer is in no place that is saved. It goes into the
 * pack, or into the chest that is open, or it lies at the player's feet. */
void pack_settle(void){
  if (!shown || !carried.count) return;
  pour_over(&carried, sb.pack, 0, PACK);
  if (chest_at.realm >= 0){
    pour_over(&carried, chest, 0, CHEST);
    chest_keep();
  }
  if (carried.count) loot(pl.x, pl.y + FIX_ONE, pl.z, carried.item, carried.count);
  carried.count = 0;
}

/* Shift and a click: over to the other side. */
static void send(int id){
  struct Stack* s = place(id);
  if (!s || !s->count) return;
  int kind = item_info(s->item)->kind;
  if (id >= AT_CHEST && id < AT_CHEST + CHEST){
    pour_over(s, sb.pack, BELT, PACK);
    pour_over(s, sb.pack, 0, BELT);
  } else if (id >= AT_WORN) pour_over(s, sb.pack, BELT, PACK);
  else if (chest_at.realm >= 0) pour_over(s, chest, 0, CHEST);
  else if (kind == KIND_COAT || kind == KIND_CHARM){
    int first = kind == KIND_COAT ? WORN_COAT : sb.worn[WORN_CHARM].count ? WORN_CHARM + 1 : WORN_CHARM;
    if (fits(AT_WORN + first, s->item)){
      struct Stack was = sb.worn[first];
      sb.worn[first] = *s;
      *s = was;
    }
  } else if (id < BELT) pour_over(s, sb.pack, BELT, PACK);
  else pour_over(s, sb.pack, 0, BELT);
  audio_effect(SFX_MENU_PICK, 90);
}

/* A click on a place: take, put, or change one for the other; with the right button half of
 * it, or one. */
static void click(int id, int right){
  struct Stack* s = place(id);
  if (!s) return;
  if (!carried.count){
    if (!s->count) return;
    pour(s, &carried, right ? (s->count + 1) / 2 : s->count);
  } else if (!fits(id, carried.item)){
    audio_effect(SFX_MENU_BACK, 80);
    return;
  } else if (!s->count || s->item == carried.item) pour(&carried, s, right ? 1 : carried.count);
  else {
    struct Stack was = *s;
    *s = carried;
    carried = was;
  }
  audio_effect(SFX_MENU_PICK, 90);
}

/* Like things together, by number: one pile after the other. */
static void sort(struct Stack* places, int first, int last){
  for (int i = first; i < last; ++i) for (int k = i + 1; k < last; ++k) if (places[i].count && places[k].count && places[i].item == places[k].item) pour(&places[k], &places[i], places[k].count);
  for (int i = first; i < last; ++i){
    int best = i;
    for (int k = i + 1; k < last; ++k) if (places[k].count && (!places[best].count || places[k].item < places[best].item)) best = k;
    struct Stack was = places[i];
    places[i] = places[best];
    places[best] = was;
  }
}

/* Into the chest goes what it has already; the belt stays as it is. */
static void stow(void){
  for (int i = BELT; i < PACK; ++i){
    struct Stack* s = &sb.pack[i];
    int like = 0;
    for (int k = 0; k < CHEST; ++k) like |= chest[k].count && chest[k].item == s->item;
    if (s->count && like) pour_over(s, chest, 0, CHEST);
  }
}

/* ---- a tick ---- */

/* Where one can click just now. */
static void set_targets(void){
  ui_clear();
  for (int i = 0; i < WORN; ++i) ui_target(IN_X + i * UI_PITCH, WORN_Y, UI_PITCH, UI_PITCH, AT_WORN + i);
  if (sb.tools) ui_target(IN_X + 4 * UI_PITCH, WORN_Y, UI_PITCH, UI_PITCH, AT_TOOLS);
  if (sb.lantern) ui_target(IN_X + 5 * UI_PITCH, WORN_Y, UI_PITCH, UI_PITCH, AT_LANTERN);
  ui_target(IN_X + 8 * UI_PITCH, WORN_Y, UI_PITCH, UI_PITCH, AT_SORT);
  ui_target(IN_X + 7 * UI_PITCH, WORN_Y, UI_PITCH, UI_PITCH, AT_LORE);
  for (int i = 0; i < 8; ++i) ui_target(IN_X + 10 + i * UI_PITCH, HEARTS_Y, UI_PITCH, UI_PITCH, AT_HEART + i);
  for (int i = BELT; i < PACK; ++i) ui_target(IN_X + i % BELT * UI_PITCH, PACK_Y + (i / BELT - 1) * UI_PITCH, UI_PITCH, UI_PITCH, AT_PACK + i);
  for (int i = 0; i < BELT; ++i) ui_target(IN_X + i * UI_PITCH, BELT_Y, UI_PITCH, UI_PITCH, AT_PACK + i);
  if (chest_at.realm >= 0){
    ui_target(MAKE_X + 4 * UI_PITCH, WORN_Y, UI_PITCH, UI_PITCH, AT_STOW);
    ui_target(MAKE_X + 5 * UI_PITCH, WORN_Y, UI_PITCH, UI_PITCH, AT_SORT_CHEST);
    for (int i = 0; i < CHEST; ++i) ui_target(MAKE_X + i % 6 * UI_PITCH, CHEST_Y + i / 6 * UI_PITCH, UI_PITCH, UI_PITCH, AT_CHEST + i);
    return;
  }
  for (int i = 0; i < TABS; ++i) ui_target(MAKE_X + i * 16, TABS_Y - 2, 16, 20, AT_TAB + i);
  for (int i = 0; i < LISTED && list_top * LIST_COLUMNS + i < list_count; ++i)
    ui_target(MAKE_X + i % LIST_COLUMNS * UI_PITCH, LIST_Y + i / LIST_COLUMNS * UI_PITCH, UI_PITCH, UI_PITCH, AT_LIST + i);
}

#define HOLD_WAIT 26                 /* ticks until a held button makes more */
#define HOLD_FAST 100
static void make(int which){
  struct Recipe* r = recipe_at(list[list_top * LIST_COLUMNS + which]);
  int once = r->makes >= ITEM_TOOLS && r->makes <= ITEM_LANTERN + 1;
  int go = ui.held == 1 || (ui.held > HOLD_WAIT && !once && ui.held % (ui.held > HOLD_FAST ? 3 : 7) == 0);
  if (!go) return;
  int n = ui.shift && !once ? fx_max(item_info(r->makes)->stack / r->count, 1) : 1;
  int made = 0;
  while (made < n && make_it(r)) made += 1;
  if (!made){
    if (ui.held == 1) audio_effect(SFX_MENU_BACK, 80);
    return;
  }
  new_item = r->makes;
  new_time = 24;
  if (once) audio_moment(MOMENT_FOUND, 0);
  else audio_effect(r->at == BLOCK_ANVIL || r->at == BLOCK_KILN ? SFX_CRAFT_FORGE : SFX_CRAFT, 185);
  make_list(1);
}

/* What has been moved by hand, out of a chest too, has been in the pack as well. */
static void note_all(void){
  for (int i = 0; i < PACK; ++i) if (sb.pack[i].count) note_had(sb.pack[i].item);
  for (int i = 0; i < WORN; ++i) if (sb.worn[i].count) note_had(sb.worn[i].item);
}

void pack_tick(struct Input* in){
  int cx;
  int cy;
  int cz;
  if (pl.lost || (chest_at.realm >= 0 && (!where_at(&chest_at, &cx, &cy, &cz) || world_get(cx, cy, cz) != BLOCK_CHEST))){
    pack_hide();
    return;
  }
  if (sb.mode == SB_CREATIVE && chest_at.realm < 0){
    if (all_tick(in)) pack_hide();
    return;
  }
  if (new_time > 0) new_time -= 1;
  set_targets();
  ui_look(in, 0);
  if (in->pressed & (IN_PALETTE | IN_MENU | IN_MAP)){
    audio_effect(SFX_MENU_BACK, 90);
    pack_hide();
    return;
  }
  int id = ui.over;
  struct Stack* s = place(id);
  if (id >= AT_LIST && id < AT_LIST + LISTED){
    looked = list[list_top * LIST_COLUMNS + id - AT_LIST];
    if (ui.held) make(id - AT_LIST);
  }
  if (ui.scroll && chest_at.realm < 0){
    int last = fx_max((list_count + LIST_COLUMNS - 1) / LIST_COLUMNS - LIST_ROWS, 0);
    list_top = fx_clamp(list_top + ui.scroll, 0, last);
  }
  /* A figure sends what is under the pointer to that place of the belt. */
  if (in->slot && s && fits(id, sb.pack[in->slot - 1].count ? sb.pack[in->slot - 1].item : s->item)){
    struct Stack was = sb.pack[in->slot - 1];
    sb.pack[in->slot - 1] = *s;
    *s = was;
    audio_effect(SFX_MENU_PICK, 90);
  } else if (in->slot) sb.slot = in->slot - 1;
  if (ui.left && ui.shift) send(id);
  else if (ui.left || ui.right) click(id, ui.right);
  if (ui.left){
    if (id >= AT_TAB && id < AT_TAB + TABS){
      tab = id - AT_TAB;
      make_list(0);
      audio_effect(SFX_MENU_PICK, 90);
    }
    if (id == AT_STOW) stow();
    if (id == AT_SORT) sort(sb.pack, BELT, PACK);
    if (id == AT_SORT_CHEST) sort(chest, 0, CHEST);
    if (id >= AT_STOW && id <= AT_SORT_CHEST) audio_effect(SFX_MENU_PICK, 110);
  }
  if (ui.left || ui.right || in->slot){
    chest_keep();
    note_all();
  }
  if (ui.left && id == AT_LORE){
    pack_hide();
    lore_toggle();
  }
}

/* ---- a picture ---- */

/* What can be made: pictures of the kinds, the list, the parts of the one that is looked at. */
static void draw_make(struct Frame* f){
  make_count();
  static short signs[TABS] = {ITEM_HAMMER + 1, ITEM_SWORD + 3, ITEM_COAT_COPPER, ITEM_BREAD, BLOCK_CHEST, BLOCK_REDBRICK, BLOCK_WHEEL};
  for (int i = 0; i < TABS; ++i){
    ui_thing(f, signs[i], 0, MAKE_X + i * 16, TABS_Y, i == tab ? 0 : ui.over == AT_TAB + i ? 2 : 5);
    if (i == tab) hud_box(f, MAKE_X + i * 16 + 2, TABS_Y + 17, 12, 1, UI_GOLD, 0);
  }
  int rows = fx_min(fx_max((list_count + LIST_COLUMNS - 1) / LIST_COLUMNS - list_top, 0), LIST_ROWS);
  if (rows) ui_cells(f, MAKE_X, LIST_Y, LIST_COLUMNS, rows);
  for (int i = 0; i < LISTED && list_top * LIST_COLUMNS + i < list_count; ++i){
    struct Recipe* r = recipe_at(list[list_top * LIST_COLUMNS + i]);
    int can = make_near(r->at) && make_times(r) > 0;
    ui_thing(f, r->makes, can ? r->count : 0, MAKE_X + 1 + i % LIST_COLUMNS * UI_PITCH, LIST_Y + 1 + i / LIST_COLUMNS * UI_PITCH, can ? 0 : 4);
  }
  /* The first thing of all to be made is pointed at. */
  if (tab == TAB_NOW && list_count && hint_make()){
    if (g_ticks & 32) ui_frame(f, MAKE_X, LIST_Y, 18, 18, UI_GOLD);
    hud_icon(f, ICON_MOUSE_LEFT, MAKE_X + 98, PARTS_Y + ((g_ticks & 63) < 12), 0);
  }
  int all = (list_count + LIST_COLUMNS - 1) / LIST_COLUMNS;
  if (all > LIST_ROWS){
    int high = LIST_ROWS * UI_PITCH - 1;
    int part = fx_max(high * LIST_ROWS / all, 8);
    hud_box(f, RIGHT_X + RIGHT_W - 5, LIST_Y, 2, high, 0x433, 0);
    hud_box(f, RIGHT_X + RIGHT_W - 5, LIST_Y + (high - part) * list_top / (all - LIST_ROWS), 2, part, 0x998, 0);
  }
  if (looked < 0) return;
  struct Recipe* r = recipe_at(looked);
  int n = r->at != HANDS;
  for (int i = 0; i < PARTS * 2 && r->part[i]; i += 2) n += 1;
  int step = n > 5 ? UI_PITCH : 23;
  int x = MAKE_X;
  if (r->at != HANDS){
    int near = make_near(r->at);
    ui_thing(f, r->at, 0, x + 1, PARTS_Y, near ? 0 : 3);
    /* The place it has to be made at has a line under it: that is not used up. */
    hud_box(f, x + 1, PARTS_Y + 18, 16, 1, near ? 0x8D8 : UI_RED, 0);
    x += step;
  }
  for (int i = 0; i < PARTS * 2 && r->part[i]; i += 2, x += step){
    int have = make_have(r->part[i]);
    int need = r->part[i + 1];
    int red = have < need;
    ui_thing(f, make_shown(r->part[i]), 0, x + 1, PARTS_Y, red ? 3 : 0);
    /* So many of so many; what is there in plenty is no figure to read. */
    int shown_have = fx_min(have, 99);
    int wide = ui_number_width(shown_have) + 2 + ui_number_width(need);
    if (step == 23 && red){
      int at = ui_number(f, shown_have, x + 9 - wide / 2, PARTS_Y + 16, 1);
      ui_sign(f, SICON_NUM_OF, at, PARTS_Y + 16, 0);
      ui_number(f, need, at + 4, PARTS_Y + 16, 0);
    } else ui_number(f, need, x + 9 - ui_number_width(need) / 2, PARTS_Y + 16, red);
  }
}

/* What the pointer is on: its name at the left, what it does at the right, in pictures where
 * a picture says it. */
void item_line(struct Frame* f, int item, int x, int y, int right){
  struct ItemInfo* it = item_info(item);
  hud_text(f, x, y, item_name(item), 0);
  if (it->kind >= KIND_SWORD && it->kind <= KIND_BOW){
    right -= ui_number_width(it->value);
    ui_number(f, it->value, right, y + 3, 0);
    right -= ui_sign_width(SICON_HARM) + 2;
    ui_sign(f, SICON_HARM, right, y + 1, 0);
  } else if (it->kind == KIND_COAT){
    right -= ui_number_width(it->value);
    ui_number(f, it->value, right, y + 3, 0);
    right -= ui_sign_width(SICON_SHIELD) + 2;
    ui_sign(f, SICON_SHIELD, right, y + 2, 0);
  } else if (item == ITEM_DEW){
    /* One more crystal, for good. */
    ui_sign(f, SICON_CRYSTAL_FULL, right - 9, y + 1, 0);
    ui_sign(f, SICON_PLUS, right - 23, y + 1, 0);
  } else if (it->kind == KIND_FOOD){
    for (int i = 0; i <= BOON_WARM; ++i){
      if (!(food_boons(item) >> i & 1)) continue;
      right -= 18;
      ui_sign(f, SICON_BOON_MOSS + i, right, y - 1, 0);
    }
    /* As many drops of health as it brings back. */
    for (int i = fx_min(it->value, 12); i > 0; i -= 2){
      right -= 8;
      ui_sign(f, i > 1 ? SICON_CRYSTAL_FULL : SICON_CRYSTAL_HALF, right, y + 1, 0);
    }
  } else if (it->kind == KIND_TOOL && it->grade){
    /* What they cut that those before did not. */
    static short cuts[15] = {BLOCK_STONE, ITEM_COAL, BLOCK_CLAY, BLOCK_COPPER_ORE, BLOCK_DEEPSTONE, BLOCK_BRASS, BLOCK_IRON_ORE, BLOCK_LUMEN_ORE, BLOCK_BELLSTONE,
      BLOCK_NIGHTGLASS, BLOCK_HOLLOWROCK, BLOCK_STAR_ORE, BLOCK_GATESTONE, BLOCK_SOCKET, BLOCK_VOIDSTONE};
    for (int i = 2; i >= 0; --i){
      right -= 18;
      ui_thing(f, cuts[(it->grade - 1) * 3 + i], 0, right, y - 1, 0);
    }
  } else if (it->kind == KIND_CHARM){
    char* does = charm_does(item - ITEM_CHARM);
    hud_text(f, right - hud_width(does), y, does, 3);
  }
}

/* The things in a row of places, with a flash on what has just been made. */
static void draw_places(struct Frame* f, struct Stack* places, int count, int columns, int x, int y){
  for (int i = 0; i < count; ++i){
    if (!places[i].count) continue;
    int px = x + i % columns * UI_PITCH;
    int py = y + i / columns * UI_PITCH;
    if (new_time && places[i].item == new_item) hud_box(f, px + 1, py + 1, 16, 16, 0x7DF, fx_clamp(8 - new_time / 5, 3, 8));
    ui_thing(f, places[i].item, places[i].count, px + 1, py + 1, 0);
  }
}

void pack_draw(struct Frame* f){
  if (sb.mode == SB_CREATIVE && chest_at.realm < 0){
    all_draw(f);
    return;
  }
  ui_pane(f, LEFT_X, BASE_Y, LEFT_W, PANE_H);
  ui_pane(f, RIGHT_X, BASE_Y, RIGHT_W, PANE_H);
  ui_pane(f, LEFT_X, LINE_Y, RIGHT_X + RIGHT_W - LEFT_X, LINE_H);
  ui_cells(f, IN_X, WORN_Y, WORN, 1);
  for (int i = 0; i < WORN; ++i) if (!sb.worn[i].count) ui_thing(f, i ? ITEM_CHARM + CHARM_STONE : ITEM_COAT_IRON, 0, IN_X + 1 + i * UI_PITCH, WORN_Y + 1, 7);
  draw_places(f, sb.worn, WORN, WORN, IN_X, WORN_Y);
  if (sb.tools) ui_thing(f, ITEM_TOOLS + sb.tools - 1, 0, IN_X + 1 + 4 * UI_PITCH, WORN_Y + 1, 0);
  if (sb.lantern) ui_thing(f, ITEM_LANTERN + sb.lantern - 1, 0, IN_X + 1 + 5 * UI_PITCH, WORN_Y + 1, 0);
  ui_sign(f, SICON_SORT, IN_X + 4 + 8 * UI_PITCH, WORN_Y + 4, ui.over == AT_SORT ? 0 : 4);
  ui_sign(f, SICON_BOOK, IN_X + 2 + 7 * UI_PITCH, WORN_Y + 3, ui.over == AT_LORE ? 0 : 3);
  for (int i = 0; i < 8; ++i) ui_sign(f, SICON_HEART_GREEN + i, IN_X + 11 + i * UI_PITCH, HEARTS_Y + 1, power(i) ? 0 : 7);
  ui_cells(f, IN_X, PACK_Y, BELT, 3);
  ui_cells(f, IN_X, BELT_Y, BELT, 1);
  draw_places(f, sb.pack + BELT, PACK - BELT, BELT, IN_X, PACK_Y);
  draw_places(f, sb.pack, BELT, BELT, IN_X, BELT_Y);
  ui_frame(f, IN_X + sb.slot * UI_PITCH, BELT_Y, 18, 18, UI_GOLD);
  if (chest_at.realm >= 0){
    ui_thing(f, BLOCK_CHEST, 0, MAKE_X + 1, WORN_Y + 1, 0);
    ui_sign(f, SICON_STOW, MAKE_X + 3 + 4 * UI_PITCH, WORN_Y + 3, ui.over == AT_STOW ? 0 : 4);
    ui_sign(f, SICON_SORT, MAKE_X + 4 + 5 * UI_PITCH, WORN_Y + 4, ui.over == AT_SORT_CHEST ? 0 : 4);
    ui_cells(f, MAKE_X, CHEST_Y, 6, 4);
    draw_places(f, chest, CHEST, 6, MAKE_X, CHEST_Y);
  } else draw_make(f);
  /* What the pointer is on. */
  int id = ui.over;
  struct Stack* s = place(id);
  int item = carried.count ? carried.item : s ? s->count ? s->item : 0 : 0;
  int list_at = id - AT_LIST;
  if (s) ui_frame(f, s >= chest && s < chest + CHEST ? MAKE_X + (id - AT_CHEST) % 6 * UI_PITCH : IN_X + (id >= AT_WORN ? id - AT_WORN : id % BELT) * UI_PITCH,
    s >= chest && s < chest + CHEST ? CHEST_Y + (id - AT_CHEST) / 6 * UI_PITCH : id >= AT_WORN ? WORN_Y : id < BELT ? BELT_Y : PACK_Y + (id / BELT - 1) * UI_PITCH, 18, 18, UI_PALE);
  else if (list_at >= 0 && list_at < LISTED){
    ui_frame(f, MAKE_X + list_at % LIST_COLUMNS * UI_PITCH, LIST_Y + list_at / LIST_COLUMNS * UI_PITCH, 18, 18, UI_PALE);
    if (!item) item = recipe_at(list[list_top * LIST_COLUMNS + list_at])->makes;
  }
  if (id == AT_TOOLS) item = ITEM_TOOLS + sb.tools - 1;
  if (id == AT_LANTERN) item = ITEM_LANTERN + sb.lantern - 1;
  if (item) item_line(f, item, IN_X, LINE_Y + 4, RIGHT_X + RIGHT_W - 6);
  else if (id >= AT_HEART && id < AT_HEART + 8) heart_line(f, id - AT_HEART, IN_X, LINE_Y + 4, RIGHT_X + RIGHT_W - 6);
  ui_pointer(f, &carried);
}

/* ---- for tests ---- */

/* So many of an item the player has, wherever it is. */
int pack_goods(int item){
  int n = shown && carried.item == item ? carried.count : 0;
  for (int i = 0; i < WORN; ++i) if (sb.worn[i].count && sb.worn[i].item == item) n += sb.worn[i].count;
  if (sb.grave.realm >= 0) for (int i = 0; i < PACK; ++i) if (sb.lost[i].count && sb.lost[i].item == item) n += sb.lost[i].count;
  return n + pack_count(item);
}
