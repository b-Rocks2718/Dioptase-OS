/* Moments in which the eye leaves us (scene.h). A shot is two places for the eye and two for what it looks at; everything
 * between them is a soft way from one to the other. */
#include "scene.h"

static struct Shot shots[SHOTS_MOST];
static int count;
static int now;
static int beat;
static int held;                     /* beats that somebody has held a key */
static void (*on_cut)(int shot);

/* Not 0 while a scene is shown: how many shots it has. */
int scene_runs(void){ return count; }

void scene_stop(void){
  if (!count) return;
  count = 0;
  me.cut = 1;
}

void scene_play(struct Shot* s, int n, void (*cut)(int shot)){
  count = fx_min(n, SHOTS_MOST);
  for (int i = 0; i < count; ++i) shots[i] = s[i];
  now = 0;
  beat = 0;
  held = 0;
  on_cut = cut;
  me.cut = 1;
  if (cut) cut(0);
}

void shot_round(struct Shot* s, int x, int y, int z, int yaw, int turn, int far, int high, int beats){
  s->from[0] = x + BYDIR(M(far), fx_cos(yaw));
  s->from[1] = y + BYDIR(M(far), fx_sin(yaw));
  s->to[0] = x + BYDIR(M(far), fx_cos(yaw + turn));
  s->to[1] = y + BYDIR(M(far), fx_sin(yaw + turn));
  s->from[2] = s->to[2] = z + M(high);
  s->see0[0] = s->see1[0] = x;
  s->see0[1] = s->see1[1] = y;
  s->see0[2] = s->see1[2] = z;
  s->beats = beats;
}

void scene_beat(struct Input* in){
  if (!count) return;
  held = in->held & ~(IN_LIST_UP | IN_LIST_DOWN) ? held + 1 : 0;
  if (++beat < shots[now].beats && held < 60) return;
  beat = 0;
  held = held < 60 ? held : 0;
  if (++now < count){
    me.cut = 1;
    if (on_cut) on_cut(now);
  } else scene_stop();
}

void eye_look(struct Camera* c, int* from, int* at, int roll){
  int dx = (at[0] - from[0]) >> 8, dy = (at[1] - from[1]) >> 8, dz = (at[2] - from[2]) >> 8;
  int yaw = fx_atan2(dy, dx), pitch = fx_atan2(dz, fx_hypot(dx, dy));
  if (pitch > 32767) pitch -= 65536;
  pitch = fx_clamp(pitch, -DEGREES(50), DEGREES(50));
  int cy = fx_cos(yaw), sy = fx_sin(yaw), cp = fx_cos(pitch), sp = fx_sin(pitch), cr = fx_cos(roll), sr = fx_sin(roll);
  int r[3], u[3];
  r[0] = sy;
  r[1] = -cy;
  r[2] = 0;
  u[0] = -(cy * sp >> 14);
  u[1] = -(sy * sp >> 14);
  u[2] = cp;
  c->x = from[0];
  c->y = from[1];
  c->z = fx_max(from[2], land_surface(from[0], from[1]) + M(3));
  c->ahead[0] = (short)(cy * cp >> 14);
  c->ahead[1] = (short)(sy * cp >> 14);
  c->ahead[2] = (short)sp;
  for (int i = 0; i < 3; ++i){
    c->right[i] = (short)((r[i] * cr - u[i] * sr) >> 14);
    c->up[i] = (short)((u[i] * cr + r[i] * sr) >> 14);
  }
  c->focal = FOCAL;
}

void scene_eye(struct Camera* c){
  struct Shot* s = &shots[now];
  int from[3], at[3];
  int k = beat * 256 / fx_max(s->beats, 1);
  k = k * k * (768 - 2 * k) >> 16;
  for (int i = 0; i < 3; ++i){
    from[i] = s->from[i] + ((s->to[i] - s->from[i]) >> 8) * k;
    at[i] = s->see0[i] + ((s->see1[i] - s->see0[i]) >> 8) * k;
  }
  eye_look(c, from, at, 0);
}
