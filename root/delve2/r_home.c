/* Home, the lane and the hill: what happens only here (realm.h).
 *
 * The staff in the corner writes a cup until somebody takes it down. Before the door of the
 * house it writes an arch and waits. Outside is rain, now and then lightning, and at the top of
 * the hill the cage, which goes down by itself with whoever steps in.
 *
 * The same hill in the morning is a file of its own with the same names in it; what happens
 * then is in ending.c. */
#include "realm.h"
#include "minds.h"
#include "figures.h"
#include "ending.h"

/* What is remembered in the words of this place. */
#define OWN_TAKEN 0
#define OWN_CALLED 1                 /* somebody has been called at the grave */
/* The third is ending.c's: it is morning. */

/* ---- The ground, for rain and for what flies ---- */

/* The hill as tools/regions/home.py builds it: how high it is at some places from south to
 * north, in metres and hundredths. */
#define SLOPES 9
static int slope_y[SLOPES] = {M(-104), M(-62), M(-32), M(-13), M(14), M(30), M(48), M(61), M(112)};
static int slope_z[SLOPES] = {M(-21), M(-19), CM(-950), 0, 0, CM(175), CM(475), M(8), M(8)};

/* Piecewise-linear hill elevation (16.16 m) at north-south coordinate y, matching home.py. */
static int ground(int y){
  for (int i = 0; i < SLOPES - 1; ++i)
    if (y < slope_y[i + 1]) return slope_z[i] + fx_mul(slope_z[i + 1] - slope_z[i], fx_div(fx_max(y - slope_y[i], 0), slope_y[i + 1] - slope_y[i]));
  return slope_z[SLOPES - 1];
}

/* Whether a place is under the roof of the house or of what is left of the winding house. */
static int roofed(int x, int y){
  if (x > CM(-560) && x < CM(660) && y > CM(-550) && y < CM(1090)) return 1;
  if (y > CM(8050) && y < CM(9550) && ((x > CM(-930) && x < CM(-520)) || (x > CM(120) && x < CM(530)))) return 1;
  return 0;
}

/* Return 1 when the player stands outside the house interior bounds. */
static int is_outside(void){ return !(pl.m.x > CM(-510) && pl.m.x < CM(610) && pl.m.y > CM(-510) && pl.m.y < CM(1020)); }

/* ---- Rain ---- */

#define DROPS 46
#define DROP_FALL 17000              /* 15 m/s */
static int drop[138];                /* x, y, z of each */
static unsigned rain_chance = 77;

/* A drop begins somewhere over the player's head, a little ahead of where they are going. */
static void drop_new(int* d, int any){
  int out = !is_outside();
  int wide = out ? M(9) : M(6);
  d[0] = pl.m.x + pl.m.vx * 16 + fx_random(&rain_chance, 2 * wide) - wide;
  d[1] = pl.m.y + pl.m.vy * 16 + fx_random(&rain_chance, 2 * wide) - wide;
  if (roofed(d[0], d[1])){
    /* Where nothing falls: put it before the window, or before the door. */
    d[0] = CM(-135) + fx_random(&rain_chance, M(5)) - CM(250);
    d[1] = pl.m.y > M(2) ? CM(1110) + fx_random(&rain_chance, M(4)) : CM(-560) - fx_random(&rain_chance, M(4));
  }
  d[2] = pl.m.z + M(5) + (any ? fx_random(&rain_chance, M(6)) - M(5) : fx_random(&rain_chance, M(2)));
}

/* Advance falling raindrops, emitting ground splashes and respawning each drop once it hits terrain. */
static void rain_tick(void){
  for (int i = 0; i < DROPS; ++i){
    int* d = &drop[i * 3];
    d[2] -= DROP_FALL;
    d[0] += 900;
    int low = ground(d[1]);
    if (d[2] > low) continue;
    if (i % 2 == 0 && !roofed(d[0], d[1])) spark_new(d[0], d[1], low + 3500, 0, 0, 700, 4, 5, 0x988, SPARK_DUST);
    drop_new(d, 0);
  }
}

