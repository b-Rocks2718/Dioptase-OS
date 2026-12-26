/* play: run a region on the development machine from a script.
 *
 *   play LEVEL SCRIPT [-o DIR] [-n PREFIX] [-g N | -r OUT.dem] [-v] [-p]
 *
 * -g N comes in by gate N. Without it the player starts at the usual mark. With -p
 * who dies is put back as in the game, and pictures are larger: for playing by turns.
 * A gate command begins another visit, keeping the region's memory but
 * clearing the events seen on the previous visit. Neither form works with
 * -r because a demo can only describe controls from the usual mark.
 *
 * The script drives the game's own simulation the way a player would, one
 * command a line (# starts a comment); coordinates are metres, angles degrees:
 *
 *   wait N                 stand still for N ticks
 *   gate N                 restart the region and come in by gate N
 *   turn YAW PITCH         look that way (as seen by whoever stands there)
 *   aim X Y Z              look at a point
 *   go X Y [Z]             walk there, looking where it goes; Z matters only to
 *                          those for whom it is not up
 *   slide X Y [Z]          walk there without turning
 *   leap X Y [Z]           the same as slide, jumping off at once
 *   hop T X Y [Z]          slide, jumping after T ticks
 *   leapat T               hop to what is in the middle of the picture
 *   goto                   slide to what is there
 *   steer X Y [Z]          push towards a point until standing on something
 *   push KEYS N            hold keys (of f b l r j) for N ticks
 *   glide KEYS N YAW PITCH the same (- for none) while turning so many degrees to the
 *                          left and up in one soft movement
 *   fire 0|1, use, jump
 *   swap                   look through the other one's eyes
 *   until COND [MAX]       wait for a condition, at most MAX ticks (900)
 *   expect COND            fail unless the condition holds
 *   shot NAME              write DIR/NAME.png
 *   cam NAME X Y Z YAW PITCH   the same, seen by a camera at that place
 *   film NAME N K          for the next N ticks a picture every K, NAMEnn.png; with
 *                          -y FILE all of them go there, red, green, blue, 320 x 236;
 *                          -h leaves out the hand
 *   part N FROM TO         for N ticks the picture parts, so many pixels
 *   fly N X Y Z YAW PITCH X Y Z YAW PITCH
 *                          for N ticks, only for -y: a camera goes from one place to
 *                          another while the player stands still
 *   print                  show the player's state
 *   veer YAW PITCH         turn so many degrees to the left, and up
 *   level                  look straight ahead
 *   tools BITS, number N   what they have in their hand, and on the wrist
 *   memory REGION BITS     set what a region (by its number in regions.h) remembers
 *   tell                   say in words what a player knows: how they stand, what
 *                          they hold and what is in the middle of the picture
 *
 * COND: done, dead, alive, linked, holding, empty, event N, sig N, !sig N,
 *       open K (cleft K), ground, near X Y Z R (metres), box I X Y Z R,
 *       lift I X Y Z R, size N, up D (0..5), held, loose, two, one,
 *       other X Y Z R (the one whose eyes are not looked through)
 *
 * -r writes the inputs in the format that game.c plays back: a count, so many
 * pairs of words (buttons and for how many ticks; turn and look), and the sum of
 * all places the players were in, by which the guest test knows that they went
 * the same way there. Exit status 0 means that every expect and until came
 * true. */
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
#include "stage.h"

#define MAX_RECORD 40000

static const char* out_dir;
static const char* rec;
static const char* prefix = "";      /* of the names of pictures */
static int verbose;
static int failures;
static int person;                   /* -p: who dies is put back, as in the game */
static int hands_off;                /* -h: without the tool in the picture */
static void* raw;                    /* -y: where the pictures of `film` go instead of PNG files */
static int line_no;
static int seen_event[128];
static unsigned record[MAX_RECORD][2];
static int nrecord;
static unsigned way;                 /* the sum of the places so far */
static int film_left, film_every, film_count;
static void (*after_tick)(void);     /* called after each one, if there is something to do (tour.c) */
static char film_name[64];

