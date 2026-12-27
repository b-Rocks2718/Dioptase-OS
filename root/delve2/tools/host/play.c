/* The game without the machine: plays a script, or by turns with somebody who writes a line at
 * a time.
 *
 *   play [-root DELVE2] [-save DIR] [-pics DIR] [-new | -region NAME | -load] [-film N] [-hear] SCRIPT
 *
 * SCRIPT - is standard input; saved games go to the directory after -save. With -new the game
 * begins as a new one; with -region there, with the staff and all signs known, at its start.
 * A line is a command, # begins a comment:
 *
 *   -record FILE records a new game, region start or loaded game, without test edits.
 *   -replay FILE... checks files consecutively without drawing.
 *
 *   hold KEYS SECONDS     hold keys: w a s d (walk) j (jump) r (dash) c (crouch) l (left button:
 *                         spark, send) q (to oneself) e (set down), several at once; - for none
 *   tap KEYS              press and let go
 *   write STROKES         write a sign: a word of the letters U D L R
 *   say STROKES [send|self|set]   write it and use it at once (send if nothing is said)
 *   turn YAW PITCH        by so many degrees to the left, and up, in one soft movement
 *   face YAW PITCH        look that way: 0 east, 90 north; up is positive
 *   at X Y Z              look at a point
 *   look NAME             look at a thing of this name, or at the nearest creature of this kind
 *   watch KIND            look at the nearest creature of this kind, whatever else has the name
 *   duel KIND CARE GENTLE bigdog, precentor, bigfish or sun. Care 0..3 (2 careful),
 *                         gentle 1 for a kind ending, 0 for force. Mother uses care 0..2.
 *   go X Y [SECONDS]      walk towards a point until close to it (at most 20 seconds)
 *   walk X Y Z [N]        the same by the net of ways, to within N m
 *   walkto NAME [N]       the same to a thing
 *   shot NAME             a picture, PICS/NAME.png
 *   book NAME ENTRY BEAT [UP]  the slate, without advancing play. Entries 0..7
 *                         are signs, 8..19 pictures. Use set found MASK
 *                         to stage pictures or expect found BIT to check one.
 *   film N                from now on a picture every N beats, PICS/fNNNN.png; 0 for no more
 *   tell                  where one is, what is near
 *   until COND [SECONDS]  wait until it is so (at most 20 seconds)
 *   expect COND           test now; the program ends with 1 if any failed
 *                         COND: ground, near X Y Z R, over Z, alive, dead, state NAME N, known STROKES,
 *                         loaded N, region NAME, mood KIND N, beasts KIND N (so many alive),
 *                         kind KIND, crystals N, flames N (quarters at least), signal NAME, heard N,
 *                         credits, scenes MASK (bitmask of st.scenes)
 *   place X Y Z YAW       (for tests) be there
 *   placeat NAME          (for tests) be where that thing is
 *   scene N X Y Z YAW     (for tests) start silent scene N at X Y Z facing YAW degrees
 *   set NAME VALUE        (for tests) known, flags, crystals, flames, breath, seed, god
 *   thing NAME N          (for tests) a thing is in that state
 *   beast KIND X Y Z      (for tests) a creature there
 *   loose KIND X Y Z      (for tests) a loose body there
 *   over 0|1              (for tests) walk on the floor, on the ceiling
 *   enter NAME [ENTRY]    (for tests) another region
 *   signal NAME ON        (for tests) tell
 *   night EVENT           bedside test setup, remember, die, fall, kill, calm
 *   save, load
 *   tour NAME             play tools/tours/NAME.txt here, to its end or its quit
 *   ready                 print "ready": for programs that talk with this one */
#include "host.h"
#include "../../realm.h"
#include "../../book.h"
#include "../../chart.h"
#include "../../body.h"
#include "../../figure.h"
#include "../../plat.h"
#include "../../replay.h"

static char* recording;
static int just_saved;

char* fgets(char* s, int n, void* f);
void* fdopen(int fd, const char* mode);
double strtod(const char* s, char** end);
extern int stand_in_tell;
extern int stand_in_music;
extern int stand_in_heard[SFX_COUNT];
extern int stand_in_calls;
extern int stand_in_foreign_strokes;
extern char* host_root;
extern char* host_saves;
void host_png(const char* path, unsigned short* pixels, int w, int h, int zoom);

static struct Frame frame;
static struct Camera last_cam;
static int last_cam_ok;
static unsigned short picture[VIEW_W * VIEW_H];
static unsigned short depth[VIEW_W * VIEW_H];
static unsigned short book_depth[VIEW_W * VIEW_H];
static char pics[400] = ".";
static int film;
static int film_count;
static int failures;
#include "night_check.h"
static int last_keys;
static int god;
static int felt_hurt;
static int felt_hurt_dir;
static int felt_quake;
static int felt_wall;
static int felt_flames = -1;
static int prev_zone = -1;
static int cur_zone = -1;
static int cur_region = -1;
static unsigned last_map_hash;
static int last_map_ok;
static int last_cue_hit;
static const char* region_names[REGIONS] = {"home", "shaft", "mine", "halls", "sea", "wood", "house", "small"};
static const char* beast_names[BEAST_KINDS] = {"none", "dog", "porridge", "bird", "moon", "fish", "soldier", "horse", "tree", "guest", "gown", "answerer", "bigdog",
  "precentor", "bigfish", "sun", "mother", "gooddog", "verger", "lamplighter"};
static const char* sign_names[SIGN_COUNT] = {"LIGHT", "DARK", "PUSH", "PULL", "OPEN", "CLOSE", "FIRE", "COLD", "WAKE", "SLEEP", "RISE", "FALL", "AFTER", "BEFORE", "HELLO", "GOODBYE"};

/* Render the current game frame into the host buffers, save the camera snapshot, and write a zoomed PNG. */
static void shoot(const char* path, int zoom){
  g_pic = picture;
  g_deep = depth;
  game_draw(&frame);
  last_cam = frame.scene.cam;
  last_cam_ok = 1;
  picture_draw(&frame, 0, VIEW_H);
  host_png(path, picture, VIEW_W, VIEW_H, zoom);
}

/* One beat with these keys down. */
static void beat(int keys, int turn, int look){
  struct Input in;
  in.held = keys;
  in.pressed = keys & ~last_keys;
  in.turn = turn;
  in.look = look;
  in.hand_x = 0;
  in.hand_y = 0;
  in.scroll = 0;
  last_keys = keys;
  if (god) pl.flames = flames_most();
  if (felt_flames < 0) felt_flames = pl.flames;
  int hurt_before = pl.hurt;
  if (recording) replay_note(&in);
  int asleep = g_harder;
  game_beat(&in);
  if (asleep && !g_harder) night_return();
  if (pl.hurt > hurt_before || pl.flames < felt_flames){
    felt_hurt += fx_max(felt_flames - pl.flames, 1);
    felt_hurt_dir = fx_turn(pl.yaw, pl.hurt_yaw) * 360 / 65536;
  }
  felt_flames = pl.flames;
  if (g_quake > felt_quake) felt_quake = g_quake;
  if ((keys & (IN_FORWARD | IN_BACK | IN_LEFT | IN_RIGHT)) && pl.m.wall && fx_near_hypot(pl.m.x - pl.px, pl.m.y - pl.py) < 1200) felt_wall += 1;
  if (st.region != cur_region){
    cur_region = st.region;
    cur_zone = pl.zone;
    prev_zone = -1;
  } else if (pl.zone >= 0 && pl.zone != cur_zone){
    prev_zone = cur_zone;
    cur_zone = pl.zone;
  }
  if (film && g_beats % film == 0){
    char path[600];
    sprintf(path, "%s/f%04d.png", pics, film_count++);
    shoot(path, 1);
  }
}

/* Translate a compact script key string (w/s/a/d/j/r/c/l/q/e) into an IN_* bitmask. */
static int keys_of(const char* s){
  int k = 0;
  for (; *s; ++s){
    if (*s == 'w') k |= IN_FORWARD;
    if (*s == 's') k |= IN_BACK;
    if (*s == 'a') k |= IN_LEFT;
    if (*s == 'd') k |= IN_RIGHT;
    if (*s == 'j') k |= IN_JUMP;
    if (*s == 'r') k |= IN_DASH;
    if (*s == 'c') k |= IN_CROUCH;
    if (*s == 'l') k |= IN_SEND;
    if (*s == 'q') k |= IN_SELF;
    if (*s == 'e') k |= IN_SET;
  }
  return k;
}

/* Turn to a heading within some beats, holding keys. */
static void turn_to(int yaw, int pitch, int keys){
  for (int i = 0; i < 60; ++i){
    int dy = fx_turn(pl.yaw, yaw);
    int dp = pitch - pl.pitch;
    if (fx_abs(dy) < 12 && fx_abs(dp) < 12) break;
    beat(keys, -(fx_abs(dy) < 600 ? dy : dy / 4) * player_up(), (fx_abs(dp) < 600 ? dp : dp / 4) * player_up());
  }
}

/* Smoothly turn the player's yaw and pitch toward world point (x, y, z) while holding keys. */
static void look_at(int x, int y, int z, int keys){
  int dx = x - pl.m.x;
  int dy = y - pl.m.y;
  int dz = z - player_z(pl.eye);
  turn_to(fx_atan2(dy, dx), fx_clamp(fx_turn(0, fx_atan2(dz, fx_hypot(dx, dy))), -14500, 14500), keys);
}

