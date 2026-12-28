/* THE GREEN HALL in the Caldera: a vault of crystal that one can fly into. Inside the light is green, everything rings, and
 * its walls push back. It is a bottle, but in a race its far end is open. */
#include "region.h"
#include "race.h"
#include "land_load.h"
#include "figures.h"
#include "figure_format.h"
#include "spark.h"

/* ---- Green Hall geometry (matches green_hall.py and lastsea.py) ---- */

#define HALL_X M(7060)
#define HALL_Y M(5520)
#define HALL_FLOOR M(316)
#define HALL_OPEN_X (-140)           /* metres from HALL_X: open broken west mouth */
#define HALL_BODY_X 92               /* end of full-width cylinder before shoulder narrows */
#define HALL_NECK_X 123              /* narrow neck start; closed backstop sits just ahead */
#define HALL_END_X 140
#define HALL_HALF_W 37
#define HALL_HEIGHT 48
#define NECK_HALF_W 14
#define NECK_HEIGHT 17

/* ---- Persistent local state, reset in lastsea_open ---- */

static int hall_inside;              /* 1 while our plane is inside the glass vault */
static int hall_veil;                /* 0..256 smoothed emerald tint and reverb mix */
static int hall_knock;               /* cooldown between glass wall contact chimes */
static int last_room;                /* last audio_room sent by this region */

/* Half-width and arch height (metres) of the Green Hall at local x `ux` (-140..+140). */
static void hall_section(int ux, int* rw, int* rh){
  if (ux <= HALL_BODY_X){
    *rw = HALL_HALF_W;
    *rh = HALL_HEIGHT;
  } else if (ux < HALL_NECK_X){
    int k = (ux - HALL_BODY_X) * 256 / (HALL_NECK_X - HALL_BODY_X);
    *rw = HALL_HALF_W - ((HALL_HALF_W - NECK_HALF_W) * k >> 8);
    *rh = HALL_HEIGHT - ((HALL_HEIGHT - NECK_HEIGHT) * k >> 8);
  } else {
    *rw = NECK_HALF_W;
    *rh = NECK_HEIGHT;
  }
}

/* Normalized squared radial distance inside the hall cross-section: 65536 is the glass skin. */
static int hall_ellip(int vy, int vz, int rw, int rh){
  int ny = vy * 256 / fx_max(rw, 1);
  int nz = fx_max(vz, 0) * 256 / fx_max(rh, 1);
  return ny * ny + nz * nz;
}

/* Nobody has been in the hall yet. */
void lastsea_open(void){
  hall_inside = 0;
  hall_veil = 0;
  hall_knock = 0;
  last_room = -1;
}

