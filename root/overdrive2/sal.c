/* Sal runs just under the surface. The two green lamps mark the lane
 * where she will breach. Get alongside, let her clear the water, then
 * shunt before she dives. Nets and eddies make holding that lane unsafe.
 * The second round goes down with her, using tide's paired roads.
 */
#include "rival.h"
#include "figures.h"

#define BREACH 1
#define NET 2
#define EDDY 3
#define TURN 4
#define DIVE 5
#define EXPOSED 6
#define RISE 68
#define WINDOW 72
#define CAST 66
#define PASS 90
#define FLOAT_SPAN CM(530) /* half the distance between the corks */
#define SUBMERGED (-CM(158))

/* The floats leave her boat and stay fixed on the road. Only one cast
 * can be live. memory[0] counts turns, [1] gives the side of a breach
 * and [2] the half width of its marked wake. */
static struct Spot floats;

/* The screw responds much faster than tyres on water. Limit the change
 * of speed so the driver can watch her catch up through the wake. */
static void pace(struct Rival* r, int ahead){
  int speed = rival_keep(ahead);
  if (r->car.lie.z < -M(4)) speed = fx_min(speed, SPEED(48));
  r->speed = speed;
  if (!r->car.stun) r->car.v = fx_toward(r->car.v, speed, PULL(37));
}

/* Keep the boat just out of contact with the wheels until she jumps. */
static void submerge(struct Car* c){
  c->skirt = 1;
  c->air = c->fall = c->climb = 0;
  c->at.over = SUBMERGED;
}

/* A short straight swim between attacks. The boat never follows us
 * down a side road. The ordinary rival rules end the duel if we leave. */
static void rest(struct Rival* r){
  r->warn = r->act = r->act_beats = 0;
  r->rest = 319 - 32 * rival_stage() + fx_random(&g_seed, 48);
}

/* Commit to one lane. Cutting back across it after the warning works
 * because neither the jump nor a cast can change its target mid-flight. */
static void choose(struct Rival* r){
  int turn = r->memory[0]++;
  r->memory[2] = CM(140 + fx_random(&g_seed, 240));
  r->act_beats = 0;
  r->across = fx_clamp(me.car.at.across, -M(8), M(8));
  if (!(turn & 1)){
    int side = fx_random(&g_seed, 2) ? 1 : -1;
    if (fx_abs(r->across) > M(4)) side = r->across > 0 ? 1 : -1;
    r->memory[1] = side;
    r->across += side * CM(95);
    r->act = BREACH;
  } else if (turn % 6 == 5) r->act = TURN;
  else r->act = turn % 6 == 1 ? NET : EDDY;
}

/* Centre the hazard on the announced lane. The eddy pulls while it
 * lies ahead. Only passing between the floats costs a lamp. */
static void hazard(struct Rival* r){
  int aside;
  int gap = road_gap(&me.car.at, &floats, &aside);
  if (gap == ROAD_FAR || gap < -M(3) || r->act_beats > CAST + PASS){
    rest(r);
    return;
  }
  if (r->act == EDDY && gap > 0 && gap < M(24))
    me.car.push += fx_clamp(aside / 320, -CM(1), CM(1));
  if (fx_abs(gap) < M(2) && fx_abs(aside) < FLOAT_SPAN && me.car.at.over < CM(120)){
    me_hurt();
    me.car.v = me.car.v * 3 / 4;
    audio_effect(SFX_WATER_SPLASH, 230);
    rest(r);
  }
}

/* A shunt is resolved in rival.c after the cars have moved. Its push
 * and stun are still present on the following beat. An outer lane also
 * lets a driver lead Sal right onto the line of submerged posts. */
static void jump(struct Rival* r){
  struct Car* c = &r->car;
  pace(r, 0);
  if (r->act == BREACH){
    if (!rival_warn(r->memory[1] < 0 ? WARN_LEFT : WARN_RIGHT, RISE)) return;
    r->act = EXPOSED;
    r->act_beats = 0;
    audio_effect(SFX_WATER_SPLASH, 255);
    if (fx_abs(c->at.across) > M(8)){
      rival_lose();
      return;
    }
    if (rival_beside() && fx_abs(r->aside) < r->memory[2] && me.car.at.over < M(1)){
      me_hurt();
      me.car.push = r->aside > 0 ? CM(26) : -CM(26);
    }
  }
  int t = r->act_beats;
  if (t < WINDOW) rival_key(r->gap, M(5));
  if (t >= WINDOW){
    rest(r);
    return;
  }
  if (c->stun && fx_abs(c->push) > CM(25)){
    rival_lose();
    return;
  }
  c->at.over = BYDIR(CM(110), fx_sin(ANGLE_HALF * t / WINDOW));
}

/* One cycle alternates a rise and a hazard. The lane is chosen only
 * when her lamps are close enough to read. */
