/* What one has found out about the world, as a book of pictures (s_lore.h; key N, and a sign
 * in the pack). Four pages: who lives there, the lands, the eight hearts, and what there is
 * only one of.
 *
 * A creature that has been seen is a dark shape; once it has been beaten, brushed or watched
 * from close by it is there in its colours. What it leaves and what it cannot stand is shown
 * once one has seen that, too. A land is a small view of it, taken in a quiet moment by day.
 * What is still missing is an empty place, so that one sees how much there is.
 *
 * What is known is a few bits in struct Sand; the views are files of the saved world. The
 * figures are drawn from their models when the page opens, some rows in every tick. */
#include "s_ui.h"
#include "s_lore.h"
#include "s_mob.h"
#include "s_pack.h"
#include "s_hint.h"
#include "assets.h"
#include "plat.h"
#include "icons.h"

/* ---- what is in it ---- */

#define KNOW_SEEN 1
#define KNOW_BEATEN 2
#define KNOW_LEFT 4                  /* and 8, 16: its first, second, third item */
#define KNOW_WEAK 32                 /* and 64 */
struct Being {
  short kind;                        /* MOB_* */
  short pose;
  char* name;
  short leaves[3];                   /* items, 0: no more; the last one stands for whatever is not among them */
  short weak[2];                     /* 1 + HOW_*, 0: nothing special */
};
#define BEINGS 26
static struct Being beings[BEINGS] = {
  {MOB_GLOOMLING, 0, "GLOOMLING", {ITEM_GLOOM, ITEM_LUMEN, 0}, {0, 0}},
  {MOB_SKITTER, 0, "SKITTER", {ITEM_PLATE, 0, 0}, {0, 0}},
  {MOB_PUFFCAP, 0, "PUFFCAP", {ITEM_SPORE, BLOCK_TOADSTOOL, 0}, {1 + HOW_FIRE, 1 + HOW_BLAST}},
  {MOB_NIGHTWING, POSE_NIGHTWING_CRY, "NIGHTWING", {ITEM_FEATHER, 0, 0}, {1 + HOW_ARROW, 0}},
  {MOB_SPINDLE, 0, "SPINDLE", {ITEM_SILK, ITEM_LUMEN, 0}, {1 + HOW_SPARK, 0}},
  {MOB_CLODDER, 0, "CLODDER", {ITEM_COAL, BLOCK_STONE, 0}, {1 + HOW_HAMMER, 0}},
  {MOB_THORNBACK, 0, "THORNBACK", {ITEM_PLATE, ITEM_HIDE, 0}, {1 + HOW_HAMMER, 1 + HOW_BLAST}},
  {MOB_GNAWER, 0, "GNAWER", {ITEM_COAL, BLOCK_COPPER_ORE, BLOCK_IRON_ORE}, {0, 0}},
  {MOB_GRAZER, 0, "GRAZER", {ITEM_FIBRE, ITEM_MEAT, ITEM_HIDE}, {0, 0}},
  {MOB_STRIDER, 0, "STRIDER", {ITEM_FEATHER, ITEM_MEAT, 0}, {0, 0}},
  {MOB_MOSSBACK, 0, "MOSSBACK", {ITEM_BERRY, BLOCK_TOADSTOOL, BLOCK_FLOWERS}, {0, 0}},
  {MOB_DEER, 0, "DEER", {ITEM_MEAT, ITEM_HIDE, 0}, {0, 0}},
  {MOB_BIRD, 0, "BIRD", {ITEM_FEATHER, 0, 0}, {0, 0}},
  {MOB_FISH, 0, "FISH", {ITEM_FISH, 0, 0}, {0, 0}},
  {MOB_STILL, 3, "STILL ONE", {BLOCK_OLD_CARVED, ITEM_GEAR, ITEM_CHARM + CHARM_STONE}, {1 + HOW_HAMMER, 0}},
  {MOB_LANTERNJAW, POSE_LANTERNJAW_GAPE, "LANTERNJAW", {ITEM_FISH, ITEM_LUMEN, ITEM_CHARM + CHARM_GLOW}, {0, 0}},
  {MOB_FURROW, POSE_FURROW_ARCH, "FURROW", {ITEM_HIDE, ITEM_DEW, 0}, {0, 0}},
  {MOB_SHARDBACK, 0, "SHARDBACK", {ITEM_SHARD + HEART_VIOLET, 0, 0}, {1 + HOW_HAMMER, 1 + HOW_BLAST}},
  {MOB_ICEHORN, 0, "ICEHORN", {ITEM_SHARD + HEART_WHITE, ITEM_HIDE, ITEM_ICE_ANTLER}, {1 + HOW_FIRE, 1 + HOW_BLAST}},
  {MOB_BOGMAW, POSE_BOGMAW_FULL, "BOGMAW", {ITEM_PEPPER, ITEM_FIBRE, 0}, {1 + HOW_FIRE, 0}},
  {MOB_CINDERHOUND, POSE_CINDERHOUND_STAND, "CINDERHOUND", {ITEM_COAL, ITEM_HIDE, ITEM_CHARM + CHARM_EMBER}, {0, 0}},
  {MOB_SLAGGER, POSE_SLAGGER_OPEN, "SLAGGER", {ITEM_IRON, ITEM_STAR, ITEM_CINDER_BLADE}, {1 + HOW_HAMMER, 0}},
  {MOB_WISP_MOTHER, POSE_WISP_MOTHER_SING, "WISP MOTHER", {ITEM_LUMEN, ITEM_SHARD + HEART_OPAL, ITEM_DEW}, {0, 0}},
  {MOB_CHOIR, POSE_CHOIR_SINGS, "CHOIR", {ITEM_SHARD + HEART_VIOLET, BLOCK_BELL0, ITEM_BELL_HAMMER}, {0, 0}},
  {MOB_HOOKSAIL, POSE_HOOKSAIL_GLIDES, "HOOKSAIL", {ITEM_SILK, BLOCK_SAILCLOTH, 0}, {0, 0}},
  {MOB_ECHO, POSE_ECHO_LIFT, "ECHO", {ITEM_GLOOM, ITEM_SHARD + HEART_BLACK, ITEM_CHARM + CHARM_MOON}, {0, 0}}};
