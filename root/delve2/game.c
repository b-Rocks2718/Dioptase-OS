/* The course of things: beats and ticks, the slow time while one writes, dying and waking,
 * going from one region to the next, and the picture that comes of it all. */
#include "realm.h"
#include "nightmare.h"
#include "body.h"
#include "replay.h"
#include "plat.h"
#include "figure.h"
#include "ending.h"
#include "evening.h"
#include "life.h"

int g_visiting;
int g_ticks;
int g_beats;
unsigned g_seed = 1;
int g_quake;
int g_between = 65536;
int g_eye_right[3];
int g_eye_up[3];

/* The picture goes dark, something happens, it comes back. */
#define FADE 22
#define DO_NOTHING 0
#define DO_TRAVEL 1
#define DO_BACK 2                    /* out of the bottomless */
#define DO_WAKE 3
#define DO_FAINT 4
#define DO_END 5
int g_fade_to;
int g_fade_slow;
static int fade;                     /* 0 all there .. FADE black */
static int fading;                   /* 1 going dark, -1 coming back */
static int then;
static int to_region;
static int dream;                    /* beats since one fell asleep beside a bed, 0 awake */
static int dream_region;             /* the bed one is dreaming of */
static int dream_bed;
static int slept_at;                 /* actual bed thing, even in a different row */
#define ARENA 31                     /* beyond bed numbers 0..30 */
static int wake_number = -1;         /* number of the bed to wake up in; -1: st.bed */
static int to_thing;
static int waking;                   /* beats since the sign began to be written on the dark, 0 not */
#define WAKE_STROKE 34               /* beats a stroke of it */
#define WAKE_WHOLE (30 + WAKE_STROKE * 3 + 50)

/* Where one last stood safely. */
static int safe_x;
static int safe_y;
static int safe_z;
static int safe_yaw;
static int safe_over;

static int slow;                     /* 0 .. 255: how much the world holds its breath */
static int closer;                   /* 0 .. 256: how much one looks closely at something */
static int phase;                    /* beats since the last tick, in slow time */
static int left_over;                /* presses that the world has not seen yet */

/* Replay files begin in fresh processes on the host. Reset the clocks and
 * pending transitions before the next entry when several files share a process. */
void game_replay_reset(void){
  g_seed = 1;
  g_ticks = g_beats = g_quake = g_game_over = 0;
  g_fade_to = g_fade_slow = fade = fading = then = waking = dream = 0;
  safe_x = safe_y = safe_z = safe_yaw = safe_over = 0;
  slow = phase = closer = left_over = 0;
  wake_number = -1;
  g_between = 65536;
  fill_words((unsigned*)&pl, 0, sizeof(struct Player) / 4);
  fill_words((unsigned*)&g_staff, 0, sizeof(struct Staff) / 4);
  g_staff.loaded[0] = SIGN_NONE;
  g_staff.loaded[1] = SIGN_NONE;
}

int game_fading(void){ return fading > 0 || waking; }

/* Begin a screen fade-out that runs action `what` (DO_*) once completely dark. */
static void go_dark(int what){
  if (fading > 0 || waking) return;
  fading = 1;
  then = what;
}

/* A visit may place the player inside an exit. Travel would replace
 * the region whose list of stops the tour is still walking. */
void game_travel(int region, int thing){
  if (g_harder){ nightmare_end(0); return; }
  if (g_visiting || fading > 0 || waking) return;
  to_region = region;
  to_thing = thing;
  go_dark(DO_TRAVEL);
}

void game_fall(void){
  if (g_harder){ nightmare_end(0); return; }
  if (fading > 0 || waking) return;
  audio_effect(SFX_FALL_SHOCK, 120);
  go_dark(DO_BACK);
}

void game_faint(int region){
  if (g_harder){ nightmare_end(0); return; }
  if (fading > 0 || waking) return;
  to_region = region;
  go_dark(DO_FAINT);
}

