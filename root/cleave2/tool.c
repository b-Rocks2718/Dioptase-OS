/* The device in the player's hands; see tool.h. */
#include "fx.h"
#include "plat.h"
#include "level.h"
#include "surf.h"
#include "render.h"
#include "world.h"
#include "tool.h"

#define PIXELS 21760                 /* TOOL_W * TOOL_H */
#define FILE_STEP 65280              /* a picture and its mask */
#define RUN_BYTES 1360               /* TOOL_H * TOOL_RUNS * 2 */
#define MASK_ROOM 1                  /* lit by the room; 2 shines by itself */
#define HOME_X 176                   /* where its picture belongs on the screen */
#define HOME_Y 116
#define KICK_TICKS 13

static unsigned char* file;
static unsigned short* pictures;     /* [picture * TOOL_SHADES + shade] of PIXELS */
static unsigned char* runs;          /* [picture] of RUN_BYTES */

static int raised;                   /* 0 out of sight .. 65536 */
static int sway[2];                  /* lags behind the view, Q4 pixels */
static int last_yaw;
static int last_pitch;
static int light;                    /* of the room, Q8, following it slowly */

int tool_init(void){
  int n = 0;
  file = (unsigned char*)plat_map_file("/cleave2/data/tool.dat", &n);
  pictures = (unsigned short*)plat_shared_pages(TOOL_PICTURES * TOOL_SHADES * PIXELS * 2);
  runs = (unsigned char*)plat_shared_pages(TOOL_PICTURES * RUN_BYTES);
  if (!pictures || !runs) return -1;
  if (n != TOOL_PICTURES * FILE_STEP){
    plat_log("cleave2: cannot read /cleave2/data/tool.dat\n", 0);
    return -1;
  }
  return TOOL_PICTURES * TOOL_SHADES;
}

unsigned short* tool_picture(int which){ return pictures + which * PIXELS; }

unsigned char* tool_runs(int which){ return runs + which / TOOL_SHADES * RUN_BYTES; }

/* The digits: five rows of three bits, the top row in the highest. */
static int digit[10] = {31599, 11415, 29671, 29647, 23497, 31183, 31215, 29257, 31727, 31695};

/* One row of a digit, three pixels wide. */
static int digit_row(int n, int row){ return (digit[n % 10] >> (12 - row * 3)) & 7; }

/* The same with each pixel twice as wide. */
static int wide_row(int n, int row){
  int bits = digit_row(n, row);
  return ((bits & 4) << 3 | (bits & 4) << 2) | ((bits & 2) << 2 | (bits & 2) << 1) | ((bits & 1) << 1 | (bits & 1));
}

int tool_wrist(int number, int y){
  int row = y >> 1;
  if (number >= NO_NUMBER) return 0;
  if (number < 0) return (row == 2 ? 15 << 9 : 0) | wide_row(-number, row);
  if (number < 10) return wide_row(number, row) << 4;
  if (number < 100) return wide_row(number / 10, row) << 8 | wide_row(number, row);
  return (digit_row(number / 100, row) << 8 | digit_row(number / 10, row) << 4 | digit_row(number, row)) << 1;
}

/* Find the covered stretches of a row and put the widest first. */
static void find_runs(unsigned char* mask, unsigned char* run){
  int k = 0;
  int open = 0;
  for (int x = 0; x < TOOL_W && k < TOOL_RUNS * 2; x++){
    if ((mask[x] != 0) == open) continue;
    run[k++] = x;
    open = !open;
  }
  while (k < TOOL_RUNS * 2) run[k++] = TOOL_W;
  for (k = 2; k < TOOL_RUNS * 2; k += 2){
    int a = run[k];
    int b = run[k+1];
    if (b - a <= run[1] - run[0]) continue;
    run[k] = run[0];
    run[k+1] = run[1];
    run[0] = a;
    run[1] = b;
  }
}

/* One picture in one shade, dithered to the display's colours. All shades of a
 * picture cover the same stretches; whoever draws the first one finds them. */
