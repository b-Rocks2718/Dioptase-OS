/* Everything there is, for creative play (s_pack.h): a wall of things in kinds that one looks
 * through by the wheel, by clicking on a kind, or by typing a part of a name. A click puts a
 * thing on the chosen place of the belt; it is never used up. */
#include "s_ui.h"
#include "s_make.h"
#include "s_pack.h"
#include "s_lore.h"

/* The kinds, one after the other, each begun by minus the thing that stands for it. */
static short shelf[] = {
  -BLOCK_GRASS,
  BLOCK_GRASS, BLOCK_MEADOW, BLOCK_WINDGRASS, BLOCK_AMBERGRASS, BLOCK_PETALGRASS, BLOCK_SNOWY_GRASS, BLOCK_MOSS, BLOCK_GLOWMOSS, BLOCK_HUMUS, BLOCK_NEEDLES,
  BLOCK_DIRT, BLOCK_LOAM, BLOCK_MUD, BLOCK_CLAY, BLOCK_PATH, BLOCK_GRAVEL, BLOCK_SAND, BLOCK_DUNE, BLOCK_SEABED, BLOCK_SALT, BLOCK_ASH, BLOCK_SNOW, BLOCK_ICE,
  BLOCK_BLUE_ICE, BLOCK_CLOUD, BLOCK_HOLLOWMOSS, BLOCK_ROSEMOSS, BLOCK_STARDUST,
  -BLOCK_STONE,
  BLOCK_STONE, BLOCK_CLIFF, BLOCK_DEEPSTONE, BLOCK_SLATE, BLOCK_CHALK, BLOCK_SANDSTONE, BLOCK_REDROCK, BLOCK_OCHRE, BLOCK_DRIPSTONE, BLOCK_MUDSTONE, BLOCK_MOSSROCK,
  BLOCK_BASALT, BLOCK_SLAG, BLOCK_EMBERCRUST, BLOCK_TIDESTONE, BLOCK_BARNACLE, BLOCK_CLOUDSTONE, BLOCK_VIOLETROCK, BLOCK_NIGHTGLASS, BLOCK_BONE, BLOCK_CORAL_RED,
  BLOCK_CORAL_GOLD, BLOCK_CORAL_BLUE, BLOCK_CORAL_VIOLET, BLOCK_HOLLOWROCK, BLOCK_BELLSTONE, BLOCK_VOIDSTONE, BLOCK_COAL_ORE, BLOCK_COPPER_ORE, BLOCK_IRON_ORE,
  BLOCK_LUMEN_ORE, BLOCK_STAR_ORE,
  -BLOCK_LOG,
  BLOCK_LOG, BLOCK_PINE_LOG, BLOCK_PALEWOOD, BLOCK_AMBER_LOG, BLOCK_BOG_LOG, BLOCK_STEM, BLOCK_DEADWOOD, BLOCK_OLDROOT, BLOCK_CHARWOOD, BLOCK_GLOW_LOG,
  BLOCK_SPIKEPILLAR, BLOCK_LEAVES, BLOCK_RED_LEAVES, BLOCK_AMBER_LEAVES, BLOCK_PINE, BLOCK_WILLOW, BLOCK_BLOSSOM, BLOCK_GLOW_LEAVES, BLOCK_ROSE_LEAVES,
  BLOCK_HEDGE, BLOCK_CAP_RED, BLOCK_CAP_BLUE, BLOCK_CAP_PALE, BLOCK_GLOWCAP, BLOCK_FERN, BLOCK_KELP, BLOCK_WEB, BLOCK_VINE, BLOCK_GLOWVINE, BLOCK_FLOWERS,
  BLOCK_TUFT, BLOCK_BUSH, BLOCK_BUSH_BARE, BLOCK_REEDS, BLOCK_LILYPAD, BLOCK_TOADSTOOL, BLOCK_CROP_YOUNG, BLOCK_CROP_RIPE, BLOCK_SAPLING_BROAD,
  BLOCK_SAPLING_PINE, BLOCK_SAPLING_PALE, BLOCK_SAPLING_AMBER, BLOCK_SAPLING_CAP,
  -BLOCK_REDBRICK,
  BLOCK_PLANKS, BLOCK_PLANKS_PINE, BLOCK_PLANKS_PALE, BLOCK_PLANKS_AMBER, BLOCK_PLANKS_BOG, BLOCK_PLANKS_CAP, BLOCK_PLANKS_GLOW, BLOCK_BEAM, BLOCK_LATTICE,
  BLOCK_THATCH, BLOCK_MAT, BLOCK_REED, BLOCK_STONEBRICK, BLOCK_MOSSBRICK, BLOCK_DEEP_BRICK, BLOCK_SANDBRICK, BLOCK_REDROCK_BRICK, BLOCK_REDBRICK, BLOCK_SOOTBRICK,
  BLOCK_HOLLOWBRICK, BLOCK_MARBLE, BLOCK_CHECKER, BLOCK_PLASTER, BLOCK_CONCRETE, BLOCK_IVORY, BLOCK_FELT, BLOCK_ROOF_RED, BLOCK_ROOF_BLUE, BLOCK_COPPER_BLOCK,
  BLOCK_VERDIGRIS, BLOCK_IRON, BLOCK_RUST, BLOCK_BRASS, BLOCK_STAR_BLOCK, BLOCK_GRATING, BLOCK_PIPES, BLOCK_GEARWALL, BLOCK_SOOT, BLOCK_CRATE, BLOCK_SHELF,
  -BLOCK_OLD_CARVED,
  BLOCK_OLD_BRICK, BLOCK_OLD_SLAB, BLOCK_OLD_PILLAR, BLOCK_OLD_TILE, BLOCK_OLD_CARVED, BLOCK_OLD_ROOF, BLOCK_OLD_PLASTER, BLOCK_OLD_WINDOW, BLOCK_URN, BLOCK_NEST,
  BLOCK_DEWSTONE, BLOCK_GATESTONE, BLOCK_SOCKET, BLOCK_SOCKET_LIT, BLOCK_VEIL, BLOCK_HEARTSTONE,
  -BLOCK_CLOTH_RED,
  BLOCK_CLOTH_WHITE, BLOCK_CLOTH_RED, BLOCK_CLOTH_ORANGE, BLOCK_CLOTH_YELLOW, BLOCK_CLOTH_GREEN, BLOCK_CLOTH_BLUE, BLOCK_CLOTH_VIOLET, BLOCK_CLOTH_BLACK,
  BLOCK_SAILCLOTH, BLOCK_GLASS, BLOCK_GLASS_RED, BLOCK_GLASS_YELLOW, BLOCK_GLASS_GREEN, BLOCK_GLASS_BLUE, BLOCK_GLASS_VIOLET, BLOCK_CRYSTAL_GREEN,
  BLOCK_CRYSTAL_BLUE, BLOCK_CRYSTAL_WHITE, BLOCK_CRYSTAL_YELLOW, BLOCK_CRYSTAL_VIOLET, BLOCK_CRYSTAL_RED, BLOCK_CRYSTAL_OPAL, BLOCK_CRYSTAL_BLACK,
  -BLOCK_TORCH,
  BLOCK_TORCH, BLOCK_LANTERN, BLOCK_LAMP_POST, BLOCK_LAMP_WHITE, BLOCK_LAMP_YELLOW, BLOCK_LAMP_RED, BLOCK_LAMP_GREEN, BLOCK_LAMP_BLUE, BLOCK_LAMP_VIOLET,
  BLOCK_LAMP_OPAL, BLOCK_LAMP_BLACK, BLOCK_STAR, BLOCK_BENCH, BLOCK_KILN, BLOCK_ANVIL, BLOCK_CHEST, BLOCK_BED, BLOCK_DOOR, BLOCK_ROPEWORK,
  -BLOCK_WHEEL,
  BLOCK_WATER, BLOCK_LAVA, BLOCK_SPRING, BLOCK_SEED, BLOCK_WIRE, BLOCK_SWITCH, BLOCK_PLATE, BLOCK_EYE, BLOCK_INVERTER, BLOCK_LAMP, BLOCK_GATE, BLOCK_MOVER,
  BLOCK_DRILL, BLOCK_FAN, BLOCK_SPARK, BLOCK_WHEEL, BLOCK_EMBER, BLOCK_BLAST, BLOCK_HELM, BLOCK_FLOAT, BLOCK_BALLAST, BLOCK_BELL0, BLOCK_BELL1, BLOCK_BELL2,
  BLOCK_BELL3, BLOCK_BELL4, BLOCK_BELL5, BLOCK_BELL6, BLOCK_BELL7, BLOCK_BRITTLE0, BLOCK_BRITTLE1, BLOCK_BRITTLE2, BLOCK_BRITTLE3,
  ITEM_RAFT, ITEM_SHIP, ITEM_KIT_DOOR, ITEM_KIT_LIFT,
  /* What is no block, by its number. */
  -293, 290, 291, 292, 293, 294, 295, 296, 297, 298, 299, 300, 301, 302, 303, 304, 305, 306, 307, 308, 309, 310, 311, 312, 313, 314, 315, 316, 317, 268, 339,
  -320, 318, 319, 320, 321, 322, 323, 324, 325, 326, 327, 328, 329, 330, 331, 332, 333, 334, 335, 336, 337, 338, 340, 341, 342,
  -282, 278, 279, 280, 281, 282, 283, 284, 285, 286, 287, 288, 289, 256, 257, 258, 259, 260, 261, 262, 263, 264, 265, 266, 267, 269, 270, 271, 272, 273, 274, 275,
  276, 277};
