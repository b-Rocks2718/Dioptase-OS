/* What can be lit, turned and pulled in the Drowned Cistern: candles, globes,
 * valves, wheels and sluice levers. They are creatures that keep still, so that
 * spits find them and key E can be used on them. Main process.
 *
 *   foe x y candle id n       burns until it gets wet when it is lit, and a nova lights whatever is near. With n
 *                             CANDLE_GREETS it lights itself when Wick first sees it; CANDLE_FOREVER: always again, and it
 *                             gives a flame to whoever comes with a last ember; CANDLE_VIOLET: it takes no other fire, and
 *                             burns under water; CANDLE_GREAT: the same, for the lamp bearer. When all with the same id
 *                             burn at once they stay lit, and signal id is on
 *   foe x y globe id          the same for green fire and a jelly's shock; it stays awake
 *   foe x y valve n           turned with E: 0..2 the levels of the lake
 *   foe x y wheel n           turned once: 0 the lock, 1 the pipe to the fountains, 2 the last drain
 *   foe x y sluice n t        a lever, pulled with E or hit: hall n runs empty for t ticks */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "land.h"
#include "game.h"
#include "flame.h"
#include "thing.h"
#include "sound.h"
#include "stratum3.h"

/* ---- Candles and globes ---- */

/* e: their group, f: what kind of candle it is, a: the hue they burn in, b: has greeted; when it was lit, for the great one. */
#define CANDLE_DARK 0
#define CANDLE_BURNS 1
#define CANDLE_STAYS 2
#define CANDLE_GREETS 1
#define CANDLE_FOREVER 2
#define CANDLE_VIOLET 3
#define CANDLE_GREAT 4
#define CANDLE_AGAIN 170             /* ticks until one that burns forever does */
#define CANDLE_WARMS 26              /* cells: whoever is as close as that is warmed, */
#define CANDLE_FOOD 2                /* by 1/16 points of flame in a tick */
#define CANDLE_GIVES 32              /* cells */
#define CANDLE_GLINTS 110            /* ticks */
#define CANDLE_GIFT 25               /* points of flame */
#define CANDLE_NOVA 46               /* cells: so far around him a nova lights them, also those that it has only just laid dry */
#define NOVA_COOL 26                 /* play.form_cool in the tick after he has let one go */
static int nova_bursts;              /* he has just done that */

/* One of a group that has to burn at once: what waits for that shows all of them in small. */
struct Member {
  int id;                            /* the signal they send */
  int thing;                         /* its number on the map */
  int x;                             /* cells */
  int y;
  int hue;                           /* of the fire it is made for */
};
#define MEMBERS 24
static struct Member members[MEMBERS];
static int member_count;

void candles_find(void){
  member_count = 0;
  for (int i = 0; i < land->things && member_count < MEMBERS; i++){
    struct Thing* t = &land->thing[i];
    if (!thing_same(t->kind, "foe") || !t->value) continue;
    int globe = thing_same(t->word, "globe");
    if (!globe && !thing_same(t->word, "candle")) continue;
    struct Member* m = &members[member_count++];
    m->id = t->value;
    m->thing = i;
    m->x = t->x;
    m->y = t->y;
    m->hue = globe ? HUE_COPPER : t->more == CANDLE_VIOLET || t->more == CANDLE_GREAT ? HUE_POTASSIUM : HUE_CARBON;
  }
}

/* Does it burn now, or for good? */
static int member_burns(struct Member* m){
  if (game_done(m->thing)) return 1;
  for (int i = 0; i < BEASTS; i++) if (beasts[i].kind && beasts[i].thing == m->thing) return beasts[i].state;
  return 0;
}

int candles_burn(int id){
  for (int i = 0; i < member_count; i++) if (members[i].id == id && !member_burns(&members[i])) return 0;
  return 1;
}

#define PLATE_R 2150                 /* 1/256 cells */
#define PLATE_IN 1150                /* how far from its middle the outermost dots are */
void candles_plate(int id, int x, int y){
  int left = 1 << 20;
  int right = 0;
  int top = 1 << 20;
  int bottom = 0;
  for (int i = 0; i < member_count; i++){
    struct Member* m = &members[i];
    if (m->id != id) continue;
    left = num_min(left, m->x);
    right = num_max(right, m->x);
    top = num_min(top, m->y);
    bottom = num_max(bottom, m->y);
  }
  int wide = num_max(right - left, bottom - top);
  if (wide <= 0) return;
  skin_open();
  skin_ball(x, y, PLATE_R, SKIN_BRASS);
  skin_layer = 2;
  skin_ball(x, y, PLATE_R - 260, SKIN_GLOOM);
  skin_layer = 4;
  for (int i = 0; i < member_count; i++){
    struct Member* m = &members[i];
    if (m->id == id) skin_ball(x + (m->x * 2 - left - right) * PLATE_IN / wide, y + (m->y * 2 - top - bottom) * PLATE_IN / wide, 330, SKIN_FIRE(m->hue, member_burns(m) ? 6 : 1));
  }
  skin_close(0);
  fire_lamp(x, y, 9, HUE_CRYOLITE, 260);
}

