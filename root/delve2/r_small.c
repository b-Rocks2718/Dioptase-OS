/* The small place: what happens only here (realm.h).
 *
 * A low passage; in the hollows beside it sits everybody the player was good to. At its end a
 * cave with a small bed, over which something is written that wants an answer. */
#include "realm.h"
#include "minds.h"
#include "figures.h"
#include "body.h"

/* ---- The passage ---- */

/* Its middle, as tools/regions/small.py has it. */
#define BENDS 7
static int bend_x[BENDS] = {0, 0, CM(-320), CM(-320), CM(240), CM(160), 0};
static int bend_y[BENDS] = {M(-45), CM(-3650), M(-29), CM(-2050), CM(-1360), CM(-820), CM(-320)};
static int length_to[BENDS];         /* how far each bend is from the beginning */

static void path_measure(void){
  length_to[0] = 0;
  for (int i = 1; i < BENDS; ++i) length_to[i] = length_to[i - 1] + fx_hypot(bend_x[i] - bend_x[i - 1], bend_y[i] - bend_y[i - 1]);
}

/* The place so far along the passage, and the way it goes there. */
static void path_at(int far, int* x, int* y, int* yaw){
  int i = 1;
  while (i < BENDS - 1 && far > length_to[i]) ++i;
  int part = fx_clamp(fx_div(far - length_to[i - 1], length_to[i] - length_to[i - 1]), 0, 65536);
  *x = bend_x[i - 1] + fx_mul(bend_x[i] - bend_x[i - 1], part);
  *y = bend_y[i - 1] + fx_mul(bend_y[i] - bend_y[i - 1], part);
  *yaw = fx_atan2(bend_y[i] - bend_y[i - 1], bend_x[i] - bend_x[i - 1]);
}

/* How far along it somebody is. */
static int path_of(int x, int y){
  int best = 0;
  int least = 0x7FFFFFFF;
  for (int far = 0; far <= length_to[BENDS - 1]; far += CM(60)){
    int px;
    int py;
    int yaw;
    path_at(far, &px, &py, &yaw);
    int d = fx_near_hypot(px - x, py - y);
    if (d < least){
      least = d;
      best = far;
    }
  }
  return best;
}

/* ---- Who sits there ---- */

#define SEATS 11
/* Configuration for one creature kind seated in the passage alcoves when spared along the journey. */
struct Seat {
  char kind;                         /* BEAST_* */
  char fig;
  char move;
  short scale;
  short up;                          /* cm over the floor */
  short many;
};
static struct Seat seat_of[SEATS] = {
  {BEAST_DOG, FIG_DOG, DOG_SIT, 256, 0, 1},
  {BEAST_PORRIDGE, FIG_PORRIDGE, PORRIDGE_CRUST, 200, 0, 1},
  {BEAST_FISH, FIG_FISH, FISH_SWIM, 130, 45, 2},
  {BEAST_BIRD, FIG_BIRD, BIRD_FOLD, 210, 3, 3},
  {BEAST_SOLDIER, FIG_SOLDIER, SOLDIER_SALUTE, 190, 0, 1},
  {BEAST_MOON, FIG_MOON, MOON_DREAM, 150, 62, 1},
  {BEAST_TREE, FIG_TREE, TREE_WAVE, 46, 0, 1},
  {BEAST_HORSE, FIG_HORSE, HORSE_STAND, 170, 0, 1},
  {BEAST_ANSWERER, FIG_ANSWERER, ANSWERER_PRAY, 210, 0, 1},
  {BEAST_GUEST, FIG_GUEST, GUEST_SIT_CUP, 210, 0, 1},
  {BEAST_GOWN, FIG_GOWN, GOWN_ROCK, 190, 0, 1},
};
static int seat_x[SEATS];
static int seat_y[SEATS];
static int seat_yaw[SEATS];
static int seat_light[SEATS];
static int seat_level[SEATS];

/* Format `word` followed by decimal `n` (0..99) into `to` for looking up numbered alcove things and lights. */
static void word_number(char* to, char* word, int n){
  while (*word) *to++ = *word++;
  if (n >= 10) *to++ = (char)('0' + n / 10);
  *to++ = (char)('0' + n % 10);
  *to = 0;
}

