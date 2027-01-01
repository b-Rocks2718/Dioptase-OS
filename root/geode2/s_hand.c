/* What the hands do in the sandbox: dig, put, use (sand.h).
 *
 * The right tool is in the hand by itself, so what counts is only how good the tools are that
 * one has made: a block asks for a grade and has a toughness (sand_blocks.py). What is dug
 * goes into the pack at once, and mostly it is the block itself; what gives something else is
 * in a table below. */
#include "game.h"
#include "sand.h"
#include "s_mob.h"
#include "body.h"
#include "s_kit.h"
#include "s_build.h"

#define SWING 14                     /* ticks of a stroke */
#define STRIKES 6                    /* the tick of it that hits */
#define PUT_PACE 11                  /* ticks from one block to the next */
#define CREATIVE_TIME 4              /* ticks for any block in creative play */
#define CREATIVE_REST 7              /* and until the next one, or a held button would dig a tunnel */
#define EAT_TIME 26                  /* ticks for a bite */
#define EAT_REST 60                  /* and until the next */

/* Work done in a tick by the grade of the tools, in 16ths: a block of toughness 10, stone,
 * takes 40, 26, 17, 10 and 5 ticks from wood to star. */
static unsigned char pace[6] = {2, 4, 6, 9, 15, 32};

static int rest;                     /* ticks until the hand digs again */
static int using;                    /* ticks the thing in the hand has been used */

int hand_time(int type){
  struct Block* b = &g_blocks[type];
  if (sb.mode == SB_CREATIVE) return CREATIVE_TIME;
  int grade = b->spare[1];
  if (grade > 5 || grade > sb.tools) return 0;
  return fx_max(b->spare[2] * 16 / pace[sb.tools], 1);
}

/* ---- sounds ---- */

int hand_voice(int type){
  if ((type >= BLOCK_CRYSTAL_GREEN && type <= BLOCK_CRYSTAL_BLACK) || (type >= BLOCK_LAMP_GREEN && type <= BLOCK_LAMP_BLACK)) return 4;
  if (type == BLOCK_STAR || type == BLOCK_GLASS || type == BLOCK_ICE || type == BLOCK_BLUE_ICE || type == BLOCK_NIGHTGLASS) return 4;
  if (type == BLOCK_LUMEN_ORE || type == BLOCK_STAR_ORE || type == BLOCK_DEWSTONE || type == BLOCK_BELLSTONE) return 4;
  if ((type >= BLOCK_IRON && type <= BLOCK_GRATING) || type == BLOCK_PIPES || type == BLOCK_GEARWALL) return 5;
  if (type == BLOCK_COPPER_BLOCK || type == BLOCK_VERDIGRIS || type == BLOCK_STAR_BLOCK || type == BLOCK_ANVIL) return 5;
  if (type == BLOCK_SAND || type == BLOCK_GRAVEL || type == BLOCK_SEABED || type == BLOCK_ASH || type == BLOCK_DUNE || type == BLOCK_STARDUST || type == BLOCK_SALT) return 6;
  if (type == BLOCK_SNOW || type == BLOCK_SNOWY_GRASS || type == BLOCK_CLOUD) return 7;
  int dig = g_blocks[type].dig;
  if (dig == DIG_WOOD || type == BLOCK_ROOT) return 1;
  return dig == DIG_STONE ? 2 : dig == DIG_OLD || dig == DIG_HARD || dig == DIG_SHELL ? 3 : 0;
}

int hand_steps(int type){
  if (type == BLOCK_GRASS || type == BLOCK_MEADOW || type == BLOCK_MOSS || type == BLOCK_WINDGRASS || type == BLOCK_AMBERGRASS || type == BLOCK_PETALGRASS || type == BLOCK_HOLLOWMOSS || type == BLOCK_ROSEMOSS) return 1;
  if (type == BLOCK_NEEDLES || type == BLOCK_HUMUS || type == BLOCK_THATCH || type == BLOCK_HEDGE || ((g_blocks[type].flags & BF_BURNS) && g_blocks[type].dig == DIG_SOFT)) return 2;
  return 0;
}

/* ---- what a block gives ---- */

/* So many of an item, in `chance` of 256 times. Several lines for one block are looked at one
 * after the other; a block without a line gives itself, if it gives anything. */
