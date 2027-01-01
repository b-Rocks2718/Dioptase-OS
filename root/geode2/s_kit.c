/* Things that are put down whole (s_kit.h): a raft, a small ship that flies, and two
 * machines for whoever wants to see what plates, wires and fans are good for. Every one
 * is a drawing of letters below, layer by layer from the ground up, its front row first; it is
 * turned so that this looks to the player. Raft and ship are bodies from the start (body.h);
 * a machine is built out of blocks like anything else and can be taken apart. */
#include "game.h"
#include "sand.h"
#include "body.h"
#include "s_kit.h"
#include "s_build.h"

/* What the letters mean; '.' nothing, and what is there stays. In a machine ' ' makes room. */
struct Letter {
  char letter;
  unsigned char block;
  unsigned char dir;                 /* where a fan looks */
};
#define LETTERS 15
static struct Letter letters[LETTERS] = {
  {'P', BLOCK_PLANKS, 0}, {'l', BLOCK_LOG, 0}, {'B', BLOCK_STONEBRICK, 0}, {'C', BLOCK_CHECKER, 0}, {'G', BLOCK_GATE, 0}, {'_', BLOCK_PLATE, 0},
  {'w', BLOCK_WIRE, 0}, {'^', BLOCK_FAN, DIR_UP}, {'g', BLOCK_GLASS, 0}, {'b', BLOCK_BEAM, 0}, {'R', BLOCK_ROPEWORK, 0}, {'L', BLOCK_LANTERN, 0},
  {'H', BLOCK_HELM, 0}, {'F', BLOCK_FLOAT, 0}, {'t', BLOCK_LATTICE, 0}};

struct Kit {
  short item;
  short w;
  short d;
  short h;
  short body;                        /* 1: it moves */
  short deep;                        /* so many layers lie in the ground */
};

static char* raft_rows[8] = {
  "PPPP", "PPPP", "PPPP", "PPPP",
  "....", ".H..", "....", "...."};
static char* ship_rows[24] = {
  ".....", ".F.F.", ".....", ".F.F.", ".....", ".F.F.", ".....", ".....",
  "..P..", ".PPP.", "PPPPP", "PPPPP", "PPPPP", "PPPPP", "PPPPP", ".PPP.",
  "..L..", ".....", "t...t", "t.H.t", "t...t", "t...t", ".....", ".F.F."};
/* Two plates on each side of a gate, all joined by the wire under it. */
static char* door_rows[15] = {
  "CC__CC", "BBwwBB", "CC__CC",
  "      ", "BBGGBB", "      ",
  "      ", "BBGGBB", "      ",
  "      ", "BBBBBB", "      ",
  "      ", "L    L", "      "};
/* A fan under a shaft of glass blows whoever steps in up to the landing. */
static char* lift_rows[36] = {
  "bPb", "P^P", "bPb",
  "b b", "g g", "bgb",
  "b b", "g g", "bgb",
  "bgb", "g g", "bgb",
  "bgb", "g g", "bgb",
  "bgb", "g g", "bgb",
  "bgb", "g g", "bgb",
  "bgb", "g g", "bgb",
  "bgb", "g g", "bgb",
  "bPb", "P P", "bPb",
  "L L", "   ", "L L",
  "   ", "   ", "   "};
#define KITS 4
static struct Kit kits[KITS] = {
  {ITEM_RAFT, 4, 4, 2, 1, 0}, {ITEM_SHIP, 5, 8, 3, 1, 0}, {ITEM_KIT_DOOR, 6, 3, 5, 0, 1}, {ITEM_KIT_LIFT, 3, 3, 12, 0, 1}};

/* Its drawing: h * d rows. */
static char** rows_of(struct Kit* k){
  return k->item == ITEM_RAFT ? raft_rows : k->item == ITEM_SHIP ? ship_rows : k->item == ITEM_KIT_DOOR ? door_rows : lift_rows;
}

static struct Kit* kit_of(int item){
  for (int i = 0; i < KITS; ++i) if (kits[i].item == item) return &kits[i];
  return NULL;
}
int kit_is(int item){ return kit_of(item) != NULL; }

/* The block of a letter, and its direction; -1: nothing, as it is. */
static int block_of(char c, int* dir){
  *dir = DIR_UP;
  if (c == ' ') return BLOCK_AIR;
  for (int i = 0; i < LETTERS; ++i) if (letters[i].letter == c){
    *dir = letters[i].dir;
    return letters[i].block;
  }
  return -1;
}

/* How the box of a kit lies in the world: which way "away from the player" is, 0 +x, 1 -x,
 * 2 +z, 3 -z; its corner and its size. For a raft the water one looks at. */
