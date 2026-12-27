/* Three independent circuits come back to the screen. Each completed
 * circuit lights one slate. The common things remember switches and doors.
 * The region remembers which lessons were answered, even across a death. */
#include "realm.h"
#include "minds.h"

#define READ 0
#define CLOCK 1
#define REPAIRED 2
#define LESSONS 3
#define RELEASE 4
#define BANKS 37
#define TREADS 8
#define VOICES 7

/* The flame is a painted sheet. Only change it when its light crosses
 * the threshold, keeping a small index instead of searching every tick. */
struct Bank {
  int lamp;
  int hot;
  int cold;
  int lit;
};
static struct Bank bank[BANKS];
static int banks;
static int treads[TREADS];
static int kneel[VOICES];
static int reply[3];
static int light[3];
static int steps;
static int reading;
static int candles;
static int water;
static int lead;
static int screen;
static int screen_back;
static int chant;
static int last_repair;
static int asked;                    /* ticks for which the slates answer a sign at the screen */

/* Piece names may have a suffix. All names here fit the kit's 63 bytes. */
static int part(char* name, char* suffix){
  char word[64];
  int n = 0;
  while (*name && n < 56) word[n++] = *name++;
  while (*suffix && n < 63) word[n++] = *suffix++;
  word[n] = 0;
  return region_piece(word);
}

/* Find a member of one of the single-digit numbered runs. */
static int number(char* stem, int digit, int piece){
  char word[24];
  int n = 0;
  while (*stem && n < 22) word[n++] = *stem++;
  word[n++] = '0' + digit;
  word[n] = 0;
  return piece ? region_piece(word) : thing_named(word);
}

/* A tiny delay keeps the painted fire with the fading pool of light. */
static void flicker(int i){
  struct Bank* a = &bank[i];
  int lit = items[a->lamp].level > 5;
  if (lit == a->lit) return;
  a->lit = lit;
  piece_show(a->hot, lit);
  piece_show(a->cold, !lit);
}

/* When a branch has already been solved, HELLO need not retrace it. */
static void pass(int first, int last){
  for (int i = 0; i < g_region.head->nthing; ++i){
    struct Thing* t = thing_at(i);
    if (t->kind == THING_GOAL && t->p[0] >= first && t->p[0] <= last) thing_state(i, 1);
  }
}

/* Partially filled counters are transient in the common logic. Rebuild
 * them from the individual permanent receipts on entering the Halls. */
static void resume(char* name, int n){
  int i = thing_named(name);
  if (items[i].state != 1) items[i].p[0] = n;
}

/* A finished reply is visible from all three floors, including on return. */
static void shine(int i){
  piece_show(reply[i], 1);
  ring_burst(pl.m.x, pl.m.y, pl.m.z + M(1), 0x9EF, 800);
  flare(pl.m.x, pl.m.y, pl.m.z + M(2), M(10), 330, 215, 90, 80, pl.zone);
  audio_effect(SFX_BELL, 220);
  pass(i == 0 ? 3 : i == 1 ? 13 : 18, i == 0 ? 12 : i == 1 ? 17 : 25);
}

/* ---- What the slates wait for ---- */

#define SLATE_Y CM(2866)
#define SLATE_Z CM(640)
#define SLATE_APART CM(210)
#define ASKED 240

/* Mark k of a slate: the sign that the player has to say there, or -1; *done: whether they have.
 * The first wants an answer at five desks and what one reads in the dark, the second an answer to
 * a face, the third the clock, the steps and an answer to the last hour. */
static int slate_mark(int slate, int k, int* done){
  int* own = region_own();
  *done = 0;
  if (slate == 0){
    *done = k < 5 ? own[LESSONS] >> k & 1 : own[READ] != 0;
    if (k == 5) return SIGN_DARK;
    /* What the writer has on its breast, from the other end. */
    int writer = k < 5 ? number("Writer", k + 1, 0) : -1;
    return writer < 0 ? -1 : g_region.things[writer].p[2] > 0 ? g_region.things[writer].p[2] - 1 ^ 1 : SIGN_SLEEP;
  }
  if (slate == 1) return k == 0 ? SIGN_SLEEP : -1;
  if (k == 0) *done = own[CLOCK] != 0;
  if (k == 1) *done = own[REPAIRED] != 0;
  if (k == 2) *done = items[thing_named("LastHour")].state == 1;
  return k == 0 ? SIGN_AFTER : k == 1 || k == 2 ? SIGN_BEFORE : -1;
}

