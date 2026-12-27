/* The photographer (photo.h). When the car is in the zone of a camera and does there what this camera waits
 * for, the next picture is drawn from beside the road; a quarter of its points each way go into the album,
 * and for most of a second the game stands still and shows it, white with the flash at first, with a white
 * margin of paper round it. The album has a file of its own: it is written when a photograph is taken, while
 * nothing moves anyway. */
#include "photo.h"
#include "thing.h"
#include "things.h"
#include "rival.h"
#include "hud.h"
#include "plat.h"

#define ALBUM_FILE "/overdrive2/photos.dat"
#define ALBUM_BYTES (PHOTOS * PHOTO_WIDE * PHOTO_HIGH * 2)
#define SHOWN_FOR 52                 /* beats */
#define FLASH_FOR 14
#define LOWERED_FOR 200

/* What a camera waits for (tools/kit/kinds.py). */
#define WAITS_ANY 0
#define WAITS_AIR 1
#define WAITS_WALL 2
#define WAITS_SPEED 3
#define WAITS_DRIFT 4

static int shown;
static int wanted;
static int by;                       /* the thing whose camera it was */
static int number;
static int zone;                     /* the thing in whose zone we are, NONE */
static int before;                   /* on which side of its middle we were a beat ago */
static int lowered;
static int lowered_until;
static struct Camera eye;

void photos_load(void){
  /* One that is missing is left out by st.photos; of a file that was cut off what is whole still counts. */
  int whole = plat_read_file(ALBUM_FILE, g_album, ALBUM_BYTES) / (ALBUM_BYTES / PHOTOS);
  st.photos &= (1 << fx_max(whole, 0)) - 1;
}

void photos_open(void){
  shown = wanted = 0;
  zone = lowered = by = NONE;
  /* Whoever has lost a photograph may have it taken again. */
  for (int i = 0; i < g_region.head->nthing; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->kind == THING_PHOTO && !(st.photos >> fx_clamp(t->p[0], 0, PHOTOS - 1) & 1)) st.thing[st.region * THINGS_MAX + i] &= (unsigned char)~1;
  }
}

int photo_runs(void){ return shown; }
int photo_by(void){ return by; }
int photo_wanted(void){ return wanted; }
int photo_lowered(int thing){ return thing == lowered && g_beats < lowered_until; }

/* A direction of any length, made 2.14. */
static void unit(int* v, short* to){
  int x = v[0], y = v[1], z = v[2];
  while (fx_abs(x) > 0x3FFFF || fx_abs(y) > 0x3FFFF || fx_abs(z) > 0x3FFFF){
    x /= 2;
    y /= 2;
    z /= 2;
  }
  x /= 16;
  y /= 16;
  z /= 16;
  int n = fx_max(fx_isqrt((unsigned)(x * x + y * y + z * z)), 1);
  to[0] = (short)(x * DIR_ONE / n);
  to[1] = (short)(y * DIR_ONE / n);
  to[2] = (short)(z * DIR_ONE / n);
}

/* The shutter: from the camera to the car, so near that it fills a good third of the picture. */
static void take(int i){
  struct Thing* t = &g_region.things[i];
  struct Lie* l = &me.car.lie;
  int v[3];
  eye.x = FROM_UNITS(t->x);
  eye.y = FROM_UNITS(t->y);
  eye.z = FROM_UNITS(t->z) + CM(150);
  v[0] = l->x + BYDIR(CM(50), l->up[0]) - eye.x;
  v[1] = l->y + BYDIR(CM(50), l->up[1]) - eye.y;
  v[2] = l->z + BYDIR(CM(50), l->up[2]) - eye.z;
  int far = fx_near_hypot(fx_near_hypot(v[0], v[1]), v[2]) >> 16;
  unit(v, eye.ahead);
  /* Its horizon is level. */
  v[0] = eye.ahead[1] * 16;
  v[1] = -eye.ahead[0] * 16;
  v[2] = 0;
  unit(v, eye.right);
  for (int k = 0; k < 3; ++k){
    int a = (k + 1) % 3, b = (k + 2) % 3;
    eye.up[k] = (short)((eye.right[a] * eye.ahead[b] - eye.right[b] * eye.ahead[a]) >> 14);
  }
  eye.focal = (short)fx_clamp(far * 34, 150, 900);
  eye.edge = t->edge;
  eye.along = FROM_UNITS(t->along);
  st.thing[st.region * THINGS_MAX + i] |= 1;
  number = fx_clamp(t->p[0], 0, PHOTOS - 1);
  by = i;
  shown = 1;
  wanted = 1;
#ifdef SFX_SHUTTER
  audio_effect(SFX_SHUTTER, 240);
#else
  audio_effect(SFX_FLASH, 240);
#endif
}