/* Write strokes with the arrow keys at a chosen pace (beats per stroke, default 7). */
static void write_sign_pace(const char* s, int pace){
  int hold_b = fx_max(pace / 2, 2);
  int gap_b = fx_max(pace - hold_b, 1);
  while (g_staff.writing) beat(0, 0, 0);
  beat(0, 0, 0);
  for (int i = 0; i < 4; ++i) beat(IN_WRITE, 0, 0);
  for (; *s; ++s){
    int k = *s == 'U' ? IN_UP : *s == 'D' ? IN_DOWN : *s == 'L' ? IN_WEST : IN_EAST;
    for (int i = 0; i < hold_b; ++i) beat(IN_WRITE | k, 0, 0);
    for (int i = 0; i < gap_b; ++i) beat(IN_WRITE, 0, 0);
  }
  beat(0, 0, 0);
  beat(0, 0, 0);
}

/* Write a sequence of U/D/L/R strokes via input at the default 7-beat pace. */
static void write_sign(const char* s){ write_sign_pace(s, 7); }

/* Hold keys while turning smoothly by turn_deg (+left) and pitch_deg (+up) across secs. */
static void hold_turn(int keys, double secs, double turn_deg, double pitch_deg){
  int steps = (int)(secs * 60 + 0.5);
  if (steps < 1) steps = 1;
  int want_y = (int)(turn_deg * 65536 / 360);
  int want_p = (int)(pitch_deg * 65536 / 360);
  int done_y = 0;
  int done_p = 0;
  for (int i = 1; i <= steps; ++i){
    int ny = want_y * i / steps;
    int np = want_p * i / steps;
    int dy = ny - done_y;
    int dp = np - done_p;
    done_y = ny;
    done_p = np;
    beat(keys, -dy * player_up(), dp * player_up());
  }
}

/* Report only what a player at the machine sees on the HUD and feels in their body. */
static void feel(void){
  int loaded = (g_staff.loaded[0] != SIGN_NONE) + (g_staff.loaded[1] != SIGN_NONE);
  const char* post = pl.dead ? "dead" : pl.climb ? "pulling_up" : pl.cling ? "climbing" : pl.m.ground ? "standing" : pl.wet >= 2 ? "swimming" : "air";
  printf("feel flames=%d/%d breath=%d/%d staff=%d writing=%d pitch=%d post=%s crouch=%d wet=%d dead=%d fading=%d asleep=%d hurt=%d hurt_dir=%d quake=%d wall=%d beats=%d\n",
    pl.flames, flames_most(), pl.breath, breath_most(), loaded, g_staff.writing != 0,
    pl.pitch * 360 / 65536, post, pl.crouch != 0, pl.wet, pl.dead != 0, game_fading() != 0,
    pl.asleep > 0, felt_hurt, felt_hurt_dir, felt_quake, felt_wall, g_beats);
  felt_hurt = 0;
  felt_quake = 0;
  felt_wall = 0;
}

/* Hold keys for two beats and release for one beat to register a clean press. */
static void tap(int keys){
  beat(keys, 0, 0);
  beat(keys, 0, 0);
  beat(0, 0, 0);
}

/* Convert a U/D/L/R stroke string into its SIGN_* index, or SIGN_NONE if unrecognized. */
static int sign_from(const char* s){
  char strokes[8];
  int n = 0;
  for (; *s && n < 8; ++s) strokes[n++] = (char)(*s == 'U' ? STROKE_U : *s == 'D' ? STROKE_D : *s == 'L' ? STROKE_L : STROKE_R);
  return sign_of(strokes, n);
}

/* Look up a BEAST_* kind index by its script name, or return -1. */
static int kind_of(const char* s){
  for (int i = 0; i < BEAST_KINDS; ++i) if (!strcmp(beast_names[i], s)) return i;
  return -1;
}

/* Say in words what somebody at the keys would know. */
static void tell(void){
  static const char* winds[8] = {"east", "north-east", "north", "north-west", "west", "south-west", "south", "south-east"};
  printf("in %s at %.2f %.2f %.2f (zone %d), looking %s (%d), %d up; flames %d/%d quarters, breath %d/%d; %s%s%s%s\n", region_names[st.region],
    pl.m.x / 65536.0, pl.m.y / 65536.0, pl.m.z / 65536.0, pl.zone, winds[((pl.yaw + 4096) & 65535) >> 13], pl.yaw * 360 / 65536, pl.pitch * 360 / 65536,
    pl.flames, flames_most(), pl.breath, breath_most(), pl.dead ? "DEAD" : pl.climb ? "pulling up" : pl.cling ? "climbing" : pl.m.ground ? "standing" : pl.wet >= 2 ? "swimming" : "in the air",
    pl.crouch ? ", crouched" : "", pl.wet ? ", in water" : "", game_fading() ? ", the picture is dark" : "");
  printf("knows:");
  for (int i = 0; i < 8; ++i) if (st.known >> i & 1) printf(" %s/%s", sign_names[i * 2], sign_names[i * 2 + 1]);
  printf("; on the staff:");
  for (int i = 0; i < 2; ++i) if (g_staff.loaded[i] != SIGN_NONE) printf(" %s", sign_names[g_staff.loaded[i]]);
  printf("; crystals %d\n", st.crystals);
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    if (!b->kind || beast_far(b) > M(40)) continue;
    printf("  %s at %.1f %.1f %.1f, %.1f m away, mood %d (%d), hp %d%s%s%s%s\n", beast_names[b->kind], b->m.x / 65536.0, b->m.y / 65536.0, b->m.z / 65536.0, beast_far(b) / 65536.0,
      b->mood, b->timer, b->hp, b->asleep ? ", asleep" : "", b->frozen ? ", frozen" : "", b->bound ? ", bound" : "", b->sees ? ", sees you" : "");
  }
}

/* Is a condition true? */
static int holds(char* s){
  double v[4] = {0, 0, 0, 0};
  char word[32];
  char name[64];
  int n = 0;
  while (*s == ' ') ++s;
  while (*s && *s != ' ' && *s != '\n' && n < 31) word[n++] = *s++;
  word[n] = 0;
  while (*s == ' ') ++s;
  n = 0;
  for (char* q = s; *q && *q != ' ' && *q != '\n' && n < 63; ++q) name[n++] = *q;
  name[n] = 0;
  char* after = s + n;
  char* w = s;
  for (int i = 0; i < 4; ++i) v[i] = strtod(w, &w);
  double second = strtod(after, 0);
  if (!strcmp(word, "ground")) return pl.m.ground;
  if (!strcmp(word, "alive")) return !pl.dead && !game_fading();
  if (!strcmp(word, "nightmare")) return g_harder && !chart_any();
  if (!strcmp(word, "medals")) return st.spare[NIGHT_WINS] == (int)v[0];
  if (!strcmp(word, "restored")) return restored((int)v[0]);
  if (!strcmp(word, "dead")) return pl.dead != 0;
  if (!strcmp(word, "over")) return pl.m.z >= (int)(v[0] * 65536);
  if (!strcmp(word, "near")) return fx_near_hypot(fx_near_hypot(pl.m.x - (int)(v[0] * 65536), pl.m.y - (int)(v[1] * 65536)), pl.m.z - (int)(v[2] * 65536)) < (int)(v[3] * 65536);
  if (!strcmp(word, "known")) return sign_from(name) >= 0 && sign_known(sign_from(name));
  if (!strcmp(word, "found")) return v[0] >= 0 && v[0] < 22 && (st.found >> (int)v[0] & 1);
  if (!strcmp(word, "loaded")) return (g_staff.loaded[0] != SIGN_NONE) + (g_staff.loaded[1] != SIGN_NONE) == (int)v[0];
  if (!strcmp(word, "region")) return !strcmp(region_names[st.region], name);
  if (!strcmp(word, "crystals")) return st.crystals >= (int)v[0];
  if (!strcmp(word, "flames")) return pl.flames >= (int)v[0];
  if (!strcmp(word, "heard")) return stand_in_heard[(int)v[0]] > 0;
  if (!strcmp(word, "credits")) return stand_in_music == MUSIC_CREDITS;
  if (!strcmp(word, "scenes")) return (st.scenes & (int)v[0]) == (int)v[0];
  if (!strcmp(word, "kind")) return st.kind >> kind_of(name) & 1;
  if (!strcmp(word, "state")){
    for (int i = 0; i < g_region.head->nthing; ++i) if (named(g_region.things[i].name, name) && items[i].state == (int)second) return 1;
    return 0;
  }
  if (!strcmp(word, "mood")){
    for (int i = 0; i < BEASTS_MAX; ++i) if (beasts[i].kind == kind_of(name) && beasts[i].mood == (int)second) return 1;
    return 0;
  }
  if (!strcmp(word, "beasts")){
    int count = 0;
    for (int i = 0; i < BEASTS_MAX; ++i) count += beasts[i].kind && beasts[i].kind == kind_of(name) && beasts[i].mood < MOOD_CALM;
    return count == (int)second;
  }
  printf("unknown condition %s\n", word);
  return 0;
}