/* One that has been lit together with all of its group burns from the beginning. */
static void candle_begin(struct Beast* b){
  if (b->thing >= 0 && game_done(b->thing)) b->state = CANDLE_STAYS;
}

/* Globes and candles have the same states and share most of what follows. Is it a
 * globe? */
static int is_globe(struct Beast* b){ return thing_same(b->kind->name, "globe"); }

/* It takes fire of that hue. When all of its group burn at once they stay lit, and
 * that is saved. What a hint said about them is over then, and the picture goes to what they have opened. */
static void candle_light(struct Beast* b, int hue){
  if (b->state == CANDLE_DARK){
    sound_play(SFX_WHOOSH, num_max(20, 110 - b->far / 2), 420);
    sound_play(SFX_BELL, num_max(20, 110 - b->far / 2), 300 + (b->thing & 3) * 40);
    spark_fire(SPARK_EMBER, b->x, b->y - 1000, 10, 400, 0, -160, hue);
  }
  b->a = hue;
  if (b->f == CANDLE_GREAT && b->state == CANDLE_DARK){
    b->b = b->age;
    game_flash(70);
    game_shake(700);
    sound_play(SFX_WHOOSH, 256, 130);
    spark_fire(SPARK_SPARK, b->x, b->y, 70, 1500, 0, -200, HUE_POTASSIUM);
    thing_show((b->x >> 8) - 60, (b->y >> 8) - 12, 90);
  }
  beast_go(b, CANDLE_BURNS);
  if (!b->e || !candles_burn(b->e)) return;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* o = &beasts[i];
    if (o->kind != b->kind || o->e != b->e) continue;
    o->state = CANDLE_STAYS;
    if (o->thing >= 0) game_do(o->thing);
    spark_fire(SPARK_SPARK, o->x, o->y - 1000, 20, 900, 0, -200, HUE_CARBON);
  }
  sound_sting(STING_LAMP);
  game_save();
  game_taught();
  cistern_opened(b->e);
}

/* Water puts it out, with a hiss. */
static void candle_out(struct Beast* b){
  beast_go(b, CANDLE_DARK);
  sound_play(SFX_SPAT, 70, 420);
  spark_burst(SPARK_DUST, b->x, b->y - 1000, 5, 160, 0, -120, 34, skin_mix(110, 110, 116, 0), 1);
}

/* Does it take only violet fire? */
static int is_violet(struct Beast* b){ return b->f == CANDLE_VIOLET || b->f == CANDLE_GREAT; }

/* What is to be read about one that belongs to a door. The others are there for their light. */
static char* candle_use(struct Beast* b, int now){
  if (!b->e) return NULL;
  if (now && !b->state && is_violet(b)) game_wants(HUE_POTASSIUM);
  return thing_tells(b, now, b->f == CANDLE_GREAT ? "Her lamp is dark, and she still holds it up." :
                             wet_at(b->x, b->y) ? "The glass is full of water." : "A votive candle, one of several.", NULL);
}

/* Whatever fire hits it lights it, except that a violet one wants violet fire: any
 * other only makes it smoke, and a note says why. Nothing harms it. */
static int candle_struck(struct Beast* b, int points, int hue, int x, int y){
  if (hue >= HUES || b->state == CANDLE_STAYS) return 0;
  if (!is_violet(b) || hue == HUE_POTASSIUM) candle_light(b, hue);
  else if (b->timer > 30){
    b->timer = 0;
    candle_out(b);
    game_wants(HUE_POTASSIUM);
  }
  return 0;
}

/* Those under water are easier to hit: whoever aims there has no time. */
#define CANDLE_R 2700
#define CANDLE_WIDE 4300
static int candle_touches(struct Beast* b, int x, int y, int r){
  int dx = num_abs(x - b->x);
  int dy = num_abs(y - b->y);
  int all = r + (b->f == CANDLE_VIOLET ? CANDLE_WIDE : CANDLE_R);
  return dx < all && dy < all && num_length(dx, dy) < all;
}

