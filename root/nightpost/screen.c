/* The foreground desk writes borrowed user mappings for the 80x60 text layer
 * (0x7FBD000..0x7FBF57F), glyphs (0x7FE8000..0x7FEFFFF), and complete pixel
 * rows 0..235 (0x7FC0000..0x7FE4DFF).
 * The application owns its RAM backdrop. The VGA device reads the mappings
 * as they are updated. Frame boundaries pace writes; scanout atomicity is
 * unspecified. The shell reclaims the display after the process exits. */
#include "nightpost.h"
#include "cab.h"
#include "font.h"
#include "landscape.h"
#include "sound.h"
#include "../crt/print.h"
#include "../crt/sys.h"
#include "../crt/vga.h"

#define TILE_BLANK 255
#define TILE_INK 0xC000
#define TILE_CLEAR 0xF000
#define TITLE_LETTER_SCALE 5
#define CAB_FRAME_STEP 4
#define POSTCARD_END 194
#define PLAN_PIXELS 1024
#define ENGINE_RADIUS 13
#define ENGINE_CELLS 729 /* The full 27 by 27 rotation grid bounds the sparse list. */
#define ENGINE_COLS 26
#define ENGINE_ROWS 9
#define ENGINE_MATERIALS 9
#define ENGINE_INK_BITS 4
#define ENGINE_UNIT 256
#define PANEL_INK 0x211
#define PANEL_LINE 0x653
#define PANEL_HIGH 0x432
#define PAPER 0xADF
#define INK 0x212
#define RAIL_BED 0x433
#define RAIL_STEEL 0x876
#define RAIL_GLINT 0xA98
#define BOARD_RAIL 0xDCB
#define LAMP_GOLD 0x6CF
#define LAMP_RED 0x55E
#define LAMP_GREEN 0x9E5
#define TEXT_PAPER 0xFE
#define TEXT_MUTED 0x93
#define TEXT_MINT 0x7E
#define TEXT_AMBER 0xF9
#define TEXT_RED 0xEE
#define TEXT_SILVER 0xB7

/* The integer walker also records transient pixels for each diagram overlay. */
enum StrokeStyle { STROKE_WIRE, STROKE_RAIL, STROKE_PLAN, STROKE_CARD, STROKE_ALERT };

/* A sprite's footprint is restored from the cached map before repainting. */
struct Damage {
  int left;
  int top;
  int right;
  int bottom;
};

/* A rotated sprite stores only its painted pixels and their palette entries. */
struct EngineSprite {
  unsigned marks[ENGINE_CELLS];
  int count;
};

/* The engine and its numbered token share the interpolated track position. */
struct EnginePosition {
  int x;
  int y;
  int tag_y;
  int heading;
};

/* Bcc uses a literal array length for the 320 by 236 pixel backdrop. */
static unsigned short backdrop[75520];
static unsigned short tile_cache[FB_NUM_TILES];
static volatile unsigned short *pixels;
static volatile unsigned short *pixel_fb;
static volatile unsigned short *tile_fb;
static unsigned short postcard[POSTCARD_TRAIN_H][POSTCARD_TRAIN_W];
/* Bcc requires a literal for the 208 by 117 windshield allocation. */
static unsigned short windshield[24336];
static int cab_drawn;
static unsigned cab_frame;
static int cab_focus;
static int plan_pixels[PLAN_PIXELS];
static int plan_count;
/* One footprint per train, switch, and signal, plus incident and pointer. */
static struct Damage damage[32];
static int damage_count;
static const unsigned short colors[4] = {0x78F, 0x5CF, 0xAE5, 0xFB9};
static const unsigned short shadows[4] = {0x336, 0x356, 0x563, 0x755};
static const unsigned char inks[4] = {0xF2, 0xF9, 0x7E, 0xB7};
static const char *const yards[4] = {"ROSE", "GOLD", "JADE", "IRIS"};

/* A plan view of the tender, cab windows, boiler, and lit pilot at the right. */
static const char engine_face[ENGINE_ROWS][27] = {
  "                          ",
  "             111111       ",
  "  1111111  1133333111     ",
  " 122222211134443333511    ",
  " 162232211133484333355777 ",
  " 122222211134443333511    ",
  "  1111111  1122222111     ",
  "             111111       ",
  "                          "
};
static struct EngineSprite engines[8];

/* Packed 3x5 glyphs for route chips, independent of the hardware text grid. */
static const unsigned small_digits[10] = {
  0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249,
  0x7BEF, 0x7BCF
};
static const unsigned small_yards[4] = {0x6BA5, 0x79EF, 0x324E, 0x7497};
static const unsigned small_signals[8] = {
  0x2BED, 0x79CF, 0x6B6E, 0x79E4, 0x796F, 0x324E, 0x5BAD, 0x4927
};

/* Pixel offsets are 320*y+x, using the documented 320-pixel stride. */
static int offset(int x, int y) {
  return (y << 8) + (y << 6) + x;
}

/* Write one clipped RGB444 pixel to the current drawing surface. */
static void dot(int x, int y, unsigned short color) {
  if ((unsigned)x < DESK_WIDTH && (unsigned)y < DESK_HEIGHT) {
    pixels[offset(x, y)] = color;
  }
}

/* Fill a clipped rectangle using contiguous halfword writes along each row. */
static void box(int x, int y, int w, int h, unsigned short color) {
  int right = x + w;
  int bottom = y + h;
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (right > DESK_WIDTH) right = DESK_WIDTH;
  if (bottom > DESK_HEIGHT) bottom = DESK_HEIGHT;
  for (int row = y; row < bottom; ++row) {
    volatile unsigned short *line = pixels + offset(x, row);
    for (int col = x; col < right; ++col) *line++ = color;
  }
}

/* Draw the bevel of a painted metal panel. */
static void panel(int x, int y, int w, int h) {
  box(x + 1, y + 2, w, h, INK);
  box(x, y, w, h, PANEL_LINE);
  box(x + 1, y + 1, w - 2, h - 2, PANEL_INK);
  box(x + 2, y + 2, w - 4, 1, PANEL_HIGH);
  dot(x + 2, y + 2, RAIL_GLINT);
  dot(x + w - 3, y + 2, RAIL_GLINT);
  dot(x + 2, y + h - 3, RAIL_STEEL);
  dot(x + w - 3, y + h - 3, RAIL_STEEL);
}

/* Upload a text entry only when its glyph or RGB332 ink has changed. */
static void letter(int x, int y, int c, int color) {
  int row = y >> 2;
  int col = x >> 2;
  if ((unsigned)col >= TILE_ROW_WIDTH || (unsigned)row >= TILE_COL_HEIGHT) return;
  int index = (row << 6) + (row << 4) + col;
  unsigned short value = c == ' ' ? TILE_BLANK : (color << 8) | c;
  if (tile_cache[index] != value) {
    tile_cache[index] = value;
    tile_fb[index] = value;
  }
}

/* Set a full-width text field, erasing any unused glyph slots from last frame. */
static void field(int x, int y, int width, const char *text, int color) {
  for (int i = 0; i < width; ++i) {
    int c = *text;
    if (c) ++text;
    letter(x, y, c ? c : ' ', color);
    x += 4;
  }
}

/* Render a compact two-digit counter with stable width. */
static void two_digits(int x, int y, int n, int color) {
  letter(x, y, '0' + (n / 10) % 10, color);
  letter(x + 4, y, '0' + n % 10, color);
}

/* Leading zeros preserve the exact four digits of a shareable run code. */
static void four_digits(int x, int y, int n, int color) {
  two_digits(x, y, n / 100, color);
  two_digits(x + 8, y, n % 100, color);
}

/* A receipt can retain more than 99 recoveries from a long dispatch. */
static void recovery_count(int x, int y, int n, int color) {
  letter(x, y, n >= 100 ? '0' + n / 100 : ' ', color);
  two_digits(x + 4, y, n, color);
}

/* Match the simulation's tenths so departures on the same second stay distinct. */
static void time_label(int x, int y, int ticks, int color) {
  int seconds = ticks / RAIL_HZ;
  if (seconds >= 1000) {
    field(x, y, 5, " 999+", color);
    return;
  }
  letter(x, y, seconds >= 100 ? '0' + seconds / 100 : ' ', color);
  two_digits(x + 4, y, seconds, color);
  letter(x + 12, y, '.', color);
  letter(x + 16, y, '0' + ticks % RAIL_HZ, color);
}

/* Sign the seconds a predicted arrival leaves before its deadline. */
static void slack_label(int x, int y, int ticks) {
  int color = ticks < 0 ? TEXT_RED : TEXT_MINT;
  letter(x, y, ticks < 0 ? '-' : '+', color);
  time_label(x + 4, y, ticks < 0 ? -ticks : ticks, color);
}

/* Draw a 3x5 label inside small physical objects on the map. */
static void tiny(int x, int y, unsigned bits, unsigned short color) {
  unsigned mask = 1u << 14;
  for (int row = 0; row < 5; ++row) {
    for (int col = 0; col < 3; ++col) {
      if (bits & mask) dot(x + col, y + row, color);
      mask >>= 1;
    }
  }
}

/* Compute the span of a segment without floating point. */
static int magnitude(int n) {
  return n < 0 ? -n : n;
}

/* Round a signed fixed-point coordinate to its nearest sprite pixel. */
static int engine_coord(int fixed) {
  int pixel = (magnitude(fixed) + ENGINE_UNIT / 2) / ENGINE_UNIT;
  return fixed < 0 ? -pixel : pixel;
}

/* Inverse sampling fills diagonal silhouettes without leaving pixel holes. */
static void prepare_engines(void) {
  /* Diagonal components are cos(45 degrees) rounded to eight fraction bits. */
  static const int east[8] = {256, 181, 0, -181, -256, -181, 0, 181};
  static const int south[8] = {0, 181, 256, 181, 0, -181, -256, -181};
  for (int heading = 0; heading < 8; ++heading) {
    struct EngineSprite *sprite = engines + heading;
    sprite->count = 0;
    for (int y = -ENGINE_RADIUS; y <= ENGINE_RADIUS; ++y) {
      for (int x = -ENGINE_RADIUS; x <= ENGINE_RADIUS; ++x) {
        int along = engine_coord(x * east[heading] + y * south[heading]) + ENGINE_COLS / 2;
        int across = engine_coord(y * east[heading] - x * south[heading]) + ENGINE_ROWS / 2;
        if ((unsigned)along >= ENGINE_COLS || (unsigned)across >= ENGINE_ROWS) continue;
        int ink = engine_face[across][along];
        if (ink <= '0' || ink >= '0' + ENGINE_MATERIALS) continue;
        unsigned at = offset(x + ENGINE_RADIUS, y + ENGINE_RADIUS);
        sprite->marks[sprite->count++] = (at << ENGINE_INK_BITS) | (ink - '0');
      }
    }
  }
}