/* What is known of the i-th: the first 24 and the others lie in two places of a saved world. */
#define KNOWN_FIRST 24
static unsigned char* known(int i){ return i < KNOWN_FIRST ? &sb.beings[i] : &sb.beings_more[i - KNOWN_FIRST]; }

/* The lands in the order in which they stand on their page: the Surface, the Hollow, the Edge. */
#define LANDS 21
static signed char lands[LANDS] = {BIOME_MEADOW, BIOME_BROADWOOD, BIOME_PINEFELL, BIOME_WHITE_CROWN, BIOME_DUNES, BIOME_REDSTEPS, BIOME_CAPWOOD,
  BIOME_MIRE, BIOME_SHARDLANDS, BIOME_ASHLANDS, BIOME_BLOSSOM, BIOME_SHALLOWS, BIOME_DEEP, BIOME_BEACH,
  BIOME_GLOW_FOREST, BIOME_EMBER_COAST, BIOME_BELL_CANYON, BIOME_BONE_PLAIN, BIOME_FROST_GROTTO, BIOME_OLD_CITY, BIOME_EDGE};

static struct Being* being_of(int kind){
  for (int i = 0; i < BEINGS; ++i) if (beings[i].kind == kind) return &beings[i];
  return NULL;
}
static int place_of(struct Being* b){
  for (int i = 0; i < BEINGS; ++i) if (&beings[i] == b) return i;
  return 0;
}

/* ---- finding out ---- */

#define PAGES 4
#define PAGE_BEINGS 0
#define PAGE_LANDS 1
#define PAGE_HEARTS 2
#define PAGE_RARE 3

/* What is told at the edge of the picture. */
#define NEWS 4
#define NEWS_TIME 170
static char* news[NEWS];
static short news_sign[NEWS];        /* the picture before it: SICON_* */
static int news_count;
static int news_time;
static int land_now;                 /* the land one is in, and for how many ticks */
static int land_time;
static int looked;                   /* the creature whose turn it is */
static int view_wait;                /* ticks until the next try for a view */
static int new_page = -1;            /* the book opens at what has been found out last: its page, */
static int new_at;                   /* and its place there */
static int hearts_were = -1;         /* sb.hearts a tick ago; -1: not known */