/* Walk to a point: turn towards it and go; a jump when something is in the way. */
static void go(double x, double y, double most){
  int tx = (int)(x * 65536);
  int ty = (int)(y * 65536);
  int stuck = 0;
  int before = 0x7FFFFFFF;
  for (int i = 0; i < (int)(most * 60); ++i){
    int dx = tx - pl.m.x;
    int dy = ty - pl.m.y;
    int far = fx_near_hypot(dx, dy);
    if (far < 20000 || pl.dead || game_fading()) break;
    int turn = fx_turn(pl.yaw, fx_atan2(dy, dx));
    if (i % 20 == 0){
      stuck = before - far < 6000 ? stuck + 1 : 0;
      before = far;
    }
    int keys = fx_abs(turn) < 8000 ? IN_FORWARD : 0;
    if (stuck && i % 40 < 20) keys |= IN_JUMP;
    beat(keys, -turn / 3 * player_up(), -pl.pitch / 8 * player_up());
    if (stuck > 8) break;
  }
  beat(0, 0, 0);
}

/* By the net of ways. */
static int walk(int x, int y, int z, int near){
  for (int round = 0; round < 6; ++round){
    int steps = way_find(way_node(pl.m.x, pl.m.y, pl.m.z), way_node(x, y, z));
    if (steps < 0){
      printf("no way there\n");
      return -1;
    }
    for (int k = 1; k <= steps; ++k){
      int p[3];
      if (fx_near_hypot(fx_near_hypot(pl.m.x - x, pl.m.y - y), pl.m.z - z) < near) return 0;
      if (!way_step(k, &p[0], &p[1], &p[2])) break;
      if (k < steps && k % 2) continue;
      go(p[0] / 65536.0, p[1] / 65536.0, 3);
      if (pl.dead) return -1;
      /* Out of this region: that was the goal, or nothing is. */
      if (game_fading()) return 0;
    }
    if (fx_near_hypot(pl.m.x - x, pl.m.y - y) < near + 40000 && fx_abs(pl.m.z - z) < M(2)) return 0;
  }
  go(x / 65536.0, y / 65536.0, 3);
  return fx_near_hypot(pl.m.x - x, pl.m.y - y) < near + 60000 ? 0 : -1;
}

#include "duels.h"
#include "evening_bot.h"

/* ---- Human-like pixel hands, openings, map snapshot, and fight cues ---- */

/* Compute camera origin (16.16 m) and unit ray direction (16.16) for a pixel (px, py)
 * in the 2x-zoomed last.png (640 x 472, mapped from VIEW_W x VIEW_H = 320 x 236). */
static void pixel_ray(double px, double py, int* orig, int* dir){
  struct Camera c;
  if (last_cam_ok){
    c = last_cam;
  } else {
    c.x = pl.m.x;
    c.y = pl.m.y;
    c.z = player_z(pl.eye);
    c.yaw = pl.yaw;
    c.pitch = pl.pitch;
    c.roll = pl.roll;
    c.focal = FOCAL;
    c.zone = pl.zone;
  }
  int sy = fx_sin(c.yaw);
  int cy = fx_cos(c.yaw);
  int sp = fx_sin(c.pitch);
  int cp = fx_cos(c.pitch);
  double fw[3] = {((cy * cp) >> 14) / 16384.0, ((sy * cp) >> 14) / 16384.0, sp / 16384.0};
  double right[3] = {sy / 16384.0, -cy / 16384.0, 0.0};
  double up0[3] = {-((cy * sp) >> 14) / 16384.0, -((sy * sp) >> 14) / 16384.0, cp / 16384.0};
  double sr = fx_sin(c.roll) / 16384.0;
  double cr = fx_cos(c.roll) / 16384.0;
  double rt[3];
  double up[3];
  for (int i = 0; i < 3; ++i){
    rt[i] = right[i] * cr - up0[i] * sr;
    up[i] = up0[i] * cr + right[i] * sr;
  }
  if (px < 0.0) px = 0.0;
  if (px > (double)(VIEW_W * 2 - 1)) px = (double)(VIEW_W * 2 - 1);
  if (py < 0.0) py = 0.0;
  if (py > (double)(VIEW_H * 2 - 1)) py = (double)(VIEW_H * 2 - 1);
  double focal = (double)(c.focal > 0 ? c.focal : FOCAL);
  double u = (px - (double)VIEW_W + 0.5) / (2.0 * focal);
  double v = ((double)VIEW_H - 0.5 - py) / (2.0 * focal);
  double rx = fw[0] + rt[0] * u + up[0] * v;
  double ry = fw[1] + rt[1] * u + up[1] * v;
  double rz = fw[2] + rt[2] * u + up[2] * v;
  double len = fx_hypot3((int)(rx * 16384.0), (int)(ry * 16384.0), (int)(rz * 16384.0)) / 16384.0;
  if (len < 1e-6) len = 1.0;
  orig[0] = c.x;
  orig[1] = c.y;
  orig[2] = c.z;
  dir[0] = (int)(rx / len * 65536.0);
  dir[1] = (int)(ry / len * 65536.0);
  dir[2] = (int)(rz / len * 65536.0);
}

/* Sample rendered depth (16.16 m) near last.png pixel (px, py), or 0 for sky/unset. */
static int pixel_depth(double px, double py){
  if (!last_cam_ok) return 0;
  int vx = fx_clamp((int)(px * 0.5), 0, VIEW_W - 1);
  int vy = fx_clamp((int)(py * 0.5), 0, VIEW_H - 1);
  int best = depth[vy * VIEW_W + vx];
  if (best == 0){
    for (int dy = -1; dy <= 1; ++dy)
      for (int dx = -1; dx <= 1; ++dx){
        int x = fx_clamp(vx + dx, 0, VIEW_W - 1);
        int y = fx_clamp(vy + dy, 0, VIEW_H - 1);
        if (depth[y * VIEW_W + x] > best) best = depth[y * VIEW_W + x];
      }
  }
  if (best <= 0) return 0;
  double dist_m = (double)DEEP_AT_1M / (double)best;
  if (dist_m > 64.0) dist_m = 64.0;
  return (int)(dist_m * 65536.0);
}

/* ---- What is there without being seen ---- */

#define UNSEEN_MOST 400
#define UNSEEN_REACH M(9)
#define UNSEEN_MORE CM(90)           /* how much further than the body one has to see */
/* A body that somebody would run into without having seen it: where, and what it belongs to. */
struct Unseen {
  int x;
  int y;
  int z;
  int hit;
  int what;
  int rays;                          /* how many have met it */
  int more;                          /* how much further one sees there, at most, 16.16 m */
  int from[3];                       /* where one of them began */
  int yaw;
};
static struct Unseen unseen[UNSEEN_MOST];

/* How far one sees through a pixel of the picture that was just drawn, along the ray, at the
 * least of it and its neighbours: an edge that is off by a pixel is no hole. 16.16 m. */
static int seen_far(int px, int py, int* dir, struct Camera* c){
  int best = 0;
  for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx){
    int x = fx_clamp(px + dx, 0, VIEW_W - 1);
    int y = fx_clamp(py + dy, 0, VIEW_H - 1);
    if (depth[y * VIEW_W + x] > best) best = depth[y * VIEW_W + x];
  }
  if (best < DEEP_AT_1M / 60) return M(60);
  int ahead = BYDIR(BYDIR(dir[0], fx_cos(c->yaw)) + BYDIR(dir[1], fx_sin(c->yaw)), fx_cos(c->pitch)) + BYDIR(dir[2], fx_sin(c->pitch));
  return (int)((double)DEEP_AT_1M / best / (fx_max(ahead, 6000) / 65536.0) * 65536.0);
}

/* From every step-th stand of the region, look in four directions and compare what is solid
 * with what can be seen. Bars, glass and rails that are meant to be unseen do not count.
 * Returns how many bodies one could run into without seeing them; or, with ghosts, how many
 * things one sees and could walk through, which may be meant: water, leaves, cloth. */