/* Remember a single overlay pixel so long diagonals need no rectangle clear. */
static void overlay_dot(int x, int y, unsigned short color) {
  if (plan_count < PLAN_PIXELS && (unsigned)x < DESK_WIDTH && (unsigned)y < DESK_HEIGHT) {
    int at = offset(x, y);
    plan_pixels[plan_count++] = at;
    pixels[at] = color;
  }
}

/* Draw ties under the rails and keep dashed routes beside the running line. */
static void stroke(int x, int y, int x2, int y2, unsigned short color, int style) {
  int dx = magnitude(x2 - x);
  int dy = magnitude(y2 - y);
  int sx = x < x2 ? 1 : -1;
  int sy = y < y2 ? 1 : -1;
  int err = dx - dy;
  int step = 0;
  while (1) {
    if (style == STROKE_RAIL) {
      if (dx >= dy) {
        if ((step & 3) == 0) box(x, y - 2, 1, 5, RAIL_BED);
        dot(x, y - 1, RAIL_STEEL);
        dot(x, y, RAIL_BED);
        dot(x, y + 1, color);
      } else {
        if ((step & 3) == 0) box(x - 2, y, 5, 1, RAIL_BED);
        dot(x - 1, y, RAIL_STEEL);
        dot(x, y, RAIL_BED);
        dot(x + 1, y, color);
      }
    } else if (style == STROKE_PLAN || style == STROKE_CARD) {
      int span = step & 7;
      if (span < (style == STROKE_CARD ? 6 : 4)) {
        int side_x = dx < dy;
        int side_y = dx >= dy;
        overlay_dot(x + 2 * side_x, y + 2 * side_y, color);
        if (style == STROKE_CARD) overlay_dot(x + 3 * side_x, y + 3 * side_y, color);
      }
    } else if (style == STROKE_ALERT) {
      if ((step & 7) < 5) {
        overlay_dot(x, y, color);
        overlay_dot(x - (dx < dy), y - (dx >= dy), color);
      }
    } else {
      dot(x, y, color);
    }
    if (x == x2 && y == y2) break;
    int move = err + err;
    if (move > -dy) { x += sx; err -= dy; }
    if (move < dx) { y += sy; err += dx; }
    ++step;
  }
}

/* Remember the clipped footprint of one dynamic element for the next frame. */
static void dirty(int x, int y, int w, int h) {
  if (x >= DESK_WIDTH || y >= DESK_HEIGHT || x + w <= 0 || y + h <= 0 ||
      damage_count >= (int)(sizeof(damage) / sizeof(damage[0]))) return;
  struct Damage *area = damage + damage_count++;
  area->left = x > 0 ? x : 0;
  area->top = y > 0 ? y : 0;
  area->right = x + w < DESK_WIDTH ? x + w : DESK_WIDTH;
  area->bottom = y + h < DESK_HEIGHT ? y + h : DESK_HEIGHT;
}

/* Restore the sparse forecast and sprite damage from the current scenery.
 * The windshield has its own RAM backing while it occupies the map area. */
static void restore_damage(void) {
  for (int i = 0; i < plan_count; ++i) {
    int at = plan_pixels[i];
    pixel_fb[at] = backdrop[at];
  }
  plan_count = 0;
  for (int i = 0; i < damage_count; ++i) {
    const struct Damage *a = damage + i;
    for (int y = a->top; y < a->bottom; ++y) {
      const unsigned short *source = backdrop + offset(a->left, y);
      volatile unsigned short *target = pixel_fb + offset(a->left, y);
      if (cab_drawn && (unsigned)(y - CAB_Y) < CAB_HEIGHT) {
        const unsigned short *inside = windshield + (y - CAB_Y) * CAB_WIDTH;
        for (int x = a->left; x < a->right; ++x) {
          *target++ = (unsigned)(x - CAB_X) < CAB_WIDTH ? inside[x - CAB_X] : *source;
          ++source;
        }
      } else {
        for (int x = a->left; x < a->right; ++x) *target++ = *source++;
      }
    }
  }
  damage_count = 0;
}

/* Print a letterpress layer beneath the title's painted face. */
static void large_word(int x, int y, const char *word, int size, unsigned short face) {
  for (; *word; ++word) {
    for (int row = 0; row < 7; ++row) {
      unsigned bits = upper_face[*word - 'A'][row];
      for (int col = 0; col < 5; ++col) {
        if (bits & (16u >> col)) {
          box(x + col * size, y + row * size, size, size, face);
        }
      }
    }
    x += 6 * size;
  }
}

/* Display fixed-width codes and receipt scores in the enlarged ledger face. */
static void large_digits(int x, int y, int number, int size, unsigned short face) {
  for (int digit = 3; digit >= 0; --digit) {
    const unsigned char *glyph = number_face[number % 10];
    for (int row = 0; row < 7; ++row) {
      for (int col = 0; col < 5; ++col) {
        if (glyph[row] & (16u >> col)) box(x + (digit * 6 + col) * size, y + row * size, size, size, face);
      }
    }
    number /= 10;
  }
}

/* Frame the title ledger without covering the viaduct below the wordmark. */
static void title_art(void) {
  large_word(17, 27, "NIGHT", TITLE_LETTER_SCALE, 0x222);
  large_word(16, 24, "NIGHT", TITLE_LETTER_SCALE, PAPER);
  large_word(17, 67, "POST", TITLE_LETTER_SCALE, 0x222);
  large_word(16, 64, "POST", TITLE_LETTER_SCALE, PAPER);
  box(16, 103, 145, 1, 0x685);
  box(16, 104, 44, 1, 0xAC6);
  panel(MENU_X - 3, 29, MENU_WIDTH + 6, RUN_BUTTON_Y + RUN_BUTTON_H + 4 - 29);
  box(MENU_X + 3, TUTORIAL_BUTTON_Y, MENU_WIDTH - 5, TUTORIAL_BUTTON_H, PANEL_HIGH);
  box(MENU_X + 3, TUTORIAL_BUTTON_Y, MENU_WIDTH - 5, 1, 0x885);
  for (int i = 0; i < RAIL_SHIFTS; ++i) {
    int y = MENU_TOP + i * MENU_ROW;
    box(MENU_X + 5, y + 14, MENU_WIDTH - 12, 1, PANEL_HIGH);
  }
  box(MENU_X + 3, RUN_BUTTON_Y - 1, MENU_WIDTH - 5, RUN_BUTTON_H, 0x432);
  box(MENU_X + 3, RUN_BUTTON_Y - 1, MENU_WIDTH - 5, 1, 0x885);
  panel(7, 205, 306, 25);
  box(166, 209, 1, 16, PANEL_LINE);
}

/* Cache the original locomotive sprite before painting the empty viaduct. */
static void cache_postcard(void) {
  box(POSTCARD_TRAIN_X, POSTCARD_TRAIN_Y, POSTCARD_TRAIN_W, POSTCARD_TRAIN_H, TILE_CLEAR);
  paint_postcard_train(backdrop);
  for (int y = 0; y < POSTCARD_TRAIN_H; ++y) {
    const unsigned short *src = backdrop + offset(POSTCARD_TRAIN_X, POSTCARD_TRAIN_Y + y);
    for (int x = 0; x < POSTCARD_TRAIN_W; ++x) postcard[y][x] = src[x];
  }
}

/* Run the train and its glinting steam behind the foreground ledger. */
static void title_train(unsigned frame) {
  int left = (int)((frame / 3 + 63) % 312) - 118;
  int first = left >= 5 ? 0 : 5 - left;
  int end = left + POSTCARD_TRAIN_W <= POSTCARD_END ? POSTCARD_TRAIN_W : POSTCARD_END - left;
  if (first >= end) return;
  for (int y = 0; y < POSTCARD_TRAIN_H; ++y) {
    volatile unsigned short *dst = pixels + offset(left + first, POSTCARD_TRAIN_Y + y);
    const unsigned short *src = postcard[y] + first;
    for (int x = first; x < end; ++x) {
      if (*src != TILE_CLEAR) *dst = *src;
      ++dst;
      ++src;
    }
  }
  for (unsigned i = 0; i < 4; ++i) {
    int age = ((frame >> 2) + 11 * i) & 31;
    int x = left + 91 - age * 2;
    int y = 132 - (age >> 1) + (i & 1);
    if (x < 5 || x + 7 >= POSTCARD_END) continue;
    unsigned short color = age < 16 ? 0xB99 : 0xA87;
    box(x, y, 3 + (age >> 3), 1, color);
    dot(x + 1, y - 1, age < 10 ? 0xCBA : 0x976);
  }
  dirty(left + first, 115, end - first, 35);
}

/* Number neutral entry gates by their order on the diagram. */
static int gate_number(const struct RailShift *shift, int source) {
  int label = 0;
  for (int node = 0; node <= source; ++node) {
    if (shift->nodes[node].terminal >= 0) continue;
    for (int j = 0; j < shift->job_count; ++j) {
      if (shift->jobs[j].start == node) {
        ++label;
        break;
      }
    }
  }
  return label;
}

/* Paint the stationary railway and the destination labels over the landscape. */
static void railway_art(const struct RailShift *shift) {
  /* Lower the chart's landscape by one quarter on each RGB444 channel. */
  for (int y = 32; y < 190; ++y) {
    unsigned short *row = backdrop + offset(0, y);
    for (int x = 0; x < 227; ++x) {
      unsigned shade = row[x];
      row[x] = shade - ((shade & 0xCCC) >> 2);
    }
  }
  for (int i = 0; i < shift->edge_count; ++i) {
    const struct RailEdge *edge = shift->edges + i;
    const struct RailNode *a = shift->nodes + edge->a;
    const struct RailNode *b = shift->nodes + edge->b;
    stroke(a->x, a->y, b->x, b->y, BOARD_RAIL, STROKE_RAIL);
  }
  for (int i = 0; i < shift->job_count; ++i) {
    int start = shift->jobs[i].start;
    const struct RailNode *source = shift->nodes + start;
    if (source->terminal >= 0) continue;
    box(source->x - 7, source->y - 6, 15, 13, INK);
    box(source->x - 5, source->y - 4, 11, 9, PANEL_HIGH);
    tiny(source->x - 3, source->y - 2, small_yards[3], RAIL_GLINT);
    tiny(source->x + 1, source->y - 2, small_digits[gate_number(shift, start)], PAPER);
  }
  for (int i = 0; i < shift->node_count; ++i) {
    const struct RailNode *node = shift->nodes + i;
    if (node->terminal >= 0) {
      int x = node->x;
      int y = node->y;
      int c = node->terminal;
      box(x - 7, y - 7, 15, 15, INK);
      box(x - 6, y - 5, 13, 11, shadows[c]);
      box(x - 5, y - 5, 11, 1, colors[c]);
      box(x - 5, y + 5, 11, 1, BOARD_RAIL);
      tiny(x - 1, y - 2, small_yards[c], colors[c]);
    }
  }
}