/* This is what the book opens at the next time. */
static void newest(int page, int at){
  new_page = page;
  new_at = at;
}

static void tell(char* name){
  if (news_count == NEWS) return;
  if (!news_count) news_time = 0;
  news_sign[news_count] = SICON_BOOK;
  news[news_count++] = name;
}

void lore_home(void){
  static char* home = "HOME";
  for (int i = 0; i < news_count; ++i) if (news[i] == home) return;
  tell(home);
  if (news_count && news[news_count - 1] == home) news_sign[news_count - 1] = SICON_HOME;
}

/* Something is known of a creature that was not. */
static void learn(struct Being* b, int what){
  int i = place_of(b);
  int before = *known(i);
  *known(i) = (unsigned char)(before | what | KNOW_SEEN);
  if ((*known(i) & KNOW_BEATEN) && !(before & KNOW_BEATEN)){
    tell(b->name);
    newest(PAGE_BEINGS, i);
  }
}

void lore_left(int kind, int item){
  struct Being* b = being_of(kind);
  if (!b) return;
  int which = -1;
  for (int i = 0; i < 3 && b->leaves[i]; ++i) if (which < 0 && (b->leaves[i] == item || i == 2 || !b->leaves[i + 1])) which = i;
  learn(b, KNOW_BEATEN | (which >= 0 ? KNOW_LEFT << which : 0));
}

void lore_hurt(int kind, int how){
  struct Being* b = being_of(kind);
  if (b) for (int i = 0; i < 2; ++i) if (b->weak[i] == how + 1) learn(b, KNOW_WEAK << i);
}

/* One creature a tick: is it in sight, and how near? */
static void look_at_one(void){
  looked = (looked + 1) % MOBS;
  struct Mob* m = &mobs[looked];
  struct Being* b = m->kind ? being_of(m->kind) : NULL;
  if (!b || pl.lost) return;
  if (m->state == MS_DIES) learn(b, KNOW_BEATEN);
  if (*known(place_of(b)) & KNOW_BEATEN) return;
  int far = mob_far3(m);
  int off = ((mob_angle(m, pl.x, pl.z) + 2048 - (pl.yaw >> 4) + 2048) & ANGLE_MASK) - 2048;
  if (far > 24 << FIX_SHIFT || fx_abs(off) > 450 || mob_hidden(m)) return;
  if (!mob_clear_line(pl.x, pl.y + pl.eye, pl.z, m->x, m->y + mob_kinds[m->kind].height / 2, m->z)) return;
  /* The peaceful ones are known to whoever has been near them. */
  learn(b, (mob_kinds[m->kind].flags & MF_PEACE) && far < 6 << FIX_SHIFT ? KNOW_BEATEN : KNOW_SEEN);
}

void lore_look(void){
  look_at_one();
  if (hearts_were >= 0) for (int i = 0; i < 8; ++i) if ((sb.hearts & ~hearts_were) >> i & 1) newest(PAGE_HEARTS, i);
  hearts_were = sb.hearts;
  if (view_wait > 0) view_wait -= 1;
  if (news_count && ++news_time == NEWS_TIME){
    news_count -= 1;
    for (int i = 0; i < news_count; ++i) {
      news[i] = news[i + 1];
      news_sign[i] = news_sign[i + 1];
    }
    news_time = 0;
  }
  if (news_count && news_time == 1) audio_effect(SFX_DROP_1, 110);
  if (g_ticks % 30) return;
  int X = win_x + (pl.x >> FIX_SHIFT);
  int Z = win_z + (pl.z >> FIX_SHIFT);
  int land = terra_biome(X, Z);
  if (win_realm == SB_SURFACE && (pl.y >> FIX_SHIFT) < terra_height(X, Z) - 8) land = -1;
  land_time = land == land_now ? land_time + 30 : 0;
  land_now = land;
  /* Not the first step over the border counts, but having been there. */
  if (land < 0 || land_time < 150 || (sb.lands >> land & 1)) return;
  sb.lands |= 1u << land;
  tell(land_name(land));
  for (int i = 0; i < LANDS; ++i) if (lands[i] == land) newest(PAGE_LANDS, i);
}

