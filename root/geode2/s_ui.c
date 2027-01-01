/* What the pages of the sandbox are made of (s_ui.h). */
#include "s_ui.h"
#include "assets.h"

struct Ui ui;

#define TARGETS 200
struct Target {
  short x;
  short y;
  short w;
  short h;
  int id;
};
static struct Target targets[TARGETS];
static int target_count;
#define UNHEARD -2                   /* wherever it is now, only its moving counts */
static int mouse_x = -1;             /* where the mouse was heard of last */
static int mouse_y;
static int cross_time;               /* ticks an arrow key has been down */
static int left_down;                /* the button or key that clicked is still held: IN_* */

void ui_open(int keys){
  ui.left = 0;
  ui.right = 0;
  ui.held = 0;
  ui.over = -1;
  ui.key = 0;
  left_down = 0;
  mouse_x = keys ? UNHEARD : -1;
  ui.mouse = !keys;
}

void ui_clear(void){ target_count = 0; }

void ui_target(int x, int y, int w, int h, int id){
  if (target_count == TARGETS) return;
  struct Target* t = &targets[target_count++];
  t->x = (short)x;
  t->y = (short)y;
  t->w = (short)w;
  t->h = (short)h;
  t->id = id;
}

/* The target at a place, the one on top. */
static int target_at(int x, int y){
  for (int i = target_count - 1; i >= 0; --i){
    struct Target* t = &targets[i];
    if (x >= t->x && y >= t->y && x < t->x + t->w && y < t->y + t->h) return i;
  }
  return -1;
}

static void go_to(struct Target* t){
  ui.x = t->x + t->w / 2;
  ui.y = t->y + t->h / 2;
}

void ui_go(int id){
  for (int i = 0; i < target_count; ++i) if (targets[i].id == id) go_to(&targets[i]);
}

/* From here to the next target in a direction: near ones first, straight ones rather than
 * those aside. */
static void step(int dx, int dy){
  int best = -1;
  int least = 1 << 28;
  int now = target_at(ui.x, ui.y);
  int from_x = now >= 0 ? targets[now].x + targets[now].w / 2 : ui.x;
  int from_y = now >= 0 ? targets[now].y + targets[now].h / 2 : ui.y;
  for (int i = 0; i < target_count; ++i){
    struct Target* t = &targets[i];
    int x = t->x + t->w / 2 - from_x;
    int y = t->y + t->h / 2 - from_y;
    int along = x * dx + y * dy;
    int aside = fx_abs(x * dy) + fx_abs(y * dx);
    /* What lies beside a wide target is reached from all of it. */
    if (i == now || along < 4 || aside > along * 3 + t->w / 2) continue;
    int far = along + aside * 3;
    if (far >= least) continue;
    least = far;
    best = i;
  }
  if (best >= 0) go_to(&targets[best]);
}

#define CROSS_WAIT 16                /* ticks until a held key goes on by itself */
#define CROSS_PACE 5
void ui_look(struct Input* in, int typing){
  int was = ui.over;
  int key = in->key;
  ui.shift = in->held & IN_RUN;
  ui.scroll = in->scroll;
  if (mouse_x != UNHEARD && (in->point_x != mouse_x || in->point_y != mouse_y)){
    ui.x = in->point_x;
    ui.y = in->point_y;
    ui.mouse = 1;
  }
  mouse_x = in->point_x;
  mouse_y = in->point_y;
  int cross = in->cross;
  if (!typing) cross |= (in->held & IN_RIGHT ? 1 : 0) | (in->held & IN_LEFT ? 2 : 0) | (in->held & IN_BACK ? 4 : 0) | (in->held & IN_FORWARD ? 8 : 0);
  if (cross){
    ui.mouse = 0;
    if (cross_time == 0 || (cross_time >= CROSS_WAIT && (cross_time - CROSS_WAIT) % CROSS_PACE == 0)) step((cross & 1) - (cross >> 1 & 1), (cross >> 2 & 1) - (cross >> 3 & 1));
    cross_time += 1;
  } else cross_time = 0;
  int at = target_at(ui.x, ui.y);
  ui.over = at < 0 ? -1 : targets[at].id;
  if (ui.over != was && ui.over >= 0) audio_effect(SFX_MENU_MOVE, 40);
  ui.by_key = key != KEY_CLICK_LEFT;
  ui.left = key == KEY_CLICK_LEFT || key == UI_KEY_ENTER || (!typing && (key == 'e' || key == 'q' || key == ' '));
  ui.right = key == KEY_CLICK_RIGHT || (!typing && key == 'r');
  if (ui.left) left_down = key == KEY_CLICK_LEFT || key == 'q' ? IN_DIG : key == ' ' ? IN_JUMP : IN_USE;
  /* A press shows in `held` a tick later at the latest. */
  ui.held = ui.left ? 1 : ui.held && (in->held & left_down) && ui.over == was ? ui.held + 1 : 0;
  ui.key = ui.left || ui.right ? 0 : key;
}

