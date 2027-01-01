/* What people have left on the Surface (terra_in.h).
 *
 * Sites lie in three nets: something small in most squares of 120 blocks, something large that
 * one sees from afar in most of 350, a sleeping gate in each of 500. A site looks for its place
 * among some that the dice offer: level and dry for a tower, the floor of the sea for a temple,
 * a river for a bridge, a high slope for a ship that came down.
 *
 * Each is built from parts in a frame of its own (u across, v along, turned by quarters), and
 * then weather has been at it: walls are broken off along a noise, so that what is left stands
 * on what is below it, and moss sits where it is wet. */
#include "game.h"
#include "sand.h"
#include "terra_in.h"

#define NETS 3
#define NET_SMALL 0
#define NET_LARGE 1
#define NET_GATE 2
static short net_size[NETS] = {120, 350, 500};   /* in the Hollow gates are closer together: site_begin */
static short net_reach[NETS] = {9, 28, 7};
/* Kinds that are no PLACE_* of their own. */
#define SITE_BRIDGE 20
#define SITE_WALL 21
#define SITE_WELL 22
#define SITE_CIRCLE 23
#define SITE_HUT 24
#define SITE_LAMP 25
#define SITE_BOAT 26

struct Site {
  int net;
  int cx;
  int cz;
  int full;
  int kind;                          /* -1: there is none */
  int X;
  int y;                             /* the first air over its floor */
  int Z;
  int turn;
  unsigned dice;
};
#define SITE_SLOTS 64                /* for each net */
#define SITES_ALL 192
static struct Site sites[SITES_ALL];

void site_begin(void){
  net_size[NET_GATE] = terra_realm == SB_HOLLOW ? 320 : 500;
  for (int i = 0; i < SITES_ALL; ++i) sites[i].full = 0;
}

/* ---- where they are ---- */

/* The biome of a place, by its nearest point. */
static int land_kind(struct Point* p){ return land_at(p->land_x[0], p->land_z[0])->biome; }

/* How uneven the ground is around a place, at points so far from it. */
static int uneven(int X, int Z, int r){
  int h = map_rough(X, Z);
  int out = 0;
  for (int i = 0; i < 4; ++i) out = fx_max(out, fx_abs(map_rough(X + (i == 0 ? r : i == 1 ? -r : 0), Z + (i == 2 ? r : i == 3 ? -r : 0)) - h));
  return out;
}

/* Look for a river east or west, or south, of a place: the middle of its bed and which way the
 * bridge goes. */
static int find_river(struct Site* s){
  for (int way = 0; way < 2; ++way){
    int before = 0;
    for (int d = 0; d <= 96; d += 8){
      int X = s->X + (way ? 0 : d);
      int Z = s->Z + (way ? d : 0);
      struct Point* p = point_at(X >> 3, Z >> 3);
      if (p->coast < 1400) break;
      int r = p->river;
      if (d && (r < 0) != (before < 0) && fx_abs(r) + fx_abs(before) < 300){
        /* It has to cross it, not to follow it. */
        if (fx_abs(r) + fx_abs(before) < 80) break;
        int from = -1;
        int to = -1;
        for (int k = -18; k <= 14; ++k){
          if (map_height(X + (way ? 0 : k), Z + (way ? k : 0)) >= TERRA_SEA) continue;
          if (from == -1) from = k + 100;
          to = k + 100;
        }
        if (from < 0 || to - from > 12) break;
        int mid = (from + to) / 2 - 100;
        s->X = X + (way ? 0 : mid);
        s->Z = Z + (way ? mid : 0);
        if (map_height(s->X + (way ? 0 : 13), s->Z + (way ? 13 : 0)) > 62 || map_height(s->X - (way ? 0 : 13), s->Z - (way ? 13 : 0)) > 62) break;
        s->turn = way;
        s->y = TERRA_SEA;
        return 1;
      }
      before = r;
    }
  }
  return 0;
}