int lore_wants(void){
  if (land_now < 0 || !(sb.lands >> land_now & 1) || (sb.views >> land_now & 1) || view_wait || sand_slot() < 0) return 0;
  if (pack_open() || map_open() || lore_open() || pl.lost || pl.wet == 2 || pl.aim || hint_shown() || news_count || sb.ticks < 200) return 0;
  if (fx_abs(pl.pitch) > 2200 || pl.pitch < -1400 || mob_attackers) return 0;
  return win_realm != SB_SURFACE || sky_night() < 60;
}

/* ---- views of the lands ---- */

#define VIEW_WIDE 48
#define VIEW_HIGH 30
#define VIEW_PIXELS 1440
static char view_name[] = "/geode2/land0a.dat";
static void name_view(int slot, int land){
  view_name[12] = (char)('0' + slot);
  view_name[13] = (char)('a' + land);
}

void lore_shot(unsigned short* picture){
  static unsigned short view[VIEW_PIXELS];
  int least = 48;
  int most = 0;
  /* Five by five pixels become one; belt, hands and the signs below stay outside. */
  for (int y = 0; y < VIEW_HIGH; ++y){
    for (int x = 0; x < VIEW_WIDE; ++x){
      int r = 0;
      int g = 0;
      int b = 0;
      for (int i = 0; i < 25; ++i){
        int c = picture[(y * 5 + 22 + i / 5) * VIEW_W + x * 5 + 30 + i % 5];
        r += c & 15;
        g += c >> 4 & 15;
        b += c >> 8 & 15;
      }
      least = fx_min(least, (r + g + b) / 25);
      most = fx_max(most, (r + g + b) / 25);
      view[y * VIEW_WIDE + x] = (unsigned short)((r + 12) / 25 | (g + 12) / 25 << 4 | (b + 12) / 25 << 8);
    }
  }
  view_wait = 120;
  /* A wall right before the eye is no view. */
  if (most - least < 9 || land_now < 0) return;
  name_view(sand_slot(), land_now);
  if (plat_write_file(view_name, view, VIEW_PIXELS * 2) == 0) sb.views |= 1u << land_now;
}

void lore_forget(int slot){
  for (int i = 0; i < BIOMES; ++i){
    name_view(slot, i);
    plat_remove(view_name);
  }
}

void lore_clear(void){
  new_page = -1;
  hearts_were = -1;
  news_count = 0;
  land_now = -1;
  land_time = 0;
}

/* ---- the pages ---- */

#define PANE_X 6
#define PANE_Y 5
#define PANE_WIDE 308
#define PANE_HIGH 200
#define LINE_Y 208
#define TAB_X 14
#define TAB_Y 10
#define TAB_STEP 24
#define GRID_X 11
#define GRID_Y 33
#define CELL_X 50                    /* from one place to the next */
#define COLUMNS 6
#define AT_TAB 100
/* Creatures and views take turns in the canvas: whichever page opens draws its own anew. */
#define FIGURE_WIDE 46
#define FIGURE_HIGH 38
#define FIGURE_FIRST 0
#define BEINGS_IN_ROW 7
#define BEING_X 43                   /* figures are 46 wide, but nothing touches their edges */
#define FIGURE_PIXELS 1748
#define ROWS_A_TICK 13

static int shown;
static int page;
static int made;                     /* how much of the page has been drawn: rows of figures, or views */
static int fresh_page = -1;          /* what is new since the last time beats in a frame of gold: its page, */
static int fresh_at;                 /* and its place there */

int lore_open(void){ return shown; }

void lore_toggle(void){
  shown ^= 1;
  if (!shown) return;
  fresh_page = new_page;
  fresh_at = new_at;
  if (new_page >= 0) page = new_page;
  new_page = -1;
  made = 0;
  ui_open(0);
  audio_effect(SFX_MENU_OPEN, 110);
}

/* A clodder has no model: it is made of the blocks of a place. Here are its boxes: from, to
 * (x, z, y) and the block. */