struct Drop {
  unsigned char block;
  short item;
  unsigned char least;
  unsigned char most;
  short chance;
};
#define DROPS 41
static struct Drop drops[DROPS] = {
  {BLOCK_LEAVES, BLOCK_LEAVES, 1, 1, 256}, {BLOCK_LEAVES, BLOCK_SAPLING_BROAD, 1, 1, 14}, {BLOCK_LEAVES, ITEM_STICK, 1, 1, 24},
  {BLOCK_RED_LEAVES, BLOCK_RED_LEAVES, 1, 1, 256}, {BLOCK_RED_LEAVES, BLOCK_SAPLING_BROAD, 1, 1, 14},
  {BLOCK_PINE, BLOCK_PINE, 1, 1, 256}, {BLOCK_PINE, BLOCK_SAPLING_PINE, 1, 1, 14}, {BLOCK_PINE, ITEM_STICK, 1, 1, 24},
  {BLOCK_BLOSSOM, BLOCK_BLOSSOM, 1, 1, 256}, {BLOCK_BLOSSOM, BLOCK_SAPLING_PALE, 1, 1, 14},
  {BLOCK_AMBER_LEAVES, BLOCK_AMBER_LEAVES, 1, 1, 256}, {BLOCK_AMBER_LEAVES, BLOCK_SAPLING_AMBER, 1, 1, 14},
  {BLOCK_WILLOW, BLOCK_WILLOW, 1, 1, 256}, {BLOCK_WILLOW, ITEM_FIBRE, 1, 1, 60},
  {BLOCK_CAP_RED, BLOCK_CAP_RED, 1, 1, 256}, {BLOCK_CAP_RED, BLOCK_SAPLING_CAP, 1, 1, 12},
  {BLOCK_CAP_BLUE, BLOCK_CAP_BLUE, 1, 1, 256}, {BLOCK_CAP_BLUE, BLOCK_SAPLING_CAP, 1, 1, 12},
  {BLOCK_CAP_PALE, BLOCK_CAP_PALE, 1, 1, 256}, {BLOCK_CAP_PALE, BLOCK_SAPLING_CAP, 1, 1, 12},
  {BLOCK_GLOW_LEAVES, BLOCK_GLOW_LEAVES, 1, 1, 256}, {BLOCK_GLOW_LEAVES, ITEM_LUMEN, 1, 1, 16},
  {BLOCK_ROSE_LEAVES, BLOCK_ROSE_LEAVES, 1, 1, 256}, {BLOCK_ROSE_LEAVES, ITEM_LUMEN, 1, 1, 16},
  {BLOCK_TUFT, ITEM_FIBRE, 1, 1, 200}, {BLOCK_TUFT, ITEM_GRAIN, 1, 1, 50},
  {BLOCK_CROP_YOUNG, ITEM_GRAIN, 1, 1, 256},
  {BLOCK_CROP_RIPE, ITEM_GRAIN, 2, 3, 256},
  {BLOCK_BUSH, ITEM_BERRY, 2, 3, 256},
  {BLOCK_BUSH_BARE, BLOCK_BUSH_BARE, 1, 1, 256},
  {BLOCK_COAL_ORE, ITEM_COAL, 1, 2, 256},
  {BLOCK_LUMEN_ORE, ITEM_LUMEN, 2, 4, 256},
  {BLOCK_WEB, ITEM_SILK, 1, 1, 256},
  {BLOCK_DEWSTONE, ITEM_DEW, 1, 1, 256},
  {BLOCK_URN, ITEM_COAL, 1, 3, 110}, {BLOCK_URN, ITEM_ARROW, 2, 5, 80}, {BLOCK_URN, ITEM_LUMEN, 1, 2, 60}, {BLOCK_URN, ITEM_GEAR, 1, 1, 40},
  {BLOCK_URN, ITEM_BERRY, 1, 3, 60},
  {BLOCK_NEST, ITEM_LUMEN, 3, 6, 256}, {BLOCK_NEST, ITEM_GEAR, 1, 2, 128}};

/* One is there for the taking: what it gives comes into the pack. */
static void give(int type){
  int known = 0;
  if (sb.mode == SB_CREATIVE) return;
  if (type >= BLOCK_CRYSTAL_GREEN && type <= BLOCK_CRYSTAL_BLACK){
    int n = 1 + fx_random(&g_seed, 2);
    pack_give(ITEM_SHARD + type - BLOCK_CRYSTAL_GREEN, n);
    return;
  }
  for (int i = 0; i < DROPS; ++i){
    struct Drop* d = &drops[i];
    if (d->block != type) continue;
    known = 1;
    if (fx_random(&g_seed, 256) >= d->chance) continue;
    int n = d->least + fx_random(&g_seed, d->most - d->least + 1);
    pack_give(d->item, n);
  }
  if (!known && g_blocks[type].gives) pack_give(g_blocks[type].gives, 1);
}

