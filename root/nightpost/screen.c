/* The foreground desk writes borrowed user mappings for the 80x60 text layer
 * (0x7FBD000..0x7FBF57F), glyphs (0x7FE8000..0x7FEFFFF), and complete pixel
 * rows 0..235 (0x7FC0000..0x7FE4DFF).
 * The application owns its RAM backdrop. The VGA device reads the mappings
 * as they are updated. Frame boundaries pace writes; scanout atomicity is
 * unspecified. The shell reclaims the display after the process exits. */
#include "nightpost.h"
#include "font.h"
#include "landscape.h"
#include "../crt/print.h"
#include "../crt/sys.h"
#include "../crt/vga.h"

#define TILE_BLANK 255
#define TILE_INK 0xC000
#define TILE_CLEAR 0xF000
#define TITLE_LETTER_SCALE 5
#define PANEL_INK 0x211
#define PANEL_LINE 0x653
#define PANEL_HIGH 0x432
#define PAPER 0xADF
#define INK 0x212
#define RAIL_BED 0x322
#define RAIL_STEEL 0x876
#define RAIL_GLINT 0xA98
#define LAMP_RED 0x55E
#define LAMP_GREEN 0x9E5
#define TEXT_PAPER 0xFE
#define TEXT_MUTED 0x93
#define TEXT_MINT 0x7E
#define TEXT_AMBER 0xF9
#define TEXT_RED 0xEE

/* A sprite's footprint is restored from the cached map before repainting. */
struct Damage {
  int left;
  int top;
  int right;
  int bottom;
};

/* Bcc uses a literal array length for the 320 by 236 pixel backdrop. */
static unsigned short backdrop[75520];
static unsigned short tile_cache[FB_NUM_TILES];
static volatile unsigned short *pixels;
static volatile unsigned short *pixel_fb;
static volatile unsigned short *tile_fb;
/* One footprint per train, switch, and signal, plus incident and pointer. */
static struct Damage damage[32];
static int damage_count;
static const unsigned short colors[4] = {0x78F, 0x5CF, 0xAE5, 0xFB9};
static const unsigned short shadows[4] = {0x336, 0x356, 0x563, 0x755};
static const unsigned char inks[4] = {0xF2, 0xF9, 0x7E, 0xB7};
static const char *const yards[4] = {"ROSE", "GOLD", "JADE", "IRIS"};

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

/* Draw straight rails and their ties. The quieter single-width strokes are
 * also used for switch alignment, cursor, and locomotive detailing. */
