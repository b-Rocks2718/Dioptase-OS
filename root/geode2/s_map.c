/* The map of where one has been (sand.h).
 *
 * It is drawn from what is really there: whatever part of the window lies within sight of the
 * player is looked at from above, a tile every few ticks, and of every third block the colour
 * of the topmost thing is kept, already shaded by whether it stands higher or lower than what
 * is north west of it. So houses and roads are on it, too, and a wood that has been cut down
 * is gone the next time one comes by. An ink of the palette is a byte, a tile a hundred.
 *
 * The bytes lie in sheets of eight by eight tiles. Some are in memory, all of them in the
 * world's map file, each at a place of its own that the table at the head of the file tells;
 * a changed one is written by and by. So the map has no end either. */
#include "s_ui.h"
#include "assets.h"
#include "plat.h"

#define DOT 3                        /* blocks from one dot to the next */
#define TILE_DOTS 10
#define SHEET_TILES 8
#define SHEET_DOTS 80
#define SHEET_BYTES 6400
#define SHEET_BLOCKS 240
#define SHEETS_MOST 2048             /* in the file */
#define SHEETS_HERE 80               /* in memory */
#define PLACES_MOST 160
#define SIGHT 100                    /* blocks */
#define SIGHT_BELOW 14               /* and in a cave */
#define LOOK_PACE 6                  /* ticks from one tile to the next */
#define AROUND 9                     /* tiles, this many squared are looked at in turn */
#define WRITE_PACE 90                /* ticks between two sheets that go to the file */
#define ROOF 84                      /* in the Hollow one looks down from here */

/* Where a sheet belongs, and in the file: number i lies i * SHEET_BYTES after the head. */
struct SheetName {
  short realm;                       /* -1: none */
  short x;                           /* in sheets */
  short z;
};
/* A place one has found: a geode, a gate, a ruin. */
struct Found {
  short kind;                        /* PLACE_* */
  short realm;
  int X;
  int Z;
};
#define MAP_MAGIC 0x31504147         /* "GAP1" */
struct MapHead {
  int magic;
  int sheets;
  int founds;
  struct Found found[PLACES_MOST];
  struct SheetName name[SHEETS_MOST];
};
static struct MapHead* head;
struct Sheet {
  int number;                        /* in the file, or -1 */
  int used;                          /* tick */
  int changed;
  unsigned char* dots;               /* [z * SHEET_DOTS + x], 0: not seen */
};
static struct Sheet sheets[SHEETS_HERE];
static char file_name[] = "/geode2/map0.dat";
static int here_slot = -1;           /* the saved world it belongs to */
static int head_changed;
static int look_at;                  /* the next tile, 0 .. AROUND * AROUND - 1 */
static int look_kind;                /* and the next kind of place */

static int down(int a, int b){ return (a >= 0 ? a : a - b + 1) / b; }

/* ---- sheets ---- */

static int head_at(int number){ return sizeof(struct MapHead) + number * SHEET_BYTES; }

static void sheet_write(struct Sheet* s){
  if (s->number >= 0 && s->changed && here_slot >= 0) plat_write_part(file_name, head_at(s->number), s->dots, SHEET_BYTES);
  s->changed = 0;
}

/* The sheet with this place in sheets, from memory, from the file, or with `make` a new one.
 * NULL if nobody has been there, or if it is farther out than the file has numbers for. */
#define SHEETS_FAR 32767
static struct Sheet* sheet_at(int realm, int x, int z, int make){
  static struct Sheet* last;
  if (fx_abs(x) > SHEETS_FAR || fx_abs(z) > SHEETS_FAR) return NULL;
  if (last && last->number >= 0){
    struct SheetName* n = &head->name[last->number];
    if (n->x == x && n->z == z && n->realm == realm) return last;
  }
  struct Sheet* oldest = &sheets[0];
  for (int i = 0; i < SHEETS_HERE; ++i){
    struct Sheet* s = &sheets[i];
    if (s->number >= 0 && head->name[s->number].x == x && head->name[s->number].z == z && head->name[s->number].realm == realm){
      s->used = g_ticks;
      last = s;
      return s;
    }
    if (s->number < 0 ? oldest->number >= 0 : oldest->number >= 0 && s->used < oldest->used) oldest = s;
  }
  int number = -1;
  for (int i = 0; i < head->sheets && number < 0; ++i) if (head->name[i].x == x && head->name[i].z == z && head->name[i].realm == realm) number = i;
  if (number < 0 && (!make || head->sheets == SHEETS_MOST)) return NULL;
  sheet_write(oldest);
  int got = 0;
  if (number >= 0) got = plat_read_part(file_name, head_at(number), oldest->dots, SHEET_BYTES);
  else {
    number = head->sheets++;
    head->name[number].realm = (short)realm;
    head->name[number].x = (short)x;
    head->name[number].z = (short)z;
    head_changed = 1;
    oldest->changed = 1;
  }
  if (got != SHEET_BYTES) fill_words((unsigned*)oldest->dots, 0, SHEET_BYTES / 4);
  oldest->number = number;
  oldest->used = g_ticks;
  last = oldest;
  return oldest;
}

