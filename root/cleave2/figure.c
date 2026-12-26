/* The visitor that one sees in the glass, through a cleft or walking on the
 * far side of the room. All poses are in the visitor's own metres and axes. */
#include "fx.h"
#include "level.h"
#include "render.h"
#include "clefts.h"
#include "world.h"
#include "body.h"
#include "models.h"
#include "shape.h"
#include "things.h"

int figure_scarf = 0;

#define CHINA SKIN_FLAT(0xDEF)
#define PUTTY SKIN_FLAT(0xABB)
#define SLATE SKIN_FLAT(0x654)
#define RUBBER SKIN_FLAT(0x432)
#define GLASS SKIN_FLAT(0x211)
#define PIPE SKIN_FLAT(0x895)
#define EYE SKIN_LAMP(0xEFA)
#define EDGE (CM(1) / 4)            /* relief in the paint and glove trim */
#define SETTLE 24                   /* ticks to fold the knees onto a bench */

/* Begin another detail level at the same joint. */
static void group(struct Place* p, int detail){
  shape_detail(detail);
  shape_group(p);
}

/* Attach a joint to parent. Its angle is absolute in body axes, positive
 * when a limb hanging from it swings forward. */
static void joint(struct Place* p, struct Place* parent, struct Place* body, int x, int y, int z, int angle){
  place_point(parent, x, y, z, p->pos);
  for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) p->m[i][k] = body->m[i][k];
  p->scale = body->scale;
  p->turned = 1;
  if (angle) place_pitch(p, -angle);
}

/* A slight tilt to one side, about the direction of sight. */
static void listen(struct Place* head, int angle){
  int c = fx_cos(angle);
  int s = fx_sin(angle);
  for (int k = 0; k < 3; k++){
    int y = head->m[1][k];
    int z = head->m[2][k];
    head->m[1][k] = fx_mul30(y, c) + fx_mul30(z, s);
    head->m[2][k] = fx_mul30(z, c) - fx_mul30(y, s);
  }
}

/* One continuous smoked visor, two little pools of light behind it. A nick
 * over the right temple and one replacement ear make the two sides different. */
static void face(struct Place* head, int blink){
  group(head, DETAIL_NEAR);
  struct Part* q = shape_part(-CM(15), -CM(19), -CM(14), CM(14), CM(19), CM(14), CHINA);
  q->skin[5] = PUTTY;
  q = shape_part(CM(9), -CM(20), -CM(8), CM(17), CM(20), CM(7), GLASS);
  q->skin[4] = SLATE;
  for (int i = -1; i <= 1; i += 2){
    int y = i * CM(8);
    q = shape_part(CM(17), y - CM(2), -CM(4), CM(17) + EDGE, y + CM(2), blink ? -CM(2) : CM(3), SKIN_NONE);
    q->skin[0] = EYE;
  }
  group(head, DETAIL_CLOSE);
  shape_part(-CM(8), -CM(21), -CM(6), CM(3), -CM(19), CM(5), SLATE);
  /* Paint, seams and badges need only the outward face. */
  shape_part(-CM(6), -CM(21) - EDGE, -CM(4), CM(1), -CM(21), CM(3), SKIN_NONE)->skin[3] = PUTTY;
  shape_part(-CM(7), CM(19), -CM(5), CM(2), CM(19) + EDGE, CM(4), SKIN_NONE)->skin[2] = PUTTY;
  shape_part(CM(14), -CM(17), CM(10), CM(14) + EDGE, -CM(11), CM(12), SKIN_NONE)->skin[0] = PUTTY;
  shape_part(-CM(15) - EDGE, -CM(16), -CM(8), -CM(15), CM(16), -CM(7), SKIN_NONE)->skin[1] = SLATE;
  group(head, DETAIL_FAR);
  shape_part(-CM(15), -CM(19), -CM(14), CM(14), CM(19), CM(14), CHINA);
  q = shape_part(CM(12), -CM(20), -CM(7), CM(17), CM(20), CM(6), RUBBER);
  q->skin[0] = SKIN_LAMP(0xCB6);
  group(head, DETAIL_TINY);
  q = shape_part(-CM(15), -CM(19), -CM(14), CM(17), CM(19), CM(14), CHINA);
  q->skin[0] = SKIN_LAMP(0xCB6);
}

