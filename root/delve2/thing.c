/* Things: everything that stands in a region and answers to signs, blows, steps and names.
 * What kinds there are and what their numbers mean is written in tools/kit/kinds.py.
 *
 * A thing has a place and six numbers in the file of the region, and a struct Item for what
 * it is doing now. Its state (one byte) is remembered when the region is left. Things know
 * one another by names only: what happens to one is told to all whose name is its target. */
#include "../crt/string.h"
#include "game.h"
#include "body.h"
#include "book.h"
#include "figure.h"

struct Item items[THINGS_MAX];
struct PieceAt g_piece[PIECES_MAX];
unsigned char g_style[STYLE_MAX];
unsigned char g_shut[256];

static int count;                    /* things of this region */
static unsigned char holds[THINGS_MAX];  /* ticks for which a door still shows what holds it */

struct Thing* thing_at(int number){ return &g_region.things[number]; }

int thing_of(int kind, int number){
  for (int i = 0; i < count; ++i) if (g_region.things[i].kind == kind && g_region.things[i].p[0] == number) return i;
  return -1;
}

int thing_named(char* name){ return region_thing(name); }

int g_progress;

void thing_state(int number, int state){
  g_progress = g_ticks;
  items[number].state = state;
  st.thing[st.region * THINGS_MAX + number] = (unsigned char)state;
}

/* ---- Pieces ---- */

/* Lift or step the player clear if a newly solid piece overlaps them. */
static void clear_piece(int piece){
  if (piece < 0 || piece >= g_region.head->npiece || pl.dead) return;
  if (g_piece[piece].how == PIECE_AWAY) return;
  struct Piece* p = &g_region.pieces[piece];
  struct PieceAt* at = &g_piece[piece];
  int r = PLAYER_RADIUS;
  int px = (pl.m.x >> 8) - at->x;
  int py = (pl.m.y >> 8) - at->y;
  int pz0 = (player_low() >> 8) - at->z;
  int pz1 = pz0 + pl.m.height;
  if (px + r <= p->lo[0] || px - r >= p->hi[0] || py + r <= p->lo[1] || py - r >= p->hi[1] || pz1 <= p->lo[2] || pz0 >= p->hi[2]) return;
  if (clip_free(pl.m.x, pl.m.y, player_low() + CM(8), PLAYER_RADIUS, pl.m.height - 16, CLIP_WORLD)) return;
  if (!pl.over){
    int top_z = FROM_UNITS(p->hi[2] + at->z) + 1024;
    if (clip_free(pl.m.x, pl.m.y, top_z, PLAYER_RADIUS, PLAYER_LOW, CLIP_WORLD)){
      pl.m.z = top_z;
      pl.m.vz = 0;
      if (!clip_free(pl.m.x, pl.m.y, top_z, PLAYER_RADIUS, PLAYER_HEIGHT, CLIP_WORLD)) pl.crouch = 1;
      return;
    }
  }
  int dx0 = p->lo[0] - r - 8 - px;
  int dx1 = p->hi[0] + r + 8 - px;
  int dy0 = p->lo[1] - r - 8 - py;
  int dy1 = p->hi[1] + r + 8 - py;
  int sx[4] = {dx0, dx1, 0, 0};
  int sy[4] = {0, 0, dy0, dy1};
  int best = -1;
  int best_d = 0x7FFFFFFF;
  for (int k = 0; k < 4; ++k){
    int d = fx_abs(sx[k]) + fx_abs(sy[k]);
    int nx = pl.m.x + FROM_UNITS(sx[k]);
    int ny = pl.m.y + FROM_UNITS(sy[k]);
    if (d < best_d && clip_free(nx, ny, player_low() + CM(8), PLAYER_RADIUS, pl.m.height - 16, CLIP_WORLD)){
      best = k;
      best_d = d;
    }
  }
  if (best >= 0){
    pl.m.x += FROM_UNITS(sx[best]);
    pl.m.y += FROM_UNITS(sy[best]);
    /* The ground there may be a little higher; nobody is left with a foot in it. */
    if (!clip_free(pl.m.x, pl.m.y, player_low(), PLAYER_RADIUS, pl.m.height, CLIP_WORLD)) pl.m.z += CM(8) * player_up();
  }
}

/* Whoever stands on a piece goes with it, without being pushed into walls or ceilings. */
static void carry(int piece, int dx, int dy, int dz){
  if (pl.m.ground && pl.m.on == HIT_PIECE && pl.m.on_what == piece){
    int saved = g_piece[piece].how;
    int from[3];
    int to[3];
    struct Sweep s;
    g_piece[piece].how = PIECE_AWAY;
    from[0] = pl.m.x;
    from[1] = pl.m.y;
    from[2] = pl.m.z * player_up();
    to[0] = pl.m.x + dx;
    to[1] = pl.m.y + dy;
    to[2] = (pl.m.z + dz) * player_up();
    mover_sweep(&pl.m, &s, from, to, PLAYER_RADIUS, 0, pl.m.height, CLIP_WORLD);
    g_piece[piece].how = saved;
    pl.m.x = s.x;
    pl.m.y = s.y;
    pl.m.z = s.z * player_up();
  }
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    if (!b->kind || !b->m.ground || b->m.on != HIT_PIECE || b->m.on_what != piece) continue;
    b->m.x += dx;
    b->m.y += dy;
    b->m.z += dz;
  }
  for (int i = 0; i < LOOSE_MAX; ++i){
    /* What lies on it is not asked every tick what it stands on: its place tells. */
    struct Loose* b = &loose[i];
    struct Piece* p = &g_region.pieces[piece];
    if (!b->kind || !b->ground) continue;
    int x = (b->x >> 8) - g_piece[piece].x;
    int y = (b->y >> 8) - g_piece[piece].y;
    int z = (b->z >> 8) - g_piece[piece].z;
    if (x < p->lo[0] || x > p->hi[0] || y < p->lo[1] || y > p->hi[1] || z < p->hi[2] - 24 || z > p->hi[2] + 24) continue;
    b->x += dx;
    b->y += dy;
    b->z += dz;
    b->asleep = 0;
  }
}

void piece_shift(int piece, int x, int y, int z){
  if (piece < 0 || piece >= PIECES_MAX) return;
  struct PieceAt* at = &g_piece[piece];
  int dx = x - at->x;
  int dy = y - at->y;
  int dz = z - at->z;
  if (dx || dy || dz) carry(piece, FROM_UNITS(dx), FROM_UNITS(dy), FROM_UNITS(dz));
  at->x = (short)x;
  at->y = (short)y;
  at->z = (short)z;
  if (at->how <= PIECE_SHIFTED && at->how != PIECE_AWAY) at->how = x || y || z ? PIECE_SHIFTED : PIECE_AT_HOME;
  if (dx || dy || dz) clear_piece(piece);
}

void piece_turn(int piece, int yaw){
  if (piece < 0 || piece >= PIECES_MAX) return;
  g_piece[piece].how = PIECE_TURNED;
  g_piece[piece].yaw = yaw & ANGLE_MASK;
}

/* Tip a piece about the level axis that runs along `axis`. */
static void piece_tip(int piece, int axis, int angle){
  if (piece < 0 || piece >= PIECES_MAX) return;
  /* Collision ignores a tilted body. At zero the original planes still
   * apply, so a closed leaf must catch both players and signs. */
  g_piece[piece].how = angle ? PIECE_TIPPED : PIECE_AT_HOME;
  g_piece[piece].yaw = axis & ANGLE_MASK;
  g_piece[piece].tip = angle;
}

void piece_show(int piece, int shown){
  if (piece < 0 || piece >= PIECES_MAX) return;
  struct PieceAt* at = &g_piece[piece];
  if (!shown) at->how = PIECE_AWAY;
  else if (at->how == PIECE_AWAY) at->how = at->x || at->y || at->z ? PIECE_SHIFTED : PIECE_AT_HOME;
}

/* The middle of a piece, 16.16 m. */
static void piece_middle(int piece, int* x, int* y, int* z){
  struct Piece* p = &g_region.pieces[piece];
  *x = FROM_UNITS((p->lo[0] + p->hi[0]) / 2 + g_piece[piece].x);
  *y = FROM_UNITS((p->lo[1] + p->hi[1]) / 2 + g_piece[piece].y);
  *z = FROM_UNITS((p->lo[2] + p->hi[2]) / 2 + g_piece[piece].z);
}

/* How far a place is from the bounds of a piece, 16.16 m. */
static int piece_far(int piece, int x, int y, int z){
  struct Piece* p = &g_region.pieces[piece];
  int at[3];
  int far = 0;
  at[0] = (x >> 8) - g_piece[piece].x;
  at[1] = (y >> 8) - g_piece[piece].y;
  at[2] = (z >> 8) - g_piece[piece].z;
  for (int k = 0; k < 3; ++k){
    if (at[k] < p->lo[k]) far += p->lo[k] - at[k];
    if (at[k] > p->hi[k]) far += at[k] - p->hi[k];
  }
  return FROM_UNITS(far);
}

/* Dust and splinters from all over a piece. */
static void piece_dust(int piece, int colour, int many, int speed){
  static unsigned chance = 5;
  struct Piece* p = &g_region.pieces[piece];
  for (int i = 0; i < many; ++i){
    int x = FROM_UNITS(p->lo[0] + g_piece[piece].x + fx_random(&chance, p->hi[0] - p->lo[0] + 1));
    int y = FROM_UNITS(p->lo[1] + g_piece[piece].y + fx_random(&chance, p->hi[1] - p->lo[1] + 1));
    int z = FROM_UNITS(p->lo[2] + g_piece[piece].z + fx_random(&chance, p->hi[2] - p->lo[2] + 1));
    dust_burst(x, y, z, colour, 2, speed);
  }
}

/* ---- Names ---- */

static int same_name(int a, int b){ return a == b || (a >= 0 && b >= 0 && !strcmp(region_name(a), region_name(b))); }

/* A piece whose name is that of a thing with something after it, or -1. */
static int piece_with(int name, char* after){
  char whole[64];
  int n = 0;
  if (name < 0) return -1;
  for (char* s = region_name(name); *s && n < 50; ++s) whole[n++] = *s;
  while (*after) whole[n++] = *after++;
  whole[n] = 0;
  return region_piece(whole);
}

static void told(int number, int on);

void tell_all(int name, int on){
  if (name < 0) return;
  for (int i = 0; i < count; ++i) if (g_region.things[i].name >= 0 && same_name(g_region.things[i].name, name)) told(i, on);
  realm_signal(name, on);
}

