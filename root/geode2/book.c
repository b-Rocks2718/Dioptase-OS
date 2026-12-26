/* Picture book of remembered scenes (book_data.h): opens from the table in the
 * house on the island, shows hand-drawn plates in chronological story order with
 * dark star sockets for scenes not yet seen, fine gold edges on newly added
 * pages until looked at, and no text anywhere. */
#include "game.h"
#include "assets.h"
#include "icons.h"
#include "book_data.h"

/* Sky sign tables defined in w_island.c; shared so the map draws the exact signs. */
extern short sign_world[7];
extern short sign_colour[7];
extern short sign_stars[112];

/* Maps chronological page slot (0..14) to its world and shard number. */
struct PageKey {
  short world;
  short shard;
};

static struct PageKey page_keys[BOOK_SCENE_PAGES] = {
  {WORLD_ISLAND,    1},  /*  0: S1  */
  {WORLD_UNDERWOOD, 2},  /*  1: S2  */
  {WORLD_STILL_SEA, 4},  /*  2: S4  */
  {WORLD_DRIFT,     6},  /*  3: S6  */
  {WORLD_HUSH,      10}, /*  4: S10 */
  {WORLD_DRIFT,     7},  /*  5: S7  */
  {WORLD_WORKS,     8},  /*  6: S8  */
  {WORLD_UNDERWOOD, 3},  /*  7: S3  */
  {WORLD_STILL_SEA, 5},  /*  8: S5  */
  {WORLD_WORKS,     9},  /*  9: S9  */
  {WORLD_HUSH,      11}, /* 10: S11 */
  {WORLD_EMBER,     12}, /* 11: S12 */
  {WORLD_NURSERY,   13}, /* 12: S13 */
  {WORLD_OBSIDIAN,  14}, /* 13: S14 */
  {WORLD_OBSIDIAN,  15}  /* 14: S15 */
};

static int open_now;                 /* 1 while the book overlay is open */
static int spread;                   /* current two-page spread (0..spreads-1) */
static int from_spread;              /* the one that was open before, while a leaf turns */
static int turning;                  /* ticks for which the leaf is still on its way */
static int guard;                    /* ticks before E/W/S closes after opening */
static int armed;                    /* 1: next entry into the house stirs the book */
static int stirring;                 /* 1: book lies open and its pages stir on table */
static int was_inside;               /* 1 if player was inside house on previous tick */
static int sheet_page = -1;          /* loose-sheet preview plate index (0..14), or -1 */
static int sheet_world;              /* world in which the loose sheet appeared */
static int sheet_time;               /* ticks elapsed since the loose sheet appeared */

/* Loose-sheet preview geometry and timing: unscaled 112x84 plate with a 5 px
 * gilded paper border, kept below y=130 and slightly right of center. */
#define SHEET_PAD 5
#define SHEET_W (BOOK_PLATE_W + SHEET_PAD * 2)
#define SHEET_H (BOOK_PLATE_H + SHEET_PAD * 2)
#define SHEET_X 182
#define SHEET_Y 132
#define SHEET_IN 24                  /* 0.4 s rise and fade-in */
#define SHEET_HOLD 174               /* ~2.9 s before departing */
#define SHEET_TICKS 216              /* 3.6 s total */

/* Book geometry on the 320 x 236 display (all 12-bit colours are 0x0BGR). */
#define BK_X 26
#define BK_Y 37
#define BK_W 268
#define BK_H 162
#define PG_Y 46
#define PG_W 122
#define PG_H 142
#define PG_LX 37
#define PG_RX 161
#define MAP_LX (PG_LX + 6)           /* left map half sits flush to spine at x=159 */
#define MAP_RX PG_RX                 /* right map half begins flush at spine x=161 */
#define MAP_Y  (PG_Y + 8)
#define MAP_SIGNS 7
#define MAP_STARS 8

#define MARKS_Y 191
#define LEAF_TICKS 16                /* a leaf takes so long from one side to the other */