static const char* cue_name[] = {"-", "jump", "land", "step", "fire0", "fire1", "open", "fizzle", "warp", "plate on",
  "plate off", "door", "grab", "drop", "thud", "flush", "die", "pad", "tick", "lit", "unlit", "done", "tool", "gone",
  "denied", "grow", "shrink", "turn", "held", "let go", "fork", "join", "swap", "sit", "hush", "weight"};

/* What a cue is called: those of world.h, and the two that have a number of audio.h. */
static const char* name_of(int cue){
  if (cue == CUE_ARCH) return "arch";
  if (cue == CUE_TOO_SMALL) return "too small";
  return cue >= 0 && cue < (int)(sizeof cue_name / sizeof cue_name[0]) ? cue_name[cue] : "?";
}

static double metres(int v){ return v / 65536.0; }

/* The one through whose eyes the script looks. */
static struct Player* me(void){ return &you[eyes]; }

/* Write a picture NAME.png as a camera sees it, with the hand if it is the
 * player's own. */
static void draw_from(const char* name, int* pos, int up, int yaw, int pitch, int roll, int player){
  char path[512];
  if (!out_dir) return;
  if (!level_box_at(pos[0], pos[1], pos[2])) printf("  line %d: camera inside a wall at %.2f %.2f %.2f\n", line_no, metres(pos[0]), metres(pos[1]), metres(pos[2]));
  sprintf(path, "%s/%s%s.png", out_dir, prefix, name);
  stage_draw(pos, up, yaw, pitch, roll, player);
  host_png(path, stage_picture, SCR_W, SCR_H, person ? 3 : 2);
  if (verbose){
    printf("  %s: %d nodes %d views %d polys; views (columns x rows):", name, stage_frame->nnodes, stage_frame->nviews, stage_frame->npolys);
    for (int i = 0; i < stage_frame->nviews; i++) printf(" %dx%d", seen_views[i].x1 - seen_views[i].x0, seen_views[i].y1 - seen_views[i].y0);
    printf("\n");
  }
}

/* Write a picture of what the player sees. */
static void draw(const char* name){
  int pos[3], up, yaw, pitch, roll;
  world_camera(eyes, pos, &up, &yaw, &pitch, &roll);
  draw_from(name, pos, up, yaw, pitch, roll, 1);
}

/* Append the picture to the raw file: SCR_W x SCR_H times red, green, blue. */
static void draw_raw(int* pos, int up, int yaw, int pitch, int roll, int player){
  static unsigned char line[SCR_W * 3];
  stage_draw(pos, up, yaw, pitch, roll, player);
  for (int y = 0; y < SCR_H; y++){
    for (int x = 0; x < SCR_W; x++){
      int c = stage_picture[y * SCR_W + x];
      line[x*3] = (c & 15) * 17;
      line[x*3 + 1] = (c >> 4 & 15) * 17;
      line[x*3 + 2] = (c >> 8 & 15) * 17;
    }
    fwrite(line, 1, sizeof line, raw);
  }
}

/* Play one tick with these controls: record them, tell of what happens, put
 * back who has died (-p) and take the pictures of a film. */
static void tick(int buttons, int turn, int look){
  struct Input in = {buttons, turn, look};
  unsigned a = buttons, b = (turn & 0xFFFF) | (unsigned)look << 16;
  if (nrecord && record[nrecord-1][1] == b && (record[nrecord-1][0] & 0xFFFF) == a && record[nrecord-1][0] >> 16 < 60000) record[nrecord-1][0] += 65536;
  else if (nrecord < MAX_RECORD){ record[nrecord][0] = a | 65536; record[nrecord++][1] = b; }
  world_tick(&in);
  things_tick();
  tool_tick();
  for (int i = 0; i < nyou; i++) for (int k = 0; k < 3; k++) way = (way ^ (unsigned)you[i].pos[k]) * 16777619u;
  for (int i = 0; i < ncues; i++){
    int c = cues[i].what;
    if (c >= CUE_EVENT){
      seen_event[c - CUE_EVENT] = 1;
      printf("  t=%d event %d\n", world->time, c - CUE_EVENT);
    } else if (verbose && c != CUE_STEP && c != CUE_TICK) printf("  t=%d %s\n", world->time, name_of(c));
  }
  if (person){
    /* As play() in game.c. */
    static int safe;
    safe = world_safe() ? safe + 1 : 0;
    if (safe == 30){ world_store(); safe = 0; }
    if (you[0].dead > 60){
      printf("  You died: %s. You are back where you last stood safely.\n", me()->cause == DEATH_VOID ? "nothing is mapped there" : "burnt by the red light");
      world_recall();
    }
  }
  if (after_tick) after_tick();
  if (raw && film_left > 0 && --film_left % film_every == 0){
    int pos[3], up, yaw, pitch, roll;
    world_camera(eyes, pos, &up, &yaw, &pitch, &roll);
    draw_raw(pos, up, yaw, pitch, roll, !hands_off);
  }
  else if (!raw && film_left > 0 && --film_left % film_every == 0){
    char name[80];
    sprintf(name, "%s%02d", film_name, film_count++);
    draw(name);
  }
}