/* Tell the target of a thing. */
static void tell(int number, int on){ tell_all(g_region.things[number].target, on); }

/* ---- What a thing is to begin with ---- */

static short bed_fig[5] = {FIG_COT, FIG_PALLET, FIG_BED_STONE, FIG_BED_CHILD, FIG_BED_CHILD};
static short lamp_fig[7] = {-1, FIG_LANTERN, FIG_CANDLESTICK, FIG_CHANDELIER, FIG_STANDING_LAMP, FIG_CANDLESTICK, FIG_CRYSTAL_CLUSTER};

static void door_pose(int number);
static void mover_pose(int number);
static void lift_pose(int number);

/* A lamp burns, or not. */
static void lamp_set(int number, int lit, int loudly){
  struct Item* it = &items[number];
  int was = it->state == 1;
  if (lit == was) return;
  thing_state(number, lit ? 1 : 2);
  it->timer = 0;
  if (loudly){
    sound_at(lit ? SFX_LIGHT_ON : SFX_DARK_OUT, it->x, it->y, it->z, 170);
    if (lit) spark_burst(it->x, it->y, it->z, 0x4CF, 12, 2400, 4);
    else dust_burst(it->x, it->y, it->z, 0x334, 6, 900);
  }
  tell(number, lit);
}

/* The figure of a "figure" thing by its name. */
static int figure_by_name(char* name){
  int at = 0;
  for (int k = 0; k < FIG_COUNT; ++k){
    if (!strcmp(figure_names + at, name)) return k;
    while (figure_names[at]) at += 1;
    at += 1;
  }
  return -1;
}

/* Spawn the creature (or shoal of p[4] creatures) configured by THING_BEAST or THING_DOG `number`. */
static void creatures_of(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  int kind = t->kind == THING_DOG ? BEAST_DOG : t->p[0];
  int many = t->kind == THING_DOG ? 1 : fx_max(t->p[4], 1);
  for (int k = 0; k < many; ++k){
    int a = k * 24000 + t->yaw * 16;
    int x = it->x + (many > 1 ? fx_cos(a) * 5 : 0);
    int y = it->y + (many > 1 ? fx_sin(a) * 5 : 0);
    struct Beast* b = beast_new(kind, x, y, it->z, t->yaw << 4, number);
    if (!b) continue;
    it->beast = beast_number(b);
    if (t->kind == THING_BEAST){
      if (t->p[1] == 1) b->asleep = 30000;
      if (t->p[2]) b->sign = (short)(t->p[2] - 1);
      if (t->p[3]) b->scale = (short)(t->p[3] * 256 / 100);
    }
  }
}

/* One thing as it stands when one comes in. */
static void thing_begin(int i){
  struct Thing* t = &g_region.things[i];
  struct Item* it = &items[i];
  int kept = st.thing[st.region * THINGS_MAX + i];
  it->state = kept;
  it->timer = 0;
  it->level = 0;
  it->beast = -1;
  it->x = FROM_UNITS(t->x);
  it->y = FROM_UNITS(t->y);
  it->z = FROM_UNITS(t->z);
  for (int k = 0; k < 4; ++k) it->p[k] = 0;
  it->piece = -1;
  it->piece2 = -1;
  it->light = -1;
  /* Resolve the model once on entry. Drawing must not change an item. */
  if (t->kind == THING_FIGURE && t->name >= 0) it->p[0] = figure_by_name(region_name(t->name)) + 1;
  if (t->name >= 0 && t->kind != THING_FIGURE && t->kind != THING_TITLE){
    it->piece = region_piece(region_name(t->name));
    it->light = region_light(region_name(t->name));
  }
  if (t->kind == THING_DOOR){
    int open = kept ? kept != 3 : t->p[2] == 3;
    it->level = open ? 256 : 0;
    it->p[0] = open;
    if (kept == 2) piece_show(it->piece, 0);
    else door_pose(i);
    if (t->p[0] >= 0 && t->p[0] < 256) g_shut[t->p[0]] = (unsigned char)!open;
  } else if (t->kind == THING_LAMP){
    if (kept == 0) it->state = t->p[1] ? 1 : 2;
    it->level = it->state == 1 ? 16 : 0;
    if (it->light >= 0) g_style[g_region.lights[it->light].style] = (unsigned char)it->level;
  } else if (t->kind == THING_LIGHT){
    if (kept == 0) it->state = t->p[0] ? 1 : 2;
    it->level = it->state == 1 ? 16 : 0;
    if (it->light >= 0) g_style[g_region.lights[it->light].style] = (unsigned char)it->level;
  } else if (t->kind == THING_BEAST || t->kind == THING_DOG){
    if ((kept == 1 && t->p[5]) || (t->kind == THING_BEAST && t->p[1] == 3 && kept == 0)) return;
    creatures_of(i);
  } else if (t->kind == THING_LOOSE){
    if (kept != 2){
      loose_new(t->p[0], it->x, it->y, it->z, t->yaw << 4, i);
    }
  } else if (t->kind == THING_BURN || t->kind == THING_CRACK || t->kind == THING_ICE){
    if (kept == 1) piece_show(it->piece, 0);
  } else if (t->kind == THING_RUIN){
    it->piece2 = piece_with(t->name, "_whole");
    int whole = kept ? kept == 1 : t->p[0];
    it->state = whole ? 1 : 2;
    piece_show(it->piece, !whole);
    piece_show(it->piece2, whole);
  } else if (t->kind == THING_FALL){
    it->piece2 = piece_with(t->name, "_ice");
    it->state = 0;
    piece_show(it->piece2, 0);
  } else if (t->kind == THING_SEED){
    it->level = kept == 1 ? 256 : 0;
    if (it->piece >= 0) piece_show(it->piece, kept == 1);
  } else if (t->kind == THING_MOVER){
    it->level = kept == 1 ? 256 : 0;
    mover_pose(i);
  } else if (t->kind == THING_LIFT){
    it->p[0] = kept ? kept - 1 : t->p[4];                               /* stop it goes to */
    it->p[1] = FROM_UNITS(t->p[it->p[0]] * 256 / 100);                  /* where it is */
    lift_pose(i);
  } else if (t->kind == THING_WHEEL) it->p[0] = kept == 1;
  else if (t->kind == THING_HANGING && kept == 1) piece_shift(it->piece, 0, 0, -t->p[0] * 256 / 100);
  else if (t->kind == THING_LOGIC && kept == 1) it->p[0] = 99;
}

/* Reset all piece transforms, light styles, and door flags on region entry, then initialize every region thing. */
void things_region(void){
  count = fx_min(g_region.head->nthing, THINGS_MAX);
  for (int i = 0; i < count; ++i) holds[i] = 0;
  for (int i = 0; i < PIECES_MAX; ++i){
    struct PieceAt* at = &g_piece[i];
    at->x = 0;
    at->y = 0;
    at->z = 0;
    at->yaw = 0;
    at->tip = 0;
    at->how = i < g_region.head->npiece && (g_region.pieces[i].flags & PIECE_HIDDEN) ? PIECE_AWAY : PIECE_AT_HOME;
  }
  for (int i = 0; i < STYLE_MAX; ++i) g_style[i] = i < STYLE_FIRST ? 16 : 0;
  for (int i = 0; i < 256; ++i) g_shut[i] = 0;
  /* Lights without a thing of their name burn. */
  for (int i = 0; i < g_region.head->nlight; ++i) if (g_region.lights[i].style >= STYLE_FIRST) g_style[g_region.lights[i].style] = 16;
  for (int i = 0; i < count; ++i) thing_begin(i);
}

/* ---- Doors, lifts, what moves ---- */

/* Where the leaf of a door is, by how far it is open. */
static void door_pose(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  int piece = it->piece;
  if (piece < 0) return;
  struct Piece* p = &g_region.pieces[piece];
  int l = it->level;
  int yaw = t->yaw << 4;
  /* It begins and ends softly. */
  l = l * l / 256 * (768 - 2 * l) / 256;
  if (t->p[1] == 0 || t->p[1] == 1){
    int far = t->p[4] ? t->p[4] * 256 / 100 : p->hi[2] - p->lo[2] - 8;
    piece_shift(piece, 0, 0, (t->p[1] ? -far : far) * l >> 8);
  } else if (t->p[1] == 2){
    int far = t->p[4] ? t->p[4] * 256 / 100 : fx_max(p->hi[0] - p->lo[0], p->hi[1] - p->lo[1]) - 8;
    piece_shift(piece, (far * l >> 8) * fx_cos(yaw) >> 14, (far * l >> 8) * fx_sin(yaw) >> 14, 0);
  } else if (t->p[1] == 3) piece_turn(piece, (t->p[4] ? DEGREES(t->p[4]) : DEGREES(95)) * l >> 8);
  else piece_tip(piece, yaw + ANGLE_QUARTER, (t->p[4] ? DEGREES(t->p[4]) : DEGREES(90)) * l >> 8);
}

/* Open or shut a door. */
static void door_set(int number, int open){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  if (it->state == 2 || it->p[0] == open) return;
  it->p[0] = open;
  int first = open && it->state == 0;
  thing_state(number, open ? 1 : 3);
  if (open && t->p[0] >= 0 && t->p[0] < 256) g_shut[t->p[0]] = 0;
  int made = t->p[3];
  int sfx = (made == 0 ? SFX_DOOR_WOOD_OPEN : made == 1 ? SFX_DOOR_IRON_OPEN : made == 2 ? SFX_DOOR_STONE_OPEN : SFX_DOOR_GREAT_OPEN) + !open;
  int far = fx_near_hypot(fx_near_hypot(it->x - pl.m.x, it->y - pl.m.y), it->z - pl.m.z) >> 14;
  if (open && far > 75){
    /* A gate opened several rooms away must still be heard grinding open in the distance. */
    int loud = far < 150 ? fx_max(230 * (150 - far) / 150 * (150 - far) / 150, 78) : 78;
    audio_effect(sfx, loud);
  } else sound_at(sfx, it->x, it->y, it->z, 230);
  if (first && (made >= 2 || (made >= 1 && far > 75))) audio_moment(MOMENT_DOOR_FIRST, 0);
  tell(number, open);
}

#define HOLDS 84

/* A shut door was told to move and may not: it rattles, and what holds it shows for a moment. */
static void door_holds(int number, int x, int y, int z){
  struct Item* it = &items[number];
  sound_at(SFX_CHAIN, it->x, it->y, it->z, 170);
  dust_burst(x, y, z, 0x567, 6, 1500);
  holds[number] = HOLDS;
}

