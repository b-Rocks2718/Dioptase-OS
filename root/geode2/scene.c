/* Silent scenes (scene.h): what happened somewhere long ago, acted by figures of light at
 * the very place. The player can walk about among them. */
#include "game.h"
#include "models.h"
#include "scene.h"

static struct Line* running;
/* The place its lines are measured from. */
static int place_x;
static int place_y;
static int place_z;
static int sighted;                  /* 1: a sighting, not a shard */
static int running_shard;            /* shard number of the running scene */
static int since;
static int open_note;                /* first figure's bell note (0..7), or -1 */
static int lit_on;                   /* 1 while a soft ground light burns at the stage */
static int lit_world;
static int lit_x;
static int lit_y;
static int lit_z;
static struct Line* dawn;            /* the line whose light burns now (LINE_DAWN), or NULL */
static int dawn_x;
static int dawn_y;
static int dawn_z;

int scene_running(void){ return running != NULL; }

/* The light of a dawn in a scene goes out. */
static void dawn_off(void){
  if (dawn && lit_world == st.world) light_remove(dawn_x, dawn_y, dawn_z);
  dawn = NULL;
}

/* Extinguish the soft temporary light cast on the ground while a scene plays. */
static void scene_light_off(void){
  dawn_off();
  if (!lit_on) return;
  if (lit_world == st.world) light_remove(lit_x, lit_y, lit_z);
  lit_on = 0;
}

void scene_begin(struct Thing* shard){
  if (running) return;
  scene_light_off();
  running = scene_of(st.world, shard->number);
  if (!running) return;
  int ox = 0;
  int oy = 0;
  int oz = 0;
  open_note = 0;
  if (scene_stage(st.world, shard->number, &ox, &oy, &oz, &open_note)){
    place_x = (ox << FIX_SHIFT) + FIX_HALF;
    place_y = oy << FIX_SHIFT;
    place_z = (oz << FIX_SHIFT) + FIX_HALF;
  } else {
    place_x = shard->x;
    place_y = shard->y;
    place_z = shard->z;
  }
  sighted = 0;
  running_shard = shard->number;
  since = 0;
  HERE->shards |= 1u << shard->number;
  audio_moment(MOMENT_SHARD_START, st.world);
  spark_burst(shard->x, shard->y + FIX_ONE, shard->z, 0xEFF, 50, 5000, 6);
  /* Cast a soft pale light on the ground at the stage so even someone facing away notices. */
  lit_x = place_x >> FIX_SHIFT;
  lit_y = (place_y >> FIX_SHIFT) + 1;
  lit_z = place_z >> FIX_SHIFT;
  if (lit_y < WORLD_H - 2 && (g_blocks[world_get(lit_x, lit_y, lit_z)].flags & BF_SOLID)) lit_y += 1;
  light_add(lit_x, lit_y, lit_z, 11, HUE_ICE);
  lit_world = st.world;
  lit_on = 1;
  /* The light one has touched goes over to it, so that one turns there. */
  int far = fx_near_hypot(place_x - shard->x, place_z - shard->z) >> FIX_SHIFT;
  for (int i = 0; i < 7; ++i) spark_fly(shard->x, shard->y + FIX_ONE, shard->z, place_x, place_y + FIX_ONE + FIX_HALF, place_z, 0xEFF, 45 + far * 4 + i * 9);
}

/* Somebody is there: does the player come near for the first time? */
static void look_for_sightings(void){
  for (int i = 0; i < SIGHTINGS; ++i){
    struct Sighting* s = &sightings[i];
    if (s->world != st.world || (HERE->shards >> s->bit & 1) || (HERE->suns & s->needs) != s->needs) continue;
    int dx = pl.x - (s->x << FIX_SHIFT);
    int dz = pl.z - (s->z << FIX_SHIFT);
    if (fx_near_hypot(dx, dz) > s->near << FIX_SHIFT) continue;
    HERE->shards |= 1u << s->bit;
    running = sighting_lines(i);
    if (!running) continue;
    place_x = (s->x << FIX_SHIFT) + FIX_HALF;
    place_y = s->y << FIX_SHIFT;
    place_z = (s->z << FIX_SHIFT) + FIX_HALF;
    sighted = 1;
    since = 0;
    return;
  }
}