static void clodder_figure(void){
  static unsigned char boxes[7][7] = {
    {3, 3, 0, 8, 8, 9, BLOCK_DIRT}, {12, 3, 0, 17, 8, 9, BLOCK_DIRT}, {2, 1, 9, 18, 10, 23, BLOCK_STONE}, {0, 2, 8, 3, 8, 21, BLOCK_STONE},
    {17, 2, 8, 20, 8, 21, BLOCK_STONE}, {5, 1, 23, 15, 10, 33, BLOCK_MOSSROCK}, {0, 0, 0, 0, 0, 0, 0}};
  unsigned char* grid = model_grid(20, 12, 34);
  if (!grid) return;
  for (int i = 0; boxes[i][6]; ++i){
    unsigned char* b = boxes[i];
    unsigned char* tile = g_textures + g_blocks[b[6]].tile[1] * 256;
    for (int y = b[2]; y < b[5]; ++y) for (int z = b[1]; z < b[4]; ++z) for (int x = b[0]; x < b[3]; ++x)
      grid[(y * 12 + z) * 20 + x] = tile[((x + z) & 15) * 16 + (15 - y & 15)];
  }
  /* Two eyes that glow. */
  int glow = 0;
  for (int k = 1; k < 256 && !glow; ++k) if (g_kind[k] && (g_palette[k] & 15) > 13 && (g_palette[k] >> 4 & 15) > 10 && (g_palette[k] >> 8) < 9) glow = k;
  for (int z = 0; z < 12; z += 1) if (z == 0 || z == 11) for (int y = 27; y < 30; ++y) for (int x = 7; x < 13; ++x) if (x != 9 && x != 10) grid[(y * 12 + (z ? 10 : 1)) * 20 + x] = (unsigned char)glow;
}

static void draw_canvas(struct Frame* f, int what, int x, int y, int w, int h, int colour){
  if (f->flats == FLATS_MAX) return;
  struct Flat* t = &f->flat[f->flats++];
  t->kind = FLAT_CANVAS;
  t->what = (short)what;
  t->x = (short)x;
  t->y = (short)y;
  t->w = (short)w;
  t->h = (short)h;
  t->colour = (short)colour;
  t->fade = 0;
}

void figure_make(int step){
  struct Being* b = &beings[step / 3];
  unsigned short* to = g_canvas + (FIGURE_FIRST + step / 3) * FIGURE_PIXELS;
  if (step < 0 || step >= BEINGS * 3) return;
  if (step % 3 == 0){
    for (int i = 0; i < FIGURE_PIXELS; ++i) to[i] = SKY_BIT;
    if (b->kind == MOB_CLODDER) clodder_figure();
    else model_to_grid(mob_kinds[b->kind].model, b->pose);
  }
  model_look(to, FIGURE_WIDE, FIGURE_HIGH, step % 3 * ROWS_A_TICK, fx_min((step % 3 + 1) * ROWS_A_TICK, FIGURE_HIGH));
}

int figure_kind(int i, char** name){
  if (i < 0 || i >= BEINGS) return 0;
  *name = beings[i].name;
  return beings[i].kind;
}

void figure_draw(struct Frame* f, int i, int x, int y){ draw_canvas(f, FIGURE_FIRST + i, x, y, FIGURE_WIDE, FIGURE_HIGH, 0); }

/* Go on drawing the page: half a figure or more, or a view from its file. What is not known yet
 * takes no time. */
static void make_page(void){
  while (page == PAGE_LANDS && made < LANDS && !(sb.views >> lands[made] & 1)) made += 1;
  if (page == PAGE_BEINGS){
    for (int k = 0; k < 2; ++k){
      /* A figure is three steps, and none may be left out: only between two of them those are
       * skipped that nobody has seen. */
      while (made % 3 == 0 && made < BEINGS * 3 && !(*known(made / 3) & KNOW_SEEN)) made += 3;
      if (made < BEINGS * 3) figure_make(made++);
    }
  } else if (page == PAGE_LANDS && made < LANDS){
    unsigned short* to = g_canvas + made * VIEW_PIXELS;
    int land = lands[made];
    int got = 0;
    if (sb.views >> land & 1){
      name_view(fx_max(sand_slot(), 0), land);
      got = plat_read_file(view_name, to, VIEW_PIXELS * 2);
    }
    if (got != VIEW_PIXELS * 2) for (int i = 0; i < VIEW_PIXELS; ++i) to[i] = SKY_BIT;
    made += 1;
  }
}

static int count_on(void){ return page == PAGE_BEINGS ? BEINGS : page == PAGE_LANDS ? LANDS : page == PAGE_HEARTS ? 8 : 0; }