/* Take one block out of the world: what it leaves in its place, and what it gives. */
static void take(int x, int y, int z){
  int type = world_get(x, y, z);
  int left = type == BLOCK_BUSH ? BLOCK_BUSH_BARE : type == BLOCK_CROP_RIPE ? BLOCK_CROP_YOUNG : BLOCK_AIR;
  dust(x, y, z, g_blocks[type].flags & BF_SHAPE ? BLOCK_LEAVES : type, 9);
  audio_effect(SFX_BREAK_SOFT + hand_voice(type), 140);
  int other[3];
  if (fix_other(x, y, z, type, other)) build_noted_both(x, y, z, type, other, world_get(other[0], other[1], other[2]));
  else build_noted(x, y, z, type);
  set_block(x, y, z, left);
  if (left == BLOCK_AIR){
    fix_gone(x, y, z, type);
    body_check(x, y, z);
  }
  if (type == BLOCK_NEST) nest_breaks(x, y, z);
  give(type);
  sb.count[COUNT_DUG] += 1;
}

/* ---- digging ---- */

/* With tools of star metal, and treading softly, one takes the eight around as well: those in
 * the plane one looks at, if they are no tougher than the one that is aimed at. */
static void take_square(int x, int y, int z){
  int face = pl.aim_face >> 1;                                          /* 0 x, 1 z, 2 y */
  int tough = g_blocks[world_get(x, y, z)].spare[2];
  for (int a = -1; a <= 1; ++a){
    for (int b = -1; b <= 1; ++b){
      int nx = x + (face == 0 ? 0 : a);
      int ny = y + (face == 2 ? 0 : b);
      int nz = z + (face == 1 ? 0 : face == 0 ? a : b);
      int type = world_get(nx, ny, nz);
      if ((!a && !b) || ny < 2 || type == BLOCK_AIR || (g_blocks[type].flags & (BF_LIQUID | BF_SHAPE)) || g_blocks[type].spare[2] > tough || !hand_time(type)) continue;
      take(nx, ny, nz);
    }
  }
  take(x, y, z);
}

/* A button that stays down goes from one block to the next, but not on into a chest, a bed or a door
 * that stood behind them: for those one presses it anew. */
static int is_furniture(int type){ return type >= BLOCK_LAMP_POST && type <= BLOCK_URN; }
static int meant;                    /* 1: it went down before a piece of furniture */

