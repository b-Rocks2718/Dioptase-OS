/* The other one, on the old ring (rival.h). Everything that was true of the others is the other way round
 * here. It does nothing against us, and its lamps are out: six of them, one for each part of the round. They
 * light up while we drive beside it, door to door, long enough within that part; to do that one has to do
 * what it does when it does it: drift, jump over, go up the wall, fly, burn the old lamps.
 *
 * It says everything with its blinker before it does it. Between the two cars runs a light that goes through
 * the colours of a drift's charge while a lamp fills up. Whoever knocks against it loses what has gathered. */
#include "rival.h"
#include "radio.h"
#include "traffic.h"
#include "figures.h"

#define PARTS 6
#define GATHER 210                   /* beats beside it that light a lamp */
#define STEADY 0
#define CROSSES 1
#define LEADS_ON 2                   /* all are lit: to the fork */

static int gathered[PARTS];
static int lit;                      /* bits */
static int beside_for;               /* beats without a break */

/* Which of the six parts of the round a place is in. */
static int part_of(struct Spot* s){
  char* name = region_name(g_region.edges[s->edge].name);
  int at = s->along >> 16;
  if (name[0] == 'G') return at < 690 ? 0 : at < 1260 ? 1 : 2;
  if (name[0] == 'W') return at < 1380 && name[5] == '0' ? 3 : 4;
  return name[0] == 'B' ? 5 : name[0] == 'S' && name[9] <= '2' ? 5 : 0;
}

int seven_lit(void){ return lit; }

/* Whether we are door to door. */
static int close_by(struct Rival* r){
  int side = fx_abs(r->aside);
  return r->gap != ROAD_FAR && fx_abs(r->gap) < CM(680) && side < M(6) && side > CM(160) && fx_abs(r->car.at.over - me.car.at.over) < M(3);
}

/* A lamp of the round lights up, on it and on the glass. */
static void light(struct Rival* r, int part){
  lit |= 1 << part;
  r->lamps += 1;
  r->hurt = 40;
  audio_effect(SFX_LAMP_BACK, 240);
  audio_effect(SFX_PART_GET, 180);
  struct Lie* l = &r->car.lie;
  for (int i = 0; i < 30; ++i){
    unsigned k = fx_rand(&g_seed);
    spark_new(l->x, l->y, l->z + CM(60), BYDIR(r->car.v, l->ahead[0]) + (int)(k & 0x3FFF) - 0x2000, BYDIR(r->car.v, l->ahead[1]) + (int)(k >> 9 & 0x3FFF) - 0x2000, (int)(k >> 20 & 0xFFF),
              50, 14, 0x9EF, SPARK_FLOAT);
  }
  char name[12];
  name[0] = 'r'; name[1] = 'i'; name[2] = 'n'; name[3] = 'g'; name[4] = '_';
  name[5] = (char)('0' + r->lamps);
  name[6] = 0;
  radio_tell(name);
  if (r->lamps < PARTS) return;
  r->act = LEADS_ON;
  r->act_beats = 0;
  r->phase = PHASE_BEATEN;
  r->beats = 0;
}

void seven_beat(struct Rival* r){
  struct Car* c = &r->car;
  int part = part_of(&c->at);
  int back = fx_cos(c->course) < 0;
  r->act_beats += 1;
  c->planks = c->old = c->skirt = c->magnets = 1;    /* it was here when all this was here */
  /* How fast: as we are, a little before us; it never leaves anybody who tries. */
  int want = r->gap == ROAD_FAR ? SPEED(46) : me.car.v + (M(1) + r->gap) / 34;
  r->speed = fx_clamp(want, SPEED(26), SPEED(84));
  /* Where: its line, a good car's width from ours; and every now and then it goes over to the other side,
   * a little ahead of us, after its blinker. */
  int wide = fx_min(c->lie.left_side, c->lie.right_side) - M(2);
  int ours = me.car.at.edge == c->at.edge ? me.car.at.across : 0;
  if (!r->memory[0]) r->memory[0] = 1;
  int line = ours + r->memory[0] * CM(330);
  if (fx_abs(line) > wide) line = fx_clamp(line, -wide, wide);
  r->across = fx_toward(r->across, line, SPEED(3));
  if (r->act == STEADY){
    r->warn = WARN_NONE;
    int room = fx_abs(ours - r->memory[0] * CM(330)) < wide;
    if (!r->rest && room && r->act_beats > 60){
      r->act = CROSSES;
      r->act_beats = 0;
    }
  } else if (r->act == CROSSES){
    int right = (r->memory[0] < 0) != back;
    r->speed = fx_clamp(me.car.v + (M(9) + r->gap) / 20, SPEED(26), SPEED(90));
    if (r->act_beats <= 60) r->across = c->at.across;
    if (rival_warn(right ? WARN_RIGHT : WARN_LEFT, 60) && r->gap < -M(6)){
      r->memory[0] = -r->memory[0];
      r->act = STEADY;
      r->act_beats = 0;
      r->rest = 330 + fx_random(&g_seed, 200);
    }
  }
  /* The light between us. */
  static int done_for;               /* beats beside it where the lamp is already lit */
  if (lit >> part & 1){
    int beside = close_by(r);
    beside_for = beside ? fx_min(beside_for + 1, 60) : 0;
    done_for = beside ? done_for + 1 : 0;
    if (done_for % 2400 == 480) radio_tell("*ring_on");
    return;
  }
  done_for = 0;
  if (close_by(r)){
    beside_for += 1;
    gathered[part] += 1;
    if (gathered[part] == GATHER / 3 || gathered[part] == GATHER * 2 / 3) audio_effect(SFX_DRIFT_CHARGE_1 + gathered[part] * 3 / GATHER, 150);
    if (gathered[part] >= GATHER) light(r, part);
  } else {
    beside_for = 0;
    if (gathered[part] && g_beats % 4 == 0) gathered[part] -= 1;
  }
}