static int look_for_unseen(int step, int ghosts){
  int many = 0;
  struct Player was = pl;
  for (int n = 0; n < g_region.head->nnav; n += step){
    struct Nav* v = &g_region.nav[n];
    pl.m.x = pl.px = FROM_UNITS(v->x);
    pl.m.y = pl.py = FROM_UNITS(v->y);
    pl.m.z = pl.pz = FROM_UNITS(v->z);
    pl.crouch = !clip_free(pl.m.x, pl.m.y, pl.m.z + 2000, 60, PLAYER_HEIGHT - 16, CLIP_WORLD);
    pl.eye = pl.crouch ? CM(90) : EYE_HEIGHT;
    if (!clip_free(pl.m.x, pl.m.y, pl.m.z + 2000, 60, PLAYER_LOW - 16, CLIP_WORLD)) continue;
    int zone = region_zone(pl.m.x, pl.m.y, player_z(pl.eye), -1, 0);
    if (zone < 0) continue;
    pl.zone = zone;
    pl.over = pl.roll = pl.pitch = pl.lag = pl.hurt = 0;
    for (int q = 0; q < 4; ++q){
      pl.yaw = q * ANGLE_QUARTER + n * 977 % 16384 & ANGLE_MASK;
      g_pic = picture;
      g_deep = depth;
      game_draw(&frame);
      last_cam = frame.scene.cam;
      last_cam_ok = 1;
      /* As picture_draw does, but without the hand, before which all nearness is forgotten. */
      draw_begin(&frame.scene, 0, VIEW_H);
      draw_world();
      draw_clear();
      for (int py = 30; py < VIEW_H; py += 26) for (int px = 12; px < VIEW_W; px += 24){
        int orig[3];
        int dir[3];
        int to[3];
        struct Sweep s;
        pixel_ray(px * 2 + 0.5, py * 2 + 0.5, orig, dir);
        for (int k = 0; k < 3; ++k) to[k] = orig[k] + fx_mul(dir[k], UNSEEN_REACH);
        clip_ray(&s, orig, to, (ghosts ? CLIP_BODY : CLIP_SIGHT) | CLIP_WORLD);
        if (!s.hit && !ghosts) continue;
        int far = fx_hypot3(s.x - orig[0], s.y - orig[1], s.z - orig[2]);
        int seen = seen_far(px, py, dir, &last_cam);
        int more = ghosts ? far - seen : seen - far;
        if (fx_min(far, seen) < CM(40) || more < UNSEEN_MORE + far / 6) continue;
        if (ghosts){
          s.hit = HIT_WORLD;
          s.what = 0;
          s.x = orig[0] + fx_mul(dir[0], seen);
          s.y = orig[1] + fx_mul(dir[1], seen);
          s.z = orig[2] + fx_mul(dir[2], seen);
        }
        int k = 0;
        while (k < many && !(unseen[k].hit == s.hit && unseen[k].what == s.what && fx_near_hypot(fx_near_hypot(unseen[k].x - s.x, unseen[k].y - s.y), unseen[k].z - s.z) < M(2))) k += 1;
        if (k == UNSEEN_MOST) continue;
        if (k == many){
          many += 1;
          unseen[k].x = s.x;
          unseen[k].y = s.y;
          unseen[k].z = s.z;
          unseen[k].hit = s.hit;
          unseen[k].what = s.what;
          unseen[k].rays = 0;
          unseen[k].more = 0;
          for (int i = 0; i < 3; ++i) unseen[k].from[i] = orig[i];
          unseen[k].yaw = pl.yaw;
        }
        unseen[k].rays += 1;
        unseen[k].more = fx_max(unseen[k].more, more);
      }
    }
  }
  pl = was;
  int found = 0;
  for (int k = 0; k < many; ++k){
    struct Unseen* u = &unseen[k];
    /* A single ray is a crack between two faces. */
    if (u->rays < 3) continue;
    found += 1;
    printf("%s %s %s at %.1f %.1f %.1f, %d rays, up to %.1f m, from %.1f %.1f %.1f looking %d\n", ghosts ? "ghost" : "unseen", region_names[st.region],
           ghosts ? "-" : u->hit == HIT_PIECE ? region_name(g_region.pieces[u->what].name) : "rock", u->x / 65536.0, u->y / 65536.0, u->z / 65536.0, u->rays, u->more / 65536.0,
           u->from[0] / 65536.0, u->from[1] / 65536.0, u->from[2] / 65536.0, u->yaw * 360 / 65536);
  }
  return found;
}

/* Quick mouse-like turn to (yaw, pitch) within at most max_beats ticks. */
static void turn_fast(int yaw, int pitch, int max_beats){
  for (int i = 0; i < max_beats; ++i){
    int dy = fx_turn(pl.yaw, yaw);
    int dp = pitch - pl.pitch;
    if (fx_abs(dy) < 18 && fx_abs(dp) < 18) break;
    int sy = (i == max_beats - 1 || fx_abs(dy) < 900) ? dy : dy / 2;
    int sp = (i == max_beats - 1 || fx_abs(dp) < 900) ? dp : dp / 2;
    beat(0, -sy * player_up(), sp * player_up());
  }
}

/* Bring the world point shown at last.png pixel (px, py) directly to the center crosshair. */
static void pixel_aim(double px, double py){
  int orig[3];
  int dir[3];
  pixel_ray(px, py, orig, dir);
  int d = pixel_depth(px, py);
  int to[3];
  for (int k = 0; k < 3; ++k) to[k] = orig[k] + fx_mul(dir[k], M(48));
  struct Sweep s;
  clip_ray(&s, orig, to, CLIP_SIGHT);
  if (d > CM(30) && d < M(60)){
    int pt[3];
    for (int k = 0; k < 3; ++k) pt[k] = orig[k] + fx_mul(dir[k], d);
    int dx = pt[0] - pl.m.x;
    int dy = pt[1] - pl.m.y;
    int dz = pt[2] - player_z(pl.eye);
    turn_fast(fx_atan2(dy, dx), fx_clamp(fx_turn(0, fx_atan2(dz, fx_hypot(dx, dy))), -14500, 14500), 8);
  } else if (s.hit){
    int dx = s.x - pl.m.x;
    int dy = s.y - pl.m.y;
    int dz = s.z - player_z(pl.eye);
    turn_fast(fx_atan2(dy, dx), fx_clamp(fx_turn(0, fx_atan2(dz, fx_hypot(dx, dy))), -14500, 14500), 8);
  } else {
    turn_fast(fx_atan2(dir[1], dir[0]), fx_clamp(fx_turn(0, fx_atan2(dir[2], fx_hypot(dir[0], dir[1]))), -14500, 14500), 8);
  }
}

/* Return 1 if nav node n has been visited/charted in g_chart_here. */
static int nav_charted(int n){
  if (!g_chart_here || n < 0 || n >= CHART_BYTES * 8) return 0;
  return (g_chart_here[n >> 3] >> (n & 7)) & 1;
}

/* Return 1 if solid piece number belongs to a closed THING_DOOR. */
static int is_closed_door_piece(int piece){
  if (piece < 0 || !g_region.head) return 0;
  int n = fx_min(g_region.head->nthing, THINGS_MAX);
  for (int i = 0; i < n; ++i){
    if (g_region.things[i].kind != THING_DOOR) continue;
    if ((items[i].piece == piece || items[i].piece2 == piece) && items[i].state != 1) return 1;
  }
  return 0;
}

/* Walk naturally to the place shown by last.png pixel (px, py): steer around posts/corners,
 * hop low lips, at most 15s or 30m, stopping at once on danger, calls, signs, or closed doors. */