void chart_begin(int slot, int fresh){
  if (!head){
    unsigned char* room = (unsigned char*)plat_alloc(SHEETS_HERE * SHEET_BYTES);
    head = (struct MapHead*)plat_alloc(sizeof(struct MapHead));
    for (int i = 0; i < SHEETS_HERE; ++i) sheets[i].dots = room + i * SHEET_BYTES;
  }
  for (int i = 0; i < SHEETS_HERE; ++i){
    sheets[i].number = -1;
    sheets[i].changed = 0;
  }
  here_slot = slot;
  file_name[11] = (char)('0' + slot);
  if (fresh || plat_read_part(file_name, 0, head, sizeof(struct MapHead)) != sizeof(struct MapHead) || head->magic != MAP_MAGIC){
    head->magic = MAP_MAGIC;
    head->sheets = 0;
    head->founds = 0;
    /* What an older world of this place has left is cut off. */
    plat_write_file(file_name, head, sizeof(struct MapHead));
  }
  head_changed = 0;
  look_at = 0;
}

void chart_keep(void){
  if (here_slot < 0 || !head) return;
  /* In the order of the file, which may have no gaps: a new sheet lies at its end. */
  for (int n = 0; n < head->sheets; ++n) for (int i = 0; i < SHEETS_HERE; ++i) if (sheets[i].number == n && sheets[i].changed) sheet_write(&sheets[i]);
  if (head_changed) plat_write_part(file_name, 0, head, sizeof(struct MapHead));
  head_changed = 0;
}

/* ---- looking ---- */

/* A colour by twelfths. */
static int shaded(int colour, int part){
  int r = fx_min((colour & 15) * part / 12, 15);
  int g = fx_min((colour >> 4 & 15) * part / 12, 15);
  int b = fx_min((colour >> 8 & 15) * part / 12, 15);
  return r | g << 4 | b << 8;
}

/* What one sees of a column of the window from above: how high it is; `water` how deep. */
static int top_of(int x, int z, int* type, int* water){
  int cell = CELL(x, z);
  unsigned char* col = g_vox + (cell << COLUMN_SHIFT);
  unsigned w = g_march[cell];
  int y = win_realm == SB_HOLLOW ? ROOF : fx_max((int)MARCH_FLOOR(w), w & MARCH_SPECIAL ? WORLD_H - 2 : (int)MARCH_LOW(w)) + 1;
  if (y > WORLD_H - 1) y = WORLD_H - 1;
  while (y > 0 && (col[y] == BLOCK_AIR || (g_blocks[col[y]].flags & BF_SHAPE))) y -= 1;
  int h = y;
  *water = 0;
  if (col[y] == BLOCK_WATER || col[y] == BLOCK_FALL) while (y > 0 && *water < 12 && (g_blocks[col[y]].flags & BF_LIQUID)){
    y -= 1;
    *water += 1;
  }
  *type = col[h];
  return h;
}