/* Chalk on what is still blank, gold where it has been answered. */
static void slates_draw(struct Frame* f){
  int up[3];
  int right[3];
  int at[3];
  if (items[screen].state == 1 || pl.m.y < -M(6) || pl.m.y > SLATE_Y) return;
  up[0] = up[1] = right[1] = right[2] = 0;
  up[2] = right[0] = DIR_ONE;
  at[1] = SLATE_Y;
  for (int i = 0; i < 3; ++i){
    if (items[light[i]].state == 1) continue;
    int many = i == 0 ? 6 : i == 1 ? 1 : 3;
    int size = i == 0 ? CM(21) : i == 1 ? CM(58) : CM(25);     /* half of it */
    for (int k = 0; k < many; ++k){
      int done;
      int sign = slate_mark(i, k, &done);
      int colour = done ? 0x5CF : 0x344;
      at[0] = (i - 1) * SLATE_APART + (many == 1 ? 0 : (k % 3 - 1) * CM(56));
      at[2] = SLATE_Z + (many < 6 ? 0 : k < 3 ? CM(32) : -CM(32));
      sign_draw(f, sign, at, right, up, size, 5 * 256, colour, 0);
      /* Asked, it writes itself once more, so that one sees from which end. */
      if (asked && !done) sign_draw(f, sign, at, right, up, size, (ASKED - asked) * 256 / 34, g_sign[sign].colour, 0);
    }
  }
}

/* A sign at the screen: from every slate that is not full yet a few sparks set out for the place
 * where its answer is to be had. */
static void slates_tick(void){
  if (!asked) return;
  asked -= 1;
  if (asked % 4 || asked < ASKED - 100) return;
  for (int i = 0; i < 3; ++i){
    int to = thing_of(THING_GOAL, i == 0 ? 3 : i == 1 ? 13 : 18);
    if (items[light[i]].state == 1 || to < 0) continue;
    int from = (i - 1) * SLATE_APART;
    int dx = items[to].x - from;
    int dy = items[to].y - SLATE_Y;
    int dz = items[to].z + M(1) - SLATE_Z;
    int far = fx_max(fx_near_hypot(dx, dy) >> 8, 1);
    spark_new(from, SLATE_Y - CM(20), SLATE_Z, dx / far * 22, dy / far * 22, dz / far * 22, 120, 72, 0x5CF, SPARK_FLOAT);
  }
}

/* Build the local index after the shared things have been placed. */
void halls_begin(void){
  int* own = region_own();
  banks = 0;
  chant = 0;
  asked = 0;
  last_repair = 0;
  steps = thing_named("Steps");
  reading = region_piece("Reading");
  candles = thing_named("IndexCandles");
  lead = thing_named("Lead");
  screen = thing_named("Screen");
  screen_back = region_piece("ScreenBack");
  water = region_piece("Running");
  piece_show(water, own[CLOCK]);
  piece_show(reading, items[candles].state != 1);
  for (int i = 0; i < TREADS; ++i) treads[i] = number("Tread", i, 1);
  for (int i = 0; i < VOICES; ++i) kneel[i] = number("Kneel", i + 1, 0);
  int done = 0;
  for (int i = 0; i < 3; ++i){
    reply[i] = number("Reply", i + 1, 1);
    light[i] = number("Answer", i + 1, 0);
    int lit = items[light[i]].state == 1;
    piece_show(reply[i], lit);
    done += lit;
  }
  int learned = 0;
  for (int i = 0; i < 5; ++i) learned += own[LESSONS] >> i & 1;
  resume("Lessons", learned);
  resume("WestReply", own[READ] + (learned == 5));
  resume("ClockReply", own[CLOCK] + own[REPAIRED] + (items[thing_named("LastHour")].state == 1));
  resume("Accord", done);
  for (int i = 0; i < g_region.head->nthing; ++i){
    struct Thing* t = thing_at(i);
    if (t->kind != THING_LAMP || t->p[2] != 3 || banks >= BANKS) continue;
    struct Bank* a = &bank[banks];
    a->lamp = i;
    a->hot = part(region_name(t->name), "_on");
    a->cold = part(region_name(t->name), "_off");
    a->lit = -1;
    flicker(banks++);
  }
  /* The common loader can restore a calmed beast in its original pose. */
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->thing < 0) continue;
    if (b->kind == BEAST_PRECENTOR && own[RELEASE]) beast_mood(b, MOOD_CALM);
    if (b->kind == BEAST_ANSWERER && items[b->thing].state == 2) beast_mood(b, MOOD_CALM);
    if (b->kind == BEAST_SOLDIER && b->asleep) beast_anim(b, SOLDIER_OFF, 16);
  }
}