/* The pick goes on, or stops. */
static void dig(struct Input* in){
  if (rest > 0) rest -= 1;
  if (!(in->held & IN_DIG) || !pl.aim){
    pl.dig = 0;
    if (!(in->held & IN_DIG)) rest = 0;
    if (pl.swing) pl.swing = (pl.swing + 1) % SWING;
    if ((in->held & IN_DIG) && !pl.swing) pl.swing = 1;
    return;
  }
  pl.swing = (pl.swing + 1) % SWING;
  int ship = pl.aim_body >= 0;
  int type = ship ? BODY_AT(&bodies[pl.aim_body], pl.aim_x, pl.aim_y, pl.aim_z) : world_get(pl.aim_x, pl.aim_y, pl.aim_z);
  int wx = pl.aim_x;                 /* where that is in the world */
  int wy = pl.aim_y;
  int wz = pl.aim_z;
  if (ship){
    body_out(&bodies[pl.aim_body], (pl.aim_x << FIX_SHIFT) + FIX_HALF, (pl.aim_y << FIX_SHIFT) + FIX_HALF, (pl.aim_z << FIX_SHIFT) + FIX_HALF, &wx, &wy, &wz);
    wx >>= FIX_SHIFT;
    wy >>= FIX_SHIFT;
    wz >>= FIX_SHIFT;
  }
  int time = ship || pl.aim_y > 1 ? hand_time(type) : 0;
  if (in->pressed & IN_DIG) meant = is_furniture(type);
  if (is_furniture(type) && !meant){
    pl.dig = 0;
    return;
  }
  int heart_y = wy;
  if (!ship && sb.mode == SB_SURVIVAL && !guard_awake() && heart_holds(wx, &heart_y, wz)){
    if (pl.swing == STRIKES) guard_touch(wx, heart_y, wz);
    return;
  }
  if (!ship && guard_stone(wx, wy, wz)){
    if (pl.swing == STRIKES) guard_lay_hand();
    return;
  }
  if (!ship && guard_holds(wx, wy, wz)) time = 0;
  if (pl.swing == STRIKES){
    audio_effect(time ? SFX_DIG_SOFT + hand_voice(type) : SFX_DIG_OLD_STONE, time ? 110 : 60);
    noise(wx << FIX_SHIFT, wy << FIX_SHIFT, wz << FIX_SHIFT, time ? 120 : 200);
    if (g_blocks[type].flags & BF_SHAPE) dust(wx, wy, wz, BLOCK_LEAVES, 2);
    else dust(wx, wy, wz, type, 2);
  }
  if (time == 0 || rest){
    pl.dig = 0;
    return;
  }
  if (pl.dig_x != pl.aim_x || pl.dig_y != pl.aim_y || pl.dig_z != pl.aim_z) pl.dig = 0;
  pl.dig_x = pl.aim_x;
  pl.dig_y = pl.aim_y;
  pl.dig_z = pl.aim_z;
  pl.dig += DIG_DONE / time + 1;
  if (pl.dig < DIG_DONE) return;
  pl.dig = 0;
  if (sb.mode == SB_CREATIVE) rest = CREATIVE_REST;
  if (ship){
    body_put(pl.aim_body, pl.aim_x, pl.aim_y, pl.aim_z, BLOCK_AIR, -1);
    audio_effect(SFX_BREAK_SOFT + hand_voice(type), 140);
    dust(wx, wy, wz, type, 9);
    give(type);
  } else if (sb.tools == 5 && sb.mode != SB_CREATIVE && (in->held & IN_DOWN)) take_square(pl.aim_x, pl.aim_y, pl.aim_z);
  else take(pl.aim_x, pl.aim_y, pl.aim_z);
}

/* ---- putting ---- */

/* One less in the hand. */
static void used(struct Stack* s){
  if (sb.mode == SB_CREATIVE) return;
  s->count -= 1;
  if (!s->count) s->item = 0;
}

/* Does a body of the player's size stand where this block would be? */
static int in_the_way(int x, int y, int z){
  int bx = x << FIX_SHIFT;
  int by = y << FIX_SHIFT;
  int bz = z << FIX_SHIFT;
  return pl.x + BODY_HALF > bx && pl.x - BODY_HALF < bx + FIX_ONE && pl.z + BODY_HALF > bz && pl.z - BODY_HALF < bz + FIX_ONE && pl.y + BODY_HEIGHT > by && pl.y < by + FIX_ONE;
}

#define STRAIGHT_DOWN -62300         /* look_y: steeper than 72 degrees */
#define LIFT_PACE 17                 /* three and a half blocks a second, and no faster way out of a fight */
/* Whoever stands and looks down as steeply as that means what is under them, wherever on the block
 * they stand. */
static int looks_down(void){ return look_y < STRAIGHT_DOWN && pl.ground && pl.on_body < 0 && !pl.flying && !pl.wet; }

static void aim_below(void){
  int x = pl.x >> FIX_SHIFT;
  int y = (pl.y - 4000) >> FIX_SHIFT;
  int z = pl.z >> FIX_SHIFT;
  if (!looks_down() || !(g_blocks[world_get(x, y, z)].flags & BF_SOLID)) return;
  pl.aim = 1;
  pl.aim_body = -1;
  pl.aim_x = x;
  pl.aim_y = y;
  pl.aim_z = z;
  pl.aim_face = DIR_UP;
  pl.edge = 0;
}

#define SLOPE 24000                  /* look_y: from here on one means to dig up or down as one goes */
#define STOPPED 700                  /* somebody who gets on less in a tick has something in their way */
static int was_x;                    /* where the player stood a tick ago */
static int was_z;
/* How high over the feet the blocks are that a step down, straight on, or up needs away. */
static short step_needs[9] = {1, 0, -1, 1, 0, 0, 2, 1, 1};
/* Whoever walks and digs at once wants a way they can walk. When nothing is close under the cross
 * and something stops them all the same, then that is dug: what stands before the body, or with
 * the look up or down what a step that way needs. */