void tool_prepare(int job){
  int shade = job % TOOL_SHADES;
  unsigned short* src = (unsigned short*)(file + job / TOOL_SHADES * FILE_STEP);
  unsigned char* mask = (unsigned char*)(src + PIXELS);
  unsigned short* dst = tool_picture(job);
  unsigned char* run = tool_runs(job);
  int dim = 88 + shade * 42;                     /* of 256 */
  for (int y = 0; y < TOOL_H; y++){
    if (shade == 0) find_runs(mask, run);
    for (int x = 0; x < TOOL_W; x++){
      int m = mask[x];
      if (!m) continue;
      int c = src[x];
      int l = m == MASK_ROOM ? dim : 256;
      int n = surf_noise[((y & 63) << 6) + (x & 63)] << 4;
      int r = (((c & 31) * 240 / 31) * l + n) >> 12;
      int g = ((((c >> 5) & 63) * 240 / 63) * l + n) >> 12;
      int b = (((c >> 11) * 240 / 31) * l + n) >> 12;
      dst[x] = r | (g << 4) | (b << 8);
    }
    src += TOOL_W;
    mask += TOOL_W;
    dst += TOOL_W;
    run += TOOL_RUNS * 2;
  }
}

void tool_reset(void){
  raised = 0;
  sway[0] = 0;
  sway[1] = 0;
  last_yaw = you[eyes].yaw;
  last_pitch = you[eyes].pitch;
  light = -1;
}

int tool_down;

void tool_tick(void){
  struct Player* p = &you[eyes];
  int eye[3];
  int goal = !tool_down && !p->dead && !(p->bench && (tools & 3)) ? ONE_M : 0;
  raised += fx_clamp((goal - raised) / 8 + (goal > raised ? 200 : -200), -5000, 5000);
  raised = fx_clamp(raised, 0, ONE_M);
  int dy = (p->yaw - last_yaw) & 65535;
  if (dy > 32768) dy -= 65536;
  int dp = p->pitch - last_pitch;
  if (fx_abs(dy) > 4000 || fx_abs(dp) > 4000){   /* came out of a cleft */
    dy = 0;
    dp = 0;
  }
  sway[0] = fx_clamp((sway[0] * 7 + dy) / 8, -190, 190);
  sway[1] = fx_clamp((sway[1] * 7 + dp) / 8, -140, 140);
  last_yaw = p->yaw;
  last_pitch = p->pitch;
  int now = 0;
  you_eye(p, eye);
  for (int d = 0; d < 5; d++){
    unsigned char* l = level_probe(eye[0], eye[1], eye[2], d);
    now += l[0] + l[1] * 2 + l[2];
  }
  now = now * 256 / 20;
  light = light < 0 ? now : light + (now - light) / 12;
}

void tool_show(struct Frame* f, int seen){
  f->tool = -1;
  if (!seen || raised == 0) return;
  struct Player* p = &you[eyes];
  int v[3];
  int kick = p->recoil < KICK_TICKS ? KICK_TICKS - p->recoil : 0;
  to_frame(p->up, p->vel, v);
  for (int a = 0; a < 3; a++) v[a] = sized(v[a], -p->size);
  int pace = p->grounded ? fx_min(fx_abs(v[0]) + fx_abs(v[1]), 6000) : 0;
  int side = fx_mul30(pace, fx_sin(p->stride >> 2)) / 1500;
  int bob = fx_abs(fx_mul30(pace, fx_sin(p->stride >> 2))) / 2200;
  int fall = p->grounded || p->held ? 0 : fx_clamp(v[2] / 2600, -5, 5);
  f->tool_x = HOME_X + side + sway[0] / 16 + kick * 2 / 3;
  f->tool_y = HOME_Y + bob + sway[1] / 16 + kick * 3 / 4 - fall + ((ONE_M - raised) * 110 >> 16);
  int pic = p->holding >= 0 ? TOOL_HOLD : (p->recoil < KICK_TICKS ? TOOL_FIRE : TOOL_REST) + p->last_fired;
  if (!(tools & 3)) pic = p->holding >= 0 || world_target() >= 0 ? TOOL_REACH : TOOL_BARE;
  int shade = fx_clamp((light >> 8) / 44, 0, TOOL_SHADES - 1);
  f->tool = pic * TOOL_SHADES + shade;
  f->number = p->number;
}