/* Step burning wooden doors, eased door-leaf travel, auto-closing doors, and portal occlusion flags. */
static void door_tick(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  if (it->timer > 0 && it->state != 2 && t->p[3] == 0 && it->p[1]){
    /* It burns. */
    int x;
    int y;
    int z;
    it->timer -= 1;
    piece_middle(it->piece, &x, &y, &z);
    if (g_ticks % 3 == 0) spark_new(x + fx_sin(g_ticks * 9000) * 3, y + fx_cos(g_ticks * 7000) * 3, z - 40000 + (g_ticks * 9001 & 65535), 0, 0, 1300, 26, 18, 0x17F, SPARK_FLOAT);
    if (it->timer == 0){
      piece_dust(it->piece, 0x223, 16, 2400);
      piece_show(it->piece, 0);
      thing_state(number, 2);
      it->p[0] = 1;
      if (t->p[0] >= 0 && t->p[0] < 256) g_shut[t->p[0]] = 0;
      tell(number, 1);
    }
    return;
  }
  int want = it->p[0] ? 256 : 0;
  if (it->level != want){
    int step = t->p[3] == 3 ? 2 : t->p[1] == 4 ? 9 : 6;
    it->level = fx_toward(it->level, want, step);
    door_pose(number);
    if (it->level == want){
      if (t->p[1] == 4 && want){
        g_quake = fx_max(g_quake, 14);
        dust_burst(it->x, it->y, it->z, 0x578, 30, 4200);
      }
      if (!want && t->p[0] >= 0 && t->p[0] < 256) g_shut[t->p[0]] = 1;
    }
  } else if (want && t->p[5] && fx_near_hypot(pl.m.x - it->x, pl.m.y - it->y) > M(4) && ++it->timer > 120){
    it->timer = 0;
    door_set(number, 0);
  }
  /* The leaf belongs to the zone on one side of its opening. Seen from the other one the opening
   * stays open, or nobody would draw the leaf. */
  if (!want && it->level == 0 && it->piece >= 0 && t->p[0] >= 0 && t->p[0] < 256) g_shut[t->p[0]] = g_region.pieces[it->piece].zone == pl.zone;
}

/* A piece on its way to where it goes when told on. */
static void mover_pose(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  int l = it->level;
  l = l * l / 256 * (768 - 2 * l) / 256;
  piece_shift(it->piece, t->p[0] * 256 / 100 * l >> 8, t->p[1] * 256 / 100 * l >> 8, t->p[2] * 256 / 100 * l >> 8);
}

/* Advance a sliding THING_MOVER either on its ping-pong cycle (p[4]) or toward its signalled on/off state. */
static void mover_thing(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  int ticks = fx_max((t->p[3] ? t->p[3] : 20) * 6, 1);
  if (t->p[4]){
    /* To and fro, with a rest at each end. */
    int whole = 2 * ticks + 120;
    int at = g_ticks % whole;
    it->level = at < ticks ? at * 256 / ticks : at < ticks + 60 ? 256 : at < 2 * ticks + 60 ? 256 - (at - ticks - 60) * 256 / ticks : 0;
    mover_pose(number);
    return;
  }
  int want = it->state == 1 ? 256 : 0;
  if (it->level == want) return;
  it->p[1] += 256 * 64 / ticks;
  int step = it->p[1] >> 6;
  it->p[1] &= 63;
  it->level = fx_toward(it->level, want, step);
  mover_pose(number);
  if (it->level == want){
    int x;
    int y;
    int z;
    piece_middle(it->piece, &x, &y, &z);
    sound_at(SFX_LIFT_STOP, x, y, z, 140);
  }
}

/* Apply a lift's current vertical height (16.16 m in p[1]) to its moving piece. */
static void lift_pose(int number){ piece_shift(items[number].piece, 0, 0, items[number].p[1] >> 8); }

/* Move a lift smoothly toward its target stop height and signal its target upon arrival. */
static void lift_tick(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  int want = FROM_UNITS(t->p[it->p[0]] * 256 / 100);
  if (it->p[1] == want) return;
  it->p[1] = fx_toward(it->p[1], want, CM(t->p[5] ? t->p[5] : 150) / 60);
  lift_pose(number);
  if (it->p[1] == want){
    sound_at(SFX_LIFT_STOP, pl.m.x, pl.m.y, pl.m.z, 170);
    tell(number, it->p[0]);
  }
}

/* One stop up or down. */
static int lift_send(int number, int way){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  int to = it->p[0] + way;
  if (to < 0 || to > 3 || (to > 0 && t->p[to] == 0 && way > 0)) return 0;
  it->p[0] = to;
  thing_state(number, to + 1);
  sound_at(SFX_LIFT_START, pl.m.x, pl.m.y, pl.m.z, 190);
  return 1;
}

int thing_lifts(int piece){
  for (int i = 0; i < count; ++i) if (g_region.things[i].kind == THING_LIFT && items[i].piece == piece) return 1;
  return 0;
}

/* ---- What is told ---- */

static void told(int number, int on){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  if (t->kind == THING_DOOR) door_set(number, on);
  else if (t->kind == THING_LAMP || t->kind == THING_LIGHT) lamp_set(number, on, t->kind == THING_LAMP);
  else if (t->kind == THING_MOVER){
    if ((it->state == 1) != on){
      thing_state(number, on ? 1 : 2);
      sound_at(SFX_DOOR_STONE_OPEN, pl.m.x, pl.m.y, pl.m.z, 150);
    }
  } else if (t->kind == THING_LOGIC){
    if (it->p[0] >= 99) return;
    it->p[0] = fx_max(it->p[0] + (on ? 1 : -1), 0);
    int full = it->p[0] >= fx_max(t->p[0], 1);
    if (full != (it->state == 1)){
      thing_state(number, full ? 1 : 0);
      if (full && t->p[1]) it->p[0] = 99;
      tell(number, full);
    }
  } else if (t->kind == THING_BEAST){
    if (on && t->p[1] == 3 && it->beast < 0){
      creatures_of(number);
      st.thing[st.region * THINGS_MAX + number] = 3;
    } else if (it->beast >= 0) beasts[it->beast].asleep = 0;
  } else if (t->kind == THING_SPAWN){
    if (on) it->p[0] = fx_max(t->p[1], 1);
  } else if (t->kind == THING_EXIT || t->kind == THING_GOAL) thing_state(number, on ? 1 : 0);
  else if (t->kind == THING_WHEEL) it->p[0] = on;
  else if (t->kind == THING_BURN || t->kind == THING_CRACK || t->kind == THING_ICE){
    if (on && it->state != 1) it->timer = 1;
  } else if (t->kind == THING_LIFT){
    if (lift_send(number, on ? 1 : -1)) return;
  } else if (t->kind == THING_FACE && on) thing_state(number, 1);
}

/* ---- Every tick ---- */

/* How far the player is from a thing. */
static int from_player(struct Item* it){ return fx_near_hypot(fx_near_hypot(it->x - pl.m.x, it->y - pl.m.y), it->z - player_z(60000)); }

/* Whether the player looks at a place within an angle of about 25 degrees. */
static int looks_at(int x, int y, int z){
  int eye[3];
  int dir[3];
  player_eye(eye);
  player_look(dir);
  int dx = x - eye[0];
  int dy = y - eye[1];
  int dz = z - eye[2];
  int far = fx_max(fx_hypot3(dx, dy, dz), 1);
  return BYDIR(dx, dir[0]) + BYDIR(dy, dir[1]) + BYDIR(dz, dir[2]) > far / 10 * 9;
}

/* Whether nothing is between the player's eye and a place a little before a wall. */
static int in_view(struct Thing* t, struct Item* it, int before){
  int eye[3];
  int to[3];
  player_eye(eye);
  to[0] = it->x + BYDIR(before, fx_cos(t->yaw << 4));
  to[1] = it->y + BYDIR(before, fx_sin(t->yaw << 4));
  to[2] = it->z;
  return clip_sees(eye, to);
}

/* Pull nearby crystals into the player, add their worth to st.crystals, and trigger staff growth notches. */
static void crystal_tick(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  if (it->state == 1) return;
  int far = from_player(it);
  if (it->p[0]){
    /* On its way to the player. */
    it->x += (pl.m.x - it->x) / 8;
    it->y += (pl.m.y - it->y) / 8;
    it->z += (player_z(60000) - it->z) / 8;
  } else if (far < M(2)) it->p[0] = 1;
  if (far > 46000 || pl.dead) return;
  int before = flames_most();
  int breath = breath_most();
  int spark = st.crystals >= 40;
  thing_state(number, 1);
  audio_moment(MOMENT_CRYSTAL_0 + st.crystals % 5, 0);
  st.crystals += fx_max(t->p[0], 1);
  spark_burst(it->x, it->y, it->z, 0x5E3, 18, 3000, 4);
  pl.breath = fx_min(pl.breath + 8, breath_most());
  if (flames_most() > before || breath_most() > breath || (st.crystals >= 40) != spark){
    /* The staff grows. */
    if (flames_most() > before) pl.flames = flames_most();
    pl.breath = breath_most();
    audio_moment(MOMENT_FLAME, 0);
    flare(pl.m.x, pl.m.y, player_z(70000), M(9), 80, 400, 170, 70, pl.zone);
    ring_burst(pl.m.x, pl.m.y, player_z(60000), 0x5F5, 700);
  }
}

/* Register a bed when approached, restore flames and breath, mark it known for dreaming, and save progress. */
static void bed_tick(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  int near = from_player(it) < M(2) + CM(20);
  if (near && !it->p[0] && !pl.dead){
    it->p[0] = 1;
    int other = st.bed != number;
    st.bed = number;
    bed_known(t->p[0]);
    pl.flames = flames_most();
    pl.breath = breath_most();
    audio_moment(MOMENT_BED, 0);
    if (other || g_ticks > 600) save_write();
    spark_burst(it->x, it->y, it->z + 60000, 0x5CF, 10, 1500, 4);
  }
  if (!near && from_player(it) > M(5)) it->p[0] = 0;
}