static int shelf_count = sizeof(shelf) / sizeof(short);

#define COLUMNS 15
#define ROWS 7
#define SEEN 105                     /* COLUMNS * ROWS */
#define PANE_X 12
#define PANE_Y 6
#define PANE_W 296
#define PANE_H 166
#define GRID_X 18
#define GRID_Y 33
#define TAB_Y 11
#define TAB_STEP 19
#define NAME_Y 175
#define BELT_X 68                    /* in the middle: (VIEW_W - 9 * UI_PITCH + 1) / 2 - 7, and 6 in */
#define BELT_Y 206
#define AT_THING 0
#define AT_KIND 200
#define AT_BELT 300
#define AT_WILL 320
#define AT_LORE 321
#define SIGNS_X 268                  /* at the end of the row of kinds: the way to the other pages */
#define WORD_MOST 14
#define WORD_SIZE 15                 /* with its end */

static short wall[480];              /* what is shown, one after the other; 0: a gap */
static int wall_count;
static short kind_row[16];           /* where each kind begins */
static short kind_sign[16];
static int kinds;
static int top;                      /* the first row that is seen */
static char word[WORD_SIZE];     /* what has been typed */
static int typed;

int all_has(int item){
  for (int i = 0; i < shelf_count; ++i) if (shelf[i] == item) return 1;
  return 0;
}

