/* Playing; see game.h. */
#include "../crt/sys.h"
#include "../crt/ps2.h"
#include "fx.h"
#include "plat.h"
#include "level.h"
#include "surf.h"
#include "render.h"
#include "crew.h"
#include "clefts.h"
#include "world.h"
#include "body.h"
#include "things.h"
#include "tool.h"
#include "input.h"
#include "audio.h"
#include "hud.h"
#include "save.h"
#include "story.h"
#include "menus.h"
#include "view.h"
#include "regions.h"
#include "stream.h"
#include "title.h"
#include "ending.h"
#include "logbook.h"
#include "game.h"

/* Ways out of the loop in play(). */
#define ON 0
#define LEAVE 1                      /* to the title */
#define AGAIN 2                      /* this room from its beginning */
#define WATCH 3                      /* the player wants to be shown how it is done */
#define PASS 4                       /* or to be let past */
#define OVER 5                       /* the recorded solution has come to its end */
#define PARTED 6                     /* the player has gone out by the last arch */
#define FINISHED 7                   /* the song is over, and all is said */
#define TRAVEL 8                     /* to a place chosen from the list */

/* Who is playing. */
#define BY_PLAYER 0
#define BY_IDLE 1                    /* the recorded solution, to show how it is done */
#define BY_FILM 2                    /* the same for game_watch */

static int at_title;                 /* that is what is behind a menu */

/* ---- The iris between two places ---- */

int iris;
static int iris_goal;
static int iris_ink;

void iris_go(int goal, int ink){
  iris_goal = goal;
  iris_ink = ink;
}

int iris_move(int n){
  if (iris == iris_goal) return 0;
  int step = n * 2;
  if (iris < iris_goal) iris = fx_min(iris + step, iris_goal);
  else iris = fx_max(iris - step, iris_goal);
  hud_iris(iris, iris_ink);
  return iris == iris_goal;
}

void iris_shut(void){
  iris = 0;
  iris_goal = 0;
  hud_iris(0, INK_BLACK);
}

/* ---- In every picture ---- */

void game_subtitle(void){
  int rows = story_rows();
  if (!rows) return;
  int width = story_width() + 4;
  view_shade((HUD_COLS - width) >> 1, STORY_ROW - 1, width, rows * 2 + 2, 2);
}

void game_pass(int ticks){
  story_tick(ticks);
  for (int i = 0; i < 4; i++) things_voices[i] = audio_voice(i);
}

/* The same picture as in the game, but darker, or the title's. */
void game_backdrop(void){
  int n = view_ticks();
  game_pass(n);
  if (at_title){
    view_shade(menu_panel[0], menu_panel[1], menu_panel[2], menu_panel[3], 2);
    game_subtitle();
    title_backdrop(n);
  } else {
    view_shade(0, 0, HUD_COLS, HUD_ROWS, 1);
    view_shade(menu_panel[0], menu_panel[1], menu_panel[2], menu_panel[3], 1);
    game_subtitle();
    view_player();
  }
  story_draw(STORY_ALONG);
}

/* While a region is read there is no picture, only words. */
static void meanwhile(void){
  view_wait();
  game_pass(1);
  story_draw(STORY_NOW);
}

/* ---- Sound of a place ---- */

static int realm_tune[REALMS] = {MUSIC_PROLOGUE, MUSIC_HOTEL, MUSIC_WHEEL, MUSIC_STATION, MUSIC_KERNEL, MUSIC_HUB, MUSIC_BRIDGE};
static int realm_room[REALMS] = {ROOM_HALLS, ROOM_HOTEL, ROOM_WHEEL, ROOM_STATION, ROOM_KERNEL, ROOM_HUB, ROOM_HUB};

/* Whether the one who lives in a realm has been set free: 1 the hotel, 2 the
 * wheel, 3 the station. IDLE, 0, comes last of all. */
int game_free(int who){
  static int ends[4] = {REGION_KERNEL_DESK, REGION_HOTEL_END, REGION_WHEEL_END, REGION_STATION_END};
  return (world_memory[ends[who]] & (who ? MEMORY_SOLVED : MEMORY_ENDED)) != 0;
}

/* In the hall everybody who is there plays their own part of the tune, and
 * hums it. */
static int hall_layers(void){
  int mask = 1;
  for (int i = 0; i < 4; i++) if (game_free(i)) mask |= 17 << i;
  return mask;
}

static int room_now = -1;            /* what audio_room was told last */

/* The sound of the place itself. When it has begun to snow there is wind in the
 * station; and while nothing weighs anything the machines of the wheel stand
 * still, and it is as quiet as the station was. */
static void sound_room(int region){
  int realm = region_list[region].realm;
  int room = realm == REALM_STATION && game_free(3) ? ROOM_SNOW : realm_room[realm];
  if (FLOATING) room = ROOM_STATION;
  if (room == room_now) return;
  room_now = room;
  audio_room(room);
}