static void aim_at_what_stops(struct Input* in){
  int gets_on = fx_abs(pl.x - was_x) + fx_abs(pl.z - was_z);
  was_x = pl.x;
  was_z = pl.z;
  if (!(in->held & IN_FORWARD) || !(in->held & IN_DIG) || !pl.ground || pl.on_body >= 0 || pl.flying || guard_awake()) return;
  if (pl.aim && pl.aim_body < 0 && pl.aim_near < 9 * FIX_ONE / 4 && hand_time(world_get(pl.aim_x, pl.aim_y, pl.aim_z)) > 0) return;
  if (gets_on > STOPPED) return;
  int along_x = fx_abs(look_x) > fx_abs(look_z);
  int x = pl.x >> FIX_SHIFT;
  int y = (pl.y + 4000) >> FIX_SHIFT;
  int z = pl.z >> FIX_SHIFT;
  int to_x = x + (along_x ? look_x > 0 ? 1 : -1 : 0);
  int to_z = z + (along_x ? 0 : look_z > 0 ? 1 : -1);
  int up = look_y > SLOPE ? 1 : look_y < -SLOPE ? -1 : 0;
  /* Over one's own head first if it goes up; then what stands before one, from above. */
  for (int k = up > 0 ? -1 : 0; k < 3; ++k){
    int at_x = k < 0 ? x : to_x;
    int at_z = k < 0 ? z : to_z;
    int at_y = k < 0 ? y + 2 : y + step_needs[(up + 1) * 3 + k];
    int type = world_get(at_x, at_y, at_z);
    if (at_y < 2 || !(g_blocks[type].flags & BF_SOLID) || hand_time(type) <= 0) continue;
    pl.aim = 1;
    pl.aim_body = -1;
    pl.aim_x = at_x;
    pl.aim_y = at_y;
    pl.aim_z = at_z;
    pl.aim_face = along_x ? look_x > 0 ? 1 : 0 : look_z > 0 ? 3 : 2;
    pl.edge = 0;
    return;
  }
}

/* Somebody puts a block under their own feet: it takes them up, if there is room. */
static int lifts(int y){
  int up = (y + 1) << FIX_SHIFT;
  if (!looks_down() || up <= pl.y || up > pl.y + FIX_ONE || !body_fits(pl.x, up, pl.z, BODY_HALF, BODY_HEIGHT)) return 0;
  pl.eye -= up - pl.y;               /* the eye follows softly */
  pl.y = up;
  pl.vy = 0;
  return 1;
}

/* Put the block in the hand before the one that is aimed at. */
static void put(struct Input* in, struct Stack* s){
  int type = s->item;
  if (pl.wait > 0 && !(in->pressed & IN_PUT)) return;
  if (!pl.aim && !pl.edge) return;
  int x = pl.aim_x + dir_x[pl.aim_face];
  int y = pl.aim_y + dir_y[pl.aim_face];
  int z = pl.aim_z + dir_z[pl.aim_face];
  int shape = g_blocks[type].flags & BF_SHAPE;
  int pace = PUT_PACE;
  if (pl.aim_body >= 0){
    /* On to a ship: cubes only, and not where the player stands. */
    int wx;
    int wy;
    int wz;
    body_out(&bodies[pl.aim_body], (x << FIX_SHIFT) + FIX_HALF, y << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF, &wx, &wy, &wz);
    if (shape || (fx_abs(wx - pl.x) < FIX_HALF + BODY_HALF && fx_abs(wz - pl.z) < FIX_HALF + BODY_HALF && wy < pl.y + BODY_HEIGHT && wy + FIX_ONE > pl.y + 200)) return;
    if (!body_put(pl.aim_body, x, y, z, type, pl.aim_face)) return;
  } else {
    /* Grass and flowers give way: one builds in their place. */
    int aimed = world_get(pl.aim_x, pl.aim_y, pl.aim_z);
    if (pl.aim && (aimed == BLOCK_TUFT || aimed == BLOCK_FLOWERS) && aimed != type){
      x = pl.aim_x;
      y = pl.aim_y;
      z = pl.aim_z;
      take(x, y, z);
    }
    int there = world_get(x, y, z);
    if (y >= WORLD_H - 2 || y < 1 || (there != BLOCK_AIR && there != BLOCK_TUFT && !(g_blocks[there].flags & BF_LIQUID))) return;
    if ((g_blocks[type].flags & BF_SOLID) && in_the_way(x, y, z)){
      if (!lifts(y)){
        if (in->pressed & IN_PUT) pl.refused = 20;
        return;
      }
      pace = LIFT_PACE;
    }
    if (shape){
      if (!fix_put(x, y, z, type, pl.aim_face)){
        if (in->pressed & IN_PUT) pl.refused = 20;
        return;
      }
      int other[3];
      if (fix_other(x, y, z, type, other)) build_noted_both(x, y, z, there, other, BLOCK_AIR);
      else build_noted(x, y, z, there);
    } else {
      build_noted(x, y, z, there);
      circuit_look(pl.aim_face);
      if (type == BLOCK_SEED) sim_seed(x, y, z, pl.aim_face);
      else set_block(x, y, z, type);
      circuit_look(DIR_UP);
    }
    noise(x << FIX_SHIFT, y << FIX_SHIFT, z << FIX_SHIFT, 70);
  }
  used(s);
  sb.count[COUNT_PUT] += 1;
  pl.wait = (short)pace;
  audio_effect(SFX_PLACE_SOFT + hand_voice(type), 120);
}