/* Whether the car does in this beat what a camera waits for. `middle`: it has just passed the middle of the
 * zone. */
static int in_style(struct Thing* t, int middle){
  struct Car* c = &me.car;
  if (t->p[1] == WAITS_AIR) return c->air > 6 && (middle || (c->climb <= 0 && c->at.over > CM(60)));
  if (t->p[1] == WAITS_WALL) return middle && c->lie.up[2] < DIR_ONE / 2;
  if (t->p[1] == WAITS_SPEED) return middle && c->v > SPEED((int)t->p[2]);
  if (t->p[1] == WAITS_DRIFT) return c->slide && fx_abs(c->slip) > DEGREES(16);
  return middle;
}

void photo_near(int i){
  struct Thing* t = &g_region.things[i];
  struct Car* c = &me.car;
  /* Nobody is interrupted in a fight; the last round is none. */
  if (st.thing[st.region * THINGS_MAX + i] & 1 || (rival_duel() && g_rival.who != RIVAL_SEVEN) || me.scene) return;
  int middle = t->along + t->p[4] * UNITS_PER_M;
  int away = TO_UNITS(c->at.along) - middle;
  int half = t->p[3] * UNITS_PER_M / 100;
  if (c->at.edge != t->edge || fx_abs(away) > half){
    if (zone != i) return;
    /* Out of it again, and nothing to photograph. */
    zone = NONE;
    lowered = i;
    lowered_until = g_beats + LOWERED_FOR;
    return;
  }
  int passed = zone == i && (away < 0) != (before < 0);
  zone = i;
  before = away;
  if (!in_style(t, passed)) return;
  zone = NONE;
  take(i);
}

void photo_beat(void){
  shown += 1;
  if (shown <= SHOWN_FOR) return;
  shown = 0;
  by = NONE;
}

void photo_eye(struct Camera* cam){ *cam = eye; }

void photo_draw(struct Frame* f){
  if (wanted) return;                /* this one is kept: nothing over it */
  f->tint = 0xFFF;
  f->tint_by = fx_clamp(16 - shown * 16 / FLASH_FOR, 0, 16);
  hud_box(f, 0, 0, VIEW_W, 9, 0xDEE, 0);
  hud_box(f, 0, VIEW_H - 30, VIEW_W, 30, 0xDEE, 0);
  hud_box(f, 0, 9, 11, VIEW_H - 39, 0xDEE, 0);
  hud_box(f, VIEW_W - 11, 9, 11, VIEW_H - 39, 0xDEE, 0);
  hud_box(f, 11, 9, VIEW_W - 22, 1, 0x9AA, 0);
  hud_box(f, 11, 9, 1, VIEW_H - 39, 0x9AA, 0);
}

void photo_develop(unsigned short* pic){
  unsigned short* to = g_album + number * PHOTO_WIDE * PHOTO_HIGH;
  wanted = 0;
  for (int y = 0; y < PHOTO_HIGH; ++y)
    for (int x = 0; x < PHOTO_WIDE; ++x){
      unsigned short* from = pic + (y * VIEW_W + x) * 4;
      int rb = 0, g = 0;
      for (int row = 0; row < 4; ++row){
        for (int k = 0; k < 4; ++k){
          rb += from[k] & 0xF0F;
          g += from[k] & 0xF0;
        }
        from += VIEW_W;
      }
      /* Blue lies eight bits above red: the sums of sixteen do not touch. */
      *to++ = (unsigned short)((rb >> 4 & 0xF0F) | (g >> 4 & 0xF0));
    }
  st.photos |= 1 << number;
  if (plat_write_file(ALBUM_FILE, g_album, ALBUM_BYTES)){
    static int none[1];
    plat_log("overdrive2: writing /overdrive2/photos.dat failed; is the disk full?\n", none);
  }
  g_keep = 1;
}