void game_music(int region){
  struct Region* r = &region_list[region];
  audio_music(r->music ? r->music : realm_tune[r->realm]);
  audio_layers(r->realm == REALM_HUB ? hall_layers() : r->layers);
  room_now = -1;
  sound_room(region);
}

/* How near the player is to what hums. */
static void hums(void){
  int near[HUMS];
  int eye[3];
  you_eye(&you[eyes], eye);
  for (int i = 0; i < HUMS; i++) near[i] = 0;
  for (int i = 0; i < world->nbeams; i++){
    struct Beam* b = &world->beam[i];
    int d = 0;
    for (int a = 0; a < 3; a++){
      int lo = fx_min(b->from[a], b->to[a]);
      int hi = fx_max(b->from[a], b->to[a]);
      d = fx_max(d, fx_max(lo - eye[a], eye[a] - hi));
    }
    int k = b->kind == ENT_BUS ? HUM_BUS : (b->kind == ENT_STILL ? HUM_STILL : HUM_BEAM);
    near[k] = fx_max(near[k], 255 - fx_min(d >> 11, 255));
  }
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    if (t->type != ENT_FLUSH || !t->on) continue;
    int d = 0;
    for (int a = 0; a < 3; a++) d = fx_max(d, fx_max(t->lo[a] - eye[a], eye[a] - t->hi[a]));
    near[HUM_FIELD] = fx_max(near[HUM_FIELD], 255 - fx_min(d >> 10, 255));
  }
  if (region_list[stream_region()].realm == REALM_WHEEL) near[HUM_WHEEL] = 255;
  for (int i = 0; i < HUMS; i++) audio_hum(i, near[i]);
}

/* How loud something is that happens at a place, 0..255. */
static int loudness(int* at){
  int d = 0;
  if (SLOT_OF(at[0]) != SLOT_OF(you[eyes].pos[0])) return 60;
  for (int a = 0; a < 3; a++) d = fx_max(d, fx_abs(at[a] - you[eyes].pos[a]));
  d = sized(d, -fx_max(you[eyes].size, 0));
  return fx_clamp(280 - (d >> 13), 50, 255);
}

/* When one becomes two, two become one or one looks through the other's eyes,
 * the picture parts for a moment: how long still, and how far at most. */
#define SPLIT_TICKS 40
static int split_left;
static int split_most;

/* Let the picture fall into two halves, up to `most` pixels apart, and close
 * again. */
static void part(int most){
  split_left = SPLIT_TICKS;
  split_most = most;
}

/* The two halves fly apart quickly and come together slowly. */
static void draw_split(int ticks){
  if (!split_left) return;
  split_left = fx_max(split_left - ticks, 0);
  int gone = SPLIT_TICKS - split_left;
  view_split(gone < 6 ? split_most * gone / 6 : split_most * split_left * split_left / ((SPLIT_TICKS - 6) * (SPLIT_TICKS - 6)));
}

static int beat;                     /* PARTED once that has happened */
static int reading;                  /* somebody stands before the log and wants to see it */
static int afterwards;               /* the song has been sung in this visit */

/* Events that are more than words; tools/story_parts.py raises them. */
#define FOUND_LINE 40                /* of the log, on some wall */
#define FOUND_KEEP 41                /* a thing was taken along */
#define RING_STILL 30                /* a bell of the station while time stands there, */
#define RING 31                      /* and later */
#define READ_LOG 53                  /* in hub_hall: at the terminal */
#define CLIMAX 54                    /* in the last room of a realm: its music, once, */
#define THEY_MET 60                  /* in hub_hall, once */
#define WAKE 55                      /* and somebody wakes up */
#define HUM_CRACK 6                  /* in idle_loop, before the bars */

/* Events of hub_hall that tell who is there by now: HALL_ONE + i that one
 * alone (0 YIELD, 1 SPIN, 2 HALT), HALL_TWO + i the two others, HALL_ALL all. */
#define HALL_ONE 11
#define HALL_TWO 14
#define HALL_ALL 17

/* Somebody's yarn has reached the hall: the first bar of that one's part. New
 * is who was not there yet when the event before this one was raised. */
static void welcome(int event){
  int* before = &save.heard[REGION_HUB_HALL * 2];
  int i = 0;
  if (event < HALL_TWO) i = event - HALL_ONE;
  else if (event == HALL_ALL) while (i < 2 && !save_bit(before, HALL_TWO + i)) i++;
  else while (i < 2 && (i == event - HALL_TWO || save_bit(before, HALL_ONE + i))) i++;
  audio_effect(SOUND_POST + 1 + i, 255, 0);
}

/* A line of the log that somebody has just found is typed below the picture of
 * it, for letters on a wall are small. */
#define LINE_ROW 46
#define LINE_TICKS 480               /* eight seconds */
static int line_shown = -1;          /* its number, or -1 */
static int line_time;                /* ticks since it was found */
static int line_letters;             /* written so far */

/* Begin to type the line that is found in a region. */
static void show_line(int region){
  line_shown = -1;
  for (int i = 0; i < LOG_LINES; i++) if (log_lines[i].text && log_lines[i].region == region) line_shown = i;
  line_time = 0;
  line_letters = 0;
}