/* A carved sign is learnt by standing before it. */
static void sign_thing(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  int far = from_player(it);
  it->level = fx_toward(it->level, far < M(9) ? 256 : 0, 8);
  if (g_ticks % 8 != number % 8 || far > M(6) || sign_known(t->p[0])) return;
  if (looks_at(it->x, it->y, it->z) && in_view(t, it, 12000)){
    it->timer += 8;
    if (it->timer > 72){
      sign_meet(t->p[0]);
      hud_hint(HINT_WRITE);
    }
  }
}

/* Glances from behind a panel or on separate visits do not add up to
 * a discovery. Bookmark it only once, when it has been studied. */
static void picture_tick(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  if (st.found >> t->p[0] & 1 || g_ticks % 8 != number % 8) return;
  int yaw = t->yaw << 4;
  if (from_player(it) <= M(6) && looks_at(it->x, it->y, it->z) &&
      BYDIR(pl.m.x-it->x,fx_cos(yaw)) + BYDIR(pl.m.y-it->y,fx_sin(yaw)) > 0 &&
      in_view(t, it, 12000)){
    it->timer += 8;
    if (it->timer > 48){
      st.found |= 1 << t->p[0];
      audio_moment(MOMENT_SECRET, 0);
      book_found(t->p[0]);
      hud_hint(HINT_BOOK);
    }
  } else it->timer = 0;
}

#define FACE_REST 110

/* A face that has heard something that is no answer writes its sign once more, and then the way
 * back runs along the same strokes from the other end, in the colour of the answer. */
#define SHOWS_AFTER 24               /* ticks between the two */

/* How far the way back has been written, 256 a stroke; 0 if the face does not show it. */
static int face_shows(struct Thing* t, struct Item* it){
  int stroke = t->p[2] ? t->p[2] : 30;
  int since = it->timer - g_sign[t->p[0]].strokes * stroke - SHOWS_AFTER;
  return it->p[1] && since > 0 ? since * 256 / stroke : 0;
}
/* A stone face says its sign, and its sign happens to whoever stands before it. */
static void face_tick(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  int sign = t->p[0];
  int stroke = t->p[2] ? t->p[2] : 30;
  int write = g_sign[sign].strokes * stroke;
  int blow = 80;
  if (it->state == 1) return;
  int far = from_player(it);
  int yaw = t->yaw << 4;
  int ahead = BYDIR(pl.m.x - it->x, fx_cos(yaw)) + BYDIR(pl.m.y - it->y, fx_sin(yaw));
  int hears = far < M(t->p[1] ? t->p[1] : 20) && ahead > 0 && !pl.dead;
  if (it->timer == 0){
    if (hears && player_noticed()) it->timer = 1;
    return;
  }
  it->timer += 1;
  int at = it->timer;
  if (at < write && at % stroke == 2){
    int k = at / stroke;
    int loud = far < M(30);
    if (loud) audio_stroke(WHO_DEEP, g_sign[sign].stroke[k]);
  }
  if (at == write) audio_sign(WHO_DEEP, sign);
  int shows = face_shows(t, it);
  if (shows && far < M(30) && (at - write - SHOWS_AFTER) % stroke == 1 && shows < g_sign[sign].strokes * 256) audio_stroke(WHO_DEEP, g_sign[sign ^ 1].stroke[shows >> 8]);
  if (at > write && at < write + blow){
    /* What it says happens along the corridor before it. */
    int side = fx_abs(BYDIR(pl.m.y - it->y, fx_cos(yaw)) - BYDIR(pl.m.x - it->x, fx_sin(yaw)));
    int in_way = ahead > 0 && side < M(3) && fx_abs(player_z(60000) - it->z) < M(4) && far < M(t->p[1] ? t->p[1] + 8 : 28);
    int strength = t->p[3] ? t->p[3] : 100;
    if (at % 3 == 0){
      int x = it->x + BYDIR(M(1) + (at * 7919 & 0x7FFF) * 8, fx_cos(yaw));
      int y = it->y + BYDIR(M(1) + (at * 7919 & 0x7FFF) * 8, fx_sin(yaw));
      spark_new(x + (at * 104729 & 0x1FFFF) - 65536, y + (at * 611953 & 0x1FFFF) - 65536, it->z - 60000 + (at * 7001 & 0x1FFFF), BYDIR(16000, fx_cos(yaw)), BYDIR(16000, fx_sin(yaw)), 0, 30, 6, g_sign[sign].colour, SPARK_LIGHT);
    }
    if (in_way && !pl.heavy && (sign == SIGN_PUSH || sign == SIGN_PULL)){
      int k = (sign == SIGN_PUSH ? 10 : -7) * strength;
      pl.m.vx += BYDIR(k, fx_cos(yaw));
      pl.m.vy += BYDIR(k, fx_sin(yaw));
      if (pl.m.ground && pl.m.vz <= 0) pl.m.vz = 900;
      pl.m.ground = 0;
    } else if (in_way && sign == SIGN_FIRE && far < M(9) && !pl.burning) player_hurt(2, it->x, it->y, 6000);
    else if (in_way && sign == SIGN_SLEEP) pl.asleep = fx_max(pl.asleep, 60);
    else if (in_way && sign == SIGN_DARK) pl.glow = 0;
  }
  if (at > write + blow + FACE_REST){
    it->timer = 0;
    it->p[1] = 0;
  }
}

/* The player says something back to a face that is speaking. */
static int face_answered(int number, int sign, int x, int y){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  if (it->state == 1 || it->timer == 0 || fx_near_hypot(x - it->x, y - it->y) > M(5)) return 0;
  if ((t->p[0] ^ 1) != sign){
    if (sign >= SIGN_HELLO) return 0;
    it->p[1] = 1;
    it->timer = 1;
    sound_at(SFX_SIGN_DUST, it->x, it->y, it->z, 200);
    dust_burst(x, y, it->z, g_sign[sign].colour, 8, 1600);
    return 1;
  }
  thing_state(number, 1);
  st.flags |= SAVED_BACK;
  audio_moment(MOMENT_BREAK_SIGN, 0);
  flare(it->x + BYDIR(M(1), fx_cos(t->yaw << 4)), it->y + BYDIR(M(1), fx_sin(t->yaw << 4)), it->z, M(12), g_sign[sign].r, g_sign[sign].g, g_sign[sign].b, 90, pl.zone);
  ring_burst(it->x, it->y, it->z, g_sign[sign].colour, 900);
  g_quake = fx_max(g_quake, 20);
  tell(number, 1);
  return 1;
}

/* Is a place within the box of an area? */
static int in_area(struct Thing* t, int x, int y, int z){
  return fx_abs((x >> 8) - t->x) * 100 < t->p[0] * 256 && fx_abs((y >> 8) - t->y) * 100 < t->p[1] * 256 && fx_abs((z >> 8) - t->z) * 100 < t->p[2] * 256;
}

/* Trigger fall hazards (p[3] == 2), one-shot triggers (p[3] == 0), or enter/leave signals when the player crosses an area box. */
static void area_tick(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  int in = in_area(t, pl.m.x, pl.m.y, player_z(30000)) && !pl.dead;
  if (t->p[3] == 2){
    if (in && !game_fading()) game_fall();
    return;
  }
  if (t->p[3] == 0 && it->state == 1) return;
  if (in != it->p[0]){
    it->p[0] = in;
    if (t->p[3] == 0) thing_state(number, 1);
    tell(number, in);
  }
}

/* Depress a floor pressure plate when weighted by the player, a creature, or heavy loose bodies, signalling changes. */
static void plate_tick(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  int down = 0;
  if (it->piece < 0) return;
  if (t->p[0] == 0){
    down = pl.m.ground && pl.m.on == HIT_PIECE && pl.m.on_what == it->piece;
    for (int i = 0; i < BEASTS_MAX && !down; ++i) down = beasts[i].kind && beasts[i].m.ground && beasts[i].m.on == HIT_PIECE && beasts[i].m.on_what == it->piece;
  }
  struct Piece* p = &g_region.pieces[it->piece];
  for (int i = 0; i < LOOSE_MAX && !down; ++i){
    struct Loose* b = &loose[i];
    if (!b->kind || g_loose[b->kind].weight * 2 < t->p[0]) continue;
    int x = b->x >> 8;
    int y = b->y >> 8;
    int z = (b->z >> 8) - g_piece[it->piece].z;
    down = x > p->lo[0] - 40 && x < p->hi[0] + 40 && y > p->lo[1] - 40 && y < p->hi[1] + 40 && z > p->hi[2] - 40 && z < p->hi[2] + 60;
  }
  it->level = fx_toward(it->level, down ? 256 : 0, 24);
  piece_shift(it->piece, 0, 0, -(it->level * 16 >> 8));
  if (down != it->p[0]){
    it->p[0] = down;
    sound_at(down ? SFX_LIFT_STOP : SFX_DOOR_STONE_OPEN, it->x, it->y, it->z, down ? 155 : 95);
    tell(number, down);
  }
}

/* A web is mostly holes, and what flies at its middle would go through one of them. A tick of a
 * sign's way is shorter than twice the reach asked for here. */
int things_catch(int* from, int* to){
  for (int i = 0; i < count; ++i){
    struct Item* it = &items[i];
    if (g_region.things[i].kind != THING_BURN || it->state == 1 || it->timer || it->piece < 0) continue;
    if (piece_far(it->piece, to[0], to[1], to[2]) < CM(20)) return 1;
    if (piece_far(it->piece, (from[0] + to[0]) / 2, (from[1] + to[1]) / 2, (from[2] + to[2]) / 2) < CM(20)) return 1;
  }
  return 0;
}

/* The figure of a thing that a sign can do something with, though nothing solid is there. */
static int figure_meant(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  if (t->kind == THING_LAMP) return t->p[0] >= 0 && t->p[0] < 7 ? lamp_fig[t->p[0]] : -1;
  if (t->kind == THING_CHEST) return it->state == 1 ? -1 : FIG_CHEST;
  if (t->kind == THING_BELL) return FIG_BELL;
  if (t->kind == THING_RING) return FIG_ROPE_RING;
  return t->kind == THING_SEED && it->level < 128 ? FIG_SEED : -1;
}

int figure_met(int fig, int x, int y, int z, int* at){
  struct FigHeader* h = figure_file(fig);
  int margin = CM(16);
  if (!h) return 0;
  if (fx_near_hypot(at[0] - x, at[1] - y) > FROM_UNITS(h->radius) + margin) return 0;
  int low = z + FROM_UNITS(h->org[2]) - margin;
  return at[2] > low && at[2] < low + FROM_UNITS(h->height) + 2 * margin;
}

