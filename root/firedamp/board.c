/* Small pictures on a plate; see board.h. */
#include "plat.h"
#include "scene.h"
#include "hud.h"
#include "board.h"

/* The plate with its tones and pixels right behind it, in memory that both processes see. */
struct Board {
  struct Plate plate;
  unsigned tones[256];
  unsigned char pixels[20672];       /* BOARD_W x BOARD_H: numbers of tones, 0 is clear */
};
static struct Board* board;
static int on_what;                  /* the two numbers of what is on it */
static int on_whose;

void board_init(void){
  board = (struct Board*)plat_shared_pages(sizeof(struct Board));
  if (!board) return;
  board->plate.w = BOARD_W;
  board->plate.h = BOARD_H;
  board->plate.tones = sizeof(struct Plate);
  board->plate.pixels = sizeof(struct Plate) + 1024;
}

int board_wants(int what, int whose){
  if (!board || (what == on_what && whose == on_whose)) return 0;
  on_what = what;
  on_whose = whose;
  for (int i = 0; i < BOARD_W * BOARD_H; i++) board->pixels[i] = 0;
  return 1;
}

/* A colour's number among the board's tones, from the sums of a channel over 4
 * pixels of an icon (0..60 each), in 8 steps. */
static int ink_of(int r, int g, int b){
  static short light[8] = {192, 400, 496, 564, 620, 672, 724, 788};  /* a tone's field that looks as bright as a step does */
  static short known[512];           /* by the three steps: its number, or 0 */
  static int inks;
  int key = r >> 3 << 6 | g >> 3 << 3 | b >> 3;
  if (!known[key] && inks < 255){
    known[key] = ++inks;
    board->tones[inks] = TONE(light[r >> 3], light[g >> 3], light[b >> 3]);
  }
  return known[key];
}

void board_icon(struct Icon* icon, int left, int top, int dark){
  if (!icon || !board) return;
  unsigned short* in = (unsigned short*)((char*)icon + icon->pixels);
  unsigned char* out = board->pixels + top * BOARD_W + left;
  int part = dark ? 2 : 4;
  for (int y = 0; y < SMALL_W; y++){
    for (int x = 0; x < SMALL_W; x++){
      int r = 0;
      int g = 0;
      int b = 0;
      int n = 0;
      for (int k = 0; k < 4; k++){
        int c = in[(y * 2 + (k >> 1)) * ICON_W + x * 2 + (k & 1)];
        if (c & ICON_CLEAR) continue;
        r += c & 15;
        g += c >> 4 & 15;
        b += c >> 8 & 15;
        n++;
      }
      if (n > 1) out[y * BOARD_W + x] = ink_of(r * part / n, g * part / n, b * part / n);
    }
  }
}

void board_lay(int y, int high){
  if (board) scene_window(&board->plate, BOARD_X, y, BOARD_W, high, 0, 0, 0);
}