/* ---- things that are used ---- */

/* What grain grows in. */
static int is_soil(int type){
  return type == BLOCK_DIRT || type == BLOCK_GRASS || type == BLOCK_MEADOW || type == BLOCK_LOAM || type == BLOCK_HUMUS || type == BLOCK_MUD || type == BLOCK_MOSS || type == BLOCK_AMBERGRASS || type == BLOCK_PETALGRASS;
}

/* Fill the jar, or empty it. 1 if something came of it. */
static int use_jar(struct Stack* s){
  if (s->item == ITEM_JAR){
    if (!ray_cast(pl.x, pl.y + pl.eye, pl.z, look_x, look_y, look_z, REACH, 1)) return 0;
    int type = world_get(ray_x, ray_y, ray_z);
    if (type != BLOCK_WATER && type != BLOCK_LAVA) return 0;
    set_block(ray_x, ray_y, ray_z, BLOCK_AIR);
    used(s);
    pack_give(type == BLOCK_WATER ? ITEM_JAR_WATER : ITEM_JAR_LAVA, 1);
    audio_effect(SFX_SURFACE, 120);
    return 1;
  }
  if (!pl.aim || pl.aim_body >= 0) return 0;
  int x = pl.aim_x + dir_x[pl.aim_face];
  int y = pl.aim_y + dir_y[pl.aim_face];
  int z = pl.aim_z + dir_z[pl.aim_face];
  if (world_get(x, y, z) != BLOCK_AIR || y >= WORLD_H - 2) return 0;
  set_block(x, y, z, s->item == ITEM_JAR_WATER ? BLOCK_WATER : BLOCK_LAVA);
  used(s);
  if (sb.mode != SB_CREATIVE) pack_give(ITEM_JAR, 1);
  audio_effect(s->item == ITEM_JAR_WATER ? SFX_DIVE_IN : SFX_EMBER_HISS, 120);
  return 1;
}

/* ---- the fork ----
 *
 * It knows where the nearest geode of this realm is whose guardian has not been beaten. Held in the
 * hand it ticks by itself: the nearer the geode, the more often and the higher, and the better one
 * faces it, the louder. Rung with the right button it sends lights that way. */
#define FORK_FAR 900                 /* blocks */
#define FORK_AGAIN 90                /* ticks after which it looks for the nearest anew */
#define FORK_LEVEL 48                /* blocks: further away it does not matter how high a geode lies */
static short heart_lights[8] = {0x6E8, 0xF95, 0xFFF, 0x5DF, 0xF7B, 0x55F, 0xDAF, 0xB79};
static int fork_which = -1;          /* its colour, or -1 */
static int fork_to[3];
static int fork_age = FORK_AGAIN;
static int fork_wait;
/* From where on it sounds higher, and the bells from the deepest to the highest. */
static short fork_steps[7] = {600, 400, 260, 160, 95, 55, 28};
static unsigned char fork_bells[8] = {7, 5, 6, 0, 4, 1, 3, 2};

static void fork_looks(void){
  int best = FORK_FAR;
  int first = win_realm == SB_SURFACE ? HEART_GREEN : HEART_VIOLET;
  fork_age = 0;
  fork_which = -1;
  for (int h = first; h < first + 4; ++h){
    int at[3];
    if ((sb.beaten >> h & 1) || !terra_nearest(PLACE_GEODE + h, win_x + (pl.x >> FIX_SHIFT), win_z + (pl.z >> FIX_SHIFT), best, at)) continue;
    int far = fx_near_hypot((at[0] - win_x - (pl.x >> FIX_SHIFT)) << 4, (at[2] - win_z - (pl.z >> FIX_SHIFT)) << 4) >> 4;
    if (far >= best) continue;
    best = far;
    fork_which = h;
    for (int i = 0; i < 3; ++i) fork_to[i] = at[i];
  }
}