/* Show the missing stones one by one during the common 45-tick repair.
 * They converge on the exact faces of the intact flight at handover. */
static void repair(void){
  struct Item* a = &items[steps];
  int active = a->p[0] == 1;
  if (!active && !last_repair) return;
  last_repair = active;
  for (int i = 0; i < TREADS; ++i){
    int elapsed = 45 - a->timer - i * 4;
    piece_show(treads[i], active && elapsed > 0);
    if (!active || elapsed <= 0) continue;
    int gap = fx_max(16 - elapsed, 0);
    piece_shift(treads[i], 0, 0, -gap * gap * (i+4) / 3);
    if (elapsed == 16) sound_at(SFX_STEP_STONE, a->x, a->y - M(i), a->z, 150);
  }
}

/* Each of the seven singers falls quiet in order, then the last door lifts. */
static void release(int* own){
  if (!own[RELEASE] || items[lead].state == 1) return;
  /* Wait for a view through the first door. The walk from the far
   * side of the choir can otherwise outlast the whole procession. */
  if (own[RELEASE] == 1 && (pl.m.y < M(62) || fx_abs(pl.m.x) > M(7))) return;
  int t = ++own[RELEASE];
  if (t % 24 == 0 && t <= VOICES * 24){
    struct Item* k = &items[kneel[t / 24 - 1]];
    ring_burst(k->x, k->y, k->z + M(1), 0x9BF, 420);
    sound_at(SFX_ORDER_MUTE, k->x, k->y, k->z, 170);
  }
  if (t >= VOICES * 24 + 20){
    tell_named("Lead", 1);
    g_quake = 26;
  }
}

/* The darkness must be seen in person. Switching the lamp off from the
 * doorway uncovers the mark, then approaching it registers the discovery. */
void halls_tick(void){
  int* own = region_own();
  for (int i = g_ticks & 7; i < banks; i += 8) flicker(i);
  repair();
  release(own);
  slates_tick();
  if (items[screen].state != 1 && pl.m.y > M(24) && pl.m.z < M(4) && fx_abs(pl.m.x) < M(6)){
    if (g_ticks % 240 == 0) audio_call(CALL_HELLO_ANSWER, 75);
  }
  if (own[CLOCK]) hum_at(HUM_CLOCK, -M(26), M(21), M(1), 155);
  if (g_ticks % 8 == 0){
    int dark = items[candles].level < 4;
    piece_show(reading, dark);
    if (dark && !own[READ] && pl.m.x > -M(49) && pl.m.x < -M(43) && pl.m.y > M(19) && pl.m.z >= M(9)){
      own[READ] = 1;
      tell_named("WestReply", 1);
      ring_burst(-M(46), M(23), M(13), 0xDEF, 480);
      audio_moment(MOMENT_SECRET, 0);
    }
  }
  if (chant > 0) --chant;
}

/* An unbroken chain of seven signs is visible above the kneeling figures. */
void halls_draw(struct Frame* f){
  /* Only the picture needs this second face. A closed leaf belongs to
   * the nave, so the choir normally visits the nave just to see its back.
   * Offsetting the copy onto the original plane keeps the door still
   * when it starts to open. Leave collision and the path graph alone. */
  if (screen >= 0 && items[screen].piece >= 0 && screen_back >= 0 && f->scene.cam.zone == g_region.pieces[screen_back].zone &&
      items[screen].level == 0 && f->scene.piece[items[screen].piece].how != PIECE_AWAY){
    int door = g_region.things[screen].p[0];
    struct PieceAt* back = &f->scene.piece[screen_back];
    back->how = PIECE_SHIFTED;
    back->y = g_region.pieces[items[screen].piece].hi[1] - g_region.pieces[screen_back].hi[1];
    f->scene.shut[door] = 1;
  }
  slates_draw(f);
  int* own = region_own();
  if (pl.m.y > M(55) && pl.m.y < M(80)){
    int up[3];
    int right[3];
    int at[3];
    up[0] = up[1] = right[1] = right[2] = 0;
    up[2] = right[0] = DIR_ONE;
    for (int i = own[RELEASE] / 24; i < VOICES; ++i){
      struct Item* k = &items[kneel[i]];
      at[0] = k->x;
      at[1] = k->y;
      at[2] = k->z + CM(215);
      sign_draw(f, SIGN_CLOSE, at, right, up, CM(53), (g_ticks + i * 19) % 160 * 9, 0x69F, 0);
    }
  }
  if (!(st.flags & SAVED_RING) && pl.m.y > M(78)){
    glow_add(f, -CM(240), M(96), -CM(320), 140, 0x6DF, GLOW_RING, 0);
    glow_add(f, -CM(240), M(96), -CM(320), 70, 0xBEF, GLOW_RING, 0);
  }
  if (chant) glow_add(f, -M(26), M(21), M(3), 100 + chant * 3, 0xAEF, GLOW_RING, 0);
}