/* Take the line away. */
static void forget_line(void){
  if (line_shown < 0) return;
  line_shown = -1;
  hud_late(1);
  hud_wipe(LINE_ROW, LINE_ROW + 2);
  hud_late(0);
}

/* Go on typing, two letters in three ticks, as fast as the teletype that one
 * hears. */
static void draw_line(int ticks){
  char text[96];
  if (line_shown < 0) return;
  line_time += ticks;
  if (line_time > LINE_TICKS){
    forget_line();
    return;
  }
  char* p = hud_put(text, "[");
  p = hud_put_int(p, log_lines[line_shown].time, 1);
  p = hud_put(p, "] ");
  p = hud_put(p, log_lines[line_shown].text);
  int n = (int)p - (int)text;
  int col = (HUD_COLS - n) >> 1;
  int letters = fx_min(line_time * 2 / 3, n);
  view_shade(col - 2, LINE_ROW - 1, n + 4, 4, 2);
  if (letters == line_letters) return;
  line_letters = letters;
  text[letters] = 0;
  hud_late(1);
  hud_text(col, LINE_ROW, INK_GREEN, text);
  hud_late(0);
}

/* What an event changes besides the words that belong to it: sounds, music, and
 * the scenes at the end. */
static void turn_story(int region, int event){
  static int climax[4] = {MUSIC_NONE, MUSIC_CLIMAX_YIELD, MUSIC_CLIMAX_SPIN, MUSIC_CLIMAX_HALT};
  int who = region_list[region].realm & 3;       /* who lives there, in the first four */
  if (event == FOUND_LINE){
    audio_effect(SOUND_LINE, 255, 0);
    show_line(region);
  }
  if (event == FOUND_KEEP) audio_effect(SOUND_KEEP, 255, 0);
  if (event == RING_STILL) audio_effect(SOUND_BELL_STILL, 255, 0);
  if (event == RING) audio_effect(SOUND_BELL, 255, 0);
  if (event == CLIMAX){
    audio_music(climax[who]);
    audio_layers(255);
  }
  if (event == WAKE) audio_effect(SOUND_WAKE + who, 255, 0);
  if (region == REGION_IDLE_LOOP && event == HUM_CRACK) audio_layers(255);
  if (region == REGION_KERNEL_DESK && event == BEAT_PART) beat = PARTED;
  if (region == REGION_HUB_HALL && event == READ_LOG) reading = 1;
  if (region == REGION_HUB_HALL && event == BEAT_SONG && !afterwards && save.sung < save.finished){
    afterwards = 1;
    ending_song();
  }
}

/* Whether the one who lives in this realm is one of the three, and free. */
static int freed(int realm){
  return realm >= REALM_HOTEL && realm <= REALM_STATION && game_free(realm);
}

/* A remark of whoever lives where the player is: another one once they are free. */
static void remark(int event){
  int after = freed(region_list[stream_region()].realm);
  if (after && event == STORY_BACK) event = STORY_BACK_AFTER;
  if (after && event == STORY_WAITING) event = STORY_WAITING_AFTER;
  story_remark(stream_region(), event);
}

/* Follow the cues of a tick. */
static void hear(int who){
  for (int i = 0; i < ncues; i++){
    struct Cue* c = &cues[i];
    int region = slots[c->slot].region;
    if (c->what < CUE_EVENT) audio_effect(c->what, loudness(c->at), you[eyes].size);
    else if (who == BY_PLAYER){
      int event = c->what - CUE_EVENT;
      int realm = region_list[region].realm;
      if (event == BENCH_EVENT){
        /* Once they are free they tell other things, which are counted in sixteens. */
        int after = freed(realm);
        int n = after ? save.seat[realm] >> 4 : save.seat[realm] & 15;
        if (!story_busy() && story_next(region, after ? STORY_BENCH_AFTER : STORY_BENCH, n)) save.seat[realm] += after ? 16 : 1;
        continue;
      }
      /* What is said about something is said once in a game. */
      if (!save_bit(&save.heard[region * 2], event & 63)){
        save_mark(&save.heard[region * 2], event & 63);
        if (region == REGION_HUB_HALL && event >= HALL_ONE && event <= HALL_ALL) welcome(event);
        story_raise(region, event);
      }
      turn_story(region, event);
    }
    if (c->what == CUE_DONE && who == BY_PLAYER) save_mark(save.solved, region);
    if (c->what == CUE_FORK || c->what == CUE_JOIN) part(26);
    if (c->what == CUE_SWAP) part(6);
  }
}

/* ---- What is written over the picture ---- */

/* A key and what it does, while the player does not seem to know. */
static char* prompt_key;
static char* prompt_does;
static int prompt_wide;              /* in cells, 0 for none */
#define PROMPT_ROW 41
#define NOTICE_ROW 2                 /* the same while a solution is shown */
static int prompt_row = PROMPT_ROW;

