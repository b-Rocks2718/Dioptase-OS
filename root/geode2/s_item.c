/* The table of all that one can have and that is no block (s_items.h). */
#include "s_ui.h"
#include "s_pack.h"
#include "icons.h"

#define ITEMS 91                     /* ITEM_END - ITEM_STICK */
static struct ItemInfo items[ITEMS] = {
  {"STICK", KIND_PART, 0, 99, 0},
  {"COAL", KIND_PART, 0, 99, 0},
  {"COPPER", KIND_PART, 3, 99, 0},
  {"IRON", KIND_PART, 4, 99, 0},
  {"STAR METAL", KIND_PART, 5, 99, 0},
  {"LUMEN", KIND_PART, 0, 99, 0},
  {"FIBRE", KIND_PART, 0, 99, 0},
  {"HIDE", KIND_PART, 0, 99, 0},
  {"SILK", KIND_PART, 0, 99, 0},
  {"FEATHER", KIND_PART, 0, 99, 0},
  {"SHELL PLATE", KIND_PART, 0, 99, 0},
  {"GLOOM", KIND_PART, 0, 99, 0},
  {"SPORE", KIND_THROWN, 0, 99, 0},
  {"GEAR", KIND_PART, 0, 99, 0},
  {"GREEN SHARD", KIND_PART, 0, 99, 0},
  {"BLUE SHARD", KIND_PART, 0, 99, 0},
  {"WHITE SHARD", KIND_PART, 0, 99, 0},
  {"YELLOW SHARD", KIND_PART, 0, 99, 0},
  {"VIOLET SHARD", KIND_PART, 0, 99, 0},
  {"RED SHARD", KIND_PART, 0, 99, 0},
  {"OPAL SHARD", KIND_PART, 0, 99, 0},
  {"BLACK SHARD", KIND_PART, 0, 99, 0},
  {"GRAIN", KIND_USED, 0, 99, 0},
  {"BERRIES", KIND_FOOD, 0, 99, 2},
  {"RAW MEAT", KIND_FOOD, 0, 99, 2},
  {"RAW FISH", KIND_FOOD, 0, 99, 2},
  {"BREAD", KIND_FOOD, 0, 99, 5},
  {"ROAST MEAT", KIND_FOOD, 0, 99, 6},
  {"ROAST FISH", KIND_FOOD, 0, 99, 6},
  {"ROAST TOADSTOOL", KIND_FOOD, 0, 99, 4},
  {"HONEY CAP", KIND_FOOD, 0, 99, 8},
  {"EMBER PEPPER", KIND_FOOD, 0, 99, 3},
  {"STEW", KIND_FOOD, 0, 20, 24},
  {"DEW", KIND_FOOD, 0, 9, 24},
  {"WOODEN SWORD", KIND_SWORD, 1, 1, 3},
  {"STONE SWORD", KIND_SWORD, 2, 1, 4},
  {"COPPER SWORD", KIND_SWORD, 3, 1, 5},
  {"IRON SWORD", KIND_SWORD, 4, 1, 7},
  {"STAR SWORD", KIND_SWORD, 5, 1, 10},
  {"WOODEN HAMMER", KIND_HAMMER, 1, 1, 6},
  {"STONE HAMMER", KIND_HAMMER, 2, 1, 8},
  {"COPPER HAMMER", KIND_HAMMER, 3, 1, 10},
  {"IRON HAMMER", KIND_HAMMER, 4, 1, 14},
  {"STAR HAMMER", KIND_HAMMER, 5, 1, 20},
  {"WOODEN SPEAR", KIND_SPEAR, 1, 1, 3},
  {"STONE SPEAR", KIND_SPEAR, 2, 1, 4},
  {"COPPER SPEAR", KIND_SPEAR, 3, 1, 5},
  {"IRON SPEAR", KIND_SPEAR, 4, 1, 7},
  {"STAR SPEAR", KIND_SPEAR, 5, 1, 10},
  {"BOW", KIND_BOW, 1, 1, 3},
  {"STONE BOW", KIND_BOW, 2, 1, 4},
  {"COPPER BOW", KIND_BOW, 3, 1, 5},
  {"IRON BOW", KIND_BOW, 4, 1, 7},
  {"STAR BOW", KIND_BOW, 5, 1, 10},
  {"ICE ANTLER", KIND_SPEAR, 4, 1, 7},
  {"BELL HAMMER", KIND_HAMMER, 4, 1, 14},
  {"WEB BOW", KIND_BOW, 4, 1, 6},
  {"CINDER BLADE", KIND_SWORD, 4, 1, 8},
  {"ARROW", KIND_ARROW, 0, 99, 0},
  {"EMBER ARROW", KIND_ARROW, 0, 99, 0},
  {"FROST ARROW", KIND_ARROW, 0, 99, 0},
  {"LUMEN ARROW", KIND_ARROW, 0, 99, 0},
  {"HIDE COAT", KIND_COAT, 1, 1, 15},
  {"COPPER COAT", KIND_COAT, 3, 1, 30},
  {"IRON COAT", KIND_COAT, 4, 1, 45},
  {"STAR COAT", KIND_COAT, 5, 1, 60},
  {"FEATHER CHARM", KIND_CHARM, 0, 1, 0},
  {"SWIFT CHARM", KIND_CHARM, 0, 1, 0},
  {"MOSS CHARM", KIND_CHARM, 0, 1, 0},
  {"MAGNET CHARM", KIND_CHARM, 0, 1, 0},
  {"MOON CHARM", KIND_CHARM, 0, 1, 0},
  {"EMBER CHARM", KIND_CHARM, 0, 1, 0},
  {"STONE CHARM", KIND_CHARM, 0, 1, 0},
  {"TIDE CHARM", KIND_CHARM, 0, 1, 0},
  {"THIEF CHARM", KIND_CHARM, 0, 1, 0},
  {"GLOW CHARM", KIND_CHARM, 0, 1, 0},
  {"WOODEN TOOLS", KIND_TOOL, 1, 1, 0},
  {"STONE TOOLS", KIND_TOOL, 2, 1, 0},
  {"COPPER TOOLS", KIND_TOOL, 3, 1, 0},
  {"IRON TOOLS", KIND_TOOL, 4, 1, 0},
  {"STAR TOOLS", KIND_TOOL, 5, 1, 0},
  {"BRIGHT LANTERN", KIND_TOOL, 0, 1, 0},
  {"STAR LANTERN", KIND_TOOL, 0, 1, 0},
  {"GEODE FORK", KIND_USED, 0, 1, 0},
  {"JAR", KIND_USED, 0, 99, 0},
  {"JAR OF WATER", KIND_USED, 0, 99, 0},
  {"JAR OF FIRE", KIND_USED, 0, 99, 0},
  {"RAFT", KIND_USED, 0, 9, 0},
  {"FLYING SHIP", KIND_USED, 0, 9, 0},
  {"DOOR THAT OPENS", KIND_USED, 0, 9, 0},
  {"WIND LIFT", KIND_USED, 0, 9, 0}};