/* Submit angled raindrop strokes to the frame, brightening them during a lightning flash. */
static void rain_draw(struct Frame* f, int bright){
  int colour = bright > 4 ? 0xCBA : 0x543;
  for (int i = 0; i < DROPS && f->strokes < STROKES_MAX - 30; ++i){
    int* d = &drop[i * 3];
    struct Stroke* s = &f->stroke[f->strokes++];
    s->x0 = d[0];
    s->y0 = d[1];
    s->z0 = d[2];
    s->x1 = d[0] - 1500;
    s->y1 = d[1];
    s->z1 = d[2] + 27000;
    s->size = 1;
    s->colour = (short)colour;
    s->over = 0;
  }
}

/* ---- Lightning ---- */

/* How bright it is, tick by tick: two strokes and what is left of them. */
#define FLASH 30
static char flash[FLASH] = {16, 16, 13, 6, 2, 0, 0, 9, 16, 16, 14, 10, 8, 6, 5, 4, 3, 3, 2, 2, 2, 1, 1, 1, 1, 1, 0, 0, 0, 0};
static int light_storm;              /* styles of the two lamps that are lightning */
static int light_window;
static int storm_wait;               /* ticks until the next one */
static int storm_at;                 /* ticks since it began, 0 not */
static int storm_far;                /* ticks from the light to the sound */
static int bolt[30];                 /* ten corners of the bolt one sees */
static int bolt_seen;
static int greeted;                  /* the first one outside has been */

static int style_of(char* name){
  int l = region_light(name);
  return l < 0 ? -1 : g_region.lights[l].style;
}

/* Set a region light style to level 0..16 if the light exists. */
static void bright(int style, int level){ if (style >= 0) g_style[style] = (unsigned char)level; }

/* It strikes behind the tower, or somewhere in the clouds. */
static void storm_strikes(void){
  storm_at = 1;
  storm_far = 25 + fx_random(&rain_chance, 110);
  bolt_seen = storm_far < 75;
  int x = M(-52) + fx_random(&rain_chance, M(60));
  int y = M(109);
  if (greeted == 1){
    /* Beside the tower, as one sees it from the door. */
    greeted = 2;
    storm_far = 48;
    bolt_seen = 1;
    x = M(15);
  }
  for (int i = 0; i < 10; ++i){
    bolt[i * 3] = x;
    bolt[i * 3 + 1] = y;
    bolt[i * 3 + 2] = M(68) - i * M(7);
    x += fx_random(&rain_chance, M(12)) - M(6);
  }
}

/* Drive lightning flash curves, delayed thunder by distance, and the scripted first strike outside. */
static void storm_tick(void){
  if (storm_at){
    int now = storm_at < FLASH ? flash[storm_at] : 0;
    bright(light_storm, now);
    bright(light_window, now);
    if (storm_at == storm_far){
      int loud = 330 - storm_far * 2;
      int thunder = storm_far < 55 ? SFX_THUNDER_NEAR : storm_far < 95 ? SFX_THUNDER_MID : SFX_THUNDER_FAR;
      audio_effect(thunder, fx_clamp(is_outside() ? loud : loud / 2, 48, 255));
      if (storm_far < 40) g_quake = fx_max(g_quake, 14);
    }
    storm_at += 1;
    if (storm_at > FLASH && storm_at > storm_far) storm_at = 0;
    return;
  }
  if (!greeted && pl.m.y > CM(1130) && is_outside()){
    greeted = 1;
    storm_wait = 70;
  }
  if (--storm_wait <= 0){
    storm_wait = 560 + fx_random(&rain_chance, 900);
    storm_strikes();
  }
}

/* Current lightning flash intensity (0..16), or 0 between strikes. */
static int storm_light(void){ return storm_at && storm_at < FLASH ? flash[storm_at] : 0; }

/* Draw the jagged distant lightning bolt as paired wide glow and bright core strokes during peak flash. */
static void bolt_draw(struct Frame* f){
  if (!storm_at || storm_at > 12 || !bolt_seen || storm_light() < 9) return;
  for (int k = 0; k < 18 && f->strokes < STROKES_MAX; ++k){
    struct Stroke* s = &f->stroke[f->strokes++];
    int i = k / 2;
    s->x0 = bolt[i * 3];
    s->y0 = bolt[i * 3 + 1];
    s->z0 = bolt[i * 3 + 2];
    s->x1 = bolt[i * 3 + 3];
    s->y1 = bolt[i * 3 + 4];
    s->z1 = bolt[i * 3 + 5];
    s->size = k & 1 ? 1100 : 230;
    s->colour = k & 1 ? 0x533 : 0xFEE;
    s->over = 0;
  }
}