/* The first band wraps round the throat. The other three hang off the right
 * shoulder, clear of the stone. The wool colours match WOOL in props.py. */
static void scarf(struct Place* p, int lift, int flutter){
  struct Place tail;
  shape_part(-CM(18), -CM(18), CM(137) + lift, CM(15), CM(17), CM(147) + lift, SKIN_FLAT(0xCD2));
  joint(&tail, p, p, -CM(16), -CM(13), CM(144) + lift, -2400 - flutter);
  group(&tail, DETAIL_NEAR);
  shape_part(-CM(4), -CM(6), -CM(14), CM(2), CM(6), 0, SKIN_FLAT(0x88F));
  shape_part(-CM(4), -CM(6), -CM(28), CM(2), CM(6), -CM(14), SKIN_FLAT(0x4E8));
  shape_part(-CM(4), -CM(6), -CM(42), CM(2), CM(6), -CM(28), SKIN_FLAT(0xFD9));
  group(&tail, DETAIL_CLOSE);
  for (int i = -1; i <= 1; i++){
    int y = i * CM(4);
    shape_part(-CM(2), y - CM(1), -CM(46) - (i == 0 ? CM(2) : 0), 0, y + CM(1), -CM(42), SKIN_FLAT(0xFD9));
  }
}

/* Enamel case, fabric bellows at the waist and a raised stone in its socket.
 * The shoulder line rises with the breath while the belt stays put. */
static void trunk(struct Place* p, int hip, int lift, int stone, int flutter){
  group(p, DETAIL_NEAR);
  struct Part* q = shape_part(-CM(12), -CM(18), hip + CM(4), CM(13), CM(18), CM(139) + lift, CHINA);
  q->skin[0] = PIC_SHELL;
  q->skin[5] = RUBBER;
  shape_part(-CM(22), -CM(14), CM(103) + lift, -CM(12), CM(14), CM(135) + lift, SLATE);
  shape_part(-CM(26), -CM(5), CM(117) + lift, -CM(22), CM(5), CM(127) + lift, stone);
  if (figure_scarf) scarf(p, lift, flutter);
  else shape_part(-CM(6), -CM(8), CM(138) + lift, CM(8), CM(8), CM(151) + lift, RUBBER);
  group(p, DETAIL_CLOSE);
  shape_part(-CM(11), -CM(17), hip - CM(3), CM(12), CM(17), hip + CM(5), RUBBER);
  shape_part(-CM(24), -CM(8), CM(114) + lift, -CM(22), CM(8), CM(130) + lift, RUBBER);
  shape_part(-CM(22) - EDGE, -CM(9), CM(107) + lift, -CM(22), CM(9), CM(110) + lift, SKIN_NONE)->skin[1] = PUTTY;
  shape_part(CM(13), CM(5), CM(124) + lift, CM(13) + EDGE, CM(14), CM(129) + lift, SKIN_NONE)->skin[0] = PIPE;
  group(p, DETAIL_FAR);
  shape_part(-CM(12), -CM(18), hip, CM(13), CM(18), CM(142) + lift, CHINA);
  q = shape_part(-CM(23), -CM(12), CM(107) + lift, -CM(12), CM(12), CM(134) + lift, SLATE);
  q->skin[1] = stone;
  if (figure_scarf) q->skin[3] = SKIN_FLAT(0x88F);
  group(p, DETAIL_TINY);
  q = shape_part(-CM(21), -CM(26), hip, CM(13), CM(26), CM(143) + lift, CHINA);
  q->skin[1] = stone;
}

/* The shin folds on the way forward. The toe follows it up, then sets down
 * flat. In the distance one diagonal stands in for the pair of links. */
