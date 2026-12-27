/* What the game needs from the parts that only the machine has: sound that is only noted, and
 * regions that nobody else has to load. */
#include "host.h"
#include "../../game.h"
#include "../../body.h"
#include "../../realm.h"

extern int g_sound_at[3];
extern int g_sound_has;

/* The active host player may listen to positional effects at the
 * speaker gain. The callback is synchronous and never retained by audio. */
void (*stand_in_listen)(int, int, int, int, int);
int stand_in_tell;                   /* 1: say what sounds */
int stand_in_heard[SFX_COUNT];
int stand_in_moments[MOMENT_COUNT];
int stand_in_calls;
int stand_in_foreign_strokes;
int stand_in_music;
int stand_in_layers;
static int stand_in_music_at;
static int last_hum[HUM_COUNT];
static int last_room = -1;
static int last_slow = -1;

/* Print direction (degrees, +left/-right), horizontal distance (cm), and height offset (cm). */
static void print_where(int x, int y, int z){
  int dx = x - pl.m.x;
  int dy = y - pl.m.y;
  int dz = z - pl.m.z;
  int far_cm = (fx_near_hypot(dx, dy) >> 8) * 100 / 256;
  int dz_cm = (dz >> 8) * 100 / 256;
  int deg = fx_turn(pl.yaw, fx_atan2(dy, dx)) * 360 / 65536;
  printf(" dir %d far %d dz %d", deg, far_cm, dz_cm);
}

/* Locate the nearest creature or carved stone face currently writing a sign, if any. */
static int writer_where(int* x, int* y, int* z){
  int best = M(48);
  int found = 0;
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->mood != MOOD_WRITE) continue;
    int d = fx_near_hypot(b->m.x - pl.m.x, b->m.y - pl.m.y);
    if (d < best){
      best = d;
      *x = b->m.x;
      *y = b->m.y;
      *z = b->m.z + CM(120);
      found = 1;
    }
  }
  if (g_region.head){
    int n = fx_min(g_region.head->nthing, THINGS_MAX);
    for (int i = 0; i < n; ++i){
      if (g_region.things[i].kind != THING_FACE || !items[i].timer) continue;
      int d = fx_near_hypot(items[i].x - pl.m.x, items[i].y - pl.m.y);
      if (d < best){
        best = d;
        *x = items[i].x;
        *y = items[i].y;
        *z = items[i].z;
        found = 1;
      }
    }
  }
  return found;
}

int audio_init(void){ return 0; }
void audio_start(void){}
void audio_stop(void){}
void audio_turn(void){}
void audio_pad(void){}
void audio_levels(int music, int effects){ (void)music; (void)effects; }
void audio_stroke(int who, int stroke){
  if (who != WHO_STAFF) stand_in_foreign_strokes += 1;
  if (!stand_in_tell) return;
  printf("[%d] stroke %c by %d", g_ticks, "DLRU"[stroke & 3], who);
  int x;
  int y;
  int z;
  if (who != WHO_STAFF && writer_where(&x, &y, &z)) print_where(x, y, z);
  printf("\n");
}
void audio_sign(int who, int sign){
  if (who != WHO_STAFF) stand_in_foreign_strokes += 1;
  if (!stand_in_tell) return;
  printf("[%d] sign %d by %d", g_ticks, sign, who);
  int x;
  int y;
  int z;
  if (who != WHO_STAFF && writer_where(&x, &y, &z)) print_where(x, y, z);
  printf("\n");
}
void audio_slow(int amount){
  if (stand_in_tell && amount != last_slow) printf("[%d] slow %d\n", g_ticks, amount);
  last_slow = amount;
}
void audio_call(int kind, int loud){
  if (loud > 20) stand_in_calls += 1;
  if (stand_in_tell) printf("[%d] call %d at %d\n", g_ticks, kind, loud);
}
int audio_key(int stroke){ return 60 + stroke; }
/* Host stand-in: count heard effects and log loud ones with direction and distance when tracing. */
void audio_effect(int sound, int loud){
  if (stand_in_listen && g_sound_has)
    stand_in_listen(sound, g_sound_at[0], g_sound_at[1], g_sound_at[2], loud);
  if (sound > 0 && sound < SFX_COUNT && loud > 0) stand_in_heard[sound] += 1;
  if (stand_in_tell && loud > 25){
    printf("[%d] effect %d at %d", g_ticks, sound, loud);
    if (g_sound_has) print_where(g_sound_at[0], g_sound_at[1], g_sound_at[2]);
    printf("\n");
  }
}
/* Host stand-in: record triggered musical moments and log them when tracing audio. */
void audio_moment(int moment, int arg){
  if (moment > 0 && moment < MOMENT_COUNT) stand_in_moments[moment] += 1;
  if (stand_in_tell) printf("[%d] moment %d (%d)\n", g_ticks, moment, arg);
}
/* Host stand-in: track the active music piece and reset its synthetic tick clock. */
void audio_music(int piece){
  if (stand_in_tell && piece != stand_in_music) printf("[%d] music %d %d\n", g_ticks, piece, stand_in_layers);
  stand_in_music = piece;
  stand_in_music_at = g_ticks;
}
void audio_layers(int mask){
  if (stand_in_tell && mask != stand_in_layers) printf("[%d] music %d %d\n", g_ticks, stand_in_music, mask);
  stand_in_layers = mask;
}
int audio_music_time(void){ return g_ticks - stand_in_music_at; }
int audio_dry(void){ return 0; }
/* Host stand-in: log significant rises or drops in continuous proximity hum levels. */
void audio_hum(int which, int near){
  if (which < 0 || which >= HUM_COUNT) return;
  int prev = last_hum[which];
  if (stand_in_tell && ((near >= 40 && prev < 40) || near >= prev + 45 || (near < 25 && prev >= 40))){
    printf("[%d] hum %d at %d", g_ticks, which, near);
    if (g_sound_has && near > 0) print_where(g_sound_at[0], g_sound_at[1], g_sound_at[2]);
    printf("\n");
  }
  last_hum[which] = near;
}
/* Host stand-in: log changes to the active room acoustic preset. */
void audio_room(int kind){
  if (stand_in_tell && kind != last_room) printf("[%d] room %d\n", g_ticks, kind);
  last_room = kind;
}

int region_take(char* path, int dark){
  if (region_load(path)) return -1;
  draw_tables(dark & 255, dark >> 8 & 255, dark >> 16 & 255);
  return 0;
}