/* Like every fire it feeds a flame that comes close. */
static void candle_warms(struct Beast* b){
  if (b->state == CANDLE_DARK || b->far > CANDLE_WARMS || play.died || play.ember || play.flame >= game_most()) return;
  play.flame = num_min(play.flame + CANDLE_FOOD, game_most());
  if (b->age % 9) return;
  int dx = wick.x - b->x;
  int dy = wick.y - b->y;
  spark_add(SPARK_GLINT, b->x + num_spread(500), b->y - 600 + num_spread(500), dx / 18, dy / 18, 18, fire_tone(b->a, 6), 1 + SPARK_ADD);
}

/* It warms who is near, catches fire from flames that touch it and from a nova, and burns until it is wet. Some light
 * themselves: once to greet him, or again and again. */
#define CANDLE_DRIES 20              /* ticks for which one burns in any case */
static void candle_think(struct Beast* b){
  candle_warms(b);
  b->spent = b->state == CANDLE_STAYS || b->f == CANDLE_FOREVER;
  if (b->state == CANDLE_STAYS){
    thing_send(b->e, 1);
    return;
  }
  if (b->state == CANDLE_DARK){
    /* What can be lit glints from time to time. */
    if ((b->age + b->thing * 37) % CANDLE_GLINTS == 0 && b->far < 190) spark_add(SPARK_GLINT, b->x + num_spread(300), b->y - 700, 0, -20, 22, is_violet(b) ? fire_tone(HUE_POTASSIUM, 6) : skin_mix(240, 214, 150, 0), 2 + SPARK_ADD);
    int c = b->age % 4 == 0 ? world_at((b->x >> 8) + num_spread(5), (b->y >> 8) - 2 + num_spread(5)) : 0;
    if (nova_bursts && b->far < CANDLE_NOVA && (!is_violet(b) || saved.hue == HUE_POTASSIUM)) candle_light(b, saved.hue);
    else if (CELL_MAT(c) == FLAME && !is_violet(b)) candle_light(b, COL_HUE(CELL_COL(c)));
    else if (b->f <= CANDLE_FOREVER && b->f > 0 && b->far < 170 && !play.died && (b->f == CANDLE_FOREVER ? !b->b || b->timer > CANDLE_AGAIN : !b->b && b->sees)){
      b->b = 1;
      candle_light(b, HUE_CARBON);
    }
    return;
  }
  if (b->f == CANDLE_FOREVER && play.ember && !play.died && b->far < CANDLE_GIVES){
    flame_gain(CANDLE_GIFT);
    sound_play(SFX_WHOOSH, 200, 330);
    for (int i = 0; i < 24; i++) spark_add(SPARK_GLINT, b->x + (wick.x - b->x) * i / 24, b->y + (wick.y - b->y) * i / 24 - i * (24 - i) * 12, num_spread(90), num_spread(90), 16 + i, fire_tone(b->a, 5), 2 + SPARK_ADD);
  }
  if (b->timer <= CANDLE_DRIES || b->a == HUE_POTASSIUM || !wet_at(b->x + num_spread(900), b->y - num_random(1200))) return;
  candle_out(b);
}

#define SOAKED 5000                  /* 1/256 cells: how far a bucket of water spreads */
void candles_wet(int x, int y){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (b->kind && b->state == CANDLE_BURNS && num_abs(b->x - x) < SOAKED && num_abs(b->y - y) < SOAKED && thing_same(b->kind->name, "candle")) candle_out(b);
  }
}

/* The fire in the lamp bearer's lantern: tongues that stand around the crystal, and
 * a star that turns slowly. */
static void great_draw(struct Beast* b){
  int grown = num_min(b->age - b->b, 60) * 256 / 60;
  skin_open();
  for (int i = 0; i < 6; i++){
    int a = b->age * 3 + i * TURN / 6;
    int far = (1700 + (num_sin(b->age * 13 + i * 170) >> 4)) * grown >> 8;
    skin_limb(b->x, b->y, 700 * grown >> 8, b->x + (num_cos(a) * (far >> 4) >> 8), b->y + (num_sin(a) * (far >> 4) >> 8), 130, SKIN_FIRE(HUE_POTASSIUM, 5));
  }
  skin_layer = 2;
  for (int k = 6; k >= 0; k--) skin_ball(b->x + (num_sin(b->age * 23 + k * 180) * k >> 8), b->y + ((900 - k * 620) * grown >> 8), (1250 - k * 150) * grown >> 8, SKIN_FIRE(HUE_POTASSIUM, num_clamp(7 - k / 2, 3, 7)));
  skin_close(b->flash);
  fire_lamp(b->x, b->y, 40, HUE_POTASSIUM, (1300 + (num_sin(b->age * 9) >> 5)) * grown >> 8);
}

