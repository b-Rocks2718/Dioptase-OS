/* THE SHALLOWS: five creatures on stilts of two hundred metres at the edge of the surf. They run after every wave that goes
 * out and flee from every one that comes in, and stab at what glitters after having held their shadow over it for a while.
 * Whoever flies between their legs should not glitter. */
#include "region.h"
#include "giant.h"
#include "tower.h"
#include "land_load.h"
#include "spark.h"
#include "mission.h"

/* ---- The Runners at the surf edge (stages 0..3) ---- */

#define RUNNERS 5
#define RUNNER_CYCLE 540             /* 9.0 s wave-and-sprint cycle */
#define STAB_WARN 51                 /* 0.85 s stationary shadow before needle strike */
#define STAB_HOLD 16                 /* beats the needle stays plunged in the ground */
#define RUNNER_HEIGHT M(195)         /* colossal 200 m tall stilt silhouettes */

struct Runner {
  int x;                             /* 16.16 m */
  int y;
  int home_x;
  int stab_x;                        /* target on the wet wash */
  int stab_y;
  int stab_beat;                     /* 0 running, 1..STAB_WARN warning, >STAB_WARN plunging */
  int stab_hit;                      /* 1 if this strike already hit our plane */
  int stride;                        /* gait phase */
};
static struct Runner runner[RUNNERS];
static short runner_x0[RUNNERS] = {2840, 3230, 3620, 4010, 4400};

/* ---- Runners update and drawing ---- */

static void runners_beat(void){
  if (mission.number == 11) return;  /* there they have a file of their own (m_stilts.c) */
  if (g_time >= 4 * 256){
    audio_hum(HUM_RUNNERS, 0);
    return;
  }
  /* Wave tide-wash sweeps north/south together across the barrier sandbar. */
  int ph = g_ticks % RUNNER_CYCLE;
  /* 0..240: wave goes out (Runners dash south into the wash and stab);
   * 240..540: wave comes in (all five flee north in unison!). */
  int wash_y = ph < 240
      ? M(1470) - (M(210) * ph / 240)
      : M(1260) + (M(210) * (ph - 240) / 300);
  int nearest = 2000;
  for (int k = 0; k < RUNNERS; ++k){
    struct Runner* r = &runner[k];
    int far = us_far(r->x, r->y);
    if (far < nearest) nearest = far;
    if (r->stab_beat){
      ++r->stab_beat;
      if (r->stab_beat == STAB_WARN){
        /* Needle strikes the glittering spot where the shadow stood for 0.85 s! */
        int z = land_surface(r->stab_x, r->stab_y);
        spark_burst(r->stab_x, r->stab_y, z + M(1), PER_BEAT(2200), 22, 48, 140, 0xFFE, SPARK_SPRAY);
        if (far < 600) audio_effect(SFX_DROP_WATER, 200 - far / 4);
        if (!r->stab_hit && !me.falling && us_far(r->stab_x, r->stab_y) < 16 && me.bird.above < M(140)){
          if (me_hurt(r->stab_x, r->stab_y, me.bird.z)) r->stab_hit = 1;
        }
      } else if (r->stab_beat >= STAB_WARN + STAB_HOLD){
        r->stab_beat = 0;
      }
      continue;
    }
    /* Follow the wave wash in unison with slight individual weave. */
    int gy = wash_y + (fx_sin(g_ticks * 120 + k * 11000) * 14);
    int gx = r->home_x + (fx_cos(g_ticks * 90 + k * 13000) * 35);
    int dx = gx - r->x, dy = gy - r->y;
    int dist = fx_hypot(dx, dy);
    int spd = ph >= 240 ? PER_BEAT(2800) : PER_BEAT(2400);
    if (dist > M(6)){
      r->x += fx_muldiv(dx, spd, dist);
      r->y += fx_muldiv(dy, spd, dist);
      r->stride += 1800;
      if ((r->stride & 65535) < 1800 && far < 550) audio_effect(SFX_RUNNER_STEP, 150 - far / 5);
    }
    /* While chasing a receding wave, pause to stab for what glitters (or our plane). */
    if (ph > 55 && ph < 210 && (g_ticks + k * 73) % 130 == 0 && far < 750){
      r->stab_beat = 1;
      r->stab_hit = 0;
      if (far < 130 && me.bird.above < M(90)){
        /* Stabs where our plane just was — gives a full 0.85 s shadow warning! */
        r->stab_x = me.bird.x;
        r->stab_y = me.bird.y;
      } else {
        r->stab_x = r->x + spark_about(M(26));
        r->stab_y = r->y - M(18);
      }
    }
  }
  audio_hum(HUM_RUNNERS, nearest < 750 ? 220 - nearest * 220 / 750 : 0);
}