void game_ends(void){ go_dark(DO_END); }

void game_die(void){ if (!pl.dead) pl.dead = 1; }

/* It is dark: do what was to be done. */
static void in_the_dark(void){
  if (then == DO_END){
    ending_over();
    fading = 0;
    fade = FADE;
    return;
  }
  if (then == DO_TRAVEL){
    hums_clear();
    int entry = -1;
    int from = st.region;
    /* Where one lay down last, for the time after the end. */
    st.spare[0] = from;
    st.spare[1] = st.bed;
    if (realm_enter(to_region, -1)) realm_enter(from, st.bed);
    entry = thing_of(THING_START, to_thing);
    if (entry >= 0){
      struct Thing* t = thing_at(entry);
      player_place(FROM_UNITS(t->x), FROM_UNITS(t->y), FROM_UNITS(t->z), t->yaw << 4);
    }
    st.bed = entry >= 0 ? entry : -1;
    save_write();
  } else if (then == DO_BACK){
    pl.flames -= 4;
    pl.m.vx = 0;
    pl.m.vy = 0;
    player_over(safe_over);
    pl.m.vz = 0;
    pl.m.x = pl.px = safe_x;
    pl.m.y = pl.py = safe_y;
    pl.m.z = safe_z;
    player_fit();
    pl.pz = pl.m.z;
    pl.yaw = safe_yaw;
    pl.safe = 60;
    if (pl.flames <= 0){
      pl.flames = 0;
      then = DO_WAKE;
    }
  }
  if (then == DO_FAINT){
    st.region = to_region;
    st.bed = -1;
  }
  if (then == DO_WAKE || then == DO_FAINT){
    /* Dark. Somebody writes. Silence carried hums so the wake call stands clean. */
    hums_clear();
    waking = 1;
    if (then == DO_WAKE) st.deaths += 1;
    fading = 0;
    fade = FADE;
    return;
  }
  safe_x = pl.m.x;
  safe_y = pl.m.y;
  safe_z = pl.m.z;
  safe_yaw = pl.yaw;
  safe_over = pl.over;
  fading = -1;
}

/* The sign on the dark is written; then one opens one's eyes in the last bed. */
static void wake_beat(void){
  waking += 1;
  if (waking == 30) audio_call(CALL_WAKE_BED, 230);
  if (waking == WAKE_WHOLE){
    sign_meet(SIGN_WAKE);
    realm_enter(st.region, wake_number >= 0 ? -2 - wake_number : st.bed);
    if (wake_number >= 0) st.bed = thing_of(THING_BED, wake_number);
    wake_number = -1;
    pl.flames = flames_most();
    pl.breath = breath_most();
    pl.eye = 40000;
    save_write();
    waking = 0;
    fading = -1;
    fade = FADE;
    safe_x = pl.m.x;
    safe_y = pl.m.y;
    safe_z = pl.m.z;
    safe_yaw = pl.yaw;
    safe_over = 0;
  }
}

/* Set up the progress that a recording needs before the first region is loaded. */
void game_prepare_new(void){
  /* Whoever begins once more after the end remembers what the signs are; what they are good for
   * they know anyway. */
  int again = save_read() == 0 && (st.flags & SAVED_END);
  save_new();
  if (again){
    st.flags = SAVED_END;
    st.known = 255;
  }
}

/* A normal new game takes the starting progress from the local slots. */
int game_new(void){
  game_prepare_new();
  return game_from_start();
}

/* The initial progress is already set, including any previously learned signs.
 * Playback can therefore start here without consulting either local save. */
int game_from_start(void){
  evening_stop();
  dream = 0;
  wake_number = -1;
  pl.flames = flames_most();
  pl.breath = breath_most();
  g_staff.loaded[0] = SIGN_NONE;
  g_staff.loaded[1] = SIGN_NONE;
  fading = -1;
  fade = FADE;
  waking = 0;
  if (realm_enter(REGION_HOME, -1)) return -1;
  safe_x = pl.m.x;
  safe_y = pl.m.y;
  safe_z = pl.m.z;
  return 0;
}