struct Lie {
  int away;
  int x;
  int y;
  int z;
  int w;                             /* along x and z */
  int d;
};
static int lies(struct Kit* k, struct Lie* l){
  int wet = k->item == ITEM_RAFT;
  if (!ray_cast(pl.x, pl.y + pl.eye, pl.z, look_x, look_y, look_z, 9, wet)) return 0;
  if (wet && world_get(ray_x, ray_y, ray_z) != BLOCK_WATER) return 0;
  l->away = fx_abs(look_x) > fx_abs(look_z) ? look_x < 0 : 2 + (look_z < 0);
  l->w = l->away < 2 ? k->d : k->w;
  l->d = l->away < 2 ? k->w : k->d;
  l->x = ray_x - l->w / 2;
  l->z = ray_z - l->d / 2;
  l->y = wet ? ray_y : ray_y + 1 - k->deep;
  /* It begins where one looks and lies behind that. */
  if (l->away == 0) l->x = ray_x;
  if (l->away == 1) l->x = ray_x - l->w + 1;
  if (l->away == 2) l->z = ray_z;
  if (l->away == 3) l->z = ray_z - l->d + 1;
  return l->x > 1 && l->z > 1 && l->x + l->w < WORLD_W - 1 && l->z + l->d < WORLD_W - 1 && l->y > 2 && l->y + k->h < WORLD_H - 3;
}

/* The letter that belongs to a place (x, y, z) of the box as it lies. The rows are drawn from
 * the front to the back, as one would walk in. */
static char letter_at(struct Kit* k, struct Lie* l, int x, int y, int z){
  int far = l->away == 0 ? x : l->away == 1 ? l->w - 1 - x : l->away == 2 ? z : l->d - 1 - z;
  int side = l->away == 0 ? z : l->away == 1 ? l->d - 1 - z : l->away == 2 ? l->w - 1 - x : x;
  return rows_of(k)[y * k->d + far][side];
}

/* Is there room for a machine: over the ground nothing but air and what gives way, and in the ground
 * nothing that somebody has set into it? */
static int room_for(struct Kit* k, struct Lie* l){
  for (int y = 0; y < k->h; ++y) for (int z = 0; z < l->d; ++z) for (int x = 0; x < l->w; ++x){
    int there = world_get(l->x + x, l->y + y, l->z + z);
    if (there == BLOCK_AIR || there == BLOCK_TUFT || there == BLOCK_FLOWERS) continue;
    if (y >= k->deep || (g_blocks[there].flags & (BF_SHAPE | BF_PART))) return 0;
  }
  int px = pl.x >> FIX_SHIFT;
  int pz = pl.z >> FIX_SHIFT;
  return px < l->x || pz < l->z || px >= l->x + l->w || pz >= l->z + l->d;
}

int kit_put(int item){
  struct Kit* k = kit_of(item);
  struct Lie l;
  int dir;
  if (!k || !lies(k, &l) || (!k->body && !room_for(k, &l))){
    pl.refused = 20;
    return 0;
  }
  if (k->body){
    int which = body_new(l.w, k->h, l.d);
    if (which < 0){
      pl.refused = 20;
      return 0;
    }
    for (int y = 0; y < k->h; ++y) for (int z = 0; z < l.d; ++z) for (int x = 0; x < l.w; ++x){
      int block = block_of(letter_at(k, &l, x, y, z), &dir);
      if (block > 0) BODY_AT(&bodies[which], x, y, z) = (unsigned char)block;
    }
    /* A ship hangs a little over the ground. */
    if (!body_ready(which, (l.x << FIX_SHIFT) + l.w * FIX_HALF, (l.y << FIX_SHIFT) + (item == ITEM_SHIP ? FIX_HALF : 20000), (l.z << FIX_SHIFT) + l.d * FIX_HALF)){
      pl.refused = 20;
      return 0;
    }
  } else {
    edit_begin();
    for (int y = 0; y < k->h; ++y) for (int z = 0; z < l.d; ++z) for (int x = 0; x < l.w; ++x){
      int block = block_of(letter_at(k, &l, x, y, z), &dir);
      if (block < 0 || (y < k->deep && !block)) continue;
      circuit_look(dir);
      set_block(l.x + x, l.y + y, l.z + z, block);
    }
    circuit_look(DIR_UP);
    edit_end();
  }
  audio_effect(SFX_PLACE_WOOD, 200);
  audio_effect(SFX_MENU_PICK, 120);
  return 1;
}

void kit_draw(struct Frame* f){
  struct Kit* k = pack_hand()->count ? kit_of(pack_hand()->item) : NULL;
  struct Lie l;
  if (!k || !lies(k, &l)) return;
  build_frame(f, l.x, l.y, l.z, l.w, k->h, l.d, k->body || room_for(k, &l) ? 0x8EF : 0x44F);
}