/* Return 1 if the player calmed creature kind k so it sits in its passage alcove. */
static int sits(int k){ return st.kind >> seat_of[k].kind & 1; }

/* Locate the eleven alcove seat marks and lights and set their initial dim brightness. */
static void seats_begin(void){
  char name[24];
  for (int k = 0; k < SEATS; ++k){
    word_number(name, "Seat_", k);
    int t = thing_named(name);
    word_number(name, "SeatLight_", k);
    int l = region_light(name);
    seat_light[k] = l < 0 ? -1 : g_region.lights[l].style;
    seat_level[k] = sits(k) ? 9 : 0;
    if (t < 0) continue;
    seat_x[k] = FROM_UNITS(thing_at(t)->x);
    seat_y[k] = FROM_UNITS(thing_at(t)->y);
    seat_yaw[k] = thing_at(t)->yaw << 4;
  }
}

static int hush;                     /* 1: they have lain down, their light goes out */

static void seats_tick(void){
  for (int k = 0; k < SEATS; ++k){
    if (seat_light[k] < 0) continue;
    int near = fx_near_hypot(pl.m.x - seat_x[k], pl.m.y - seat_y[k]) < CM(520);
    int want = hush ? 0 : sits(k) ? near ? 16 : 9 : 1;
    if (g_ticks % 9 == k % 9) seat_level[k] = fx_toward(seat_level[k], want, 1);
    g_style[seat_light[k]] = (unsigned char)seat_level[k];
  }
}

/* Draw calmed creatures seated in nearby passage alcoves, circling fish and fanning grouped birds. */
static void seats_draw(struct Frame* f){
  for (int k = 0; k < SEATS; ++k){
    struct Seat* s = &seat_of[k];
    if (!sits(k) || fx_near_hypot(pl.m.x - seat_x[k], pl.m.y - seat_y[k]) > M(16)) continue;
    for (int i = 0; i < s->many; ++i){
      int x = seat_x[k];
      int y = seat_y[k];
      int yaw = seat_yaw[k];
      int at = g_ticks + i * 40;
      if (s->kind == BEAST_FISH){
        /* Round and round, in what little water there is. */
        int a = g_ticks * 170 + i * ANGLE_HALF;
        x += BYDIR(CM(34), fx_cos(a));
        y += BYDIR(CM(34), fx_sin(a));
        yaw = a + ANGLE_QUARTER;
      } else if (s->many > 1){
        x += BYDIR(CM(38) * (i - 1), -fx_sin(yaw));
        y += BYDIR(CM(38) * (i - 1), fx_cos(yaw));
        yaw += (i - 1) * 3000;
      }
      struct FigureDraw* d = draw_figure(f, s->fig, s->move, at, x, y, CM(s->up), yaw, pl.zone);
      if (d) d->scale = s->scale;
    }
  }
}

/* ---- The dog, who knows the way ---- */

static int dog_far;                  /* how far along the passage it is */
static int dog_x;
static int dog_y;
static int dog_yaw;
static int dog_move;
static int dog_at;                   /* ticks in this movement */
static int dog_home;                 /* 1: in the cave, 2: beside the bed */

static void dog_does(int move){
  if (dog_move == move) return;
  dog_move = move;
  dog_at = 0;
}

/* Guide the good dog ahead of the player along the low passage until it settles at the foot of the bed. */
static void dog_tick(void){
  if (!(st.flags & SAVED_DOG)) return;
  dog_at += 1;
  int end = length_to[BENDS - 1];
  if (!dog_home){
    int me = path_of(pl.m.x, pl.m.y);
    int want = fx_min(me + CM(360), end);
    if (pl.m.y > M(-3)) want = end;
    int gap = want - dog_far;
    if (gap > CM(40)){
      int speed = gap > M(2) ? 5600 : 3000;
      dog_far = fx_min(dog_far + speed, end);
      path_at(dog_far, &dog_x, &dog_y, &dog_yaw);
      dog_does(gap > M(2) ? GOODDOG_RUN : GOODDOG_WALK);
      if (g_ticks % 11 == 0) sound_at(SFX_DOG_CLAW, dog_x, dog_y, 0, 90);
    } else {
      /* It waits, and looks round. */
      dog_yaw = (dog_yaw + fx_clamp(fx_turn(dog_yaw, fx_atan2(pl.m.y - dog_y, pl.m.x - dog_x)), -1400, 1400)) & ANGLE_MASK;
      dog_does(GOODDOG_WAG);
    }
    if (dog_far >= end && pl.m.y > M(-6)) dog_home = 1;
  } else if (dog_home == 1){
    /* To the foot of the bed. */
    int tx = CM(78);
    int ty = CM(190);
    int far = fx_near_hypot(tx - dog_x, ty - dog_y);
    int a = fx_atan2(ty - dog_y, tx - dog_x);
    if (far > CM(12)){
      dog_yaw = a;
      dog_x += BYDIR(2400, fx_cos(a));
      dog_y += BYDIR(2400, fx_sin(a));
      dog_does(GOODDOG_WALK);
    } else {
      dog_home = 2;
      dog_yaw = ANGLE_QUARTER;
      dog_does(GOODDOG_SIT);
    }
  }
}

