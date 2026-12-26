/* The Obsidian: there is no sun here, and the open black crystal behind the
 * house cannot be lit. Whoever steps inside that empty crystal finds their
 * lamp shrinking quietly down to 3 blocks while they stand there, in stillness. */
#include "game.h"

#define STILL_LAMP (3 << FIX_SHIFT)

static int in_crystal;

void obsidian_begin(void){
  in_crystal = 0;
}

void obsidian_tick(void){
  struct Thing* h = thing_find(THING_HEART, 0);
  if (!h) return;
  /* The empty crystal interior lies immediately south of the heart mark (z+0..z+4). */
  int dx = fx_abs(pl.x - h->x);
  int dy = fx_abs(pl.y - h->y);
  int dz = pl.z - h->z;
  int inside = dx <= (2 << FIX_SHIFT) && dy <= (3 << FIX_SHIFT) && dz >= -FIX_HALF && dz <= (4 << FIX_SHIFT);
  if (inside){
    if (pl.lamp > STILL_LAMP){
      pl.lamp -= 6500;
      if (pl.lamp < STILL_LAMP) pl.lamp = STILL_LAMP;
    }
    if (!in_crystal){
      in_crystal = 1;
      audio_layers(0);
    }
  } else if (in_crystal){
    in_crystal = 0;
    audio_layers(1);
  }
}

/* The empty crystal cannot be lit: what one gives it of one's light flies in, sinks, and is
 * gone, and the lantern is down at once to what it has left whoever stands inside. */
#define GIVEN_LIGHTS 9
void obsidian_heart(void){
  struct Thing* h = thing_find(THING_HEART, 0);
  if (!h) return;
  for (int i = 0; i < GIVEN_LIGHTS; ++i)
    spark_fly(pl.x, pl.y + FIX_ONE, pl.z, h->x, h->y + FIX_HALF, h->z + (2 << FIX_SHIFT), i & 1 ? 0xBDF : 0x7BF, 44 + 7 * i);
  pl.lamp = fx_min(pl.lamp, STILL_LAMP);
  audio_effect(SFX_LAMP_FADE, 200);
}