/* Frame the timetable and clock around the live railway. */
static void console_art(int scene) {
  panel(7, 5, 306, 25);
  box(79, 8, 1, 19, PANEL_LINE);
  box(225, 8, 1, 19, PANEL_LINE);
  panel(228, 35, 89, 127);
  if (scene == DESK_PLAN) {
    panel(CLOCK_X, CARD_ARROWS_Y, CLOCK_WIDTH, CARD_ARROWS_H);
    box(CLOCK_X + CARD_ARROW_W, CARD_ARROWS_Y + 3, 1, CARD_ARROWS_H - 5, PANEL_LINE);
    box(CLOCK_X + CLOCK_WIDTH - CARD_ARROW_W, CARD_ARROWS_Y + 3, 1,
        CARD_ARROWS_H - 5, PANEL_LINE);
    panel(CLOCK_X, CARD_FILE_Y, CLOCK_WIDTH, CARD_ACTION_H);
    box(235, CARD_CLEAR_Y + 1, 76, 1, PANEL_HIGH);
  } else if (scene == DESK_TUTORIAL) {
    box(234, 54, 77, 1, PANEL_LINE);
    box(234, 82, 77, 1, PANEL_HIGH);
    box(234, 110, 77, 1, PANEL_LINE);
  } else {
    box(234, 110, 77, 1, PANEL_LINE);
    box(234, CARD_BUTTON_Y, 77, CARD_BUTTON_H, PANEL_HIGH);
  }
  panel(CLOCK_X, CLOCK_Y, CLOCK_WIDTH, CLOCK_HEIGHT);
  panel(7, 191, 306, 42);
  box(12, 219, 296, 1, PANEL_HIGH);
}

/* A brass-edged windshield frames the live view above a painted dashboard. */
static void cab_housing(void) {
  panel(7, 33, 216, 154);
  box(CAB_X - 2, CAB_Y - 2, CAB_WIDTH + 4, CAB_HEIGHT + 4, 0x773);
  box(CAB_X - 1, CAB_Y - 1, CAB_WIDTH + 2, CAB_HEIGHT + 2, 0x432);
  box(CAB_X, CAB_Y, CAB_WIDTH, CAB_HEIGHT, INK);
  box(10, 163, 210, 21, 0x322);
  box(10, 163, 210, 1, 0x876);
  box(10, 183, 210, 1, 0x653);
  box(62, 164, 1, 19, 0x653);
  box(168, 164, 1, 19, 0x653);
  dot(12, 165, RAIL_GLINT);
  dot(217, 165, RAIL_GLINT);
}

/* The departure desk keeps the code and recent receipts within easy reach. */
static void run_desk_art(const struct Desk *desk) {
  panel(14, 14, 292, 211);
  large_word(25, 25, "NIGHT", 3, PAPER);
  large_word(121, 25, "RUN", 3, PAPER);
  box(24, 59, 272, 1, PANEL_LINE);
  panel(22, 70, 150, 121);
  panel(SEED_BUTTON_X, SEED_BUTTON_Y, SEED_BUTTON_W, SEED_BUTTON_H);
  panel(RUN_START_X, RUN_START_Y, SEED_BUTTON_W, RUN_ACTION_H);
  panel(RUN_START_X, RUN_WATCH_Y, SEED_BUTTON_W, RUN_ACTION_H);
  if (desk->suspended) panel(RUN_START_X, RUN_RESUME_Y, SEED_BUTTON_W, RUN_ACTION_H);
  for (int i = 0; i < LEDGER_SLOTS; ++i) {
    box(RECORD_LEFT, RECORD_TOP + i * RECORD_ROW + RECORD_ROW - 2,
        RECORD_WIDTH - 2, 1, PANEL_HIGH);
  }
  box(24, 202, 272, 1, PANEL_LINE);
}

/* Rule the full waybill sheet across the chart with room for the largest train group. */
static void manifest_art(const struct RailShift *shift) {
  panel(15, 16, 290, 207);
  large_word(27, 26, "WAYBILLS", 2, PAPER);
  box(26, 49, 268, 1, PANEL_LINE);
  box(26, 192, 268, 1, PANEL_LINE);
  for (int i = 0; i < shift->job_count; ++i) {
    int y = MANIFEST_TOP + i * MANIFEST_ROW;
    if ((i & 1) == 0) box(24, y, 271, MANIFEST_ROW, 0x322);
  }
}

/* Reserve room for the final stamp, per-district grades, and receipt total. */
static void report_art(void) {
  panel(19, 16, 282, 202);
  large_word(31, 29, "WAYBILL", 3, PAPER);
  box(31, 63, 258, 1, PANEL_LINE);
  box(31, 153, 258, 1, PANEL_LINE);
  box(31, 192, 258, 1, PANEL_LINE);
  for (int i = 0; i < RUN_LEGS; ++i) {
    box(31, 88 + i * 17, 158, 1, PANEL_HIGH);
  }
}

/* Build the manual as a paper card with a working diagram of the switch. */
static void manual_art(void) {
  panel(16, 16, 288, 199);
  box(27, 41, 266, 1, PANEL_LINE);
  box(27, 176, 266, 1, PANEL_LINE);
  panel(215, 53, 70, 74);
  stroke(226, 90, 246, 90, RAIL_GLINT, 1);
  stroke(246, 90, 273, 73, RAIL_GLINT, 1);
  stroke(246, 90, 273, 107, RAIL_GLINT, 1);
  stroke(244, 90, 256, 83, LAMP_GREEN, 0);
  box(240, 86, 8, 8, INK);
  tiny(242, 88, small_digits[1], PAPER);
  box(271, 69, 8, 9, shadows[0]);
  tiny(273, 71, small_yards[0], colors[0]);
  box(271, 102, 8, 9, shadows[2]);
  tiny(273, 104, small_yards[2], colors[2]);
}

/* A tile's high nibble selects its entry ink or transparency at scanout. */
static void install_glyph(volatile unsigned short *tilemap, int code,
                          const unsigned char *rows) {
  volatile unsigned short *tile = tilemap + (code << 6);
  for (int y = 0; y < 8; ++y) {
    unsigned bits = y < 7 ? (unsigned)rows[y] << 2 : 0;
    for (int x = 0; x < 8; ++x) {
      *tile++ = bits & (128u >> x) ? TILE_INK : TILE_CLEAR;
    }
  }
}

/* Map VGA once and select base scale on both independent compositing layers. */
int desk_open(void) {
  pixel_fb = (volatile unsigned short *)get_pixel_fb();
  tile_fb = (volatile unsigned short *)get_tile_fb();
  volatile unsigned short *tilemap = (volatile unsigned short *)get_tilemap();
  if (pixel_fb == (volatile unsigned short *)-1 ||
      tile_fb == (volatile unsigned short *)-1 ||
      tilemap == (volatile unsigned short *)-1) {
    puts("nightpost: could not map VGA pixel, tile framebuffer, or tileset\n");
    return 0;
  }
  prepare_engines();
  set_pixel_scale(0);
  set_tile_scale(0);
  set_hscroll(0);
  set_vscroll(0);
  static const unsigned char blank[7] = {0};
  install_glyph(tilemap, TILE_BLANK, blank);
  for (int i = 0; i < 26; ++i) {
    install_glyph(tilemap, 'A' + i, upper_face[i]);
    install_glyph(tilemap, 'a' + i, lower_face[i]);
  }
  for (int i = 0; i < 10; ++i) install_glyph(tilemap, '0' + i, number_face[i]);
  for (unsigned i = 0; i < sizeof(marks) / sizeof(marks[0]); ++i) {
    install_glyph(tilemap, marks[i][0], marks[i] + 1);
  }
  return 1;
}

/* Load a stationary scene, leaving text and moving elements to desk_draw. */
void desk_scene(const struct Desk *desk) {
  pixels = backdrop;
  if (desk->scene == DESK_ROUTE || desk->scene == DESK_PLAN || desk->scene == DESK_TUTORIAL) {
    paint_landscape(backdrop, desk->district, desk->terrain);
    sound_update();
    if (desk->cab && desk->scene == DESK_ROUTE) {
      cab_housing();
      cab_prepare(desk->district, desk->terrain);
    } else {
      railway_art(desk->rail.shift);
    }
    console_art(desk->scene);
  } else if (desk->scene == DESK_MANIFEST) {
    paint_landscape(backdrop, desk->district, desk->terrain);
    manifest_art(desk->rail.shift);
  } else {
    if (desk->scene == DESK_TITLE) cache_postcard();
    paint_landscape(backdrop, -1, 0);
    if (desk->scene == DESK_TITLE) title_art();
    else if (desk->scene == DESK_RUN) run_desk_art(desk);
    else if (desk->scene == DESK_REPORT) report_art();
    else manual_art();
  }
  sound_update();
  for (int i = 0; i < FB_NUM_TILES; ++i) {
    tile_cache[i] = TILE_BLANK;
    tile_fb[i] = TILE_BLANK;
  }
  for (int y = 0; y < DESK_HEIGHT; ++y) {
    const unsigned short *source = backdrop + offset(0, y);
    volatile unsigned short *target = pixel_fb + offset(0, y);
    for (int x = 0; x < DESK_WIDTH; ++x) *target++ = *source++;
  }
  pixels = pixel_fb;
  damage_count = 0;
  plan_count = 0;
  cab_drawn = 0;
}

/* Mark the exit selected by the lever directly on the switch points. */
static void switch_art(const struct RailState *rail, int i) {
  const struct RailNode *node = rail->shift->nodes + i;
  int x = node->x;
  int y = node->y;
  int branch = rail_branch(rail, i);
  if (branch >= 0) {
    const struct RailNode *next = rail->shift->nodes + branch;
    int dx = next->x - x;
    int dy = next->y - y;
    int span = magnitude(dx) > magnitude(dy) ? magnitude(dx) : magnitude(dy);
    if (span > 13) {
      dx = dx * 13 / span;
      dy = dy * 13 / span;
    }
    stroke(x, y, x + dx, y + dy, LAMP_GREEN, 0);
  }
  box(x - 5, y - 10, 10, 8, INK);
  box(x - 4, y - 9, 8, 1, PANEL_LINE);
  tiny(x - 1, y - 8, small_digits[node->junction + 1], PAPER);
  dot(x, y, PAPER);
  dirty(x - 13, y - 13, 27, 27);
}