/* Centers of the seven sky signs in full-spread map coordinates (234 x 126), in
 * sign_world order: sprout, wave, kite, wheel, bell, flame, house. */
static short map_sign_x[MAP_SIGNS] = {69, 44, 180, 151, 104, 18, 213};
static short map_sign_y[MAP_SIGNS] = {16, 29, 24, 16, 18, 18, 18};

/* Coat-on-hook cloth cover, yellowed parchment, sepia ink, crimson ribbon, gold edge. */
#define COL_CLOTH_DARK 0x322
#define COL_CLOTH_MAIN 0x543
#define COL_CLOTH_TRIM 0x765
#define COL_STACK_OUT  0x8ab
#define COL_STACK_IN   0x9bc
#define COL_PAPER_OUT  0xbde
#define COL_PAPER_IN   0xdef
#define COL_GUTTER_1   0xacd
#define COL_GUTTER_2   0x9bc
#define COL_GUTTER_3   0x567
#define COL_SPINE      0x223
#define COL_RIBBON_DK  0x226
#define COL_RIBBON_MD  0x339
#define COL_RIBBON_LT  0x45b
#define COL_STAR_DARK  0x234
#define COL_STAR_CORE  0x123
#define COL_GOLD_EDGE  0x7df
#define COL_GOLD_DIM   0x6ad

/* Return 1 when the player stands inside or directly at the house walls. */
static int in_house(void){
  return st.world == WORLD_ISLAND &&
         pl.x >= (112 << FIX_SHIFT) && pl.x <= (129 << FIX_SHIFT) &&
         pl.z >= (143 << FIX_SHIFT) && pl.z <= (157 << FIX_SHIFT);
}

/* Return 1 when the player is near the house on the island (yard + interior). */
static int near_house(void){
  return st.world == WORLD_ISLAND &&
         pl.x >= (109 << FIX_SHIFT) && pl.x <= (132 << FIX_SHIFT) &&
         pl.z >= (135 << FIX_SHIFT) && pl.z <= (159 << FIX_SHIFT);
}

/* Return 1 if page is one of the two opening island-map plates. */
static int is_map_page(int page){
  return page == BOOK_PAGE_MAP_L || page == BOOK_PAGE_MAP_R;
}

/* Build the ordered list of page IDs currently in the book: the two-page island map
 * first, then scenes 0..14, with ending plates 15/16 appended when reached. */
static int build_slots(int* slots){
  int n = 0;
  slots[n++] = BOOK_PAGE_MAP_L;
  slots[n++] = BOOK_PAGE_MAP_R;
  for (int i = 0; i < BOOK_SCENE_PAGES; ++i) slots[n++] = i;
  if (st.book_have & (1u << BOOK_PAGE_END1)) slots[n++] = BOOK_PAGE_END1;
  if (st.book_have & (1u << BOOK_PAGE_END2)) slots[n++] = BOOK_PAGE_END2;
  return n;
}

/* Number of two-page spreads for the current book length. */
static int spread_count(void){
  int slots[BOOK_PAGES];
  int n = build_slots(slots);
  return (n + 1) / 2;
}

/* Mark both visible pages on the current spread as looked at if already unlocked. */
static void mark_spread_seen(void){
  int slots[BOOK_PAGES];
  int n = build_slots(slots);
  for (int side = 0; side < 2; ++side){
    int idx = spread * 2 + side;
    if (idx >= n) continue;
    int page = slots[idx];
    if (is_map_page(page)) continue;
    if (st.book_have & (1u << page)) st.book_seen |= 1u << page;
  }
  if (!book_has_new()){
    armed = 0;
    stirring = 0;
  }
}

int book_has_new(void){
  return (st.book_have & ~st.book_seen) != 0;
}

int book_open(void){
  return open_now;
}

int book_stirring(void){
  return stirring && book_has_new();
}

