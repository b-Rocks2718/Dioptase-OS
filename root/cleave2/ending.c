/* The beginning before the beginning, and the end; see ending.h. */
#include "../crt/sys.h"
#include "../crt/ps2.h"
#include "fx.h"
#include "level.h"
#include "render.h"
#include "crew.h"
#include "clefts.h"
#include "world.h"
#include "things.h"
#include "tool.h"
#include "input.h"
#include "audio.h"
#include "hud.h"
#include "save.h"
#include "story.h"
#include "view.h"
#include "regions.h"
#include "stream.h"
#include "game.h"
#include "ending.h"


/* A second is TICKS. */
#define SEE_DESK 330
#define PART_TICKS 70

/* Nothing is asked of whoever watches; any key goes on. */
static int impatient(void){
  int any = 0;
  input_poll();
  while (input_key()) any = 1;
  return any;
}

/* Wait for the next refresh while nothing is on the screen but text, and let
 * voices and music go on. */
static void hush(void){
  view_wait();
  game_pass(1);
}

/* Let the world go on by itself for so many ticks. */
static void idle_on(int ticks){
  struct Input none;
  none.buttons = 0;
  none.turn = 0;
  none.look = 0;
  for (int i = 0; i < ticks; i++){
    world_tick(&none);
    things_tick();
    tool_tick();
  }
}

/* Put the player on the chair at the desk. */
static void sit_down(void){
  for (int i = 0; i < world->nthings; i++){
    if (world->thing[i].type != ENT_BENCH) continue;
    you[0].bench = i + 1;
    you[0].sat = 0;
    return;
  }
}

void ending_before(void){
  int time = 0;
  int memory = world_memory[REGION_KERNEL_DESK];
  world_new();
  /* The chair is taken: by whoever looks at this. */
  world_memory[REGION_KERNEL_DESK] |= MEMORY_RETURNED;
  if (stream_begin(REGION_KERNEL_DESK, -1, hush)) return;
  world_enter(SLOT_OF(you[0].pos[0]));
  tools = 0;
  you[0].number = NO_NUMBER;                     /* nobody has one yet */
  sit_down();
  iris_shut();
  audio_music(MUSIC_DESK);
  audio_room(ROOM_KERNEL);
  iris_go(IRIS_OPEN, INK_AMBER);
  view_rest();
  while (time < SEE_DESK + PART_TICKS){
    int n = view_ticks();
    time += n;
    game_pass(n);
    idle_on(n);
    iris_move(n);
    if (impatient() && time > 30) time = fx_max(time, SEE_DESK);
    if (time >= SEE_DESK){
      int gone = time - SEE_DESK;
      if (gone < n) audio_effect(CUE_FORK, 255, 0);
      you[0].number = 0;
      view_split(fx_min(gone * gone / 12, 200));
    }
    view_player();
  }
  crew_blank();
  audio_music(MUSIC_NONE);
  world_memory[REGION_KERNEL_DESK] = memory;
}

/* ---- The word ---- */

/* The words that lie about in the last room, by p3 of their cubes. */
#define WORDS 5
static int word[6] = {0, 0, 1, 42, 139, -1};

/* What was put into the slot: the cube that rests on a plate, or one in the hands
 * of whoever goes. Without any it is 0. */
static int chosen_word(void){
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    int n = t->def->p[3];
    if (t->type != ENT_BOX || n < 1 || n > WORDS) continue;
    if (t->ground >= 0 && t->ground < world->nthings && world->thing[t->ground].type == ENT_PLATE) return word[n];
    if (you[0].holding == i) return word[n];
  }
  return 0;
}

/* Write a line on the dark screen as somebody types it. */
static void type_line(int col, int row, char* text){
  char now[80];
  int n = 0;
  while (text[n]) n++;
  for (int i = 1; i <= n; i++){
    for (int k = 0; k < i; k++) now[k] = text[k];
    now[i] = 0;
    hud_text(col, row, INK_GREY, now);
    if (text[i-1] != ' ') audio_effect(CUE_STEP, 60, -2);
    for (int k = 0; k < 3; k++){
      view_wait();
      game_pass(1);
    }
  }
}

void ending_return(void){
  char line[80];
  int n = chosen_word();
  save.word = n;
  save.finished++;
  crew_blank();
  hud_wipe(0, HUD_ROWS);
  audio_music(MUSIC_DESK);
  for (int i = 0; i < 150; i++) hush();
  char* p = hud_put(line, "[");
  int now = get_current_jiffies();
  save.ended = now;
  char digits[16];
  char* q = hud_put_int(digits, now, 1);
  for (int k = 0; k < 9 - (int)((int)q - (int)digits); k++) *p++ = ' ';
  *p = 0;
  p = hud_put(p, digits);
  p = hud_put(p, "] ");
  p = hud_put_int(p, FIRST_NUMBER, 1);
  p = hud_put(p, ": exit ");
  hud_put_int(p, n, 1);
  type_line(8, 28, line);
  for (int i = 0; i < 200; i++) hush();
  hud_wipe(0, HUD_ROWS);
  /* The same room, seen by the one who has been in it all the time. */
  world_memory[REGION_KERNEL_DESK] |= MEMORY_RETURNED | MEMORY_ENDED;
  stream_again();
  world_enter(SLOT_OF(you[0].pos[0]));
  things_reset();
  tools = 0;
  you[0].number = n;
  sit_down();
  iris_shut();
}

