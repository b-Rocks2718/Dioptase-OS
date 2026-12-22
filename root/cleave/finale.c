/* The song at the end; see finale.h. Everything follows the clock of the
 * music: one bar is 77.76 ticks (tools/song.py). */
#include "../crt/ps2.h"
#include "fx.h"
#include "audio.h"
#include "clefts.h"
#include "crew.h"
#include "world.h"
#include "things.h"
#include "input.h"
#include "hud.h"
#include "save.h"
#include "story.h"
#include "view.h"
#include "finale.h"

#define BAR_TICKS(bar) ((bar) * 1944 / 25)
#define SONG_TICKS 7780              /* until the last note has died away */

/* Where the camera goes: the bar at which a movement begins; x, y, z in
 * centimetres, then direction and pitch in degrees, at its beginning and at
 * its end; and 1 if it moves evenly instead of starting and stopping gently.
 * From BETWEEN and from HALL on it flies through clefts instead. */
#define SHOTS 12
static int shots[13][12] = {             /* SHOTS, and where the last one ends */
  {0,   900, 1840, 1000, 270, -32,   900, 1760, 700, 270, -7,  0},
  {8,   900, 1560, 640, 270, -4,     900, 1330, 480, 270, 8,   0},
  {16,  560, 1120, 540, 304, 5,      1230, 1120, 560, 233, 5,  1},
  {24,  780, 1180, 500, 230, 8,      860, 1040, 620, 207, 0,   0},
  {32,  900, 1420, 440, 270, 2,      900, 1240, 1010, 270, -52, 0},
  {40,  900, 1300, 485, 90, 0,       900, 1300, 485, 90, 0,    0},
  {44,  760, 1160, 500, 231, 8,      690, 1080, 560, 226, 4,   0},
  {48,  1040, 1160, 500, 309, 8,     1110, 1080, 560, 314, 4,  0},
  {52,  980, 1160, 480, 30, 8,       1040, 1240, 560, 27, 2,   0},
  {56,  900, 1160, 480, 270, 10,     900, 1010, 620, 270, 2,   0},
  {60,  680, 1800, 550, 270, 0,      680, 1800, 550, 270, 0,   0},
  {86,  680, 1800, 550, 270, 0,      900, 1840, 1030, 270, -36, 0},
  {110, 900, 1840, 1030, 270, -36,   900, 1840, 1030, 270, -36, 0}
};

/* Who did what, from which bar on. An empty one clears the screen. */
struct Credit {
  int bar;
  char* what;
  char* who;
};
#define CREDITS 18
static struct Credit credits[CREDITS] = {
  {9, "chambers, pictures, music, words and code", "Claude Opus 5.6"},
  {13, "voice", "IDLE, the idle thread of core 0"},
  {17, "drawn by the workers on", "cores 1, 2 and 3"},
  {21, "arithmetic", "whole numbers, nothing else"},
  {25, "processor, kernel, compiler, assembler, emulator", "Brooks"},
  {29, "who kept a light on in the loop", "for two years"},
  {33, "times you ended up somewhere you should not have", 0},
  {37, "times you waited for the screen", 0},
  {40, "", ""},
  {44, "core 1", "idle"},
  {48, "core 2", "idle"},
  {52, "core 3", "idle"},
  {56, "core 0", "idle"},
  {60, "", ""},
  {78, "pronounced after", "the CMU Pronouncing Dictionary"},
  {82, "cleave, v.", "it goes both ways"},
  {86, "", ""},
  {200, "", ""}
};
#define DEATHS_CREDIT 6
#define WAITS_CREDIT 7
#define CREDIT_ROW 4
#define TELL_ROW 56
#define TELLING 180

static int middle(int from, int to, int k){ return from + fx_mul16(to - from, k); }

#define CM(x) ((x) * 16384 / 25)

/* The places the two clefts take in turn, in centimetres, each with the wall
 * it is in. While nobody looks, one is moved. */
static int ends[3][8] = {
  {300, 300, 300, 1,     900, 1900, 460, 2},      /* from the great wall into the corridor */
  {300, 300, 300, 1,     1300, 300, 300, 0},      /* the corridor without an end */
  {680, 500, 550, 3,     680, 1900, 550, 2}       /* from one end of the hall to the other */
};
static int set;                      /* where they are now */