/* What a place is good for; -1: nothing. */
static int kind_for(struct Site* s, unsigned d){
  struct Point here_at = *point_at((s->X + 4) >> 3, (s->Z + 4) >> 3);
  struct Point* p = &here_at;        /* a copy: what follows looks at many others */
  int biome = land_kind(p);
  int h = map_rough(s->X, s->Z);
  int dry = p->coast > 520 && fx_abs(p->river) > (s->net == NET_LARGE ? 560 : 300) && h > sea_top + 1 && !cave_mouth(s->X, s->Z);
  if (terra_realm == SB_HOLLOW){
    /* Its houses are in the city; elsewhere there are gates, and camps of those who came before. */
    if (!dry || hollow_pillar(s->X, s->Z, 9) || uneven(s->X, s->Z, 8) > 4 || quad_at(s->X >> 3, s->Z >> 3)->roof[(s->X & 7) + (s->Z & 7) * 8] < h + 14) return -1;
    if (biome == BIOME_OLD_CITY && s->net != NET_GATE) return -1;
    return s->net == NET_GATE ? PLACE_GATE : s->net == NET_LARGE ? PLACE_TOWER : (int)(d >> 4 & 15) < 9 ? PLACE_CAMP : (d >> 4 & 1) ? SITE_CIRCLE : SITE_LAMP;
  }
  if (s->net == NET_GATE) return dry && biome != BIOME_MIRE && uneven(s->X, s->Z, 8) <= 3 ? PLACE_GATE : -1;
  if (s->net == NET_SMALL){
    if (p->coast > 40 && p->coast < 200 && h >= TERRA_SEA && h < TERRA_SEA + 3) return SITE_BOAT;
    if (!dry || uneven(s->X, s->Z, 8) > 3 || biome == BIOME_BLOSSOM && (d & 1)) return -1;
    int n = (int)(d >> 4 & 15);
    if (biome == BIOME_MIRE || biome == BIOME_ASHLANDS || biome == BIOME_SHARDLANDS) return n < 7 ? SITE_CIRCLE : n < 11 ? PLACE_CAMP : SITE_LAMP;
    return n < 3 ? SITE_WALL : n < 5 ? SITE_WELL : n < 7 ? SITE_CIRCLE : n < 11 ? PLACE_CAMP : n < 14 ? SITE_HUT : SITE_LAMP;
  }
  if (p->coast < -250) return h > 22 && h < 43 && uneven(s->X, s->Z, 10) < 5 ? PLACE_TEMPLE : -1;
  if (h > 66 && (biome == BIOME_WHITE_CROWN || biome == BIOME_PINEFELL)) return PLACE_WRECK;
  if (!dry || biome == BIOME_MIRE || uneven(s->X, s->Z, 8) > 5) return -1;
  int n = (int)(d >> 4 & 15);
  if (biome == BIOME_ASHLANDS && n > 9 || biome == BIOME_DUNES && n == 15) return PLACE_WRECK;
  return n < 6 ? PLACE_TOWER : n < 12 ? PLACE_HALL : PLACE_WORKSHOP;
}

/* The site in a cell of a net. */
static struct Site* site_at(int net, int cx, int cz){
  struct Site* s = &sites[net * SITE_SLOTS + ((cx & 7) | (cz & 7) << 3)];
  if (s->full && s->cx == cx && s->cz == cz) return s;
  int size = net_size[net];
  struct Site n;
  n.net = net;
  n.cx = cx;
  n.cz = cz;
  n.full = 1;
  n.kind = -1;
  n.dice = place_dice(cx, cz, 160 + net);
  n.X = 0;
  n.y = 0;
  n.Z = 0;
  n.turn = 0;
  /* One in three of the large ones would be a bridge, if there is a river. */
  int river = terra_realm == SB_SURFACE && net == NET_LARGE && (n.dice >> 12 & 3) < 2 ? 5 : 0;
  int tries = net == NET_SMALL ? 3 : river + 5;
  for (int i = 0; i < tries && n.kind < 0 && (n.dice & 7) != 7; ++i){
    unsigned d = place_dice(cx * 8 + i, cz, 170 + net);
    int room = size - 40;
    n.X = cx * size + 20 + (int)((d & 1023) * (unsigned)room >> 10);
    n.Z = cz * size + 20 + (int)((d >> 10 & 1023) * (unsigned)room >> 10);
    n.turn = (int)(d >> 20 & 3);
    n.y = map_rough(n.X, n.Z);
    n.kind = i >= river ? kind_for(&n, d >> 22 ^ n.dice >> 9) : find_river(&n) ? SITE_BRIDGE : -1;
    /* The small ones keep away from the large ones, and a gate does. */
    if (n.kind >= 0 && net != NET_LARGE) for (int k = 0; k < 4 && n.kind >= 0; ++k) for (int o = NET_LARGE; o <= (net == NET_SMALL ? NET_GATE : NET_LARGE); ++o){
      struct Site* l = site_at(o, floor_div(n.X + (k & 1 ? 40 : -40), net_size[o]), floor_div(n.Z + (k & 2 ? 40 : -40), net_size[o]));
      if (l->kind >= 0 && fx_max(fx_abs(l->X - n.X), fx_abs(l->Z - n.Z)) < 40) n.kind = -1;
    }
  }
  if (n.kind >= 0 && n.kind != SITE_BRIDGE) n.y = map_height(n.X, n.Z);
  *s = n;
  return s;
}

/* The site whose ground a place is on, with so much room around it; NULL if there is none. */
static struct Site* site_near(int X, int Z, int room){
  for (int net = 0; net < NETS; ++net){
    int reach = net_reach[net] + room;
    for (int k = 0; k < 4; ++k){
      int cx = floor_div(X + (k & 1 ? reach : -reach), net_size[net]);
      int cz = floor_div(Z + (k & 2 ? reach : -reach), net_size[net]);
      struct Site* s = site_at(net, cx, cz);
      if (s->kind < 0) continue;
      int away = fx_max(fx_abs(X - s->X), fx_abs(Z - s->Z));
      int wide = s->kind == PLACE_TOWER ? 6 : s->kind == PLACE_HALL ? 24 : s->kind == PLACE_WORKSHOP || s->kind == PLACE_TEMPLE || s->kind == PLACE_WRECK ? 10 : s->kind == SITE_BRIDGE ? 14 : s->kind == SITE_LAMP ? 2 : 6;
      if (away <= wide + room) return s;
    }
  }
  return 0;
}