/* The lamp itself is a prop, "decor-k": what is drawn is its light. */
static void candle_draw(struct Beast* b){
  int x = b->x;
  int y = b->y;
  if (!b->state) return;
  if (b->f == CANDLE_GREAT){
    great_draw(b);
    return;
  }
  int lick = num_sin(b->age * 41) >> 6;
  skin_open();
  for (int k = 5; k >= 0; k--) skin_ball(x + (num_sin(b->age * 27 + k * 200) * k >> 8), y + 400 - k * (400 + lick), 760 - k * 110, SKIN_FIRE(b->a, num_clamp(6 - k, 1, 7)));
  skin_layer = 2;
  skin_ball(x, y + 300, 420, SKIN_FIRE(b->a, 7));
  skin_close(b->flash);
  fire_lamp(x, y - 400, 18, b->a, 932);
}

int candle_near(int x, int y, int range, int* cx, int* cy){
  int least = range;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->state != CANDLE_BURNS || !thing_same(b->kind->name, "candle")) continue;
    int far = num_length(num_clamp(b->x - x, -90000, 90000) >> 2, num_clamp(b->y - y, -90000, 90000) >> 2) >> 6;
    if (far >= least) continue;
    least = far;
    *cx = b->x >> 8;
    *cy = (b->y >> 8) - 4;
  }
  return least < range;
}

/* A globe has been woken: is it the last one? */
static void globe_wakes(struct Beast* b){
  if (!b->state) candle_light(b, HUE_COPPER);
}

/* Only green fire wakes it, and at any other it shows that. */
static int globe_struck(struct Beast* b, int points, int hue, int x, int y){
  if (hue == HUE_COPPER) globe_wakes(b);
  else if (hue < HUES && !b->state) game_wants(HUE_COPPER);
  return 0;
}

/* What it waits for. */
static char* globe_use(struct Beast* b, int now){ return thing_wants(b, now, HUE_COPPER); }

/* Once it is awake it stays so until he rests, and for good when all of its group are. */
static void globe_think(struct Beast* b){
  b->spent = b->state == CANDLE_STAYS;
  if (b->state == CANDLE_STAYS) thing_send(b->e, 1);
}

/* A ball of glass in a claw of brass that grows out of the wall, with a small storm in it when it is on. */
static void globe_draw(struct Beast* b){
  int x = b->x;
  int y = b->y;
  int on = b->state;
  skin_open();
  skin_ball(x, y + 2700, 900, SKIN_BRASS);
  skin_limb(x, y + 2600, 600, x, y + 1500, 500, SKIN_BRASS);
  for (int s = -1; s <= 1; s += 2) skin_limb(x, y + 1700, 340, x + s * 1500, y + 300, 220, SKIN_BRASS);
  skin_layer = 2;
  skin_ball(x, y, 1500, on ? SKIN_FIRE(HUE_COPPER, 3) : C_GLASS);
  if (on) for (int i = 0; i < 3; i++){
    int a = num_random(TURN);
    skin_limb(x, y, 260, x + num_cos(a) * 5 / 16, y + num_sin(a) * 5 / 16, 160, SKIN_FIRE(HUE_COPPER, 6));
  }
  skin_dot(x - 600, y - 700, C_GLASS + 1);
  skin_dot(x - 900, y - 400, C_GLASS + 1);
  skin_close(b->flash);
  fire_lamp(x, y, on ? 20 : 7, HUE_COPPER, on ? 900 + num_spread(120) : 170);
}

#define BOLT_STEPS 14
void globes_shocked(int x, int y, int reach){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->state || num_abs(b->x - x) > reach || num_abs(b->y - y) > reach || !is_globe(b)) continue;
    /* It can be seen how that gets there. */
    for (int k = 1; k < BOLT_STEPS; k++) spark_add(SPARK_GLINT, x + (b->x - x) * k / BOLT_STEPS + num_spread(700), y + (b->y - y) * k / BOLT_STEPS + num_spread(700), 0, 0, 24 + num_random(20), fire_tone(HUE_COPPER, 6), 2 + SPARK_ADD);
    globe_wakes(b);
  }
}

/* ---- Valves and wheels ---- */

/* a: how far it has been turned, 1/16 of an angle. Both are drawn over the wheel
 * that is painted on the prop "decor-d". */
#define VALVE_TURNS 70               /* ticks */
#define VALVE_LOOKS 45               /* one that sticks shows after so many what is in its way, */
#define LOGS_LOOK 90                 /* for so many */
#define WHEEL 3000

/* Each has been left in another position. Fire goes past it to what is behind. */
static void valve_begin(struct Beast* b){
  b->a = num_random(TURN);
  b->spent = 1;
}