/* Draw the good dog in the passage or cave if the player saved it (SAVED_DOG). */
static void dog_draw(struct Frame* f){
  if (!(st.flags & SAVED_DOG)) return;
  draw_figure(f, FIG_GOODDOG, dog_move, dog_at, dog_x, dog_y, 0, dog_yaw, pl.zone);
}

/* ---- The cave ---- */

#define BED_Y M(3)
#define OVER_Y CM(236)               /* where it is written, over the foot of the bed */
#define OVER_Z CM(182)
#define WALKS 0
#define GIVES 1                      /* the crystal goes back to where it was */
#define ASKS 2                       /* something is written over the bed */
#define SILENT 3
#define SAME 4                       /* it has said the same as the player */
#define PLAYS 5
#define OVER 6
static int phase;
static int since;                    /* ticks in it */
static int answered;                 /* rounds of the evening game that are over */
static int remembered;               /* the evening game is being remembered */
static int music_start;              /* tick of the downbeat when playing without sound */
static int asked_at;                 /* ticks since it began to write */
static int flicker;                  /* the lantern for a moment: ticks, what it does */
static int flicker_how;
static int light_heart;
static int light_warm;
static int heart;                    /* levels, in 1/16 */
static int heart_to;
static int warm;
static int warm_to;
static int frame_at[3];              /* the empty lantern */
static int from_at[3];               /* where the crystal sets out */
static int first_tick;
static int memory;                   /* the thing whose scene shows the evening game */

/* Beat timing locked to MUSIC_END_GAME (900 ms/beat = 54 ticks/beat, 162 ticks/bar). */
#define GAME_BEAT 54
#define GAME_BAR 162

static char evening[4] = {SIGN_LIGHT, SIGN_OPEN, SIGN_WAKE, SIGN_HELLO};

/* Transition the cave finale state machine to `what`, resetting phase elapsed ticks and write progress. */
static void goes_to(int what){
  phase = what;
  since = 0;
  asked_at = 0;
}

/* What is written there, stroke by stroke; ticks a stroke, and how long it stands. */
static int writes(int sign, int stroke, int stands){
  int n = g_sign[sign].strokes;
  asked_at += 1;
  if (asked_at % stroke == 1 && asked_at / stroke < n) audio_stroke(WHO_DEEP, g_sign[sign].stroke[asked_at / stroke]);
  return asked_at > n * stroke + stands;
}

/* Draw a sign being traced over the foot of the bed with its fading glow and soft glim. */
static void draw_written(struct Frame* f, int sign, int stroke, int stands, int size, int side){
  int at[3];
  int right[3];
  int up[3];
  int n = g_sign[sign].strokes;
  int over = asked_at - n * stroke - stands + 50;
  int k = over > 0 ? fx_max(16 - over * 16 / 50, 0) : 16;
  if (!asked_at || !k) return;
  at[0] = side;
  at[1] = OVER_Y;
  at[2] = OVER_Z;
  right[0] = 16384;
  right[1] = 0;
  right[2] = 0;
  up[0] = 0;
  up[1] = -2400;
  up[2] = 16200;
  sign_draw(f, sign, at, right, up, size, asked_at * 256 / stroke, dimmed_colour(g_sign[sign].colour, k), 0);
  glim_add(f, side, OVER_Y - CM(30), OVER_Z, M(5), g_sign[sign].r * k >> 6, g_sign[sign].g * k >> 6, g_sign[sign].b * k >> 6, pl.zone);
}

