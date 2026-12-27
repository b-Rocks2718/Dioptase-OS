/* Whole fights for the script player: somebody who sees what a creature does, with the
 * slowness of a person, and acts on it. Included by play.c, whose functions they use.
 *
 * The one on the landing of the House: keeps to the carpet, answers what she writes, goes out
 * of the way of her hands, says OPEN in her arms. care: 0 slow and often not looking, 1
 * middling, 2 careful; kind: 1 never strikes. Returns 1 if she is at rest and one is alive. */
extern int mother_glare[4];

static struct Beast* m;
static const char* strokes_of[16] = {"UR","LD","RU","DL","URD","ULD","URU","DLD","DRU","DLU","RUL","RDL","RDLU","DRUL","U","D"};
static int talk, watch = -1, every = 8, shots_left = 60;
static int cx, cy;
static int why[64];                  /* quarters lost, by what she was doing */
static int duel_answered, duel_stage1, duel_stage2;

static int bot_gx, bot_gy;
#define GLARE_T 46
static int glare_now(void){ bot_gx = mother_glare[1]; bot_gy = mother_glare[2]; return mother_glare[0]; }
static int glare_far(void){ return fx_near_hypot(pl.m.x - bot_gx, pl.m.y - bot_gy); }
static int ring_now(void){ return mother_glare[3]; }
static int ring_far(void){ int d = fx_near_hypot(pl.m.x - m->m.x, pl.m.y - m->m.y) - mother_glare[3]; return d < 0 ? M(99) : d; }
static int aim(int keys, int slow){
  int at[3];
  player_eye(at);
  int dx = m->m.x - at[0], dy = m->m.y - at[1], dz = m->m.z + CM(300) - at[2];
  int dyaw = fx_turn(pl.yaw, fx_atan2(dy, dx));
  int dp = fx_clamp(fx_turn(0, fx_atan2(dz, fx_hypot(dx, dy))), -14500, 14500) - pl.pitch;
  beat(keys, -fx_clamp(dyaw / 3, -slow, slow), fx_clamp(dp / 3, -slow, slow));
  return fx_abs(dyaw) < 1500;
}

/* The keys that lead towards a point, whatever way one looks. */
static int keys_to(int x, int y){
  int a = fx_turn(pl.yaw, fx_atan2(y - pl.m.y, x - pl.m.x));
  int k = 0;
  if (fx_near_hypot(x - pl.m.x, y - pl.m.y) < CM(40)) return 0;
  if (fx_abs(a) < 12000) k |= IN_FORWARD;
  if (fx_abs(a) > 20700) k |= IN_BACK;
  if (a > 4000 && a < 28700) k |= IN_LEFT;
  if (a < -4000 && a > -28700) k |= IN_RIGHT;
  return k;
}

static void human_write(const char* s, int each){
  while (g_staff.writing) aim(0, 900);
  for (int i = 0; i < 5; ++i) aim(IN_WRITE, 900);
  for (; *s; ++s){
    int k = *s == 'U' ? IN_UP : *s == 'D' ? IN_DOWN : *s == 'L' ? IN_WEST : IN_EAST;
    for (int i = 0; i < 4; ++i) beat(IN_WRITE | k, 0, 0);
    for (int i = 0; i < each - 4; ++i) beat(IN_WRITE, 0, 0);
  }
  beat(0, 0, 0);
}
static void send(void){
  for (int i = 0; i < 40 && !aim(0, 1500); ++i);
  tap(IN_SEND);
}