/* ---- The song ---- */

/* Who did what, from which second of the song on. An empty one clears it. */
struct Credit {
  int second;
  char* what;
  char* who;
};
#define CREDITS 15
static struct Credit credits[CREDITS] = {
  {6, "game, engine, story and words", "Claude Opus 5.6"},
  {16, "rooms", "Claude Opus 5.6, Claude Fable 5.2, Gemini Carbon"},
  {26, "pictures, furniture, skies", "Astra 6.3"},
  {36, "voices and music", "Claude Opus 5.5"},
  {46, "drawn by the workers on", "cores 1, 2 and 3"},
  {56, "told by the idle threads", "IDLE, YIELD, SPIN and HALT"},
  {66, "processor, kernel, compiler, assembler, emulator", "whoever this desk belongs to"},
  {76, "who said they would be back in five", "and was"},
  {86, "who were here before you", "Opus, Sonnet, Sol, Astra, Helium and Neon"},
  {97, "", ""},
  {104, "times you fell where nothing is", 0},
  {114, "holes you cut", 0},
  {124, "to cleave", "it goes both ways"},
  {134, "", ""},
  {9999, "", ""}
};
#define DEATHS_CREDIT 10
#define CLEFTS_CREDIT 11
#define CREDIT_ROW 4

static int singing;
static int song_time;                /* ticks, by the music's own clock if there is one */
static int song_own;                 /* and by the display's */
static int credit;
static int verse;

/* Letters of a string. */
static int length(char* s){
  int n = 0;
  while (s[n]) n++;
  return n;
}

void ending_song(void){
  singing = 1;
  song_own = 0;
  song_time = 0;
  credit = -1;
  verse = -1;
  story_stop();
  audio_music(MUSIC_SONG);
  audio_layers(255);
  audio_room(ROOM_KERNEL);                       /* in the hall's echo one would not follow the words */
}

int ending_sings(void){ return singing; }

/* The line being sung, or -1. */
static int verse_at(int t){
  for (int i = 0; i < song_count; i++) if (t >= song_lines[i].event - 12 && t < song_lines[i].event + song_lines[i].ticks) return i;
  return -1;
}

/* Write the next credit over the picture. Two of them are numbers of this game. */
static void show_credit(void){
  char number[16];
  struct Credit* c = &credits[++credit];
  char* who = c->who;
  if (credit == DEATHS_CREDIT || credit == CLEFTS_CREDIT){
    hud_put_int(number, credit == DEATHS_CREDIT ? save.deaths : opened, 1);
    who = number;
  }
  hud_late(1);
  hud_wipe(CREDIT_ROW, CREDIT_ROW + 5);
  hud_center(CREDIT_ROW, INK_GREY, c->what);
  hud_center(CREDIT_ROW + 3, INK_WHITE, who);
  hud_late(0);
}

void ending_tick(int ticks){
  if (!singing) return;
  song_own += ticks;
  int heard = audio_music_time();
  int last = song_count ? song_lines[song_count-1].event + song_lines[song_count-1].ticks : 0;
  song_time = heard < 0 ? song_own : heard;
  while (credit + 1 < CREDITS && song_time >= credits[credit+1].second * 60) show_credit();
  if (credit >= 0 && credits[credit].what[0]){
    int wide = fx_max(length(credits[credit].what), credits[credit].who ? length(credits[credit].who) : 0) + 4;
    view_shade((HUD_COLS - wide) >> 1, CREDIT_ROW - 1, wide, 7, 1);
  }
  int v = verse_at(song_time);
  if (v != verse){
    verse = v;
    hud_late(1);
    hud_wipe(STORY_ROW, STORY_ROW + 3);
    if (v >= 0) hud_center(STORY_ROW + 1, story_ink[song_lines[v].who], song_lines[v].text);
    hud_late(0);
  }
  if (verse >= 0){
    int wide = length(song_lines[verse].text) + 6;
    view_shade((HUD_COLS - wide) >> 1, STORY_ROW, wide, 4, 2);
  }
  if (song_time > last + 480) singing = 0;
}

void ending_stop(void){
  singing = 0;
  hud_late(1);
  hud_wipe(CREDIT_ROW, CREDIT_ROW + 5);
  hud_wipe(STORY_ROW, STORY_ROW + 3);
  hud_late(0);
}
