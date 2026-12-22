/* play: run a chamber on the development machine from a script.
 *
 *   play LEVEL SCRIPT [-o DIR] [-r OUT.dem] [-v]
 *
 * The script drives the game's own simulation the way a player would, one
 * command a line (# starts a comment); coordinates are metres, angles degrees:
 *
 *   wait N                 stand still for N ticks
 *   turn YAW PITCH         look that way
 *   aim X Y Z              look at a point
 *   go X Y                 walk there, looking where it goes
 *   slide X Y              walk there without turning
 *   leap X Y               the same as slide, jumping off at once
 *   hop X Y T              slide, jumping after T ticks
 *   steer X Y              push towards a point until standing on something
 *   fire 0|1, use, jump
 *   until COND [MAX]       wait for a condition, at most MAX ticks (600)
 *   expect COND            fail unless the condition holds
 *   shot NAME              write DIR/NAME.png
 *   cam NAME X Y Z YAW PITCH   the same, seen by a camera at that place
 *   film NAME N K          for the next N ticks a picture every K, NAMEnn.png
 *   print                  show the player's state
 *
 * COND: done, dead, alive, linked, holding, empty, event N, sig N, !sig N,
 *       open K (cleft K), ground, near X Y Z R (metres), box I X Y Z R,
 *       lift I X Y Z R
 *
 * -r writes the inputs in the format game.c plays back. Exit status 0 means
 * that every expect and until came true. */
#include "host.h"
#include "../../fx.h"
#include "../../level.h"
#include "../../surf.h"
#include "../../render.h"
#include "../../clefts.h"
#include "../../world.h"
#include "../../models.h"
#include "../../things.h"
#include "../../tool.h"

#define MAX_RECORD 40000

static struct Frame* frame;
static unsigned short* picture;
static const char* out_dir;
static int verbose;
static int failures;
static int line_no;
static int seen_event[128];
static unsigned record[MAX_RECORD][2];
static int nrecord;
static int film_left, film_every, film_count;
static char film_name[64];

static const char* cue_name[] = {"-", "jump", "land", "step", "fire0", "fire1", "open", "fizzle", "warp", "button on",
  "button off", "door", "grab", "drop", "thud", "flush", "die", "pad", "tick", "lit", "unlit", "done", "tool", "gone",
  "denied", "bark"};

static double metres(int v){ return v / 65536.0; }

static void draw_from(const char* name, int* pos, int yaw, int pitch, int roll, int tool){
  char path[512];
  struct Eye e;
  if (!out_dir) return;
  scene_eye(&e, pos[0], pos[1], pos[2], yaw, pitch, roll);
  int box = level_box_at(pos[0], pos[1], pos[2]);
  if (box < 0) printf("  line %d: camera inside a wall at %.2f %.2f %.2f\n", line_no, metres(pos[0]), metres(pos[1]), metres(pos[2]));
  scene_build(frame, &e);
  things_draw(frame, tool);
  tool_show(frame, tool);
  surf_signals(w.signal, 1000);
  for (int i = 0; i < SCR_W*240; i++) picture[i] = 0xF0F;
  raster_rows(frame, picture, 0, SCR_H);
  sprintf(path, "%s/%s.png", out_dir, name);
  host_png(path, picture, SCR_W, SCR_H, 2);
  if (verbose){
    printf("  %s: %d nodes %d views %d polys; views (columns x rows):", name, frame->nnodes, frame->nviews, frame->npolys);
    for (int i = 0; i < frame->nviews; i++) printf(" %dx%d", seen_views[i].x1 - seen_views[i].x0, seen_views[i].y1 - seen_views[i].y0);
    printf("\n");
  }
}

static void draw(const char* name){
  int pos[3], yaw, pitch, roll;
  world_camera(pos, &yaw, &pitch, &roll);
  draw_from(name, pos, yaw, pitch, roll, 1);
}

static void tick(int buttons, int turn, int look){
  struct Input in = {buttons, turn, look};
  unsigned a = buttons, b = (turn & 0xFFFF) | (unsigned)look << 16;
  if (nrecord && record[nrecord-1][1] == b && (record[nrecord-1][0] & 0xFFFF) == a && record[nrecord-1][0] >> 16 < 60000) record[nrecord-1][0] += 65536;
  else if (nrecord < MAX_RECORD){ record[nrecord][0] = a | 65536; record[nrecord++][1] = b; }
  world_tick(&in);
  things_tick();
  tool_tick();
  for (int i = 0; i < w.ncues; i++){
    int c = w.cue[i];
    if (c >= CUE_EVENT){
      seen_event[c - CUE_EVENT] = 1;
      printf("  t=%d event %d\n", w.time, c - CUE_EVENT);
    } else if (verbose && c != CUE_STEP && c != CUE_TICK) printf("  t=%d %s\n", w.time, cue_name[c]);
  }
  if (film_left > 0 && --film_left % film_every == 0){
    char name[80];
    sprintf(name, "%s%02d", film_name, film_count++);
    draw(name);
  }
}