/* Return 1 for scene models that also exist as real props in the game (boat,
 * ladder, bell, lamp, table, etc.) so they render unmistakably as pale cold
 * memories rather than solid usable objects. */
static int is_dream_prop(int who){
  return who == MODEL_ROWING_BOAT || who == MODEL_LADDER || who == MODEL_BELL ||
         who == MODEL_HAND_LAMP || who == MODEL_OAR || who == MODEL_SMALL_TABLE ||
         who == MODEL_WATERING_CAN || who == MODEL_TOOL_BOX || who == MODEL_FIRE_PAN ||
         who == MODEL_KITE || who == MODEL_CANDLE || who == MODEL_BLANKET ||
         who == MODEL_REEL_OF_STRING || who == MODEL_GLASS_FLOAT;
}

/* Return 1 if another line in the running scene carries the same model at `tick`. */
static int has_same_at(struct Line* self, int tick){
  for (struct Line* o = running; o->who >= 0; ++o){
    if (o == self || o->who != self->who) continue;
    if (tick >= o->from && tick < o->to) return 1;
  }
  return 0;
}

#define SHOOT_COLOUR 0x9F9
#define DAWN_REACH 22                /* blocks */
/* Fire one-shot audio, spark, and cold arrival/departure cues for active lines. */
static void line_cues(void){
  for (struct Line* l = running; l->who >= 0; ++l){
    int fx = place_x + l->x0 * 8192;
    int fy = place_y + l->y0 * 8192 + FIX_HALF;
    int fz = place_z + l->z0 * 8192;
    if (l == dawn && since >= l->to - 1) dawn_off();
    if (l->from == since){
      if (l->flag & LINE_DAWN){
        dawn_off();
        dawn = l;
        dawn_x = fx >> FIX_SHIFT;
        dawn_y = fy >> FIX_SHIFT;
        dawn_z = fz >> FIX_SHIFT;
        light_add(dawn_x, dawn_y, dawn_z, DAWN_REACH, HUE_GREEN);
        spark_burst(fx, fy, fz, SHOOT_COLOUR, 60, 6000, 7);
        sound_at(SFX_BRITTLE_SING_0, fx, fy, fz, 255);
      }
      if (l->flag & LINE_BELL){
        int note = (l->flag >> 5) & 7;
        sound_at(SFX_BELL_0 + note, fx, fy, fz, 235);
      }
      if (l->flag & LINE_SPARK){
        int col = (l->flag & LINE_SUN) ? 0xEFF : (l->flag & LINE_GLOW) ? 0x6DF : 0xFEC;
        spark_burst(fx, fy, fz, col, (l->flag & LINE_SUN) ? 55 : 22, 3200, 6);
      }
      /* Pale cold spark shimmer when a dream object first materializes. */
      if (!sighted && is_dream_prop(l->who) && !has_same_at(l, since - 1)){
        spark_burst(fx, fy, fz, 0xFEC, l->who == MODEL_ROWING_BOAT ? 24 : 12, 1800, 4);
      }
    }
    /* Pale cold dissolving sparks when a dream object fades away. */
    if (!sighted && l->to - 1 == since && is_dream_prop(l->who) && !has_same_at(l, l->to)){
      int ex = place_x + l->x1 * 8192;
      int ey = place_y + l->y1 * 8192 + FIX_HALF;
      int ez = place_z + l->z1 * 8192;
      spark_burst(ex, ey, ez, 0xFEC, l->who == MODEL_ROWING_BOAT ? 26 : 14, 1900, 4);
    }
    /* Ongoing cold memory wisps rising off ghostly real-world props (especially boat, ladder, bell). */
    if (!sighted && since >= l->from && since < l->to && is_dream_prop(l->who)){
      int rate = l->who == MODEL_ROWING_BOAT ? 5 : 16;
      if ((since + l->who * 7) % rate == 0){
        int span = fx_max(l->to - l->from, 1);
        int dt = since - l->from;
        int mx = place_x + (l->x0 + (l->x1 - l->x0) * dt / span) * 8192;
        int my = place_y + (l->y0 + (l->y1 - l->y0) * dt / span) * 8192 + FIX_HALF;
        int mz = place_z + (l->z0 + (l->z1 - l->z0) * dt / span) * 8192;
        int spread = l->who == MODEL_ROWING_BOAT ? (FIX_ONE * 2) : FIX_ONE;
        spark(mx + (int)fx_random(&g_seed, spread) - spread / 2,
              my + (int)fx_random(&g_seed, FIX_HALF),
              mz + (int)fx_random(&g_seed, spread) - spread / 2,
              0, 620, 0, 0xFEC, 48, 3);
      }
    }
  }
}