int site_stands(int X, int Z, int room){
  struct Site* s = site_near(X, Z, room);
  if (!s) return 0;
  /* Over a hall in the ground trees may stand, but not at its door. */
  if (s->kind == PLACE_HALL) return fx_max(fx_abs(X - s->X), fx_abs(Z - s->Z)) < 27 && fx_abs(s->turn & 1 ? Z - s->Z : X - s->X) < 5;
  return 1;
}

static int place_of(struct Site* s){ return s->kind == PLACE_CAMP || s->kind <= PLACE_WRECK ? s->kind : PLACE_SMALL; }

int site_place(int X, int y, int Z){
  struct Site* s = site_near(X, Z, 1);
  return s && y > 0 ? place_of(s) : -1;
}

/* The nearest of a kind within `most` blocks. */
int site_nearest(int kind, int X, int Z, int most, int* out){
  int net = kind == PLACE_GATE ? NET_GATE : kind == PLACE_CAMP || kind == PLACE_SMALL ? NET_SMALL : NET_LARGE;
  int size = net_size[net];
  int best = most + 1;
  for (int cz = floor_div(Z - most, size); cz <= floor_div(Z + most, size); ++cz) for (int cx = floor_div(X - most, size); cx <= floor_div(X + most, size); ++cx){
    struct Site* s = site_at(net, cx, cz);
    if (s->kind < 0 || (kind > PLACE_SMALL ? s->kind : place_of(s)) != kind) continue;
    int d = fx_near_hypot(s->X - X, s->Z - Z);
    if (d >= best) continue;
    best = d;
    out[0] = s->X;
    out[1] = s->y;
    out[2] = s->Z;
  }
  return best <= most;
}

/* ---- parts ---- */

static struct Site* here;            /* what is being built */
static int wet;                      /* of 256 bricks so many have moss */

/* From the frame of the site to the world. */
static int to_X(int u, int v){ return here->X + (here->turn == 0 ? u : here->turn == 1 ? -v : here->turn == 2 ? -u : v); }
static int to_Z(int u, int v){ return here->Z + (here->turn == 0 ? v : here->turn == 1 ? u : here->turn == 2 ? -v : -u); }

/* A block of the building; bricks are not all alike. */
static void part(int u, int y, int v, int type){
  int X = to_X(u, v);
  int Z = to_Z(u, v);
  if (!draws_near(X, Z, 0)) return;
  if (type == BLOCK_OLD_BRICK){
    int n = (int)(place_dice(X + y * 57, Z, 180) & 255);
    if (n < wet) type = BLOCK_MOSSBRICK;
    else if (n > 252) type = BLOCK_OLD_CARVED;
  }
  draw_set(X, y, Z, type);
}

/* How much is broken off a wall that was so high, at a place of it. */
static int left_of(int u, int v, int high, int wear){
  int X = to_X(u, v);
  int Z = to_Z(u, v);
  int n = NOISE_A(X, Z, WAVE(9), 181) + (int)(place_dice(X, Z, 182) & 31) + 90;
  if (n < 0) n = 0;
  return high - (n * wear >> 7);
}

/* A wall in one column: from the ground up to where it is broken off. */
static void wall(int u, int v, int y, int high, int wear, int type){
  int X = to_X(u, v);
  int Z = to_Z(u, v);
  if (!draws_near(X, Z, 0)) return;
  int top = y + left_of(u, v, high, wear);
  for (int k = fx_min(ground_at(X, Z), y) - 1; k < top; ++k) part(u, k, v, type);
}

/* A floor with its foundation, and nothing over it for so many blocks. */
static void ground_floor(int u0, int v0, int u1, int v1, int y, int clear, int type, int other){
  for (int v = v0; v <= v1; ++v) for (int u = u0; u <= u1; ++u){
    int X = to_X(u, v);
    int Z = to_Z(u, v);
    if (!draws_near(X, Z, 0)) continue;
    for (int k = fx_min(ground_at(X, Z), y - 1) - 1; k < y - 1; ++k) part(u, k, v, BLOCK_OLD_BRICK);
    part(u, y - 1, v, (place_dice(X, Z, 183) & 7) < 2 ? other : type);
    for (int k = y; k < y + clear; ++k) part(u, k, v, BLOCK_AIR);
  }
}

/* What grows on the land here, to take over a floor again. */
static int soil_here(void){
  int b = land_of(here->X, here->Z)->biome;
  if (terra_realm == SB_HOLLOW) return b == BIOME_GLOW_FOREST ? BLOCK_HOLLOWMOSS : b == BIOME_EMBER_COAST ? BLOCK_SOOT : b == BIOME_BELL_CANYON ? BLOCK_VIOLETROCK : b == BIOME_BONE_PLAIN ? BLOCK_ASH : b == BIOME_FROST_GROTTO ? BLOCK_SNOW : BLOCK_HOLLOWBRICK;
  return b == BIOME_DUNES ? BLOCK_DUNE : b == BIOME_REDSTEPS ? BLOCK_AMBERGRASS : b == BIOME_WHITE_CROWN ? BLOCK_SNOW : b == BIOME_ASHLANDS ? BLOCK_SOOT :
         b == BIOME_PINEFELL ? BLOCK_NEEDLES : b == BIOME_CAPWOOD || b == BIOME_MIRE || b == BIOME_BROADWOOD ? BLOCK_MOSS : b == BIOME_BLOSSOM ? BLOCK_PETALGRASS : b == BIOME_SHARDLANDS ? BLOCK_VIOLETROCK : BLOCK_GRASS;
}

