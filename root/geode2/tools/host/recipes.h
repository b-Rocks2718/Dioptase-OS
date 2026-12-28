/* Does the table of s_make.c hold together? Included by play.c; `recipes` in a script.
 *
 * From bare hands, with what the land has (design: lands.md) as far as the tools of the day
 * cut it and with what creatures leave, everything must come within reach, first with the
 * Surface alone, then with the Hollow; whatever no recipe makes and nobody finds is named.
 * And no way round through the recipes may end with more than it began: then there is a worth
 * for every thing with which no recipe gives more than it takes. It is looked for from above. */
#include "../../s_make.h"
#include "../../s_pack.h"

/* What lies in the land, grows there, stands in ruins or is left by creatures. */
static const char* surface_blocks =
  "needles ambergrass petalgrass mud dune sandstone redrock ochre deepstone dripstone blue_ice cloud glowmoss coral_blue coral_violet "
  "crystal_green crystal_blue crystal_white crystal_yellow coal_ore copper_ore iron_ore lumen_ore grass dirt stone sand gravel snow "
  "snowy_grass cliff log leaves pine clay meadow pine_log loam moss mudstone mossrock oldroot deadwood stem cap_red cap_blue cap_pale "
  "humus fern bog_log willow amber_log amber_leaves red_leaves chalk slate seabed coral_red coral_gold kelp salt barnacle tidestone "
  "charwood cloudstone basalt windgrass blossom palewood bone embercrust slag nightglass violetrock ash old_brick old_slab old_pillar "
  "old_tile old_carved old_roof old_plaster old_window spikepillar web vine flowers reeds lilypad toadstool glowcap ice "
  "sapling_broad sapling_pine sapling_pale sapling_amber sapling_cap ";
static const char* hollow_blocks =
  "hollowrock hollowmoss rosemoss bellstone star_ore glow_log glow_leaves rose_leaves glowvine hollowbrick crystal_violet crystal_red "
  "crystal_opal crystal_black voidstone stardust ";
static short surface_items[] = {ITEM_STICK, ITEM_COAL, ITEM_LUMEN, ITEM_FIBRE, ITEM_HIDE, ITEM_SILK, ITEM_FEATHER, ITEM_PLATE, ITEM_GLOOM, ITEM_SPORE,
  ITEM_GRAIN, ITEM_BERRY, ITEM_MEAT, ITEM_FISH, ITEM_PEPPER, ITEM_DEW, 270, 271, 272, 273,
  /* found in chests and won, in no table */
  ITEM_ICE_ANTLER, ITEM_BELL_HAMMER, ITEM_WEB_BOW, ITEM_CINDER_BLADE, ITEM_CHARM + CHARM_SWIFT, ITEM_CHARM + CHARM_MOON, ITEM_CHARM + CHARM_STONE,
  ITEM_CHARM + CHARM_THIEF, 0};
/* Blocks that nobody can have in survival: what other blocks turn into, and what belongs to
 * places. */
static const char* never =
  "water fall lava rind_black root wire_on switch_on plate_on eye_on inverter_on lamp_on mover_out mover_head glowcap_out socket_lit veil "
  "bed_head door_top door_open door_open_top urn nest tuft bush crop_young crop_ripe dewstone heartstone ";

/* Is the word one of a list? */
static int listed(const char* list, const char* word){
  int n = (int)strlen(word);
  for (const char* p = list; *p; ++p) if ((p == list || p[-1] == ' ') && !strncmp(p, word, n) && p[n] == ' ') return 1;
  return 0;
}

static int reached[ITEM_END];
static int reached_grade;

static int part_reached(int part){
  if (part < ANY_PLANKS) return reached[part];
  for (int k = 0; k < ANY_MOST && anys[part - ANY_PLANKS].item[k]; ++k) if (reached[anys[part - ANY_PLANKS].item[k]]) return 1;
  return 0;
}