/* What there is only one of, and gear of every grade: items, 0 a gap, -1 a new row. */
#define RARES 32
static short rares[RARES] = {322, 323, 324, 325, 326, 327, 328, 329, 330, 331, -1,
  ITEM_ICE_ANTLER, ITEM_BELL_HAMMER, ITEM_WEB_BOW, ITEM_CINDER_BLADE, 0, ITEM_COAT_HIDE, ITEM_COAT_COPPER, ITEM_COAT_IRON, ITEM_COAT_STAR, -1,
  332, 333, 334, 335, 336, 0, 337, 338, ITEM_FORK, ITEM_DEW, -1};
#define RARE_X 20
#define RARE_Y 42
#define RARE_STEP 28
static int rare_known(int item){
  if (item >= ITEM_TOOLS && item < ITEM_TOOLS + 5) return sb.tools > item - ITEM_TOOLS;
  if (item >= ITEM_LANTERN && item < ITEM_LANTERN + 2) return sb.lantern > item - ITEM_LANTERN;
  return sb.had[item >> 5 & 15] >> (item & 31) & 1;
}
/* Where the i-th of them stands. */
static void rare_place(int i, int* x, int* y){
  *x = RARE_X;
  *y = RARE_Y;
  for (int k = 0; k < i; ++k){
    if (rares[k] < 0){
      *x = RARE_X;
      *y += 32;
    } else *x += RARE_STEP;
  }
}

/* Where a place of a page is; the sizes of one. */
static void cell_at(int i, int* x, int* y, int* w, int* h){
  if (page == PAGE_HEARTS){
    *w = 70;
    *h = 78;
    *x = PANE_X + 8 + i % 4 * 74;
    *y = GRID_Y + 1 + i / 4 * 82;
    return;
  }
  if (page == PAGE_BEINGS){
    *w = 42;
    *h = 38;
    *x = GRID_X - 1 + i % BEINGS_IN_ROW * BEING_X;
    *y = GRID_Y + i / BEINGS_IN_ROW * 42;
    return;
  }
  *w = 46;
  *h = 32;
  *x = GRID_X + i % COLUMNS * CELL_X;
  *y = GRID_Y + i / COLUMNS * 41;
}

void lore_tick(struct Input* in){
  make_page();
  ui_clear();
  for (int i = 0; i < PAGES; ++i) ui_target(TAB_X - 4 + i * TAB_STEP, TAB_Y - 2, TAB_STEP, 21, AT_TAB + i);
  for (int i = 0; i < count_on(); ++i){
    int x;
    int y;
    int w;
    int h;
    cell_at(i, &x, &y, &w, &h);
    ui_target(x, y, w, h, i);
  }
  if (page == PAGE_RARE) for (int i = 0; i < RARES; ++i) if (rares[i] > 0){
    int x;
    int y;
    rare_place(i, &x, &y);
    ui_target(x, y, 22, 22, i);
  }
  ui_look(in, 0);
  if ((in->pressed & (IN_BOOK | IN_PALETTE | IN_MENU | IN_MAP)) || pl.lost){
    shown = 0;
    audio_effect(SFX_MENU_BACK, 90);
    return;
  }
  int to = ui.left && ui.over >= AT_TAB ? ui.over - AT_TAB : ui.scroll ? fx_clamp(page + ui.scroll, 0, PAGES - 1) : in->slot && in->slot <= PAGES ? in->slot - 1 : page;
  if (to == page) return;
  page = to;
  made = 0;
  audio_effect(SFX_MENU_PICK, 100);
}

#define CELL_DARK 0x211              /* a place where there is nothing yet */
#define CELL_LIT 0x655
#define SHAPE 0x211                  /* the dark shape of what one has only seen */

static void draw_beings(struct Frame* f){
  for (int i = 0; i < BEINGS; ++i){
    int x;
    int y;
    int w;
    int h;
    int know = *known(i);
    cell_at(i, &x, &y, &w, &h);
    hud_box(f, x, y, w, h, know & KNOW_SEEN ? CELL_LIT : CELL_DARK, 0);
    if (!(know & KNOW_SEEN) || made <= i * 3) continue;
    draw_canvas(f, FIGURE_FIRST + i, x - 2, y, FIGURE_WIDE, FIGURE_HIGH, know & KNOW_BEATEN ? 0 : SHAPE);
  }
}