/* Resume a loaded save in its stored region and bed, restoring full flames, breath, and safe point. */
int game_go_on(void){
  evening_stop();
  dream = 0;
  wake_number = -1;
  g_staff.loaded[0] = SIGN_NONE;
  g_staff.loaded[1] = SIGN_NONE;
  fading = -1;
  fade = FADE;
  waking = 0;
  if (realm_enter(st.region, st.bed)) return -1;
  pl.flames = flames_most();
  pl.breath = breath_most();
  safe_x = pl.m.x;
  safe_y = pl.m.y;
  safe_z = pl.m.z;
  return 0;
}

/* ---- Asleep beside a bed: one dreams of the others ---- */

#define BEDS_WORD 2                  /* st.spare from here on: for each region the beds one has lain in, a bit for each number */

void bed_known(int number){ st.spare[BEDS_WORD + st.region] |= 1 << number; }
/* Bitmask of beds visited in `region`, stored in st.spare[BEDS_WORD + region]. */
static int beds_of(int region){ return st.spare[BEDS_WORD + region]; }

/* The next bed that there is from here, up or down in the numbers of a region; or -1. */
static int bed_next(int region, int from, int way){
  for (int n = from + way; n >= 0 && n < 31; n += way) if (beds_of(region) >> n & 1) return n;
  if (way > 0 && from < ARENA && nightmare_open(region)) return ARENA;
  return -1;
}

/* Freeze the original bed while exploring another row. */
static void dream_begin(int bed){
  dream = 1;
  dream_region = st.region;
  dream_bed = bed;
  audio_effect(SFX_SLEEP_HUSH, 200);
}

/* Up and down between the places, left and right between the beds of one. */
static void dream_beat(struct Input* in){
  int up = (in->pressed & (IN_FORWARD | IN_UP)) != 0;
  int down = (in->pressed & (IN_BACK | IN_DOWN)) != 0;
  int side = ((in->pressed & (IN_RIGHT | IN_EAST)) != 0) - ((in->pressed & (IN_LEFT | IN_WEST)) != 0);
  dream += 1;
  if (dream < 40) return;
  if (up || down) for (int r = dream_region + (down ? 1 : -1); r >= REGION_MINE && r <= REGION_HOUSE; r += down ? 1 : -1){
    if (!beds_of(r) && !nightmare_open(r)) continue;
    dream_region = r;
    dream_bed = bed_next(r, -1, 1);
    audio_effect(SFX_MENU_MOVE, 100);
    break;
  }
  if (side){
    int n = bed_next(dream_region, dream_bed, side);
    if (n >= 0){
      dream_bed = n;
      audio_effect(n == ARENA ? SFX_DREAM_CHOOSE : SFX_MENU_MOVE, n == ARENA ? 115 : 100);
    }
  }
  if (in->pressed & (IN_SEND | IN_JUMP)){
    if (dream_bed == ARENA){
      audio_effect(SFX_DREAM_CHOOSE, 195);
      dream = 0;
      nightmare_begin(dream_region, slept_at);
      slow = phase = closer = left_over = 0;
      fade = FADE;
      fading = -1;
      return;
    }
    st.region = dream_region;
    wake_number = dream_bed;
    dream = 0;
    waking = 1;
  } else if (in->pressed & (IN_WRITE | IN_SELF | IN_CROUCH | IN_BOOK)){
    dream = 0;
    pl.asleep = 0;
    fade = FADE;
    fading = -1;
  }
}