/* Go on until nothing new comes. */
static void reach(int hollow){
  for (int again = 1; again;){
    again = 0;
    for (int b = 1; b < 256; ++b){
      if (reached[b] || !(listed(surface_blocks, sand_list[b]) || (hollow && listed(hollow_blocks, sand_list[b])))) continue;
      if (sand_blocks[b].spare[1] > reached_grade) continue;
      reached[b] = again = 1;
      if (b >= BLOCK_CRYSTAL_GREEN && b <= BLOCK_CRYSTAL_BLACK) reached[ITEM_SHARD + b - BLOCK_CRYSTAL_GREEN] = 1;
    }
    if (reached[ITEM_JAR]) reached[ITEM_JAR_WATER] = reached[ITEM_JAR_LAVA] = 1;
    for (int i = 0; i < recipe_count; ++i){
      struct Recipe* r = recipe_at(i);
      int all = !reached[r->makes] && (r->at == HANDS || reached[r->at]);
      for (int k = 0; k < PARTS * 2 && r->part[k]; k += 2) all = all && part_reached(r->part[k]);
      if (!all) continue;
      reached[r->makes] = again = 1;
      if (r->makes >= ITEM_TOOLS && r->makes < ITEM_TOOLS + 5) reached_grade = r->makes - ITEM_TOOLS + 1 > reached_grade ? r->makes - ITEM_TOOLS + 1 : reached_grade;
    }
  }
}

/* How many faults there are, each said in a line. */
static int recipes_check(void){
  static double worth[ITEM_END];
  int faults = 0;
  for (int i = 0; surface_items[i]; ++i) reached[surface_items[i]] = 1;
  reach(0);
  int grade = reached_grade;
  int before = 0;
  for (int i = 0; i < ITEM_END; ++i) before += reached[i];
  if (grade != 4){
    printf("recipes: on the Surface one comes to tools of grade %d, not 4\n", grade);
    faults += 1;
  }
  if (!reached[BLOCK_GATESTONE] || !reached[BLOCK_SOCKET]){
    printf("recipes: no gate can be made on the Surface\n");
    faults += 1;
  }
  reach(1);
  /* Machines to look at are for creative play. */
  for (int i = ITEM_KIT_DOOR; i <= ITEM_KIT_LIFT; ++i) reached[i] = 1;
  int all = 0;
  for (int i = 1; i < ITEM_END; ++i){
    all += reached[i];
    if (reached[i] || (i < 256 && (!strcmp(sand_list[i], "-") || listed(never, sand_list[i])))) continue;
    printf("recipes: nobody can ever have %d, %s\n", i, item_name(i));
    faults += 1;
  }
  for (int b = 1; b < 256; ++b) if (reached[b] && listed(never, sand_list[b])){
    printf("recipes: %s can be had and should not\n", sand_list[b]);
    faults += 1;
  }
  for (int i = 0; i < ITEM_END; ++i) worth[i] = 1;
  for (int round = 0; round < 400; ++round){
    int moved = -1;
    for (int i = 0; i < recipe_count; ++i){
      struct Recipe* r = recipe_at(i);
      double cost = 0;
      for (int k = 0; k < PARTS * 2 && r->part[k]; k += 2){
        double least = 1e9;
        if (r->part[k] < ANY_PLANKS) least = worth[r->part[k]];
        else for (int j = 0; j < ANY_MOST && anys[r->part[k] - ANY_PLANKS].item[j]; ++j) if (worth[anys[r->part[k] - ANY_PLANKS].item[j]] < least) least = worth[anys[r->part[k] - ANY_PLANKS].item[j]];
        cost += least * r->part[k + 1];
      }
      if (cost / r->count >= worth[r->makes] * 0.999999) continue;
      worth[r->makes] = cost / r->count;
      moved = i;
    }
    if (moved < 0) break;
    if (round == 399){
      printf("recipes: something out of nothing, round by way of %s\n", item_name(recipe_at(moved)->makes));
      faults += 1;
    }
  }
  /* In creative play all of it must stand on the wall. */
  for (int i = 1; i < ITEM_END; ++i) if (reached[i] && !all_has(i)){
    printf("recipes: %s is not to be had in creative play\n", item_name(i));
    faults += 1;
  }
  /* anys[] is looked up by number. */
  for (int i = 0; i < ANYS; ++i) if (anys[i].code != ANY_PLANKS + i){
    printf("recipes: anys[%d] stands for %d\n", i, anys[i].code);
    faults += 1;
  }
  printf("recipes: %d of them, %d things on the Surface, %d with the Hollow, %d faults\n", recipe_count, before, all, faults);
  return faults;
}