static void leg(struct Place* p, int y, int hip, int thigh, int shin, int toe){
  struct Place top, low, boot;
  joint(&top, p, p, 0, y, hip, thigh);
  joint(&low, &top, p, 0, 0, -CM(41), shin);
  joint(&boot, &low, p, 0, 0, -CM(37), toe);
  group(&top, DETAIL_NEAR);
  struct Part* q = shape_part(-CM(7), -CM(7), -CM(41), CM(7), CM(7), CM(7), PUTTY);
  q->skin[0] = CHINA;
  group(&low, DETAIL_NEAR);
  shape_part(-CM(5), -CM(5), -CM(37), CM(5), CM(5), CM(5), SLATE);
  group(&low, DETAIL_CLOSE);
  shape_part(-CM(6), -CM(6), -CM(24), CM(7), CM(6), -CM(5), CHINA);
  group(&boot, DETAIL_NEAR);
  q = shape_part(-CM(7), -CM(7), -CM(9), CM(13), CM(7), CM(2), CHINA);
  q->skin[5] = RUBBER;
  q->skin[0] = PUTTY;
  group(&boot, DETAIL_CLOSE);
  shape_part(-CM(8), -CM(8), -CM(9), CM(14), CM(8), -CM(6), RUBBER);
  joint(&top, p, p, 0, y, hip, (thigh + shin) / 2);
  group(&top, DETAIL_FAR);
  shape_part(-CM(7), -CM(7), -CM(86), CM(7), CM(7), CM(4), PUTTY);
}

/* The watch is turned halfway towards the front, with the top towards the
 * elbow. The smaller type leaves room for a third digit inside the glass. */
static void wrist(struct Place* arm, int number){
  struct Place p;
  place_point(arm, CM(6), CM(6), -CM(18), p.pos);
  p.scale = arm->scale;
  p.turned = 1;
  int c = fx_cos(TURN / 8);
  for (int k = 0; k < 3; k++){
    p.m[0][k] = fx_mul30(arm->m[0][k], c) + fx_mul30(arm->m[1][k], c);
    p.m[1][k] = fx_mul30(arm->m[1][k], c) - fx_mul30(arm->m[0][k], c);
    p.m[2][k] = arm->m[2][k];
  }
  group(&p, DETAIL_CLOSE);
  shape_part(-CM(4), -CM(10), -CM(7), -CM(1), CM(10), CM(7), CHINA);
  shape_part(-CM(1), -CM(9), -CM(7), 0, CM(9), CM(7), GLASS);
  int unit = number >= 100 ? CM(3)/2 : CM(2);
  if (number >= -1 && number < NO_NUMBER) shape_number(number, unit, EDGE, SKIN_LAMP(0xCF6));
}

/* Two diagonally opposed china prongs, lights along the spine, and the same
 * stone as the pack. The palm is immediately below the grip. */
static void cleaver(struct Place* hand, struct Place* body, int pitch, int stone){
  struct Place t;
  joint(&t, hand, body, 0, 0, -CM(28), pitch);
  group(&t, DETAIL_NEAR);
  struct Part* q = shape_part(-CM(7), -CM(4), CM(2), CM(10), CM(4), CM(10), CHINA);
  q->skin[0] = stone;
  q->skin[5] = RUBBER;
  for (int i = -1; i <= 1; i += 2){
    int y = CM(3) * i;
    int z = CM(6) + CM(3) * i;
    q = shape_part(CM(10), y - CM(1), z - CM(1), CM(23), y + CM(1), z + CM(1), CHINA);
    q->skin[0] = RUBBER;
  }
  group(&t, DETAIL_CLOSE);
  shape_part(CM(9), -CM(4), CM(2), CM(12), CM(4), CM(10), SLATE);
  shape_part(CM(12), -CM(2), CM(4), CM(21), CM(2), CM(8), stone);
  shape_part(-CM(6), -CM(1), CM(10), CM(7), CM(1), CM(11), RUBBER);
  shape_part(CM(4), -CM(1), CM(11), CM(6), CM(1), CM(11) + EDGE, SKIN_NONE)->skin[4] = SKIN_LAMP(COLOR_TEAL);
  shape_part(0, -CM(1), CM(11), CM(2), CM(1), CM(11) + EDGE, SKIN_NONE)->skin[4] = SKIN_LAMP(COLOR_AMBER);
}