/* Add a luminous halo spot to the frame for glowing scene cues. */
static void scene_halo(struct Frame* f, int x, int y, int z, int size, int colour, int glow){
  if (f->spots >= SPOTS_MAX) return;
  struct Spot* s = &f->spot[f->spots];
  f->spots += 1;
  s->x = x;
  s->y = y;
  s->z = z;
  s->size = (short)size;
  s->colour = (short)colour;
  s->glow = (short)glow;
  s->over = 0;
}

/* A shoot of light from the ground up to where its tip is now, with a light so large
 * around the tip. */
static void shoot_draw(struct Frame* f, struct ModelDraw* tip, int large){
  int y = place_y;
  int bx = tip->x >> FIX_SHIFT;
  int bz = tip->z >> FIX_SHIFT;
  for (int k = 0; k < 4 && (g_blocks[world_get(bx, y >> FIX_SHIFT, bz)].flags & BF_SOLID); ++k) y += FIX_ONE;
  for (int i = 0; y < tip->y; ++i, y += 26000) scene_halo(f, tip->x, y, tip->z, 11 + (fx_sin(g_ticks * 60 - i * 400 & ANGLE_MASK) >> 14), SHOOT_COLOUR, 6);
  scene_halo(f, tip->x, tip->y + FIX_HALF, tip->z, large, SHOOT_COLOUR, 5);
}

void scene_tick(struct Input* in){
  if (!running){
    if (lit_on && lit_world != st.world) lit_on = 0;
    if (g_ticks % 20 == 0) look_for_sightings();
    return;
  }
  /* Sound the opening figure's bell note clearly from the stage so someone with their back turned hears it. */
  if (!sighted && since == 12 && open_note >= 0){
    sound_at(SFX_BELL_0 + (open_note & 7), place_x, place_y + FIX_ONE, place_z, 255);
  }
  line_cues();
  since += 1;
  struct Line* end = running;
  while (end->who >= 0) ++end;
  if (since < end->from && fx_near_hypot(pl.x - place_x, pl.z - place_z) < (sighted ? 90 : 36) << FIX_SHIFT && !(in->pressed & IN_MENU)) return;
  int done = since >= end->from;
  running = NULL;
  scene_light_off();
  if (!sighted){
    if (done) book_unlock_scene(st.world, running_shard);
    audio_moment(MOMENT_SHARD_END, st.world);
  }
}

