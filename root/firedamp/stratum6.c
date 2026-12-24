/* The Salt Cathedral: its light, its echo, its singers, and the Choir. Main
 * process. */
#include "plat.h"
#include "num.h"
#include "sound.h"
#include "game.h"
#include "thing.h"
#include "draught.h"
#include "words.h"
#include "strata.h"
#include "stratum6.h"

#define HINTS 10
/* For somebody who gets nowhere: something to think about, and never the whole of it. */
static char* hints[HINTS] = {
  "This flower knows one colour, and you can burn several.",
  "It wants light for longer than you can stay.",
  "The old light goes wherever the crystal points.",
  "All three at once, and there is only one of you. What burns on without you?",
  "Your echo brings the fire along that you had three seconds ago.",
  "An organ is played with the feet, too.",
  "Blue fire creeps, and it is thinner than you are.",
  "Where blue fire falls it runs both ways.",
  "It has said what it wants to hear, and that still hangs there.",
  "The sparks do not mind what you burn. They keep what they were lit with."
};

#define LATE_TICKS 5400              /* before a late hint is given: a minute and a half, */
#define LATE_AGAIN 7200              /* and before it is given again: in between he is told whom to ask (draught_stays) */
#define HEARD_OUT 150                /* and for which Marl's words can still be read when he has said them */
#define LATES 20
/* A hint for somebody who has been standing before a riddle for a long while. It lets Marl
 * finish what he is saying. */
struct Late {
  int x;                             /* cells */
  int y;
  int text;
  int id;                            /* nobody needs it any more when what this signal is for has been done */
  int ticks;                         /* so long there, or until it may be said again */
  int solved;
};
static struct Late lates[LATES];
static int late_count;
static int quiet;                    /* ticks since something was said */

int nave_may_say(void){
  if (game_reading() || game_speaks()) return 0;
  quiet = -HEARD_OUT;
  return 1;
}

/* ---- Whoever spits at what takes no fire ---- */

#define SHRUGS 16
/* A part of a riddle to which fire does nothing. */
struct Shrug {
  int thing;                         /* its number on the map: once that is done it is gone; -1 if it stays */
  int x;                             /* cells */
  int y;
  int w;
  int h;
};
static struct Shrug shrugs[SHRUGS];
static int shrug_count;

void nave_shrugs(int number, int x, int y, int w, int h){
  if (shrug_count >= SHRUGS) return;
  struct Shrug* s = &shrugs[shrug_count++];
  s->thing = number;
  s->x = x;
  s->y = y;
  s->w = w;
  s->h = h;
}

/* Fire has hit something firm: is it a door of crystal, or something that takes none (strata.h)? In a fight nobody has time
 * for that, nor while the echo leaves him. */
static int knock(int x, int y, int mat, int hue){
  if (play.fight_near || organ_farewell()) return 0;
  if (glass_knock(x, y) || organ_knock(x, y)) return 1;
  for (int i = 0; i < shrug_count; i++){
    struct Shrug* s = &shrugs[i];
    if (x >= s->x && x < s->x + s->w && y >= s->y && y < s->y + s->h && (s->thing < 0 || !game_done(s->thing))) return 1;
  }
  return 0;
}

/* Key E beside a door of crystal (strata.h). No hint comes while the answer can be read. */
static char* ask(void){
  char* text = glass_ask();
  if (text) quiet = -HEARD_OUT;
  return text;
}

#define NEXT_X 160                   /* cells from a riddle to where the draught leads if that is what comes next, or its door */
#define NEXT_Y 90
/* Count how long Wick has been near each riddle, and help him in the end. Whoever is at the one that comes next is not lost,
 * however long it takes him. */
static void tick_lates(void){
  static int next_x;                 /* cells: where the draught leads */
  static int next_y;
  int far;
  int step = play.time % 8 == 0;
  int here = 0;
  quiet = sound_voice() ? num_min(quiet, 0) : quiet + 1;
  if (step) draught_leads(&next_x, &next_y, &far);
  for (int i = 0; i < late_count; i++){
    struct Late* l = &lates[i];
    int dx = num_abs((wick.x >> 8) - l->x);
    int dy = num_abs((wick.y >> 8) - l->y);
    if (dx > 150 || dy > 100) continue;
    if (glass_solved(l->id)){
      if (!l->solved) game_learnt(hints[l->text]);
      l->solved = 1;
    }
    here |= !l->solved && num_abs(next_x - l->x) < NEXT_X && num_abs(next_y - l->y) < NEXT_Y;
    if (!step || quiet < HEARD_OUT || l->solved) continue;
    l->ticks += 8;
    if (l->ticks < LATE_TICKS) continue;
    l->ticks = LATE_TICKS - LATE_AGAIN;
    game_teach(hints[l->text]);
  }
  if (here) draught_stays(NULL);
}