/* Show a key and what it does in the middle of the picture; 0, 0 takes it away. */
static void prompt(char* key, char* does){
  if (key == prompt_key && does == prompt_does) return;
  prompt_key = key;
  prompt_does = does;
  prompt_wide = 0;
  hud_late(1);
  hud_wipe(prompt_row, prompt_row + 2);
  if (key){
    int a = 0;
    int b = 0;
    while (key[a]) a++;
    while (does[b]) b++;
    int col = (HUD_COLS - a - b - 3) >> 1;
    prompt_wide = a + b + 7;
    hud_text(col, prompt_row, INK_AMBER, key);
    hud_text(col + a + 3, prompt_row, INK_WHITE, does);
  }
  hud_late(0);
}

/* The name of a place, for a few seconds after it was entered for the first
 * time. One that begins with a star is that of a whole part of the game. */
#define NAME_ROW 6
#define NAME_TICKS 260
static int name_left;
static int name_step;

/* Begin to show the title of a region. */
static void show_name(int region){
  name_left = region_list[region].title[0] ? NAME_TICKS : 0;
  name_step = 0;
}

/* Fade the title in and out, a shade at a time. One that begins with a star is
 * written wide. */
static void draw_name(int region, int ticks){
  static int ink[4] = {INK_DIM, INK_GREY, INK_WHITE, INK_GREY};
  char* name = region_list[region].title;
  if (!name_left) return;
  int step = name_left > NAME_TICKS - 24 ? 1 : (name_left > NAME_TICKS - 48 ? 2 : (name_left > 48 ? 3 : (name_left > 24 ? 4 : 1)));
  name_left = fx_max(name_left - ticks, 0);
  if (!name_left) step = 0;
  if (step == name_step) return;
  name_step = step;
  hud_late(1);
  hud_wipe(NAME_ROW, NAME_ROW + 2);
  if (step){
    if (name[0] == '*') hud_spaced(NAME_ROW, ink[step-1], name + 1);
    else hud_center(NAME_ROW, ink[step-1], name);
  }
  hud_late(0);
}

#define PATIENCE 200                 /* ticks */
#define LONG_PATIENCE 10800          /* 3 minutes in one room */
static int lesson;                   /* what is waited for, TAUGHT_* */
static int lesson_time;
static int room_time;                /* ticks since the player came into this room */

/* Show what the player can do and has not done yet, but let them find out by
 * themselves first. */
static void teach(int ticks, struct Input* in){
  struct Player* p = &you[eyes];
  int know = save.taught;
  int target = world_target();
  if (in->turn || in->look) know |= TAUGHT_LOOK;
  if (in->buttons & (IN_FORWARD | IN_LEFT | IN_RIGHT | IN_BACK)) know |= TAUGHT_WALK;
  if (in->buttons & IN_JUMP) know |= p->held || p->torn ? TAUGHT_TEAR : TAUGHT_JUMP;
  if ((in->buttons & IN_USE) && (p->holding >= 0 || target >= 0)) know |= TAUGHT_USE;
  if (cleft[0].open && !cleft[0].fixed) know |= TAUGHT_TEAL;
  if (cleft[1].open && !cleft[1].fixed) know |= TAUGHT_AMBER;
  if ((in->buttons & IN_SWAP) && nyou > 1) know |= TAUGHT_SWAP;
  save.taught = know;
  /* The first thing that would be of use here and now. */
  int can = world_can_open();
  int now = 0;
  if (!(know & TAUGHT_LOOK)) now = TAUGHT_LOOK;
  else if (!(know & TAUGHT_WALK)) now = TAUGHT_WALK;
  else if (!(know & TAUGHT_USE) && target >= 0) now = TAUGHT_USE;
  else if (!(know & TAUGHT_TEAR) && p->held) now = TAUGHT_TEAR;
  else if (!(know & TAUGHT_TEAL) && (can & 1)) now = TAUGHT_TEAL;
  else if (!(know & TAUGHT_AMBER) && (can & 2)) now = TAUGHT_AMBER;
  else if (!(know & TAUGHT_SWAP) && nyou > 1) now = TAUGHT_SWAP;
  else if (!(know & TAUGHT_JUMP) && room_time > 1800) now = TAUGHT_JUMP;
  else if (!(know & TAUGHT_PAUSE) && room_time > LONG_PATIENCE) now = TAUGHT_PAUSE;
  room_time += ticks;
  lesson_time = now == lesson ? lesson_time + ticks : 0;
  lesson = now;
  if (!now || ending_sings() || lesson_time < (now == TAUGHT_USE ? 30 : PATIENCE)){
    prompt(0, 0);
    return;
  }
  if (now == TAUGHT_LOOK) prompt("mouse or arrow keys", "look");
  else if (now == TAUGHT_WALK) prompt("W A S D", "walk");
  else if (now == TAUGHT_USE) prompt("E", "use");
  else if (now == TAUGHT_TEAR) prompt("Space", "tear loose");
  else if (now == TAUGHT_TEAL) prompt("left mouse button or Q", "cut");
  else if (now == TAUGHT_AMBER) prompt("right mouse button or R", "cut the other end");
  else if (now == TAUGHT_SWAP) prompt("Tab", "the other one's eyes");
  else if (now == TAUGHT_JUMP) prompt("Space", "jump");
  else prompt("P", "pause; there are hints, too");
}