/* ---- to look at ---- */

static struct Flat* flat(struct Frame* f, int kind, int what, int x, int y, int w, int h, int fade){
  static struct Flat none;
  struct Flat* t = f->flats < FLATS_MAX ? &f->flat[f->flats++] : &none;
  t->kind = (short)kind;
  t->what = (short)what;
  t->x = (short)x;
  t->y = (short)y;
  t->w = (short)w;
  t->h = (short)h;
  t->colour = 0;
  t->fade = (short)fade;
  return t;
}

void ui_pane(struct Frame* f, int x, int y, int w, int h){ flat(f, FLAT_GLASS, 0, x, y, w, h, 0); }
void ui_cells(struct Frame* f, int x, int y, int columns, int rows){ flat(f, FLAT_CELLS, UI_PITCH, x, y, columns, rows, 0); }

void ui_frame(struct Frame* f, int x, int y, int w, int h, int colour){
  hud_box(f, x, y - 1, w, 1, colour, 0);
  hud_box(f, x, y + h, w, 1, colour, 0);
  hud_box(f, x - 1, y, 1, h, colour, 0);
  hud_box(f, x + w, y, 1, h, colour, 0);
}

void ui_sign(struct Frame* f, int icon, int x, int y, int fade){ if (fade < 8) flat(f, FLAT_SIGN, icon, x, y, 0, 0, fade); }
int ui_sign_width(int icon){ return (int)(SICON_AT(icon)[0] & 0xFFFF); }
int ui_sign_height(int icon){ return (int)(SICON_AT(icon)[0] >> 16); }

int ui_number_width(int n){
  int w = 5;
  for (; n >= 10; n /= 10) w += 4;
  return w;
}

int ui_number(struct Frame* f, int n, int x, int y, int red){
  int end = x + ui_number_width(n) - 1;
  int at = end - 4;
  do {
    ui_sign(f, (red ? SICON_RED_0 : SICON_NUM_0) + n % 10, at, y, 0);
    at -= 4;
    n /= 10;
  } while (n);
  return end;
}

int ui_large(struct Frame* f, int n, int x, int y, int fade){
  char text[12];
  int i = 11;
  text[11] = 0;
  do {
    text[--i] = (char)('0' + n % 10);
    n /= 10;
  } while (n && i > 0);
  return x + hud_text(f, x, y, text + i, fade);
}

void ui_thing(struct Frame* f, int item, int count, int x, int y, int fade){
  if (item > 0 && item < ITEM_END) flat(f, FLAT_THING, item, x, y, 0, 0, fade)->colour = (short)count;
}

void ui_pointer(struct Frame* f, struct Stack* carried){
  if (carried && carried->count) ui_thing(f, carried->item, carried->count, ui.x - 2, ui.y - 2, 0);
  else if (ui.mouse) ui_sign(f, SICON_POINTER, ui.x, ui.y, 0);
}