/* Everything outside goes to sleep, one sound after the other, farther and farther away. */
static void far_sounds(void){
  if (phase != PLAYS || !answered) return;
  int t = since;
  if (answered == 1 && t < 200 && t % 32 == 8) audio_effect(SFX_DARK_OUT, 130 - t / 2);
  if (answered == 2){
    if (t == 10) audio_effect(SFX_DOOR_GREAT_CLOSE, 110);
    if (t == 95) audio_effect(SFX_DOOR_STONE_CLOSE, 80);
    if (t == 160) audio_effect(SFX_DOOR_WOOD_CLOSE, 60);
    if (t == 215) audio_effect(SFX_LID_SHUT, 40);
  }
  if (answered == 3){
    if (t == 10) audio_effect(SFX_BIGDOG_END, 80);
    if (t == 80) audio_effect(SFX_HORSE_END, 60);
    if (t == 150) audio_effect(SFX_GOWN_FALL, 60);
    if (t == 210) audio_effect(SFX_SUN_SET, 70);
  }
}

/* The player has said something here. Whatever it is, it is meant for this place. */
static void heard(int sign){
  if (phase == ASKS){
    if (sign == SIGN_SLEEP){
      audio_music(MUSIC_NONE);
      audio_room(ROOM_SILENT);
      for (int i = 0; i < HUM_COUNT; ++i) audio_hum(i, 0);
      goes_to(SILENT);
      return;
    }
    if (sign == SIGN_BEFORE && memory >= 0 && items[memory].state == 2 && !scene_running()){
      /* The other memory of this place; the time after that it is the first one again. */
      scene_begin(12, 0, CM(40), 0, ANGLE_QUARTER);
      items[memory].state = 0;
      return;
    }
    flicker = 1;
    flicker_how = sign;
    if (sign == SIGN_GOODBYE) asked_at = 0;
    if (sign == SIGN_WAKE) audio_effect(SFX_WAKE_RING, 200);
    if (sign == SIGN_DARK) audio_effect(SFX_DARK_OUT, 160);
    if (sign == SIGN_LIGHT) audio_effect(SFX_LIGHT_ON, 160);
    if (sign == SIGN_HELLO) audio_call(CALL_HELLO_ANSWER, 160);
    return;
  }
  if (phase == PLAYS && answered < 4 && asked_at > 4){
    if (sign != (evening[answered] ^ 1)) return;
    answered += 1;
    since = 0;
    asked_at = 0;
    audio_layers(1 << answered);
    heart_to = answered == 1 ? 9 * 16 : answered == 2 ? 6 * 16 : answered == 3 ? 3 * 16 : 0;
    warm_to = answered == 1 ? 9 * 16 : answered == 2 ? 8 * 16 : answered == 3 ? 5 * 16 : 2 * 16;
    if (answered == 3){
      hush = 1;
      if (dog_home == 2) dog_does(GOODDOG_LIE_DOWN);
    }
    if (answered == 4) goes_to(OVER);
  }
}

/* Signs that were set down on the floor are said, too. */
static void runes_heard(void){
  for (int i = 0; i < RUNES_MAX; ++i) if (runes[i].left && runes[i].by == BY_PLAYER && runes[i].wait == 44) heard(runes[i].sign);
}