void book_unlock_scene(int world, int shard_num){
  for (int i = 0; i < BOOK_SCENE_PAGES; ++i){
    if (page_keys[i].world == world && page_keys[i].shard == shard_num){
      unsigned bit = 1u << i;
      if (st.book_have & bit) return;
      st.book_have |= bit;
      /* Show the newly drawn plate briefly as a loose gilded sheet from the book. */
      sheet_page = i;
      sheet_world = world;
      sheet_time = 0;
      audio_effect(SFX_ROOT_RETRACT, 65);
      /* If unlocked while already near the house, do not stir until the player leaves and returns. */
      if (!near_house()) armed = 1;
      return;
    }
  }
}

void book_unlock_ending(int which){
  int page = which == 1 ? BOOK_PAGE_END1 : which == 2 ? BOOK_PAGE_END2 : -1;
  if (page < 0) return;
  unsigned bit = 1u << page;
  if (st.book_have & bit) return;
  st.book_have |= bit;
  armed = 1;
}

void book_home_enter(void){
  was_inside = in_house();
  if (book_has_new()){
    armed = 1;
    stirring = was_inside ? 1 : 0;
  } else {
    armed = 0;
    stirring = 0;
  }
}

void book_home_tick(void){
  int inside = in_house();
  if (!book_has_new()){
    armed = 0;
    stirring = 0;
    was_inside = inside;
    return;
  }
  /* Once the player leaves the house yard, arm the next return into the house. */
  if (!near_house()) armed = 1;
  if (inside && !was_inside && armed){
    stirring = 1;
  }
  was_inside = inside;
}

void book_open_ui(void){
  if (open_now) return;
  int slots[BOOK_PAGES];
  int n = build_slots(slots);
  /* Land on the newest unlocked scene/ending page not yet looked at, or the opening map. */
  int target = 0;
  for (int i = n - 1; i >= 0; --i){
    int page = slots[i];
    if (is_map_page(page)) continue;
    if ((st.book_have & (1u << page)) && !(st.book_seen & (1u << page))){
      target = i / 2;
      break;
    }
  }
  spread = target;
  turning = 0;
  open_now = 1;
  guard = 10;
  hud_hint(HINT_BOOK);
  audio_effect(SFX_ROOT_RETRACT, 75);
}

void book_close(void){
  if (!open_now) return;
  mark_spread_seen();
  open_now = 0;
  audio_effect(SFX_ROOT_RETRACT, 60);
}

void book_tick(struct Input* in){
  if (!open_now) return;
  if (guard > 0) guard -= 1;
  if (turning > 0) turning -= 1;
  int total = spread_count();
  int turn = 0;
  if ((in->pressed & (IN_LEFT | IN_DIG)) || in->scroll < 0) turn = -1;
  else if ((in->pressed & (IN_RIGHT | IN_PUT)) || in->scroll > 0) turn = 1;
  if (turn){
    int next = fx_clamp(spread + turn, 0, total - 1);
    if (next != spread){
      mark_spread_seen();
      from_spread = spread;
      spread = next;
      turning = LEAF_TICKS;
      hud_hint_done(HINT_BOOK);
      audio_effect(SFX_ROOT_RETRACT, 80);
    }
  }
  if (guard == 0 && (in->pressed & (IN_USE | IN_MENU | IN_FORWARD | IN_BACK))){
    book_close();
  }
}

/* Queue a FLAT_PAGE drawing from g_book onto the frame with optional fade (0..7). */
static void put_plate(struct Frame* f, int page, int x, int y, int fade){
  if (f->flats >= FLATS_MAX) return;
  struct Flat* t = &f->flat[f->flats++];
  t->kind = FLAT_PAGE;
  t->what = (short)page;
  t->x = (short)x;
  t->y = (short)y;
  t->w = 0;
  t->h = 0;
  t->colour = 0;
  t->fade = (short)fade;
}

/* Advance the loose-sheet preview timer, cancelling if the book opens or world changes. */
void book_sheet_tick(void){
  if (sheet_page < 0) return;
  if (open_now || st.world != sheet_world || pl.lost){
    sheet_page = -1;
    return;
  }
  sheet_time += 1;
  if (sheet_time >= SHEET_TICKS) sheet_page = -1;
}