static void draw_lands(struct Frame* f){
  for (int i = 0; i < LANDS; ++i){
    int x;
    int y;
    int w;
    int h;
    int land = lands[i];
    cell_at(i, &x, &y, &w, &h);
    int been = sb.lands >> land & 1;
    hud_box(f, x - 1, y - 1, VIEW_WIDE, VIEW_HIGH + 2, been ? 0x988 : CELL_DARK, 0);
    if (been) hud_box(f, x, y, VIEW_WIDE - 2, VIEW_HIGH, CELL_LIT, 0);
    /* As long as there is no view of it, what it is made of. */
    if (been && !(sb.views >> land & 1)) ui_thing(f, land_sign(land), 0, x + VIEW_WIDE / 2 - 9, y + VIEW_HIGH / 2 - 8, 0);
    else if (been && made > i) draw_canvas(f, i, x - 1, y, VIEW_WIDE, VIEW_HIGH, 0);
  }
}

/* A heart, and around it the splinters of its geode: they light up when it has been won. */
static void draw_hearts(struct Frame* f){
  for (int i = 0; i < 8; ++i){
    int x;
    int y;
    int w;
    int h;
    int mine = sb.hearts >> i & 1;
    cell_at(i, &x, &y, &w, &h);
    hud_box(f, x, y, w, h, mine ? CELL_LIT : CELL_DARK, 0);
    for (int k = 0; k < 6; ++k){
      int a = k * ANGLE_COUNT / 6 + 340 + (mine ? g_ticks * 2 : 0);
      ui_thing(f, ITEM_SHARD + i, 0, x + w / 2 - 8 + (fx_cos(a & ANGLE_MASK) * 23 >> 16), y + h / 2 - 8 + (fx_sin(a & ANGLE_MASK) * 25 >> 16), mine ? 0 : 6);
    }
    ui_sign(f, SICON_HEART_GREEN + i, x + w / 2 - 8, y + h / 2 - 8, mine ? 0 : 6);
    if (sb.beaten >> i & 1) ui_sign(f, SICON_TICK, x + w - 12, y + h - 11, 0);
  }
}

/* Large figures under what there is only one of: what one has done in this world. */
static void draw_deeds(struct Frame* f){
  int x = RARE_X;
  static short signs[6] = {ITEM_TOOLS + 3, BLOCK_REDBRICK, ITEM_HAMMER + 2, 0, 0, 0};
  static short counts[6] = {COUNT_DUG, COUNT_PUT, COUNT_MADE, COUNT_BEATEN, COUNT_DEATHS, COUNT_WAY};
  hud_box(f, PANE_X + 10, 142, PANE_WIDE - 20, 1, UI_REST, 0);
  for (int i = 0; i < 6; ++i){
    int y = 152 + i / 3 * 25;
    if (i == 3) x = RARE_X;
    if (signs[i]) ui_thing(f, signs[i], 0, x, y, 0);
    else ui_sign(f, i == 3 ? SICON_HARM : i == 4 ? SICON_CRYSTAL_EMPTY : SICON_WAY, x + 4, y + 3, 0);
    ui_large(f, sb.count[counts[i]], x + 21, y + 2, 1);
    x += 98;
  }
}

/* What something cannot stand, as a picture of it. */
static void draw_weak(struct Frame* f, int how, int x, int y){
  static short things[8] = {ITEM_SWORD + 3, ITEM_HAMMER + 3, ITEM_SPEAR + 3, ITEM_BOW + 3, BLOCK_BLAST, ITEM_ARROW_EMBER, ITEM_ARROW_FROST, 0};
  if (things[how]) ui_thing(f, things[how], 0, x, y, 0);
  else ui_sign(f, SICON_HEART_YELLOW, x, y, 0);
}