/* The five places under one another, and the cup beside every bed. */
static void dream_draw(struct Frame* f){
  static char* name[REGIONS] = {"", "", "Workings", "Halls", "Sea", "Wood", "House", ""};
  static short colour[REGIONS] = {0, 0, 0x4AF, 0x9DF, 0xBC3, 0xE69, 0x56E, 0};
  int right[3];
  int up[3];
  right[0] = 0;
  right[1] = -16384;
  right[2] = 0;
  up[0] = 0;
  up[1] = 0;
  up[2] = 16384;
  f->scene.cam.zone = -1;
  int come = fx_min(dream / 3, 16);
  int trials = 0;
  for (int r = REGION_MINE; r <= REGION_WOOD; ++r) if (nightmare_open(r)) trials = 1;
  for (int r = REGION_MINE; r <= REGION_HOUSE; ++r){
    int row = trials ? 26 + (r - REGION_MINE) * 47 : 50 + (r - REGION_MINE) * 34;
    if (!beds_of(r) && !nightmare_open(r)) continue;
    hud_text(f, 42, row + 4, name[r], fx_max(16 - come, r == dream_region ? 0 : 9));
    int column = trials ? 118 : 136;
    for (int n = 0; n < 31; ++n){
      int at[3];
      if (!(beds_of(r) >> n & 1)) continue;
      int here = r == dream_region && n == dream_bed;
      at[0] = 65536;
      at[1] = (160 - column) * 345;
      at[2] = (118 - row) * 345;
      sign_draw(f, SIGN_WAKE, at, right, up, here ? 3400 : 2300, here ? (dream * 14) % 1100 + 256 : 5 * 256, dimmed_colour(colour[r], here ? come : come * 6 / 16), 2);
      column += trials ? 23 : 28;
    }
    if (nightmare_open(r)) nightmare_icon(f, r, 287, row, r == dream_region && dream_bed == ARENA, come);
  }
}

void player_sleeps(void){
  if (g_harder){ nightmare_end(0); return; }
  /* Beside a bed, and there is another one to dream of? */
  for (int i = 0; i < g_region.head->nthing && i < THINGS_MAX; ++i){
    struct Thing* t = thing_at(i);
    if (t->kind != THING_BED || fx_near_hypot(items[i].x - pl.m.x, items[i].y - pl.m.y) > CM(280) || fx_abs(items[i].z - pl.m.z) > M(2)) continue;
    int others = 0;
    for (int r = REGION_MINE; r <= REGION_HOUSE; ++r) others += bed_next(r, r == st.region ? t->p[0] : -1, 1) >= 0 || (r == st.region && bed_next(r, t->p[0], -1) >= 0);
    if (!others) break;
    g_staff.loaded[0] = SIGN_NONE;
    g_staff.loaded[1] = SIGN_NONE;
    slept_at = i;
    dream_begin(t->p[0]);
    return;
  }
  pl.asleep = 360;
  g_staff.loaded[0] = SIGN_NONE;
  g_staff.loaded[1] = SIGN_NONE;
}

/* ---- Sound ---- */

int g_sound_at[3];
int g_sound_has;

void sound_at(int effect, int x, int y, int z, int loud){
  int far = fx_near_hypot(fx_near_hypot(x - pl.m.x, y - pl.m.y), z - pl.m.z) >> 14;       /* quarter metres */
  if (far > 150) return;
  /* In a dream the great creature's voice and blow cues feel nearer than they should. */
  if (g_harder) far /= 3;
  g_sound_at[0] = x;
  g_sound_at[1] = y;
  g_sound_at[2] = z;
  g_sound_has = 1;
  audio_effect(effect, loud * (150 - far) / 150 * (150 - far) / 150);
  g_sound_has = 0;
}

static int hums[HUM_COUNT];
static int hum_sent[HUM_COUNT];
static int hum_x[HUM_COUNT];
static int hum_y[HUM_COUNT];
static int hum_z[HUM_COUNT];