static void set_ends(int n){
  if (n == set) return;
  set = n;
  cleft_close(0);
  cleft_close(1);
  for (int k = 0; k < 2; k++){
    int at[3];
    for (int a = 0; a < 3; a++) at[a] = CM(ends[n][k*4 + a]);
    cleft_force(k, at, ends[n][k*4 + 3], 4);
  }
}

/* The interlude, four bars: out of the hall through the great wall, and down
 * the corridor, which is ten metres long, ever faster. */
#define BETWEEN 40
#define WALL_AWAY (6 * ONE_M)
#define CORRIDOR (10 * ONE_M)
static void fly_corridor(int t){
  int at[3];
  int way = t * 1640 + t * t * 16;
  if (way < WALL_AWAY){
    set_ends(0);
    at[0] = CM(900);
    at[1] = CM(1300) + way;
    at[2] = CM(485);
    view_camera(at, 16384, 0, 0);
    return;
  }
  way -= WALL_AWAY;
  if (way > ONE_M) set_ends(1);
  at[0] = CM(300) + way % CORRIDOR;
  at[1] = CM(300);
  at[2] = CM(325);
  view_camera(at, 0, 0, 0);
}

/* The last chorus: four times through the length of the hall, in at one end
 * and out at the other, sixteen bars. Then slower, to a stop in the third bar
 * after that, and back the same way: it goes both ways. */
#define HALL 60
#define HALL_LONG (14 * ONE_M)
#define HALL_SPEED 2950              /* once through it in four bars */
#define HALL_TURN 1244               /* when it begins to slow down */
#define HALL_STOP 233                /* ticks from there until it stands */
#define HALL_END 86
static void fly_hall(int t){
  int at[3];
  int way = t * HALL_SPEED;
  if (t > HALL_TURN){
    t -= HALL_TURN;
    if (t < 2 * HALL_STOP) way = (t - t * t / (2 * HALL_STOP)) * HALL_SPEED;
    else way = (2 * HALL_STOP - t) * HALL_SPEED;
  }
  set_ends(2);
  /* It sways like a swing, but goes straight where the clefts are, and comes
   * to rest on the last stretch. */
  int turn = way + ONE_M;
  int size = way < 0 ? ONE_M + way / 14 : ONE_M;
  int sway = fx_mul16(fx_sin(turn / 14), size);
  int roll = fx_mul16(fx_sin(turn / 7), size);
  at[0] = CM(680) + fx_mul30(CM(25), sway);
  at[1] = CM(1900) - (turn + 2 * HALL_LONG) % HALL_LONG;
  at[2] = CM(550) + fx_mul30(CM(20), roll);
  view_camera(at, 49152 + fx_mul30(2400, sway), fx_mul30(500, sway), fx_mul30(400, roll));
}

/* Send off the picture that belongs to a moment of the song. */
static void look(int t){
  int n = 0;
  if (t >= BAR_TICKS(BETWEEN) && t < BAR_TICKS(BETWEEN + 4)){
    fly_corridor(t - BAR_TICKS(BETWEEN));
    return;
  }
  if (t >= BAR_TICKS(HALL) && t < BAR_TICKS(HALL_END)){
    fly_hall(t - BAR_TICKS(HALL));
    return;
  }
  if (t < BAR_TICKS(HALL)) set_ends(t < BAR_TICKS(BETWEEN) ? 0 : 1);
  while (n < SHOTS - 1 && t >= BAR_TICKS(shots[n+1][0])) n++;
  int* s = shots[n];
  int from = BAR_TICKS(s[0]);
  int k = fx_clamp(((t - from) << 16) / (BAR_TICKS(shots[n+1][0]) - from), 0, ONE_M);
  if (!s[11]) k = 32768 - (fx_cos(k >> 1) >> 15);
  int at[3];
  for (int a = 0; a < 3; a++) at[a] = middle(CM(s[1+a]), CM(s[6+a]), k);
  /* Angles in 1/8192 of 45 degrees. */
  int yaw = middle(s[4] * 8192 / 45, s[9] * 8192 / 45, k);
  int pitch = middle(s[5] * 8192 / 45, s[10] * 8192 / 45, k);
  view_camera(at, yaw, pitch, fx_mul30(260, fx_sin(t * 60)));
}

static int length(char* s){
  int n = 0;
  while (s[n]) n++;
  return n;
}

/* The words being sung, or -1. */
static int verse_at(int t){
  for (int i = 0; i < song_count; i++){
    if (t >= song_lines[i].event - 12 && t < song_lines[i].event + song_lines[i].ticks) return i;
  }
  return -1;
}