/* Does anything come of turning the valve for a level? */
static int valve_works(int which){
  return which == LAKE_HIGH || (which == LAKE_MIDDLE && cistern_works(WORKS_SLUICE)) || (which == LAKE_LOW && cistern_works(WORKS_LOCK));
}

/* The valve of the lowest level is under a lid until the lock lets the lake go that far: there is nothing to try. */
static int is_covered(struct Beast* b){ return b->e == LAKE_LOW && !cistern_works(WORKS_LOCK); }

/* Each valve has a tone. Left, right, left is the beginning of a song. */
static int sung;                     /* how much of it has been heard */
int valves_sung(void){ return sung; }

/* A valve gives its tone. If that was the last of the three, the wall answers, once
 * and for all. */
static void sing(int which){
  int next = sung == 1 ? LAKE_LOW : LAKE_HIGH;
  sound_play(SFX_BELL, 220, 150 + which * 75);
  sung = which == next ? sung + 1 : which == LAKE_HIGH ? 1 : 0;
  if (sung < 3 || cistern_works(WORKS_SONG)) return;
  cistern_make(WORKS_SONG);
  sound_sting(STING_FOUND);
  int x;
  int y;
  if (thing_find("grate", SIGNAL_WORKS + WORKS_SONG, &x, &y) >= 0) thing_show(x, y - TILE / 2, LOGS_LOOK);
}

/* Turn it, or with now = 0 only say what E would do. If the lake cannot go to its
 * level it sticks, and the water in the glass trembles. */
static char* valve_use(struct Beast* b, int now){
  if (b->timer < VALVE_TURNS && b->state) return NULL;
  if (is_covered(b)) return NULL;
  if (!now) return "E";
  sound_play(SFX_LEVER, 220, 200);
  b->flash = 10;
  beast_go(b, 1);
  if (!valve_works(b->e)){
    sound_play(SFX_NO, 200, 200);
    glass_tremble();
  } else if (cistern_wants() != b->e) cistern_send(b->e);
  sing(b->e);
  return "E";
}

/* It glints as long as it would send the lake somewhere else. After E it turns for a
 * while, or shakes if it is stuck, and then the picture goes to what is in its way. */
static void valve_think(struct Beast* b){
  int works = valve_works(b->e);
  int x;
  int y;
  if (works && cistern_wants() != b->e) thing_glint(b->x - 1500, b->y - 1900, b->thing);
  if (!b->state || b->timer >= VALVE_TURNS) return;
  if (works) b->a += num_sin(b->timer * 512 / VALVE_TURNS) * 12 >> 12;
  else b->a += b->timer < 12 ? 6 : num_spread(4);
  if (works || b->timer != VALVE_LOOKS || thing_find("jam", -1, &x, &y) < 0 || !thing_show(x, y, LOGS_LOOK)) return;
  if (!cistern_works(SEEN_LOGS)) cistern_make(SEEN_LOGS);
}

/* A rim, six spokes, and a hub that glows in that hue; strong is how bright. */
static void wheel_picture(struct Beast* b, int hue, int strong){
  skin_open();
  for (int i = 0; i < 22; i++){
    int a = b->a + i * TURN / 22;
    skin_ball(b->x + (num_cos(a) * (WHEEL >> 4) >> 8), b->y + (num_sin(a) * (WHEEL >> 4) >> 8), 330, SKIN_BRASS);
  }
  for (int i = 0; i < 6; i++){
    int a = b->a + i * TURN / 6;
    skin_limb(b->x, b->y, 230, b->x + (num_cos(a) * (WHEEL >> 4) >> 8), b->y + (num_sin(a) * (WHEEL >> 4) >> 8), 200, SKIN_BRASS);
  }
  skin_layer = 2;
  skin_ball(b->x, b->y, 760, SKIN_LEATHER);
  skin_ball(b->x, b->y, 480, SKIN_FIRE(hue, strong > 300 ? 6 : 3));
  skin_close(b->flash);
  fire_lamp(b->x, b->y, 14, hue, strong);
}