/* A signal has both a labeled lever and a red or green wayside lamp. */
static void signal_art(const struct RailNode *node, int green) {
  int x = node->x;
  int y = node->y;
  unsigned short lamp = green ? LAMP_GREEN : LAMP_RED;
  box(x - 5, y - 10, 10, 9, INK);
  box(x - 4, y - 9, 8, 1, PANEL_LINE);
  tiny(x - 3, y - 7, small_signals[node->signal], lamp);
  box(x + 1, y - 6, 2, 2, lamp);
  dot(x + 1, y - 2, RAIL_STEEL);
  dot(x + 1, y - 1, RAIL_STEEL);
  if (!green) box(x - 2, y, 5, 1, LAMP_RED);
  dirty(x - 5, y - 10, 10, 11);
}

/* Draw an eight-pixel waybill number independent of the text grid. */
static void number_chip(int x, int y, int job, unsigned short face, unsigned short rim) {
  box(x - 1, y - 1, 11, 8, INK);
  box(x, y - 1, 9, 1, rim);
  int number = job + 1;
  tiny(x + 1, y + 1, small_digits[number / 10], face);
  tiny(x + 5, y + 1, small_digits[number % 10], face);
}

/* Active trains own nonempty blocks. On red their sprite stops short of the marker. */
static void engine_position(struct EnginePosition *pose, const struct RailShift *shift,
                             const struct RailTrain *train, int phase) {
  const struct RailNode *a = shift->nodes + train->from;
  const struct RailNode *b = shift->nodes + train->to;
  int dx = b->x - a->x;
  int dy = b->y - a->y;
  int progress = train->progress * TICK_FRAMES + phase;
  int duration = train->duration * TICK_FRAMES;
  if (train->waiting) progress = duration > TICK_FRAMES ? duration - TICK_FRAMES : 0;
  else if (progress > duration) progress = duration;
  int x = a->x + dx * progress / duration;
  int y = a->y + dy * progress / duration;
  /* Keep the tender clear of the timetable when it starts from the far yard. */
  if (x < 15) x = 15;
  if (x > 213) x = 213;
  pose->x = x;
  pose->y = y;
  pose->tag_y = y - 16;
  if (pose->tag_y < 36 || (b->signal >= 0 && magnitude(x - b->x) < 11)) pose->tag_y = y + 8;
  if (magnitude(dy) * 2 < magnitude(dx)) pose->heading = dx < 0 ? 4 : 0;
  else if (magnitude(dx) * 2 < magnitude(dy)) pose->heading = dy < 0 ? 6 : 2;
  else if (dy < 0) pose->heading = dx < 0 ? 5 : 7;
  else pose->heading = dx < 0 ? 3 : 1;
}

/* Clicking a numbered engine token follows that waybill without moving a lever. */
int desk_waybill_at(const struct Desk *desk, int x, int y) {
  for (int i = RAIL_MAX_TRAINS - 1; i >= 0; --i) {
    const struct RailTrain *train = desk->rail.trains + i;
    if (!train->active) continue;
    struct EnginePosition pose;
    engine_position(&pose, desk->rail.shift, train, desk->tick_phase);
    if (x >= pose.x - 5 && x < pose.x + 6 && y >= pose.tag_y - 1 && y < pose.tag_y + 7) {
      return train->job;
    }
  }
  return -1;
}

/* Recolor the running gear and headlamp without rotating artwork every frame. */
static void train_art(const struct RailShift *shift, const struct RailTrain *train,
                      int phase, int focused) {
  struct EnginePosition pose;
  engine_position(&pose, shift, train, phase);
  const struct EngineSprite *sprite = engines + pose.heading;
  int color = train->color;
  unsigned short palette[ENGINE_MATERIALS];
  palette[1] = INK;
  palette[2] = shadows[color];
  palette[3] = colors[color];
  palette[4] = PAPER;
  palette[5] = 0xEFF;
  palette[6] = LAMP_RED;
  palette[7] = LAMP_GOLD;
  palette[8] = shift->jobs[train->job].express ? LAMP_GOLD : 0xBAC;
  int anchor = offset(pose.x - ENGINE_RADIUS, pose.y - ENGINE_RADIUS);
  for (int i = 0; i < sprite->count; ++i) {
    unsigned mark = sprite->marks[i];
    int ink = mark & ((1u << ENGINE_INK_BITS) - 1u);
    pixels[anchor + (mark >> ENGINE_INK_BITS)] = palette[ink];
  }
  number_chip(pose.x - 4, pose.tag_y, train->job,
              focused ? 0xEFF : colors[color], focused ? 0xEFF : shadows[color]);
  dirty(pose.x - ENGINE_RADIUS, pose.y - 18, 2 * ENGINE_RADIUS + 1, 35);
}

/* Mark the exact block or node and put the waybill numbers beside it. */
static void incident_art(const struct RailShift *shift, const struct RailIncident *incident,
                         unsigned short color) {
  int node = incident->node;
  if (node < 0 || node >= shift->node_count) return;
  if (incident->edge >= 0) {
    const struct RailEdge *edge = shift->edges + incident->edge;
    const struct RailNode *a = shift->nodes + edge->a;
    const struct RailNode *b = shift->nodes + edge->b;
    stroke(a->x, a->y, b->x, b->y, color, STROKE_ALERT);
  }
}

/* Put a pin and matching numbers over the incident's center. */
static void incident_pin(const struct RailShift *shift, const struct RailIncident *incident,
                         unsigned short color) {
  int node = incident->node;
  if (node < 0 || node >= shift->node_count) return;
  int x = shift->nodes[node].x;
  int y = shift->nodes[node].y;
  if (incident->edge >= 0) {
    const struct RailEdge *edge = shift->edges + incident->edge;
    x = (shift->nodes[edge->a].x + shift->nodes[edge->b].x) / 2;
    y = (shift->nodes[edge->a].y + shift->nodes[edge->b].y) / 2;
  }
  box(x - 2, y - 2, 5, 5, INK);
  box(x - 1, y - 1, 3, 3, color);
  int label_y = y + 5;
  if (y > 176) label_y = y - 13;
  if (incident->second >= 0) {
    number_chip(x - 11, label_y, incident->first, color, color);
    number_chip(x + 1, label_y, incident->second, color, color);
  } else if (incident->first >= 0) {
    number_chip(x - 4, label_y, incident->first, color, color);
  }
  dirty(x - 12, y - 14, 24, 27);
}

/* Distinguish every train's yard by a physical chip and letters in the desk. */
static void yard_label(int x, int y, int c) {
  field(x, y, 4, yards[c], inks[c]);
}

/* Shade an itinerary beside the tracks so the physical path stays legible. */
static void trace_art(const struct Desk *desk, const int *nodes, int count, int style) {
  if (desk->focus < 0) return;
  const struct RailShift *shift = desk->rail.shift;
  int color = shift->jobs[desk->focus].color;
  for (int i = 1; i < count; ++i) {
    const struct RailNode *a = shift->nodes + nodes[i - 1];
    const struct RailNode *b = shift->nodes + nodes[i];
    stroke(a->x, a->y, b->x, b->y, colors[color], style);
  }
}

/* Share the same announced incident between the chart, tape, and footer. */
static const struct RailIncident *visible_incident(const struct Desk *desk) {
  if (desk->rail.status == RAIL_FAULT) return &desk->rail.incident;
  if (desk->scene == DESK_PLAN) {
    return desk->cards.count && desk->card_preview.incident.reason ? &desk->card_preview.incident : 0;
  }
  if (desk->rail.status == RAIL_RUNNING && desk->forecast_on &&
      desk->forecast.incident.reason && desk->forecast.incident.tick >= desk->rail.ticks) {
    return &desk->forecast.incident;
  }
  return 0;
}

/* The release test belongs to the selected train and the forecast toggle. */
static int release_visible(const struct Desk *desk) {
  return desk->forecast_on && desk->rail.status == RAIL_RUNNING && desk->release.signal >= 0;
}

/* Distinguish a clash on this train's release from a separate traffic problem. */
static const char *release_answer(const struct Desk *desk, int *tone) {
  const struct SignalRelease *release = &desk->release;
  *tone = TEXT_AMBER;
  if (release->arrival < 0) return "ROUTE";
  if (release->horizon <= 0) return "AHEAD";
  if (release->incident.reason) {
    if (release->incident.first == desk->focus || release->incident.second == desk->focus) return "CLASH";
    return "OTHER";
  }
  *tone = TEXT_MINT;
  return "CLEAR";
}

/* Describe the live approach, including the selected branch for filed trains. */
static void cab_instruments(const struct Desk *desk) {
  const struct RailState *rail = &desk->rail;
  const struct RailTrain *train = train_for_job(rail, desk->focus);
  struct CabApproach approach;
  field(16, 168, 10, "MAIL FOR", TEXT_MUTED);
  field(68, 176, 7, "NEXT IN", TEXT_MUTED);
  const char *instrument = "PACE";
  const char *motion = "PLATFORM";
  int tone = TEXT_MUTED;
  if (rail->status == RAIL_FAULT) {
    motion = "STOPPED";
    tone = TEXT_RED;
  } else if (train && train->waiting) {
    motion = "AT RED";
    tone = TEXT_AMBER;
    if (release_visible(desk)) {
      instrument = "IF GREEN";
      motion = release_answer(desk, &tone);
    }
  } else if (desk->focus < 0) {
    motion = "DONE";
  } else if (desk->paused) {
    motion = "HELD";
  } else if (train) {
    motion = rail->shift->jobs[train->job].express ? "EXPRESS" : "LOCAL";
    tone = TEXT_MINT;
  }
  field(176, 168, 9, instrument, TEXT_MUTED);
  field(176, 176, 9, motion, tone);
  if (!cab_approach(&approach, desk, train)) {
    field(16, 176, 10, "", TEXT_MUTED);
    field(68, 168, 24, "ALL WAYBILLS DELIVERED", TEXT_MINT);
    field(100, 176, 6, "-", TEXT_MUTED);
    return;
  }
  const struct RailShift *shift = rail->shift;
  const struct RailNode *node = shift->nodes + approach.to;
  yard_label(16, 176, shift->jobs[desk->focus].color);
  time_label(100, 176, approach.ticks, TEXT_PAPER);
  letter(120, 176, 'S', TEXT_MUTED);
  if (node->signal >= 0) {
    int green = rail->signals[node->signal];
    field(68, 168, 12, "NEXT SIGNAL", TEXT_PAPER);
    letter(116, 168, relay_key(node->signal) - 'a' + 'A', TEXT_PAPER);
    field(120, 168, 11, green ? "  GREEN" : "  RED", green ? TEXT_MINT : TEXT_RED);
  } else if (node->junction >= 0) {
    field(68, 168, 11, "NEXT POINT", TEXT_PAPER);
    letter(112, 168, '1' + node->junction, TEXT_PAPER);
    const struct RailSwitch *points = shift->switches + node->junction;
    const char *exit = " TO STEM";
    if (points->stem == approach.from) {
      exit = rail_points(rail, desk->focus, node->junction) == RAIL_BRANCH_A ? " BRANCH A" : " BRANCH B";
    }
    field(116, 168, 12, exit, TEXT_MINT);
  } else if (node->terminal >= 0) {
    field(68, 168, 11, "NEXT DEPOT", TEXT_PAPER);
    yard_label(112, 168, node->terminal);
    field(128, 168, 9, "", TEXT_MUTED);
  } else {
    field(68, 168, 24, "NEXT TRACK MARKER", TEXT_PAPER);
  }
}