/* ---- The staff in the corner ---- */

#define CUP_STROKE 50                /* ticks a stroke */
#define CUP_STANDS 260               /* how long it is seen */
#define CUP_AGAIN 420
static int cup;                      /* ticks since it began to be written */
static int head[3];                  /* of the staff */
static int light_staff;

/* A place that home.py has marked. */
static int marked(char* name, int* at){
  int t = thing_named(name);
  if (t < 0) return 0;
  at[0] = FROM_UNITS(thing_at(t)->x);
  at[1] = FROM_UNITS(thing_at(t)->y);
  at[2] = FROM_UNITS(thing_at(t)->z) + CM(thing_at(t)->p[0]);
  return 1;
}

/* Mark a named Home goal thing completed so HELLO advances to the next landmark. */
static void goal_done(char* name){
  int t = thing_named(name);
  if (t >= 0 && items[t].state != 1) thing_state(t, 1);
}

/* Grant the staff and WAKE sign, hide the corner prop, and bring up the outdoor music layer. */
static void staff_taken(void){
  st.flags |= SAVED_STAFF;
  region_own()[OWN_TAKEN] = 1;
  st.known |= 1 << (SIGN_WAKE >> 1);
  piece_show(region_piece("Staff"), 0);
  bright(light_staff, 0);
  audio_moment(MOMENT_RING, 0);
  flare(head[0], head[1], head[2], M(6), 60, 420, 210, 70, pl.zone);
  spark_burst(head[0], head[1], head[2], 0x5E3, 30, 2600, 4);
  goal_done("ToStaff");
  audio_layers(3);
}

/* Pulse the corner staff light, sound WAKE strokes periodically, and pick up the staff when approached. */
static void staff_tick(void){
  if (st.flags & SAVED_STAFF) return;
  cup += 1;
  if (cup > CUP_AGAIN) cup = 1;
  for (int k = 0; k < 3; ++k) if (cup == 45 + k * CUP_STROKE) audio_stroke(WHO_STAFF, g_sign[SIGN_WAKE].stroke[k]);
  int now = cup < 45 ? 5 : cup < CUP_STANDS ? fx_min(5 + (cup - 45) / 9, 16) : fx_max(16 - (cup - CUP_STANDS) / 6, 5);
  bright(light_staff, now - ((g_ticks >> 3) & 1));
  hum_at(HUM_CRYSTAL, head[0], head[1], head[2], 65);
  if (fx_near_hypot(pl.m.x - head[0], pl.m.y - head[1]) < CM(150)) staff_taken();
}

/* Draw the corner staff crystal glow and the floating WAKE sign traced in the air beside it. */
static void staff_draw(struct Frame* f){
  if (st.flags & SAVED_STAFF) return;
  glow_add(f, head[0], head[1], head[2], 46, dimmed_colour(0x5C2, 9 + (fx_sin(g_ticks * 500) >> 12)), GLOW_ROUND, 0);
  if (cup < 45 || cup > CUP_STANDS + 60) return;
  int at[3];
  /* In the air before the corner, as high as a face. */
  at[0] = head[0] + CM(80);
  at[1] = head[1] + CM(76);
  at[2] = head[2] - CM(14);
  int k = cup < CUP_STANDS ? 16 : 16 - (cup - CUP_STANDS) * 16 / 60;
  sign_draw(f, SIGN_WAKE, at, g_eye_right, g_eye_up, CM(52), (cup - 45) * 256 / CUP_STROKE, dimmed_colour(g_sign[SIGN_WAKE].colour, k), 0);
}

/* ---- The door ---- */

#define ARCH_STROKE 34
#define ARCH_AGAIN 330
static int arch;                     /* ticks since the staff began to write before the door */
static int door;                     /* its thing */