/* The pipe from a valve up to the mark on the glass that it stands for. While the lake is sent there light runs along it. */
#define PIPE_R 430
#define PIPE_LIGHTS 420              /* 1/256 cells in a tick */
static void pipe_draw(struct Beast* b){
  int gx;
  int gy;
  int wide = glass_mark(b->e, &gx, &gy);
  if (!wide) return;
  int side = b->x < gx ? -1 : 1;
  gx += side * (wide + 300);
  int up = num_max(b->y - gy, 0);
  int all = up + num_abs(b->x - gx);
  skin_open();
  skin_limb(b->x, b->y, PIPE_R, b->x, gy, PIPE_R, SKIN_BRASS);
  skin_limb(b->x, gy, PIPE_R, gx, gy, PIPE_R, SKIN_BRASS);
  skin_layer = 2;
  skin_ball(b->x, gy, PIPE_R * 3 / 2, SKIN_BRASS);
  skin_limb(gx, gy - 500, 260, gx, gy + 500, 260, SKIN_IRON);
  if (b->state && b->timer < VALVE_TURNS * 2 && cistern_wants() == b->e) for (int s = b->timer * PIPE_LIGHTS % 2600; s < all; s += 2600)
    skin_ball(s < up ? b->x : b->x - side * (s - up), s < up ? b->y - s : gy, 330, SKIN_FIRE(HUE_CRYOLITE, 6));
  skin_close(0);
}

/* Four boards of iron with bolts, over a valve that is of no use yet. */
static void lid_draw(struct Beast* b){
  skin_open();
  for (int i = -2; i < 2; i++) skin_limb(b->x - WHEEL, b->y + i * 1700 + 850, 900, b->x + WHEEL, b->y + i * 1700 + 850, 900, SKIN_IRON);
  skin_layer = 2;
  for (int s = -1; s <= 1; s += 2) for (int i = -1; i <= 1; i += 2) skin_ball(b->x + s * (WHEEL - 200), b->y + i * 2500, 380, SKIN_BRASS);
  skin_close(0);
}

/* Its hub is green when the lake is at its level. */
static void valve_draw(struct Beast* b){
  int here = cistern_wants() == b->e;
  pipe_draw(b);
  if (is_covered(b)) lid_draw(b);
  else wheel_picture(b, here ? HUE_COPPER : HUE_SODIUM, here ? 460 : 220);
}

/* The wheels elsewhere: what is behind each of them. */
#define WHEEL_LOCK 0
#define WHEEL_PIPE 1
#define WHEEL_LAST 2

/* Has it done what it is for? */
static int wheel_done(int which){
  return which == WHEEL_PIPE ? cistern_works(WORKS_PIPE) : which == WHEEL_LAST ? cistern_works(WORKS_LAST) : cistern_wants() == LAKE_LOW;
}

/* Turn it, or with now = 0 only say whether that can be done. */
static char* wheel_use(struct Beast* b, int now){
  if (b->state || wheel_done(b->e)) return NULL;
  if (now){
    sound_play(SFX_LEVER, 256, 160);
    beast_go(b, 1);
  }
  return "E";
}

/* Fire goes past it. */
static void wheel_begin(struct Beast* b){ b->spent = 1; }

/* It glints until somebody turns it. When it has come round, the lid of the pipe opens and is shown, or the lake sinks all
 * the way; what opens down there is shown when it has. */
static void wheel_think(struct Beast* b){
  if (!b->state && !wheel_done(b->e)) thing_glint(b->x - 1500, b->y - 1900, b->thing);
  if (!b->state) return;
  b->a += num_sin(b->timer * 512 / VALVE_TURNS) * 16 >> 12;
  if (b->timer % 12 == 0) sound_play(SFX_CLANG, 90, 220 + b->timer);
  if (b->timer < VALVE_TURNS) return;
  beast_go(b, 0);
  if (b->e == WHEEL_PIPE){
    cistern_make(WORKS_PIPE);
    thing_show_work(SIGNAL_WORKS + WORKS_PIPE);
    return;
  }
  cistern_make(b->e == WHEEL_LOCK ? WORKS_LOCK : WORKS_LAST);
  cistern_send(LAKE_LOW);
}

/* Its hub is red until it has done what it is for. */
static void wheel_draw(struct Beast* b){
  int done = wheel_done(b->e);
  wheel_picture(b, done ? HUE_COPPER : HUE_STRONTIUM, done ? 300 : 460 + (num_sin(b->age * 12) >> 5));
}

/* What fire does to iron: nothing. */
static int not_struck(struct Beast* b, int points, int hue, int x, int y){ return 0; }

/* ---- Sluice levers ---- */

/* High on the walls of halls that are full of water: one pull, and the hall runs
 * empty for a while. d: it can be pulled, e: the hall, f: ticks. */
#define LEVER_REST 240               /* ticks until it can be pulled again when the water is back */
#define LEVER_LAMP 12                /* cells: so high above it hangs its lamp */
#define LEVER_R 20                   /* cells from the middle between both that count as a hit */
#define LEVER_FOOT 20                /* cells: so far below it the reach of E is measured from */
#define LEVER_BROKEN 2               /* a state: 0 is up, 1 has been pulled */
static int open_ticks[2];
static int shut_ticks[2];
static struct Beast* last_pulled;