void hum_at(int hum, int x, int y, int z, int loud){
  int far = fx_near_hypot(fx_near_hypot(x - pl.m.x, y - pl.m.y), z - pl.m.z) >> 14;
  if (far > 90) return;
  int level = loud * (90 - far) / 90 * (90 - far) / 90;
  if (level > hums[hum]){
    hums[hum] = level;
    hum_x[hum] = x;
    hum_y[hum] = y;
    hum_z[hum] = z;
  }
}

/* Silence every continuous hum and slow-time bend on menus, wakes, or region changes. */
void hums_clear(void){
  for (int i = 0; i < HUM_COUNT; ++i){
    hums[i] = 0;
    hum_sent[i] = 0;
    audio_hum(i, 0);
  }
  audio_slow(0);
}

/* Publish peak proximity hum levels to the sound process every four beats, then clear the accumulators. */
static void hums_send(void){
  if (g_beats % 4) return;
  for (int i = 0; i < HUM_COUNT; ++i){
    if (i == HUM_CLOCK && life_clock_hushed()) hums[i] = 0;
    if (hums[i] != hum_sent[i]){
      if (hums[i] > 0){
        g_sound_at[0] = hum_x[i];
        g_sound_at[1] = hum_y[i];
        g_sound_at[2] = hum_z[i];
        g_sound_has = 1;
      }
      audio_hum(i, hums[i]);
      g_sound_has = 0;
    }
    hum_sent[i] = hums[i];
    hums[i] = 0;
  }
}

/* ---- Beats ---- */

static int in_rock;                  /* eighths of ticks for which the player has been in no zone at all */

/* The world moves on by one tick. */
static void tick(struct Input* in){
  g_ticks += 1;
  st.ticks += 1;
  fx_rand(&g_seed);
  player_tick(in);
  if (g_stop) g_stop -= 1;
  else {
    things_tick();
    loose_tick();
    beasts_tick();
    shots_tick();
  }
  runes_tick();
  ways_tick();
  realm_tick();
  scene_tick();
  sparks_tick();
  life_tick();
  if (g_quake) g_quake -= 1;
  if (pl.m.ground && pl.m.on == HIT_WORLD && !pl.dead && !fading && g_ticks % 20 == 0 && !pl.wet &&
      region_zone(pl.px, pl.py, player_z(CM(50)), pl.zone, 0) >= 0){
    safe_x = pl.px;
    safe_y = pl.py;
    safe_z = pl.pz;
    safe_yaw = pl.yaw;
    safe_over = pl.over;
  }
  if (!pl.dead && !fading && st.region != REGION_SHAFT &&
      (pl.m.z < M(-150) || pl.m.z > M(200) || (pl.air > 240 && region_zone(pl.m.x, pl.m.y, player_z(CM(50)), pl.zone, 0) < 0)))
    game_fall();
  /* Nobody stays in the rock, however they came there. */
  if (g_ticks % 8 == 0) in_rock = !pl.dead && !fading && st.region != REGION_SHAFT && region_zone(pl.m.x, pl.m.y, player_z(CM(50)), pl.zone, 0) < 0 ? in_rock + 1 : 0;
  if (in_rock > 10){
    in_rock = 0;
    game_fall();
  }
  if (pl.dead == 80) go_dark(DO_WAKE);
}