static void door_tick(void){
  g_hint_sign = -1;
  if (door < 0 || items[door].state == 1 || !(st.flags & SAVED_STAFF)) return;
  int near = fx_near_hypot(pl.m.x - CM(75), pl.m.y - CM(1020)) < CM(380) && pl.m.y > CM(200) && pl.m.y < CM(1020);
  if (!near && !arch) return;
  if (g_staff.writing || g_staff.loaded[0] == SIGN_OPEN){
    /* It is being done. */
    arch = 0;
    g_hint_sign = SIGN_OPEN;
    return;
  }
  arch += 1;
  for (int k = 0; k < 3; ++k) if (arch == 20 + k * ARCH_STROKE) audio_stroke(WHO_STAFF, g_sign[SIGN_OPEN].stroke[k]);
  if (arch >= 20) g_hint_sign = SIGN_OPEN;
  if (arch >= 20 + 3 * ARCH_STROKE){
    if (!sign_known(SIGN_OPEN)) sign_meet(SIGN_OPEN);
    hud_hint(HINT_WRITE);
  }
  if (arch > ARCH_AGAIN) arch = near ? 1 : 0;
}

/* Draw the floating OPEN sign in front of the house door while teaching the player to write it. */
static void door_draw(struct Frame* f){
  int at[3];
  int right[3];
  int up[3];
  if (arch < 20) return;
  at[0] = CM(75);
  at[1] = CM(930);
  at[2] = CM(140);
  right[0] = 16384;
  right[1] = 0;
  right[2] = 0;
  up[0] = 0;
  up[1] = 0;
  up[2] = 16384;
  int k = arch < ARCH_AGAIN - 60 ? 16 : fx_max(16 - (arch - ARCH_AGAIN + 60) * 16 / 60, 0);
  sign_draw(f, SIGN_OPEN, at, right, up, CM(48), (arch - 20) * 256 / ARCH_STROKE, dimmed_colour(g_sign[SIGN_OPEN].colour, k), 0);
  glim_add(f, at[0], at[1] - CM(30), at[2], M(4), 200 * k / 16, 150 * k / 16, 30 * k / 16, pl.zone);
}

/* ---- The grave ---- */

static int light_grave;
static int called;                   /* ticks since somebody called there */

static void grave_tick(void){
  int now = 13 + (fx_sin(g_ticks * 300) >> 13);
  if (called){
    called += 1;
    /* It goes out, and comes back twice, high and then a little lower. */
    now = called < 60 ? fx_max(16 - called / 3, 1) : called < 150 ? 1 : called < 172 ? 16 : called < 190 ? 4 : called < 225 ? 12 : 5 + (called - 225) / 12;
    if (called == 150) audio_call(CALL_GOODBYE_FAR, 150);
    if (called > 340) called = 0;
  }
  bright(light_grave, fx_clamp(now, 0, 16));
}

/* ---- The neighbours ---- */

/* Four front doors. Nobody opens at night, and nobody says a word: whoever still has a light
 * puts it out. One stands at the window and looks down the lane until the player comes near. */
#define NEIGHBOURS 4
#define WATCHER 3
#define DARK_FOR 2700                /* ticks without a light */
#define STARTLED 45                  /* ticks between the knock and the dark */
static char* door_name[NEIGHBOURS] = {"Door0", "Door1", "Door2", "Door3"};
static char* lit_name[NEIGHBOURS] = {"Lit0", "Lit1", "Lit2", "Lit3"};
static char* dark_name[NEIGHBOURS] = {"Dark0", "Dark1", "Dark2", "Dark3"};
static char* window_name[NEIGHBOURS] = {"Window0", "Window1", "Window2", "Window3"};
static int window_lit[NEIGHBOURS];   /* the pieces, -1 for none */
static int window_dark[NEIGHBOURS];
static int window_drawn;
static int window_light[NEIGHBOURS]; /* styles */
static int hush[NEIGHBOURS];         /* ticks until the light comes back, with those before it goes */
static int drawn;                    /* the curtain is */

static void windows_begin(void){
  for (int n = 0; n < NEIGHBOURS; ++n){
    window_lit[n] = region_piece(lit_name[n]);
    window_dark[n] = region_piece(dark_name[n]);
    window_light[n] = style_of(window_name[n]);
    hush[n] = 0;
    bright(window_light[n], 16);
  }
  window_drawn = region_piece("Drawn3");
  drawn = 0;
}