int things_meet(int* at, int spark){
  for (int i = 0; i < count; ++i){
    struct Item* it = &items[i];
    if (spark && g_region.things[i].kind != THING_BELL) continue;
    int fig = figure_meant(i);
    if (fig >= 0 && fx_abs(it->x - at[0]) < M(2) && fx_abs(it->y - at[1]) < M(2) && figure_met(fig, it->x, it->y, it->z, at)) return 1;
  }
  return 0;
}

/* Whether something that burns is near enough to a piece to set it alight: the player, a fire on
 * the ground, a thing that rolls. */
static int fire_at(int piece){
  if (pl.burning && !pl.dead && piece_far(piece, pl.m.x, pl.m.y, player_z(60000)) < CM(75)) return 1;
  for (int i = 0; i < PATCHES_MAX; ++i)
    if (patches[i].kind == PATCH_FIRE && piece_far(piece, patches[i].x, patches[i].y, patches[i].z) < CM(90)) return 1;
  for (int i = 0; i < LOOSE_MAX; ++i)
    if (loose[i].kind && loose[i].burning && piece_far(piece, loose[i].x, loose[i].y, loose[i].z) < CM(90)) return 1;
  return 0;
}

/* Burning, crumbling, melting. */
static void gone_tick(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  if (t->kind == THING_BURN && it->state != 1 && !it->timer && it->piece >= 0 && (g_ticks + number) % 8 == 0 && fire_at(it->piece)){
    it->timer = 1;
    it->p[1] = 0;
    sound_at(SFX_FIRE_CATCH, it->x, it->y, it->z, 210);
  }
  if (it->state == 1 || it->timer == 0 || it->piece < 0) return;
  it->timer += 1;
  int whole = t->kind == THING_BURN ? (t->p[0] == 0 ? 50 : t->p[0] == 1 ? 130 : 190) : t->kind == THING_ICE ? 110 : 8;
  int x;
  int y;
  int z;
  piece_middle(it->piece, &x, &y, &z);
  if (t->kind == THING_BURN && it->p[1] == 0){
    struct Piece* p = &g_region.pieces[it->piece];
    static unsigned chance = 9;
    for (int k = 0; k < 2; ++k) spark_new(FROM_UNITS(p->lo[0] + fx_random(&chance, p->hi[0] - p->lo[0] + 1)), FROM_UNITS(p->lo[1] + fx_random(&chance, p->hi[1] - p->lo[1] + 1)),
      FROM_UNITS(p->lo[2] + fx_random(&chance, p->hi[2] - p->lo[2] + 1)), 0, 0, 1500, 24, 20, k ? 0x15F : 0x4BF, SPARK_FLOAT);
    if (it->timer % 7 == 2) flare(x, y, z, M(8), 340 + (it->timer * 37 & 127), 165, 45, 11, p->zone);
    hum_at(HUM_FIRE, x, y, z, 230);
  } else if (t->kind == THING_ICE && it->timer % 5 == 0) spark_new(x, y, z, 0, 0, 1000, 40, 30, 0x444, SPARK_FLOAT);
  if (it->timer < whole) return;
  piece_dust(it->piece, t->kind == THING_BURN ? 0x223 : t->kind == THING_ICE ? 0xFEB : 0x578, 24, t->kind == THING_CRACK ? 5200 : 2000);
  piece_show(it->piece, 0);
  thing_state(number, 1);
  if (t->kind == THING_CRACK){
    sound_at(SFX_GREAT_SHATTER, x, y, z, 220);
    g_quake = fx_max(g_quake, 16);
  }
  tell(number, 1);
}

/* Step a THING_RUIN swapping between broken and whole pieces (BEFORE/AFTER), and expire timed mends in p[1]. */
static void ruin_tick(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  if (it->timer > 0 && it->p[0]){
    /* On its way from one to the other. */
    it->timer -= 1;
    if (it->piece2 >= 0 && g_ticks % 3 == 0) piece_dust(it->piece2, it->p[0] == 1 ? 0xCC4 : 0x567, 2, 1500);
    if (it->timer == 0){
      int whole = it->p[0] == 1;
      it->p[0] = 0;
      thing_state(number, whole ? 1 : 2);
      piece_show(it->piece, !whole);
      piece_show(it->piece2, whole);
      clear_piece(whole ? it->piece2 : it->piece);
      if (it->piece2 >= 0) piece_dust(it->piece2, whole ? 0xDD6 : 0x567, 20, 2600);
      it->p[1] = whole ? t->p[1] * 60 : 0;
      tell(number, whole);
    }
  } else if (it->p[1] > 0 && --it->p[1] == 0){
    it->p[0] = 2;
    it->timer = 20;
  }
}

/* Grow or shrink a THING_SEED piece out of the ground when signalled by AFTER/BEFORE, pushing bodies clear. */
static void seed_tick(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  int want = it->state == 1 ? 256 : 0;
  if (it->level == want) return;
  if (it->level == 0) piece_show(it->piece, 1);
  it->level = fx_toward(it->level, want, want ? 3 : 5);
  if (it->piece >= 0){
    struct Piece* p = &g_region.pieces[it->piece];
    int deep = p->hi[2] - p->lo[2] + 16;
    piece_shift(it->piece, 0, 0, -deep * (256 - it->level) >> 8);
    if (want) clear_piece(it->piece);
    if (it->level == 0) piece_show(it->piece, 0);
  }
  if (g_ticks % 9 == 0) sound_at(SFX_AFTER_GROW, it->x, it->y, it->z, 90);
  if (it->level == want) tell(number, want != 0);
  (void)t;
}

/* Thaw a frozen waterfall (THING_FALL) back to flowing water after its timeout, shattering the ice piece. */
static void fall_tick(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  if (!it->state) return;
  if (++it->timer > (t->p[0] ? t->p[0] : 40) * 60){
    it->state = 0;
    piece_show(it->piece, 1);
    if (it->piece2 >= 0) piece_dust(it->piece2, 0xFEB, 20, 3000);
    piece_show(it->piece2, 0);
    sound_at(SFX_ICE_SHATTER, it->x, it->y, it->z, 200);
  }
}

/* Spin a waterwheel or gear piece smoothly while driven on, signalling state changes and honouring timed runs. */
static void wheel_tick(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  int on = it->p[0];
  it->p[1] += ((on ? 700 : 0) - it->p[1]) / 24;
  if (fx_abs(it->p[1]) > 20){
    it->p[2] += it->p[1];
    piece_tip(it->piece, t->yaw << 4, it->p[2] & ANGLE_MASK);
    hum_at(HUM_WHEEL, it->x, it->y, it->z, 160);
  }
  if (on != (it->state == 1)){
    thing_state(number, on ? 1 : 2);
    it->timer = 0;
    tell(number, on);
  }
  if (on && t->p[0] && ++it->timer > t->p[0] * 60) it->p[0] = 0;
}

#define UNDER_WEIGHT M(4)            /* from the middle of what fell: who stands on another floor is not hit */

/* A weight that has been let go falls faster and faster, hits whoever stands under it and tells its target. */
static void hanging_tick(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  if (!it->timer || it->state == 1) return;
  it->p[0] += 5;                     /* units a tick for each tick */
  it->p[1] += it->p[0];
  int whole = t->p[0] * 256 / 100;
  if (it->p[1] >= whole){
    it->p[1] = whole;
    thing_state(number, 1);
    int x;
    int y;
    int z;
    piece_shift(it->piece, 0, 0, -whole);
    piece_middle(it->piece, &x, &y, &z);
    sound_at(SFX_FALL_SHOCK, x, y, z, 255);
    g_quake = fx_max(g_quake, 24);
    piece_dust(it->piece, 0x578, 20, 4200);
    for (int i = 0; i < BEASTS_MAX; ++i) if (beasts[i].kind && fx_near_hypot(beasts[i].m.x - x, beasts[i].m.y - y) < M(2) && fx_abs(beasts[i].m.z - z) < UNDER_WEIGHT) beast_hurt(&beasts[i], 8, x, y, z);
    if (fx_near_hypot(pl.m.x - x, pl.m.y - y) < CM(130) && fx_abs(pl.m.z - z) < UNDER_WEIGHT) player_hurt(4, x, y, 6000);
    tell(number, 1);
  } else piece_shift(it->piece, 0, 0, -it->p[1]);
}

/* Step proximity lamps (p[2] == 3), timed lamps, smooth fade levels, and subtle flame flicker on the light style. */
static void lamp_tick(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  int far = from_player(it);
  if (t->p[2] == 3){
    int near = far < M(8);
    if (near != (it->state == 1) && far < M(24)){
      it->state = near ? 1 : 2;
      if (near && far > M(5)) sound_at(SFX_LIGHT_ON, it->x, it->y, it->z, 40);
    }
  }
  if (it->state == 1 && t->p[3] && ++it->timer > t->p[3] * 60) lamp_set(number, 0, 1);
  it->level = fx_toward(it->level, it->state == 1 ? 16 : 0, g_ticks % 3 == 0);
  if (it->light >= 0){
    /* Flames are never still. */
    int k = it->level;
    if (k > 10 && t->kind == THING_LAMP && t->p[0] != 6) k -= (g_ticks * 5 + number * 37) % 23 < 3 ? 2 : (g_ticks / 5 + number) % 7 == 0;
    g_style[g_region.lights[it->light].style] = (unsigned char)k;
  }
}

/* Periodically spawn queued creatures from a signalled THING_SPAWN until its wave count in p[0] runs out. */
static void spawn_tick(int number){
  struct Thing* t = &g_region.things[number];
  struct Item* it = &items[number];
  if (it->p[0] <= 0) return;
  if (it->timer-- > 0) return;
  it->timer = t->p[2] * 60;
  it->p[0] -= 1;
  beast_new(t->p[0], it->x, it->y, it->z, t->yaw << 4, -1);
  dust_burst(it->x, it->y, it->z + 30000, 0x567, 24, 3000);
}