/* Advance one 60 Hz frame: dream/wake/evening/fade modes, slow-time writing accumulator, and fixed-step world ticks. */
void game_beat(struct Input* in){
  g_beats += 1;
  if (g_harder && nightmare_done()){
    nightmare_wake();
    safe_x = pl.m.x;
    safe_y = pl.m.y;
    safe_z = pl.m.z;
    safe_yaw = pl.yaw;
    safe_over = 0;
    slow = phase = closer = left_over = 0;
    g_between = FIX_ONE;
    audio_slow(0);
    audio_effect(SFX_WAKE_RING, 180);
    fade = FADE;
    fading = -1;
    hums_send();
    return;
  }
  if (evening_active()){
    evening_beat(in);
    hums_send();
    return;
  }
  if (waking){
    /* Not the first time, which nobody shall miss; later a click or a jump is enough. */
    if (st.deaths && waking > 10 && waking < WAKE_WHOLE - 1 && in->pressed & (IN_SEND | IN_JUMP)) waking = WAKE_WHOLE - 1;
    wake_beat();
    hums_send();
    return;
  }
  if (dream){
    dream_beat(in);
    hums_send();
    return;
  }
  if (fading){
    if (!g_fade_slow || g_beats % g_fade_slow == 0) fade = fx_clamp(fade + fading, 0, FADE);
    if (fade == FADE && fading > 0) in_the_dark();
    else if (fade == 0 && fading < 0){
      fading = 0;
      g_fade_to = 0;
      g_fade_slow = 0;
    }
    if (waking) return;
    if (fading > 0 && then != DO_BACK){
      in->held = 0;
      in->pressed = 0;
    }
  }
  int writes = sign_beat(in);
  if (!g_staff.writing && !pl.dead){
    pl.yaw = (pl.yaw - in->turn * player_up()) & ANGLE_MASK;
    pl.pitch = fx_clamp(pl.pitch + in->look * player_up(), -15000, 15000);
  }
  hud_beat(in);
  slow = fx_toward(slow, writes ? 255 : 0, 32);
  closer = fx_toward(closer, in->held & IN_NEAR ? 256 : 0, 20);
  audio_slow(slow);
  left_over |= in->pressed;
  phase += 1;
  if (writes && phase < 3){
    g_between = phase * 21845;
    hums_send();
    return;
  }
  phase = 0;
  g_between = writes ? 21845 : 65536;
  int pressed = in->pressed;
  in->pressed = left_over;
  left_over = 0;
  tick(in);
  in->pressed = pressed;
  hums_send();
}

/* ---- The picture ---- */

/* Whether something of this size at a place can be in the picture that is being put together:
 * its zone was seen a moment ago, and it is not beside or behind the eye. */
static int in_picture(struct Frame* f, int x, int y, int z, int zone){
  struct Camera* c = &f->scene.cam;
  if (zone >= 0 && zone < 1024 && g_zone_seen[zone] < f->number - 2 && f->number > 3 && zone != c->zone) return 0;
  int dx = (x - c->x) >> 8;
  int dy = (y - c->y) >> 8;
  int dz = (z - c->z) >> 8;
  if (fx_abs(dx) + fx_abs(dy) + fx_abs(dz) < 2600) return 1;
  int cy = fx_cos(c->yaw);
  int sy = fx_sin(c->yaw);
  int cp = fx_cos(c->pitch);
  int level = (dx * cy + dy * sy) >> 14;
  int ahead = (level * cp + dz * fx_sin(c->pitch)) >> 14;
  int side = fx_abs((dy * cy - dx * sy) >> 14);
  return ahead > 0 && side < ahead + 900;
}

struct FigureDraw* draw_figure(struct Frame* f, int fig, int anim, int at, int x, int y, int z, int yaw, int zone){
  if (f->figures >= DRAWN_FIGURES || anim < 0) return 0;
  if (fig != FIG_STAFF && !in_picture(f, x, y, z, zone)) return 0;
  struct FigAnim* a = figure_anim(fig, anim);
  if (!a) return 0;
  struct FigureDraw* d = &f->figure[f->figures++];
  int ticks = fx_max(a->ticks, 1);
  int pose = at < 0 ? 0 : at / ticks;
  int part = at < 0 ? 0 : at % ticks;
  if (a->flags & ANIM_LOOP){
    pose %= a->count;
    d->pose2 = (short)(a->frame + (pose + 1) % a->count);
  } else {
    if (pose >= a->count - 1){
      pose = a->count - 1;
      part = 0;
    }
    d->pose2 = (short)(a->frame + fx_min(pose + 1, a->count - 1));
  }
  d->fig = (short)fig;
  d->pose = (short)(a->frame + pose);
  d->mix = (short)(part * 256 / ticks);
  d->x = x;
  d->y = y;
  d->z = z;
  d->yaw = yaw;
  d->tip = 0;
  d->lean = 0;
  d->scale = 256;
  d->zone = (short)zone;
  d->light = draw_light_at(x, y, z, zone);
  d->look = LOOK_PLAIN;
  d->much = 0;
  d->burst = 0;
  d->tint = 0;
  return d;
}