/* All blocks look the same from here but for their name. */
static struct ItemInfo block_item = {"", KIND_BLOCK, 0, 99, 0};

struct ItemInfo* item_info(int item){
  if (item >= ITEM_STICK && item < ITEM_END) return &items[item - ITEM_STICK];
  return &block_item;
}

char* item_name(int item){ return item > 0 && item < 256 ? sand_names[item] : item_info(item)->name; }

void item_draw(struct Frame* f, int item, int count, int x, int y){ ui_thing(f, item, count, x, y, 0); }

int food_boons(int item){
  if (item == ITEM_ROAST_TOADSTOOL) return 1 << BOON_MOSS;
  if (item == ITEM_ROAST_MEAT || item == ITEM_ROAST_FISH) return 1 << BOON_STRONG;
  if (item == ITEM_BREAD) return 1 << BOON_QUICK;
  if (item == ITEM_HONEY_CAP) return 1 << BOON_LIGHT;
  if (item == ITEM_PEPPER) return 1 << BOON_WARM;
  if (item == ITEM_STEW) return 1 << BOON_MOSS | 1 << BOON_STRONG | 1 << BOON_QUICK;
  return 0;
}

char* charm_does(int charm){
  static char* words[CHARMS] = {"JUMP HIGHER", "RUN FASTER", "HEAL SOONER", "DRAW THINGS IN", "SEE AT NIGHT", "BURN WHO TOUCHES", "STAND FIRM", "SWIM AND BREATHE", "WIN MORE", "SHINE"};
  return charm >= 0 && charm < CHARMS ? words[charm] : "";
}

/* An arrow to the right, seven wide. */
static void arrow(struct Frame* f, int x, int y){
  hud_box(f, x, y + 5, 6, 1, 0x998, 0);
  hud_box(f, x + 4, y + 4, 1, 3, 0x998, 0);
  hud_box(f, x + 3, y + 3, 1, 5, 0x998, 0);
}

void heart_line(struct Frame* f, int heart, int x, int y, int right){
  if (!power(heart)){
    /* One that has not been won: a shard makes a fork, the fork leads to the ball, there it is. */
    ui_thing(f, ITEM_SHARD + heart, 0, x, y - 3, 0);
    arrow(f, x + 21, y);
    ui_thing(f, ITEM_FORK, 0, x + 32, y - 3, 0);
    arrow(f, x + 53, y);
    ui_thing(f, BLOCK_CRYSTAL_GREEN + heart, 0, x + 64, y - 3, 0);
    arrow(f, x + 85, y);
    ui_sign(f, SICON_HEART_GREEN + heart, x + 97, y - 2, 3);
    return;
  }
  static char* names[8] = {"ROOT", "TIDE", "KITE", "SPARK", "BELL", "EMBER", "WAY", "SHADE"};
  static char* does[8] = {"A BRIDGE GROWS", "BREATHE IN WATER", "GLIDE", "LIGHTNING JUMPS", "SEE THROUGH ROCK", "FIRE IS NOTHING", "FROM LAMP TO LAMP", "THROUGH WALLS"};
  hud_text(f, x, y, names[heart], 0);
  if (heart == HEART_GREEN || heart == HEART_VIOLET) ui_sign(f, heart == HEART_GREEN ? SICON_KEY_Z : SICON_KEY_X, x + hud_width(names[heart]) + 6, y, 0);
  hud_text(f, right - hud_width(does[heart]), y, does[heart], 3);
}