/* The dots of one tile of the window, as far as they are in sight. */
static void look_tile(int x0, int z0, int sight){
  int X = win_x + x0;
  int Z = win_z + z0;
  int sx = down(X, SHEET_BLOCKS);
  int sz = down(Z, SHEET_BLOCKS);
  struct Sheet* s = sheet_at(win_realm, sx, sz, 1);
  if (!s) return;
  unsigned char* to = s->dots + (Z - sz * SHEET_BLOCKS) / DOT * SHEET_DOTS + (X - sx * SHEET_BLOCKS) / DOT;
  int above[TILE_DOTS];              /* heights of the row to the north */
  int px = pl.x >> FIX_SHIFT;
  int pz = pl.z >> FIX_SHIFT;
  int type;
  int water;
  for (int i = 0; i < TILE_DOTS; ++i) above[i] = z0 >= DOT ? top_of(x0 + i * DOT + 1, z0 - 2, &type, &water) : 0;
  for (int k = 0; k < TILE_DOTS; ++k){
    int left = x0 >= DOT ? top_of(x0 - 2, z0 + k * DOT + 1, &type, &water) : 0;
    for (int i = 0; i < TILE_DOTS; ++i){
      int x = x0 + i * DOT + 1;
      int z = z0 + k * DOT + 1;
      int h = top_of(x, z, &type, &water);
      int slope = (left ? h - left : 0) + (above[i] ? h - above[i] : 0);
      left = h;
      above[i] = h;
      if ((x - px) * (x - px) + (z - pz) * (z - pz) > sight * sight) continue;
      int part = 12 + fx_clamp(slope, -5, 4);
      /* The deeper, the darker; high land is a little paler. */
      if (water) part = 13 - fx_min(water, 11) * 2 / 3;
      else part += h > 80;
      int ink = nearest_colour(shaded(g_palette[g_tile_mean[g_blocks[type].tile[0]]], part));
      if (to[i] == ink) continue;
      to[i] = (unsigned char)ink;
      s->changed = 1;
    }
    to += SHEET_DOTS;
  }
}

/* Room for one more place one has found. When there is none the ruin goes that was found first:
 * geodes and gates stay. NULL if there are only those. */
static struct Found* found_new(void){
  if (head->founds == PLACES_MOST){
    int out = 0;
    while (out < PLACES_MOST && head->found[out].kind <= PLACE_GATE) out += 1;
    if (out == PLACES_MOST) return NULL;
    for (int i = out; i < PLACES_MOST - 1; ++i) head->found[i] = head->found[i + 1];
    head->founds -= 1;
  }
  head_changed = 1;
  return &head->found[head->founds++];
}

/* Remember a place that one comes past. */
static void look_places(void){
  int out[3];
  int X = win_x + (pl.x >> FIX_SHIFT);
  int Z = win_z + (pl.z >> FIX_SHIFT);
  look_kind = (look_kind + 1) % PLACE_SMALL;
  if (!terra_nearest(look_kind, X, Z, 40, out)) return;
  int up = look_kind < PLACE_GATE ? fx_abs(out[1] - (pl.y >> FIX_SHIFT)) : 0;
  if (fx_abs(out[0] - X) + fx_abs(out[2] - Z) + up > 44) return;
  for (int i = 0; i < head->founds; ++i) if (head->found[i].kind == look_kind && head->found[i].realm == win_realm && head->found[i].X == out[0] && head->found[i].Z == out[2]) return;
  struct Found* n = found_new();
  if (!n) return;
  n->kind = (short)look_kind;
  n->realm = (short)win_realm;
  n->X = out[0];
  n->Z = out[2];
}

void chart_gate(int X, int Z){
  if (here_slot < 0) return;
  for (int i = 0; i < head->founds; ++i){
    struct Found* n = &head->found[i];
    if (n->kind == PLACE_GATE && n->realm == win_realm && fx_abs(n->X - X) + fx_abs(n->Z - Z) < 12) return;
  }
  struct Found* n = found_new();
  if (!n) return;
  n->kind = PLACE_GATE;
  n->realm = (short)win_realm;
  n->X = X;
  n->Z = Z;
}

/* How far one has gone, in blocks: what a gate or a lamp post takes one along is no way. */
static void count_way(void){
  static int was_X;                  /* 16.16, with the high bits of far places lost, which do no harm here */
  static int was_Z;
  static int part;
  int X = (win_x << FIX_SHIFT) + pl.x;
  int Z = (win_z << FIX_SHIFT) + pl.z;
  int dx = X - was_X;
  int dz = Z - was_Z;
  was_X = X;
  was_Z = Z;
  if (fx_abs(dx) > FIX_ONE || fx_abs(dz) > FIX_ONE) return;
  part += fx_near_hypot(dx, dz);
  sb.count[COUNT_WAY] += part >> FIX_SHIFT;
  part &= FIX_MASK;
}