static void pixel_walk(double px, double py){
  int orig[3];
  int dir[3];
  pixel_ray(px, py, orig, dir);
  int depth_d = pixel_depth(px, py);
  int far_pt[3];
  for (int k = 0; k < 3; ++k) far_pt[k] = orig[k] + fx_mul(dir[k], M(32));
  struct Sweep s;
  clip_ray(&s, orig, far_pt, CLIP_BODY);

  int goal[3];
  int face_pt[3];
  int clicked_wall = 0;
  if (s.hit){
    goal[0] = s.x;
    goal[1] = s.y;
    goal[2] = s.z;
    face_pt[0] = s.x;
    face_pt[1] = s.y;
    face_pt[2] = s.z;
    if (s.n[2] < 10000){
      /* Clicked a wall, door, sign, or post: stand 0.8 m in front of it and face it on arrival. */
      clicked_wall = 1;
      int nx = s.n[0];
      int ny = s.n[1];
      int nh = fx_hypot(nx, ny);
      if (nh > 1000){
        goal[0] += fx_div(BYDIR(CM(80), nx), nh >> 2) >> 2;
        goal[1] += fx_div(BYDIR(CM(80), ny), nh >> 2) >> 2;
      } else {
        goal[0] -= fx_mul(dir[0], CM(80));
        goal[1] -= fx_mul(dir[1], CM(80));
      }
    }
  } else if (depth_d > CM(40) && depth_d < M(30)){
    int use_d = fx_max(depth_d - CM(90), CM(30));
    for (int k = 0; k < 3; ++k) goal[k] = orig[k] + fx_mul(dir[k], use_d);
    for (int k = 0; k < 3; ++k) face_pt[k] = orig[k] + fx_mul(dir[k], depth_d);
    clicked_wall = 1;
  } else {
    /* Clicking into a dark opening or distance: walk up to 10 m along the horizontal sight line. */
    int dh = fx_hypot(dir[0], dir[1]);
    if (dh < 1000){
      printf("walk_stop blocked\n");
      return;
    }
    goal[0] = pl.m.x + fx_div(fx_mul(dir[0], M(10)), dh);
    goal[1] = pl.m.y + fx_div(fx_mul(dir[1], M(10)), dh);
    goal[2] = pl.m.z;
  }

  /* Cap target distance at 30 m from the player. */
  int d0 = fx_near_hypot(goal[0] - pl.m.x, goal[1] - pl.m.y);
  if (d0 > M(30) && d0 > 1000){
    goal[0] = pl.m.x + fx_mul(goal[0] - pl.m.x, fx_div(M(30), d0));
    goal[1] = pl.m.y + fx_mul(goal[1] - pl.m.y, fx_div(M(30), d0));
    d0 = M(30);
  }
  if (!pl.over){
    int fl = clip_floor(goal[0], goal[1], goal[2] + M(2), 1024);
    if (fl != CLIP_NONE) goal[2] = fl;
  }

  /* Optional short human detour via way_find (only local/visible/charted detours, never spoiler routing). */
  int wpx[28];
  int wpy[28];
  int wpz[28];
  int nwp = 0;
  int from_n = way_node(pl.m.x, pl.m.y, pl.m.z);
  int to_n = way_node(goal[0], goal[1], goal[2]);
  if (from_n >= 0 && to_n >= 0 && from_n != to_n){
    int steps = way_find(from_n, to_n);
    if (steps > 0 && steps <= 24){
      int ok = 1;
      int path_len = 0;
      int lx = pl.m.x;
      int ly = pl.m.y;
      int eye[3] = {pl.m.x, pl.m.y, player_z(pl.eye)};
      for (int k = 1; k <= steps && nwp < 26; ++k){
        int tx, ty, tz;
        if (!way_step(k, &tx, &ty, &tz)) break;
        path_len += fx_near_hypot(tx - lx, ty - ly);
        lx = tx;
        ly = ty;
        /* Only allow waypoints that are charted, close to the straight line, or in sight. */
        int pt[3] = {tx, ty, tz + M(1)};
        int wn = way_node(tx, ty, tz);
        if (!nav_charted(wn) && !clip_sees(eye, pt)){
          int gx = goal[0] - pl.m.x;
          int gy = goal[1] - pl.m.y;
          int gl = fx_hypot(gx, gy);
          int perp = gl > 1000 ? fx_abs(fx_mul(tx - pl.m.x, gy) - fx_mul(ty - pl.m.y, gx)) / (gl >> 8) * 256 : M(10);
          if (perp > M(4)){ ok = 0; break; }
        }
        wpx[nwp] = tx;
        wpy[nwp] = ty;
        wpz[nwp] = tz;
        nwp += 1;
      }
      if (!ok || path_len > d0 + M(9) || path_len > M(32)) nwp = 0;
    }
  }
  wpx[nwp] = goal[0];
  wpy[nwp] = goal[1];
  wpz[nwp] = goal[2];
  nwp += 1;

  int hurt0 = felt_hurt;
  int calls0 = stand_in_calls;
  int signs0 = stand_in_foreign_strokes;
  int region0 = st.region;
  int b_start[BEASTS_MAX];
  for (int i = 0; i < BEASTS_MAX; ++i)
    b_start[i] = beasts[i].kind ? fx_near_hypot(beasts[i].m.x - pl.m.x, beasts[i].m.y - pl.m.y) : M(99);

  int wi = 0;
  int traveled = 0;
  int stall = 0;
  int door_push = 0;
  int side_dir = 0;
  int check_x = pl.m.x;
  int check_y = pl.m.y;
  int check_t = 0;
  const char* reason = "limit";
  int stop_dir = 0;
  int stop_far = 0;

  for (int t = 0; t < 900; ++t){
    if (pl.dead || felt_hurt > hurt0){ reason = "hurt"; break; }
    if (st.region != region0 || game_fading()){ reason = "changed"; break; }
    if (stand_in_calls > calls0){ reason = "call"; break; }
    if (stand_in_foreign_strokes > signs0){ reason = "sign"; break; }

    /* Stop at once if a visible awake hostile creature approaches, closes in, or telegraphs. */
    int danger = 0;
    for (int i = 0; i < BEASTS_MAX; ++i){
      struct Beast* b = &beasts[i];
      if (!b->kind || b->kind >= BEAST_GOODDOG || b->asleep || b->mood >= MOOD_CALM) continue;
      if (b->mood == MOOD_REST && !b->sees) continue;
      int bd = fx_near_hypot(b->m.x - pl.m.x, b->m.y - pl.m.y);
      int approached = (bd < M(7) && bd < b_start[i] - CM(35)) || (bd < CM(450) && b_start[i] > CM(450));
      int active = bd < M(12) && (b->mood == MOOD_WIND || b->mood == MOOD_BLOW || b->mood == MOOD_WRITE);
      if (approached || active){
        int eye[3] = {pl.m.x, pl.m.y, player_z(pl.eye)};
        int bp[3] = {b->m.x, b->m.y, b->m.z + M(1)};
        if (bd < CM(180) || clip_sees(eye, bp)){
          stop_dir = fx_turn(pl.yaw, fx_atan2(b->m.y - pl.m.y, b->m.x - pl.m.x)) * 360 / 65536;
          stop_far = (bd >> 8) * 100 / 256;
          danger = 1;
          break;
        }
      }
    }
    if (danger){ reason = "creature"; break; }

    /* Advance waypoint when close. */
    while (wi < nwp - 1 && fx_near_hypot(wpx[wi] - pl.m.x, wpy[wi] - pl.m.y) < CM(100)) wi += 1;
    int gdx = goal[0] - pl.m.x;
    int gdy = goal[1] - pl.m.y;
    if (wi == nwp - 1 && fx_near_hypot(gdx, gdy) < CM(85) && fx_abs(goal[2] - pl.m.z) < M(2)){
      reason = "arrived";
      break;
    }
    if (traveled >= M(30)){ reason = "limit"; break; }

    int dx = wpx[wi] - pl.m.x;
    int dy = wpy[wi] - pl.m.y;
    int dz = wpz[wi] - pl.m.z;
    int want_yaw = fx_atan2(dy, dx);
    int turn = fx_turn(pl.yaw, want_yaw);
    int want_pitch = fx_clamp(dz / 24, -4500, 4500);
    int dp = want_pitch - pl.pitch;

    int keys = fx_abs(turn) < 11000 ? IN_FORWARD : 0;
    /* Duck automatically when stepping into a low crawl opening where crouched fits and standing does not. */
    if (!pl.over && (keys & IN_FORWARD)){
      int step_x = pl.m.x + BYDIR(CM(55), fx_cos(want_yaw));
      int step_y = pl.m.y + BYDIR(CM(55), fx_sin(want_yaw));
      if (!clip_free(step_x, step_y, pl.m.z + CM(8), PLAYER_RADIUS - 4, PLAYER_HEIGHT - 16, CLIP_WORLD) &&
          clip_free(step_x, step_y, pl.m.z + CM(8), PLAYER_RADIUS - 4, PLAYER_LOW - 16, CLIP_WORLD))
        keys |= IN_CROUCH;
    }
    if (pl.m.wall){
      int wh = pl.m.wall_what & 3;
      int wn = pl.m.wall_what >> 2;
      if (wh == HIT_PIECE && is_closed_door_piece(wn)){
        if (++door_push >= 10){ reason = "door"; break; }
      } else {
        door_push = 0;
        /* Sidestep smoothly around doorposts and corners using wall normal cross desired dir. */
        int cross = fx_mul(pl.m.wall_n[0], dy) - fx_mul(pl.m.wall_n[1], dx);
        side_dir = cross >= 0 ? -1 : 1;
        keys |= side_dir < 0 ? IN_LEFT : IN_RIGHT;
      }
    } else {
      door_push = 0;
      side_dir = 0;
    }

    if (t - check_t >= 20){
      int prog = fx_near_hypot(pl.m.x - check_x, pl.m.y - check_y);
      if (prog < CM(18)) stall += 1;
      else stall = 0;
      check_x = pl.m.x;
      check_y = pl.m.y;
      check_t = t;
    }
    if (stall == 1 && (t % 20) < 8) keys |= IN_JUMP;
    if (stall >= 2 && (t % 24) < 12) keys |= (side_dir < 0 ? IN_LEFT : IN_RIGHT) | ((t % 24) < 6 ? IN_JUMP : 0);
    if (stall >= 4){ reason = "blocked"; break; }

    int px0 = pl.m.x;
    int py0 = pl.m.y;
    beat(keys, -fx_clamp(turn / 3, -2400, 2400) * player_up(), fx_clamp(dp / 8, -900, 900) * player_up());
    traveled += fx_near_hypot(pl.m.x - px0, pl.m.y - py0);
  }
  beat(0, 0, 0);

  /* If we walked up to a clicked door/sign/object, center it nicely before the picture is taken. */
  if (!strcmp(reason, "arrived") && clicked_wall && !pl.dead && !game_fading()){
    int dx = face_pt[0] - pl.m.x;
    int dy = face_pt[1] - pl.m.y;
    int dz = face_pt[2] - player_z(pl.eye);
    if (fx_near_hypot(dx, dy) > CM(20))
      turn_fast(fx_atan2(dy, dx), fx_clamp(fx_turn(0, fx_atan2(dz, fx_hypot(dx, dy))), -14500, 14500), 6);
  }

  if (!strcmp(reason, "creature")) printf("walk_stop creature dir=%d far=%d\n", stop_dir, stop_far);
  else printf("walk_stop %s\n", reason);
}

/* Estimate whether a point is dimly lit (no active region light reaches it). */
static int looks_dark(int x, int y, int z){
  if (!g_region.head) return 0;
  int ux = x >> 8;
  int uy = y >> 8;
  int uz = z >> 8;
  for (int i = 0; i < g_region.head->nlight; ++i){
    struct Light* l = &g_region.lights[i];
    if (l->style < STYLE_MAX && g_style[l->style] < 3) continue;
    int d = fx_near_hypot(fx_near_hypot(l->x - ux, l->y - uy), l->z - uz);
    if (d < l->radius * 5 / 4) return 0;
  }
  return 1;
}

/* Report openings visible from here (or seen in passing on the chart), never leaking unseen rooms. */
struct WayHint {
  int dir;
  int far_m;
  int dz_m;
  int shut;
  int seen;
  int from;
  int dark;
};

