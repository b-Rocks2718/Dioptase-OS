#ifndef S_ITEMS_H
#define S_ITEMS_H

/* Everything one can have: a block by its number, 1 to 255; from 256 on what is no block.
 * Saved worlds hold these numbers: add new ones at the end, before ITEM_END. */
#define ITEM_STICK 256
#define ITEM_COAL 257
#define ITEM_COPPER 258
#define ITEM_IRON 259
#define ITEM_STAR 260
#define ITEM_LUMEN 261
#define ITEM_FIBRE 262
#define ITEM_HIDE 263
#define ITEM_SILK 264
#define ITEM_FEATHER 265
#define ITEM_PLATE 266
#define ITEM_GLOOM 267
#define ITEM_SPORE 268
#define ITEM_GEAR 269
#define ITEM_SHARD 270               /* + HEART_*, eight colours */
#define ITEM_GRAIN 278               /* to sow, and for bread */
#define ITEM_BERRY 279
#define ITEM_MEAT 280
#define ITEM_FISH 281
#define ITEM_BREAD 282
#define ITEM_ROAST_MEAT 283
#define ITEM_ROAST_FISH 284
#define ITEM_ROAST_TOADSTOOL 285
#define ITEM_HONEY_CAP 286
#define ITEM_PEPPER 287
#define ITEM_STEW 288
#define ITEM_DEW 289                 /* a dewstone: one more crystal of health */
#define ITEM_SWORD 290               /* + grade - 1: wood, stone, copper, iron, star */
#define ITEM_HAMMER 295
#define ITEM_SPEAR 300
#define ITEM_BOW 305
#define ITEM_ICE_ANTLER 310          /* weapons of which there is one kind each */
#define ITEM_BELL_HAMMER 311
#define ITEM_WEB_BOW 312
#define ITEM_CINDER_BLADE 313
#define ITEM_ARROW 314
#define ITEM_ARROW_EMBER 315
#define ITEM_ARROW_FROST 316
#define ITEM_ARROW_LUMEN 317
#define ITEM_COAT_HIDE 318
#define ITEM_COAT_COPPER 319
#define ITEM_COAT_IRON 320
#define ITEM_COAT_STAR 321
#define ITEM_CHARM 322               /* + CHARM_* */
#define ITEM_TOOLS 332               /* + grade - 1: made once, never in the pack */
#define ITEM_LANTERN 337             /* + 0, 1: the lamp on the belt reaches farther; the same */
#define ITEM_FORK 339                /* hums towards a geode */
#define ITEM_JAR 340
#define ITEM_JAR_WATER 341
#define ITEM_JAR_LAVA 342
#define ITEM_RAFT 343
#define ITEM_SHIP 344                /* put down whole, like the raft (s_kit.c); */
#define ITEM_KIT_DOOR 345            /* and machines to look at and to take apart */
#define ITEM_KIT_LIFT 346
#define ITEM_END 347

#define CHARM_FEATHER 0
#define CHARM_SWIFT 1
#define CHARM_MOSS 2
#define CHARM_MAGNET 3
#define CHARM_MOON 4
#define CHARM_EMBER 5
#define CHARM_STONE 6
#define CHARM_TIDE 7
#define CHARM_THIEF 8
#define CHARM_GLOW 9
#define CHARMS 10

/* What an item is for. */
#define KIND_NONE 0
#define KIND_BLOCK 1
#define KIND_PART 2                  /* only to make something of */
#define KIND_FOOD 3
#define KIND_SWORD 4
#define KIND_HAMMER 5
#define KIND_SPEAR 6
#define KIND_BOW 7
#define KIND_ARROW 8
#define KIND_COAT 9
#define KIND_CHARM 10
#define KIND_TOOL 11
#define KIND_THROWN 12
#define KIND_USED 13                 /* does something when it is used: jars, the raft */

struct ItemInfo {
  char* name;
  unsigned char kind;
  unsigned char grade;               /* 1 wood .. 5 star */
  unsigned char stack;               /* so many on one pile */
  unsigned char value;               /* harm of a weapon, points of food, share a coat keeps off */
};
/* What is known of an item; for blocks it is worked out. Never NULL. */
struct ItemInfo* item_info(int item);

#endif