void sal_beat(struct Rival* r){
  struct Car* c = &r->car;
  submerge(c);
  if (r->gap == ROAD_FAR || fx_abs(r->gap) > M(100)){
    pace(r, 10);
    r->across = 0;
    return;
  }
  if (!r->act){
    int lead = r->memory[0] & 1 ? 21 : 9;
    r->across = fx_clamp(me.car.at.across, -M(8), M(8));
    pace(r, lead);
    if (r->rest || me.car.air || fx_abs(r->gap + M(lead)) > M(5)) return;
    if (rival_stage() && me.car.lie.sample->ground == GROUND_WATER) r->act = DIVE;
    else choose(r);
  }
  r->act_beats++;
  if (r->act == DIVE){
    pace(r, 8);
    if (rival_warn(WARN_REVERSE, 80)){
      if (me.car.lie.sample->ground == GROUND_WATER) me.car.at.over = -CM(3);
      rest(r);
    }
  } else if (r->act == BREACH || r->act == EXPOSED) jump(r);
  else if (r->act == TURN){
    if (!rival_warn(WARN_BRAKE, CAST)) pace(r, 21);
    else {
      r->speed = c->v = 0;
      c->at.over = 0;
      if (r->act_beats > CAST + 38) rest(r);
    }
  } else {
    pace(r, 21);
    if (!rival_warn(r->act == NET ? WARN_DROP : WARN_RAM, CAST)) return;
    if (r->act_beats == CAST){
      floats = c->at;
      floats.over = CM(30);
      floats.across = r->across;
      audio_effect(SFX_WATER_SPLASH, 190);
    }
    hazard(r);
  }
}

/* She rolls away from the blow with the same momentum as a shunted car. */
void sal_hit(struct Rival* r){
  rest(r);
  r->car.at.over = 0;
  r->car.push = r->aside < 0 ? CM(52) : -CM(52);
  r->car.stun = 35;
}

/* Road coordinates here are local metres about the hull, in 16.16. */
static void point(int* p, struct Lie* l, int x, int y, int z){
  p[0] = l->x + BYDIR(x, l->right[0]) + BYDIR(y, l->ahead[0]);
  p[1] = l->y + BYDIR(x, l->right[1]) + BYDIR(y, l->ahead[1]);
  p[2] = l->z + z;
}

/* The net stretches between red buoys. An eddy has a moving spiral
 * instead of the straight line of corks. */
static void cast_draw(struct Frame* f, struct Rival* r, struct Lie* hull){
  struct Lie l;
  int a[3];
  int b[3];
  if (r->act_beats >= CAST) road_lie(&l, &floats);
  else l = *hull;
  for (int i = -1; i <= 1; i += 2){
    point(a, &l, FLOAT_SPAN * i, 0, CM(66));
    glow_add(f, a[0], a[1], a[2], 275, 0x25F, GLOW_ROUND, 1);
  }
  if (r->act == NET){
    for (int i = 0; i < 3; i++){
      point(a, &l, -FLOAT_SPAN, 0, CM(18 + i * 29));
      point(b, &l, FLOAT_SPAN, 0, CM(18 + i * 29));
      stroke_add(f, a, b, 10, 0x59F);
    }
  } else {
    for (int i = 0; i < 24; i++){
      int angle = (g_beats & ANGLE_MASK) * 1092 + i * ANGLE_TURN / 12;
      int radius = CM(21 + i * 22);
      int* p = i & 1 ? b : a;
      point(p, &l, BYDIR(radius, fx_cos(angle)), BYDIR(radius, fx_sin(angle)), CM(12 + 2 * i));
      if (i) stroke_add(f, a, b, 22, 0xCD5);
    }
  }
}

/* Hide the submerged car above water. Below, the same silhouette swims
 * ahead of us. The wake has two arms so it reads at a distance. */
void sal_draw(struct Rival* r, struct Frame* f){
  if (r->phase != PHASE_DUEL) return;
  struct Car* c = &r->car;
  struct Lie hull;
  struct Spot at;
  at = c->at;
  at.over = 0;
  road_lie(&hull, &at);
  if (f->figures && f->figure[f->figures-1].fig == FIG_SAL){
    struct FigureDraw* d = &f->figure[f->figures-1];
    if (c->at.over < -M(1)){
      if (hull.z < -M(4)) d->z = hull.z + CM(48);
      else f->figures--;
    } else if (r->act == TURN){
      int angle = (r->act_beats-CAST)*ANGLE_TURN/38;
      int a[3];
      int b[3];
      lie_axes(&hull, angle, a, b);
      for (int j = 0; j < 3; j++){
        d->ahead[j] = (short)a[j];
        d->right[j] = (short)b[j];
      }
    }
  }
  if (r->act == NET || r->act == EDDY) cast_draw(f, r, &hull);
  for (int i = -1; i <= 1; i += 2){
    int a[3];
    int b[3];
    int colour = r->act == TURN ? 0x22F : r->act == DIVE ? 0xFFF : 0x7F2;
    int bright = r->act == BREACH && r->memory[1] == i;
    int size = bright ? 270 + r->warned * 3 : r->act && !(g_beats & 8) ? 220 : 110;
    /* The white pair can otherwise pass for lane reflectors. Pulse
     * both lamps high above the spray before a dive or a dead stop. */
    int paired = r->act == DIVE || r->act == TURN;
    if (paired) size = (r->warned & 8) ? 290 : 495;
    /* The foaming edges give the full width of the coming splash. */
    if (r->act == BREACH){
      point(a, &hull, i * r->memory[2], M(3), CM(18));
      point(b, &hull, i * r->memory[2], -M(4), CM(18));
      stroke_add(f, a, b, 24, 0x6C6);
    }
    point(a, &hull, i * CM(135), -M(1), paired ? CM(138) : CM(95));
    glow_add(f, a[0], a[1], a[2], size, colour, GLOW_ROUND, 1);
    point(b, &hull, i * M(3), -M(9), CM(12));
    stroke_add(f, a, b, 15, 0x898);
  }
}