/* Present a windshield frame at fifteen Hz while the board controls stay live. */
static void draw_cab(const struct Desk *desk) {
  if (!cab_drawn || desk->visual_frame - cab_frame >= CAB_FRAME_STEP || desk->focus != cab_focus) {
    cab_paint(windshield, desk);
    const unsigned short *source = windshield;
    for (int y = CAB_Y; y < CAB_Y + CAB_HEIGHT; ++y) {
      volatile unsigned short *target = pixel_fb + offset(CAB_X, y);
      for (int x = 0; x < CAB_WIDTH; ++x) *target++ = *source++;
    }
    cab_drawn = 1;
    cab_frame = desk->visual_frame;
    cab_focus = desk->focus;
  }
  cab_instruments(desk);
}

/* Display the waybills in order, with a plus beside faster express services. */
static void departure_rows(const struct Desk *desk) {
  const struct RailState *rail = &desk->rail;
  const struct RailShift *shift = rail->shift;
  field(236, 44, 19, "B  WAYBILLS", TEXT_AMBER);
  field(236, 56, 19, "NO SEC   FROM  TO", TEXT_MUTED);
  for (int i = 0; i < 4; ++i) {
    int y = 64 + i * 12;
    int index = rail->next_job + i;
    if (index >= shift->job_count) {
      field(236, y, 19, "- - -", TEXT_MUTED);
      continue;
    }
    const struct RailJob *job = shift->jobs + index;
    two_digits(236, y, index + 1, index == desk->focus ? TEXT_MINT : TEXT_PAPER);
    letter(244, y, job->express ? '+' : ' ', TEXT_AMBER);
    time_label(248, y, job->tick, TEXT_PAPER);
    letter(268, y, ' ', TEXT_MUTED);
    int origin = shift->nodes[job->start].terminal;
    if (origin >= 0) {
      yard_label(272, y, origin);
    } else {
      field(272, y, 2, "IN", TEXT_MUTED);
      letter(280, y, '0' + gate_number(shift, job->start), TEXT_PAPER);
      letter(284, y, ' ', TEXT_MUTED);
    }
    letter(288, y, ' ', TEXT_MUTED);
    yard_label(292, y, job->color);
  }
}

/* Connect the selected train's code, delivery deadline, and cab button. */
static void focus_fields(const struct Desk *desk) {
  const struct RailState *rail = &desk->rail;
  if (desk->focus < 0) {
    field(236, 116, 19, "ALL MAIL IN", TEXT_MUTED);
    field(236, 124, 19, desk->cab ? "C  RETURN TO MAP" : "", TEXT_MUTED);
    return;
  }
  const struct RailJob *job = rail->shift->jobs + desk->focus;
  field(236, 116, 3, "NO", TEXT_MUTED);
  two_digits(248, 116, desk->focus + 1, TEXT_PAPER);
  letter(256, 116, ' ', TEXT_MUTED);
  field(260, 116, 8, job->express ? "EXPRESS" : "LOCAL", job->express ? TEXT_AMBER : TEXT_PAPER);
  yard_label(292, 116, job->color);
  if (job->due) {
    field(236, 124, 4, "DUE", TEXT_MUTED);
    time_label(252, 124, job->due, job->due < rail->ticks ? TEXT_RED : TEXT_PAPER);
  } else {
    field(236, 124, 9, "TAB TRAIN", TEXT_MUTED);
  }
  field(272, 124, 3, "", TEXT_MUTED);
  field(284, 124, 7, desk->cab ? "C MAP" : "C CAB", TEXT_MINT);
}

/* Show the bounded opening test and the margin the train can still preserve. */
static void release_fields(const struct Desk *desk) {
  const struct SignalRelease *release = &desk->release;
  const struct RailJob *job = desk->rail.shift->jobs + desk->focus;
  field(236, 148, 3, "IF", TEXT_MUTED);
  letter(248, 148, relay_key(release->signal) - 'a' + 'A', TEXT_AMBER);
  field(252, 148, 8, " GREEN", TEXT_MUTED);
  field(284, 148, 7, job->due ? "SPARE" : "", TEXT_MUTED);
  field(236, 152, 19, "", TEXT_MUTED);
  int tone;
  const char *answer = release_answer(desk, &tone);
  field(236, 156, 5, answer, tone);
  if (release->horizon > 0 && release->arrival >= 0) {
    int ticks = release->horizon;
    if (release->incident.reason) ticks = release->incident.tick - desk->rail.ticks;
    if (ticks < 0) ticks = 0;
    time_label(256, 156, ticks, tone);
    letter(276, 156, 'S', tone);
    letter(280, 156, ' ', TEXT_MUTED);
  } else {
    field(256, 156, 7, "", TEXT_MUTED);
  }
  if (job->due && release->arrival >= 0) slack_label(284, 156, job->due - release->arrival);
  else field(284, 156, 6, "", TEXT_MUTED);
}

/* Put the selected service's arrival or first red under its order button. */
static void forecast_fields(const struct Desk *desk) {
  const struct RailState *rail = &desk->rail;
  int show_release = release_visible(desk);
  if (!show_release) {
    field(236, 148, 19, "", TEXT_MUTED);
    field(236, 156, 19, "", TEXT_MUTED);
  }
  if (rail->status != RAIL_RUNNING) {
    if (desk->run_leg < 0) {
      field(236, 140, 19, "", TEXT_MUTED);
      field(236, 152, 19, desk->muted ? "M SOUND OFF" : "M SOUND ON", TEXT_MUTED);
      return;
    }
    field(236, 140, 8, "ON TIME", TEXT_MINT);
    two_digits(268, 140, rail->on_time, TEXT_PAPER);
    letter(276, 140, '/', TEXT_MUTED);
    two_digits(280, 140, rail->shift->job_count, TEXT_PAPER);
    field(288, 140, 6, "", TEXT_MUTED);
    field(236, 152, 10, "RECALLS", TEXT_MUTED);
    recovery_count(276, 152, desk->receipt.recoveries, TEXT_AMBER);
    field(288, 152, 6, "", TEXT_MUTED);
    return;
  }
  const char *button = "P  ROUTE CARD";
  if (desk->rehearsal) button = "WATCHING REHEARSAL";
  else if (desk->focus >= 0 && rail->orders[desk->focus]) button = "P  EDIT FILED ORDER";
  field(236, 140, 19, button, desk->rehearsal ? TEXT_MUTED : TEXT_MINT);
  if (show_release) {
    release_fields(desk);
    return;
  }
  const struct WaybillTrace *trace = &desk->forecast.trace;
  if (!desk->forecast_on) field(236, 152, 19, "V FORECAST OFF", TEXT_MUTED);
  else if (trace->stop_signal >= 0) {
    field(236, 152, 14, "STOPS AT RED", TEXT_AMBER);
    letter(292, 152, relay_key(trace->stop_signal) - 'a' + 'A', TEXT_AMBER);
    field(296, 152, 4, "", TEXT_MUTED);
  } else if (trace->arrival >= 0 && desk->focus >= 0) {
    const struct RailJob *job = rail->shift->jobs + desk->focus;
    if (trace->terminal != job->color) field(236, 152, 19, "AS SET  WRONG YARD", TEXT_RED);
    else {
      field(236, 152, 8, "ETA SET", TEXT_MUTED);
      time_label(268, 152, trace->arrival, job->due && trace->arrival > job->due ? TEXT_RED : TEXT_MINT);
      field(288, 152, 6, "", TEXT_MUTED);
    }
  } else {
    field(236, 152, 19, "AS SET  NO ARRIVAL", TEXT_MUTED);
  }
}

/* Show the proposed route's travel time and the stop it would meet as set. */
static void card_fields(const struct Desk *desk) {
  const struct RailJob *job = desk->rail.shift->jobs + desk->focus;
  field(236, 44, 19, "P  ROUTE CARD", TEXT_AMBER);
  field(236, 56, 6, "TRAIN", TEXT_MUTED);
  two_digits(260, 56, desk->focus + 1, TEXT_PAPER);
  yard_label(292, 56, job->color);
  if (desk->cards.count > 1) {
    letter(240, 76, '<', TEXT_MINT);
    letter(304, 76, '>', TEXT_MINT);
  }
  field(256, 76, 6, "ROUTE", TEXT_MUTED);
  letter(280, 76, desk->cards.count ? '1' + desk->card_index : '-', TEXT_PAPER);
  letter(284, 76, '/', TEXT_MUTED);
  letter(288, 76, '0' + desk->cards.count, TEXT_PAPER);
  if (desk->cards.count) {
    const struct RouteCard *card = desk->cards.cards + desk->card_index;
    field(236, 96, 10, "GREEN ETA", TEXT_MUTED);
    time_label(280, 96, card->arrival, TEXT_PAPER);
    if (job->due) {
      field(236, 104, 11, "DUE SLACK", TEXT_MUTED);
      slack_label(280, 104, job->due - card->arrival);
    }
    int signal = desk->card_preview.trace.stop_signal;
    if (signal >= 0) {
      field(236, 116, 13, "STOPS AT RED", TEXT_AMBER);
      letter(288, 116, relay_key(signal) - 'a' + 'A', TEXT_AMBER);
      field(292, 116, 5, "", TEXT_MUTED);
    } else {
      field(236, 116, 19, "SIGNALS OPEN", TEXT_MINT);
    }
    if (desk->card_preview.incident.reason) {
      field(236, 124, 19, "TRAFFIC WARNING", TEXT_AMBER);
    } else {
      field(236, 124, 19, "20S WINDOW CLEAR", TEXT_MUTED);
    }
  } else {
    field(236, 96, 19, "NO PATH TO YARD", TEXT_RED);
  }
  field(240, 137, 18, "ENTER  FILE", desk->cards.count ? TEXT_MINT : TEXT_MUTED);
  field(240, 152, 18, "BKSP  WITHDRAW", desk->rail.orders[desk->focus] ? TEXT_AMBER : TEXT_MUTED);
}