/* A padded shoulder and one length of dark glove with green piping. */
static void arm(struct Place* p, int y, int lift, int upper, int lower, struct Place* hand){
  struct Place top;
  joint(&top, p, p, 0, y, CM(132) + lift, upper);
  joint(hand, &top, p, 0, 0, -CM(30), lower);
  group(&top, DETAIL_NEAR);
  shape_part(-CM(6), -CM(5), -CM(30), CM(6), CM(5), CM(6), CHINA);
  group(hand, DETAIL_NEAR);
  struct Part* q = shape_part(-CM(5), -CM(5), -CM(31), CM(5), CM(5), CM(4), RUBBER);
  q->skin[0] = SLATE;
  group(hand, DETAIL_CLOSE);
  shape_part(-CM(5) - EDGE, -CM(5) - EDGE, -CM(25), CM(5) + EDGE, CM(5) + EDGE, -CM(23), PIPE);
  shape_part(-CM(6), -CM(5), -CM(33), CM(6), CM(5), -CM(25), RUBBER);
  joint(&top, p, p, 0, y, CM(132) + lift, (upper + lower) / 2);
  group(&top, DETAIL_FAR);
  shape_part(-CM(6), -CM(5), -CM(58), CM(6), CM(5), CM(4), SLATE);
}

/* A glance to alternating sides. The turn is quick, but the visitor takes
 * a moment to decide there is nothing there before looking back. */
static int glance(int tick){
  int period = 7 * TICKS;
  int t = tick % period;
  int away = fx_min(t - 2*TICKS, 4*TICKS - t);
  if (away <= 0) return 0;
  int angle = 2850 - fx_mul30(2850, fx_cos(fx_min(away, 32) * (TURN / 64)));
  return (tick / period) & 1 ? -angle : angle;
}

/* 21 near blocks, or 24 with the scarf. At 10 m the joints become straight
 * links (8 blocks), at 24 m just the head, jacket and trousers remain (3).
 * None of the motion here advances the player or changes the camera. */