/* Draw the newly unlocked scene plate as a loose gilded sheet of book paper low and
 * slightly right of center; on the island it drifts away toward the house as it fades. */
void book_sheet_draw(struct Frame* f){
  if (sheet_page < 0 || open_now || home_spy_open() || game_choosing() || pl.lost) return;
  int sx = SHEET_X;
  int sy = SHEET_Y;
  int fade = 0;
  if (sheet_time < SHEET_IN){
    int left = SHEET_IN - sheet_time;
    fade = fx_clamp(left / 3, 0, 8);
    sy += left / 2;
  } else if (sheet_time > SHEET_HOLD){
    int out = sheet_time - SHEET_HOLD;
    fade = fx_clamp(out / 5, 0, 8);
    if (st.world == WORLD_ISLAND){
      int dx = (120 << FIX_SHIFT) + FIX_HALF - pl.x;
      int dz = (150 << FIX_SHIFT) + FIX_HALF - pl.z;
      int far = fx_max(fx_near_hypot(dx, dz), FIX_ONE);
      int ux = fx_div(dx, far);
      int uz = fx_div(dz, far);
      int c = fx_cos(pl.yaw >> 4);
      int s = fx_sin(pl.yaw >> 4);
      int fwd = FXMUL(ux, c) + FXMUL(uz, s);
      int right = FXMUL(uz, c) - FXMUL(ux, s);
      sx += (right * out * 2) >> FIX_SHIFT;
      sy -= (fwd * out) >> FIX_SHIFT;
    }
  }
  if (fade >= 8) return;
  if (fade < 5) hud_dim(f, sx + 2, sy + 2, SHEET_W, SHEET_H, 5 + (fade >> 1));
  hud_box(f, sx, sy, SHEET_W, SHEET_H, COL_PAPER_OUT, fade);
  hud_box(f, sx + 3, sy + 3, SHEET_W - 6, SHEET_H - 6, COL_PAPER_IN, fade);
  /* Fine double gilded border around all four edges, matching a newly added book page. */
  hud_box(f, sx + 1, sy + 1, SHEET_W - 2, 1, COL_GOLD_EDGE, fade);
  hud_box(f, sx + 2, sy + 2, SHEET_W - 4, 1, COL_GOLD_DIM, fade);
  hud_box(f, sx + 1, sy + SHEET_H - 2, SHEET_W - 2, 1, COL_GOLD_EDGE, fade);
  hud_box(f, sx + 2, sy + SHEET_H - 3, SHEET_W - 4, 1, COL_GOLD_DIM, fade);
  hud_box(f, sx + 1, sy + 1, 1, SHEET_H - 2, COL_GOLD_EDGE, fade);
  hud_box(f, sx + 2, sy + 2, 1, SHEET_H - 4, COL_GOLD_DIM, fade);
  hud_box(f, sx + SHEET_W - 2, sy + 1, 1, SHEET_H - 2, COL_GOLD_EDGE, fade);
  hud_box(f, sx + SHEET_W - 3, sy + 2, 1, SHEET_H - 4, COL_GOLD_DIM, fade);
  put_plate(f, sheet_page, sx + SHEET_PAD, sy + SHEET_PAD, fade);
}

/* Draw a small dark four-point star socket centered on an unseen page. */
static void draw_empty_star(struct Frame* f, int cx, int cy){
  hud_box(f, cx,     cy - 7, 1, 15, COL_STAR_DARK, 0);
  hud_box(f, cx - 7, cy,     15, 1, COL_STAR_DARK, 0);
  hud_box(f, cx - 1, cy - 4, 3, 9,  COL_STAR_DARK, 0);
  hud_box(f, cx - 4, cy - 1, 9, 3,  COL_STAR_DARK, 0);
  hud_box(f, cx - 2, cy - 2, 5, 5,  COL_STAR_DARK, 0);
  hud_box(f, cx - 1, cy - 2, 3, 5,  COL_STAR_CORE, 0);
  hud_box(f, cx - 2, cy - 1, 5, 3,  COL_STAR_CORE, 0);
}

