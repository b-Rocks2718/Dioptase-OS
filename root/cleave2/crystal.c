/* The crystals of dioptase in which an idle thread lives: a hexagonal prism with
 * a pyramid at either end, turning about its axis; bright while its thread has
 * nothing to do. */
#include "fx.h"
#include "level.h"
#include "render.h"
#include "world.h"
#include "models.h"
#include "shape.h"
#include "things.h"

/* One face of a crystal: a polygon standing at `at` + (c, s) * out, facing
 * (c, s) in the plane but tilted so that it rises by `lean` (Q30 sine) from
 * the horizontal. bright is its light, 0..255; glow a colour added to it. */
static void crystal_face(int* at, int c, int s, int out, int z, int lean, int flat, int pts[][2], int n,
                         int skin, int bright, int glow, int* frame, int mask){
  struct Place p;
  int light[6][3];
  p.turned = 1;
  p.scale = 0;
  p.pos[0] = at[0] + fx_mul30(out, c);
  p.pos[1] = at[1] + fx_mul30(out, s);
  p.pos[2] = at[2] + z;
  /* Its normal, the horizontal along it, and what is left. */
  p.m[0][0] = MULH(c, flat) << 2;
  p.m[0][1] = MULH(s, flat) << 2;
  p.m[0][2] = lean;
  p.m[1][0] = -s;
  p.m[1][1] = c;
  p.m[1][2] = 0;
  p.m[2][0] = -(MULH(c, lean) << 2);
  p.m[2][1] = -(MULH(s, lean) << 2);
  p.m[2][2] = flat;
  for (int i = 0; i < 6; i++) for (int k = 0; k < 3; k++) light[i][k] = bright;
  model_place(&p, light);
  for (int v = 0; (mask >> v) != 0; v++) if ((mask >> v) & 1){
    model_enter(v);
    model_flat(0, pts, n, skin, frame);
    if (glow) model_flat(300, pts, n, SKIN_GLOW(glow), 0);
  }
}

/* p1 is how fast it turns, p2 which of the four threads it belongs to. */
void crystal_draw(struct Thing* t, int mood){
  int at[3];
  int lo[3];
  int hi[3];
  int pts[4][2];
  int frame[4];
  int i = t->def->p[2] & 3;
  int time = world->time;
  int r = t->def->size[0] >> 1;                  /* corner to axis */
  int apothem = fx_mul30(r, 929887697);          /* cos 30 */
  int half = (t->def->size[2] >> 1) - r;
  int slope = fx_isqrt((r >> 4)*(r >> 4) + (apothem >> 4)*(apothem >> 4)) << 4;
  int flat = fx_div16(r, slope) << 14;           /* of the pyramids' normals */
  int lean = fx_div16(apothem, slope) << 14;
  int float_z = fx_sin(time * 160 + i * 20000) / 14000;
  for (int a = 0; a < 3; a++) at[a] = t->pos[a];
  at[2] += (t->def->size[2] >> 1) + float_z;
  for (int a = 0; a < 3; a++){
    int e = a == 2 ? half + r : r;
    lo[a] = at[a] - e;
    hi[a] = at[a] + e;
  }
  int mask = model_seen(lo, hi, CM(1));
  if (!mask) return;
  int spin = time * (t->def->p[1] ? t->def->p[1] : 90) + i * 9000;
  int* e = seen_views[0].eye.pos;
  int toward = fx_atan2(e[1] - at[1], e[0] - at[0]);
  int say = things_voices[i];
  int breath = (fx_sin(time * 300 + i * 16000) >> 25) + 32;              /* 0..64 */
  int base = 60 + fx_mul16(90 + breath, mood) + say / 3;
  int glow = fx_mul16(1 + (breath >> 5) + (say >> 5), mood);
  glow = (glow >> 1) | (glow << 4) | ((glow * 3 >> 2) << 8);
  for (int f = 0; f < 6; f++){
    int angle = spin + f * 10923;
    int c = fx_cos(angle);
    int s = fx_sin(angle);
    int off = (angle - toward) & 65535;
    if (off > 32768) off -= 65536;
    /* Lit from the left of the viewer; a face that mirrors the lamp flashes. */
    int b = base + (fx_cos(off + 9000) >> 24);
    int flash = 2600 - fx_abs(off + 5200);
    int fg = glow;
    if (flash > 0){
      b += flash / 14;
      fg |= flash > 1500 ? 0x343 : 0x121;
    }
    pts[0][0] = -(r >> 1);
    pts[0][1] = -half;
    pts[1][0] = r >> 1;
    pts[1][1] = -half;
    pts[2][0] = r >> 1;
    pts[2][1] = half;
    pts[3][0] = -(r >> 1);
    pts[3][1] = half;
    frame[0] = -(r >> 1);
    frame[1] = -half;
    frame[2] = r >> 1;
    frame[3] = half;
    crystal_face(at, c, s, apothem, 0, 0, UNIT30, pts, 4, PIC_GEM, fx_clamp(b, 20, 255), fg, frame, mask);
    pts[0][1] = 0;
    pts[1][1] = 0;
    pts[2][0] = 0;
    pts[2][1] = slope;
    frame[1] = 0;
    frame[3] = slope;
    crystal_face(at, c, s, apothem, half, lean, flat, pts, 3, PIC_GEM_TIP, fx_clamp(b + 45, 20, 255), fg, frame, mask);
    pts[1][0] = 0;
    pts[1][1] = -slope;
    pts[2][0] = r >> 1;
    pts[2][1] = 0;
    frame[1] = -slope;
    frame[3] = 0;
    crystal_face(at, c, s, apothem, -half, -lean, flat, pts, 3, PIC_GEM, fx_clamp(b - 50, 20, 255), glow, frame, mask);
  }
}