/* An angle in -32768..32767. */
static int wrap(int a){ a &= 65535; return a > 32768 ? a - 65536 : a; }

/* Turn part of the way towards an angle; easy at both ends, constant over
 * stretches of ticks so that recordings stay short. */
static int turn_rate, look_rate, turn_hold;
static int steer_view(int yaw, int pitch){
  int dy = wrap(yaw - me()->yaw), dp = pitch - me()->pitch;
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

/* Turn the view to a direction, standing still, as quickly as a hand would. */
static void view_to(int yaw, int pitch){
  turn_hold = 0;
  for (int i = 0; i < 400 && !me()->dead; i++){
    if (steer_view(yaw, pitch)) return;
    tick(0, turn_rate, look_rate);
  }
}

/* The direction from the player's eyes to a point, in their own angles. */
static void aim_at(double x, double y, double z, int* yaw, int* pitch){
  int eye[3], d[3], v[3];
  you_eye(me(), eye);
  d[0] = x*65536 - eye[0];
  d[1] = y*65536 - eye[1];
  d[2] = z*65536 - eye[2];
  to_frame(me()->up, d, v);
  int flat = fx_isqrt((v[0] >> 8)*(v[0] >> 8) + (v[1] >> 8)*(v[1] >> 8)) << 8;
  *yaw = fx_atan2(v[1], v[0]);
  *pitch = wrap(fx_atan2(v[2], flat));
}

/* The way to a place on the floor along the walker's own two axes. */
static void way_to(int* to, int* dx, int* dy){
  int d[3], v[3];
  for (int a = 0; a < 3; a++) d[a] = to[a] - me()->pos[a];
  to_frame(me()->up, d, v);
  *dx = v[0];
  *dy = v[1];
}

/* The walking keys that lead closest to a direction, given the view. */
static int keys_towards(int dx, int dy){
  int rel = wrap(fx_atan2(dy, dx) - me()->yaw);
  int q = ((rel + 4096) & 65535) >> 13;         /* eighths of a turn, to the left */
  static const int keys[8] = {IN_FORWARD, IN_FORWARD|IN_LEFT, IN_LEFT, IN_BACK|IN_LEFT, IN_BACK, IN_BACK|IN_RIGHT, IN_RIGHT, IN_FORWARD|IN_RIGHT};
  return keys[q];
}

/* Walk to a point. mode 0 turns that way, 1 does not, 2 jumps at tick `when`
 * and ends on landing. */
static void walk(int* to, int mode, int when){
  int left = 0;
  int n = me()->size;
  turn_hold = 0;
  for (int i = 0; i < 1500; i++){
    int dx, dy, v[3];
    way_to(to, &dx, &dy);
    dx = sized(dx, -n);
    dy = sized(dy, -n);
    int far = fx_max(fx_abs(dx), fx_abs(dy));
    int b = 0, turning = 0;
    int was = warps;
    if (me()->dead || world->done) return;
    if (mode == 2 && left && me()->grounded) return;
    if (far < 5500 && mode != 2) return;
    if (mode == 0 && far > 60000){
      steer_view(fx_atan2(dy, dx), me()->pitch / 2 > 200 || me()->pitch < -400 ? me()->pitch * 7 / 8 : me()->pitch);
      turning = 1;
      if (fx_abs(wrap(fx_atan2(dy, dx) - me()->yaw)) < 5000) b = keys_towards(dx, dy);
    } else if (far > 5500){
      b = keys_towards(dx, dy);
      /* Brake before the point: speed dies away by 7/32 a tick. */
      to_frame(me()->up, me()->vel, v);
      int along = sized(fx_max(fx_abs(v[0]), fx_abs(v[1])), -n);
      if (far < along * 4 && mode != 2) b = 0;
    }
    if (mode == 2 && i == when) b |= IN_JUMP;
    tick(b, turning ? turn_rate : 0, turning ? look_rate : 0);
    if (mode == 2 && !me()->grounded) left = 1;
    if (warps != was) return;                    /* through a cleft: the plan ends here */
  }
  printf("line %d: could not walk to %.2f %.2f %.2f, stuck at %.2f %.2f %.2f\n", line_no, metres(to[0]), metres(to[1]), metres(to[2]),
    metres(me()->pos[0]), metres(me()->pos[1]), metres(me()->pos[2]));
  failures++;
}

/* Whether a condition of `until` and `expect` holds; see the list at the top. */
static int condition(char* s){
  char word[32] = "";
  float a = 0, b = 0, c = 0, d = 0, e = 0;
  sscanf(s, "%31s %f %f %f %f %f", word, &a, &b, &c, &d, &e);
  if (!strcmp(word, "done")) return world->done > 0;
  if (!strcmp(word, "dead")) return me()->dead > 0;
  if (!strcmp(word, "alive")) return me()->dead == 0;
  if (!strcmp(word, "linked")) return cleft_linked();
  if (!strcmp(word, "open")) return cleft[(int)a].open;
  if (!strcmp(word, "holding")) return me()->holding >= 0;
  if (!strcmp(word, "empty")) return me()->holding < 0;
  if (!strcmp(word, "event")) return seen_event[(int)a];
  if (!strcmp(word, "sig")) return world->signal[(int)a] != 0;
  if (!strcmp(word, "!sig")) return world->signal[(int)a] == 0;
  if (!strcmp(word, "ground")) return me()->grounded;
  if (!strcmp(word, "size")) return me()->size == (int)a;
  if (!strcmp(word, "up")) return me()->up == (int)a;
  if (!strcmp(word, "held")) return me()->held > 0;
  if (!strcmp(word, "loose")) return me()->held == 0;
  if (!strcmp(word, "two")) return nyou == 2;
  if (!strcmp(word, "one")) return nyou == 1;
  if (!strcmp(word, "near") || !strcmp(word, "box") || !strcmp(word, "lift") || !strcmp(word, "other")){
    int* p = me()->pos;
    if (word[0] == 'o') p = you[1 - eyes].pos;
    else if (word[0] != 'n'){
      int n = a, k, type = word[0] == 'b' ? ENT_BOX : ENT_LIFT;
      for (k = 0; k < world->nthings; k++) if (world->thing[k].type == type && n-- == 0) break;
      if (k == world->nthings) return 0;
      p = world->thing[k].pos; a = b; b = c; c = d; d = e;
    }
    double dx = metres(p[0]) - a, dy = metres(p[1]) - b, dz = metres(p[2]) - c;
    return dx*dx + dy*dy + dz*dz < d*d;
  }
  printf("line %d: unknown condition \"%s\"\n", line_no, word);
  failures++;
  return 1;
}

/* Print where the player is, the ends of the cleft, the boxes and the signals
 * that are on. */
static void show_state(void){
  static const char* dirs[] = {"+x", "-x", "+y", "-y", "+z", "-z"};
  printf("  t=%d", world->time);
  for (int i = 0; i < nyou; i++){
    struct Player* p = &you[i];
    printf(" %s%.2f %.2f %.2f yaw %.0f pitch %.0f up %s size %d vel %.2f %.2f %.2f %s%s holding %d", i ? "and " : "at ", metres(p->pos[0]), metres(p->pos[1]), metres(p->pos[2]),
      p->yaw*360/65536.0, p->pitch*360/65536.0, dirs[p->up], p->size, metres(p->vel[0])*60, metres(p->vel[1])*60, metres(p->vel[2])*60, p->grounded ? "ground" : "air", p->held ? " held" : "", p->holding);
  }
  for (int k = 0; k < 2; k++) if (cleft[k].open) printf(" %d:(%.2f %.2f %.2f dir %s class %d)", k, metres(cleft[k].pos[0]), metres(cleft[k].pos[1]), metres(cleft[k].pos[2]), dirs[cleft[k].dir], cleft[k].size); else printf(" %d:shut", k);
  for (int k = 0; k < world->nthings; k++){
    struct Thing* t = &world->thing[k];
    if (t->type == ENT_BOX) printf(" box(%.2f %.2f %.2f%s up %s size %d)", metres(t->pos[0]), metres(t->pos[1]), metres(t->pos[2]), t->held ? " held" : "", dirs[t->up], t->size);
  }
  printf(" on:");
  for (int k = 1; k < MAX_SIGNALS; k++) if (world->signal[k]) printf(" %d", k);
  printf("\n");
}

/* What a wall that was hit looks like to a player. */
static const char* wall_name(struct Trace* t, char* out){
  static const char* classes[] = {"fine white stone (small tiles)", "white stone (ordinary tiles)", "coarse white stone (large tiles)", "great white stone (huge tiles)"};
  int c[3];
  for (int a = 0; a < 3; a++) c[a] = (t->pos[a] - (a == t->dir >> 1 ? (t->dir & 1 ? 64 : -64) : 0)) >> 16;
  struct LevelBox* b = level_box(c[0], c[1], c[2]);
  if (b && b->cls == CELL_GLASS) return "glass";
  if (b && b->cls == CELL_BARS) return "bars";
  for (int a = 0; a < 3; a++) c[a] = (t->pos[a] - (a == t->dir >> 1 ? (t->dir & 1 ? -64 : 64) : 0)) >> 16;
  struct LevelMat* m = level_wall(c[0], c[1], c[2], t->dir);
  if (!m) return "something solid";
  if (m->kind == MATK_VOID) return "a black pit";
  if (m->kind == MATK_SKY) return "a window with the sky behind it";
  if (m->kind == MATK_MIRROR) return "a mirror";
  if (m->cut) return classes[m->cut - 8 + 1];
  (void)out;
  return "a wall that is not white";
}

/* What a thing that was hit looks like to a player. */
static const char* thing_name(struct Trace* t){
  struct Thing* o = &world->thing[t->thing];
  switch (o->type){
    case ENT_BOX: return o->def->p[0] ? "a glass box" : o->held ? "a box that hangs in the pale light" : "a box";
    case ENT_DOOR: return "a shut door";
    case ENT_PLATE: return o->on ? "a plate in the floor, pressed" : "a plate in the floor";
    case ENT_PEDESTAL: return o->on ? "a button on a post, pressed" : "a button on a post";
    case ENT_LIFT: return "a platform";
    case ENT_BENCH: return "a bench";
    case ENT_FLUSH: return "a shimmering curtain";
    case ENT_KEEP: return "a small thing one could take along";
    default: return "something";
  }
}

/* The place in the middle of the picture: that of the thing there, or else of the
 * wall. */
static void place_ahead(int* to){
  int from[3], dir[3];
  struct Trace t;
  you_eye(me(), from);
  you_facing(me(), dir);
  world_trace(from, dir, 60 * 65536, me()->holding, SEEK_SHOT, &t);
  for (int a = 0; a < 3; a++) to[a] = t.pos[a];
  if (t.hit == 2){
    struct Thing* o = &world->thing[t.thing];
    for (int a = 0; a < 3; a++) to[a] = (o->lo[a] + o->hi[a]) >> 1;
  }
}

/* What a player knows without a ruler. */
static void tell(void){
  int from[3], dir[3];
  struct Trace t;
  char text[80];
  struct Player* p = me();
  static const char* where[] = {"fine", "ordinary", "coarse", "great"};
  if (person) while (me()->dead) tick(0, 0, 0);
  you_eye(p, from);
  you_facing(p, dir);
  printf("  You %s. Your wrist shows %d.%s", p->bench ? "sit" : p->held ? "hang in the pale light" : p->grounded ? "stand" : "are in the air", p->number, nyou == 2 ? " There are two of you; you look through the eyes of one." : "");
  if (p->up != 4) printf(" What was %s when you came in is your floor.", p->up == 5 ? "the ceiling" : "a wall");
  if (p->size) printf(" You are %s as when you came in.", p->size > 1 ? "four times as large" : p->size == 1 ? "twice as large" : p->size == -1 ? "half as large" : "a quarter as large");
  printf(" In your hands: %s. Tool: %s.\n", p->holding >= 0 ? "a box" : "nothing", tools & 2 ? (tools & 1 ? "both ends" : "the amber end") : tools & 1 ? "the teal end" : "none");
  world_trace(from, dir, 60 * 65536, p->holding, SEEK_HAND, &t);
  if (t.hit == 0) printf("  In the middle of the picture: nothing near.\n");
  else {
    const char* first = t.hit == 1 ? wall_name(&t, text) : thing_name(&t);
    printf("  In the middle of the picture: %s, %.1f m away", first, metres(t.dist));
    if (!strcmp(first, "glass") || !strcmp(first, "bars") || !strcmp(first, "a shimmering curtain")){
      world_trace(from, dir, 60 * 65536, p->holding, SEEK_LIGHT, &t);
      if (t.hit) printf("; behind that: %s, %.1f m away", t.hit == 1 ? wall_name(&t, text) : thing_name(&t), metres(t.dist));
    }
    printf(".\n");
  }
  int can = world_can_open();
  if ((tools & 3) && (can & 3) && t.hit == 1 && !strcmp(wall_name(&t, text), "a wall that is not white")) printf("  (Right beside it there is white stone.)\n");
  if ((tools & 3) && (can & 3)) printf("  An end%s%s could open there, %s size.\n", can & 1 ? " (teal)" : "", can & 2 ? " (amber)" : "", where[(can >> 2) - 1 + 1 > 3 ? 3 : (can >> 2) - 1 + 1]);
  if (world_target() >= 0) printf("  Within reach of your hand: %s.\n", (t.thing = world_target(), thing_name(&t)));
  for (int k = 0; k < 2; k++) if (cleft[k].open) printf("  The %s end is open%s.", k ? "amber" : "teal", cleft_linked() ? "" : " (it has no other end yet)");
  if (cleft[0].open || cleft[1].open) printf("\n");
  if (world->done) printf("  *** You have got out: this room is solved. ***\n");
}

/* The place in a, b, c, metres; the last one is where the player is if it was
 * not given (n numbers were). */
static void place_in(float a, float b, float c, int n, int* to){
  to[0] = a*65536;
  to[1] = b*65536;
  to[2] = n > 2 ? (int)(c*65536) : me()->pos[2];
}

/* Gate zero is a real entrance. A missing or malformed number must not
 * silently put the player there or at the ordinary start. */
static int gate_number(const char* s){
  long long n;
  char tail;
  int fields = s ? sscanf(s, "%lld %c", &n, &tail) : 0;
  if (fields < 1 || (fields > 1 && (!line_no || tail != '#')) || n < 0 || n > 2147483647){
    printf("play: %s expects a nonnegative gate number, got %s\n", line_no ? "gate" : "-g", s ? s : "no argument");
    exit(2);
  }
  return (int)n;
}

/* Reuse the loaded level and its light maps. Closing a visit also removes
 * its sky and mirror links, which must be put back before opening it. */
static void enter_gate(int gate){
  if (rec){
    printf("play: cannot record a demo with -g or a gate command (gate %d). Run without -r.\n", gate);
    exit(2);
  }
  if (line_no){
    world_close(0);
    cleft_windows(0);
    world_new();
    world_open(0);
    memset(seen_event, 0, sizeof seen_event);
    turn_hold = film_left = 0;
  }
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    if (t->type == ENT_GATE && t->def->p[0] == gate && t->end >= 0){
      world_enter_by(0, gate);
      things_reset();
      tool_reset();
      return;
    }
  }
  printf("play: no usable gate %d in this region (script line %d)\n", gate, line_no);
  exit(1);
}

