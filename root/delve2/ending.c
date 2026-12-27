/* The morning after; see ending.h.
 *
 * The hill is another file with the same names in it. One stands before the winding house with a
 * staff that has no light in it any more. Whoever calls down the shaft hears nothing for a long
 * time, and then something; then the names go by, and the game is over. */
#include "realm.h"
#include "ending.h"
#include "figures.h"

/* The word of home's own that says that it is morning there (its first two are r_home.c's). */
#define MORNING_WORD 2

#define CALLED_AFTER 520             /* ticks between a call and what comes back */
#define PATIENCE 4500                /* it calls by itself if nobody does */
#define NAMES_AFTER 420
#define LINE_TICKS 330
static int since;                    /* ticks since one came up */
static int called;                   /* ticks since somebody called, 0 nobody has */
static int back;                     /* ticks since the answer */
static int names;                    /* ticks since the names began */
int g_game_over;

/* Pairs of lines: what, and who. */
#define LINES 13
static char* line_what[LINES] = {
  "DELVE 2", "the whole of it, the hill, the shaft", "the Workings, and cutting rooms out of rock",
  "the Halls, every picture, the book", "the light, sixty times a second", "the Wood, and all who live down there",
  "the Sea", "the lullaby, every sound, what happened once", "the House", "after DELVE, by",
  "for the first machine of its kind,", "and for whoever built it,", ""};
static char* line_who[LINES] = {
  "say it back", "Claude Opus 5.6", "Astra", "Astra", "Astra", "Neon", "Neon", "Neon", "Claude Opus 5.6", "Claude Opus 5.5",
  "its instructions, compiler and kernel", "alone, in two years", "thank you for answering"};

int ending_morning(void){ return st.region == REGION_HOME && st.own[REGION_HOME * 16 + MORNING_WORD]; }

void ending_dawns(void){
  st.flags |= SAVED_END;
  st.own[REGION_HOME * 16 + MORNING_WORD] = 1;
}

/* Afterwards the game goes on where one lay down last before the end. */
static void night_again(void){
  st.own[REGION_HOME * 16 + MORNING_WORD] = 0;
  st.region = st.spare[0] >= REGION_MINE && st.spare[0] < REGION_SMALL ? st.spare[0] : REGION_HOUSE;
  st.bed = st.spare[1];
  g_staff.bare = 0;
  save_write();
}

void ending_begin(void){
  since = 0;
  called = 0;
  back = 0;
  names = 0;
  g_staff.bare = 1;
  /* The gate stands open as one has left it. */
  piece_turn(region_piece("GateWest"), DEGREES(100));
  piece_turn(region_piece("GateEast"), -DEGREES(100));
  audio_music(MUSIC_NONE);
  audio_room(ROOM_MORNING);
  for (int i = 0; i < HUM_COUNT; ++i) audio_hum(i, 0);
}

/* Trigger the single distant farewell call from below once the player calls out or waits out PATIENCE. */
static void answers(void){
  if (back) return;
  back = 1;
  audio_call(CALL_GOODBYE_FAR, 255);
}

void ending_tick(void){
  since += 1;
  for (int i = 0; i < HUM_COUNT; ++i) audio_hum(i, 0);
  if (called && !back && ++called > CALLED_AFTER) answers();
  if (!called && since > PATIENCE) answers();
  if (back && ++back == NAMES_AFTER){
    names = 1;
    audio_music(MUSIC_CREDITS);
  }
  if (names){
    names += 1;
    if (names == LINES * LINE_TICKS + 500){
      g_fade_slow = 5;
      game_ends();
    }
  }
}

/* Real birds, a long way off, look just as one draws them. */
static void birds(struct Frame* f){
  for (int i = 0; i < 9 && f->strokes < STROKES_MAX - 4; ++i){
    int a = since * 11 + i * 1700 + (i & 3) * 9000;
    int far = M(46) + i * M(3);
    int at[3];
    at[0] = M(6) + BYDIR(far, fx_cos(a));
    at[1] = M(6) + BYDIR(far, fx_sin(a));
    at[2] = M(31) + (i * 7919 & 7) * M(1) + (fx_sin(since * 60 + i * 9000) << 2);
    int wing = fx_sin(since * 1900 + i * 7000) >> 1;
    for (int s = -1; s <= 1; s += 2){
      struct Stroke* w = &f->stroke[f->strokes++];
      w->x0 = at[0];
      w->y0 = at[1];
      w->z0 = at[2];
      w->x1 = at[0] + BYDIR(CM(75) * s, g_eye_right[0]);
      w->y1 = at[1] + BYDIR(CM(75) * s, g_eye_right[1]);
      w->z1 = at[2] + CM(28) + wing;
      w->size = 14;
      w->colour = STROKE_COVERS | 0x434;
      w->over = 0;
    }
  }
}

void ending_draw(struct Frame* f){
  f->scene.sky = 512;
  birds(f);
  if (!names) return;
  int n = names / LINE_TICKS;
  int t = names % LINE_TICKS;
  if (n >= LINES) return;
  int fade = t < 50 ? 16 - t * 16 / 50 : t > LINE_TICKS - 60 ? fx_min((t - LINE_TICKS + 60) * 16 / 50, 16) : 0;
  hud_text(f, (VIEW_W - hud_width(line_what[n])) / 2, 186, line_what[n], fx_max(fade, 2));
  hud_text(f, (VIEW_W - hud_width(line_who[n])) / 2, 202, line_who[n], fade);
}

int ending_sign(int sign, int x, int y, int z){
  (void)x;
  (void)y;
  (void)z;
  if (sign == SIGN_HELLO && !called && !back) called = 1;
  return sign == SIGN_HELLO;
}

void ending_over(void){
  night_again();
  g_game_over = 1;
}