/* Does the name hold what has been typed, blanks aside? */
static int named(int item){
  char* name = item_name(item);
  for (; *name; ++name){
    int i = 0;
    char* p = name;
    while (i < typed && *p){
      if (*p == word[i]) i += 1;
      else if (*p != ' ') break;
      p += 1;
    }
    if (i == typed) return 1;
  }
  return 0;
}

/* Fill the wall: each kind begins a row; with a word all that it fits stand together. */
static void fill(void){
  wall_count = 0;
  kinds = 0;
  for (int i = 0; i < shelf_count; ++i){
    if (shelf[i] < 0){
      if (typed) continue;
      while (wall_count % COLUMNS) wall[wall_count++] = 0;
      kind_row[kinds] = (short)(wall_count / COLUMNS);
      kind_sign[kinds++] = (short)-shelf[i];
    } else if (!typed || named(shelf[i])) wall[wall_count++] = shelf[i];
  }
}

/* One may go on until the last kind stands at the top. */
static int last_top(void){ return fx_max(kinds ? kind_row[kinds - 1] : (wall_count + COLUMNS - 1) / COLUMNS - ROWS, 0); }

static int at_will;                  /* the page of s_will.c is open instead */

void all_show(void){
  at_will = 0;
  typed = 0;
  word[0] = 0;
  fill();
  top = fx_min(top, last_top());
}