/* So many of the tiles around the player, going on where it stopped the last time. */
static void look_on(int tiles){
  int px = pl.x >> FIX_SHIFT;
  int pz = pl.z >> FIX_SHIFT;
  int over = 0;
  /* Whoever is deep in a cave sees nothing of the land above them. */
  if (win_realm == SB_SURFACE && px >= 0 && pz >= 0 && px < WORLD_W && pz < WORLD_W){
    int type;
    int water;
    over = top_of(px, pz, &type, &water) - (pl.y >> FIX_SHIFT) > 18;
  }
  int sight = over ? SIGHT_BELOW : SIGHT;
  for (; tiles > 0; --tiles){
    int x0 = (down(px, TILE_CELLS) + look_at % AROUND - AROUND / 2) * TILE_CELLS;
    int z0 = (down(pz, TILE_CELLS) + look_at / AROUND - AROUND / 2) * TILE_CELLS;
    look_at = (look_at + 1) % (AROUND * AROUND);
    int dx = fx_max(fx_max(x0 - px, px - x0 - TILE_CELLS), 0);
    int dz = fx_max(fx_max(z0 - pz, pz - z0 - TILE_CELLS), 0);
    if (dx * dx + dz * dz < sight * sight && x0 >= 0 && z0 >= 0 && x0 < WORLD_W && z0 < WORLD_W && win_ready(x0, z0)) look_tile(x0, z0, sight);
  }
}

void chart_look(void){
  if (here_slot < 0) return;
  count_way();
  if (g_ticks % LOOK_PACE == 0) look_on(1);
  else if (g_ticks % LOOK_PACE == 2 && g_ticks % 10 < 5) look_places();
  else if (g_ticks % WRITE_PACE == 3){
    /* A changed sheet goes to the file, if those before it are there. */
    int first = -1;
    for (int i = 0; i < SHEETS_HERE; ++i) if (sheets[i].changed && (first < 0 || sheets[i].number < sheets[first].number)) first = i;
    if (first >= 0) sheet_write(&sheets[first]);
  }
}

/* ---- the page ---- */

#define PANE_X 6
#define PANE_Y 5
#define VIEW_X 10                    /* of the drawing */
#define VIEW_Y 9
#define WIDE 300
#define HIGH 196
#define LINE_Y 212
#define SCALES 4                     /* a pixel is 6, 3, 1.5, 0.75 blocks */
#define UNSEEN 0x322

static int shown;
static int ways;                     /* one stands at a lamp post and goes to another by the opal heart */
static int scale = 1;
static int mid_X;                    /* the middle, in blocks */
static int mid_Z;
static int grab_x;                   /* the pointer when the button went down, -1: it is up */
static int grab_y;
static int stale;                    /* it has to be drawn anew */

int map_open(void){ return shown; }

static void centre(void){
  mid_X = win_x + (pl.x >> FIX_SHIFT);
  mid_Z = win_z + (pl.z >> FIX_SHIFT);
  stale = 1;
}

void map_toggle(void){
  shown ^= 1;
  ways = 0;
  if (!shown) return;
  /* Nothing around the player is missing when they look. */
  if (here_slot >= 0) look_on(AROUND * AROUND);
  centre();
  grab_x = -1;
  ui_open(0);
  audio_effect(SFX_MENU_OPEN, 110);
}

void map_way(void){
  if (!shown) map_toggle();
  ways = 1;
}

/* Blocks to pixels at this scale, and back; both rounded down. */
static int to_pixels(int blocks){ return scale == 0 ? down(blocks, 6) : down(blocks, 3) << (scale - 1); }
static int to_blocks(int pixels){ return scale == 0 ? pixels * 6 : (pixels * 3) >> (scale - 1); }