/* The marks in the middle: which ends could open there. */
static void aim(void){
  if (you[eyes].dead || you[eyes].bench || !(tools & 3)){
    hud_cross(you[eyes].dead || you[eyes].bench ? 0 : 3, you[eyes].dead || you[eyes].bench ? 0 : 3, 0);
    return;
  }
  int can = world_can_open();
  int teal = (tools & 1) ? ((can & 1) ? 2 : 1) : 3;
  int amber = (tools & 2) ? ((can & 2) ? 2 : 1) : 3;
  hud_cross(teal + (cleft[0].open ? 4 : 0), amber + (cleft[1].open ? 4 : 0), (can >> 2) - 1);
}

/* What it says when somebody dies. */
static void obituary(void){
  static char hex[17] = "0123456789ABCDEF";
  char text[40];
  struct Player* p = &you[eyes];
  if (p->cause == DEATH_VOID){
    hud_center(24, INK_RED, "SEGMENTATION FAULT");
    int address = (p->pos[0] >> 4 << 16) ^ (p->pos[1] >> 2) ^ 0x40000000;
    char* s = hud_put(text, "nothing is mapped at 0x");
    for (int i = 28; i >= 0; i -= 4) *s++ = hex[(address >> i) & 15];
    *s = 0;
    hud_center(27, INK_GREY, text);
  } else {
    hud_center(24, INK_RED, "MACHINE CHECK");
    hud_center(27, INK_GREY, "core temperature out of range");
  }
  story_remark(stream_region(), p->cause == DEATH_VOID ? STORY_VOID : STORY_BURNT);
}

/* Pictures per second in the corner. */
static int rate_refresh;
static int rate_shown;
static void figures(void){
  char text[16];
  int now = get_vga_frame_counter();
  if (now - rate_refresh < 60) return;
  if (save.rate){
    char* p = hud_put_int(text, (crew_shown() - rate_shown) * 60 / (now - rate_refresh), 2);
    hud_put(p, " /s");
    hud_text(73, 1, INK_GREY, text);
  }
  rate_refresh = now;
  rate_shown = crew_shown();
}

/* ---- A recorded solution ---- */

/* Pairs of words, buttons | ticks << 16 and turn | look << 16. */
static int* tape;
static int tape_pairs;
static int tape_left;                /* ticks of the current pair */

static int acting;                   /* the tape moves whoever plays */

/* Returns 0, or -1 if there is no such file. */
static int tape_open(char* path){
  int bytes = 0;
  int* file = (int*)plat_map_file(path, &bytes);
  if (!file || bytes < 12) return -1;
  tape_pairs = file[0];
  tape = file + 1;
  tape_left = tape[0] >> 16;
  return 0;
}

/* The recorded solution of a region. */
static int tape_load(int region){
  char path[48];
  region_path(path, region, ".dem");
  return tape_open(path);
}

/* The controls of the next tick of a recording; none when it is over. */
static void tape_tick(struct Input* in){
  in->buttons = 0;
  in->turn = 0;
  in->look = 0;
  if (!tape_pairs) return;
  in->buttons = tape[0] & 65535;
  in->turn = tape[1] << 16 >> 16;
  in->look = tape[1] >> 16;
  if (--tape_left > 0) return;
  tape += 2;
  if (--tape_pairs) tape_left = tape[0] >> 16;
}

/* ---- The list shown when the game is stopped ---- */

static int travel_to;                /* region chosen there */
static int hint_region = -1;         /* where the last hint was given, */
static int hint_next;                /* and which one comes next, */
static int hint_after;               /* among those for this event, or 0 */

/* Rooms with several parts have hints for whoever has come so far: those that
 * belong to the last of the region's events that has happened, one after the
 * other. A room begins anew with each visit, so only what has happened in this
 * one counts; what happens in the hall is for good. Returns whether there was a
 * hint. */
static int late_hint(int region){
  int* happened = region == REGION_HUB_HALL ? &save.heard[region * 2] : worlds[SLOT_OF(you[eyes].pos[0])].fired_events;
  for (int n = 63; n > 0; n--){
    int next = hint_after == n ? hint_next : 0;
    if (!save_bit(happened, n) || !story_one(region, STORY_LATE + n, next)) continue;
    hint_after = n;
    hint_next = next + 1;
    return 1;
  }
  if (hint_after) hint_next = 0;
  hint_after = 0;
  return 0;
}