/* Advance every region thing for one tick, including exits, hints, titles, and untargeted proximity goals. */
void things_tick(void){
  for (int i = 0; i < count; ++i){
    struct Thing* t = &g_region.things[i];
    struct Item* it = &items[i];
    int k = t->kind;
    if (k == THING_CRYSTAL) crystal_tick(i);
    else if (k == THING_LAMP || k == THING_LIGHT) lamp_tick(i);
    else if (k == THING_DOOR){
      if (holds[i]) holds[i] -= 1;
      door_tick(i);
    }
    else if (k == THING_SIGN) sign_thing(i);
    else if (k == THING_BED) bed_tick(i);
    else if (k == THING_BURN || k == THING_CRACK || k == THING_ICE) gone_tick(i);
    else if (k == THING_RUIN) ruin_tick(i);
    else if (k == THING_MOVER) mover_thing(i);
    else if (k == THING_LIFT) lift_tick(i);
    else if (k == THING_PLATE) plate_tick(i);
    else if (k == THING_FACE) face_tick(i);
    else if (k == THING_AREA) area_tick(i);
    else if (k == THING_SEED) seed_tick(i);
    else if (k == THING_FALL) fall_tick(i);
    else if (k == THING_WHEEL) wheel_tick(i);
    else if (k == THING_HANGING) hanging_tick(i);
    else if (k == THING_PICTURE) picture_tick(i);
    else if (k == THING_SPAWN) spawn_tick(i);
    else if (k == THING_SOUND) hum_at(t->p[0], it->x, it->y, it->z, t->p[1] ? t->p[1] : 200);
    else if (k == THING_EXIT){
      if ((!t->p[3] || it->state == 1) && !pl.dead && fx_near_hypot(it->x - pl.m.x, it->y - pl.m.y) < CM(t->p[2] ? t->p[2] : 120) && fx_abs(it->z - pl.m.z) < M(2)) game_travel(t->p[0], t->p[1]);
    } else if (k == THING_CHEST || k == THING_BELL){
      if (it->timer) it->timer += 1;
    } else if (k == THING_HINT){
      if (it->state != 1 && from_player(it) < CM(t->p[1] ? t->p[1] : 300)){
        hud_hint(t->p[0]);
        thing_state(i, 1);
      }
    } else if (k == THING_TITLE){
      if (it->state != 1 && g_ticks > 60 && from_player(it) < M(30)){
        thing_state(i, 1);
        hud_title(region_name(t->name));
      }
    } else if (k == THING_GOAL && t->target < 0 && it->state != 1 && from_player(it) < M(3)) thing_state(i, 1);
  }
}

/* ---- Signs and blows ---- */

int things_climb(int x, int y, int z, int* yaw){
  for (int i = 0; i < count; ++i){
    struct Thing* t = &g_region.things[i];
    int wide;
    int high;
    if (t->kind == THING_CLIMB){
      wide = CM(t->p[0] ? t->p[0] : 60);
      high = CM(t->p[1] ? t->p[1] : 300);
    } else if (t->kind == THING_FALL && items[i].state && items[i].piece2 >= 0){
      struct Piece* p = &g_region.pieces[items[i].piece2];
      wide = FROM_UNITS(fx_max(p->hi[0] - p->lo[0], p->hi[1] - p->lo[1])) / 2;
      high = FROM_UNITS(p->hi[2] - t->z);
    } else continue;
    int c = fx_cos(t->yaw << 4);
    int s = fx_sin(t->yaw << 4);
    int dx = x - FROM_UNITS(t->x);
    int dy = y - FROM_UNITS(t->y);
    int out = BYDIR(dx, c) + BYDIR(dy, s);
    int side = BYDIR(dy, c) - BYDIR(dx, s);
    int up = z - FROM_UNITS(t->z);
    if (out < -20000 || out > 52000 || fx_abs(side) > wide || up < -20000 || up > high + 50000) continue;
    *yaw = t->yaw << 4;
    return 1;
  }
  return 0;
}

int things_sign(int sign, int x, int y, int z, int* n, int zone, int by){
  int did = 0;
  for (int i = 0; i < count; ++i){
    struct Thing* t = &g_region.things[i];
    struct Item* it = &items[i];
    int k = t->kind;
    int far = it->piece >= 0 ? piece_far(it->piece, x, y, z) : fx_near_hypot(fx_near_hypot(it->x - x, it->y - y), it->z - z);
    if (far > M(3) && k != THING_FACE && k != THING_LIFT) continue;
    if (k == THING_LAMP && far < CM(170)){
      if ((sign == SIGN_LIGHT && t->p[2] == 0) || (sign == SIGN_FIRE && t->p[2] <= 1)){
        did |= it->state != 1;
        lamp_set(i, 1, 1);
      } else if ((sign == SIGN_DARK || sign == SIGN_COLD) && t->p[2] <= 1){
        did |= it->state == 1;
        lamp_set(i, 0, 1);
      } else if (sign == SIGN_LIGHT || sign == SIGN_DARK || sign == SIGN_FIRE || sign == SIGN_COLD){
        sound_at(SFX_SIGN_DUST, it->x, it->y, it->z, 145);
        dust_burst(x, y, z, 0x567, 5, 1200);
        did = 1;
      }
    } else if (k == THING_DOOR && far < CM(120)){
      int side = BYDIR(pl.m.x - it->x, fx_cos(t->yaw << 4)) + BYDIR(pl.m.y - it->y, fx_sin(t->yaw << 4)) > 0;
      int can = t->p[2] == 0 || t->p[2] == 3 || (t->p[2] == 2 && (side || it->state));
      if (sign == SIGN_OPEN){
        if (can) door_set(i, 1);
        else door_holds(i, x, y, z);
        did = 1;
      } else if (sign == SIGN_CLOSE){
        if (can) door_set(i, 0);
        else door_holds(i, x, y, z);
        did = 1;
      } else if (sign == SIGN_FIRE && it->state != 2 && !it->p[0]){
        if (t->p[3] == 0){
          it->p[1] = 1;
          it->timer = 160;
          sound_at(SFX_FIRE_CATCH, it->x, it->y, it->z, 200);
        } else {
          sound_at(SFX_SIGN_DUST, it->x, it->y, it->z, 150);
          dust_burst(x, y, z, 0x567, 6, 1200);
        }
        did = 1;
      } else if (sign == SIGN_PUSH){
        if (t->p[3] == 0 && can){
          door_set(i, 1);
          sound_at(SFX_PUSH_HIT, it->x, it->y, it->z, 200);
        } else door_holds(i, x, y, z);
        did = 1;
      }
    } else if (k == THING_BURN && far < CM(120)){
      if ((sign == SIGN_FIRE || sign == SIGN_AFTER) && it->state != 1 && !it->timer){
        it->timer = 1;
        it->p[1] = sign == SIGN_AFTER;
        sound_at(sign == SIGN_FIRE ? SFX_FIRE_CATCH : SFX_AFTER_GROW, x, y, z, 210);
        did = 1;
      }
    } else if (k == THING_ICE && far < CM(150)){
      if (sign == SIGN_FIRE && it->state != 1 && !it->timer){
        it->timer = 1;
        sound_at(SFX_FIRE_CATCH, x, y, z, 190);
        did = 1;
      } else if (sign == SIGN_COLD && it->state != 1){
        sound_at(SFX_SIGN_DUST, x, y, z, 135);
        did = 1;
      }
    } else if (k == THING_CRACK && far < CM(120)){
      if (sign == SIGN_AFTER && it->state != 1 && !it->timer){
        if (t->p[0] == 0){
          it->timer = 1;
          sound_at(SFX_AFTER_GROW, x, y, z, 195);
        } else {
          sound_at(SFX_SPARK_STONE, x, y, z, 165);
          dust_burst(x, y, z, 0x567, 6, 1400);
        }
        did = 1;
      }
    } else if (k == THING_RUIN && fx_min(far, it->piece2 >= 0 ? piece_far(it->piece2, x, y, z) : far) < CM(200)){
      if (sign == SIGN_BEFORE && it->state != 1 && !it->p[0]){
        it->p[0] = 1;
        it->timer = 45;
        sound_at(SFX_BEFORE_MEND, x, y, z, 230);
        did = 1;
      } else if (sign == SIGN_AFTER && it->state == 1 && !it->p[0]){
        it->p[0] = 2;
        it->timer = 30;
        sound_at(SFX_AFTER_GROW, x, y, z, 210);
        did = 1;
      } else if (sign == SIGN_BEFORE && it->state == 1 && t->p[1]){
        it->p[1] = t->p[1] * 60;
        sound_at(SFX_BEFORE_MEND, x, y, z, 130);
        did = 1;
      }
    } else if (k == THING_SEED && far < CM(200)){
      if (sign == SIGN_AFTER && it->state != 1){
        thing_state(i, 1);
        sound_at(SFX_AFTER_GROW, it->x, it->y, it->z, 210);
        did = 1;
      } else if (sign == SIGN_BEFORE && it->state == 1){
        thing_state(i, 0);
        sound_at(SFX_BEFORE_MEND, it->x, it->y, it->z, 195);
        did = 1;
      }
    } else if (k == THING_CHEST && far < CM(160)){
      if (sign == SIGN_OPEN && it->state != 1){
        thing_state(i, 1);
        it->timer = 1;
        sound_at(SFX_OPEN_LOCK, it->x, it->y, it->z, 200);
        int before = flames_most();
        int breath = breath_most();
        int spark = st.crystals >= 40;
        for (int q = 0; q < t->p[0]; ++q) st.crystals += 1;
        audio_moment(MOMENT_CRYSTAL_4, 0);
        spark_burst(it->x, it->y, it->z + 30000, 0x5E3, 40, 4200, 5);
        if (flames_most() > before || breath_most() > breath || (st.crystals >= 40) != spark){
          if (flames_most() > before) pl.flames = flames_most();
          pl.breath = breath_most();
          audio_moment(MOMENT_FLAME, 0);
          flare(pl.m.x, pl.m.y, player_z(70000), M(9), 80, 400, 170, 70, pl.zone);
          ring_burst(pl.m.x, pl.m.y, player_z(60000), 0x5F5, 700);
        }
        did = 1;
      } else if (sign == SIGN_CLOSE || (sign == SIGN_OPEN && it->state == 1)){
        sound_at(SFX_SIGN_DUST, it->x, it->y, it->z, 130);
        did = 1;
      }
    } else if (k == THING_WHEEL && far < CM(200)){
      int on = sign == SIGN_WAKE || (sign == SIGN_PUSH && !t->p[1]);
      int off = sign == SIGN_SLEEP || (sign == SIGN_PULL && !t->p[1]);
      if (on || off){
        if (it->p[0] != on){
          it->p[0] = on;
          if (on){
            sound_at(SFX_WHEEL_ROLL, it->x, it->y, it->z, 200);
            if (sign == SIGN_WAKE) sound_at(SFX_WAKE_RING, it->x, it->y, it->z, 130);
          } else sound_at(SFX_LIFT_STOP, it->x, it->y, it->z, 150);
        } else sound_at(SFX_SIGN_DUST, it->x, it->y, it->z, 125);
        did = 1;
      } else if ((sign == SIGN_PUSH || sign == SIGN_PULL) && t->p[1]){
        sound_at(SFX_CHAIN, it->x, it->y, it->z, 165);
        dust_burst(x, y, z, 0x567, 6, 1300);
        did = 1;
      }
    } else if (k == THING_BELL && far < CM(200)){
      if (sign == SIGN_PUSH){
        it->timer = 1;
        sound_at(SFX_BELL, it->x, it->y, it->z, 230);
        tell(i, 1);
        did = 1;
      }
    } else if (k == THING_LIFT && (far < CM(200) || (pl.m.on == HIT_PIECE && pl.m.on_what == it->piece && by == BY_PLAYER))){
      if (sign == SIGN_PUSH || sign == SIGN_PULL || sign == SIGN_WAKE){
        /* It hangs on a rope: it jolts, and that is all. */
        sound_at(SFX_CHAIN, it->x, it->y, it->z, 170);
        dust_burst(x, y, z, 0x567, 6, 1300);
        g_quake = fx_max(g_quake, 5);
        did = 1;
      }
      if (sign == SIGN_RISE){
        if (lift_send(i, 1)) did = 1;
        else { sound_at(SFX_CHAIN, it->x, it->y, it->z, 160); did = 1; }
      }
      if (sign == SIGN_FALL){
        if (lift_send(i, -1)) did = 1;
        else { sound_at(SFX_CHAIN, it->x, it->y, it->z, 160); did = 1; }
      }
    } else if (k == THING_FALL && far < CM(250)){
      if (sign == SIGN_COLD){
        it->state = 1;
        it->timer = 0;
        piece_show(it->piece, 0);
        piece_show(it->piece2, 1);
        sound_at(SFX_COLD_FREEZE, x, y, z, 220);
        did = 1;
      } else if (sign == SIGN_FIRE){
        if (it->state){
          it->timer = 1000000;
          sound_at(SFX_FIRE_CATCH, x, y, z, 190);
        } else sound_at(SFX_SIGN_DUST, x, y, z, 130);
        did = 1;
      }
    } else if (k == THING_PLATE && far < CM(150)){
      if (sign == SIGN_PUSH || sign == SIGN_FALL || sign == SIGN_OPEN){
        sound_at(SFX_SPARK_STONE, it->x, it->y, it->z, 160);
        dust_burst(x, y, z, 0x567, 5, 1100);
        did = 1;
      }
    } else if (k == THING_HANGING && far < M(3)){
      if (sign == SIGN_FALL && !it->timer){
        it->timer = 1;
        sound_at(SFX_CHAIN, x, y, z, 220);
        did = 1;
      }
    } else if (k == THING_FACE && by == BY_PLAYER) did |= face_answered(i, sign, x, y);
    else if (k == THING_SCENE && it->state != 2 && sign == SIGN_BEFORE && far < M(3) && by == BY_PLAYER) did |= scene_begin(t->p[0], it->x, it->y, it->z, t->yaw << 4);
    else if (k == THING_CRYSTAL && sign == SIGN_PULL && it->state != 1){
      it->p[0] = 1;
      sound_at(SFX_GLASS, it->x, it->y, it->z, 150);
      did = 1;
    }
  }
  (void)n;
  (void)zone;
  return did;
}