/* ---- large ones ---- */

/* The way round inside a square tower, beginning beside its door: step k of 24. */
static void round_way(int k, int* u, int* v){
  k = (k + 4) % 24;                  /* 0 is the corner u = -3, v = 3 */
  if (k < 6){ *u = -3 + k; *v = 3; }
  else if (k < 12){ *u = 3; *v = 9 - k; }
  else if (k < 18){ *u = 15 - k; *v = -3; }
  else { *u = -3; *v = k - 21; }
}

static void build_tower(void){
  int y = here->y;
  int high = 14 + roll(8);
  int broken = roll(3) == 0;
  int lamp = roll(4) != 0;
  ground_floor(-4, -4, 4, 4, y, high + 3, BLOCK_OLD_TILE, BLOCK_MOSSBRICK);
  for (int v = -4; v <= 4; ++v) for (int u = -4; u <= 4; ++u){
    if (fx_abs(u) != 4 && fx_abs(v) != 4) continue;
    int corner = fx_abs(u) == 4 && fx_abs(v) == 4;
    int up = broken ? high - fx_max(0, (u + v) + 3) * 2 : high + 1;
    wall(u, v, y, up + (((u + v) & 1) && !broken ? 1 : 0), broken ? 3 : 0, corner ? BLOCK_OLD_PILLAR : BLOCK_OLD_BRICK);
    if (!corner) for (int k = 5; k < up - 2; k += 6) part(u, y + k, v, BLOCK_OLD_CARVED);
    if ((u == 0 || v == 0) && v != 4) for (int k = 8; k < up - 2; k += 6){
      part(u, y + k, v, BLOCK_AIR);
      part(u, y + k + 1, v, BLOCK_AIR);
    }
  }
  /* The door, and the steps along the walls, each on a bracket of its own. */
  for (int k = 0; k < 3; ++k) for (int u = -1; u <= 0; ++u) part(u, y + k, 4, BLOCK_AIR);
  int u;
  int v;
  int last = broken ? high / 2 : high;
  for (int k = 0; k < last; ++k){
    round_way(k, &u, &v);
    part(u, y + k, v, k % 5 == 4 ? BLOCK_OLD_CARVED : BLOCK_OLD_SLAB);
  }
  if (broken){
    round_way(last - 1, &u, &v);
    part(-1, y, -2, BLOCK_CHEST);
    part(2, y, 0, BLOCK_URN);
    return;
  }
  /* The platform, open over the last steps. */
  for (v = -3; v <= 3; ++v) for (u = -3; u <= 3; ++u) part(u, y + high - 1, v, ((u ^ v) & 1) ? BLOCK_OLD_TILE : BLOCK_OLD_SLAB);
  for (int k = high - 4; k < high; ++k){
    round_way(k, &u, &v);
    part(u, y + high - 1, v, k == high - 1 ? BLOCK_OLD_SLAB : BLOCK_AIR);
  }
  part(1, y + high, 1, BLOCK_CHEST);
  if (lamp){
    part(0, y + high, 0, BLOCK_OLD_PILLAR);
    part(0, y + high + 1, 0, BLOCK_OLD_PILLAR);
    part(0, y + high + 2, 0, BLOCK_LANTERN);
  }
}

/* It stood on dry land once. What is left has the sea in it. */
static void build_temple(void){
  int y = here->y + 1;
  static short corals[4] = {BLOCK_CORAL_RED, BLOCK_CORAL_GOLD, BLOCK_CORAL_BLUE, BLOCK_CORAL_VIOLET};
  for (int v = -8; v <= 8; ++v) for (int u = -6; u <= 6; ++u){
    int X = to_X(u, v);
    int Z = to_Z(u, v);
    if (!draws_near(X, Z, 0)) continue;
    unsigned d = place_dice(X, Z, 184);
    int rim = fx_abs(u) == 6 || fx_abs(v) == 8;
    for (int k = fx_min(ground_at(X, Z), y - 1) - 1; k < y; ++k) if (!rim || k < y - 1) part(u, k, v, BLOCK_OLD_BRICK);
    if (!rim) part(u, y - 1, v, (d & 7) == 0 ? BLOCK_SEABED : ((u ^ v) & 1) ? BLOCK_OLD_TILE : BLOCK_TIDESTONE);
    for (int k = y; k < TERRA_SEA; ++k) part(u, k, v, BLOCK_WATER);
    if ((d >> 8 & 15) == 0 && !rim) part(u, y, v, corals[d >> 12 & 3]);
  }
  /* Pillars around, some with their beams. */
  int full = 6 + roll(3);
  for (int v = -7; v <= 7; ++v) for (int u = -5; u <= 5; ++u){
    int edge = fx_abs(u) == 5 || fx_abs(v) == 7;
    if (!edge) continue;
    int left = left_of(u, v, full, 4);
    int post = (u == 5 || u == -5 ? v + 7 : u + 5) % 3 == 0 || fx_abs(u) == 5 && fx_abs(v) == 7;
    if (post) for (int k = 0; k < fx_max(left, 1); ++k) part(u, y + k, v, k == full - 1 ? BLOCK_OLD_CARVED : BLOCK_OLD_PILLAR);
    else if (left >= full - 1){
      /* A beam only where both its pillars still carry it. */
      int a = (u == 5 || u == -5 ? v + 7 : u + 5) % 3;
      int across = u == 5 || u == -5;
      if (left_of(across ? u : u - a, across ? v - a : v, full, 4) >= full && left_of(across ? u : u + 3 - a, across ? v + 3 - a : v, full, 4) >= full) part(u, y + full - 1, v, BLOCK_OLD_SLAB);
    }
  }
  /* The cell in the middle, with its door to the front. */
  for (int v = -3; v <= 3; ++v) for (int u = -3; u <= 3; ++u) if ((fx_abs(u) == 3 || fx_abs(v) == 3) && !(v == 3 && fx_abs(u) < 2)) wall(u, v, y, 5, 2, BLOCK_OLD_BRICK);
  for (int u = -1; u <= 1; ++u) part(u, y, -2, BLOCK_OLD_CARVED);
  part(0, y + 1, -2, BLOCK_CHEST);
  part(-2, y, -2, BLOCK_LAMP_BLUE);
  part(2, y, -2, BLOCK_LAMP_BLUE);
}