/* Returns ON, or a way out of play(). */
static int stopped(void){
  int out = -1;
  int sel = 0;
  int region = stream_region();
  char path[48];
  int bytes = 0;
  char* name = region_list[region].title;
  region_path(path, region, ".dem");
  /* Only puzzles have something to show. */
  int shown = name[0] && name[0] != '*' && plat_map_file(path, &bytes);
  hud_cross(0, 0, 0);
  hud_heat(0);
  prompt(0, 0);
  save.taught |= TAUGHT_PAUSE;
  forget_line();
  while (out < 0){
    hud_wipe(0, STORY_ROW - 1);
    hud_spaced(11, INK_TEAL, "PAUSE");
    menu_begin(15, 4, 9, sel);
    menu_line(0, 1, "go on");
    menu_line(1, 1, "a hint");
    menu_line(2, shown, "show me how");
    menu_line(3, 1, "begin this room again");
    menu_line(4, log_found() > 0, "the log");
    menu_line(5, save_bit(save.been, REGION_HUB_HALL), "another place");
    menu_line(6, 1, "settings");
    menu_line(7, 1, "controls");
    menu_line(8, 1, "save and leave");
    sel = menu_choose(0);
    menu_end();
    if (sel == 0 || sel == MENU_BACK) out = ON;
    else if (sel == 1){
      if (region != hint_region){
        hint_next = 0;
        hint_after = 0;
      }
      hint_region = region;
      if (!late_hint(region)){
        if (story_raise(region, STORY_HINT + hint_next)) hint_next = (hint_next + 1) % HINTS;
        else story_raise(region, STORY_HINT);
      }
      out = ON;
    }
    else if (sel == 2) out = WATCH;
    else if (sel == 3) out = AGAIN;
    else if (sel == 8) out = LEAVE;
    else if (sel == 4) log_show();
    else if (sel == 5){
      hud_wipe(11, 13);
      travel_to = menu_places(region);
      if (travel_to >= 0) out = TRAVEL;
    }
    else {
      hud_wipe(11, 13);
      if (sel == 6) menu_settings();
      else menu_controls();
    }
  }
  hud_wipe(0, STORY_ROW - 1);
  menu_let_go();
  input_calm();
  view_rest();
  return out;
}

/* The log, instead of the game for a while. */
static void read_log(void){
  hud_cross(0, 0, 0);
  hud_heat(0);
  prompt(0, 0);
  log_show();
  input_calm();
  view_rest();
  story_draw(STORY_ANEW);
  reading = 0;
}

/* ---- Playing ---- */

#define SAFE_TICKS 30                /* on solid ground this long: remember it */
#define DEAD_TICKS 60                /* until the iris shuts */
#define BORED_TICKS 3600             /* a minute without a move */

static int visiting;                 /* one place only, and nothing of it is kept */

/* Everything that is to be known tomorrow. */
static void remember(void){
  if (visiting) return;
  save.region = stream_region();
  save.gate = stream_gate();
  save.tools = tools;
  save.number = last_number;
  save.clefts = opened;
  for (int i = 0; i < MAX_REGIONS; i++) save.memory[i] = world_memory[i];
  save_store();
}

/* The player has come into a region. */
static void arrive(int who){
  int region = stream_region();
  int first = !save_bit(save.been, region);
  room_time = 0;
  figure_scarf = game_free(0);                   /* it is theirs, too, once all have met */
  game_music(region);
  if (who != BY_PLAYER) return;
  save_mark(save.been, region);
  remember();
  if (first) show_name(region);
  /* When the machine has been switched off and on after the end, the four have
   * met: at both of its barriers. */
  if (region == REGION_HUB_HALL && save.finished && save_rebooted && !save.met){
    save.met = 1;
    story_raise(region, THEY_MET);
  } else story_raise(region, first ? STORY_ENTER : STORY_AGAIN);
}

/* Clear the screen of all that play() writes on it. */
static void clean(void){
  forget_line();
  prompt_key = "";
  prompt_does = "";
  prompt(0, 0);
  hud_cross(0, 0, 0);
  hud_heat(0);
}

/* Play from where the player is, with the iris shut, until there is a reason to
 * stop; then it is shut again. */