static int wrap(int a){ a &= 65535; return a > 32768 ? a - 65536 : a; }

/* Turn part of the way towards an angle; easy at both ends, constant over
 * stretches of ticks so that recordings stay short. */
static int turn_rate, look_rate, turn_hold;
static int steer_view(int yaw, int pitch){
  int dy = wrap(yaw - w.me.yaw), dp = pitch - w.me.pitch;
  if (turn_hold-- <= 0){
    int far = fx_max(fx_abs(dy), fx_abs(dp));
    int n = far < 60 ? 1 : 3;
    int speed = fx_min(far / 6 + 20, 900);
    if (far <= speed){ turn_rate = dy; look_rate = dp; n = 1; }
    else { turn_rate = (double)dy * speed / far; look_rate = (double)dp * speed / far; }
    turn_hold = n - 1;
  }
  int done = dy == 0 && dp == 0;
  if (done) turn_rate = look_rate = turn_hold = 0;
  return done;
}

static void view_to(int yaw, int pitch){
  turn_hold = 0;
  for (int i = 0; i < 400 && !w.me.dead; i++){
    if (steer_view(yaw, pitch)) return;
    tick(0, turn_rate, look_rate);
  }
}

static void aim_at(double x, double y, double z, int* yaw, int* pitch){
  int dx = x*65536 - w.me.pos[0], dy = y*65536 - w.me.pos[1], dz = z*65536 - w.me.pos[2] - EYE_HIGH;
  int flat = fx_isqrt((dx >> 8)*(dx >> 8) + (dy >> 8)*(dy >> 8)) << 8;
  *yaw = fx_atan2(dy, dx);
  *pitch = wrap(fx_atan2(dz, flat));
}

/* The walking keys that lead closest to a direction, given the view. */
static int keys_towards(int dx, int dy){
  int rel = wrap(fx_atan2(dy, dx) - w.me.yaw);
  int q = ((rel + 4096) & 65535) >> 13;         /* eighths of a turn, to the left */
  static const int keys[8] = {IN_FORWARD, IN_FORWARD|IN_LEFT, IN_LEFT, IN_BACK|IN_LEFT, IN_BACK, IN_BACK|IN_RIGHT, IN_RIGHT, IN_FORWARD|IN_RIGHT};
  return keys[q];
}

/* Walk to a point. mode 0 turns that way, 1 does not, 2 jumps at tick `when`
 * and ends on landing. */
static void walk(double x, double y, int mode, int when){
  int tx = x*65536, ty = y*65536, left = 0;
  turn_hold = 0;
  for (int i = 0; i < 1500; i++){
    int dx = tx - w.me.pos[0], dy = ty - w.me.pos[1];
    int far = fx_max(fx_abs(dx), fx_abs(dy));
    int b = 0, turning = 0;
    int warps = w.warps;
    if (w.me.dead || w.done) return;
    if (mode == 2 && left && w.me.grounded) return;
    if (far < 5500 && mode != 2) return;
    if (mode == 0 && far > 60000){
      steer_view(fx_atan2(dy, dx), w.me.pitch / 2 > 200 || w.me.pitch < -400 ? w.me.pitch * 7 / 8 : w.me.pitch);
      turning = 1;
      if (fx_abs(wrap(fx_atan2(dy, dx) - w.me.yaw)) < 5000) b = keys_towards(dx, dy);
    } else if (far > 5500){
      b = keys_towards(dx, dy);
      /* Brake before the point: speed dies away by 7/32 a tick. */
      int along = fx_max(fx_abs(w.me.vel[0]), fx_abs(w.me.vel[1]));
      if (far < along * 4 && mode != 2) b = 0;
    }
    if (mode == 2 && i == when) b |= IN_JUMP;
    tick(b, turning ? turn_rate : 0, turning ? look_rate : 0);
    if (mode == 2 && !w.me.grounded) left = 1;
    if (w.warps != warps) return;               /* through a cleft: the plan ends here */
  }
  printf("line %d: could not walk to %.2f %.2f, stuck at %.2f %.2f %.2f\n", line_no, x, y, metres(w.me.pos[0]), metres(w.me.pos[1]), metres(w.me.pos[2]));
  failures++;
}