static void pose(struct Player* m, struct Place* p){
  struct Place head, hand;
  int at[3], v[3];
  /* A step takes one of our metres. The legs trade places over the low
   * point of the gait. Keep the supporting foot on the floor. */
  to_frame(m->up, m->vel, v);
  int speed = sized(fx_max(fx_abs(v[0]), fx_abs(v[1])), -m->size);
  int seat = m->bench ? fx_min(m->sat, SETTLE) : 0;
  int air = !m->grounded && !m->bench;
  int amount = m->held || air || m->bench ? 0 : fx_min(speed, 5200);
  int phase = m->stride >> 1;
  int swing = fx_mul30(amount, fx_cos(phase));
  int step = fx_mul30(amount, fx_sin(phase));
  int stance = swing + 700;           /* leave one foot a little ahead at rest */
  int hip = CM(9) + fx_mul30(CM(78), fx_cos(stance)) + CM(10) * seat / SETTLE;
  int tick = world->time + (m == &you[1] ? 3*TICKS : 0);
  int idle = !m->held && !air && amount < 250;
  int breath = idle ? fx_sin(tick * (TURN / 256)) : 0;
  int look = idle ? glance(tick) : 0;
  int lift = fx_min(0, hip - CM(87)) / 3 + fx_mul30(CM(1), breath);
  int nod = -600 + fx_mul30(340, breath) - seat * 55;
  int lean = amount / 2;
  int tilt = -450 + look / 5 - step / 10;
  int flutter = amount + step / 3 + fx_mul30(240, breath);
  /* On the way up the hand leads. As the ground gets closer the visitor
   * looks past the raised wrist, then folds the knees to land. */
  int fall = air ? fx_clamp(-sized(v[2], -m->size), 0, 8000) : 0;
  if (m->held){
    nod = -2000;
    tilt = 1450;
    flutter = 4000;
  } else if (air){
    nod = 1800 - fall / 2;
    tilt = -1550;
    flutter = 4800 + fall;
  }
  int stone = SKIN_LAMP(m->last_fired ? COLOR_AMBER : COLOR_TEAL);
  shape_new();
  place_point(p, CM(2) + lean, 0, EYE_HIGH + lift, at);
  place_stand(&head, at, m->up, m->yaw + look, m->size);
  place_pitch(&head, -m->pitch / 2 - nod);
  listen(&head, tilt);
  face(&head, idle && tick % (5*TICKS) >= 5*TICKS - 5);
  trunk(p, hip, lift, stone, flutter);

  for (int side = -1; side <= 1; side += 2){
    int bend = fx_max(0, -side * step);
    int stride = side * stance;
    int thigh = stride + bend;
    int shin = stride - bend;
    int toe = -bend / 2;
    if (m->held){
      thigh = side < 0 ? 5600 : -700;
      shin = side < 0 ? -4800 : -1300;
      toe = shin;
    } else if (air){
      thigh = side < 0 ? -1400 + fall : 8500 + fall / 3;
      shin = side < 0 ? -7400 + fall / 2 : -2000 - fall / 3;
      toe = shin / 2;
    } else if (seat){
      /* Most of the camera's descent occurs in the first ten ticks. */
      thigh = TURN / 4 - (SETTLE - seat) * (SETTLE - seat) * (TURN / 4) / (SETTLE * SETTLE);
      shin = side * 1100 - 800;
      toe = -1400;
    }
    leg(p, side * CM(10), hip, thigh, shin, toe);
  }
  group(p, DETAIL_TINY);
  shape_part(-CM(8), -CM(17), 0, CM(8) + seat * CM(1), CM(17), hip, PUTTY);

  /* The empty hand lags behind. In free fall it reaches for something to
   * catch. In still light it stops halfway to the face, wrist turned out. */
  int left = -1300 - swing;
  int elbow = left + 3700 + fx_mul30(350, breath);
  int right = swing;
  int grip = right + 3200;
  if (m->held){
    left = 4700;
    elbow = 19300;
    right = -2400;
    grip = 4000;
  } else if (air){
    left = 20100 - fall / 2;
    elbow = 25500 - fall / 2;
    right = -7600;
    grip = -2700;
  } else if (seat){
    left = 2300;
    elbow = 13200;
    right = 3000;
    grip = 12700;
  } else if (tools & 3){
    right = 2700 + swing / 3;
    grip = 13200 + m->pitch / 2 + swing / 4;
  }
  arm(p, CM(23), lift, left, elbow, &hand);
  wrist(&hand, m->number);
  arm(p, -CM(23), lift, right, grip, &hand);
  if (tools & 3) cleaver(&hand, p, m->pitch, stone);
}

/* Omit each body in its own camera, including the inset. Use the real
 * eye even when the head turns. Shadows stay at the physical feet. */
void figure_draw(struct Player* m){
  struct Place p;
  int light[6][3];
  int at[3], mid[3], lo[3], hi[3];
  if (m->dead) return;
  for (int a = 0; a < 3; a++) at[a] = m->pos[a] + m->sag[a];
  place_stand(&p, at, m->up, m->yaw, m->size);
  int u = m->up >> 1;
  for (int a = 0; a < 3; a++){
    lo[a] = p.pos[a] - sized(CM(34), m->size);
    hi[a] = p.pos[a] + sized(CM(34), m->size);
  }
  lo[u] = (m->up & 1) ? p.pos[u] - sized(CM(176), m->size) : p.pos[u];
  hi[u] = (m->up & 1) ? p.pos[u] : p.pos[u] + sized(CM(176), m->size);
  place_point(&p, 0, 0, EYE_HIGH, mid);
  int more = sized(CM(48), m->size);
  /* Most frames see only the player's own shadow. When they straddle a
   * cleft, the far side can still show them even if this side cannot. */
  int own = m == &you[eyes];
  if (!own || view_distance(0, mid) || (model_seen(lo, hi, more) & ~1) || cleft_touch(lo, hi)){
    place_point(&p, 0, 0, ONE_M, at);
    model_probe(at, light);
    pose(m, &p);
    shape_draw(lo, hi, more, light, m->size, mid, mid);
  }
  for (int a = 0; a < 3; a++) at[a] = m->pos[a];
  step_along(at, m->up, 64);
  shape_shadow(at, m->up, m->size, CM(28));
}