/* The way there in blocks, and how far it is. */
static int fork_way(int* dx, int* dy, int* dz){
  *dx = fork_to[0] - win_x - (pl.x >> FIX_SHIFT);
  *dy = fork_to[1] - (pl.y >> FIX_SHIFT);
  *dz = fork_to[2] - win_z - (pl.z >> FIX_SHIFT);
  return fx_max(fx_near_hypot(fx_near_hypot(*dx << 8, *dz << 8), *dy << 8) >> 8, 1);
}

static int fork_note(int far){
  int note = 0;
  while (note < 7 && far < fork_steps[note]) note += 1;
  return note;
}

/* So many lights from the fork towards the geode, as far as `reach` blocks: level as long as it is
 * far, so that nobody climbs for it; only near by they go down to it, or up. */
static void fork_lights(int count, int reach){
  int dx;
  int dy;
  int dz;
  int far = fork_way(&dx, &dy, &dz);
  int level = fx_near_hypot(dx << 8, dz << 8) >> 8;
  if (level > FORK_LEVEL){
    dy = 0;
    far = level;
  }
  if (reach > far) reach = far;
  /* They begin some steps ahead: right before the eye they would fill the picture. */
  int x = pl.x + look_x * 2 - (look_z >> 1);
  int y = pl.y + pl.eye - 20000;
  int z = pl.z + look_z * 2 + (look_x >> 1);
  for (int i = 0; i < count; ++i) spark_way(x, y, z, pl.x + (dx * reach << FIX_SHIFT) / far, y + (dy * reach << FIX_SHIFT) / far, pl.z + (dz * reach << FIX_SHIFT) / far, heart_lights[fork_which], 40 + i * 7);
}

static void ring_fork(void){
  int dx;
  int dy;
  int dz;
  fork_looks();
  if (fork_which < 0){
    audio_effect(SFX_BELL_0, 60);
    return;
  }
  int far = fork_way(&dx, &dy, &dz);
  audio_effect(SFX_BELL_0 + fork_bells[fork_note(far)], 190);
  fork_lights(7, 18);
  fork_wait = 60;
}

/* In the hand, tick by tick. */
static void fork_ticks(void){
  int dx;
  int dy;
  int dz;
  if (++fork_age >= FORK_AGAIN) fork_looks();
  if (fork_which < 0 || --fork_wait > 0) return;
  int far = fork_way(&dx, &dy, &dz);
  int off = fx_abs((((fx_atan2(dz, dx) - (pl.yaw >> 4)) + 2048) & ANGLE_MASK) - 2048);      /* 0 it lies ahead .. 2048 behind */
  int ahead = 256 - fx_min(off, 1024) / 4;
  if (fx_near_hypot(dx, dz) < 8) ahead = 256;                             /* it is right below, or above */
  fork_wait = fx_clamp(14 + far / 2, 14, 120);
  audio_effect(SFX_DROP_0 + fork_note(far) / 2, 36 + (ahead * ahead >> 9));
  if (ahead > 190) fork_lights(1, 6);
}

/* The right button with something in the hand that is no block. */
static void use(struct Input* in, struct Stack* s){
  int kind = item_info(s->item)->kind;
  if (kind == KIND_FOOD){
    if (!(in->held & IN_PUT) || pl.wait > 0){
      using = 0;
      return;
    }
    using += 1;
    if (using % 9 == 4){
      audio_effect(SFX_DIG_SOFT, 60);
      spark_burst(pl.x + look_x / 2, pl.y + pl.eye - 14000 + look_y / 2, pl.z + look_z / 2, 0x48C, 4, 1400, 0);
    }
    if (using < EAT_TIME) return;
    using = 0;
    if (sand_eat(s->item)) pl.wait = EAT_REST;
    return;
  }
  using = 0;
  if (!(in->pressed & IN_PUT)) return;
  if (s->item == ITEM_GRAIN){
    if (!pl.aim || pl.aim_body >= 0) return;
    int y = pl.aim_y;
    int on = world_get(pl.aim_x, y, pl.aim_z);
    if (on == BLOCK_TUFT){
      y -= 1;
      on = world_get(pl.aim_x, y, pl.aim_z);
    }
    int over = world_get(pl.aim_x, y + 1, pl.aim_z);
    if (!is_soil(on) || (over != BLOCK_AIR && over != BLOCK_TUFT)) return;
    set_block(pl.aim_x, y + 1, pl.aim_z, BLOCK_CROP_YOUNG);
    used(s);
    audio_effect(SFX_PLACE_SOFT, 100);
  } else if (s->item == ITEM_JAR || s->item == ITEM_JAR_WATER || s->item == ITEM_JAR_LAVA) use_jar(s);
  else if (s->item == ITEM_FORK) ring_fork();
  else if (kit_is(s->item)){
    if (kit_put(s->item)) used(s);
  }
  else if (kind == KIND_COAT || kind == KIND_CHARM){
    /* Put it on, and what was worn there comes into the hand. A second charm goes beside the
     * first. */
    int at = kind == KIND_COAT ? WORN_COAT : sb.worn[WORN_CHARM].count && !sb.worn[WORN_CHARM + 1].count ? WORN_CHARM + 1 : WORN_CHARM;
    struct Stack was = sb.worn[at];
    sb.worn[at] = *s;
    *s = was;
    audio_effect(SFX_PLACE_WOOD, 110);
  }
}