static int condition(char* s){
  char word[32] = "";
  float a = 0, b = 0, c = 0, d = 0, e = 0;
  sscanf(s, "%31s %f %f %f %f %f", word, &a, &b, &c, &d, &e);
  if (!strcmp(word, "done")) return w.done > 0;
  if (!strcmp(word, "dead")) return w.me.dead > 0;
  if (!strcmp(word, "alive")) return w.me.dead == 0;
  if (!strcmp(word, "linked")) return cleft_linked();
  if (!strcmp(word, "open")) return cleft[(int)a].open;
  if (!strcmp(word, "holding")) return w.me.holding >= 0;
  if (!strcmp(word, "empty")) return w.me.holding < 0;
  if (!strcmp(word, "event")) return seen_event[(int)a];
  if (!strcmp(word, "sig")) return w.signal[(int)a] != 0;
  if (!strcmp(word, "!sig")) return w.signal[(int)a] == 0;
  if (!strcmp(word, "ground")) return w.me.grounded;
  if (!strcmp(word, "near") || !strcmp(word, "box") || !strcmp(word, "lift")){
    int* p = w.me.pos;
    if (word[0] != 'n'){
      int n = a, k, type = word[0] == 'b' ? ENT_BOX : ENT_LIFT;
      for (k = 0; k < w.nthings; k++) if (w.thing[k].type == type && n-- == 0) break;
      if (k == w.nthings) return 0;
      p = w.thing[k].pos; a = b; b = c; c = d; d = e;
    }
    double dx = metres(p[0]) - a, dy = metres(p[1]) - b, dz = metres(p[2]) - c;
    return dx*dx + dy*dy + dz*dz < d*d;
  }
  printf("line %d: unknown condition \"%s\"\n", line_no, word);
  failures++;
  return 1;
}

static void show_state(void){
  printf("  t=%d at %.2f %.2f %.2f yaw %.0f pitch %.0f roll %.0f vel %.2f %.2f %.2f %s holding %d cleft", w.time, metres(w.me.pos[0]), metres(w.me.pos[1]), metres(w.me.pos[2]),
    w.me.yaw*360/65536.0, w.me.pitch*360/65536.0, w.me.roll*360/65536.0, metres(w.me.vel[0])*60, metres(w.me.vel[1])*60, metres(w.me.vel[2])*60, w.me.grounded ? "ground" : "air", w.me.holding);
  for (int k = 0; k < 2; k++) if (cleft[k].open) printf(" %d:(%.2f %.2f %.2f dir %d)", k, metres(cleft[k].pos[0]), metres(cleft[k].pos[1]), metres(cleft[k].pos[2]), cleft[k].dir); else printf(" %d:shut", k);
  for (int k = 0; k < w.nthings; k++) if (w.thing[k].type == ENT_BOX) printf(" box(%.2f %.2f %.2f)", metres(w.thing[k].pos[0]), metres(w.thing[k].pos[1]), metres(w.thing[k].pos[2]));
  printf(" on:");
  for (int k = 1; k < MAX_SIGNALS; k++) if (w.signal[k]) printf(" %d", k);
  printf("\n");
}