/* Step the cave sequence: returning the crystal, WAKE, silent SLEEP, four-round evening game, lights, and exit. */
static void cave_tick(void){
  since += 1;
  if (scene_running() == 11) remembered = 1;
  else if (remembered && !scene_running()){
    remembered = 0;
    if (memory >= 0) items[memory].state = 2;
  }
  if (phase == WALKS){
    if (fx_near_hypot(pl.m.x, pl.m.y - BED_Y) < CM(330) && pl.m.y > M(-2)){
      goes_to(GIVES);
      player_eye(from_at);
      from_at[0] += BYDIR(CM(60), fx_cos(pl.yaw)) + BYDIR(CM(28), fx_sin(pl.yaw));
      from_at[1] += BYDIR(CM(60), fx_sin(pl.yaw)) - BYDIR(CM(28), fx_cos(pl.yaw));
      from_at[2] -= CM(26);
    }
  } else if (phase == GIVES){
    if (since == 50){
      g_staff.bare = 1;
      g_staff.loaded[0] = SIGN_NONE;
      g_staff.loaded[1] = SIGN_NONE;
      audio_effect(SFX_GLASS, 150);
    }
    if (since == 250){
      audio_effect(SFX_CRYSTAL_SETTLE, 235);
      audio_moment(MOMENT_FLAME, 0);
      audio_layers(3);
      heart_to = 256;
      spark_burst(frame_at[0], frame_at[1], frame_at[2] + CM(20), 0x5D4, 14, 1500, 3);
    }
    if (since > 900) goes_to(ASKS);
  } else if (phase == ASKS){
    if (writes(SIGN_WAKE, 62, 420)) asked_at = -240;
  } else if (phase == SILENT){
    /* True stillness before the deep answers in agreement: nothing may hum. */
    for (int i = 0; i < HUM_COUNT; ++i) audio_hum(i, 0);
    if (since == 330) asked_at = 0;
    if (since > 330){
      if (since == 332) audio_call(CALL_SLEEP_SAME, 230);
      if (writes(SIGN_SLEEP, 70, 260)) goes_to(SAME);
    }
  } else if (phase == SAME){
    if (since > 150){
      goes_to(PLAYS);
      answered = 0;
      audio_room(ROOM_SMALL_PLACE);
      music_start = g_ticks;
      audio_music(MUSIC_END_GAME);
      audio_layers(1);
    }
  } else if (phase == PLAYS){
    far_sounds();
    if (since > (answered ? 220 : 100)){
      /* Align each written question to bar 0/2 downbeats of MUSIC_END_GAME (54 ticks/beat, 162/bar). */
      if (asked_at <= 0){
        int mt = audio_music_time();
        if (mt < 0) mt = g_ticks - music_start;
        if (asked_at < 0) asked_at += 1;
        else if (mt % (GAME_BAR * 2) < 3) writes(evening[answered], GAME_BEAT, GAME_BAR * 2);
      } else if (writes(evening[answered], GAME_BEAT, GAME_BAR * 2)) asked_at = -GAME_BEAT;
    }
  } else if (phase == OVER){
    if (since == 260) warm_to = 6;
    if (since == 200) audio_layers(1 << 4);
    if (since == 520){
      g_fade_slow = 7;
      game_travel(REGION_SHAFT, 9);
    }
  }
  /* The lights go where they are going, slowly. */
  if (g_ticks % 2 == 0){
    heart = fx_toward(heart, heart_to, 1);
    warm = fx_toward(warm, warm_to, 1);
  }
  int h = heart >> 4;
  int w = warm >> 4;
  if (flicker){
    int k = flicker < 60 ? flicker / 6 : fx_max(20 - flicker / 6, 0);
    if (flicker_how == SIGN_DARK) h = fx_max(h - k * 2, 0);
    else if (flicker_how == SIGN_FIRE) w += k;
    else h += k / 2;
    if (++flicker > 130) flicker = 0;
  }
  if (h > 2 && phase > GIVES) h -= (g_ticks / 9 % 7 == 0);
  if (light_heart >= 0) g_style[light_heart] = (unsigned char)fx_clamp(h, 0, 16);
  if (light_warm >= 0) g_style[light_warm] = (unsigned char)fx_clamp(w, 0, 16);
  runes_heard();
}

/* The crystal on its way, and in the lantern. */
static void crystal_draw(struct Frame* f){
  int p[3];
  if (phase < GIVES || (phase == GIVES && since < 50)) return;
  int part = phase == GIVES ? fx_clamp((since - 50) * 65536 / 200, 0, 65536) : 65536;
  int soft = fx_mul(part, fx_mul(part, 196608 - 2 * part));
  for (int k = 0; k < 3; ++k) p[k] = from_at[k] + fx_mul(frame_at[k] - from_at[k], soft);
  p[2] += fx_mul(CM(34), fx_sin(part / 2) << 2);
  int k = phase == GIVES && since < 250 ? 16 : 3 + heart / 24;
  struct FigureDraw* d = draw_figure(f, FIG_CRYSTAL_SMALL, 0, 0, p[0], p[1], p[2], g_ticks * (part < 65536 ? 300 : 0), pl.zone);
  if (d){
    d->scale = 120;
    d->light = 0x1FE7F9FE;
  }
  glow_add(f, p[0], p[1], p[2] + CM(8), 16 + (part >> 10), dimmed_colour(0x4B3, k), GLOW_ROUND, 0);
  if (part < 65536) glim_add(f, p[0], p[1], p[2], M(6), 90, 300, 160, pl.zone);
}