/* An arch of old stone over a river, wide enough for two. */
static void build_bridge(void){
  int half = 15;
  int hole = roll(9) - 4;
  int whole = roll(3);
  for (int u = -half; u <= half; ++u){
    int deck = TERRA_SEA + 4 - u * u / 45 - (fx_abs(u) > 11 ? fx_abs(u) - 11 : 0);
    int under = fx_abs(u) < 7 ? deck - 2 - (u * u) / 14 : 0;
    for (int v = -2; v <= 2; ++v){
      int X = to_X(u, v);
      int Z = to_Z(u, v);
      if (!draws_near(X, Z, 0)) continue;
      int g = ground_at(X, Z);
      if (deck < g - 1) continue;
      int rim = fx_abs(v) == 2;
      /* A bite is out of its side. */
      if (!whole && v > 0 && fx_abs(u - hole) < 3 - v / 2) continue;
      for (int k = fx_max(g - 1, under); k < deck; ++k) part(u, k, v, BLOCK_OLD_BRICK);
      part(u, deck, v, rim ? BLOCK_OLD_SLAB : (place_dice(X, Z, 185) & 3) ? BLOCK_OLD_TILE : BLOCK_PATH);
      if (rim){
        if (u % 5 == 0){
          part(u, deck + 1, v, BLOCK_OLD_PILLAR);
          part(u, deck + 2, v, u == 0 || u % 10 == 0 ? BLOCK_OLD_CARVED : BLOCK_OLD_SLAB);
        } else if (left_of(u, v, 2, 2) > 0) part(u, deck + 1, v, BLOCK_OLD_BRICK);
      }
    }
  }
}

/* A box of the hall in the ground: first its walls, then what is hollow. */
static void box(int pass, int u0, int v0, int u1, int v1, int y, int high){
  for (int v = v0 - 1; v <= v1 + 1; ++v) for (int u = u0 - 1; u <= u1 + 1; ++u){
    if (!draws_near(to_X(u, v), to_Z(u, v), 0)) continue;
    int in = u >= u0 && u <= u1 && v >= v0 && v <= v1;
    if (pass == 0) for (int k = y - 1; k <= y + high; ++k) part(u, k, v, k == y - 1 ? ((u ^ v) & 1 ? BLOCK_OLD_TILE : BLOCK_DEEP_BRICK) : BLOCK_OLD_BRICK);
    else if (in) for (int k = y; k < y + high; ++k) part(u, k, v, BLOCK_AIR);
  }
}