/* Draw a fine gilded edge along the outer borders of an unlooked-at page. */
static void draw_gold_edge(struct Frame* f, int px, int is_right){
  int x0 = is_right ? px + 3 : px + 1;
  int len = PG_W - 4;
  hud_box(f, x0, PG_Y + 1, len, 1, COL_GOLD_EDGE, 0);
  hud_box(f, x0, PG_Y + 2, len, 1, COL_GOLD_DIM, 0);
  hud_box(f, x0, PG_Y + PG_H - 2, len, 1, COL_GOLD_EDGE, 0);
  hud_box(f, x0, PG_Y + PG_H - 3, len, 1, COL_GOLD_DIM, 0);
  int ox = is_right ? px + PG_W - 2 : px + 1;
  int ix = is_right ? px + PG_W - 3 : px + 2;
  hud_box(f, ox, PG_Y + 1, 1, PG_H - 2, COL_GOLD_EDGE, 0);
  hud_box(f, ix, PG_Y + 2, 1, PG_H - 4, COL_GOLD_DIM, 0);
}

/* Draw the sky signs belonging to one half of the opening island map (side 0: left,
 * side 1: right). Signs shine in their sky colour during the first evening and whenever
 * their world's heart is awake; otherwise they appear as dark sepia ink stars. */
static void draw_map_signs(struct Frame* f, int side){
  int first_evening = !(st.worlds[WORLD_ISLAND].flags & 1);
  for (int s = 0; s < MAP_SIGNS; ++s){
    int on_right = map_sign_x[s] >= BOOK_MAP_W;
    if (on_right != side) continue;
    int lit = first_evening || ((st.worlds[sign_world[s]].suns & 1) != 0);
    int col = sign_colour[s];
    for (int k = 0; k < MAP_STARS; ++k){
      int sx = MAP_LX + map_sign_x[s] + sign_stars[(s * MAP_STARS + k) * 2];
      int sy = MAP_Y + map_sign_y[s] - sign_stars[(s * MAP_STARS + k) * 2 + 1];
      if (lit){
        hud_box(f, sx - 2, sy - 2, 5, 5, col, 5);
        hud_box(f, sx - 1, sy - 1, 3, 3, col, 1);
        hud_box(f, sx,     sy,     1, 1, 0xFFF, 0);
      } else {
        hud_box(f, sx - 1, sy,     3, 1, COL_STAR_DARK, 2);
        hud_box(f, sx,     sy - 1, 1, 3, COL_STAR_DARK, 2);
        hud_box(f, sx,     sy,     1, 1, COL_STAR_CORE, 0);
      }
    }
  }
}

/* Draw one open page (left: side 0, right: side 1). */
static void draw_page(struct Frame* f, int px, int side, int page, int is_endpaper){
  /* Base yellowed parchment and brighter warm paper body. */
  hud_box(f, px, PG_Y, PG_W, PG_H, COL_PAPER_OUT, 0);
  hud_box(f, px + (side ? 6 : 4), PG_Y + 4, PG_W - 10, PG_H - 8, COL_PAPER_IN, 0);
  /* Gentle curved gutter shadow descending into the center spine. */
  if (side == 0){
    hud_box(f, px + PG_W - 6, PG_Y, 3, PG_H, COL_GUTTER_1, 0);
    hud_box(f, px + PG_W - 3, PG_Y, 2, PG_H, COL_GUTTER_2, 0);
    hud_box(f, px + PG_W - 1, PG_Y, 1, PG_H, COL_GUTTER_3, 0);
  } else {
    hud_box(f, px, PG_Y, 1, PG_H, COL_GUTTER_3, 0);
    hud_box(f, px + 1, PG_Y, 2, PG_H, COL_GUTTER_2, 0);
    hud_box(f, px + 3, PG_Y, 3, PG_H, COL_GUTTER_1, 0);
  }
  if (is_endpaper) return;
  if (is_map_page(page)){
    put_plate(f, page, side ? MAP_RX : MAP_LX, MAP_Y, 0);
    /* Soft curved gutter shadow over the inner four columns of the map plate. */
    if (side == 0){
      hud_dim(f, PG_LX + PG_W - 4, MAP_Y, 2, BOOK_MAP_H, 7);
      hud_dim(f, PG_LX + PG_W - 2, MAP_Y, 2, BOOK_MAP_H, 6);
    } else {
      hud_dim(f, PG_RX,     MAP_Y, 2, BOOK_MAP_H, 6);
      hud_dim(f, PG_RX + 2, MAP_Y, 2, BOOK_MAP_H, 7);
    }
    draw_map_signs(f, side);
    return;
  }
  int have = (st.book_have & (1u << page)) != 0;
  int fresh = have && !(st.book_seen & (1u << page));
  if (have){
    int plate_x = px + (PG_W - BOOK_PLATE_W) / 2 + (side ? 1 : -1);
    int plate_y = PG_Y + (PG_H - BOOK_PLATE_H) / 2 - 2;
    put_plate(f, page, plate_x, plate_y, 0);
    if (fresh) draw_gold_edge(f, px, side);
  } else {
    draw_empty_star(f, px + PG_W / 2, PG_Y + PG_H / 2);
  }
}

