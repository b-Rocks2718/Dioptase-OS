/* sound.h on the development machine: silent, but it remembers what was asked
 * for, and can write it down for the renderer. A line that is spoken lasts as long
 * as it takes to read. */
#include <stdio.h>
#include <string.h>
#include "../../num.h"
#include "../../sound.h"
#include "../../script.h"
#include "host.h"

struct HostSound host_sound[64];
int host_sounds;
int host_music;
int host_spoken = -1;
static int speaks_until;

static FILE* heard;                  /* the timeline that is being written, or NULL */
static int heard_from;               /* host_frames when it was begun */
static int loops_asked[LOOPS];       /* the most each was asked for since the last picture */
static int loops_heard[LOOPS];       /* what it last said about each, and about the danger */
static int danger_heard;
#define HEARD_STEP 6                 /* a loop or the danger is mentioned again when it has changed by so much */

void host_hear(char* path){
  if (heard && path) fclose(heard);
  heard = path ? fopen(path, "w") : NULL;
  heard_from = host_frames;
  danger_heard = 0;
  for (int i = 0; i < LOOPS; i++) loops_heard[i] = 0;
  if (heard && host_music) fprintf(heard, "0 music %d\n", host_music);
}

/* The start of a line of the timeline: when, and what. Returns whether one is written. */
static int note(char* order){
  if (!heard) return 0;
  fprintf(heard, "%.3f %s", (host_frames - heard_from) / 60.0, order);
  return 1;
}

int sound_init(void){ return 0; }
void sound_start(void){}
void sound_stop(void){}

void sound_turn(void){
  for (int i = 0; i < LOOPS; i++){
    int loud = loops_asked[i];
    loops_asked[i] = 0;
    if (!heard || (num_abs(loud - loops_heard[i]) < HEARD_STEP && (loud || !loops_heard[i]))) continue;
    loops_heard[i] = loud;
    if (note("loop")) fprintf(heard, " %d %d\n", i, loud);
  }
}

void sound_levels(int voice, int music, int effects){
  if (note("levels")) fprintf(heard, " %d %d %d\n", voice, music, effects);
}

void sound_play(int effect, int loud, int pitch){
  host_sound[host_sounds++ & 63] = (struct HostSound){host_frames, effect, loud, pitch};
  if (note("play")) fprintf(heard, " %d %d %d\n", effect, loud, pitch);
}

void sound_loop(int loop, int loud){ loops_asked[loop] = num_max(loops_asked[loop], loud); }

void sound_music(int piece){
  if (piece != host_music && note("music")) fprintf(heard, " %d\n", piece);
  host_music = piece;
}

void sound_danger(int danger){
  if (!heard || (num_abs(danger - danger_heard) < HEARD_STEP && (danger || !danger_heard))) return;
  danger_heard = danger;
  if (note("danger")) fprintf(heard, " %d\n", danger);
}

void sound_sting(int which){
  if (note("sting")) fprintf(heard, " %d\n", which);
}

static int advises_until;            /* the frame at which advice is over, see sound_advise */

void sound_say(int line){
  host_spoken = line;
  speaks_until = host_frames + 30 + (int)strlen(script_text[line]) * 4;
  advises_until = 0;
  if (note("say")) fprintf(heard, " %d\n", line);
}

void sound_hush(void){
  speaks_until = 0;
  advises_until = 0;
  if (note("hush")) fprintf(heard, "\n");
}

int sound_voice(void){ return host_frames < speaks_until ? 80 : 0; }

/* Advice lasts as long as it takes to read, too, and waits while a line of a tube
 * is spoken; a line that begins ends it, and so does a hush. Its sum goes into the
 * timeline, from which the renderer finds the recording, as the process of the
 * sound would (which says nothing for a text it has no recording of). */
char* host_advice;                   /* the last advice asked for, for tests */

void sound_advise(int stratum, char* text){
  if (!text) return;
  host_advice = text;
  advises_until = host_frames + (int)strlen(text) * 4;
  if (note("advise")) fprintf(heard, " %d %d\n", stratum, num_sum(text));
}

void sound_unadvise(void){
  advises_until = 0;
  if (note("unadvise")) fprintf(heard, "\n");
}

int sound_advising(void){ return host_frames < advises_until && host_frames >= speaks_until; }

void sound_muffle(int amount){
  static int muffled;
  if (amount != muffled && note("muffle")) fprintf(heard, " %d\n", amount);
  muffled = amount;
}