/* Append a visible passage hint to list[], merging duplicates within 24 degrees and 3 metres. */
static void add_way_hint(struct WayHint* list, int* n, int cap, int px, int py, int pz, int shut, int seen, int from, int dark){
  int dx = px - pl.m.x;
  int dy = py - pl.m.y;
  int far = fx_near_hypot(dx, dy);
  if (far < CM(70) || far > M(24)) return;
  int deg = fx_turn(pl.yaw, fx_atan2(dy, dx)) * 360 / 65536;
  int far_m = (far + M(1) / 2) >> 16;
  if (far_m < 1) far_m = 1;
  int dz_m = (pz - pl.m.z) >> 16;
  /* Merge duplicates in the same angular sector and similar distance. */
  for (int i = 0; i < *n; ++i){
    int dd = deg - list[i].dir;
    if (dd > 180) dd -= 360;
    if (dd < -180) dd += 360;
    if (fx_abs(dd) < 24 && fx_abs(far_m - list[i].far_m) <= 3){
      if (far_m < list[i].far_m){
        list[i].dir = deg;
        list[i].far_m = far_m;
        list[i].dz_m = dz_m;
        list[i].shut = shut;
        list[i].seen = seen;
        list[i].from = from;
        list[i].dark = dark;
      }
      return;
    }
  }
  if (*n >= cap) return;
  list[*n].dir = deg;
  list[*n].far_m = far_m;
  list[*n].dz_m = dz_m;
  list[*n].shut = shut;
  list[*n].seen = seen;
  list[*n].from = from;
  list[*n].dark = dark;
  *n += 1;
}

/* Collect and print visible passages and chart-seen exits from the current room without leaking unseen zones. */
static void open_ways(void){
  if (!g_region.head || pl.zone < 0 || pl.zone >= g_region.head->nzone || pl.dead) return;
  struct WayHint list[16];
  int nh = 0;
  int eye[3] = {pl.m.x, pl.m.y, player_z(pl.eye)};
  struct Zone* z0 = &g_region.zones[pl.zone];

  /* 1. Portals of the current zone (and directly visible portals one open room away within 12 m). */
  int zlist[10];
  int nz = 0;
  zlist[nz++] = pl.zone;
  for (int i = 0; i < z0->nportal && nz < 10; ++i){
    struct Portal* p = &g_region.portals[z0->portal + i];
    if (p->door >= 0 && g_shut[p->door]) continue;
    int px = FROM_UNITS((p->lo[0] + p->hi[0]) / 2);
    int py = FROM_UNITS((p->lo[1] + p->hi[1]) / 2);
    if (fx_near_hypot(px - pl.m.x, py - pl.m.y) < M(9)){
      int dup = 0;
      for (int k = 0; k < nz; ++k) if (zlist[k] == p->zone) dup = 1;
      if (!dup && p->zone >= 0 && p->zone < g_region.head->nzone) zlist[nz++] = p->zone;
    }
  }

  for (int zi = 0; zi < nz; ++zi){
    struct Zone* z = &g_region.zones[zlist[zi]];
    for (int i = 0; i < z->nportal; ++i){
      struct Portal* p = &g_region.portals[z->portal + i];
      if (zi > 0 && p->zone == pl.zone) continue;
      int px = FROM_UNITS((p->lo[0] + p->hi[0]) / 2);
      int py = FROM_UNITS((p->lo[1] + p->hi[1]) / 2);
      int pz_mid = FROM_UNITS((p->lo[2] + p->hi[2]) / 2);
      int pz_lo = FROM_UNITS(p->lo[2]);
      int far = fx_near_hypot(px - pl.m.x, py - pl.m.y);
      if (far > (zi == 0 ? M(22) : M(14))) continue;
      int shut = p->door >= 0 && g_shut[p->door];
      if (!shut){
        int nt = fx_min(g_region.head->nthing, THINGS_MAX);
        for (int ti = 0; ti < nt; ++ti){
          if (g_region.things[ti].kind != THING_DOOR || items[ti].state == 1) continue;
          if (fx_near_hypot(items[ti].x - px, items[ti].y - py) < CM(160) && fx_abs(items[ti].z - pz_lo) < M(2)){
            shut = 1;
            break;
          }
        }
      }
      /* Must be in sight now, or already seen in passing on the chart. */
      int pt[3] = {px, py, pz_mid};
      int pt2[3] = {px, py, pz_lo + M(1)};
      int vis = clip_sees(eye, pt) || clip_sees(eye, pt2);
      int pnode = way_node(px, py, pz_lo);
      int pseen = nav_charted(pnode);
      if (!vis && (!pseen || zi > 0)) continue;
      /* Check whether the far side beyond the portal has been explored. */
      int bx = px;
      int by = py;
      if (far > CM(40)){
        bx += fx_mul(px - pl.m.x, fx_div(M(2), far));
        by += fx_mul(py - pl.m.y, fx_div(M(2), far));
      }
      int bnode = way_node(bx, by, pz_lo);
      int seen = bnode >= 0 ? nav_charted(bnode) : pseen;
      int from = (p->zone == prev_zone && prev_zone >= 0);
      int dark = !shut && looks_dark(bx, by, pz_lo + M(1));
      add_way_hint(list, &nh, 16, px, py, pz_lo, shut, seen, from, dark);
    }
  }

  /* 2. Visible unvisited nav frontier within 12 m (catches side stairs/branches inside one large zone). */
  int nnav = g_region.head->nnav;
  if (g_chart_here && nnav > 0){
    int best_far[8];
    int best_idx[8];
    for (int s = 0; s < 8; ++s){ best_far[s] = M(13); best_idx[s] = -1; }
    for (int i = 0; i < nnav; ++i){
      if (nav_charted(i)) continue;
      int nx = FROM_UNITS(g_region.nav[i].x);
      int ny = FROM_UNITS(g_region.nav[i].y);
      int nz_u = FROM_UNITS(g_region.nav[i].z);
      int d = fx_near_hypot(nx - pl.m.x, ny - pl.m.y);
      if (d < CM(250) || d > M(12) || fx_abs(nz_u - pl.m.z) > M(5)) continue;
      int ang = fx_turn(pl.yaw, fx_atan2(ny - pl.m.y, nx - pl.m.x)) * 360 / 65536;
      int sec = ((ang + 180 + 22) % 360) / 45;
      if (sec < 0 || sec >= 8 || d >= best_far[sec]) continue;
      int pt[3] = {nx, ny, nz_u + CM(90)};
      if (!clip_sees(eye, pt)) continue;
      best_far[sec] = d;
      best_idx[sec] = i;
    }
    for (int s = 0; s < 8; ++s){
      int i = best_idx[s];
      if (i < 0) continue;
      int nx = FROM_UNITS(g_region.nav[i].x);
      int ny = FROM_UNITS(g_region.nav[i].y);
      int nz_u = FROM_UNITS(g_region.nav[i].z);
      add_way_hint(list, &nh, 16, nx, ny, nz_u, 0, 0, 0, looks_dark(nx, ny, nz_u + M(1)));
    }
  }

  /* Sort nearest first and print up to 6 ways. */
  for (int i = 0; i < nh; ++i)
    for (int j = i + 1; j < nh; ++j)
      if (list[j].far_m < list[i].far_m){
        struct WayHint tmp = list[i];
        list[i] = list[j];
        list[j] = tmp;
      }
  for (int i = 0; i < nh && i < 6; ++i){
    printf("way dir=%d far=%d dz=%d shut=%d seen=%d from=%d dark=%d\n",
      list[i].dir, list[i].far_m, list[i].dz_m, list[i].shut, list[i].seen, list[i].from, list[i].dark);
  }
}

/* Render a compact map.png (320 x 236) whenever the charted area, storey, or crystal count changed. */
static void update_map(void){
  if (!g_chart_here || !chart_any()) return;
  chart_count();
  int nbytes = g_region.head ? (fx_min(g_region.head->nnav, CHART_BYTES * 8) + 7) >> 3 : 0;
  unsigned h = 2166136261u ^ (unsigned)st.region;
  h = (h ^ (unsigned)g_chart.have[st.region]) * 16777619u;
  h = (h ^ (unsigned)(player_low() >> 14)) * 16777619u;
  for (int i = 0; i < nbytes; ++i) h = (h ^ g_chart_here[i]) * 16777619u;
  if (last_map_ok && h == last_map_hash) return;
  last_map_hash = h;
  last_map_ok = 1;
  char path[600];
  sprintf(path, "%s/map.png", pics);
  g_pic = picture;
  g_deep = book_depth;
  book_choose(20, 0);
  book_draw(&frame, 256);
  picture_draw(&frame, 0, VIEW_H);
  host_png(path, picture, VIEW_W, VIEW_H, 1);
  printf("map_updated 1\n");
}