/* Sync neighbour window n's lit, dark, and drawn-curtain pieces and light style with hush/drawn state. */
static void window_shows(int n){
  int out = hush[n] && hush[n] <= DARK_FOR;
  int cloth = n == WATCHER && drawn;
  if (window_lit[n] < 0) return;
  piece_show(window_lit[n], !out && !cloth);
  piece_show(window_dark[n], out);
  if (n == WATCHER) piece_show(window_drawn, !out && cloth);
  bright(window_light[n], out ? 0 : cloth ? 6 : 16);
}

/* Count down startled neighbour blackouts and pull the watcher's curtain when the player walks up the lane. */
static void windows_tick(void){
  for (int n = 0; n < NEIGHBOURS; ++n){
    if (!hush[n]) continue;
    hush[n] -= 1;
    if (hush[n] == DARK_FOR){
      int at[3];
      if (window_lit[n] >= 0 && marked(door_name[n], at)) sound_at(SFX_DARK_OUT, at[0], at[1], at[2], 120);
      window_shows(n);
    } else if (!hush[n]) window_shows(n);
  }
  if (!drawn && !hush[WATCHER] && pl.m.y > M(12) && fx_near_hypot(pl.m.x - CM(-360), pl.m.y - CM(3040)) < CM(850)){
    drawn = 1;
    sound_at(SFX_GOWN_CLOTH, CM(-340), CM(3040), CM(420), 190);
    window_shows(WATCHER);
  }
}

/* A sign at a front door, or a call before it. */
static int knock(int sign, int x, int y, int z){
  int call = sign >= SIGN_HELLO;
  int at[3];
  for (int n = 0; n < NEIGHBOURS; ++n){
    if (!marked(door_name[n], at) || fx_near_hypot(at[0] - x, at[1] - y) > (call ? M(4) : CM(150)) || fx_abs(at[2] - z) > M(2)) continue;
    if (!call){
      if (sign != SIGN_OPEN && sign != SIGN_PUSH && sign != SIGN_PULL) return 0;
      sound_at(SFX_LID_SHUT, at[0], at[1], at[2], 200);
      sound_at(SFX_CHAIN, at[0], at[1], at[2], 90);
      dust_burst(x, y, z, 0x567, 6, 1400);
    }
    if (!hush[n]) hush[n] = DARK_FOR + STARTLED;
    return 1;
  }
  return 0;
}

/* ---- The gate, the wheel, the cage ---- */

#define CAGE_X M(-2)
#define CAGE_Y M(88)
#define BARS 614                     /* units: how far the bars come down, 2.4 m */
#define SEEN CM(260)                 /* so far down one still sees where one was */
static int piece_cage;
static int piece_gate;
static int piece_rope;
static int piece_wheel;
static int light_cage;
static int ride;                     /* ticks since the bars came down */
static int sunk;                     /* 16.16 m */
static int wheel;                    /* its angle */

static void wheel_turn(int angle){
  if (piece_wheel < 0) return;
  g_piece[piece_wheel].how = PIECE_TIPPED;
  g_piece[piece_wheel].yaw = ANGLE_QUARTER;
  g_piece[piece_wheel].tip = angle & ANGLE_MASK;
}

/* Rock the headwheel in the wind, close the cage gate once boarded, and lower the cage into the shaft. */
static void cage_tick(void){
  int in = fx_abs(pl.m.x - CAGE_X) < CM(95) && fx_abs(pl.m.y - CAGE_Y) < CM(95) && pl.m.z > M(8) - CM(20);
  bright(light_cage, 12 + (g_ticks / 5 % 3) + (g_ticks % 41 < 4 ? -5 : 0));
  if (!ride){
    /* The wind moves the wheel a little, and it creaks. */
    wheel_turn(wheel + (fx_sin(g_ticks * 160) >> 5));
    if (g_ticks % 512 == 300 && is_outside()) sound_at(SFX_CHAIN, CAGE_X, CAGE_Y, M(20), 120);
    if (in && pl.m.ground){
      ride = 1;
      goal_done("ToCage");
      audio_effect(SFX_DOOR_IRON_CLOSE, 200);
    }
    return;
  }
  ride += 1;
  if (ride < 30) piece_shift(piece_gate, 0, 0, -BARS * ride / 30);
  if (ride == 30) audio_effect(SFX_LIFT_START, 230);
  if (ride > 70){
    int speed = fx_min((ride - 70) * 60, 3600);
    sunk += speed;
    wheel += speed >> 3;
    wheel_turn(wheel);
    piece_shift(piece_cage, 0, 0, -(sunk >> 8));
    piece_shift(piece_rope, 0, 0, -(sunk >> 8));
    piece_shift(piece_gate, 0, 0, -BARS - (sunk >> 8));
    hum_at(HUM_WHEEL, pl.m.x, pl.m.y, pl.m.z, 200);
    if (sunk > SEEN) game_travel(REGION_SHAFT, 0);
  }
}