/* By day only, and not in the mission that has walkers of its own. */
static void runners_draw(struct Frame* f){
  if (mission.number == 11) return;
  if (g_time >= 4 * 256) return;
  for (int k = 0; k < RUNNERS; ++k){
    struct Runner* r = &runner[k];
    int gz = land_surface(r->x, r->y);
    int far;
    if (!in_sight(f, r->x, r->y, gz + M(95), M(210), &far) || far > M(2400)) continue;
    int body_z = gz + RUNNER_HEIGHT;
    int dip = r->stab_beat > STAB_WARN ? M(42) : r->stab_beat ? M(16) * r->stab_beat / STAB_WARN : 0;
    int hip_z = body_z - dip;
    /* Two 200 m jointed stilt legs stepping along the surf. */
    for (int side = -1; side <= 1; side += 2){
      int step = fx_sin(r->stride + (side > 0 ? ANGLE_HALF : 0));
      int hip[3], knee[3], foot[3];
      hip[0] = r->x + side * M(11);
      hip[1] = r->y;
      hip[2] = hip_z;
      foot[0] = r->x + side * M(15);
      foot[1] = r->y + (r->stab_beat ? 0 : BYDIR(M(24), step));
      foot[2] = land_surface(foot[0], foot[1]) + (r->stab_beat ? 0 : fx_max(0, step) * 4);
      /* Classic reversed bird-stilt ankle joint halfway up. */
      knee[0] = (hip[0] + foot[0]) / 2;
      knee[1] = (hip[1] + foot[1]) / 2 + M(14);
      knee[2] = (hip[2] + foot[2]) / 2 + M(12);
      stroke_add(f, hip, knee, 280, 190, 0x456, STROKE_LIT);
      stroke_add(f, knee, foot, 190, 120, 0x345, STROKE_LIT);
    }
    /* High pale body and folded wings against the sky. */
    int chest[3], tail[3], head[3], wing_l[3], wing_r[3], tip[3];
    chest[0] = r->x; chest[1] = r->y - M(24); chest[2] = hip_z + M(12);
    tail[0] = r->x;  tail[1] = r->y + M(42);  tail[2] = hip_z + M(20);
    stroke_add(f, tail, chest, 1900, 2900, 0xDDD, STROKE_LIT);
    wing_l[0] = r->x - M(18); wing_l[1] = r->y + M(14); wing_l[2] = hip_z + M(24);
    wing_r[0] = r->x + M(18); wing_r[1] = r->y + M(14); wing_r[2] = hip_z + M(24);
    stroke_add(f, wing_l, chest, 1400, 2100, 0xBBC, STROKE_LIT);
    stroke_add(f, wing_r, chest, 1400, 2100, 0xBBC, STROKE_LIT);
    head[0] = r->x; head[1] = r->y - M(44); head[2] = hip_z + M(22) - dip / 2;
    stroke_add(f, chest, head, 1500, 1200, 0xEEF, STROKE_LIT);
    /* Long needle beak: hovers during 0.85 s telegraph, then stabs straight into the ground shadow! */
    if (r->stab_beat){
      int sz = land_surface(r->stab_x, r->stab_y);
      /* Stationary dark ground shadow + bright pulsing warning ring for 0.85 s. */
      glow_add(f, r->stab_x, r->stab_y, sz + CM(50), 2600, 0x222, GLOW_PUFF);
      if (r->stab_beat < STAB_WARN){
        int ring = 1400 + ((STAB_WARN - r->stab_beat) * 35);
        glow_add(f, r->stab_x, r->stab_y, sz + M(1), ring, 0x6EF, GLOW_RING);
        tip[0] = r->stab_x;
        tip[1] = r->stab_y;
        tip[2] = sz + M(68) - M(18) * r->stab_beat / STAB_WARN;
      } else {
        tip[0] = r->stab_x;
        tip[1] = r->stab_y;
        tip[2] = sz;
      }
      stroke_add(f, head, tip, 420, 110, 0x223, STROKE_COVERS);
    } else {
      tip[0] = r->x; tip[1] = r->y - M(64); tip[2] = hip_z - M(26);
      stroke_add(f, head, tip, 380, 100, 0x223, STROKE_LIT);
    }
    /* Ground shadow directly beneath the Runner so its height reads on the mirror sand. */
    glow_add(f, r->x, r->y, gz + CM(40), 3200, 0x334, GLOW_PUFF);
  }
}

/* ---- Region entry points ---- */

void flats_open(void){
  tower_open();
  for (int k = 0; k < RUNNERS; ++k){
    runner[k].home_x = M(runner_x0[k]);
    runner[k].x = runner[k].home_x;
    runner[k].y = M(1360);
    runner[k].stab_x = runner[k].x;
    runner[k].stab_y = runner[k].y;
    runner[k].stab_beat = 0;
    runner[k].stab_hit = 0;
    runner[k].stride = k * 13000;
  }
}

/* The Strider goes its round here, too. */
void flats_beat(void){
  tower_world_beat();
  runners_beat();
}

/* The Strider is drawn with the giants. */
void flats_draw(struct Frame* f){ runners_draw(f); }