#define HALL_DEEP 13
static void build_hall(void){
  int f = here->y - HALL_DEEP;
  int rooms = 1 + roll(7);           /* bits: to the right, to the left, behind */
  int s;
  for (int pass = 0; pass < 2; ++pass){
    box(pass, -5, -5, 5, 5, f, 6);
    if (rooms & 1){ box(pass, 6, -1, 9, 1, f, 3); box(pass, 10, -4, 18, 4, f, 5); }
    if (rooms & 2){ box(pass, -9, -1, -6, 1, f, 3); box(pass, -18, -4, -10, 4, f, 5); }
    if (rooms & 4){ box(pass, -1, -9, 1, -6, f, 3); box(pass, -4, -18, 4, -10, f, 5); }
    /* The stairs up to the day. */
    for (s = 0; s < 21; ++s){
      int v = 6 + s;
      int g = map_height(to_X(0, v), to_Z(0, v));
      if (f + s >= g) break;
      for (int u = -2; u <= 2; ++u){
        int open = u > -2 && u < 2;
        int ceil = f + s + 4;
        if (pass == 0) for (int k = f + s - 2; k <= ceil; ++k){
          if (k < ground_at(to_X(u, v), to_Z(u, v))) part(u, k, v, k == f + s - 1 && open ? BLOCK_OLD_SLAB : BLOCK_OLD_BRICK);
        }
        if (pass == 1 && open) for (int k = f + s; k < ceil + (ceil >= g - 1 ? 3 : 0); ++k) part(u, k, v, BLOCK_AIR);
      }
    }
  }
  /* A doorway stands over the last step. */
  int v = 5 + s;
  int y = f + s;
  for (int u = -2; u <= 2; u += 4) for (int k = -3; k < 4; ++k) part(u, y + k, v, k == 3 ? BLOCK_OLD_CARVED : BLOCK_OLD_PILLAR);
  for (int u = -2; u <= 2; ++u) part(u, y + 4, v, BLOCK_OLD_SLAB);
  part(0, y + 5, v, BLOCK_OLD_CARVED);
  for (int k = 1; k < 5; ++k) for (int u = -2; u <= 2; u += 4) wall(u, v - k, map_height(to_X(u, v - k), to_Z(u, v - k)), 3 - k / 2, 1, BLOCK_OLD_BRICK);
  /* Pillars, and what waits in the rooms. The chest is in the last one. */
  for (int i = 0; i < 4; ++i) for (int k = 0; k < 6; ++k) part(i & 1 ? 3 : -3, f + k, i & 2 ? 3 : -3, k == 0 || k == 5 ? BLOCK_OLD_CARVED : BLOCK_OLD_PILLAR);
  int last = rooms & 4 ? 4 : rooms & 2 ? 2 : 1;
  for (int i = 1; i <= 4; i <<= 1){
    if (!(rooms & i)) continue;
    int cu = i == 1 ? 14 : i == 2 ? -14 : 0;
    int cv = i == 4 ? -14 : 0;
    if (i == last){
      int du = i == 1 ? 3 : i == 2 ? -3 : 0;
      int dv = i == 4 ? -3 : 0;
      part(cu + du, f, cv + dv, BLOCK_CHEST);
      part(cu, f, cv, BLOCK_NEST);
    } else part(cu, f, cv, roll(2) ? BLOCK_NEST : BLOCK_URN);
    for (int k = 0; k < 5; ++k){
      int uu = roll(3);
      int vv = roll(3);
      part(cu + (k & 1 ? 4 - uu : uu - 4), f, cv + (k & 2 ? 4 : -4) - (k & 2 ? vv / 2 : -vv / 2), BLOCK_URN);
    }
    part(cu + 4, f + 4, cv + 4, BLOCK_WEB);
    part(cu - 4, f + 4, cv - 4, BLOCK_WEB);
  }
  part(5, f, -5, BLOCK_URN);
  part(-5, f, -5, BLOCK_URN);
  part(-5, f + 5, 5, BLOCK_WEB);
}

/* Brick walls round a floor of iron, and machines that nobody has switched off. */
static void build_workshop(void){
  int y = here->y;
  ground_floor(-7, -5, 7, 5, y, 7, BLOCK_CONCRETE, BLOCK_GRATING);
  for (int v = -5; v <= 5; ++v) for (int u = -7; u <= 7; ++u){
    if (fx_abs(u) != 7 && fx_abs(v) != 5) continue;
    if (v == 5 && fx_abs(u) < 2) continue;
    int window = (u + v) % 4 == 0 && fx_abs(u) != 7;
    wall(u, v, y, 6, 3, fx_abs(u) == 7 && fx_abs(v) == 5 ? BLOCK_IRON : BLOCK_SOOTBRICK);
    if (window && left_of(u, v, 6, 3) > 4) for (int k = 2; k < 4; ++k) part(u, y + k, v, BLOCK_GLASS);
  }
  for (int u = -5; u <= -2; ++u) for (int k = 0; k < 3; ++k) part(u, y + k, -4, k == 2 && u == -5 ? BLOCK_AIR : u == -3 ? BLOCK_PIPES : BLOCK_GEARWALL);
  /* A chimney, higher than everything else. */
  int high = 9 + roll(6);
  for (int k = 0; k < high; ++k) for (int i = 0; i < 9; ++i) if (i != 4) part(4 + i % 3, y + k, -4 + i / 3, k % 5 == 4 ? BLOCK_RUST : BLOCK_REDBRICK);
  part(5, y, -3, BLOCK_EMBER);
  part(5, y + 1, -3, BLOCK_AIR);
  /* The spark still jumps, the lamps still burn. */
  part(-5, y, 1, BLOCK_SPARK);
  for (int u = -4; u <= 0; ++u) part(u, y, 1, u == -2 ? BLOCK_LAMP : BLOCK_WIRE);
  part(1, y, 1, BLOCK_LAMP);
  part(-5, y, 3, BLOCK_CRATE);
  part(-4, y, 3, BLOCK_CRATE);
  part(-5, y + 1, 3, BLOCK_CRATE);
  part(5, y, 3, BLOCK_CHEST);
  part(3, y, 3, BLOCK_BENCH);
}