int sluice_open(int which){ return open_ticks[which & 1]; }

void sluice_shut(int which){
  open_ticks[which & 1] = 0;
  shut_ticks[which & 1] = LEVER_REST;
}

void sluice_waits(int which, int ticks){ shut_ticks[which & 1] = ticks; }

/* Can it be pulled? Not while its hall runs empty, nor for a while after that. */
static int lever_ready(struct Beast* b){ return b->state != LEVER_BROKEN && !open_ticks[b->e & 1] && !shut_ticks[b->e & 1]; }

/* Down with it: its hall runs empty for as long as the map says. */
static void pull(struct Beast* b){
  open_ticks[b->e & 1] = b->f > 0 ? b->f : 360;
  last_pulled = b;
  beast_go(b, 1);
  b->flash = 12;
  sound_play(SFX_LEVER, 256, 180);
  sound_play(SFX_VALVE, 256, 200);
  spark_burst(SPARK_SPARK, b->x, b->y, 12, 800, 0, 0, 24, fire_tone(HUE_COPPER, 6), 1);
}

/* E pulls it. */
static char* sluice_use(struct Beast* b, int now){
  if (!lever_ready(b)) return NULL;
  if (now) pull(b);
  return "E";
}

/* Any fire does the same that hits it or its lamp, but not the mere touch of a flame. While it cannot be pulled it rings
 * dull. */
static int sluice_struck(struct Beast* b, int points, int hue, int x, int y){
  if (points <= 2) return 0;
  if (lever_ready(b)) pull(b);
  else if (b->timer > 20 && b->age % 4 == 0){
    sound_play(SFX_CLANG, 110, 150);
    spark_burst(SPARK_DUST, x, y, 3, 300, 0, 60, 20, skin_mix(96, 92, 100, 0), 1);
  }
  return 0;
}

/* Is a circle in its handle or its lamp? */
static int sluice_touches(struct Beast* b, int x, int y, int r){
  int far = r + (LEVER_R << 8);
  int dx = num_abs(x - b->x);
  int dy = num_abs(y - b->y + (LEVER_LAMP << 7));
  return dx < far && dy < far && num_length(dx, dy) < far;
}

/* Its arm falls when it is pulled and creeps back as the water does. One that has been
 * broken only sparks for a while. */
static void sluice_think(struct Beast* b){
  int open = open_ticks[b->e & 1];
  int was = b->d;
  /* In the great hall a ledge is below it, and the water ends below that: whoever swims there with his head against the
   * ledge can pull it as well as somebody who stands on top. */
  int dy = wick.y - b->y - (LEVER_FOOT << 8);
  b->far = num_length(num_clamp(wick.x - b->x, -200000, 200000) >> 4, num_clamp(dy, -200000, 200000) >> 4) >> 4;
  b->d = lever_ready(b);
  if (b->d) thing_glint(b->x, b->y - (LEVER_LAMP << 8), b->thing);
  if (b->d && !was && b->age > 60) sound_play(SFX_BELL, 120, 330);
  if (b->state != LEVER_BROKEN) b->a = num_toward(b->a, open ? 256 : 0, open ? 26 : 5);
  else if (b->timer < 200 && b->timer % 7 == 0) spark_fire(SPARK_SPARK, b->x, b->y, 3, 600, 0, -200, HUE_COPPER);
}

/* A bar with a dark rim, so that it can be told from any wall, on top of what has been drawn so far. */
#define RIM 240
static void rimmed(int x0, int y0, int x1, int y1, int r, int colour){
  skin_layer++;
  skin_limb(x0, y0, r + RIM, x1, y1, r + RIM, SKIN_GLOOM);
  skin_layer++;
  skin_limb(x0, y0, r, x1, y1, r, colour);
}

/* An arm with a knob in the slot of an iron plate, and a lamp above it that is green when it can be pulled. Of a broken one
 * there is a stump. */