int things_great(int great, int x, int y, int z){
  int did = 0;
  for (int i = 0; i < count; ++i){
    struct Thing* t = &g_region.things[i];
    struct Item* it = &items[i];
    int far = it->piece >= 0 ? piece_far(it->piece, x, y, z) : fx_near_hypot(fx_near_hypot(it->x - x, it->y - y), it->z - z);
    if (far > M(4)) continue;
    if (t->kind == THING_CRACK && (great == GREAT_SHATTER || great == GREAT_QUAKE) && it->state != 1 && !it->timer){
      it->timer = 1;
      did = 1;
    } else if (t->kind == THING_HANGING && great == GREAT_QUAKE && !it->timer) it->timer = 1;
    else if (t->kind == THING_LAMP && great == GREAT_FLASH && t->p[2] == 0) lamp_set(i, 1, 1);
  }
  return did;
}

void things_struck(int x, int y, int z, int power){
  realm_struck(x, y, z);
  for (int i = 0; i < count; ++i){
    struct Thing* t = &g_region.things[i];
    struct Item* it = &items[i];
    if (t->kind != THING_CRACK && t->kind != THING_BELL && t->kind != THING_HANGING && t->kind != THING_DOOR) continue;
    int far = it->piece >= 0 ? piece_far(it->piece, x, y, z) : fx_near_hypot(fx_near_hypot(it->x - x, it->y - y), it->z - z);
    if (far > CM(70)) continue;
    if (t->kind == THING_CRACK && t->p[0] == 0 && power >= 5 && it->state != 1 && !it->timer) it->timer = 1;
    else if (t->kind == THING_BELL){
      it->timer = 1;
      sound_at(SFX_BELL, it->x, it->y, it->z, 170);
      tell(i, 1);
    } else if (t->kind == THING_HANGING && power >= 2 && !it->timer) it->timer = 1;
    else if (t->kind == THING_DOOR && t->p[3] == 0 && power >= 5) door_set(i, 1);
  }
}

/* ---- Drawing ---- */

/* The directions of a wall that something hangs on. */
static void wall_axes(int yaw, int* right, int* up){
  right[0] = -fx_sin(yaw);
  right[1] = fx_cos(yaw);
  right[2] = 0;
  up[0] = 0;
  up[1] = 0;
  up[2] = 16384;
}

/* Draw a wall-carved sign with a running highlight along its strokes when the player approaches. */
static void sign_thing_draw(struct Frame* f, struct Thing* t, struct Item* it){
  int at[3];
  int right[3];
  int up[3];
  int size = CM(t->p[1] ? t->p[1] : 80) / 2;
  int yaw = t->yaw << 4;
  int sign = t->p[0];
  int strokes = g_sign[sign].strokes * 256;
  int far = from_player(it);
  if (far > M(34)) return;
  wall_axes(yaw, right, up);
  at[0] = it->x + BYDIR(3000, fx_cos(yaw));
  at[1] = it->y + BYDIR(3000, fx_sin(yaw));
  at[2] = it->z;
  if (t->p[2] == 3) for (int k = 0; k < 3; ++k){
    right[k] = -right[k];
    up[k] = -up[k];
  }
  if (t->p[2] == 1 || t->p[2] == 3){
    sign_draw(f, sign, at, right, up, size, strokes, 0x889, 0);
    return;
  }
  int bright = t->p[2] == 2 ? 256 : it->level;
  sign_draw(f, sign, at, right, up, size, strokes, dimmed_colour(g_sign[sign].colour, 3 + (bright >> 6)), 0);
  if (bright < 40) return;
  /* A light runs from the dot along the strokes, again and again. */
  int run = g_ticks * 12 % (strokes + 700);
  sign_draw(f, sign, at, right, up, size, fx_min(run, strokes), dimmed_colour(g_sign[sign].colour, fx_min(bright >> 4, 14)), 0);
  glim_add(f, at[0] + BYDIR(26000, fx_cos(yaw)), at[1] + BYDIR(26000, fx_sin(yaw)), at[2], M(4), g_sign[sign].r * bright >> 9, g_sign[sign].g * bright >> 9, g_sign[sign].b * bright >> 9, t->zone);
}

/* Draw the large glowing sign traced in front of an actively speaking carved stone face. */
static void face_draw(struct Frame* f, struct Thing* t, struct Item* it){
  int sign = t->p[0];
  int stroke = t->p[2] ? t->p[2] : 30;
  int at[3];
  int right[3];
  int up[3];
  int yaw = t->yaw << 4;
  if (!it->timer || it->state == 1) return;
  int shown = it->timer * 256 / stroke;
  int over = it->timer - g_sign[sign].strokes * stroke;
  int k = over <= 0 ? 16 : over < 80 ? 16 : fx_max(16 - (over - 80) / 4, 0);
  wall_axes(yaw, right, up);
  at[0] = it->x + BYDIR(CM(70), fx_cos(yaw));
  at[1] = it->y + BYDIR(CM(70), fx_sin(yaw));
  at[2] = it->z + CM(20);
  int shows = face_shows(t, it);
  if (shows) k = fx_max(k, 9);
  sign_draw(f, sign, at, right, up, CM(75), fx_min(shown, g_sign[sign].strokes * 256), dimmed_colour(g_sign[sign].colour, shows ? k / 2 : k), 0);
  if (shows) sign_draw(f, sign ^ 1, at, right, up, CM(75), fx_min(shows, g_sign[sign].strokes * 256), g_sign[sign ^ 1].colour, 0);
  /* Less light on the wall than there is in the strokes, or they would drown in it. */
  glim_add(f, at[0] + BYDIR(M(1), fx_cos(yaw)), at[1] + BYDIR(M(1), fx_sin(yaw)), at[2], M(9), g_sign[sign].r * k >> 5, g_sign[sign].g * k >> 5, g_sign[sign].b * k >> 5, t->zone);
}

/* Whoever has said OPEN to themselves sees through the stone what is hidden in it. */
static void hidden_draw(struct Frame* f){
  int k = fx_min(pl.sees / 8, 12) - (fx_sin(g_ticks * 500) >> 13);
  for (int i = 0; i < count; ++i){
    struct Thing* t = &g_region.things[i];
    struct Item* it = &items[i];
    int colour = t->kind == THING_CRYSTAL ? 0x4C2 : t->kind == THING_CRACK ? 0x48D : t->kind == THING_CHEST ? 0x3AE : t->kind == THING_PICTURE ? 0xDAA : t->kind == THING_SCENE ? 0xDD2 : 0;
    if (!colour || it->state == 1 || from_player(it) > M(45)) continue;
    if (t->kind == THING_PICTURE && (st.found >> t->p[0] & 1)) continue;
    if (t->kind == THING_SCENE && (st.scenes >> t->p[0] & 1)) continue;
    glow_add(f, it->x, it->y, it->z + (t->kind == THING_CRYSTAL ? 0 : CM(60)), 60, dimmed_colour(colour, fx_max(k, 0)), GLOW_ROUND, 1);
  }
}

/* What holds a door shut, in light over its leaf: the bar of a bolt that is drawn on the other
 * side, or two chains for one that something elsewhere has to let go. The bar is the one that
 * the doors of the House wear and that the map draws. */