/* The camera, between two ticks. */
static void camera(struct Frame* f){
  struct Camera* c = &f->scene.cam;
  int bob = pl.m.ground && fx_near_hypot(pl.m.vx, pl.m.vy) > 1200 ? fx_sin(pl.stride * 2 / 5) >> 4 : 0;
  int shake = g_quake ? fx_min(g_quake, 20) * 160 : 0;
  c->x = pl.px + fx_mul(pl.m.x - pl.px, g_between) + (shake ? (g_beats * 7919 & 255) * shake / 256 - shake / 2 : 0);
  c->y = pl.py + fx_mul(pl.m.y - pl.py, g_between);
  c->z = pl.pz + fx_mul(pl.m.z - pl.pz, g_between) + (pl.eye + pl.lag + bob) * player_up() + (shake ? (g_beats * 104729 & 255) * shake / 256 - shake / 2 : 0);
  c->yaw = pl.yaw;
  c->pitch = pl.pitch;
  c->roll = pl.roll + (pl.dead ? fx_min(pl.dead * 220, 11000) : pl.hurt ? fx_sin(pl.hurt * 1092) >> 4 : 0);
  c->focal = FOCAL + (g_staff.writing ? slow * 10 / 256 : 0) + FOCAL * closer / 200;
  c->zone = region_zone(c->x, c->y, c->z, pl.zone, 0);
  if (c->zone < 0) c->zone = pl.zone;
}

/* The light that one carries: weak and green from the staff, or as signs have made it. */
static void own_light(struct Frame* f){
  int flicker = (fx_sin(g_beats * 900) >> 9) + (fx_sin(g_beats * 1700) >> 10);
  struct Camera* c = &f->scene.cam;
  if (pl.unseen || g_staff.bare || !(st.flags & SAVED_STAFF)) return;
  if (pl.burning) glim_add(f, c->x, c->y, c->z - 30000, M(7), 330 + flicker, 160, 50, c->zone);
  if (pl.glow){
    int k = fx_min(pl.glow, 60);
    glim_add(f, c->x, c->y, c->z, M(13), (250 + flicker) * k / 60, 225 * k / 60, 170 * k / 60, c->zone);
  } else glim_add(f, c->x + BYDIR(20000, fx_cos(c->yaw)), c->y + BYDIR(20000, fx_sin(c->yaw)), c->z - 6000, CM(620), 60 + flicker, 118 + flicker, 84 + flicker, c->zone);
  if (g_staff.loaded[0] != SIGN_NONE){
    struct SignKind* s = &g_sign[g_staff.loaded[0]];
    glim_add(f, c->x + BYDIR(30000, fx_cos(c->yaw)), c->y + BYDIR(30000, fx_sin(c->yaw)), c->z, M(5), s->r / 2, s->g / 2, s->b / 2, c->zone);
  } else if (g_staff.writing && g_staff.count) glim_add(f, c->x + BYDIR(40000, fx_cos(c->yaw)), c->y + BYDIR(40000, fx_sin(c->yaw)), c->z, M(4), 80, 200, 130, c->zone);
}