/* Wait up to max_s seconds for a combat cue (reacting within 1 beat < 0.02 s). */
static void wait_cue(const char* kind, double arg, double max_s){
  static const int windup_sfx[] = {62, 69, 73, 77, 83, 88, 92, 98, 103, 111, 115, 124, 125};
  int nw = (int)(sizeof(windup_sfx) / sizeof(windup_sfx[0]));
  int sfx0[16];
  for (int k = 0; k < nw; ++k) sfx0[k] = stand_in_heard[windup_sfx[k]];
  int strokes0 = stand_in_foreign_strokes;
  int hurt0 = felt_hurt;
  int ticks = (int)((max_s > 0.0 ? (max_s > 12.0 ? 12.0 : max_s) : 5.0) * 60.0);
  int near_fp = (int)((arg > 0.0 ? arg : 5.0) * 65536.0);
  int is_wind = !strcmp(kind, "windup");
  int is_write = !strcmp(kind, "write");
  int is_near = !strcmp(kind, "near");
  int is_hurt = !strcmp(kind, "hurt");

  /* Snapshot which beasts are ALREADY in the cue mood at t=0 so we catch fresh cues cleanly. */
  int was_wind[BEASTS_MAX];
  int was_write[BEASTS_MAX];
  for (int i = 0; i < BEASTS_MAX; ++i){
    was_wind[i] = beasts[i].kind && beasts[i].mood == MOOD_WIND;
    was_write[i] = beasts[i].kind && beasts[i].mood == MOOD_WRITE;
  }

  last_cue_hit = 0;
  for (int t = 1; t <= ticks; ++t){
    beat(0, 0, 0);
    if (pl.dead){
      printf("cue_timeout %s %.2f\n", kind, t / 60.0);
      return;
    }
    if (is_hurt && felt_hurt > hurt0){
      last_cue_hit = 1;
      printf("cue_hit %s %.2f\n", kind, t / 60.0);
      return;
    }
    if (!is_hurt && felt_hurt > hurt0){
      printf("cue_hurt %.2f\n", t / 60.0);
      return;
    }
    if (is_wind){
      for (int k = 0; k < nw; ++k)
        if (stand_in_heard[windup_sfx[k]] > sfx0[k]){
          last_cue_hit = 1;
          printf("cue_hit %s %.2f\n", kind, t / 60.0);
          return;
        }
      for (int i = 0; i < BEASTS_MAX; ++i){
        struct Beast* b = &beasts[i];
        if (!b->kind || b->kind >= BEAST_GOODDOG || b->asleep || b->mood >= MOOD_CALM) continue;
        if (beast_far(b) < M(22) && b->mood == MOOD_WIND && (!was_wind[i] || t == 1)){
          last_cue_hit = 1;
          printf("cue_hit %s %.2f\n", kind, t / 60.0);
          return;
        }
        if (b->mood != MOOD_WIND) was_wind[i] = 0;
      }
    } else if (is_write){
      if (stand_in_foreign_strokes > strokes0){
        last_cue_hit = 1;
        printf("cue_hit %s %.2f\n", kind, t / 60.0);
        return;
      }
      for (int i = 0; i < BEASTS_MAX; ++i){
        struct Beast* b = &beasts[i];
        if (!b->kind || b->asleep || b->mood >= MOOD_CALM) continue;
        if (beast_far(b) < M(28) && b->mood == MOOD_WRITE && (!was_write[i] || t == 1)){
          last_cue_hit = 1;
          printf("cue_hit %s %.2f\n", kind, t / 60.0);
          return;
        }
        if (b->mood != MOOD_WRITE) was_write[i] = 0;
      }
    } else if (is_near){
      for (int i = 0; i < BEASTS_MAX; ++i){
        struct Beast* b = &beasts[i];
        if (!b->kind || b->kind >= BEAST_GOODDOG || b->asleep || b->mood >= MOOD_CALM) continue;
        if (beast_far(b) <= near_fp){
          last_cue_hit = 1;
          printf("cue_hit %s %.2f\n", kind, t / 60.0);
          return;
        }
      }
    }
  }
  printf("cue_timeout %s %.2f\n", kind, ticks / 60.0);
}

static int command(char* line);

/* Play a whole tour in the midst of another script; its quit ends only itself. */
static void tour(const char* name){
  char path[600];
  char line[512];
  sprintf(path, "%s/tools/tours/%s.txt", host_root, name);
  void* f = fopen(path, "r");
  if (!f){
    printf("there is no tour %s\n", path);
    failures += 1;
    return;
  }
  int before = failures;
  printf("-- %s: flames %d of %d, crystals %d, flags %d\n", name, pl.flames, flames_most(), st.crystals, st.flags);
  while (fgets(line, 512, f)) if (command(line)) break;
  if (failures > before) printf("-- %s: %d expectations failed\n", name, failures - before);
}