static void stroke(int x, int y, int x2, int y2, unsigned short color, int track) {
  int dx = magnitude(x2 - x);
  int dy = magnitude(y2 - y);
  int sx = x < x2 ? 1 : -1;
  int sy = y < y2 ? 1 : -1;
  int err = dx - dy;
  int step = 0;
  while (1) {
    if (track) {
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
  if (damage_count >= (int)(sizeof(damage) / sizeof(damage[0]))) return;
  struct Damage *area = damage + damage_count++;
  area->left = x > 0 ? x : 0;
  area->top = y > 0 ? y : 0;
  area->right = x + w < DESK_WIDTH ? x + w : DESK_WIDTH;
  area->bottom = y + h < DESK_HEIGHT ? y + h : DESK_HEIGHT;
}

/* Restore the last frame's changed footprints as row spans. */
static void restore_damage(void) {
  for (int i = 0; i < damage_count; ++i) {
    const struct Damage *a = damage + i;
    for (int y = a->top; y < a->bottom; ++y) {
      const unsigned short *source = backdrop + offset(a->left, y);
      volatile unsigned short *target = pixel_fb + offset(a->left, y);
      for (int x = a->left; x < a->right; ++x) *target++ = *source++;
    }
  }
  damage_count = 0;
}

/* Print a letterpress layer beneath the title's painted face. */
static void large_word(int x, int y, const char *word, unsigned short face) {
  for (; *word; ++word) {
    for (int row = 0; row < 7; ++row) {
      unsigned bits = upper_face[*word - 'A'][row];
      for (int col = 0; col < 5; ++col) {
        if (bits & (16u >> col)) {
          int px = x + col * TITLE_LETTER_SCALE;
          int py = y + row * TITLE_LETTER_SCALE;
          box(px, py, TITLE_LETTER_SCALE, TITLE_LETTER_SCALE, face);
        }
      }
    }
    x += 6 * TITLE_LETTER_SCALE;
  }
}

/* Frame the title ledger without covering the viaduct below the wordmark. */
static void title_art(void) {
  large_word(17, 27, "NIGHT", 0x222);
  large_word(16, 24, "NIGHT", PAPER);
  large_word(17, 67, "POST", 0x222);
  large_word(16, 64, "POST", PAPER);
  box(16, 103, 145, 1, 0x685);
  box(16, 104, 44, 1, 0xAC6);
  panel(MENU_X - 3, 29, MENU_WIDTH + 6, 135);
  for (int i = 0; i < RAIL_SHIFTS; ++i) {
    int y = MENU_TOP + i * MENU_ROW;
    box(MENU_X + 5, y + 14, MENU_WIDTH - 12, 1, PANEL_HIGH);
  }
  panel(7, 205, 306, 25);
  box(166, 209, 1, 16, PANEL_LINE);
}

/* Glints follow the little engine's exhaust before dispersing over the valley. */
static void title_steam(unsigned frame) {
  for (unsigned i = 0; i < 4; ++i) {
    int age = ((frame >> 2) + 11 * i) & 31;
    int x = 166 - age * 2;
    int y = 132 - (age >> 1) + (i & 1);
    unsigned short color = age < 16 ? 0xB99 : 0xA87;
    box(x, y, 3 + (age >> 3), 1, color);
    dot(x + 1, y - 1, age < 10 ? 0xCBA : 0x976);
  }
  dirty(104, 115, 69, 19);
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

/* Paint stationary rail lines, scenery, depots, and the console bezel. */
static void route_art(const struct RailShift *shift) {
  for (int i = 0; i < shift->edge_count; ++i) {
    const struct RailEdge *edge = shift->edges + i;
    const struct RailNode *a = shift->nodes + edge->a;
    const struct RailNode *b = shift->nodes + edge->b;
    stroke(a->x, a->y, b->x, b->y, RAIL_GLINT, 1);
  }
  for (int i = 0; i < shift->job_count; ++i) {
    int start = shift->jobs[i].start;
    const struct RailNode *source = shift->nodes + start;
    if (source->terminal >= 0) continue;
    box(source->x - 6, source->y - 5, 13, 11, INK);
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
      box(x - 6, y - 5, 13, 12, INK);
      box(x - 5, y - 5, 11, 9, shadows[c]);
      box(x - 4, y - 4, 9, 1, colors[c]);
      box(x - 4, y + 4, 9, 1, RAIL_STEEL);
      tiny(x - 1, y - 2, small_yards[c], colors[c]);
    }
  }
  panel(7, 5, 306, 25);
  box(79, 8, 1, 19, PANEL_LINE);
  box(225, 8, 1, 19, PANEL_LINE);
  panel(228, 35, 89, 117);
  panel(CLOCK_X, CLOCK_Y, CLOCK_WIDTH, CLOCK_HEIGHT);
  panel(7, 194, 306, 37);
  box(12, 214, 296, 1, PANEL_HIGH);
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
  if (desk->scene == DESK_ROUTE) {
    paint_landscape(backdrop, desk->chapter);
    route_art(desk->rail.shift);
  } else {
    paint_landscape(backdrop, -1);
    if (desk->scene == DESK_TITLE) title_art();
    else manual_art();
  }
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

/* Interpolate each train on its current block and draw its lit cab and tender. */
static void train_art(const struct RailShift *shift, const struct RailTrain *train,
                      int phase) {
  const struct RailNode *a = shift->nodes + train->from;
  const struct RailNode *b = shift->nodes + train->to;
  int dx = b->x - a->x;
  int dy = b->y - a->y;
  int progress = train->progress * TICK_FRAMES + phase;
  int duration = train->duration * TICK_FRAMES;
  if (!duration) return;
  if (train->waiting) progress = duration > TICK_FRAMES ? duration - TICK_FRAMES : 0;
  else if (progress > duration) progress = duration;
  int x = a->x + dx * progress / duration;
  int y = a->y + dy * progress / duration;
  int scale = magnitude(dx) > magnitude(dy) ? magnitude(dx) : magnitude(dy);
  if (!scale) return;
  int ax = dx * 3 / scale;
  int ay = dy * 3 / scale;
  int px = (dy > 0) - (dy < 0);
  int py = (dx < 0) - (dx > 0);
  int color = train->color;
  stroke(x - 3 * ax + 2 * px, y - 3 * ay + 2 * py,
         x + ax + 2 * px, y + ay + 2 * py, INK, 0);
  stroke(x - 3 * ax + px, y - 3 * ay + py, x + ax + px, y + ay + py, INK, 0);
  stroke(x - 3 * ax - px, y - 3 * ay - py, x + ax - px, y + ay - py, INK, 0);
  stroke(x - 3 * ax, y - 3 * ay, x - ax, y - ay, shadows[color], 0);
  stroke(x - ax + px, y - ay + py, x + ax + px, y + ay + py, colors[color], 0);
  stroke(x - ax, y - ay, x + ax, y + ay, colors[color], 0);
  dot(x - 2 * ax + px, y - 2 * ay + py, colors[color]);
  dot(x, y, PAPER);
  dot(x - 2 * ax, y - 2 * ay, colors[color]);
  dot(x - 3 * ax, y - 3 * ay, 0x36C);
  dot(x + ax, y + ay, 0xCFF);
  if (!train->waiting) {
    dot(x + 2 * ax, y + 2 * ay, 0x899);
    dot(x + 2 * ax + px, y + 2 * ay + py, 0x566);
  }
  dirty(x - 11, y - 11, 23, 23);
}

/* Highlight the incident without obscuring neighboring switch detail. */
static void incident_art(const struct RailState *rail) {
  int i = rail->fault_node;
  if (i < 0 || i >= rail->shift->node_count) return;
  int x = rail->shift->nodes[i].x;
  int y = rail->shift->nodes[i].y;
  box(x - 9, y - 9, 19, 1, LAMP_RED);
  box(x - 9, y + 9, 19, 1, LAMP_RED);
  box(x - 9, y - 8, 1, 17, LAMP_RED);
  box(x + 9, y - 8, 1, 17, LAMP_RED);
  dirty(x - 9, y - 9, 19, 19);
}

/* Distinguish every train's yard by a physical chip and letters in the desk. */
static void yard_label(int x, int y, int c) {
  field(x, y, 4, yards[c], inks[c]);
}

/* Show dispatch time, completed deliveries, and the next four departures. */
static void route_labels(const struct Desk *desk) {
  const struct RailState *rail = &desk->rail;
  const struct RailShift *shift = rail->shift;
  field(12, 12, 14, "NIGHT POST", TEXT_AMBER);
  field(84, 12, 32, shift->name, TEXT_PAPER);
  field(232, 12, 11, "DELIVERED", TEXT_MUTED);
  two_digits(276, 12, rail->delivered, TEXT_PAPER);
  letter(284, 12, '/', TEXT_MUTED);
  two_digits(288, 12, shift->job_count, TEXT_PAPER);

  field(236, 44, 19, "DEPARTURE BOARD", TEXT_AMBER);
  field(236, 56, 19, "SEC    FROM   TO", TEXT_MUTED);
  for (int i = 0; i < 4; ++i) {
    int y = 68 + i * 12;
    int index = rail->next_job + i;
    if (index < shift->job_count) {
      const struct RailJob *job = shift->jobs + index;
      time_label(236, y, job->tick, TEXT_PAPER);
      int origin = shift->nodes[job->start].terminal;
      if (origin >= 0) {
        yard_label(264, y, origin);
      } else {
        field(264, y, 4, "IN", TEXT_MUTED);
        letter(272, y, '0' + gate_number(shift, job->start), TEXT_PAPER);
      }
      yard_label(292, y, job->color);
    } else {
      field(236, y, 18, "- - -", TEXT_MUTED);
    }
  }
  field(236, 128, 4, "NOW", TEXT_MUTED);
  time_label(252, 128, rail->ticks, TEXT_PAPER);
  field(284, 128, 2, desk->speed == 1 ? "1X" : "2X", TEXT_AMBER);
  field(236, 140, 18, desk->muted ? "M  SOUND OFF" : "M  SOUND ON", TEXT_MUTED);

  field(240, 172, 17, "SPACE  /  HOLD", TEXT_AMBER);
  const char *message = shift->brief;
  int message_color = TEXT_PAPER;
  const char *controls = "1-9 SWITCH   SIGNAL LETTER   . STEP   X SPEED   R RETRY   H HELP  ESC BACK";
  if (!shift->signal_count) {
    controls = "1 SWITCH    SPACE RUN / HOLD    . STEP    R RETRY    H HELP    ESC BACK";
  }
  if (rail->status == RAIL_CLEAR) {
    message = desk->save_failed ? "SHIFT STAMPED   /   LOG UNSAVED" : "SHIFT STAMPED   /   ALL MAIL DELIVERED";
    message_color = TEXT_MINT;
    field(240, 172, 17, "ENTER  /  NEXT", TEXT_MINT);
    controls = "ENTER NEXT SHIFT    R REPLAY    ESC LEDGER";
    if (desk->chapter + 1 == RAIL_SHIFTS) {
      field(240, 172, 17, "ENTER  /  LEDGER", TEXT_MINT);
      controls = "ENTER LEDGER    R REPLAY    Q QUIT";
    }
  } else if (rail->status == RAIL_FAULT) {
    message = rail->fault;
    message_color = TEXT_RED;
    field(240, 172, 17, "ENTER  /  RETRY", TEXT_RED);
    controls = "ENTER RETRY    ESC LEDGER    H HELP";
  } else if (desk->paused) {
    field(240, 172, 17, "SPACE  /  RUN", TEXT_MINT);
  }
  field(12, 202, 73, message, message_color);
  field(12, 221, 73, controls, TEXT_MUTED);
}

/* Draw the schedule ledger and leave the running night scene in view. */
static void title_labels(const struct Desk *desk) {
  field(16, 112, 42, "THE NIGHT MAIL SERVICE", TEXT_PAPER);
  field(204, 36, 25, desk->stamps == (1u << RAIL_SHIFTS) - 1u ?
      "ALL ROUTES STAMPED" : "ROUTE LEDGER", TEXT_AMBER);
  for (int i = 0; i < RAIL_SHIFTS; ++i) {
    int y = (MENU_TOP + i * MENU_ROW + 4) & ~3;
    int selected = i == desk->chapter;
    letter(200, y, selected ? '>' : ' ', TEXT_MINT);
    letter(208, y, '1' + i, selected ? TEXT_AMBER : TEXT_MUTED);
    field(220, y, 19, rail_shift(i)->name, selected ? TEXT_PAPER : TEXT_MUTED);
    letter(300, y, (desk->stamps & (1u << i)) ? '+' : '.', TEXT_MINT);
  }
  field(16, 212, 35, "ENTER  OPEN SHIFT     ARROWS SELECT", TEXT_PAPER);
  field(176, 212, 32, "H  FIELD MANUAL    Q  QUIT", TEXT_PAPER);
  field(16, 221, 35, "gpt-6.2-sol / OpenAI Codex", TEXT_MUTED);
  field(176, 221, 32, desk->muted ? "M  SOUND OFF" : "M  SOUND ON", TEXT_MUTED);
}

/* Explain the physical rules and keyboard alternatives on one readable card. */
static void manual_labels(void) {
  field(28, 28, 64, "NIGHT POST  /  DISPATCH FIELD MANUAL", TEXT_AMBER);
  field(28, 52, 46, "01   READ THE TIMETABLE", TEXT_PAPER);
  field(28, 61, 46, "Each train carries mail for the yard", TEXT_MUTED);
  field(28, 69, 46, "with its color. Departure time is fixed.", TEXT_MUTED);
  field(28, 84, 46, "02   THROW THE POINTS", TEXT_PAPER);
  field(28, 93, 46, "Click a numbered switch or press its number.", TEXT_MUTED);
  field(28, 101, 46, "The green line is the selected exit.", TEXT_MUTED);
  field(28, 109, 46, "Trains from either branch join the stem.", TEXT_MUTED);
  field(28, 124, 64, "03   HOLD A TRAIN", TEXT_PAPER);
  field(28, 133, 64, "Click a lettered signal or press its letter. Red holds the", TEXT_MUTED);
  field(28, 141, 64, "train on its approach. Give the next train room to pass.", TEXT_MUTED);
  field(28, 157, 64, "Two trains sharing a block cause an incident. Retry with R.", TEXT_AMBER);
  field(28, 185, 64, "SPACE Run or hold    . Step while held    X Double speed", TEXT_PAPER);
  field(28, 197, 64, "ENTER / H / ESC / CLICK  Back to desk", TEXT_MINT);
}

/* Draw a high-contrast relative pointer without changing hardware sprites. */
static void pointer_art(const struct Desk *desk) {
  int x = desk->mouse_x >> 1;
  int y = desk->mouse_y >> 1;
  stroke(x, y, x + 2, y + 7, INK, 0);
  stroke(x, y, x + 7, y + 5, INK, 0);
  stroke(x + 2, y + 7, x + 7, y + 5, INK, 0);
  stroke(x + 1, y + 1, x + 5, y + 4, PAPER, 0);
  stroke(x + 1, y + 1, x + 2, y + 5, PAPER, 0);
  dirty(x, y, 8, 8);
}

/* Compose changing parts after restoring the previous frame's sprites. */
void desk_draw(const struct Desk *desk) {
  restore_damage();
  if (desk->scene == DESK_TITLE) {
    title_steam(desk->visual_frame);
    title_labels(desk);
  }
  else if (desk->scene == DESK_MANUAL) manual_labels();
  else {
    const struct RailState *rail = &desk->rail;
    for (int i = 0; i < rail->shift->node_count; ++i) {
      const struct RailNode *node = rail->shift->nodes + i;
      if (node->junction >= 0) switch_art(rail, i);
      if (node->signal >= 0) signal_art(node, rail->signals[node->signal]);
    }
    for (int i = 0; i < RAIL_MAX_TRAINS; ++i) {
      const struct RailTrain *train = rail->trains + i;
      if (train->active) train_art(rail->shift, train, desk->tick_phase);
    }
    if (rail->status == RAIL_FAULT) incident_art(rail);
    route_labels(desk);
  }
  if (desk->mouse_visible) pointer_art(desk);
}