/* Interpret one script line, accumulating failed expectations across visits. */
static void run(char* s){
  char word[32] = "", rest[64] = "";
  float a = 0, b = 0, c = 0, d = 0;
  int to[3];
  int n = sscanf(s, "%31s %f %f %f %f", word, &a, &b, &c, &d) - 1;
  if (n < 0 || word[0] == '#') return;
  /* A person sees that they have died, and that they are back, before going on. */
  if (person) while (me()->dead) tick(0, 0, 0);
  if (!strcmp(word, "wait")) for (int i = 0; i < (int)a; i++) tick(0, 0, 0);
  else if (!strcmp(word, "gate")) enter_gate(gate_number(strchr(s, 'g') + 4));
  else if (!strcmp(word, "turn")) view_to((int)(a*65536/360) & 65535, b*65536/360);
  else if (!strcmp(word, "veer")) view_to((me()->yaw + (int)(a*65536/360)) & 65535, fx_clamp(me()->pitch + (int)(b*65536/360), -15600, 15600));
  else if (!strcmp(word, "tell")) tell();
  else if (!strcmp(word, "tools")) tools = (int)a;
  else if (!strcmp(word, "number")) you[0].number = (int)a;
  else if (!strcmp(word, "memory")){
    world_memory[fx_clamp((int)a, 0, MAX_REGIONS - 1)] = b;
    world_settle(0, 5);
  }
  else if (!strcmp(word, "level")) view_to(me()->yaw, 0);
  else if (!strcmp(word, "aim")){
    int yaw, pitch;
    aim_at(a, b, c, &yaw, &pitch);
    view_to(yaw, pitch);
    aim_at(a, b, c, &yaw, &pitch);
    view_to(yaw, pitch);
  }
  else if (!strcmp(word, "go")){ place_in(a, b, c, n, to); walk(to, 0, 0); }
  else if (!strcmp(word, "slide")){ place_in(a, b, c, n, to); walk(to, 1, 0); }
  else if (!strcmp(word, "leap")){ place_in(a, b, c, n, to); walk(to, 2, 0); }
  else if (!strcmp(word, "hop")){ place_in(b, c, d, n - 1, to); walk(to, 2, a); }
  else if (!strcmp(word, "leapat")){ place_ahead(to); walk(to, 2, a); }
  else if (!strcmp(word, "goto")){ place_ahead(to); walk(to, 1, 0); }
  else if (!strcmp(word, "steer")){
    place_in(a, b, c, n, to);
    for (int i = 0; i < 600 && !me()->grounded && !me()->dead; i++){
      int dx, dy;
      way_to(to, &dx, &dy);
      tick(fx_max(fx_abs(dx), fx_abs(dy)) > 4000 ? keys_towards(dx, dy) : 0, 0, 0);
    }
  }
  else if (!strcmp(word, "push") || !strcmp(word, "glide")){
    int keys = 0, ticks = 1;
    float yaw = 0, pitch = 0, done = 0;
    sscanf(s, "%*s %60s %d %f %f", rest, &ticks, &yaw, &pitch);
    for (char* p = rest; *p; p++) keys |= *p == 'f' ? IN_FORWARD : *p == 'b' ? IN_BACK : *p == 'l' ? IN_LEFT : *p == 'r' ? IN_RIGHT : *p == 'j' ? IN_JUMP : 0;
    for (int i = 1; i <= ticks; i++){
      float t = (float)i / ticks, now = t * t * (3 - 2 * t);
      int turned = (int)(yaw * done * 65536 / 360), looked = (int)(pitch * done * 65536 / 360);
      tick(keys, (int)(yaw * now * 65536 / 360) - turned, (int)(pitch * now * 65536 / 360) - looked);
      done = now;
    }
  }
  else if (!strcmp(word, "fire")){ tick(a ? IN_FIRE1 : IN_FIRE0, 0, 0); tick(0, 0, 0); }
  else if (!strcmp(word, "use")){ tick(IN_USE, 0, 0); tick(0, 0, 0); }
  else if (!strcmp(word, "jump")){ tick(IN_JUMP, 0, 0); }
  else if (!strcmp(word, "swap")){ tick(IN_SWAP, 0, 0); tick(0, 0, 0); }
  else if (!strcmp(word, "shot")){ sscanf(s, "%*s %60s", rest); draw(rest); }
  else if (!strcmp(word, "cam")){
    float v[5] = {0, 0, 0, 0, 0};
    sscanf(s, "%*s %60s %f %f %f %f %f", rest, v, v + 1, v + 2, v + 3, v + 4);
    int at[3] = {v[0]*65536, v[1]*65536, v[2]*65536};
    draw_from(rest, at, 4, (int)(v[3]*65536/360) & 65535, v[4]*65536/360, 0, 0);
  }
  else if (!strcmp(word, "film")){ sscanf(s, "%*s %60s %f %f", film_name, &a, &b); film_left = a; film_every = b; film_count = 0; }
  else if (!strcmp(word, "fly")){
    float v[11] = {0};
    sscanf(s, "%*s %f %f %f %f %f %f %f %f %f %f %f", v, v+1, v+2, v+3, v+4, v+5, v+6, v+7, v+8, v+9, v+10);
    for (int i = 0; i < (int)v[0]; i++){
      /* Slowly off and slowly to a stop. */
      double t = i / v[0], q[5];
      t = t * t * (3 - 2 * t);
      for (int k = 0; k < 5; k++) q[k] = v[1+k] + (v[6+k] - v[1+k]) * t;
      int at[3] = {q[0]*65536, q[1]*65536, q[2]*65536};
      tick(0, 0, 0);
      if (raw) draw_raw(at, 4, (int)(q[3]*65536/360) & 65535, q[4]*65536/360, 0, 0);
    }
  }
  else if (!strcmp(word, "part")){
    /* For the next a ticks the picture comes apart, from b to c, ever faster. */
    for (int i = 0; i < (int)a; i++){
      stage_split = b + (c - b) * i * i / (a * a);
      tick(0, 0, 0);
    }
  }
  else if (!strcmp(word, "print")) show_state();
  else if (!strcmp(word, "until")){
    char* cond = strchr(s, 'u') + 5;
    int max = 900, i = 0;
    while (!condition(cond) && i++ < max && !(me()->dead > 1)) tick(0, 0, 0);
    if (!condition(cond)){ printf("line %d: never came true: %s", line_no, cond); show_state(); failures++; }
  }
  else if (!strcmp(word, "expect")){
    char* cond = strchr(s, 'x') + 5;
    if (!condition(cond)){ printf("line %d: not true: %s", line_no, cond); show_state(); failures++; }
  }
  else { printf("line %d: unknown command \"%s\"\n", line_no, word); failures++; }
}