static void line_of_being(struct Frame* f, int i, int y, int right){
  struct Being* b = &beings[i];
  int know = *known(i);
  if (!(know & KNOW_SEEN)) return;
  hud_text(f, PANE_X + 8, y, b->name, 0);
  /* What it leaves; and before that, behind a sword, what it cannot stand. */
  int x = right;
  for (int k = 2; k >= 0; --k) if (b->leaves[k]){
    x -= 18;
    if (know & KNOW_LEFT << k) ui_thing(f, b->leaves[k], 0, x, y - 1, 0);
    else hud_box(f, x + 4, y + 3, 8, 8, 0x655, 0);
  }
  if (!b->weak[0]) return;
  x -= 14;
  for (int k = 1; k >= 0; --k) if (b->weak[k]){
    x -= 18;
    if (know & KNOW_WEAK << k) draw_weak(f, b->weak[k] - 1, x, y - 1);
    else hud_box(f, x + 4, y + 3, 8, 8, 0x544, 0);
  }
  ui_sign(f, SICON_HARM, x - 14, y + 1, 0);
}

void lore_draw(struct Frame* f){
  ui_pane(f, PANE_X, PANE_Y, PANE_WIDE, PANE_HIGH);
  ui_pane(f, PANE_X, LINE_Y, PANE_WIDE, 22);
  for (int i = 0; i < PAGES; ++i){
    int x = TAB_X + i * TAB_STEP;
    int fade = i == page ? 0 : ui.over == AT_TAB + i ? 2 : 5;
    if (i == PAGE_BEINGS) ui_thing(f, ITEM_GLOOM, 0, x, TAB_Y, fade);
    if (i == PAGE_LANDS) ui_sign(f, SICON_CHART, x + 1, TAB_Y + 2, fade);
    if (i == PAGE_HEARTS) ui_sign(f, SICON_HEART_RED, x, TAB_Y, fade);
    if (i == PAGE_RARE) ui_thing(f, ITEM_CHARM + CHARM_GLOW, 0, x, TAB_Y, fade);
    if (i == page) hud_box(f, x + 2, TAB_Y + 17, 12, 1, UI_GOLD, 0);
  }
  if (page == PAGE_BEINGS) draw_beings(f);
  else if (page == PAGE_LANDS) draw_lands(f);
  else if (page == PAGE_HEARTS) draw_hearts(f);
  else {
    for (int i = 0; i < RARES; ++i) if (rares[i] > 0){
      int x;
      int y;
      rare_place(i, &x, &y);
      hud_box(f, x, y, 22, 22, rare_known(rares[i]) ? CELL_LIT : CELL_DARK, 0);
      ui_thing(f, rares[i], 0, x + 3, y + 3, rare_known(rares[i]) ? 0 : 7);
    }
    draw_deeds(f);
  }
  int id = ui.over;
  int y = LINE_Y + 5;
  int right = PANE_X + PANE_WIDE - 7;
  /* As long as the pointer is on nothing the line below speaks of what is new. */
  int fresh = page == fresh_page && (id < 0 || id >= AT_TAB);
  if (fresh) id = fresh_at;
  if (id >= 0 && id < AT_TAB){
    int x;
    int top;
    int w = 22;
    int h = 22;
    if (page == PAGE_RARE) rare_place(id, &x, &top);
    else cell_at(id, &x, &top, &w, &h);
    ui_frame(f, x, top, w, h, fresh ? g_ticks & 32 ? UI_GOLD : UI_REST : UI_PALE);
    if (page == PAGE_BEINGS) line_of_being(f, id, y, right);
    if (page == PAGE_LANDS && (sb.lands >> lands[id] & 1)) hud_text(f, PANE_X + 8, y, land_name(lands[id]), 0);
    if (page == PAGE_HEARTS) heart_line(f, id, PANE_X + 8, y, right);
    if (page == PAGE_RARE && rare_known(rares[id])) item_line(f, rares[id], PANE_X + 8, y, right);
  }
  ui_pointer(f, NULL);
}

/* A small pane slides in from the right: the sign of the book, and what is new in it. */
void lore_news(struct Frame* f){
  if (!news_count) return;
  int wide = hud_width(news[0]) + 30;
  int out = fx_max(8 - news_time, news_time - (NEWS_TIME - 10));
  int x = VIEW_W - 5 - wide + fx_max(out, 0) * wide / 8;
  if (x >= VIEW_W) return;
  ui_pane(f, x, 24, wide, 22);
  ui_sign(f, news_sign[0], x + 6, 29, 0);
  hud_text(f, x + 23, 29, news[0], 0);
}