static int duel_mother(int care, int kind, int most, int seed){
  m = beast_find(BEAST_MOTHER);
  if (!m) return 0;
  int react = care == 2 ? 14 : care == 1 ? 22 : 34;
  int each = care == 2 ? 11 : care == 1 ? 15 : 21;
  int last_mood = -1, last_flames = pl.flames, start = g_beats, stage = 0, since = 0, answered = 0, rng = seed * 12345 + 7;
  int stage_at[4] = {0, 0, 0, 0};
  int side = 1;
  for (int i = 0; i < 64; ++i) why[i] = 0;
  cx = M(27); cy = M(109);
  while (!pl.dead && g_beats - start < most * 60){
    m = beast_find(BEAST_MOTHER);
    if (!m || m->mood == MOOD_CALM || m->mood == MOOD_DEAD) break;
    if (pl.flames < last_flames){ why[m->mood & 63] += last_flames - pl.flames; if (talk) printf("%5d hurt %d in mood %d (%d) far %.1f\n", (g_beats - start) / 60, last_flames - pl.flames, m->mood, m->timer, beast_far(m) / 65536.0); }
    last_flames = pl.flames;
    if (m->mood != last_mood){ since = 0; last_mood = m->mood; rng = rng * 1103515245 + 12345; if ((rng >> 16 & 3) == 0) side = -side; }
    since += 1;
    if (watch >= 0){ film = m->mood == watch && shots_left > 0 ? every : 0; if (film && g_beats % every == 0) shots_left -= 1; }
    if (m->p[0] != stage){ stage = m->p[0]; stage_at[stage & 3] = (g_beats - start) / 60; if (talk) printf("%5d stage %d flames %d hp %d\n", (g_beats - start) / 60, stage, pl.flames, m->hp); }
    int far = beast_far(m);
    int lapse = care == 0 ? (rng >> 18 & 3) == 0 : care == 1 ? (rng >> 18 & 7) == 0 : 0;      /* does not see it coming */
    if (pl.held && m->mood == 20){
      if (m->timer > react * 2 + 50){ human_write("URD", each); send(); for (int i = 0; i < 20; ++i) aim(0, 900); }
      else aim(0, 900);
      continue;
    }
    if (pl.flames <= flames_most() - 8 && far > M(6) && m->mood != MOOD_WRITE && !pl.mend && pl.breath > 60 && care){ human_write("ULD", each); tap(IN_SELF); continue; }
    if (m->mood == MOOD_WRITE && far < M(30)){
      int q = m->sign != SIGN_NONE ? m->sign : m->sign2;
      int miss = (rng >> 21 & 15) < (care == 2 ? 1 : care == 1 ? 4 : 8);
      if (q != SIGN_NONE && !miss && m->written > (g_sign[q].strokes - 1) * m->stroke_time + react && pl.breath >= g_sign[q ^ 1].cost){
        human_write(strokes_of[q ^ 1], each);
        send();
        for (int i = 0; i < 14; ++i) aim(0, 900);
        answered += 1;
        continue;
      }
    }
    /* Where to be. */
    int want = kind ? M(8) : (m->mood == 25 || m->mood == MOOD_AFTER) ? M(5) : M(8);
    int a = fx_atan2(pl.m.y - m->m.y, pl.m.x - m->m.x) + side * 5000;
    int gx = m->m.x + BYDIR(want, fx_cos(a)), gy = m->m.y + BYDIR(want, fx_sin(a));
    if (gx < M(18) || gx > M(35) || gy < M(104) || gy > M(114)){ gx = gx / 3 + cx / 3 * 2; gy = gy / 3 + cy / 3 * 2; if (rng >> 20 & 1) side = -side; }
    int k = keys_to(gx, gy);
    int danger = m->mood == 17 || m->mood == 18 || m->mood == 19;
    if (danger && !lapse && since > react && far < M(7)){
      int out = fx_atan2(pl.m.y - m->m.y, pl.m.x - m->m.x);
      int ox = pl.m.x + fx_cos(out) * 16, oy = pl.m.y + fx_sin(out) * 16;
      if (ox < M(16) || ox > M(37) || oy < M(98) || oy > M(120)) { ox = cx; oy = cy; }
      k = keys_to(ox, oy);
      if (m->mood == 18 && far < M(6) && since > 38) k = IN_CROUCH;
      else if (far < CM(560) && !pl.dash_wait && since > react + 8) k |= IN_DASH;
    }
    if (m->mood == 21) k = 0;
    if (glare_now() && !lapse && glare_far() < CM(300)){
      int out = fx_atan2(pl.m.y - bot_gy, pl.m.x - bot_gx);
      int tx = pl.m.x + fx_cos(out) * 16, ty = pl.m.y + fx_sin(out) * 16;
      if (tx < M(16) || tx > M(37) || ty < M(98) || ty > M(120)){ tx = cx; ty = cy; }
      if (glare_now() < GLARE_T - react) k = keys_to(tx, ty);
    }
    if (ring_now() && !lapse && ring_far() < M(3) + react * 3000) k |= IN_JUMP;
    if (!kind && m->mood != 0 && m->mood != 16 && m->mood != 22 && (m->mood == 25 || !danger)) k |= IN_SEND;
    if (m->mood == 0 || m->mood == 16) k = m->mood == 0 ? keys_to(M(30), M(110)) : 0;
    aim(k, care == 2 ? 1600 : 1000);
    if (m->mood == 0 && far < M(14)) { human_write("U", each); send(); }
  }
  if (watch == 8 && m && m->mood == MOOD_CALM){ film = every; for (int i = 0; i < 900; ++i) aim(0, 600); film = 0; }
  if (watch == 9){ film = every; for (int i = 0; i < 400; ++i) beat(0, 0, 0); film = 0; }
  if (talk) printf("  she is in mood %d after %d s, flames %d of %d, stages at %d %d s, answered %d\n", m ? m->mood : -1, (g_beats - start) / 60, pl.flames, flames_most(), stage_at[1], stage_at[2], answered);
  duel_answered = answered;
  duel_stage1 = stage_at[1];
  duel_stage2 = stage_at[2];
  return !pl.dead && m && (m->mood == MOOD_CALM || m->mood == MOOD_DEAD);
}

#include "contestant.h"

/* The House has its own player and clock. The four arena tours
 * use the same reactions and controls as the combat laboratory. */
static int duel(const char* name, int care, int kind){
  int opponent = kind_of(name);
  if (opponent >= BEAST_BIGDOG && opponent <= BEAST_SUN)
    return play_duel(opponent, care, kind);
  if (!strcmp(name, "mother")) return duel_mother(care, kind, 540, 3);
  printf("nobody here fights with %s\n", name);
  return 0;
}