/* The leaf that is turned, seen from the edge that comes near: so wide it is now, on the
 * right of the spine or on the left. */
static void draw_leaf(struct Frame* f, int right, int wide){
  if (wide < 2) return;
  int x = right ? PG_RX : PG_LX + PG_W - wide;
  int lift = 4 - wide * 4 / PG_W;
  hud_box(f, x, PG_Y - lift, wide, PG_H + lift * 2, COL_PAPER_OUT, 0);
  hud_box(f, right ? x + wide - 3 : x, PG_Y - lift, 3, PG_H + lift * 2, COL_PAPER_IN, 0);
  hud_box(f, right ? x + wide : x - 2, PG_Y - lift, 2, PG_H + lift * 2, COL_GUTTER_2, 0);
}

/* One mark a page along the bottom of the cover, in pairs: full for a drawing, an outline
 * for an empty page, gold for one that has not been looked at, and a gold line under the
 * two that lie open. */
static void draw_marks(struct Frame* f, int* slots, int n){
  int x = (VIEW_W - (n * 7 + (n + 1) / 2 * 5)) / 2;
  for (int i = 0; i < n; ++i){
    int map = is_map_page(slots[i]);
    int have = map || (st.book_have >> slots[i] & 1) != 0;
    int fresh = !map && have && !(st.book_seen >> slots[i] & 1);
    hud_box(f, x, MARKS_Y, 5, 5, fresh ? COL_GOLD_EDGE : have ? COL_PAPER_IN : COL_CLOTH_TRIM, 0);
    if (!have) hud_box(f, x + 1, MARKS_Y + 1, 3, 3, COL_CLOTH_DARK, 0);
    if (i / 2 == spread && !(i & 1)) hud_box(f, x - 1, MARKS_Y + 6, i + 1 < n ? 14 : 7, 1, COL_GOLD_EDGE, 0);
    x += i & 1 ? 12 : 7;
  }
}