static void sluice_draw(struct Beast* b){
  int ready = lever_ready(b);
  int angle = TURN * 5 / 8 + b->a * 7 / 4;
  int x = b->x;
  int y = b->y;
  int lamp = y - (LEVER_LAMP << 8);
  int ex = num_cos(angle);
  int ey = num_sin(angle);
  skin_open();
  rimmed(x, y - 700, x, y + 1500, 1000, SKIN_COAL);
  if (b->state == LEVER_BROKEN) rimmed(x, y, x + ex * 5 / 16, y + ey * 5 / 16, 400, SKIN_BRASS);
  else {
    rimmed(x, y, x + ex, y + ey, 400, SKIN_BRASS);
    rimmed(x + ex, y + ey, x + ex, y + ey, 760, SKIN_LEATHER);
    rimmed(x, lamp, x, lamp, 1000, SKIN_BRASS);
    skin_layer++;
    skin_ball(x, lamp, 760, ready ? SKIN_FIRE(HUE_COPPER, 6) : SKIN_FIRE(HUE_STRONTIUM, 2));
    fire_lamp(x, lamp, ready ? 22 : 9, ready ? HUE_COPPER : HUE_STRONTIUM, ready ? 1000 + (num_sin(b->age * 16) >> 4) : 260);
  }
  rimmed(x, y, x, y, 560, SKIN_IRON);
  skin_close(b->flash);
}

/* Is it a lever of that hall? */
static int is_lever(struct Beast* b, int which){
  return b->kind && b->kind->touches == sluice_touches && (b->e & 1) == which;
}

/* Small lamps lead from the middle of a hall along its wall to each lever: whoever fights somewhere in between sees from
 * them where one can be pulled now, for then light runs along them to it. */
#define ROW_LAMPS 7
#define ROW_STEP 32                  /* cells: the fourth hangs on a column */
#define ROW_LOW 32                   /* cells below the lever */
#define ROW_TICKS 6                  /* until the light is at the next one */
void sluice_rows(int which, int middle){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!is_lever(b, which)) continue;
    int y = b->y + (ROW_LOW << 8);
    for (int k = 0; k < ROW_LAMPS; k++){
      int x = b->x + (b->x < middle ? 1 : -1) * (ROW_LAMPS - k) * (ROW_STEP << 8);
      if (!game_near(x, y, 16)) continue;
      int behind = b->age / ROW_TICKS - k & 7;
      int bright = lever_ready(b) ? num_max(6 - behind * 2, 1) : 0;
      skin_open();
      rimmed(x, y, x, y, 620, SKIN_BRASS);
      skin_layer++;
      skin_ball(x, y, 440, bright ? SKIN_FIRE(HUE_COPPER, bright) : SKIN_GLOOM);
      skin_close(0);
      if (bright > 1) fire_lamp(x, y, 8, HUE_COPPER, bright * 110);
    }
  }
}

void sluice_break(int which, int how){
  struct Beast* one = last_pulled && is_lever(last_pulled, which) ? last_pulled : NULL;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!is_lever(b, which) || b->state == LEVER_BROKEN || (how == 1 && one && b != one)) continue;
    one = b;
    beast_go(b, LEVER_BROKEN);
    spark_fire(SPARK_SPARK, b->x, b->y, 40, 1500, 0, -300, HUE_COPPER);
    sound_play(SFX_CLANG, 256, 120);
  }
}

/* ---- */

void cistern_devices_tick(void){
  nova_bursts = saved.form == FORM_NOVA && play.form_cool == NOVA_COOL;
  for (int i = 0; i < 2; i++){
    if (open_ticks[i] && --open_ticks[i] == 0) shut_ticks[i] = LEVER_REST;
    else if (shut_ticks[i]) shut_ticks[i]--;
  }
}

void cistern_devices_rest(void){
  sung = 0;
  for (int i = 0; i < 2; i++){
    open_ticks[i] = 0;
    shut_ticks[i] = 0;
  }
}

/* A creature that keeps still and cannot be hurt. */
static struct Kind* device_kind(char* name, void (*think)(struct Beast* b), void (*draw)(struct Beast* b), int (*struck)(struct Beast* b, int points, int hue, int x, int y)){
  struct Kind* k = beast_kind(name, 99, 2700, 0, think, draw);
  k->flags = KIND_CALM | KIND_HIDDEN;
  k->struck = struck;
  k->embers = 0;
  k->motes = 0;
  return k;
}

void cistern_devices(void){
  struct Kind* k = device_kind("candle", candle_think, candle_draw, candle_struck);
  k->begin = candle_begin;
  k->touches = candle_touches;
  k->use = candle_use;
  k = device_kind("globe", globe_think, globe_draw, globe_struck);
  k->begin = candle_begin;
  k->use = globe_use;
  k = device_kind("valve", valve_think, valve_draw, not_struck);
  k->begin = valve_begin;
  k->use = valve_use;
  k = device_kind("wheel", wheel_think, wheel_draw, not_struck);
  k->begin = wheel_begin;
  k->use = wheel_use;
  k = device_kind("sluice", sluice_think, sluice_draw, sluice_struck);
  k->use = sluice_use;
  k->touches = sluice_touches;
}