static void door_holds_draw(struct Frame* f, struct Thing* t, struct Item* it, int left){
  struct Piece* p = &g_region.pieces[it->piece];
  int yaw = t->yaw << 4;
  int nx = fx_cos(yaw);
  int ny = fx_sin(yaw);
  int side = BYDIR(pl.m.x - it->x, nx) + BYDIR(pl.m.y - it->y, ny) > 0 ? 1 : -1;
  int wide = BYDIR(FROM_UNITS(p->hi[0] - p->lo[0]), fx_abs(ny)) + BYDIR(FROM_UNITS(p->hi[1] - p->lo[1]), fx_abs(nx));
  int off = (BYDIR(FROM_UNITS(p->hi[0] - p->lo[0]), fx_abs(nx)) + BYDIR(FROM_UNITS(p->hi[1] - p->lo[1]), fx_abs(ny))) / 2 + CM(12);
  int mx = FROM_UNITS(p->lo[0] + p->hi[0]) / 2 + side * BYDIR(off, nx);
  int my = FROM_UNITS(p->lo[1] + p->hi[1]) / 2 + side * BYDIR(off, ny);
  int low = FROM_UNITS(p->lo[2]);
  int high = FROM_UNITS(p->hi[2]) - low;
  int k = fx_min(left / 3, 16);
  int shake = fx_sin(left * 9000) * left >> 8;
  int a[3];
  int b[3];
  if (t->p[2] == 2){
    int z = low + high / 2 + shake;
    a[0] = mx - BYDIR(wide * 2 / 5, ny);
    a[1] = my + BYDIR(wide * 2 / 5, nx);
    b[0] = mx + BYDIR(wide * 2 / 5, ny);
    b[1] = my - BYDIR(wide * 2 / 5, nx);
    a[2] = b[2] = z;
    stroke_light(f, a, b, 34, dimmed_colour(0x34F, k), 0);
    stroke_light(f, a, b, 11, dimmed_colour(0x9CF, k), 0);
    return;
  }
  for (int chain = -1; chain <= 1; chain += 2)
    for (int q = 0; q < 9; ++q){
      /* Links one sees flat and links one sees from the side take turns. */
      int from = wide / 9 * q - wide / 2 + CM(2);
      int to = from + wide / 9 + CM(2);
      int z0 = high / 9 * q + CM(4);
      int z1 = z0 + high / 9;
      a[0] = mx + BYDIR(from * chain, ny);
      a[1] = my - BYDIR(from * chain, nx);
      a[2] = low + z0 + shake * chain;
      b[0] = mx + BYDIR(to * chain, ny);
      b[1] = my - BYDIR(to * chain, nx);
      b[2] = low + z1 + shake * chain;
      stroke_light(f, a, b, q & 1 ? 8 : 24, dimmed_colour(q & 1 ? 0x7BF : 0x35F, k), 0);
    }
}

/* Wood and webs on fire. It begins in the middle, where a sign strikes, and creeps outward along
 * both diagonals, which is how the boards before a passage are nailed. */
static void burn_draw(struct Frame* f, struct Item* it, int since, int seed){
  struct Piece* p = &g_region.pieces[it->piece];
  int licks = fx_min(3 + since / 6, 13);
  int dx = pl.m.x - it->x;
  int dy = pl.m.y - it->y;
  int far = fx_max(fx_near_hypot(dx, dy), CM(50));
  if (far > M(40)) return;
  dx = fx_mul(fx_div(dx, far), CM(38));       /* in front of the wood, not inside it */
  dy = fx_mul(fx_div(dy, far), CM(38));
  for (int q = 0; q < licks; ++q){
    int s = 128 + (q & 1 ? -1 : 1) * ((q + 1) / 2) * 18;
    int up = q >> 1 & 1 ? s : 256 - s;
    flames_draw(f, FROM_UNITS(p->lo[0]) + (p->hi[0] - p->lo[0]) * s + dx, FROM_UNITS(p->lo[1]) + (p->hi[1] - p->lo[1]) * s + dy,
                FROM_UNITS(p->lo[2]) + (p->hi[2] - p->lo[2]) * up, 0, CM(110), 1, seed + q * 5);
  }
}

/* Submit visible crystals, lamps, carved signs, speaking faces, beds, static figures, and OPEN hidden glows to the frame. */
void things_draw(struct Frame* f){
  if (pl.sees) hidden_draw(f);
  for (int i = 0; i < count; ++i){
    struct Thing* t = &g_region.things[i];
    struct Item* it = &items[i];
    int k = t->kind;
    int yaw = t->yaw << 4;
    if (k == THING_CRYSTAL){
      if (it->state == 1 || from_player(it) > M(40)) continue;
      int bob = fx_sin(g_ticks * 500 + i * 9000) >> 3;
      struct FigureDraw* d = draw_figure(f, t->p[0] > 1 ? FIG_CRYSTAL_CLUSTER : FIG_CRYSTAL_SMALL, 0, 0, it->x, it->y, it->z + 14000 + bob, g_ticks * 300 + i * 5000, t->zone);
      if (d) d->look = LOOK_PLAIN;
      glow_add(f, it->x, it->y, it->z + 28000 + bob, 40, 0x272, GLOW_ROUND, 0);
      if (from_player(it) < M(9)) glim_add(f, it->x, it->y, it->z + 30000, M(2), 20, 130, 60, t->zone);
    } else if (k == THING_LAMP){
      int fig = t->p[0] >= 0 && t->p[0] < 7 ? lamp_fig[t->p[0]] : -1;
      int lit = it->level > 5;
      if (fig >= 0){
        int anim = fig == FIG_LANTERN ? lit : fig == FIG_CANDLESTICK || fig == FIG_STANDING_LAMP ? !lit : 0;
        draw_figure(f, fig, anim, g_ticks, it->x, it->y, it->z, yaw, t->zone);
      }
      if (lit && from_player(it) < M(60) && it->light >= 0){
        struct Light* l = &g_region.lights[it->light];
        int c = fx_min(l->r / 16, 15) | fx_min(l->g / 16, 15) << 4 | fx_min(l->b / 16, 15) << 8;
        glow_add(f, FROM_UNITS(l->x), FROM_UNITS(l->y), FROM_UNITS(l->z), 90 + (g_ticks * 7 + i * 13) % 11, dimmed_colour(c, it->level / 2), GLOW_ROUND, 0);
        glow_add(f, FROM_UNITS(l->x), FROM_UNITS(l->y), FROM_UNITS(l->z), 20, c, GLOW_ROUND, 0);
      }
    } else if (k == THING_BURN){
      if (it->state != 1 && it->timer && it->p[1] == 0 && it->piece >= 0) burn_draw(f, it, it->timer, i);
    } else if (k == THING_DOOR){
      if (holds[i] && it->piece >= 0 && !it->p[0] && st.region != REGION_HOUSE) door_holds_draw(f, t, it, holds[i]);
      if (it->state != 2 && it->timer > 0 && t->p[3] == 0 && it->p[1] && it->piece >= 0) burn_draw(f, it, 60, i);
    } else if (k == THING_SIGN) sign_thing_draw(f, t, it);
    else if (k == THING_FACE) face_draw(f, t, it);
    else if (k == THING_BED){
      if (t->p[1] < 0 || t->p[1] > 4 || from_player(it) > M(45)) continue;
      struct FigureDraw* d = draw_figure(f, bed_fig[t->p[1]], 0, 0, it->x, it->y, it->z, yaw, t->zone);
      if (d && t->p[1] == 4) d->scale = 170;
      /* Its small light. */
      int burns = st.bed == i;
      int x = it->x + BYDIR(CM(70), fx_cos(yaw + ANGLE_QUARTER));
      int y = it->y + BYDIR(CM(70), fx_sin(yaw + ANGLE_QUARTER));
      glow_add(f, x, y, it->z + CM(45), burns ? 34 : 18, burns ? 0x48C : 0x135, GLOW_ROUND, 0);
      if (burns) glim_add(f, x, y, it->z + CM(60), M(4), 230, 150, 70, t->zone);
    } else if (k == THING_FIGURE){
      if (from_player(it) > M(60)) continue;
      if (it->p[0] <= 0) continue;
      struct FigAnim* a = figure_anim(it->p[0] - 1, t->p[0]);
      struct FigureDraw* d = draw_figure(f, it->p[0] - 1, t->p[0], t->p[1] < 0 ? g_ticks + i * 17 : t->p[1] * (a ? a->ticks : 1), it->x, it->y, it->z, yaw, t->zone);
      if (d && t->p[2]) d->scale = (short)(t->p[2] * 256 / 100);
    } else if (k == THING_CHEST) draw_figure(f, FIG_CHEST, it->state == 1 ? (it->timer && it->timer < 40 ? 1 : 2) : 0, it->timer, it->x, it->y, it->z, yaw, t->zone);
    else if (k == THING_BELL) draw_figure(f, FIG_BELL, it->timer && it->timer < 90, it->timer, it->x, it->y, it->z, yaw, t->zone);
    else if (k == THING_RING) draw_figure(f, FIG_ROPE_RING, 1, g_ticks + i * 31, it->x, it->y, it->z, yaw, t->zone);
    else if (k == THING_SCENE){
      if ((st.scenes >> t->p[0] & 1) && !scene_running()) continue;
      /* Something shimmers in a spiral. */
      if (from_player(it) > M(20) || scene_running()) continue;
      for (int q = 0; q < 7; ++q){
        int a = g_ticks * 600 + q * 9362;
        int r = CM(20 + q * 9);
        glow_add(f, it->x + BYDIR(r, fx_cos(a)), it->y + BYDIR(r, fx_sin(a)), it->z + CM(20 + q * 22), 9, 0x872, GLOW_ROUND, 0);
      }
    } else if (k == THING_SEED && it->piece < 0){
      struct FigureDraw* d = draw_figure(f, it->level ? FIG_TREE : FIG_SEED, 0, g_ticks, it->x, it->y, it->z, yaw, t->zone);
      if (d && it->level) d->scale = (short)fx_max(it->level, 8);
    } else if (k == THING_SEED && it->level < 128 && from_player(it) < M(30)) draw_figure(f, FIG_SEED, 0, 0, it->x, it->y, it->z, yaw, t->zone);
    else if (k == THING_FALL && !it->state && it->piece >= 0 && from_player(it) < M(40)) hum_at(HUM_WATER, it->x, it->y, it->z, 230);
  }
}