void book_draw(struct Frame* f){
  if (!open_now) return;
  int slots[BOOK_PAGES];
  int n = build_slots(slots);
  int total = (n + 1) / 2;

  /* Gently darken the world behind the book and drop a soft shadow under the cover. */
  hud_dim(f, 0, 0, VIEW_W, VIEW_H, 4);
  hud_dim(f, BK_X + 4, BK_Y + 4, BK_W, BK_H, 2);

  /* Cloth-bound cover in the colour of the coat on the hook. */
  hud_box(f, BK_X, BK_Y, BK_W, BK_H, COL_CLOTH_DARK, 0);
  hud_box(f, BK_X + 2, BK_Y + 2, BK_W - 4, BK_H - 4, COL_CLOTH_MAIN, 0);
  hud_box(f, BK_X + 4, BK_Y + 4, BK_W - 8, 1, COL_CLOTH_TRIM, 0);
  hud_box(f, BK_X + 4, BK_Y + BK_H - 5, BK_W - 8, 1, COL_CLOTH_TRIM, 0);

  /* Layered page-stack edges peeking beyond the open leaves. */
  hud_box(f, PG_LX - 4, PG_Y - 2, PG_W * 2 + 10, PG_H + 5, COL_STACK_OUT, 0);
  hud_box(f, PG_LX - 2, PG_Y - 1, PG_W * 2 + 6, PG_H + 3, COL_STACK_IN, 0);

  /* Left and right open pages. */
  /* While a leaf turns, the side from which it comes shows already what was under it, and
   * the other one still what it will cover. */
  int ahead = spread > from_spread;
  int l_idx = (turning && ahead ? from_spread : spread) * 2;
  int r_idx = (turning && !ahead ? from_spread : spread) * 2 + 1;
  draw_page(f, PG_LX, 0, l_idx < n ? slots[l_idx] : -1, l_idx >= n);
  draw_page(f, PG_RX, 1, r_idx < n ? slots[r_idx] : -1, r_idx >= n);
  if (turning){
    int half = LEAF_TICKS / 2;
    int gone = LEAF_TICKS - turning;
    draw_leaf(f, gone < half ? ahead : !ahead, PG_W * (gone < half ? half - gone : gone - half) / half);
  }

  /* Center binding spine and hanging crimson silk ribbon bookmark. */
  hud_box(f, PG_LX + PG_W, PG_Y - 2, 2, PG_H + 5, COL_SPINE, 0);
  hud_box(f, PG_LX + PG_W, PG_Y - 3, 2, PG_H + 10, COL_RIBBON_MD, 0);
  hud_box(f, PG_LX + PG_W + 1, PG_Y - 2, 1, PG_H + 8, COL_RIBBON_LT, 0);
  /* Swallowtail ribbon end hanging softly below the bottom cover. */
  hud_box(f, PG_LX + PG_W - 1, BK_Y + BK_H - 4, 4, 15, COL_RIBBON_DK, 0);
  hud_box(f, PG_LX + PG_W, BK_Y + BK_H - 4, 2, 14, COL_RIBBON_MD, 0);
  hud_box(f, PG_LX + PG_W - 1, BK_Y + BK_H + 11, 1, 3, COL_RIBBON_DK, 0);
  hud_box(f, PG_LX + PG_W + 2, BK_Y + BK_H + 11, 1, 3, COL_RIBBON_DK, 0);

  /* Subtle corner turn hints on outer bottom corners, plus A/D key hints until a page has been turned once. */
  int hfade = hud_hint_fade(HINT_BOOK);
  if (hfade < 8){
    hud_icon(f, ICON_KEY_A, PG_LX + 4, PG_Y + PG_H - 16, spread > 0 ? hfade : fx_max(hfade, 4));
    hud_icon(f, ICON_KEY_D, PG_RX + PG_W - 17, PG_Y + PG_H - 16, spread + 1 < total ? hfade : fx_max(hfade, 4));
  } else {
    if (spread > 0){
      hud_box(f, PG_LX + 4, PG_Y + PG_H - 7, 4, 1, COL_GUTTER_3, 0);
      hud_box(f, PG_LX + 4, PG_Y + PG_H - 6, 3, 1, COL_GUTTER_2, 0);
      hud_box(f, PG_LX + 4, PG_Y + PG_H - 5, 2, 1, COL_GUTTER_1, 0);
    }
    if (spread + 1 < total){
      hud_box(f, PG_RX + PG_W - 8, PG_Y + PG_H - 7, 4, 1, COL_GUTTER_3, 0);
      hud_box(f, PG_RX + PG_W - 7, PG_Y + PG_H - 6, 3, 1, COL_GUTTER_2, 0);
      hud_box(f, PG_RX + PG_W - 6, PG_Y + PG_H - 5, 2, 1, COL_GUTTER_1, 0);
    }
  }

  draw_marks(f, slots, n);
}