/* Do one line. Returns 1 to stop. */
static int command(char* line){
  char* s = line;
  char word[32];
  char name[64];
  int n = 0;
  while (*s == ' ') ++s;
  if (*s == '#' || *s == '\n' || !*s) return 0;
  while (*s && *s != ' ' && *s != '\n' && n < 31) word[n++] = *s++;
  word[n] = 0;
  if (recording){
    /* A save immediately followed by load restores exactly st. Record the
     * re-entry, and reject edits that cannot be reproduced by controls. */
    if (!strcmp(word, "load") && just_saved) replay_reload();
    else if (!strcmp(word, "load") || !strcmp(word, "place") || !strcmp(word, "placeat") ||
             !strcmp(word, "night") || !strcmp(word, "set") || !strcmp(word, "thing") || !strcmp(word, "enter") ||
             !strcmp(word, "signal") || !strcmp(word, "over") || !strcmp(word, "scene") ||
             !strcmp(word, "beast") || !strcmp(word, "loose") || !strcmp(word, "evening")){
      printf("cannot record script edit: %s", line);
      failures += 1;
      return 1;
    }
    just_saved = !strcmp(word, "save");
  }
  while (*s == ' ') ++s;
  n = 0;
  for (char* q = s; *q && *q != ' ' && *q != '\n' && n < 63; ++q) name[n++] = *q;
  name[n] = 0;
  char* rest = s + n;
  double v[6];
  char* w = s;
  for (int i = 0; i < 6; ++i) v[i] = strtod(w, &w);
  double r[4];
  w = rest;
  for (int i = 0; i < 4; ++i) r[i] = strtod(w, &w);
  if (!strcmp(word, "night")) night_event(name);
  else if (!strcmp(word, "tour")) tour(name);
  else if (!strcmp(word, "hold")) hold_turn(keys_of(name), r[0], r[1], r[2]);
  else if (!strcmp(word, "tap")) tap(keys_of(name));
  else if (!strcmp(word, "wait")) for (int i = 0; i < (int)(v[0] * 60); ++i) beat(0, 0, 0);
  else if (!strcmp(word, "write")) write_sign_pace(name, r[0] > 0 ? (int)(r[0] + 0.5) : 7);
  else if (!strcmp(word, "say")){
    while (*rest == ' ') ++rest;
    write_sign(name);
    if (!strncmp(rest, "self", 4)) tap(IN_SELF);
    else if (!strncmp(rest, "set", 3)) tap(IN_SET);
    else tap(IN_SEND);
  } else if (!strcmp(word, "turn")) turn_to((pl.yaw + (int)(v[0] * 65536 / 360)) & ANGLE_MASK, fx_clamp(pl.pitch + (int)(v[1] * 65536 / 360), -15000, 15000), 0);
  else if (!strcmp(word, "face")) turn_to((int)(v[0] * 65536 / 360) & ANGLE_MASK, (int)(v[1] * 65536 / 360), 0);
  else if (!strcmp(word, "at")) look_at((int)(v[0] * 65536), (int)(v[1] * 65536), (int)(v[2] * 65536), 0);
  else if (!strcmp(word, "look")){
    int t = region_thing(name);
    if (t >= 0) look_at(items[t].x, items[t].y, items[t].z, 0);
    else {
      struct Beast* b = 0;
      for (int i = 0; i < BEASTS_MAX; ++i) if (beasts[i].kind && beasts[i].kind == kind_of(name) && beasts[i].mood != MOOD_DEAD && (!b || beast_far(&beasts[i]) < beast_far(b))) b = &beasts[i];
      if (b) look_at(b->m.x, b->m.y, b->m.z + FROM_UNITS(b->m.height) / 2, 0);
      else printf("nothing is called %s\n", name);
    }
  } else if (!strcmp(word, "watch")){
    struct Beast* b = 0;
    for (int i = 0; i < BEASTS_MAX; ++i) if (beasts[i].kind && beasts[i].kind == kind_of(name) && beasts[i].mood != MOOD_DEAD && (!b || beast_far(&beasts[i]) < beast_far(b))) b = &beasts[i];
    if (b) look_at(b->m.x, b->m.y, b->m.z + FROM_UNITS(b->m.height) * 2 / 3, 0);
  } else if (!strcmp(word, "duel")){
    if (!duel(name, (int)r[0], (int)r[1])){
      printf("lost against %s\n", name);
      failures += 1;
    }
  } else if (!strcmp(word, "evening")){
    if (evening_begin()) printf("cannot begin evening game\n");
  } else if (!strcmp(word, "evening_bot")){
    evening_bot_run((int)v[0], (int)v[1], (int)v[2]);
  } else if (!strcmp(word, "go")) go(v[0], v[1], v[2] ? v[2] : 20);
  else if (!strcmp(word, "walk")) walk((int)(v[0] * 65536), (int)(v[1] * 65536), (int)(v[2] * 65536), v[3] ? (int)(v[3] * 65536) : 50000);
  else if (!strcmp(word, "walkto")){
    int t = region_thing(name);
    if (t < 0) printf("nothing is called %s\n", name);
    else if (walk(items[t].x, items[t].y, items[t].z, r[0] ? (int)(r[0] * 65536) : 90000)){
      printf("did not get to %s\n", name);
      failures += 1;
    }
  } else if (!strcmp(word, "book")){
    char path[600];
    sprintf(path, "%s/%s.png", pics, name);
    g_pic = picture;
    g_deep = book_depth;
    book_choose((int)r[0], 0);
    for (int k = (int)r[2]; k; k += k > 0 ? -1 : 1) chart_storey(k > 0 ? 1 : -1);
    book_draw(&frame, (int)r[1]);
    picture_draw(&frame, 0, VIEW_H);
    host_png(path, picture, VIEW_W, VIEW_H, 2);
  } else if (!strcmp(word, "shot")){
    char path[600];
    sprintf(path, "%s/%s.png", pics, name);
    shoot(path, 2);
  } else if (!strcmp(word, "snap")){
    g_pic = picture;
    g_deep = depth;
    game_draw(&frame);
    last_cam = frame.scene.cam;
    last_cam_ok = 1;
    picture_draw(&frame, 0, VIEW_H);
  } else if (!strcmp(word, "unseen") || !strcmp(word, "ghosts")){
    int ghosts = word[0] == 'g';
    int found = look_for_unseen(fx_max((int)v[0], 1), ghosts);
    printf("-- %s: %d %s\n", region_names[st.region], found, ghosts ? "things to walk through" : "bodies that cannot be seen");
    if (found > (int)v[1]) failures += 1;
  } else if (!strcmp(word, "film")){
    film = (int)v[0];
    if (film > 0) film_count = 0;
  } else if (!strcmp(word, "tell")) tell();
  else if (!strcmp(word, "feel")) feel();
  else if (!strcmp(word, "ways")) open_ways();
  else if (!strcmp(word, "map")) update_map();
  else if (!strcmp(word, "pixel_aim")) pixel_aim(v[0], v[1]);
  else if (!strcmp(word, "pixel_walk")) pixel_walk(v[0], v[1]);
  else if (!strcmp(word, "wait_cue")) wait_cue(name, r[0], r[1]);
  else if (!strcmp(word, "on_cue")){
    if (last_cue_hit) return command(s);
  }
  else if (!strcmp(word, "caps")) printf("caps v2\n");
  else if (!strcmp(word, "hear")) stand_in_tell = (int)v[0];
  else if (!strcmp(word, "level")) turn_to(pl.yaw, 0, 0);
  else if (!strcmp(word, "until")){
    double most = 20;
    /* The last number of the line is the time if it stands after a condition that takes none. */
    int i;
    for (i = 0; i < (int)(most * 60) && !holds(s); ++i) beat(0, 0, 0);
    if (i == (int)(most * 60)) printf("waited in vain: %s", s);
  } else if (!strcmp(word, "expect")){
    if (!holds(s)){
      printf("NOT SO at beat %d: %s", g_beats, s);
      failures += 1;
    }
  } else if (!strcmp(word, "place")) player_place((int)(v[0] * 65536), (int)(v[1] * 65536), (int)(v[2] * 65536), (int)(v[3] * 65536 / 360));
  else if (!strcmp(word, "placeat")){
    int t = region_thing(name);
    if (t >= 0) player_place(items[t].x, items[t].y, items[t].z, g_region.things[t].yaw << 4);
    else printf("nothing is called %s\n", name);
  } else if (!strcmp(word, "scene")) scene_begin((int)v[0], (int)(v[1] * 65536), (int)(v[2] * 65536), (int)(v[3] * 65536), (int)(v[4] * 65536 / 360)); else if (!strcmp(word, "set")){
    if (!strcmp(name, "known")) st.known = (int)r[0];
    else if (!strcmp(name, "found")) st.found = (int)r[0];
    else if (!strcmp(name, "flags")) st.flags = (int)r[0];
    else if (!strcmp(name, "crystals")) st.crystals = (int)r[0];
    else if (!strcmp(name, "flames")) pl.flames = (int)r[0];
    else if (!strcmp(name, "breath")) pl.breath = (int)r[0];
    else if (!strcmp(name, "seed")) g_seed = (unsigned)r[0];
    else if (!strcmp(name, "god")) god = (int)r[0];
    else if (!strcmp(name, "kind")) st.kind = (int)r[0];
    else printf("nothing to set is called %s\n", name);
  } else if (!strcmp(word, "thing")){
    int t = region_thing(name);
    if (t >= 0) thing_state(t, (int)r[0]);
  } else if (!strcmp(word, "beast")) beast_new(kind_of(name), (int)(r[0] * 65536), (int)(r[1] * 65536), (int)(r[2] * 65536), 0, -1);
  else if (!strcmp(word, "loose")) loose_new((int)v[0], (int)(v[1] * 65536), (int)(v[2] * 65536), (int)(v[3] * 65536), 0, -1);
  else if (!strcmp(word, "over")) player_over(v[0] != 0);
  else if (!strcmp(word, "enter")){
    for (int i = 0; i < REGIONS; ++i) if (!strcmp(region_names[i], name)){
      /* An entry has a number only once its region is there. */
      if (realm_enter(i, -1) || (r[0] && realm_enter(i, thing_of(THING_START, (int)r[0])))) printf("there is no %s\n", name);
    }
  } else if (!strcmp(word, "signal")){
    int t = region_thing(name);
    if (t >= 0) tell_all(g_region.things[t].name, (int)r[0]);
  } else if (!strcmp(word, "save")) save_write();
  else if (!strcmp(word, "load")){
    if (save_read() || game_go_on()){
      printf("there is no saved game\n");
      failures += 1;
    }
  } else if (!strcmp(word, "ready")){
    printf("ready\n");
    fflush(0);
  } else if (!strcmp(word, "quit")) return 1;
  else printf("unknown command: %s", line);
  return 0;
}

/* Parse host play-runner flags, boot the game in new/load/region/replay mode, and execute script commands. */
int main(int argc, char** argv){
  const char* script = 0;
  int how = 0;
  int playback = 0;
  int region = 0;
  fx_init();
  for (int i = 1; i < argc; ++i){
    if (!strcmp(argv[i], "-root")) host_root = argv[++i];
    else if (!strcmp(argv[i], "-save")) host_saves = argv[++i];
    else if (!strcmp(argv[i], "-pics")) sprintf(pics, "%s", argv[++i]);
    else if ((!strcmp(argv[i], "-record") || !strcmp(argv[i], "-replay")) && i + 1 == argc){
      printf("%s needs a recording file\n", argv[i]);
      return 1;
    }
    else if (!strcmp(argv[i], "-record")) recording = argv[++i];
    else if (!strcmp(argv[i], "-replay")){ playback = i + 1; break; }
    else if (!strcmp(argv[i], "-new")) how = 0;
    else if (!strcmp(argv[i], "-load")) how = 2;
    else if (!strcmp(argv[i], "-region")){
      how = 1;
      region = -1;
      ++i;
      for (int k = 0; k < REGIONS; ++k) if (!strcmp(region_names[k], argv[i])) region = k;
      if (region < 0){ printf("no region %s\n", argv[i]); return 1; }
    } else if (!strcmp(argv[i], "-film")) film = atoi(argv[++i]);
    else if (!strcmp(argv[i], "-hear")) stand_in_tell = 1;
    else script = argv[i];
  }
  glow_init();
  figures_load();
  if (pictures_load("/delve2/data/pictures.tex") || draw_init() || picture_init() || clip_init()){ printf("cannot start\n"); return 1; }
  icons_load("/delve2/data/icons.dat");
  g_staff.loaded[0] = SIGN_NONE;
  g_staff.loaded[1] = SIGN_NONE;
  if (playback){
    for (int i = playback; i < argc; ++i){
      int result = replay_play(argv[i]);
      if (result < 0) printf("bad recording or region unavailable: %s\n", argv[i]);
      if (result) failures += 1;
      else printf("%s: as recorded\n", argv[i]);
    }
    return failures ? 1 : 0;
  }
  if (how == REPLAY_REGION){
    save_new();
    st.flags = SAVED_STAFF | (region >= REGION_HOUSE ? SAVED_SEA | SAVED_WOOD : 0);
    st.known = 255;
    if (recording){
      st.region = region;
      replay_begin(how, -1);
    }
    pl.flames = flames_most();
    pl.breath = breath_most();
    if (realm_enter(region, -1)){ printf("cannot enter\n"); return 1; }
  } else if (how == REPLAY_RESUME){
    if (save_read()){ printf("no saved game\n"); return 1; }
    if (recording) replay_begin(how, st.bed);
    if (game_go_on()){ printf("cannot resume game\n"); return 1; }
  } else {
    if (recording){
      game_prepare_new();
      replay_begin(how, -1);
    }
    if (recording ? game_from_start() : game_new()){ printf("cannot begin\n"); return 1; }
  }
  void* f = script && strcmp(script, "-") ? fopen(script, "r") : fdopen(0, "r");
  char line[512];
  if (!f){ printf("no script\n"); return 1; }
  while (fgets(line, 512, f)) if (command(line)) break;
  if (!failures && recording && replay_end(recording)){
    printf("recording too large or cannot write %s\n", recording);
    return 1;
  }
  if (failures) printf("%d expectations failed\n", failures);
  return failures ? 1 : 0;
}