/* With both rings on the staff the way goes on from the lower landing: to that one of the two
 * places in which there is still something to do, and when there is nothing, out by the shaft. */
int halls_goal(int* x, int* y, int* z){
  if (!(st.flags & SAVED_RING)) return 0;
  int to = thing_named(!(st.flags & SAVED_SEA) ? "ToSea" : !(st.flags & SAVED_WOOD) ? "ToWood" : "ToShaft");
  if (to < 0) return 0;
  *x = items[to].x;
  *y = items[to].y;
  *z = items[to].z;
  return 1;
}

/* Register the clock once. BEFORE at its face replays the memory. */
int halls_sign(int sign, int x, int y, int z){
  int* own = region_own();
  if (items[screen].state != 1 && fx_abs(x) < M(5) && y > M(26) && y < M(37) && z < M(10)){
    if (!asked) sound_at(SFX_CHAIN, 0, M(29), M(2), 170);
    asked = ASKED;
    return 1;
  }
  if (fx_abs(x + M(26)) > M(4) || fx_abs(y - M(22)) > M(4) || fx_abs(z - M(3)) > M(4)) return 0;
  if (sign == SIGN_BEFORE) return scene_begin(3, -M(26), M(18), 0, ANGLE_QUARTER);
  if (sign != SIGN_AFTER) return 0;
  chant = 75;
  if (!own[CLOCK]){
    own[CLOCK] = 1;
    piece_show(water, 1);
    tell_named("ClockReply", 1);
    audio_effect(SFX_AFTER_GROW, 230);
    g_quake = 25;
  }
  return 1;
}

/* Local reactions complement the automatic routing through the three
 * logic counters. The saved flags prevent repeated toggles earning credit. */
void halls_signal(int name, int on){
  if (!on) return;
  int* own = region_own();
  if (named(name, "Answer1")) shine(0);
  else if (named(name, "Answer2")) shine(1);
  else if (named(name, "Answer3")) shine(2);
  else if (named(name, "Restored") && !own[REPAIRED]){
    own[REPAIRED] = 1;
    tell_named("ClockReply", 1);
  } else if (named(name, "Memory")) scene_begin(3, -M(32), M(23), -M(12), 0);
  else if (named(name, "AtDial")) chant = 65;
  else if (named(name, "Carillon")) audio_call(CALL_HELLO_ANSWER, 180);
  else if (named(name, "Screen")) g_quake = 36;
  else if (named(name, "RingTwo") && !(st.flags & SAVED_RING)){
    st.flags |= SAVED_RING;
    audio_moment(MOMENT_RING, 0);
    ring_burst(pl.m.x, pl.m.y, pl.m.z + M(1), 0x6EF, 800);
    pass(26, 30);
  }
}

/* Only a completed exchange counts at a desk. A violent interruption
 * leaves the lesson available on the next attempt. */
void halls_beast(struct Beast* b, int what){
  if (what == BEAST_NOTICED) return;
  int* own = region_own();
  if (b->kind == BEAST_PRECENTOR){
    own[RELEASE] = 1;
    audio_music(MUSIC_HALLS);
    audio_layers(1);
    pass(26, 28);
  }
  if (b->kind != BEAST_ANSWERER || b->thing < 0) return;
  for (int i = 0; i < 5; ++i){
    if (b->thing != number("Writer", i+1, 0)) continue;
    if (what == BEAST_DIED) thing_state(b->thing, 0);
    else if (!(own[LESSONS] & (1 << i))){
      own[LESSONS] |= 1 << i;
      tell_named("Lessons", 1);
    }
  }
}