static void run(char* s){
  char word[32] = "", rest[64] = "";
  float a = 0, b = 0, c = 0;
  if (sscanf(s, "%31s %f %f %f", word, &a, &b, &c) < 1 || word[0] == '#') return;
  if (!strcmp(word, "wait")) for (int i = 0; i < (int)a; i++) tick(0, 0, 0);
  else if (!strcmp(word, "turn")) view_to((int)(a*65536/360) & 65535, b*65536/360);
  else if (!strcmp(word, "aim")){
    int yaw, pitch;
    aim_at(a, b, c, &yaw, &pitch);
    view_to(yaw, pitch);
    aim_at(a, b, c, &yaw, &pitch);
    view_to(yaw, pitch);
  }
  else if (!strcmp(word, "go")) walk(a, b, 0, 0);
  else if (!strcmp(word, "slide")) walk(a, b, 1, 0);
  else if (!strcmp(word, "leap")) walk(a, b, 2, 0);
  else if (!strcmp(word, "hop")) walk(a, b, 2, c);
  else if (!strcmp(word, "steer")){
    for (int i = 0; i < 600 && !w.me.grounded && !w.me.dead; i++){
      int dx = a*65536 - w.me.pos[0], dy = b*65536 - w.me.pos[1];
      tick(fx_max(fx_abs(dx), fx_abs(dy)) > 4000 ? keys_towards(dx, dy) : 0, 0, 0);
    }
  }
  else if (!strcmp(word, "fire")){ tick(a ? IN_FIRE1 : IN_FIRE0, 0, 0); tick(0, 0, 0); }
  else if (!strcmp(word, "use")){ tick(IN_USE, 0, 0); tick(0, 0, 0); }
  else if (!strcmp(word, "jump")){ tick(IN_JUMP, 0, 0); }
  else if (!strcmp(word, "shot")){ sscanf(s, "%*s %60s", rest); draw(rest); }
  else if (!strcmp(word, "cam")){
    float v[5] = {0, 0, 0, 0, 0};
    sscanf(s, "%*s %60s %f %f %f %f %f", rest, v, v + 1, v + 2, v + 3, v + 4);
    int at[3] = {v[0]*65536, v[1]*65536, v[2]*65536};
    draw_from(rest, at, (int)(v[3]*65536/360) & 65535, v[4]*65536/360, 0, 0);
  }
  else if (!strcmp(word, "film")){ sscanf(s, "%*s %60s %f %f", film_name, &a, &b); film_left = a; film_every = b; film_count = 0; }
  else if (!strcmp(word, "print")) show_state();
  else if (!strcmp(word, "until")){
    char* cond = strchr(s, 'u') + 5;
    int max = 900, i = 0;
    while (!condition(cond) && i++ < max && !(w.me.dead > 1)) tick(0, 0, 0);
    if (!condition(cond)){ printf("line %d: never came true: %s", line_no, cond); show_state(); failures++; }
  }
  else if (!strcmp(word, "expect")){
    char* cond = strchr(s, 'x') + 5;
    if (!condition(cond)){ printf("line %d: not true: %s", line_no, cond); show_state(); failures++; }
  }
  else { printf("line %d: unknown command \"%s\"\n", line_no, word); failures++; }
}

int main(int argc, char** argv){
  const char* rec = 0;
  if (argc < 3){ printf("usage: play LEVEL SCRIPT [-o dir] [-r out.dem] [-v]\n"); return 2; }
  for (int i = 3; i < argc; i++){
    if (!strcmp(argv[i], "-o")) out_dir = argv[++i];
    else if (!strcmp(argv[i], "-r")) rec = argv[++i];
    else if (!strcmp(argv[i], "-v")) verbose = 1;
  }
  int tiles = level_init() ? -1 : surf_init();
  int pics = models_init();
  int tools = tool_init();
  if (tiles < 0 || pics < 0 || tools < 0 || level_load(argv[1])) return 1;
  if (out_dir){
    for (int i = 0; i < tiles; i++) surf_prepare(i);
    for (int i = 0; i < pics; i++) models_prepare(i);
    for (int i = 0; i < tools; i++) tool_prepare(i);
    int before;
    int jobs = surf_begin(&before);
    if (jobs < 0) return 1;
    for (int i = 0; i < jobs; i++) surf_job(i);
    frame = calloc(1, sizeof(struct Frame));
    picture = calloc(SCR_W * 240, 2);
  }
  world_reset();
  things_reset();
  tool_reset();
  void* f = fopen(argv[2], "rb");
  if (!f){ printf("cannot read %s\n", argv[2]); return 1; }
  static char text[65536];
  int n = fread(text, 1, 65535, f);
  text[n] = 0;
  fclose(f);
  char line[256];
  for (char* p = text; *p; ){
    int k = 0;
    while (*p && *p != '\n'){ if (k < 254) line[k++] = *p; p++; }
    if (*p) p++;
    line[k++] = '\n';
    line[k] = 0;
    line_no++;
    run(line);
  }
  printf("%s: %d ticks (%d s), %d clefts, %s, %d failure%s\n", argv[1], w.time, w.time/60, w.opened, w.done ? "solved" : (w.me.dead ? "dead" : "not solved"), failures, failures == 1 ? "" : "s");
  if (rec){
    f = fopen(rec, "wb");
    fwrite(&nrecord, 4, 1, f);
    fwrite(record, 8, nrecord, f);
    fclose(f);
  }
  return failures ? 1 : 0;
}