#define INSIDE 52000                 /* so near a figure's middle one is in it: 0.8 blocks */
void scene_draw(struct Frame* f){
  if (!running) return;
  for (struct Line* l = running; l->who >= 0; ++l){
    if (since < l->from || since >= l->to || f->models == DRAWN_MODELS) continue;
    int span = l->to - l->from;
    if (span < 1) span = 1;
    int t = since - l->from;
    /* Walking stops where the line's way ends; the rest of the time it stands there. */
    struct ModelDraw* m = &f->model[f->models];
    f->models += 1;
    m->model = l->who;
    m->pose = (short)(l->pose + t / fx_max(l->pace, 1) % fx_max(l->poses, 1));
    /* A gesture that is made once stays at its end. */
    if (l->poses > 1 && l->pace >= 22) m->pose = (short)(l->pose + fx_min(t / l->pace, l->poses - 1));
    if (l->pace >= 24 && l->poses <= 3 && span > 300) m->pose = (short)(l->pose + t / l->pace % l->poses);
    m->x = place_x + (l->x0 + (l->x1 - l->x0) * t / span) * 8192 + (((l->x1 - l->x0) * t % span) * 8192 / span);
    m->z = place_z + (l->z0 + (l->z1 - l->z0) * t / span) * 8192 + (((l->z1 - l->z0) * t % span) * 8192 / span);
    m->y = place_y + (l->y0 + (l->y1 - l->y0) * t / span) * 8192 + (((l->y1 - l->y0) * t % span) * 8192 / span);
    /* On the ground, wherever they are, when no vertical motion is specified. */
    if (l->y0 == 0 && l->y1 == 0){
      int bx = m->x >> FIX_SHIFT;
      int bz = m->z >> FIX_SHIFT;
      int y = (m->y + FIX_ONE) >> FIX_SHIFT;
      for (int k = 0; k < 4 && (g_blocks[world_get(bx, y, bz)].flags & BF_SOLID); ++k) y += 1;
      for (int k = 0; k < 4 && !(g_blocks[world_get(bx, y - 1, bz)].flags & BF_SOLID); ++k) y -= 1;
      m->y = y << FIX_SHIFT;
    }
    m->yaw = (short)(l->yaw * 512 / 45 & ANGLE_MASK);
    /* Whoever walks into the middle of them is not to see one from inside. */
    if (fx_near_hypot(m->x - pl.x, m->z - pl.z) < INSIDE && fx_abs(m->y - pl.y) < 2 * FIX_ONE){
      f->models -= 1;
      continue;
    }
    if (sighted){
      /* He is really there. */
      m->hue = HUE_OWN;
      m->bright = 26;
      continue;
    }
    if (l->flag & LINE_SHOOT) shoot_draw(f, m, l->flag & LINE_DAWN ? fx_min(fx_min(t * 6, (l->to - since) * 2), 170) : 26);
    int prop = is_dream_prop(l->who);
    int fade_in = fx_min(t * 7, 255);
    int left = l->to - since;
    int fade_out = (left < 24 && !has_same_at(l, l->to)) ? left * 10 : 255;
    int shimmer = (fx_sin((since * 26 + l->who * 313) & ANGLE_MASK) >> 12);
    if (l->flag & LINE_SUN){
      m->hue = HUE_WARM;
      m->bright = 250;
      scene_halo(f, m->x, m->y + FIX_ONE, m->z, 84, 0xEFF, 6);
    } else if (l->flag & LINE_GLOW){
      m->hue = prop ? HUE_ICE : HUE_WARM;
      m->bright = (unsigned char)fx_clamp(235 + shimmer, 190, 255);
      scene_halo(f, m->x, m->y + FIX_HALF, m->z, 30, prop ? 0xEDF : 0x5BF, 5);
      if (l->flag & LINE_PEARLS){
        int dx = m->x - pl.x;
        int dz = m->z - pl.z;
        int far = fx_max(fx_near_hypot(dx, dz), 1);
        pearls_draw(f, m->x, m->y + FIX_HALF, m->z, fx_div(-dz, far), fx_div(dx, far), (l->flag >> 5 & 7) + 1, 7, 0xFDF, 6);
      }
    } else if (l->flag & LINE_DARK){
      m->hue = HUE_ICE;
      m->bright = 68;
    } else if (prop){
      /* Real-world objects in a scene always appear pale, cold, and dreamlike so
       * nobody confuses them for boardable boats or usable ladders/bells. */
      m->hue = HUE_ICE;
      int base = fx_min(fx_min(fade_in, fade_out), 245);
      m->bright = (unsigned char)fx_clamp(base + shimmer, 90, 255);
      if (l->who == MODEL_ROWING_BOAT){
        scene_halo(f, m->x, m->y + 24000, m->z, 54, 0xFEC, 4);
        scene_halo(f, m->x, m->y + 28000, m->z + FIX_ONE, 36, 0xEFF, 3);
      } else if (l->who == MODEL_LADDER || l->who == MODEL_BELL || l->who == MODEL_SMALL_TABLE){
        scene_halo(f, m->x, m->y + FIX_HALF, m->z, 26, 0xFEC, 3);
      }
    } else {
      m->hue = HUE_ICE;
      /* They come out of the light. */
      int base = fx_min(fx_min(fade_in, fade_out), 220);
      m->bright = (unsigned char)fx_clamp(base, 48, 220);
    }
  }
  if (since % 3 == 0 && !sighted) spark(place_x + fx_random(&g_seed, 8 << FIX_SHIFT) - (4 << FIX_SHIFT), place_y + fx_random(&g_seed, FIX_ONE * 2), place_z + fx_random(&g_seed, 8 << FIX_SHIFT) - (4 << FIX_SHIFT), 0, 300, 0, 0xFEC, 60, 2);
}