/* Place dispatch, due, and incident ticks on the same scale as mouse recall. */
static int tape_x(const struct Desk *desk, int tick) {
  if (tick > desk->time_span) tick = desk->time_span;
  return TAPE_LEFT + tick * (TAPE_WIDTH - 1) / desk->time_span;
}

/* Show the colored departures and the cyan section that can still be recalled. */
static void tape_art(const struct Desk *desk, const struct RailIncident *incident) {
  const struct RailState *rail = &desk->rail;
  int elapsed = tape_x(desk, rail->ticks);
  int first = tape_x(desk, desk->tape_first);
  int y = TAPE_TOP + 8;
  box(TAPE_LEFT - 1, TAPE_TOP, TAPE_WIDTH + 2, TAPE_HEIGHT, PANEL_INK);
  box(TAPE_LEFT, y - 6, TAPE_WIDTH, 2, PANEL_HIGH);
  box(TAPE_LEFT, y, TAPE_WIDTH, 1, PANEL_HIGH);
  box(first, y - 7, elapsed - first + 1, 3,
      desk->paused || rail->status == RAIL_FAULT ? 0xCF6 : 0x865);
  for (int job = 0; job < rail->shift->job_count; ++job) {
    const struct RailJob *waybill = rail->shift->jobs + job;
    int x = tape_x(desk, waybill->tick);
    unsigned short color = colors[waybill->color];
    if (rail->late_jobs & (1u << job)) color = LAMP_RED;
    box(x, y - 1, 2, 4, color);
    if (waybill->express) dot(x, y - 2, PAPER);
  }
  if (desk->focus >= 0) {
    int due = rail->shift->jobs[desk->focus].due;
    if (due) box(tape_x(desk, due), y + 2, 2, 2, PAPER);
  }
  if (incident) {
    box(tape_x(desk, incident->tick), y - 8, 2, 8,
        rail->status == RAIL_FAULT ? LAMP_RED : LAMP_GOLD);
  }
  if (desk->recovery_tick >= 0) box(tape_x(desk, desk->recovery_tick), y - 8, 2, 4, LAMP_GREEN);
  box(elapsed, y - 8, 1, 12, PAPER);
  field(12, 204, 13, rail->status == RAIL_CLEAR ? "HISTORY" : "U RECALL", TEXT_MINT);
  field(12, 212, 13, "DEPART", TEXT_MUTED);
}

/* Match the board's conflict labels and show the remaining reaction time. */
static void incident_fields(const struct Desk *desk, const struct RailIncident *incident) {
  int stopped = desk->rail.status == RAIL_FAULT;
  int tone = stopped ? TEXT_RED : TEXT_AMBER;
  const char *condition = "FORECAST";
  if (stopped) condition = "STOPPED";
  else if (desk->scene == DESK_PLAN) condition = "IF FILED";
  else if (release_visible(desk)) condition = "IF RED";
  field(12, 196, 9, condition, tone);
  if (incident->first >= 0) two_digits(48, 196, incident->first + 1, tone);
  else field(48, 196, 2, "", tone);
  letter(56, 196, incident->second >= 0 ? '/' : ' ', tone);
  if (incident->second >= 0) two_digits(60, 196, incident->second + 1, tone);
  else field(60, 196, 2, "", tone);
  letter(68, 196, ' ', tone);
  field(72, 196, 42, incident->reason, tone);
  field(240, 196, 4, stopped ? "AT" : "IN", tone);
  time_label(256, 196, stopped ? incident->tick : incident->tick - desk->rail.ticks, tone);
  field(276, 196, 7, "S", tone);
}

/* Report the closest deadline on a finished shift using its actual stamps. */
static int tightest_waybill(const struct RailState *rail) {
  int tightest = -1;
  int margin = 0;
  for (int i = 0; i < rail->shift->job_count; ++i) {
    int due = rail->shift->jobs[i].due;
    if (!(rail->delivered_jobs & (1u << i)) || !due) continue;
    int spare = due - rail->arrival_ticks[i];
    if (tightest < 0 || spare < margin) {
      tightest = i;
      margin = spare;
    }
  }
  return tightest;
}

/* Set the route heading, clock, and actionable dispatcher's note. */
static void route_labels(const struct Desk *desk, const struct RailIncident *incident) {
  const struct RailState *rail = &desk->rail;
  const struct RailShift *shift = rail->shift;
  if (desk->run_leg < 0) field(12, 12, 14, "NIGHT POST", TEXT_AMBER);
  else {
    field(12, 12, 14, "RUN", TEXT_AMBER);
    four_digits(28, 12, desk->receipt.code, TEXT_PAPER);
    if (desk->rehearsal) field(12, 20, 14, "REHEARSAL", TEXT_MUTED);
    else {
      field(12, 20, 5, "LEG", TEXT_MUTED);
      letter(32, 20, '1' + desk->run_leg, TEXT_AMBER);
      letter(36, 20, '/', TEXT_MUTED);
      letter(40, 20, '0' + RUN_LEGS, TEXT_PAPER);
    }
  }
  field(84, 12, 32, shift->name, TEXT_PAPER);
  field(232, 12, 11, "DELIVERED", TEXT_MUTED);
  two_digits(276, 12, rail->delivered, TEXT_PAPER);
  letter(284, 12, '/', TEXT_MUTED);
  two_digits(288, 12, shift->job_count, TEXT_PAPER);
  int planning = desk->scene == DESK_PLAN;
  if (planning) card_fields(desk);
  else {
    departure_rows(desk);
    focus_fields(desk);
    forecast_fields(desk);
  }

  field(240, 168, 4, "NOW", TEXT_MUTED);
  time_label(256, 168, rail->ticks, TEXT_PAPER);
  field(292, 168, 2, desk->speed == 1 ? "1X" : "2X", TEXT_AMBER);
  const char *clock = desk->paused ? "SPACE  /  RUN" : "SPACE  /  HOLD";
  const char *message = shift->brief;
  int ink = TEXT_PAPER;
  const char *keys = "1-8 POINTS  SIGNAL LETTER  TAB TRAIN  P ORDER  B WAYBILLS  H HELP";
  if (desk->run_leg < 0 && desk->chapter == 1 && !rail->ticks && !desk->cab) {
    keys = rail->signals[1] ? "S HOLDS JADE    TAB SELECT IT    P SET ITS ROUTE    H HELP" :
        "JADE IS HELD    TAB SELECT IT    P SET ITS ROUTE    H HELP";
  }
  if (desk->cab) keys = "C MAP   TAB TRAIN   P ORDER   SPACE HOLD   U RECALL   H HELP";
  if (desk->rehearsal) keys = "REHEARSAL   TAB TRAIN   C CAB   X SPEED   SPACE HOLD   ESC DESK";
  if (rail->status == RAIL_CLEAR) {
    clock = "ENTER  /  NEXT";
    message = "SHIFT STAMPED   /   ALL MAIL DELIVERED";
    keys = "ENTER NEXT DISTRICT   H HELP   ESC BACK";
    ink = TEXT_MINT;
    if (desk->run_leg >= 0) {
      if (rail->on_time == shift->job_count) message = "LEG STAMPED   /   EVERY WAYBILL ON TIME";
      else message = "LEG STAMPED   /   CHECK PUNCTUALITY ON THE RIGHT";
      if (desk->run_leg + 1 == RUN_LEGS) {
        clock = "ENTER  /  FILE";
        keys = "ENTER VIEW THE WAYBILL   ESC BACK";
      }
    } else if (desk->save_failed) {
      message = "SHIFT STAMPED   /   LOG UNSAVED";
    } else if (desk->chapter + 1 == RAIL_SHIFTS) {
      clock = "ENTER  /  LEDGER";
      keys = "ENTER LEDGER   R REPLAY   Q QUIT";
    }
  } else if (rail->status == RAIL_FAULT) {
    clock = "ENTER  /  RETRY";
    keys = "U RECALL FIVE SECONDS    ENTER RETRY    ESC BACK    H HELP";
    if (rail->incident.kind == RAIL_INCIDENT_DEPOT) {
      keys = desk->recovery_tick >= 0 ? "U RECALL TO LAST POINT    ENTER RETRY    ESC BACK" :
          "LAST POINT OFF TAPE    ENTER RETRY    ESC BACK";
    }
  } else if (planning) {
    clock = "ESC  /  BACK";
    keys = "ARROWS CHOOSE     ENTER FILE     BACKSPACE WITHDRAW     ESC BACK";
    if (!desk->cards.count) {
      message = "NO ROUTE LEFT TO THIS YARD. RECALL BEFORE THE LAST TURN.";
      ink = TEXT_AMBER;
    } else if (desk->card_preview.trace.stop_signal >= 0) {
      message = "ETA ASSUMES GREEN SIGNALS. FILED POINTS APPLY TO THIS TRAIN.";
    } else {
      message = "FILED POINTS APPLY TO THIS TRAIN. SIGNALS STILL HOLD IT.";
    }
  } else if (desk->recalled) {
    message = "TAPE RECALLED. CHECK THE POINTS OR FILE AN ORDER WITH P.";
    keys = "NUMBER THROWS POINTS    P FILES A ROUTE    SPACE RUN    H HELP";
    ink = TEXT_MINT;
  }
  field(240, 177, 17, clock, rail->status == RAIL_FAULT ? TEXT_RED : TEXT_MINT);
  int tightest = rail->status == RAIL_CLEAR ? tightest_waybill(rail) : -1;
  if (incident) {
    incident_fields(desk, incident);
  } else if (tightest >= 0) {
    field(12, 196, 48, message, ink);
    field(204, 196, 17, "TIGHTEST MARGIN", TEXT_MUTED);
    slack_label(272, 196, shift->jobs[tightest].due - rail->arrival_ticks[tightest]);
    field(296, 196, 2, "S", TEXT_MUTED);
  } else {
    field(12, 196, 73, message, ink);
  }
  field(12, 224, 73, keys, TEXT_MUTED);
  tape_art(desk, incident);
}