/* Draw the dots of all sheets in sight. */
static void draw_dots(void){
  int left = to_pixels(mid_X) - WIDE / 2;                                /* pixels from the world's middle */
  int top = to_pixels(mid_Z) - HIGH / 2;
  int each = scale == 0 ? SHEET_DOTS / 2 : SHEET_DOTS << (scale - 1);                  /* pixels of a sheet */
  int grow = scale == 0 ? 0 : scale - 1;
  int step = scale == 0 ? 2 : 1;
  static unsigned short row[SHEET_DOTS];
  for (int sz = down(top, each); sz * each < top + HIGH; ++sz){
    for (int sx = down(left, each); sx * each < left + WIDE; ++sx){
      struct Sheet* s = sheet_at(win_realm, sx, sz, 0);
      int x0 = sx * each - left;
      int z0 = sz * each - top;
      int from = fx_max(-x0, 0);
      int to = fx_min(each, WIDE - x0);
      for (int y = fx_max(-z0, 0); y < each && z0 + y < HIGH; ++y){
        unsigned short* out = g_canvas + (z0 + y) * WIDE + x0;
        if (!s){
          for (int x = from; x < to; ++x) out[x] = UNSEEN;
          continue;
        }
        unsigned char* line = s->dots + (y * step >> grow) * SHEET_DOTS;
        if (y == fx_max(-z0, 0) || (y & ((1 << grow) - 1)) == 0) for (int i = 0; i * step < SHEET_DOTS; ++i) row[i] = (unsigned short)(line[i * step] ? g_palette[line[i * step]] : UNSEEN);
        for (int x = from; x < to; ++x) out[x] = row[x >> grow];
      }
    }
  }
}

/* Where a place of the world is on the page; 0 if it is not on it. */
static int on_page(int X, int Z, int* x, int* y){
  *x = VIEW_X + WIDE / 2 + to_pixels(X) - to_pixels(mid_X);
  *y = VIEW_Y + HIGH / 2 + to_pixels(Z) - to_pixels(mid_Z);
  return *x > VIEW_X + 3 && *x < VIEW_X + WIDE - 3 && *y > VIEW_Y + 3 && *y < VIEW_Y + HIGH - 3;
}

static int in_hand;                  /* the lamp post under the pointer, or -1 */
void map_tick(struct Input* in){
  struct Input mine = *in;
  mine.cross = 0;
  ui_clear();
  int x;
  int y;
  if (ways) for (int i = 0; i < SAND_LAMPS; ++i) if (sb.lamps[i].realm == win_realm && on_page(sb.lamps[i].X, sb.lamps[i].Z, &x, &y)) ui_target(x - 7, y - 9, 14, 14, i);
  ui_look(&mine, 1);
  in_hand = ui.over;
  if ((in->pressed & (IN_MAP | IN_PALETTE | IN_MENU)) || pl.lost){
    audio_effect(SFX_MENU_BACK, 90);
    shown = 0;
    return;
  }
  if (ui.left && in_hand >= 0){
    struct Where* w = &sb.lamps[in_hand];
    shown = 0;
    audio_effect(SFX_TRAVEL, 160);
    sand_travel(w->realm, w->X, w->y, w->Z + 1);
    return;
  }
  /* The hand moves the map; so do the keys. */
  if (ui.left){
    grab_x = ui.x;
    grab_y = ui.y;
  } else if (!(in->held & IN_DIG)) grab_x = -1;
  if (grab_x >= 0 && (grab_x != ui.x || grab_y != ui.y)){
    mid_X -= to_blocks(ui.x) - to_blocks(grab_x);
    mid_Z -= to_blocks(ui.y) - to_blocks(grab_y);
    grab_x = ui.x;
    grab_y = ui.y;
    stale = 1;
  }
  int dx = ((in->cross & 1) || (in->held & IN_RIGHT)) - ((in->cross & 2) || (in->held & IN_LEFT));
  int dz = ((in->cross & 4) || (in->held & IN_BACK)) - ((in->cross & 8) || (in->held & IN_FORWARD));
  if (dx || dz){
    mid_X += dx * to_blocks(2);
    mid_Z += dz * to_blocks(2);
    stale = 1;
  }
  if (in->pressed & IN_JUMP) centre();
  if (in->scroll){
    int was = scale;
    scale = fx_clamp(scale - in->scroll, 0, SCALES - 1);
    if (scale != was) audio_effect(SFX_MENU_MOVE, 80);
    stale = 1;
  }
}

/* A sign on the map, its hot spot at a place of the world. */
static void sign_at(struct Frame* f, int icon, int X, int Z){
  int x;
  int y;
  if (on_page(X, Z, &x, &y)) ui_sign(f, icon, x, y, 0);
}