/* Put a thing on the belt. */
static void take(int item, int slot){
  sb.pack[slot].item = (short)item;
  sb.pack[slot].count = 1;
  sb.had[item >> 5 & 15] |= 1u << (item & 31);
  audio_effect(SFX_MENU_PICK, 110);
}

int all_tick(struct Input* in){
  if (at_will){
    int done = will_tick(in);
    if (done) at_will = 0;
    return done == 1;
  }
  ui_clear();
  for (int i = 0; i < kinds; ++i) ui_target(GRID_X + i * TAB_STEP, TAB_Y - 2, TAB_STEP, 20, AT_KIND + i);
  for (int i = 0; i < SEEN && top * COLUMNS + i < wall_count; ++i)
    if (wall[top * COLUMNS + i]) ui_target(GRID_X + i % COLUMNS * UI_PITCH, GRID_Y + i / COLUMNS * UI_PITCH, UI_PITCH, UI_PITCH, AT_THING + i);
  for (int i = 0; i < BELT; ++i) ui_target(BELT_X + 6 + i * UI_PITCH, BELT_Y, UI_PITCH, UI_PITCH, AT_BELT + i);
  if (!typed){
    ui_target(SIGNS_X - 4, TAB_Y - 2, 20, 20, AT_WILL);
    ui_target(SIGNS_X + 16, TAB_Y - 2, 20, 20, AT_LORE);
  }
  ui_look(in, 1);
  int key = ui.key;
  if (key == KEY_TAB || (key == UI_KEY_BACK && !typed)){
    audio_effect(SFX_MENU_BACK, 90);
    return 1;
  }
  if (key == UI_KEY_BACK) word[--typed] = 0;
  else if (((key >= 'a' && key <= 'z') || (key >= 'A' && key <= 'Z')) && typed < WORD_MOST){
    word[typed++] = (char)(key & ~32);
    word[typed] = 0;
  } else key = 0;
  if (key){
    fill();
    top = 0;
  }
  top = fx_clamp(top + ui.scroll, 0, last_top());
  int id = ui.over;
  int item = id >= AT_THING && id < AT_THING + SEEN && top * COLUMNS + id < wall_count ? wall[top * COLUMNS + id] : 0;
  if (in->slot){
    if (item) take(item, in->slot - 1);
    sb.slot = in->slot - 1;
  }
  if (item && ui.left && !ui.shift) take(item, sb.slot);
  else if (item && (ui.left || ui.right)){
    int slot = sb.slot;
    for (int i = BELT - 1; i >= 0; --i) if (!sb.pack[i].count) slot = i;
    take(item, slot);
    sb.slot = slot;
  }
  if (ui.left && id >= AT_KIND && id < AT_KIND + kinds){
    top = fx_min(kind_row[id - AT_KIND], last_top());
    audio_effect(SFX_MENU_PICK, 90);
  }
  if (ui.left && id == AT_WILL){
    at_will = 1;
    will_show();
  }
  if (ui.left && id == AT_LORE){
    lore_toggle();
    return 1;
  }
  if (id >= AT_BELT && id < AT_BELT + BELT){
    if (ui.left) sb.slot = id - AT_BELT;
    if (ui.right) sb.pack[id - AT_BELT].count = 0;
  }
  return 0;
}