/* A ship that flew, on its side. */
static void build_wreck(void){
  int y = here->y + 1;
  int gone = 3 + roll(4);            /* the bow is broken off here */
  for (int v = -9; v <= 9; ++v){
    if (v == gone || v == gone + 1) continue;
    int wide = 3 - (v * v) / 32;
    int lift = v / 4 + (v > gone ? -1 : 0);
    int aside = v > gone ? 2 : 0;
    for (int u = -wide; u <= wide; ++u){
      int edge = fx_abs(u) == wide;
      int k0 = y + lift + fx_abs(u) / 2 + (u > 0);
      int X = to_X(u + aside, v);
      int Z = to_Z(u + aside, v);
      if (!draws_near(X, Z, 0)) continue;
      int g = ground_at(X, Z);
      part(u + aside, k0, v, (v & 3) == 0 ? BLOCK_BEAM : BLOCK_PLANKS);
      if (u == 0) for (int k = fx_min(g, k0) - 1; k < k0; ++k) part(u + aside, k, v, BLOCK_BEAM);
      if (edge) for (int k = 1; k < 3 + (fx_abs(v) > 6); ++k) if (k < 2 || left_of(u, v, 4, 3) > 1) part(u + aside, k0 + k, v, (v & 3) == 0 ? BLOCK_BEAM : BLOCK_PLANKS);
      if (!edge && (v == -4 || v == 0) && u == 1) part(u, k0 + 1, v, BLOCK_FLOAT);
    }
  }
  /* The mast leans, and a rag of its sail still hangs. */
  int mast = 8 + roll(4);
  for (int k = 0; k < mast; ++k) part(k / 3, y + 1 + k, -2, BLOCK_BEAM);
  for (int k = mast - 5; k < mast - 1; ++k) for (int v = 1; v <= 5 - (mast - k) / 2; ++v) part(k / 3, y + 1 + k, -2 + v, left_of(k, v, 3, 2) > 0 || v == 1 ? BLOCK_SAILCLOTH : BLOCK_AIR);
  part(-1, y - 1, -6, BLOCK_CHEST);
  part(1, y - 1, -7, BLOCK_CRATE);
}

/* The ring as s_gate.c wants it, on a floor of slabs, between broken pillars. */
static void build_gate(void){
  int y = here->y;
  int grass = soil_here();
  ground_floor(-5, -3, 5, 3, y + 1, 9, BLOCK_OLD_SLAB, grass);
  for (int v = -4; v <= 4; ++v) for (int u = -6; u <= 6; ++u) if (fx_abs(u) == 6 || fx_abs(v) == 4) if (map_height(to_X(u, v), to_Z(u, v)) <= y) wall(u, v, y - 1, 1, 0, BLOCK_OLD_SLAB);
  for (int k = 0; k < 6; ++k) for (int u = -2; u <= 2; ++u){
    int in = u > -2 && u < 2 && k > 0 && k < 5;
    part(u, y + k, 0, in ? BLOCK_AIR : (u == -2 || u == 2) && (k == 2 || k == 4) ? BLOCK_SOCKET : BLOCK_GATESTONE);
  }
  for (int i = 0; i < 4; ++i){
    int u = i & 1 ? 5 : -5;
    int v = i & 2 ? 3 : -3;
    int high = 2 + roll(5);
    for (int k = 0; k < high; ++k) part(u, y + 1 + k, v, k == high - 1 && high > 4 ? BLOCK_OLD_CARVED : BLOCK_OLD_PILLAR);
  }
  if (roll(3)) part(4, y + 1, -2, BLOCK_CHEST);
  part(-4, y + 1, 2, BLOCK_URN);
  part(-4, y + 1, -1, BLOCK_URN);
}

/* ---- small ones ---- */