/* Contrast the two deadlines with the waiting status or stamped margin. */
static void tutorial_waybill(const struct RailState *rail, int job, int y) {
  const struct RailJob *mail = rail->shift->jobs + job;
  two_digits(236, y, job + 1, inks[mail->color]);
  yard_label(252, y, mail->color);
  time_label(284, y, mail->due, TEXT_PAPER);
  int stamped = rail->delivered_jobs & (1u << job);
  const struct RailTrain *train = train_for_job(rail, job);
  const char *status = stamped ? "STAMPED" : train && train->waiting ? "HELD AT RED" : "EN ROUTE";
  field(236, y + 8, 12, status, stamped ? TEXT_MINT : TEXT_MUTED);
  if (stamped) slack_label(284, y + 8, mail->due - rail->arrival_ticks[job]);
  else field(284, y + 8, 6, "", TEXT_MUTED);
}

/* Put the next decision and its consequence beside the live practice map. */
static void tutorial_labels(const struct Desk *desk) {
  const struct RailState *rail = &desk->rail;
  field(12, 12, 14, "NIGHT POST", TEXT_AMBER);
  field(84, 12, 32, rail->shift->name, TEXT_PAPER);
  field(232, 12, 11, "DELIVERED", TEXT_MUTED);
  two_digits(276, 12, rail->delivered, TEXT_PAPER);
  letter(284, 12, '/', TEXT_MUTED);
  two_digits(288, 12, rail->shift->job_count, TEXT_PAPER);
  field(112, 120, 8, "BRIDGE", TEXT_AMBER);
  field(180, 44, 11, "ROSE YARD", inks[SCARLET]);
  field(180, 168, 11, "JADE YARD", inks[TEAL]);
  field(236, 44, 19, "WAYBILL        DUE", TEXT_MUTED);
  for (int job = 0; job < rail->shift->job_count; ++job) tutorial_waybill(rail, job, 60 + job * 28);

  if ((desk->tutorial_stage == TUTORIAL_WAIT || desk->tutorial_stage == TUTORIAL_RELEASE) &&
      release_visible(desk)) {
    int tone;
    const char *answer = release_answer(desk, &tone);
    field(236, 124, 11, "IF S OPENS", TEXT_MUTED);
    field(236, 136, 10, answer, tone);
    field(284, 124, 6, "SPARE", TEXT_MUTED);
    if (desk->release.arrival >= 0) {
      slack_label(284, 136, rail->shift->jobs[TUTORIAL_JADE_JOB].due - desk->release.arrival);
    } else field(284, 136, 6, "-", TEXT_MUTED);
  } else {
    field(236, 124, 19, "", TEXT_MUTED);
    field(236, 136, 19, "", TEXT_MUTED);
  }

  const char *clock = "2  /  SET SWITCH";
  const char *heading = "Two trains. One bridge. Both have mail due.";
  const char *detail = "Rose already has a route. Set switch 2 toward the Jade yard.";
  const char *keys = "2 OR CLICK THE MARKED SWITCH";
  if (rail->status == RAIL_CLEAR) {
    clock = "ENTER  /  PLAY";
    heading = rail->on_time == rail->shift->job_count ? "Both deliveries made it on time." :
        "Both waybills are stamped.";
    detail = "You made room for both. Try a full shift and route the next wave.";
    keys = "ENTER TO OPEN A FULL SHIFT";
  } else if (rail->status == RAIL_FAULT) {
    clock = "ENTER  /  RETRY";
    heading = rail->incident.reason;
    detail = "Restart practice to try the two trains again.";
    keys = "ENTER OR CLICK RETRY";
  } else if (desk->tutorial_stage == TUTORIAL_WAIT) {
    clock = desk->paused ? "SPACE  /  WAIT" : "SPACE  /  HOLD";
    heading = desk->paused ? "Give Rose a head start." : "Rose goes first. Jade waits at red.";
    detail = desk->paused ? "Opening S now would send both trains onto the same track." :
        "The clock will hold when Jade has room to go.";
    keys = desk->paused ? "SPACE OR CLICK WAIT" : "SPACE TO HOLD THE CLOCK";
  } else if (desk->tutorial_stage == TUTORIAL_RELEASE) {
    clock = "S  /  SEND JADE";
    heading = "Rose will clear the bridge before Jade reaches it.";
    detail = "Open S to send Jade through. SPARE is time left before its deadline.";
    keys = "S OR CLICK THE MARKED SIGNAL";
  } else if (desk->tutorial_stage == TUTORIAL_DELIVER) {
    clock = desk->paused ? "SPACE  /  RUN" : "SPACE  /  HOLD";
    heading = "One bridge, two deliveries.";
    detail = "A few seconds between the trains keeps the bridge moving.";
    keys = desk->paused ? "SPACE TO RUN THE CLOCK" : "SPACE TO HOLD THE CLOCK";
  }
  int tone = rail->status == RAIL_FAULT ? TEXT_RED : TEXT_MINT;
  field(240, 168, 4, "NOW", TEXT_MUTED);
  time_label(256, 168, rail->ticks, TEXT_PAPER);
  field(240, 177, 17, clock, tone);
  field(12, 196, 73, heading, tone);
  field(12, 208, 73, detail, TEXT_PAPER);
  field(12, 224, 50, keys, TEXT_MUTED);
  field(TUTORIAL_RESTART_X, 224, 11, "R RESTART", TEXT_MUTED);
  field(TUTORIAL_TITLE_X, 224, 10, "ESC TITLE", TEXT_MUTED);
}

/* Bracket only the physical control that the lesson is asking for. */
static void tutorial_target(const struct Desk *desk) {
  if (desk->rail.status != RAIL_RUNNING) return;
  const struct RailShift *shift = desk->rail.shift;
  for (int i = 0; i < shift->node_count; ++i) {
    const struct RailNode *node = shift->nodes + i;
    if ((desk->tutorial_stage == TUTORIAL_SET_POINTS && node->junction == TUTORIAL_EXIT_SWITCH) ||
        (desk->tutorial_stage == TUTORIAL_RELEASE && node->signal == TUTORIAL_JADE_SIGNAL)) {
      int x = node->x - 9;
      int y = node->y - 13;
      box(x, y, 19, 1, LAMP_GOLD);
      box(x, y + 16, 19, 1, LAMP_GOLD);
      box(x, y, 1, 17, LAMP_GOLD);
      box(x + 18, y, 1, 17, LAMP_GOLD);
      dirty(x, y, 19, 17);
      return;
    }
  }
}

/* Keep the authored ledger and its separate Night Run entry on the title. */
static void title_labels(const struct Desk *desk) {
  field(16, 112, 42, "THE NIGHT MAIL SERVICE", TEXT_PAPER);
  field(204, 36, 25, desk->stamps == (1u << RAIL_SHIFTS) - 1u ?
      "ALL ROUTES STAMPED" : "ROUTE LEDGER", TEXT_AMBER);
  letter(200, 52, desk->title_tutorial ? '>' : ' ', TEXT_MINT);
  field(208, 52, 24, "T  FIRST DISPATCH", desk->title_tutorial ? TEXT_MINT : TEXT_PAPER);
  for (int i = 0; i < RAIL_SHIFTS; ++i) {
    int y = (MENU_TOP + i * MENU_ROW + 4) & ~3;
    int selected = !desk->title_tutorial && i == desk->chapter;
    letter(200, y, selected ? '>' : ' ', TEXT_MINT);
    letter(208, y, '1' + i, selected ? TEXT_AMBER : TEXT_MUTED);
    field(220, y, 19, rail_shift(i)->name, selected ? TEXT_PAPER : TEXT_MUTED);
    letter(300, y, (desk->stamps & (1u << i)) ? '+' : '.', TEXT_MINT);
  }
  field(204, RUN_BUTTON_Y + 5, 26, "N   NIGHT RUN", TEXT_AMBER);
  field(16, 212, 35, desk->title_tutorial ? "ENTER START LESSON    ARROWS SELECT" :
      "ENTER  OPEN SHIFT     ARROWS SELECT", TEXT_PAPER);
  field(176, 212, 32, "H  FIELD MANUAL    Q  QUIT", TEXT_PAPER);
  field(16, 221, 35, "gpt-6.2-sol / OpenAI Codex", TEXT_MUTED);
  field(176, 221, 32, desk->muted ? "M  SOUND OFF" : "M  SOUND ON", TEXT_MUTED);
}

/* Show the active code and let the conductor choose a saved score to replay. */
static void run_desk_labels(const struct Desk *desk) {
  field(25, 51, 65, "Four districts. Four digits. Mail due before dawn.", TEXT_PAPER);
  field(28, 76, 34, "RECEIPTS    ON TIME     SCORE", TEXT_AMBER);
  for (int i = 0; i < LEDGER_SLOTS; ++i) {
    int y = RECORD_TOP + 4 + i * RECORD_ROW;
    field(RECORD_LEFT, y, 33, "", TEXT_MUTED);
    if (i >= desk->ledger.count) {
      if (!i) field(RECORD_LEFT, y, 30, "No waybills filed yet.", TEXT_MUTED);
      continue;
    }
    const struct Receipt *receipt = desk->ledger.best + i;
    letter(RECORD_LEFT, y, desk->code == receipt->code ? '>' : ' ', TEXT_MINT);
    four_digits(RECORD_LEFT + 8, y, receipt->code, TEXT_PAPER);
    two_digits(RECORD_LEFT + 56, y, receipt->on_time, TEXT_MINT);
    four_digits(RECORD_LEFT + 96, y, receipt_score(receipt), TEXT_AMBER);
  }
  if (desk->ledger.count) field(28, 174, 34, "Click a receipt to load its code.", TEXT_MUTED);
  box(SEED_BUTTON_X + 5, SEED_BUTTON_Y + 4, 57, 17, PANEL_INK);
  large_digits(SEED_BUTTON_X + 9, SEED_BUTTON_Y + 5, desk->code, 2, PAPER);
  field(256, 80, 10, "N NEW", TEXT_AMBER);
  field(196, 104, 25, "TYPE FOUR DIGITS", TEXT_MUTED);
  field(196, RUN_START_Y + 7, 24, "ENTER  PLAY RUN", TEXT_MINT);
  field(196, RUN_WATCH_Y + 7, 24, "D  WATCH REHEARSAL", TEXT_PAPER);
  if (desk->suspended) field(196, RUN_RESUME_Y + 7, 24, "C  RESUME RUN", TEXT_MINT);
  field(25, 209, 66, desk->run_error ? "No timetable for this code. Press N to choose a new one." :
        "H FIELD MANUAL   ESC TITLE   Q QUIT", desk->run_error ? TEXT_RED : TEXT_MUTED);
}