#define STAGES 16
/* A hall to be seen as a whole. */
struct Stage {
  int x;                             /* its corner and its size, cells */
  int y;
  int w;
  int h;
};
static struct Stage stages[STAGES];
static int stage_count;

/* The hall that Wick is in is a picture: it stays where it is, and he moves in it. Along
 * a hall that is longer than the picture is wide it goes with him. */
static void tick_stages(void){
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  for (int i = 0; i < stage_count; i++){
    struct Stage* s = &stages[i];
    if (x < s->x || x >= s->x + s->w || y < s->y || y >= s->y + s->h) continue;
    game_watch(s->w > SCREEN_W ? -1 : (s->x << 8) + (s->w << 7), s->h > SCREEN_W ? -1 : (s->y << 8) + (s->h << 7));
    return;
  }
}

/* Tell the core about the creatures, and reserve what the statues need. */
static void init(void){
  echo_init();
  foes_init();
  choir_init();
  still_init();
  harp_init();
  song_init();
  glass_init();
}

/* The colours and moves of the creatures. Also the moment to forget the map that was
 * here before: this one is about to be built. */
static void dress(void){
  echo_dress();
  foes_dress();
  choir_dress();
  salt_clear();
  glass_clear();
  echo_clear();
  organ_clear();
  foes_clear();
  choir_clear();
  harp_clear();
  song_clear();
  late_count = 0;
  stage_count = 0;
  shrug_count = 0;
}

/* The naves stand: what lights them, what repeats Wick and who sings begin anew. */
static void enter(void){
  sky_enter();
  glass_enter();
  echo_rest();
  organ_rest();
  choir_enter();
}

/* The cold that one of the Choir's voices leaves in Wick makes his steps short. */
static void steer(struct Pad* pad){ choir_steer(); }

/* Doors and lights first, then those who use them. */
static void tick(void){
  tick_lates();
  tick_stages();
  salt_tick();
  glass_tick();
  echo_tick();
  organ_tick();
  if (organ_farewell()) thing_hush();
  foes_tick();
  choir_tick();
  sky_tick();
}

/* From the far view to what flies in front of everything. */
static void draw(void){
  sky_draw();
  salt_draw();
  organ_draw();
  glass_draw();
  choir_draw();
  echo_draw();
  foes_draw();
}

/* A thing of the map that only the Cathedral has: the parts are asked one after the
 * other. */
static int thing(struct Thing* t, int number){
  if (thing_same(t->kind, "late") && late_count < LATES && num_clamp(t->value, 20, 19 + HINTS) == t->value){
    struct Late* l = &lates[late_count++];
    l->x = t->x;
    l->y = t->y;
    l->text = t->value - 20;
    l->id = t->more;
    l->ticks = 0;
    l->solved = 0;
    return 1;
  }
  if (thing_same(t->kind, "stage") && stage_count < STAGES){
    struct Stage* s = &stages[stage_count++];
    s->x = t->x;
    s->y = t->y;
    s->w = t->value;
    s->h = t->more;
    return 1;
  }
  return echo_thing(t, number) || organ_thing(t, number) || salt_thing(t) || glass_thing(t, number);
}

/* Whole again: crystals, candles and doors; silent: songs and the Choir. */
static void rest(void){
  salt_rest();
  glass_rest();
  echo_rest();
  organ_rest();
  foes_clear();
  choir_clear();
}

/* The sixth stratum: see strata.h. */
void stratum6(struct Stratum* s){
  s->boss_music = MUSIC_BOSS + 2;
  s->quiet_end = 1;
  s->init = init;
  s->dress = dress;
  s->enter = enter;
  s->steer = steer;
  s->tick = tick;
  s->draw = draw;
  s->thing = thing;
  s->ask = ask;
  s->knock = knock;
  s->riddle = harp_asked;
  s->rest = rest;
  s->hints = hints;
  s->hint_count = HINTS;
}