/* ---- What realm.c calls ---- */

static void mark_at(char* name, int* at){
  int t = thing_named(name);
  if (t < 0) return;
  at[0] = FROM_UNITS(thing_at(t)->x);
  at[1] = FROM_UNITS(thing_at(t)->y);
  at[2] = FROM_UNITS(thing_at(t)->z);
}

/* Bind small-place lights, lantern frame, memory mark, passage path, alcove seats, and companion dog state. */
void small_begin(void){
  int l = region_light("Heart");
  light_heart = l < 0 ? -1 : g_region.lights[l].style;
  l = region_light("Warm");
  light_warm = l < 0 ? -1 : g_region.lights[l].style;
  mark_at("Frame", frame_at);
  path_measure();
  seats_begin();
  dog_far = CM(400);
  path_at(dog_far, &dog_x, &dog_y, &dog_yaw);
  dog_move = GOODDOG_SIT;
  dog_at = 0;
  dog_home = 0;
  hush = 0;
  answered = 0;
  flicker = 0;
  heart = heart_to = 0;
  warm = warm_to = 0;
  g_staff.bare = 0;
  first_tick = 1;
  remembered = 0;
  memory = thing_named("Game");
  goes_to(WALKS);
  audio_layers(1);
}

/* Force crouched posture on entry and advance alcove lights, companion dog, and cave sequence. */
void small_tick(void){
  if (first_tick){
    /* Nobody who is grown up can stand here. */
    first_tick = 0;
    pl.crouch = 1;
    pl.eye = EYE_CROUCHED;
  }
  seats_tick();
  dog_tick();
  cave_tick();
}

/* Draw alcove creatures, companion dog, returning crystal, deep's written signs, and the lingering SLEEP reply. */
void small_draw(struct Frame* f){
  seats_draw(f);
  dog_draw(f);
  crystal_draw(f);
  if (phase == ASKS) draw_written(f, SIGN_WAKE, 62, 420, CM(58), 0);
  else if (phase == SILENT && since > 330) draw_written(f, SIGN_SLEEP, 70, 260, CM(58), CM(66));
  else if (phase == PLAYS && answered < 4 && asked_at > 0) draw_written(f, evening[answered], GAME_BEAT, GAME_BAR * 2, CM(56), 0);
  if (phase == SILENT && since < 560){
    /* What the player has said hangs there all the while. */
    int at[3];
    int right[3];
    int up[3];
    at[0] = since < 330 ? 0 : -CM(66) * fx_min(since - 330, 40) / 40;
    at[1] = OVER_Y;
    at[2] = OVER_Z;
    right[0] = 16384;
    right[1] = 0;
    right[2] = 0;
    up[0] = 0;
    up[1] = -2400;
    up[2] = 16200;
    int k = since < 40 ? since * 16 / 40 : since > 500 ? (560 - since) * 16 / 60 : 16;
    sign_draw(f, SIGN_SLEEP, at, right, up, CM(58), 5 * 256, dimmed_colour(g_sign[SIGN_SLEEP].colour, k), 0);
  }
}

/* Forward any sign cast in the cave once the lantern is lit to heard(). */
int small_sign(int sign, int x, int y, int z){
  (void)x;
  (void)y;
  (void)z;
  if (phase < ASKS) return 0;
  heard(sign);
  return 1;
}

/* Forward any sign spoken to oneself in the cave once the lantern is lit to heard(). */
int small_self(int sign){
  if (phase < ASKS) return 0;
  heard(sign);
  return 1;
}

/* Unused realm signal hook for the small place (all transitions are driven by proximity and heard signs). */
void small_signal(int name, int on){
  (void)name;
  (void)on;
}