/* Print the mailed totals and one cancellation mark per finished leg. */
static void report_labels(const struct Desk *desk) {
  field(210, 32, 19, desk->rehearsal ? "REHEARSAL" : "NIGHT RUN", TEXT_AMBER);
  field(210, 44, 5, "CODE", TEXT_MUTED);
  four_digits(232, 44, desk->receipt.code, TEXT_PAPER);
  field(32, 73, 39, "DISTRICT                     ON TIME", TEXT_AMBER);
  field(209, 73, 19, "SCORE", TEXT_AMBER);
  large_digits(209, 86, receipt_score(&desk->receipt), 3, PAPER);
  int mail = 0;
  for (int i = 0; i < RUN_LEGS; ++i) {
    int y = 94 + i * 17;
    int quota = run_leg_mail(i);
    mail += quota;
    field(32, y, 25, run_leg_name(i), TEXT_PAPER);
    two_digits(149, y, desk->leg_grade[i], desk->leg_grade[i] == quota ? TEXT_MINT : TEXT_AMBER);
    letter(157, y, '/', TEXT_MUTED);
    two_digits(161, y, quota, TEXT_PAPER);
  }
  int perfect = desk->receipt.on_time == mail && !desk->receipt.recoveries;
  field(209, 122, 19, perfect ? "GOLD SEAL" : "RUN COMPLETE", perfect ? TEXT_AMBER : TEXT_MINT);
  field(209, 136, 12, "RECOVERIES", TEXT_MUTED);
  recovery_count(260, 136, desk->receipt.recoveries, TEXT_PAPER);
  const char *filing = "Receipt complete.";
  if (desk->rehearsal) filing = "Rehearsal complete. Play the code to earn a ledger score.";
  else if (desk->record_status > 0) filing = "Filed in the high-score ledger.";
  else if (desk->record_status < 0) filing = "SD1 could not save this receipt. Press S to retry.";
  field(32, 166, 64, filing, desk->record_status < 0 ? TEXT_RED : TEXT_MINT);
  field(32, 179, 64, "100 ON TIME   25 LATE   MINUS 25 PER RECOVERY", TEXT_MUTED);
  field(32, 201, 64, "ENTER BACK TO DESK     Q QUIT", TEXT_PAPER);
}

/* Show all mail and its current disposition so a player can plan beyond four rows. */
static void manifest_labels(const struct Desk *desk) {
  const struct RailState *rail = &desk->rail;
  const struct RailShift *shift = rail->shift;
  field(152, 28, 35, shift->name, TEXT_AMBER);
  field(152, 36, 6, "HELD", TEXT_MUTED);
  time_label(176, 36, rail->ticks, TEXT_PAPER);
  field(36, 55, 65, "NO      DEPART     FROM     TO      DUE      STATUS       SLACK", TEXT_AMBER);
  for (int i = 0; i < shift->job_count; ++i) {
    int y = MANIFEST_TOP + 2 + i * MANIFEST_ROW;
    const struct RailJob *job = shift->jobs + i;
    letter(27, y, i == desk->manifest_job ? '>' : ' ', TEXT_MINT);
    two_digits(36, y, i + 1, TEXT_PAPER);
    letter(48, y, job->express ? '+' : ' ', TEXT_AMBER);
    time_label(68, y, job->tick, TEXT_PAPER);
    int origin = shift->nodes[job->start].terminal;
    if (origin >= 0) yard_label(112, y, origin);
    else {
      field(112, y, 2, "IN", TEXT_MUTED);
      letter(120, y, '0' + gate_number(shift, job->start), TEXT_PAPER);
    }
    yard_label(148, y, job->color);
    if (job->due) time_label(180, y, job->due, TEXT_PAPER);
    else field(180, y, 5, "-", TEXT_MUTED);
    const char *status = rail->orders[i] ? "ORDER FILED" : "AT PLATFORM";
    int tone = TEXT_MUTED;
    if (rail->delivered_jobs & (1u << i)) {
      int late = (rail->late_jobs & (1u << i)) != 0;
      status = late ? "LATE" : "STAMPED";
      tone = late ? TEXT_AMBER : TEXT_MINT;
    } else {
      const struct RailTrain *train = train_for_job(rail, i);
      if (train) {
        status = train->waiting ? "HELD AT RED" : rail->orders[i] ? "ORDER FILED" : "EN ROUTE";
        tone = train->waiting ? TEXT_AMBER : TEXT_PAPER;
        if (job->due && job->due < rail->ticks) tone = TEXT_RED;
      }
    }
    field(216, y, 12, status, tone);
    if (job->due && desk->manifest_arrival[i] >= 0) {
      slack_label(268, y, job->due - desk->manifest_arrival[i]);
    } else {
      field(268, y, 6, "-", TEXT_MUTED);
    }
  }
  field(28, 181, 66, "+ EXPRESS   /   SLACK IS BEST IF GREEN, ACTUAL AFTER STAMP", TEXT_MUTED);
  field(28, 204, 66, "ARROWS SELECT    ENTER FOLLOW    P ORDER    C CAB    ESC BACK", TEXT_PAPER);
}

/* Teach the points first, then the forecast and methods of recalling the tape. */
static void manual_labels(void) {
  field(28, 28, 64, "NIGHT POST  /  DISPATCH FIELD MANUAL", TEXT_AMBER);
  field(28, 51, 46, "THE RAILWAY", TEXT_PAPER);
  field(28, 61, 46, "Match each train to its colored yard.", TEXT_MUTED);
  field(28, 69, 46, "Click a switch or press its number.", TEXT_MUTED);
  field(28, 77, 46, "Green points show the manual exit.", TEXT_MUTED);
  field(28, 85, 46, "Either branch feeds the common stem.", TEXT_MUTED);
  field(28, 97, 46, "Click a signal or press its letter.", TEXT_MUTED);
  field(28, 105, 46, "Red holds a train in its approach block.", TEXT_MUTED);
  field(28, 113, 46, "IF GREEN previews opening the next red.", TEXT_MUTED);
  field(28, 120, 64, "WAYBILLS AND RECALL", TEXT_PAPER);
  field(28, 130, 64, "TAB selects a train. P picks a route and files its own points.", TEXT_MUTED);
  field(28, 138, 64, "V forecasts six seconds. The release test checks up to 20.", TEXT_MUTED);
  field(28, 146, 64, "U recalls five seconds, or the last point after a wrong yard.", TEXT_MUTED);
  field(28, 154, 64, "B shows the waybills. C opens the selected train's cab.", TEXT_MUTED);
  field(28, 165, 64, "Night Run   /   + marks express. Deliver by the due time.", TEXT_AMBER);
  field(28, 185, 64, "SPACE Run or hold    . Step    X Speed    R Retry    M Sound", TEXT_PAPER);
  field(28, 197, 64, "ENTER / H / ESC / CLICK  Back to desk", TEXT_MINT);
}

/* Draw a high-contrast relative pointer without changing hardware sprites. */
static void pointer_art(const struct Desk *desk) {
  int x = desk->mouse_x >> 1;
  int y = desk->mouse_y >> 1;
  stroke(x, y, x + 2, y + 7, INK, STROKE_WIRE);
  stroke(x, y, x + 7, y + 5, INK, STROKE_WIRE);
  stroke(x + 2, y + 7, x + 7, y + 5, INK, STROKE_WIRE);
  stroke(x + 1, y + 1, x + 5, y + 4, PAPER, STROKE_WIRE);
  stroke(x + 1, y + 1, x + 2, y + 5, PAPER, STROKE_WIRE);
  dirty(x, y, 8, 8);
}

/* Layer routes behind the locomotives and incident pins above the chart. */
static void draw_railway(const struct Desk *desk, const struct RailIncident *incident) {
  const struct RailState *rail = &desk->rail;
  if (desk->scene == DESK_PLAN) {
    if (desk->cards.count) {
      const struct RouteCard *card = desk->cards.cards + desk->card_index;
      trace_art(desk, card->nodes, card->count, STROKE_CARD);
    }
  } else if (desk->forecast_on && rail->status == RAIL_RUNNING) {
    const struct WaybillTrace *trace = &desk->forecast.trace;
    trace_art(desk, trace->nodes, trace->count, STROKE_PLAN);
  }
  unsigned short alert = rail->status == RAIL_FAULT ? LAMP_RED : LAMP_GOLD;
  if (incident) incident_art(rail->shift, incident, alert);
  for (int i = 0; i < rail->shift->node_count; ++i) {
    const struct RailNode *node = rail->shift->nodes + i;
    if (node->junction >= 0) switch_art(rail, i);
    if (node->signal >= 0) signal_art(node, rail->signals[node->signal]);
  }
  for (int i = 0; i < RAIL_MAX_TRAINS; ++i) {
    const struct RailTrain *train = rail->trains + i;
    if (train->active) train_art(rail->shift, train, desk->tick_phase, train->job == desk->focus);
  }
  if (incident) incident_pin(rail->shift, incident, alert);
}

/* Compose changing parts after restoring the previous frame's sprites. */
void desk_draw(const struct Desk *desk) {
  restore_damage();
  if (desk->scene == DESK_TITLE) {
    title_train(desk->visual_frame);
    title_labels(desk);
  } else if (desk->scene == DESK_MANUAL) manual_labels();
  else if (desk->scene == DESK_RUN) run_desk_labels(desk);
  else if (desk->scene == DESK_REPORT) report_labels(desk);
  else if (desk->scene == DESK_MANIFEST) manifest_labels(desk);
  else if (desk->scene == DESK_TUTORIAL) {
    const struct RailIncident *incident = visible_incident(desk);
    if (desk->rail.status == RAIL_RUNNING && desk->tutorial_stage == TUTORIAL_WAIT &&
        desk->release.incident.reason) {
      incident = &desk->release.incident;
    }
    draw_railway(desk, incident);
    tutorial_target(desk);
    tutorial_labels(desk);
  } else {
    const struct RailIncident *incident = visible_incident(desk);
    if (desk->cab && desk->scene == DESK_ROUTE) draw_cab(desk);
    else draw_railway(desk, incident);
    route_labels(desk, incident);
  }
  if (desk->mouse_visible) pointer_art(desk);
}