/* ---- What one hears and what shines ---- */

static void lamps_draw(struct Frame* f){
  int name = -1;
  for (int i = 0; i < g_region.head->nthing && i < THINGS_MAX; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->kind != THING_LIGHT) continue;
    if (name < 0 && named(t->name, "Green")) name = t->name;
    if (name < 0 || t->name != name) continue;
    int x = FROM_UNITS(t->x);
    int y = FROM_UNITS(t->y);
    int z = FROM_UNITS(t->z) + CM(t->p[0]);
    int blink = 13 + (fx_sin(g_ticks * 230 + i * 9000) >> 13);
    glow_add(f, x, y, z, 26, 0x9F8, GLOW_ROUND, 0);
    glow_add(f, x, y, z, 170, dimmed_colour(0x362, blink), GLOW_ROUND, 0);
  }
}

/* Update continuous rain and indoor hearth hum levels based on whether the player or door is open to the night. */
static void sounds(void){
  int out = is_outside();
  int open = door >= 0 && items[door].state == 1;
  hum_at(HUM_RAIN, pl.m.x, pl.m.y, pl.m.z, out ? 225 : open ? 115 : 55);
  if (!out) hum_at(HUM_FIRE, CM(480), M(6), CM(60), 46);
}

/* ---- What realm.c calls ---- */

void home_begin(void){
  if (ending_morning()){
    ending_begin();
    return;
  }
  light_storm = style_of("Storm");
  light_window = style_of("Flash");
  light_staff = style_of("Staff");
  light_grave = style_of("GraveLight");
  light_cage = style_of("CageLight");
  piece_cage = region_piece("Cage");
  piece_gate = region_piece("CageGate");
  piece_rope = region_piece("Rope");
  piece_wheel = region_piece("HeadWheel");
  door = thing_named("HouseDoor");
  bright(light_storm, 0);
  bright(light_window, 0);
  bright(light_staff, st.flags & SAVED_STAFF ? 0 : 5);
  if (!marked("StaffHead", head)) head[0] = head[1] = head[2] = 0;
  if (st.flags & SAVED_STAFF) piece_show(region_piece("Staff"), 0);
  storm_wait = 420;
  greeted = 0;
  storm_at = 0;
  cup = 0;
  arch = 0;
  ride = 0;
  sunk = 0;
  called = 0;
  windows_begin();
  for (int i = 0; i < DROPS; ++i) drop_new(&drop[i * 3], 1);
  audio_layers(st.flags & SAVED_STAFF ? 3 : 1);
}

void home_tick(void){
  if (ending_morning()){
    ending_tick();
    return;
  }
  rain_tick();
  storm_tick();
  staff_tick();
  door_tick();
  grave_tick();
  windows_tick();
  cage_tick();
  sounds();
}

void home_draw(struct Frame* f){
  if (ending_morning()){
    ending_draw(f);
    return;
  }
  int light = storm_light();
  f->scene.sky = 470 + light * 32;
  rain_draw(f, light);
  bolt_draw(f);
  lamps_draw(f);
  staff_draw(f);
  door_draw(f);
}

int home_sign(int sign, int x, int y, int z){
  int at[3];
  if (ending_morning()) return ending_sign(sign, x, y, z);
  if (sign == SIGN_HELLO && marked("Grave", at) && fx_near_hypot(pl.m.x - at[0], pl.m.y - at[1]) < M(5) && !called){
    called = 1;
    region_own()[OWN_CALLED] = 1;
    return 1;
  }
  return knock(sign, x, y, z);
}

void home_signal(int name, int on){
  if (on && named(name, "DoorOpen")){
    arch = 0;
    goal_done("ToDoor");
  }
  if (on && named(name, "GateOpen")) goal_done("ToGate");
}

void home_beast(struct Beast* b, int what){
  (void)b;
  (void)what;
}