static int play(int who){
  int result = ON;
  int safe = 0;                      /* ticks on solid ground */
  int acted = 1;                     /* a control was used since the last death */
  int bored = 0;
  tool_reset();
  world_store();
  lesson_time = 0;
  prompt_row = who == BY_PLAYER ? PROMPT_ROW : NOTICE_ROW;
  clean();
  audio_effect(SOUND_IRIS, 255, 0);
  iris_go(IRIS_OPEN, INK_AMBER);
  input_calm();
  view_rest();
  view_player();
  rate_refresh = get_vga_frame_counter();
  rate_shown = crew_shown();
  while (1){
    int key;
    int ask = 0;
    struct Input in;
    in.buttons = 0;
    in.turn = 0;
    in.look = 0;
    input_poll();
    while ((key = input_key()) != 0) if (who != BY_PLAYER || key == 'p' || key == KEY_BACKSPACE) ask = 1;
    if (ask && !result){
      if (who != BY_PLAYER) result = LEAVE;
      else if (!you[0].dead && iris == IRIS_OPEN) result = stopped();
      if (result){
        iris_go(0, INK_TEAL);
        audio_effect(SOUND_CARD, 255, 0);
      }
    }
    int ticks = view_ticks();
    if (who != BY_PLAYER && !tape_pairs && !result){
      result = OVER;
      iris_go(0, INK_TEAL);
    }
    for (int i = 0; i < ticks; i++){
      if (result){
        in.buttons = 0;
        in.turn = 0;
        in.look = 0;
      } else if (who == BY_PLAYER && !(acting && tape_pairs)) input_tick(&in);
      else tape_tick(&in);
      if (you[0].dead < DEAD_TICKS + 60) world_tick(&in);
      else ncues = 0;
      things_tick();
      tool_down = ending_sings();
      tool_tick();
      hear(who);
      if (!ending_sings()) sound_room(stream_region());
      bored = in.buttons || in.turn || in.look ? 0 : bored + 1;
      if (in.buttons && !you[0].dead) acted = 1;
      safe = world_safe() ? safe + 1 : 0;
      if (safe == SAFE_TICKS){
        world_store();
        safe = 0;
      }
      if (you[0].dead == 2 && who == BY_PLAYER) obituary();
      if (you[0].dead == DEAD_TICKS && !result) iris_go(0, INK_RED);
    }
    if (reading && !result && iris == IRIS_OPEN) read_log();
    if (beat && !result){
      result = beat;
      beat = 0;
      iris_go(0, INK_ROSE);
    }
    /* The song, and what IDLE says when it is over; then it is over. */
    if (afterwards == 1 && !ending_sings()){
      afterwards = 2;
      save.sung = save.finished;
      save_mark(&save.heard[REGION_HUB_HALL * 2], BEAT_LAST);
      story_raise(REGION_HUB_HALL, BEAT_LAST);
    } else if (afterwards == 2 && !story_busy() && !result){
      result = FINISHED;
      iris_go(0, INK_TEAL);
    }
    if (who == BY_PLAYER) save.ticks += ticks;
    game_pass(ticks);
    if (who == BY_PLAYER) stream_tick();
    else stream_lamps();
    if (stream_arrived()) arrive(who);
    int arrived = iris_move(ticks);
    if (result && iris == 0) break;
    if (arrived && iris == 0){
      /* Died. Whoever dies again without doing anything was put back into the
       * danger itself, and only a fresh start gets them out. */
      if (!acted || !world_recall()){
        stream_again();
        world_store();
      }
      acted = 0;
      safe = 0;
      save.deaths++;
      iris_go(IRIS_OPEN, INK_AMBER);
    } else if (arrived){
      input_calm();
      story_draw(STORY_ANEW);        /* the iris has wiped over it */
    }
    if (bored > BORED_TICKS && who == BY_PLAYER && !you[0].bench){
      remark(STORY_WAITING);
      bored = -BORED_TICKS;
    }
    if (iris == IRIS_OPEN){
      if (who != BY_PLAYER) prompt("any key", who == BY_IDLE ? "I know now" : "enough");
      else if (you[0].dead) prompt(0, 0);
      else teach(ticks, &in);
      if (who == BY_PLAYER) draw_name(stream_region(), ticks);
      draw_line(ticks);
      figures();
      if (ending_sings()) ending_tick(ticks);
      else {
        story_draw(STORY_ALONG);
        game_subtitle();
      }
      if (you[0].dead > 1) view_shade(20, 22, 40, 8, 2);
      if (prompt_wide) view_shade((HUD_COLS - prompt_wide) >> 1, prompt_row - 1, prompt_wide, 4, 1);
    }
    hud_heat(you[0].dead || result || iris != IRIS_OPEN ? 0 : (you[eyes].burn + 3) / 6);
    aim();
    hums();
    draw_split(ticks);
    view_player();
  }
  clean();
  for (int i = 0; i < HUMS; i++) audio_hum(i, 0);
  return result;
}

/* Play the recording of the region the player is in, which begins at its start,
 * in the state it had when it was recorded. Nothing of it is remembered. */
static int rehearse(int who){
  int slot = SLOT_OF(you[0].pos[0]);
  int region = stream_region();
  int had = tools;
  int cut = opened;
  int number = last_number;
  int memory = world_memory[region];
  if (tape_load(region)) return LEAVE;
  world_memory[region] = 0;
  world_alone = 1;
  world_close(slot);
  crew_wait();
  cleft_windows(slot);
  world_new();
  world_open(slot);
  world_enter(slot);
  things_forget(slot);
  int result = play(who);
  world_alone = 0;
  tools = had;
  opened = cut;
  last_number = number;
  world_memory[region] = memory;
  return result;
}

/* After the end one goes on as before it, to look for what is left. */
static void afterwards_go_on(void){
  if (visiting) return;
  world_memory[REGION_KERNEL_DESK] &= ~(MEMORY_SOLVED | MEMORY_RETURNED);
  save.region = REGION_HUB_HALL;
  save.gate = 3;
  save.tools = 3;
  save.number = last_number;
  save.clefts = opened;
  for (int i = 0; i < MAX_REGIONS; i++) save.memory[i] = world_memory[i];
  save_store();
}