/* Load a region, follow the script, and write the recording if one is wanted. */
int main(int argc, char** argv){
  int gate = -1;
  if (argc < 3){ printf("usage: play LEVEL SCRIPT [-o dir] [-n prefix] [-g N | -r out.dem] [-v] [-p]\n"); return 2; }
  for (int i = 3; i < argc; i++){
    if (!strcmp(argv[i], "-o")) out_dir = argv[++i];
    else if (!strcmp(argv[i], "-n")) prefix = argv[++i];
    else if (!strcmp(argv[i], "-r")) rec = argv[++i];
    else if (!strcmp(argv[i], "-g")) gate = gate_number(argv[++i]);
    else if (!strcmp(argv[i], "-v")) verbose = 1;
    else if (!strcmp(argv[i], "-p")) person = 1;
    else if (!strcmp(argv[i], "-h")) hands_off = 1;
    else if (!strcmp(argv[i], "-y")) raw = fopen(argv[++i], "wb");
  }
  if (stage_init(out_dir != 0 || raw != 0) || stage_load(argv[1])) return 1;
  if (gate >= 0) enter_gate(gate);
  if (person) world_store();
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
  printf("%s: %d ticks (%d s), %d clefts, %s, %d failure%s\n", argv[1], world->time, world->time/60, opened, world->done ? "solved" : (me()->dead ? "dead" : "not solved"), failures, failures == 1 ? "" : "s");
  if (raw) fclose(raw);
  if (rec){
    f = fopen(rec, "wb");
    fwrite(&nrecord, 4, 1, f);
    fwrite(record, 8, nrecord, f);
    fwrite(&way, 4, 1, f);
    fclose(f);
  }
  return failures ? 1 : 0;
}
