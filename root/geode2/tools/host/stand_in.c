/* What the game needs from the crew and the sound, for programs on the development
 * machine: jobs are done at once, and what would be heard is counted or told. */
#include "host.h"
#include "../../geo.h"
#include "../../crew.h"
#include "../../win.h"
#include "../../audio.h"
#include "../../input.h"

int stand_in_tell;                   /* 1: say what is heard */
int stand_in_heard[SFX_COUNT];
int stand_in_moment;                 /* the last one */
int stand_in_music;
int stand_in_layers;
int input_speed = 5;
int input_invert;
int input_edge = 1;
int input_pages;

void land_rows(int seed, int z0, int z1);

void crew_job(int job, int step, int pieces){
  for (int i = 0; i < pieces; ++i){
    if (job == JOB_LIGHT) light_piece(step, i);
    else if (job == JOB_COLUMNS) world_rows(i * 8, i * 8 + 8);
    else if (job == JOB_FACES){
      light_day(i * 2, i * 2 + 2);
      light_faces(i * 2, i * 2 + 2);
    } else if (job == JOB_SHADE) tables_shade(i * 4, i * 4 + 4, step);
    else if (job == JOB_RELIGHT) light_work();
    else if (job == JOB_LAND) land_rows(step, i * 8, i * 8 + 8);
    else if (job == JOB_TILE) win_piece(step, i);
  }
}
void crew_later(int job, int step, int pieces){ crew_job(job, step, pieces); }
int crew_later_left(void){ return 0; }
void crew_settle(void){ }
int crew_alone(void){ return 1; }
int* crew_late(void){ static int none[6]; return none; }
void crew_wait(void){ }

void audio_effect(int sound, int loud){
  stand_in_heard[sound] += 1;
  if (stand_in_tell && loud > 30) printf("  (sound %d, %d)\n", sound, loud);
}
void audio_moment(int moment, int world){
  stand_in_moment = moment;
  if (stand_in_tell) printf("  (moment %d of world %d)\n", moment, world);
}
void audio_levels(int music, int effects){ if (stand_in_tell) printf("  (levels %d %d)\n", music, effects); }
void audio_music(int piece){ stand_in_music = piece; }
void audio_layers(int mask){ stand_in_layers = mask; }
int audio_music_time(void){ return -1; }
void audio_hum(int which, int near){ if (which < 0 && near) printf("hum?\n"); }
void audio_room(int kind){ if (kind < 0) printf("room?\n"); }