/* Go on until the player leaves. */
static void journey(void){
  afterwards = 0;
  beat = 0;
  while (1){
    int result = play(BY_PLAYER);
    story_stop();
    /* Once the song has been sung it is over, even if somebody leaves while IDLE
     * is still speaking. */
    if (result == FINISHED || afterwards == 2){
      afterwards_go_on();
      if (result == FINISHED || result == LEAVE) return;
    }
    /* In the middle of the song: they hear it from its beginning when they come
     * back. */
    if (ending_sings()){
      ending_stop();
      game_music(stream_region());
    }
    afterwards = 0;
    if (result == LEAVE) break;
    if (result == PARTED){
      ending_return();
      continue;
    }
    if (result == TRAVEL){
      /* What they have on them goes along; and whoever got up from the desk with
       * empty hands finds the tool in them again. */
      int number = last_number;
      int cut = opened;
      if (stream_begin(travel_to, 1, meanwhile)) return;
      tools = 3;
      last_number = number;
      opened = cut;
      arrive(BY_PLAYER);
      continue;
    }
    if (result == WATCH){
      story_remark(stream_region(), STORY_WATCH);
      rehearse(BY_IDLE);
      story_stop();
      story_remark(stream_region(), STORY_NOW_YOU);
    }
    stream_again();
  }
  remember();
}

void game_run(void){
  if (save.region < 0 && !save.finished) ending_before();
  while (1){
    for (int i = 0; i < MAX_REGIONS; i++) world_memory[i] = save.memory[i];
    at_title = 1;
    int choice = title_run();
    at_title = 0;
    if (choice == TITLE_LEAVE){
      save_store();
      return;
    }
    if (choice == TITLE_NEW) save_begin();
    int fresh = save.region < 0;
    world_new();
    for (int i = 0; i < MAX_REGIONS; i++) world_memory[i] = save.memory[i];
    if (stream_begin(fresh ? REGION_START : save.region, fresh ? -1 : save.gate, meanwhile)) return;
    if (!fresh){
      tools = save.tools;
      last_number = save.number;
      remark(STORY_BACK);
    }
    opened = save.clefts;
    arrive(BY_PLAYER);
    journey();
  }
}

void game_visit(int region, char* tape){
  world_new();
  world_alone = 1;                   /* its start says what they have in their hand */
  int failed = stream_begin(region, -1, meanwhile);
  world_alone = 0;
  if (failed) return;
  visiting = 1;
  if (tape){
    char path[64];
    hud_put(hud_put(hud_put(path, "/cleave2/data/"), tape), ".dem");
    acting = !tape_open(path);
  }
  arrive(BY_PLAYER);
  journey();
}

/* ---- Watching all of it, with figures ---- */

/* What game_watch saw: ticks, refreshes, pictures and jiffies of drawing for
 * each region. */
struct Watched {
  int region;
  int ticks;
  int refreshes;
  int pictures;
  int busy;
};
static struct Watched watched[MAX_REGIONS];
static int nwatched;

void game_watch(int region){
  for (int n = region < 0 ? 0 : region; n < (region < 0 ? region_count : region + 1); n++){
    struct Watched* s = &watched[nwatched];
    if (tape_load(n)) continue;
    iris_shut();
    world_new();
    if (stream_begin(n, -1, meanwhile)) return;
    s->region = n;
    s->ticks = world->time;
    s->refreshes = get_vga_frame_counter();
    s->pictures = crew_shown();
    s->busy = crew_busy();
    int result = rehearse(BY_FILM);
    s->ticks = world->time;
    s->refreshes = get_vga_frame_counter() - s->refreshes;
    s->pictures = crew_shown() - s->pictures;
    s->busy = crew_busy() - s->busy;
    if (nwatched < MAX_REGIONS - 1) nwatched++;
    if (result == LEAVE) return;
  }
}

void game_close(void){
  input_close();
  crew_blank();
  crew_stop();
  audio_stop();
  hud_close();
  plat_shared_forget();
}

int game_report(int* failures){
  int lines = nwatched;
  int args[5];
  *failures = 0;
  if (stream_broken() >= 0){
    args[0] = (int)region_list[stream_broken()].name;
    plat_log("cleave2: /cleave2/data/%s.lvl is missing or damaged\n", args);
    (*failures)++;
    lines++;
  }
  for (int i = 0; i < nwatched; i++){
    struct Watched* s = &watched[i];
    args[0] = (int)region_list[s->region].name;
    args[1] = s->ticks;
    args[2] = s->pictures * 600 / fx_max(s->refreshes, 1) / 10;
    args[3] = s->pictures * 600 / fx_max(s->refreshes, 1) % 10;
    args[4] = s->busy / fx_max(s->pictures, 1);
    plat_log("cleave2: %s: %d ticks, %d.%d pictures/s, %d jiffies a picture\n", args);
  }
  return lines;
}