void all_draw(struct Frame* f){
  if (at_will){
    will_draw(f);
    return;
  }
  ui_pane(f, PANE_X, PANE_Y, PANE_W, PANE_H);
  ui_pane(f, PANE_X, NAME_Y, PANE_W, 21);
  ui_pane(f, BELT_X, BELT_Y - 6, 9 * UI_PITCH + 11, 30);
  /* The kind that the middle of the wall belongs to is lit. */
  int now = 0;
  for (int i = 0; i < kinds; ++i) if (kind_row[i] <= top) now = i;
  if (typed){
    ui_sign(f, SICON_LENS, GRID_X, TAB_Y + 1, 0);
    int wide = hud_text(f, GRID_X + 18, TAB_Y, word, 0);
    if (g_ticks & 32) hud_box(f, GRID_X + 19 + wide, TAB_Y + 10, 6, 1, UI_GOLD, 0);
  }
  for (int i = 0; i < kinds; ++i){
    ui_thing(f, kind_sign[i], 0, GRID_X + 1 + i * TAB_STEP, TAB_Y, i == now ? 0 : ui.over == AT_KIND + i ? 2 : 5);
    if (i == now) hud_box(f, GRID_X + 3 + i * TAB_STEP, TAB_Y + 17, 12, 1, UI_GOLD, 0);
  }
  if (!typed){
    ui_sign(f, SICON_SUN, SIGNS_X, TAB_Y + 2, ui.over == AT_WILL ? 0 : 3);
    ui_sign(f, SICON_BOOK, SIGNS_X + 18, TAB_Y + 2, ui.over == AT_LORE ? 0 : 3);
  }
  int rows = fx_min(fx_max((wall_count + COLUMNS - 1) / COLUMNS - top, 0), ROWS);
  if (rows) ui_cells(f, GRID_X, GRID_Y, COLUMNS, rows);
  for (int i = 0; i < SEEN && top * COLUMNS + i < wall_count; ++i)
    ui_thing(f, wall[top * COLUMNS + i], 0, GRID_X + 1 + i % COLUMNS * UI_PITCH, GRID_Y + 1 + i / COLUMNS * UI_PITCH, 0);
  if (last_top()){
    int high = ROWS * UI_PITCH - 1;
    int part = fx_max(high * ROWS / (last_top() + ROWS), 8);
    hud_box(f, PANE_X + PANE_W - 5, GRID_Y, 2, high, 0x433, 0);
    hud_box(f, PANE_X + PANE_W - 5, GRID_Y + (high - part) * top / last_top(), 2, part, 0x998, 0);
  }
  ui_cells(f, BELT_X + 6, BELT_Y, BELT, 1);
  for (int i = 0; i < BELT; ++i) if (sb.pack[i].count) ui_thing(f, sb.pack[i].item, 0, BELT_X + 7 + i * UI_PITCH, BELT_Y + 1, 0);
  ui_frame(f, BELT_X + 6 + sb.slot * UI_PITCH, BELT_Y, 18, 18, UI_GOLD);
  int id = ui.over;
  int item = 0;
  if (id >= AT_THING && id < AT_THING + SEEN && top * COLUMNS + id < wall_count){
    item = wall[top * COLUMNS + id];
    ui_frame(f, GRID_X + id % COLUMNS * UI_PITCH, GRID_Y + id / COLUMNS * UI_PITCH, 18, 18, UI_PALE);
  } else if (id >= AT_BELT && id < AT_BELT + BELT && sb.pack[id - AT_BELT].count) item = sb.pack[id - AT_BELT].item;
  if (item) item_line(f, item, GRID_X, NAME_Y + 4, PANE_X + PANE_W - 6);
  ui_pointer(f, NULL);
}