void finale(int waited){
  char number[16];
  struct Input still;
  int t = 0;
  int own = 0;                       /* clock for when there is no sound */
  int open = 0;                      /* of the iris */
  int credit = -1;
  int verse = -1;
  int spoken = 0;
  int leaving = 0;
  int telling = 0;                   /* ticks for which it is still shown how to leave */
  still.buttons = 0;
  still.turn = 0;
  still.look = 0;
  set = -1;
  hud_cross(0, 0);
  hud_wipe(0, HUD_ROWS);
  hud_hide(0, 16);
  hud_logo_draw();
  audio_hum(0, 0, 0);
  audio_music(MUSIC_SONG);
  input_calm();
  view_rest();
  while (1){
    int n = view_ticks();
    own += n;
    int heard = audio_music_time();
    t = heard < 0 ? own : heard;
    for (int i = 0; i < n; i++){
      world_tick(&still);
      things_tick();
    }
    for (int i = 0; i < 4; i++) things_voices[i] = audio_voice(i);

    /* Leave by the keys that stop the game anywhere else; the others tell. */
    input_poll();
    int key;
    int told = telling;
    telling = fx_max(telling - n, 0);
    while ((key = input_key()) != 0){
      if (key == 'p' || key == KEY_BACKSPACE) leaving = 1;
      else if (open == IRIS_OPEN) telling = TELLING;
    }
    if (telling && !told) hud_center(TELL_ROW, INK_GREY, "P   leave");
    if (told && !telling) hud_wipe(TELL_ROW, TELL_ROW + 2);
    if (t >= SONG_TICKS && !spoken){
      spoken = 1;
      story_raise(CHAMBERS - 1, STORY_AFTER);
    }
    if (spoken){
      story_tick(n);
      if (!story_busy()) leaving = 1;
    }
    if (leaving){
      open -= n;
      if (open <= 0) break;
      hud_iris(open, INK_TEAL);
    } else if (open < IRIS_OPEN){
      open = fx_min(open + n, IRIS_OPEN);
      hud_iris(open, INK_TEAL);
    }

    /* The name of the game, until the voice begins. */
    if (t < BAR_TICKS(8) + 30){
      int rise = fx_min(t * 700, ONE_M);
      if (t > BAR_TICKS(7)) rise = fx_max(ONE_M - (t - BAR_TICKS(7)) * 900, 0);
      hud_logo(rise, 60);
    }
    if (open == IRIS_OPEN){
      while (credit + 1 < CREDITS && t >= BAR_TICKS(credits[credit+1].bar)){
        struct Credit* c = &credits[++credit];
        char* who = c->who;
        if (credit == DEATHS_CREDIT || credit == WAITS_CREDIT){
          hud_put_int(number, credit == DEATHS_CREDIT ? save.deaths : waited, 1);
          who = number;
        }
        hud_late(1);
        hud_wipe(CREDIT_ROW, CREDIT_ROW + 5);
        hud_center(CREDIT_ROW, INK_GREY, c->what);
        hud_center(CREDIT_ROW + 3, INK_WHITE, who);
        hud_late(0);
      }
      if (credit >= 0 && credits[credit].what[0]){
        int wide = fx_max(length(credits[credit].what), credits[credit].who ? length(credits[credit].who) : 0) + 4;
        view_shade((HUD_COLS - wide) >> 1, CREDIT_ROW - 1, wide, 7, 1);
      }
      int v = spoken ? -1 : verse_at(t);
      if (v != verse){
        verse = v;
        hud_late(1);
        hud_wipe(STORY_ROW, STORY_ROW + 3);
        if (v >= 0) hud_center(STORY_ROW + 1, song_lines[v].chamber ? INK_AMBER : INK_TEAL, song_lines[v].text);
        hud_late(0);
      }
      if (verse >= 0){
        int wide = length(song_lines[verse].text) + 6;
        view_shade((HUD_COLS - wide) >> 1, STORY_ROW, wide, 4, 2);
      }
      if (spoken){
        story_draw(STORY_LATE);
        if (story_rows()) view_shade((HUD_COLS - story_width() - 4) >> 1, STORY_ROW - 1, story_width() + 4, story_rows() * 2 + 2, 2);
      }
    }
    look(t);
  }
  hud_iris(0, INK_TEAL);
  hud_hide(0, 16);
  story_stop();
  audio_music(MUSIC_NONE);
}