static char* biome_names[BIOMES] = {"MEADOW", "BROADWOOD", "PINEFELL", "WHITE CROWN", "DUNES", "REDSTEPS", "CAPWOOD", "MIRE", "SHARDLANDS", "ASHLANDS",
  "BLOSSOM TERRACES", "SHALLOWS", "THE DEEP", "BEACH", "", "", "GLOW FOREST", "EMBER COAST", "BELL CANYON", "BONE PLAIN", "FROST GROTTO", "OLD CITY", "", "",
  "THE EDGE"};

char* land_name(int biome){ return biome >= 0 && biome < BIOMES ? biome_names[biome] : ""; }

void map_draw(struct Frame* f){
  static int drawn;
  /* What one sees changes slowly; what one moves at once. */
  if (stale || g_ticks - drawn > 40 || g_ticks < drawn){
    draw_dots();
    drawn = g_ticks;
    stale = 0;
  }
  ui_pane(f, PANE_X, PANE_Y, WIDE + 8, HIGH + 8);
  struct Flat* t = f->flats < FLATS_MAX ? &f->flat[f->flats++] : NULL;
  if (t){
    t->kind = FLAT_CANVAS;
    t->what = 0;
    t->x = VIEW_X;
    t->y = VIEW_Y;
    t->w = WIDE;
    t->h = HIGH;
    t->colour = 0;
    t->fade = 0;
  }
  for (int i = 0; i < head->founds; ++i){
    struct Found* n = &head->found[i];
    int x;
    int y;
    if (n->realm != win_realm) continue;
    sign_at(f, n->kind < PLACE_GATE ? sb.beaten >> n->kind & 1 ? SICON_GEODE_DONE : SICON_GEODE : n->kind == PLACE_GATE ? SICON_GATE : SICON_RUIN, n->X, n->Z);
    /* A geode shows its colour. */
    static short colours[8] = {0x8C5, 0xEA4, 0xFED, 0x5DF, 0xE6A, 0x45F, 0xCAF, 0xA79};
    if (n->kind < PLACE_GATE && on_page(n->X, n->Z, &x, &y)) hud_box(f, x - 1, y - 1, 3, 3, colours[n->kind], 0);
  }
  for (int i = 0; i < SAND_LAMPS; ++i) if (sb.lamps[i].realm == win_realm){
    int x;
    int y;
    if (ways && on_page(sb.lamps[i].X, sb.lamps[i].Z, &x, &y) && (i == in_hand || (g_ticks & 32))) ui_frame(f, x - 5, y - 8, 11, 12, i == in_hand ? UI_PALE : UI_GOLD);
    sign_at(f, SICON_POST, sb.lamps[i].X, sb.lamps[i].Z);
  }
  if (sb.home.realm == win_realm) sign_at(f, SICON_HOME, sb.home.X, sb.home.Z);
  struct Where grave;
  for (int n = 0; n < GRAVES; ++n) if ((g_ticks & 63) < 50 && grave_at(n, &grave)) sign_at(f, SICON_GRAVE, grave.X, grave.Z);
  sign_at(f, SICON_ME_E + ((pl.yaw + 4096 & 65535) >> 13), win_x + (pl.x >> FIX_SHIFT), win_z + (pl.z >> FIX_SHIFT));
  /* The land the pointer is on, the day and the hour. */
  ui_pane(f, PANE_X, LINE_Y, WIDE + 8, 21);
  if (ui.x >= VIEW_X && ui.y >= VIEW_Y && ui.x < VIEW_X + WIDE && ui.y < VIEW_Y + HIGH){
    int X = mid_X + to_blocks(ui.x - VIEW_X - WIDE / 2);
    int Z = mid_Z + to_blocks(ui.y - VIEW_Y - HIGH / 2);
    int seen = g_canvas[(ui.y - VIEW_Y) * WIDE + ui.x - VIEW_X] != UNSEEN;
    int biome = seen ? terra_biome(X, Z) : -1;
    if (biome >= 0 && biome < BIOMES) hud_text(f, VIEW_X + 2, LINE_Y + 4, biome_names[biome], 0);
  }
  int right = VIEW_X + WIDE - 3;
  int n = sb.day + 1;
  right -= ui_number_width(n);
  ui_number(f, n, right, LINE_Y + 7, 0);
  right -= 13;
  ui_sign(f, sb.time >= NIGHT_FROM ? SICON_MOON : SICON_SUN, right, LINE_Y + 5, 0);
  ui_pointer(f, NULL);
}