/* Keep our plane inside the Green Hall vault, block clipping from outside, and update room audio. */
static void hall_beat(void){
  struct Bird* b = &me.bird;
  if (hall_knock) --hall_knock;
  int ux = (b->x - HALL_X) >> 16;
  int vy = (b->y - HALL_Y) >> 16;
  int vz = (b->z - HALL_FLOOR) >> 16;
  int rw = HALL_HALF_W, rh = HALL_HEIGHT;
  hall_section(ux, &rw, &rh);
  int q = hall_ellip(vy, vz, rw, rh);

  /* Enter through the broken open western mouth; exit cleanly out the same end. */
  if (!hall_inside){
    if (ux >= HALL_OPEN_X - 2 && ux <= HALL_OPEN_X + 24 && q < 60000 && vz >= -2){
      hall_inside = 1;
    } else if (ux > HALL_OPEN_X + 4 && ux < HALL_END_X + 4 && vz < rh + 5 && q < 68000){
      /* Outside the glass vault: push our plane smoothly up and off the outer shell. */
      int target_z = HALL_FLOOR + M(rh + 5);
      int ny = vy * 256 / fx_max(rw, 1);
      if (fx_abs(ny) < 230){
        int arch = (int)fx_isqrt((unsigned)fx_max(0, 65536 - ny * ny));
        target_z = HALL_FLOOR + M((rh * arch >> 8) + 4);
      }
      if (b->z < target_z) b->z = target_z;
      if (b->climb < DEGREES(12)) b->climb = DEGREES(12);
      if (!hall_knock){
        audio_effect(SFX_DROP_SHELL, 140);
        hall_knock = 28;
      }
    }
  } else {
    if (ux < HALL_OPEN_X - 4 || (race_active() && ux > HALL_END_X + 2)){
      hall_inside = 0;
    } else {
      /* Cushion the curved glass walls and vault roof so our plane stays smoothly inside. */
      if (q > 46000){
        int r = fx_max((int)fx_isqrt((unsigned)q), 1);
        int push = (r - 214) * 320;
        b->y -= vy * push;
        if (vz > 6) b->z -= vz * push;
        if (q > 54000){
          /* Firm glass boundary: clamp back inside and nudge path away from the glass. */
          int scale = 232 * 256 / r;
          b->y = HALL_Y + ((b->y - HALL_Y) / 256) * scale;
          if (vz > 4) b->z = HALL_FLOOR + ((b->z - HALL_FLOOR) / 256) * scale;
          if (vz > rh * 2 / 3 && b->climb > -DEGREES(6)) b->climb -= DEGREES(2);
          if (vy > 10 && fx_sin(b->yaw) > 0) b->yaw = (b->yaw - DEGREES(3)) & ANGLE_MASK;
          if (vy < -10 && fx_sin(b->yaw) < 0) b->yaw = (b->yaw + DEGREES(3)) & ANGLE_MASK;
          if (!hall_knock){
            audio_effect(SFX_DROP_SHELL, 120);
            spark_burst(b->x, b->y, b->z, PER_BEAT(800), 8, 28, 60, 0x5E7, SPARK_LIGHT);
            hall_knock = 26;
          }
        }
      }
      /* Cushion and turn back before the narrow closed eastern neck (open portal during races). */
      if (!race_active() && ux > HALL_BODY_X + 12){
        if (fx_cos(b->yaw) > 0){
          int turn = vy >= 0 ? -DEGREES(4) : DEGREES(4);
          b->yaw = (b->yaw + turn) & ANGLE_MASK;
        }
        if (ux > HALL_NECK_X - 4){
          b->x = HALL_X + M(HALL_NECK_X - 4);
          if (fx_cos(b->yaw) > 0) b->yaw = (ANGLE_HALF - b->yaw) & ANGLE_MASK;
          if (!hall_knock){
            audio_effect(SFX_DROP_SHELL, 140);
            hall_knock = 28;
          }
        }
      }
      /* Subtle floating emerald dust motes in the shafts of green light. */
      if (g_ticks % 8 == 0)
        spark_new(b->x + spark_about(M(34)), b->y + spark_about(M(22)), HALL_FLOOR + M(4) + spark_random(M(24)),
                  0, 0, 450, 75, 42, 0x5E7, SPARK_FLOAT);
    }
  }

  /* Smooth veil intensity: full green light inside, tapering softly across the broken mouth. */
  int goal = 0;
  if (hall_inside) goal = ux < HALL_OPEN_X + 24 ? fx_clamp((ux - HALL_OPEN_X + 4) * 256 / 28, 48, 256) : 256;
  hall_veil = fx_toward(hall_veil, goal, 16);

  /* Acoustic room: glassy hall inside, canyon resonance along the Grey Wall, open air outside. */
  int want_room = ROOM_OPEN;
  if (hall_veil > 64) want_room = ROOM_HALL;
  else if (b->x > M(450) && b->x < M(3350) && b->y > M(5300) && b->y < M(6000) && b->z < M(580)) want_room = ROOM_CANYON;
  if (want_room != last_room){
    audio_room(want_room);
    last_room = want_room;
  }
}

/* The hall is all that this region does. */
void lastsea_beat(void){
  hall_beat();
}

/* Draw the emerald Green Hall vault . */
static void hall_draw(struct Frame* f){
  int far;
  if (in_sight(f, HALL_X, HALL_Y, HALL_FLOOR + M(20), M(160), &far) && far < M(1300)){
    struct FigureDraw* d = figure_add(f, FIG_GREEN_HALL, 0, HALL_X, HALL_Y, HALL_FLOOR);
    figure_turn(d, 0, 0, 0);
    d->shine = 220;
    d->parts = FIG_PARTS_EXPLICIT;
  }
  if (hall_veil > 16){
    /* Bottle-green glass veil: rich and emerald without washing out ink contrast on paper. */
    f->tint = 0x272;
    f->tint_by = fx_clamp(hall_veil * 2 / 256, 1, 2);
  }
}

/* See hall_draw. */
void lastsea_draw(struct Frame* f){ hall_draw(f); }