int hand_progress(void){ return pl.dig ? pl.dig >> 4 : using * 256 / EAT_TIME; }

/* ---- a tick ---- */

/* E: something that answers where one looks. A heart does from wherever its key is shown. */
static void touch(void){
  if (heart_touched()){
    hands_reach = 1;
    return;
  }
  if (!pl.aim || pl.aim_body >= 0) return;
  int x = pl.aim_x;
  int y = pl.aim_y;
  int z = pl.aim_z;
  int type = world_get(x, y, z);
  int heart_y = y;
  if (!guard_awake() && heart_holds(x, &heart_y, z)){
    guard_touch(x, heart_y, z);
    hands_reach = 1;
  } else if (guard_stone(x, y, z)){
    guard_lay_hand();
    hands_reach = 1;
  } else if (circuit_toggle(x, y, z)) pl.swing = 1;
  else if (type == BLOCK_HELM) body_ask(x, y, z);
  else if (fix_use(x, y, z) || gate_use(x, y, z)) hands_reach = 1;
  else if (type == BLOCK_BUSH || type == BLOCK_CROP_RIPE || type == BLOCK_FLOWERS || type == BLOCK_TOADSTOOL || type == BLOCK_DEWSTONE || type == BLOCK_SEED){
    /* What one can pick needs no digging. */
    take(x, y, z);
    hands_reach = 1;
  }
}

void hand_tick(struct Input* in){
  beast_ride(in);
  player_aim();
  aim_below();
  aim_at_what_stops(in);
  if (pl.wait > 0) pl.wait -= 1;
  if (pl.refused > 0) pl.refused -= 1;
  int builds = build_tick(in);
  if (in->slot) sb.slot = in->slot - 1;
  if (in->scroll) sb.slot = ((sb.slot + in->scroll) % BELT + BELT) % BELT;
  if (pl.aim == 1 && pl.aim_body < 0 && (pl.aim_y < 2 || !hand_time(world_get(pl.aim_x, pl.aim_y, pl.aim_z)))) pl.aim = 2;
  if (fight_tick(in) || builds) pl.dig = 0;
  else dig(in);
  if (in->pressed & IN_USE){
    if (guard_use()) hands_reach = 1;
    else if (!beast_use()) touch();
  }
  if ((in->pressed & IN_PICK) && pl.aim && pl.aim_body < 0) pack_pick(world_get(pl.aim_x, pl.aim_y, pl.aim_z));
  if (builds) return;
  struct Stack* s = pack_hand();
  if (s->count && s->item == ITEM_FORK) fork_ticks();
  if (!s->count) using = 0;
  else if (s->item < 256){
    using = 0;
    if (in->held & IN_PUT) put(in, s);
  } else use(in, s);
}

void hand_draw(struct Frame* f){
  struct Stack* s = pack_hand();
  f->box = (pl.aim == 1 || pl.edge) && !fight_on() && pl.aim_body < 0 && !pl.lost && !pack_open() && !map_open();
  if (f->box && s->count && s->item < 256 && !pl.edge) f->box = 2 + pl.aim_face;
  f->box_x = pl.aim_x + (pl.edge ? dir_x[pl.aim_face] : 0);
  f->box_y = pl.aim_y;
  f->box_z = pl.aim_z + (pl.edge ? dir_z[pl.aim_face] : 0);
}