static void build_small(void){
  int y = here->y;
  int kind = here->kind;
  int grass = soil_here();
  if (kind == SITE_WALL){
    int len = 4 + roll(4);
    for (int u = -len; u <= len; ++u) wall(u, 0, map_height(to_X(u, 0), to_Z(u, 0)), 4, 4, BLOCK_OLD_BRICK);
    for (int v = 1; v < 5; ++v) wall(-len, v, map_height(to_X(-len, v), to_Z(-len, v)), 4, 4, BLOCK_OLD_BRICK);
    part(-len + 1, map_height(to_X(1 - len, 1), to_Z(1 - len, 1)), 1, BLOCK_URN);
  } else if (kind == SITE_WELL){
    ground_floor(-2, -2, 2, 2, y, 6, BLOCK_OLD_TILE, grass);
    for (int v = -1; v <= 1; ++v) for (int u = -1; u <= 1; ++u){
      int rim = u || v;
      for (int k = y - 9; k < y; ++k) part(u, k, v, rim || k == y - 9 ? BLOCK_OLD_BRICK : BLOCK_WATER);
      if (rim) part(u, y, v, u && v ? BLOCK_OLD_CARVED : BLOCK_OLD_SLAB);
    }
    /* Whoever looks in sees a light down there, and beside it is what somebody has hidden. */
    part(1, y - 8, 0, BLOCK_CHEST);
    part(1, y - 7, 0, BLOCK_LANTERN);
    for (int k = 1; k < 4; ++k){
      part(-1, y + k, 0, BLOCK_BEAM);
      part(1, y + k, 0, BLOCK_BEAM);
    }
    for (int v = -1; v <= 1; ++v) for (int u = -1; u <= 1; ++u) part(u, y + 4, v, BLOCK_ROOF_RED);
  } else if (kind == SITE_CIRCLE){
    int count = 7 + roll(4);
    int r = 5;
    for (int i = 0; i < count; ++i){
      int a = i * 4096 / count;
      int u = (fx_cos(a) >> 8) * r + 128 >> 8;
      int v = (fx_sin(a) >> 8) * r + 128 >> 8;
      int high = 1 + roll(4);
      int g = map_height(to_X(u, v), to_Z(u, v));
      for (int k = -2; k < high; ++k) part(u, g + k, v, (i & 1) ? BLOCK_MOSSROCK : BLOCK_SLATE);
    }
    int g = map_height(to_X(0, 0), to_Z(0, 0));
    part(0, g - 1, 0, BLOCK_OLD_CARVED);
    part(0, g, 0, roll(2) ? BLOCK_DEWSTONE : BLOCK_URN);
  } else if (kind == PLACE_CAMP){
    static short cloth[4] = {BLOCK_CLOTH_RED, BLOCK_CLOTH_BLUE, BLOCK_CLOTH_ORANGE, BLOCK_CLOTH_WHITE};
    int tent = cloth[roll(4)];
    ground_floor(-3, -3, 3, 4, y, 5, BLOCK_PATH, grass);
    /* A tent, a fire and something to sit on. */
    for (int v = -3; v <= 0; ++v){
      for (int k = 0; k < 3; ++k){
        part(-2 + k, y + k, v, tent);
        part(2 - k, y + k, v, tent);
      }
    }
    part(-1, y, -2, BLOCK_CHEST);
    part(0, y, 3, BLOCK_TORCH);
    part(-2, y, 3, BLOCK_LOG);
    part(2, y, 2, BLOCK_LOG);
    part(2, y, 3, BLOCK_LOG);
  } else if (kind == SITE_HUT){
    ground_floor(-3, -3, 3, 3, y, 6, BLOCK_PLANKS, grass);
    for (int v = -3; v <= 3; ++v) for (int u = -3; u <= 3; ++u){
      if (fx_abs(u) != 3 && fx_abs(v) != 3) continue;
      if (u == 0 && v == 3) continue;
      int corner = fx_abs(u) == 3 && fx_abs(v) == 3;
      wall(u, v, y, 4, corner ? 1 : 2, corner ? BLOCK_BEAM : BLOCK_STONEBRICK);
      if (v == 0) part(u, y + 1, v, BLOCK_AIR);
    }
    /* Half of its roof is still up. */
    for (int v = -4; v <= roll(3); ++v) for (int u = -4; u <= 4; ++u) part(u, y + 6 - fx_abs(u) * 3 / 4 + 1, v, BLOCK_THATCH);
    for (int k = 0; k < 6; ++k) part(0, y + k, -3, k == 0 || k > 3 ? BLOCK_BEAM : BLOCK_STONEBRICK);
    part(-2, y, -2, roll(2) ? BLOCK_CHEST : BLOCK_URN);
    part(2, y, -2, BLOCK_BENCH);
    part(2, y, 1, BLOCK_URN);
  } else if (kind == SITE_LAMP){
    /* Somebody still lights it. */
    for (int i = 0; i < 9; ++i) part(i % 3 - 1, y - 1, i / 3 - 1, i == 4 ? BLOCK_OLD_CARVED : BLOCK_PATH);
    part(0, y, 0, BLOCK_LAMP_POST);
  } else if (kind == SITE_BOAT){
    for (int v = -3; v <= 3; ++v) for (int u = -1; u <= 1; ++u){
      int g = map_height(to_X(0, 0), to_Z(0, 0));
      if (fx_abs(v) == 3 && u) continue;
      part(u, g, v, BLOCK_PLANKS);
      if (u || fx_abs(v) == 3) part(u, g + 1, v, BLOCK_BEAM);
    }
    part(3, map_height(to_X(3, 0), to_Z(3, 0)), 0, BLOCK_CRATE);
  }
}

void site_grow(int X0, int Z0){
  int X1 = X0 + TILE_CELLS;
  int Z1 = Z0 + TILE_CELLS;
  for (int net = 0; net < NETS; ++net){
    int size = net_size[net];
    int reach = net_reach[net];
    for (int cz = floor_div(Z0 - reach, size); cz <= floor_div(Z1 + reach, size); ++cz) for (int cx = floor_div(X0 - reach, size); cx <= floor_div(X1 + reach, size); ++cx){
      struct Site* s = site_at(net, cx, cz);
      if (s->kind < 0 || !draws_near(s->X, s->Z, reach)) continue;
      here = s;
      roll_from(s->dice * 1664525u + 1013904223u);
      int biome = land_of(s->X, s->Z)->biome;
      wet = biome == BIOME_DUNES || biome == BIOME_REDSTEPS || biome == BIOME_ASHLANDS || biome == BIOME_WHITE_CROWN ? 6 : biome == BIOME_MIRE || biome == BIOME_BROADWOOD || biome == BIOME_CAPWOOD ? 120 : 60;
      if (s->kind == PLACE_TOWER) build_tower();
      else if (s->kind == PLACE_TEMPLE) build_temple();
      else if (s->kind == SITE_BRIDGE) build_bridge();
      else if (s->kind == PLACE_HALL) build_hall();
      else if (s->kind == PLACE_WORKSHOP) build_workshop();
      else if (s->kind == PLACE_WRECK) build_wreck();
      else if (s->kind == PLACE_GATE) build_gate();
      else build_small();
    }
  }
}