/* The dark, and the sign that is written on it. */
static void draw_waking(struct Frame* f){
  int at[3];
  int right[3];
  int up[3];
  at[0] = 65536;
  at[1] = 0;
  at[2] = 3000;
  right[0] = 0;
  right[1] = -16384;
  right[2] = 0;
  up[0] = 0;
  up[1] = 0;
  up[2] = 16384;
  f->scene.cam.zone = -1;
  int shown = (waking - 30) * 256 / WAKE_STROKE;
  int k = waking > 30 + WAKE_STROKE * 3 + 10 ? fx_max(16 - (waking - 40 - WAKE_STROKE * 3) / 3, 2) : 16;
  if (waking > 30) sign_draw(f, SIGN_WAKE, at, right, up, 13000, fx_min(shown, 768), dimmed_colour(g_sign[SIGN_WAKE].colour, k), 2);
}

static int pictures;                 /* put together so far */

void game_draw(struct Frame* f){
  f->figures = 0;
  f->glows = 0;
  f->strokes = 0;
  f->flats = 0;
  f->tint_by = 0;
  f->scene.nglim = 0;
  f->number = ++pictures;
  f->scene.time = g_ticks;
  f->scene.fog = realm_fog();
  if (g_harder) f->scene.fog += 24;
  camera(f);
  /* Directions for what faces the eye. */
  int sp = fx_sin(f->scene.cam.pitch);
  g_eye_right[0] = fx_sin(f->scene.cam.yaw);
  g_eye_right[1] = -fx_cos(f->scene.cam.yaw);
  g_eye_right[2] = 0;
  g_eye_up[0] = -((fx_cos(f->scene.cam.yaw) * sp) >> 14);
  g_eye_up[1] = -((fx_sin(f->scene.cam.yaw) * sp) >> 14);
  g_eye_up[2] = fx_cos(f->scene.cam.pitch);
  for (int i = 0; i < STYLE_MAX; ++i) f->scene.style[i] = g_style[i];
  f->scene.style[STYLE_FIRE_A] = (unsigned char)(14 + ((g_ticks * 7 & 31) < 9) + (g_ticks / 7 % 3 == 0));
  f->scene.style[STYLE_FIRE_B] = (unsigned char)(13 + ((g_ticks * 5 & 31) < 14) * 2 + (g_ticks / 5 % 4 == 0));
  f->scene.style[STYLE_FIRE_C] = (unsigned char)(12 + (fx_sin(g_ticks * 500) + 16384) / 8192);
  for (int i = 0; i < 256; ++i) f->scene.shut[i] = g_shut[i];
  int pieces = fx_min(g_region.head->npiece, PIECES_MAX);
  for (int i = 0; i < pieces; ++i) f->scene.piece[i] = g_piece[i];
  f->fade = waking || dream > 30 ? 0 : dream ? fx_min(dream * 16 / 30, 16) : fade * 16 / FADE;
  f->fade_to = waking ? 0 : g_fade_to;
  if (waking){
    draw_waking(f);
    return;
  }
  if (dream > 30){
    dream_draw(f);
    return;
  }
  if (evening_active()){
    own_light(f);
    player_draw(f);
    writing_draw(f);
    sparks_draw(f);
    things_draw(f);
    evening_draw(f);
    return;
  }
  own_light(f);
  player_draw(f);
  writing_draw(f);
  sparks_draw(f);
  shots_draw(f);
  runes_draw(f);
  things_draw(f);
  loose_draw(f);
  beasts_draw(f);
  realm_draw(f);
  life_draw(f);
  scene_draw(f);
  hud_draw(f);
  if (pl.hurt > 12){
    f->tint = 0x00A;
    f->tint_by = (pl.hurt - 12) / 4;
  } else if (pl.unseen){
    f->tint = 0x201;
    f->tint_by = fx_min(pl.unseen / 8, 5);
  } else if (g_stop){
    f->tint = 0x887;
    f->tint_by = fx_min(g_stop / 8, 3);
  } else if (g_harder){
    f->tint = 0x713;
    f->tint_by = 3;
  } else if (pl.wet == 3){
    f->tint = 0x641;
    f->tint_by = 6;
  } else if (pl.skip){
    f->tint = 0x889;
    f->tint_by = 5;
  }
}