/* Knocked against: what has gathered in this part is gone. */
void seven_hit(struct Rival* r){
  gathered[part_of(&r->car.at)] = 0;
  beside_for = 0;
}

/* From the last lamp to the fork: it goes before us and keeps its right blinker on, all the way; at the fork
 * it goes to the left. */
void seven_leads(struct Rival* r){
  char* name = region_name(g_region.edges[r->car.at.edge].name);
  r->car.planks = r->car.old = r->car.skirt = r->car.magnets = 1;
  /* On the straight it keeps close, so that one sees its blinker, and there is time to think about it. */
  int straight = name[0] == 'S';
  r->speed = r->gap == ROAD_FAR ? SPEED(50) : fx_clamp(me.car.v + (M(straight ? 14 : 20) + r->gap) / 30, SPEED(30), SPEED(88));
  radio_piece(MUSIC_RIVAL_SEVEN, LAYER_STAGE_1);     /* thin, so that everybody's horns are heard */
  rival_warn(straight ? WARN_RIGHT : WARN_NONE, 30);
  /* The road to the left begins forty metres before the fork, and it has to be on it by then. */
  int at = r->car.at.along >> 16;
  /* Until then it drives a lane beside us, where our own roof does not hide it. */
  int ours = me.car.at.edge == r->car.at.edge ? me.car.at.across : 0;
  int beside = ours - CM(340) > -r->car.lie.left_side + M(2) ? ours - CM(340) : ours + CM(340);
  r->across = !straight ? 0 : name[9] == '3' || (name[9] == '2' && at > 252) ? -r->car.lie.left_side + M(3) : name[9] == '2' && at > 180 ? -M(5) : beside;
}

void seven_open(void){
  for (int i = 0; i < PARTS; ++i) gathered[i] = 0;
  lit = 0;
  beside_for = 0;
}

/* What gathers between the two cars. */
void seven_draw(struct Rival* r, struct Frame* f){
  static short colours[4] = {0x643, 0xF94, 0x3CF, 0xF5C};
  int part = part_of(&r->car.at);
  if (r->phase == PHASE_BEATEN && r->warn == WARN_RIGHT && (r->warned >> 3 & 1) == 0){
    /* The one blinker that matters most is not to be overlooked. */
    struct Lie* l = &r->car.lie;
    for (int end = -1; end <= 1; end += 2)
      glow_add(f, l->x + BYDIR(CM(200) * end, l->ahead[0]) + BYDIR(CM(76), l->right[0]), l->y + BYDIR(CM(200) * end, l->ahead[1]) + BYDIR(CM(76), l->right[1]),
               l->z + CM(62), 240, 0x1AF, GLOW_ROUND, 1);
  }
  if (!beside_for || r->phase != PHASE_DUEL) return;
  int stage = gathered[part] * 3 / GATHER;
  struct Lie* a = &me.car.lie;
  struct Lie* b = &r->car.lie;
  int from[3];
  int to[3];
  from[0] = a->x; from[1] = a->y; from[2] = a->z + CM(55);
  to[0] = b->x; to[1] = b->y; to[2] = b->z + CM(55);
  if (lit >> part & 1){
    /* This part of the round is done: the two hold on to each other, and nothing gathers. */
    stroke_add(f, from, to, 16, dimmed(0x9DF, fx_min(beside_for / 6, 7)));
    return;
  }
  int colour = dimmed(colours[fx_min(stage + 1, 3)], fx_min(beside_for / 4, 14));
  stroke_add(f, from, to, 26 + (fx_sin(g_beats * 2600) >> 12), colour);
  for (int i = 0; i < 3; ++i){
    int k = (g_beats * 5 + i * 85) & 255;
    glow_add(f, from[0] + FXMUL(to[0] - from[0], k * 256), from[1] + FXMUL(to[1] - from[1], k * 256), from[2] + FXMUL(to[2] - from[2], k * 256), 90, colour, GLOW_ROUND, 1);
  }
}
