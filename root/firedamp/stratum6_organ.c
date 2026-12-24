/* The organ of the Salt Cathedral, and the echo when it goes its own way, which it
 * is led on from here: it leaves Wick at the second lamp and goes ahead of him, plays
 * the organ but for the last note, which is his, until the glass in the floor breaks,
 * and is to be met again below, blue; stratum6.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "land.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "sound.h"
#include "thing.h"
#include "draught.h"
#include "deep.h"
#include "stratum6.h"

#define RIDE 1100                    /* a chest above the ground it runs on, 1/256 cells */

/* What the echo is led through just now: nothing, its farewell, the duet at the organ, or one of the meetings with the blue
 * one below; and the step of that, see there. */
#define LEAD_NONE 0
#define LEAD_FAREWELL 1
#define LEAD_ORGAN 2
#define LEAD_BLUE 3
static int lead;
static int step;

/* ---- Pedals and pipes ---- */

#define PEDALS 10
#define PEDAL_WIDE 16                /* cells */
#define PEDAL_HIGH 6
#define PEDAL_DEEP 3                 /* cells of the floor that count as one if fire hits them */
#define BEAT 22                      /* angle of a tick: how fast that beats which wants to be played */
/* A pedal, and the pipe that belongs to it. */
struct Pedal {
  int under;                         /* somebody stands on it */
  int glow;                          /* 0..256 */
  int loud;                          /* struck, not only walked over: light stands above its pipe */
};
static struct Pedal pedals[PEDALS];
static int organ;                    /* its number among the map's things, or -1; done: the floor is open */
static int organ_x;                  /* cells: the middle of the pedals */
static int organ_y;                  /* and the floor they lie in */
static int psalm_id;                 /* the signal for whoever plays the psalm */
static int trodden[2];               /* where Wick and the echo are: pedal + 1, or 0 */
static int came_on;                  /* the pedal that Wick has come on in this tick, by a leap or on foot: its number + 1, or 0 */
static int heard;                    /* so many notes of the psalm have been struck in a row by Wick */
static int wrong;                    /* ticks for which the sheet shudders, because the last one was none of them */
static int chord_time;               /* ticks left of the light after the last note */

/* The mouths of ten of the painted pipes, from the middle of the floor. */
static int pipe_x[PEDALS] = {-107, -83, -59, -35, -14, 14, 35, 59, 83, 107};
static int pipe_y[PEDALS] = {-163, -131, -131, -163, -192, -192, -163, -131, -131, -163};

/* What is written on the sheet above the keys; pedals of the same hue are the same note. */
#define PSALM 6
static char psalm[PSALM] = {0, 6, 1, 5, 9, 2};

/* From the lowest hue to the highest, and three of them again an octave up: the hue of a pedal, and its note. */
static int pedal_hue(int i){ return foes_rainbow(i % 7); }
static int pedal_note(int i){ return i < 7 ? foes_note(pedal_hue(i)) / 2 : foes_note(pedal_hue(i)); }

int organ_psalm(int i){ return i < PSALM ? pedal_hue(psalm[i]) : -1; }

/* The middle of a pedal, cells. */
static int pedal_x(int i){ return organ_x + (i * 2 + 1 - PEDALS) * PEDAL_WIDE / 2; }

/* A pedal sounds: loudly when it is struck, with light above its pipe, and softly when
 * somebody only walks over it. */
static void strike(int i, int loud){
  struct Pedal* p = &pedals[i];
  int hue = pedal_hue(i);
  p->glow = loud ? 256 : num_max(p->glow, 110);
  if (loud) p->loud = 1;
  sound_play(SFX_CHOIR, loud ? 230 : 60, pedal_note(i));
  if (!loud) return;
  sound_play(SFX_CHOIR, 110, pedal_note(i) * 2);
  spark_fire(SPARK_GLINT, (organ_x + pipe_x[i]) << 8, (organ_y + pipe_y[i]) << 8, 16, 420, 0, -500, hue);
  spark_fire(SPARK_GLINT, pedal_x(i) << 8, organ_y << 8, 8, 300, 0, -300, hue);
}

/* All that it has, at once. */
static void play_all(void){
  for (int i = 0; i < PEDALS; i++){
    pedals[i].glow = 256;
    pedals[i].loud = 1;
  }
  for (int i = 0; i < 7; i += 2) sound_play(SFX_CHOIR, 240, foes_note(foes_rainbow(i)) / 2);
  sound_play(SFX_CHOIR, 200, foes_note(foes_rainbow(0)) / 4);
  chord_time = 150;
}

static void answer(int i);

/* Wick has struck a pedal. A wrong one may be the first note of another try. */
static void listen(int i){
  if (i % 7 == psalm[heard] % 7){
    heard++;
    answer(i);
  } else {
    if (heard > 1){
      wrong = 40;
      sound_play(SFX_NO, 150, 200);
    }
    heard = i % 7 == psalm[0];
  }
  if (heard < PSALM) return;
  heard = 0;
  play_all();
  game_flash(60);
  thing_send(psalm_id, 1);
}

/* Is somebody on the pedals, and has he come down on them just now? Only that makes
 * them speak up. */
static void tread(int who, struct Hero* h, int down){
  int x = (h->x >> 8) - organ_x + PEDALS * PEDAL_WIDE / 2;
  int y = organ_y - (h->y >> 8);
  int on = x >= 0 && x < PEDALS * PEDAL_WIDE && y >= 0 && y < PEDAL_HIGH + 9 ? x / PEDAL_WIDE + 1 : 0;
  if (on){
    pedals[on - 1].under = 1;
    if (down || on != trodden[who]) strike(on - 1, down);
    if (down && who == 0 && lead != LEAD_ORGAN) listen(on - 1);
  }
  if (who == 0) came_on = down || on != trodden[0] ? on : 0;
  trodden[who] = on;
}

/* The light on them fades, and Wick treads on them. The echo does so in play_organ. */
static void tick_pedals(void){
  for (int i = 0; i < PEDALS; i++){
    struct Pedal* p = &pedals[i];
    p->under = 0;
    p->glow = num_toward(p->glow, 0, chord_time ? 1 : p->loud ? 5 : 9);
    if (p->glow < 20) p->loud = 0;
  }
  tread(0, &wick, wick.did & DID_LAND);
  if (chord_time) chord_time--;
  if (wrong) wrong--;
}

/* ---- What it holds: a ball of crystal, and discs of glass in the floor ---- */

#define BUBBLE 17                    /* its radius: Wick cannot reach what is inside, */
#define HOLLOW 10                    /* in a room of this radius */
static int bubble;                   /* number of the thing, or -1 */
static int bubble_x;                 /* cells */
static int bubble_y;
static int bubble_id;                /* the signal that bursts it */
static int stone;                    /* number of the warm stone that is in it, or -1 */
static int falls;                    /* ticks since the ball has burst: the stone comes down to him; 0 as long as it is whole */
#define STONE_HANGS 30               /* ticks for which it stays where it was, and he sees what has burst, */
#define STONE_HEAVY 12               /* and then it falls a 12th of a cell times the square of the ticks */
#define STONE_LANDS 15               /* cells above the pedals: there it stays until he takes it */
#define STONE_BOUNCES 24             /* ticks */
#define LONG_DOWN -1                 /* it fell when he was here before */

#define DISCS 2
#define DISC_THICK 7
/* A pane in the floor that breaks when the echo has played. */
struct Disc {
  int x;                             /* cells: its upper left corner */
  int y;
  int w;
  int thing;                         /* its number on the map */
};
static struct Disc discs[DISCS];
static int disc_count;
static int cracked;                  /* they have cracks since Wick has played the psalm */

/* The part of the ball that is to be seen i and j cells from its middle. It is lit from the left above, and so its hollow is
 * from the right below; before a window of many colours only that tells it from the panes. */
static int bubble_part(int i, int j){
  int far = i * i + j * j;
  int slant = i + j;
  if (far <= (HOLLOW + 1) * (HOLLOW + 1)) return slant > 0 ? SALT_EDGE : SALT_DARK;
  if (far > (BUBBLE - 1) * (BUBBLE - 1)) return slant > 4 ? SALT_DARK : SALT_MAIN;
  if (far > (BUBBLE - 4) * (BUBBLE - 4) && slant < -15) return SALT_EDGE;
  return slant < -4 ? SALT_LIGHT : slant < 12 ? SALT_MAIN : SALT_DARK;
}

/* Build the ball of crystal, if it has not burst yet. */
static void build_bubble(struct Thing* t, int number){
  bubble = number;
  bubble_x = t->x;
  bubble_y = t->y;
  bubble_id = t->value;
  stone = -1;
  for (int i = 0; i < land->things; i++){
    struct Thing* o = &land->thing[i];
    if (thing_same(o->kind, "heart") && num_abs(o->x - t->x) < BUBBLE && num_abs(o->y - t->y) < BUBBLE) stone = i;
  }
  nave_shrugs(number, bubble_x - BUBBLE, bubble_y - BUBBLE, BUBBLE * 2 + 1, BUBBLE * 2 + 1);
  falls = game_done(number) ? LONG_DOWN : 0;
  if (falls) return;
  for (int j = -BUBBLE; j <= BUBBLE; j++)
    for (int i = -BUBBLE; i <= BUBBLE; i++){
      int far = i * i + j * j;
      if (far <= BUBBLE * BUBBLE && far > HOLLOW * HOLLOW) salt_put(bubble_x + i, bubble_y + j, salt_cell(SALT_WHITE, bubble_part(i, j)));
    }
}

#define CRACKS 5                     /* in each of them */
/* One voice is not enough for the glass in the floor, but it leaves cracks that go right through, and stay. */
static void crack_discs(void){
  static int way[7] = {0, 1, 1, 2, 1, 2, 3};
  cracked = 1;
  for (int i = 0; i < disc_count; i++){
    struct Disc* d = &discs[i];
    for (int k = 0; k < CRACKS; k++){
      int at = d->x + (k * 2 + 1) * d->w / (CRACKS * 2);
      for (int j = 0; j < DISC_THICK; j++){
        scene_edit(EDIT_BOX, at + (k & 1 ? way[j] : -way[j]), d->y + j, 1, 1, 0);
        scene_edit(EDIT_BOX, at + (k & 1 ? way[j] : -way[j]) + 1, d->y + j, 1, 1, CELL(CRYSTAL, CELL_COL(salt_cell(SALT_WHITE, SALT_EDGE))));
      }
    }
  }
}

#define CRUMBS 70                    /* ticks from one that falls out of them to the next */
/* They crumble, so that one sees them from afar. */
static void tick_cracks(void){
  if (!disc_count || play.time % CRUMBS) return;
  struct Disc* d = &discs[num_random(disc_count)];
  int x = (d->x + (num_random(CRACKS) * 2 + 1) * d->w / (CRACKS * 2)) << 8;
  int y = (d->y + DISC_THICK) << 8;
  if (!game_near(x, y, 0)) return;
  spark_burst(SPARK_FLAKE, x, y, 4, 120, 0, 40, 60, skin_tone[SKIN_SALT], 1);
  sound_play(SFX_GLASS, 40, 420 + num_random(120));
}

/* A pane rings before the organ has played, but it takes more than fire to break it. */
int organ_knock(int x, int y){
  for (int i = 0; i < disc_count && !game_done(organ); i++){
    struct Disc* d = &discs[i];
    if (x < d->x || y < d->y || x >= d->x + d->w || y >= d->y + DISC_THICK) continue;
    sound_play(SFX_BELL, 200, 200);
    return 1;
  }
  return 0;
}

/* One more note of the psalm was the right one: light flies from its pipe to the ball, which rings along. So one hears and
 * sees what is being played at. */
static void answer(int i){
  if (bubble < 0 || game_done(bubble)) return;
  int from_x = (organ_x + pipe_x[i]) << 8;
  int from_y = (organ_y + pipe_y[i]) << 8;
  for (int k = 0; k < 6 + heard * 2; k++){
    int time = 24 + num_random(14);
    spark_add(SPARK_GLINT, from_x + num_spread(900), from_y + num_spread(900), ((bubble_x << 8) - from_x) / time, ((bubble_y << 8) - from_y) / time, time, fire_tone(pedal_hue(i), 5 + num_random(3)), 1 + (k & 1) + SPARK_ADD);
  }
  sound_play(SFX_GLASS, 40 + heard * 20, 300 + heard * 40);
}

/* It bursts for good, and its splinters rain on the pedals. */
static void burst_bubble(void){
  game_do(bubble);
  falls = 1;
  scene_edit(EDIT_BOX, bubble_x - BUBBLE, bubble_y - BUBBLE, BUBBLE * 2 + 1, BUBBLE * 2 + 1, 0);
  foes_shatter(bubble_x << 8, bubble_y << 8, 70, 900, 0);
  foes_shatter(bubble_x << 8, bubble_y << 8, 40, 500, 1);
  spark_fire(SPARK_GLINT, bubble_x << 8, bubble_y << 8, 60, 1300, 0, 0, HUE_MAGNESIUM);
  sound_play(SFX_GLASS, 256, 160);
  game_shake(900);
}

/* What was in the ball falls out of the rose, bounces on the pedals and waits for him there. */
static void tick_stone(void){
  int down = organ_y - STONE_LANDS;
  if (stone < 0 || !falls || game_done(stone)) return;
  if (falls == LONG_DOWN){
    thing_moves(stone, bubble_x, down);
    return;
  }
  int t = ++falls - STONE_HANGS;
  if (t < 0){
    if (falls % 4 == 0) spark_add(SPARK_GLINT, (bubble_x << 8) + num_spread(1500), (bubble_y << 8) + num_spread(1500), num_spread(200), num_spread(200), 20, fire_tone(HUE_CARBON, 6), 1 + SPARK_ADD);
    return;
  }
  int lands = num_root((down - bubble_y) * STONE_HEAVY);   /* ticks that its fall takes */
  if (t > lands + STONE_BOUNCES) return;
  if (t < lands) thing_moves(stone, bubble_x, bubble_y + t * t / STONE_HEAVY);
  else thing_moves(stone, bubble_x, down - (num_sin((t - lands) * (TURN / 2) / STONE_BOUNCES) * 7 >> 12));
  spark_add(SPARK_GLINT, (bubble_x << 8) + num_spread(900), (num_min(bubble_y + t * t / STONE_HEAVY, down) << 8) + num_spread(900), num_spread(60), -80, 34, fire_tone(HUE_CARBON, 4 + num_random(4)), 1 + num_random(2) + SPARK_ADD);
  if (t != lands) return;
  sound_play(SFX_BELL, 220, 300);
  sound_play(SFX_SOCKET, 220, 200);
  spark_fire(SPARK_GLINT, bubble_x << 8, down << 8, 40, 900, 0, -300, HUE_CARBON);
  game_shake(500);
}

/* ---- How the echo moves when nobody has done it before ---- */

static int gone;                     /* ticks of the present step */
static int from_x;                   /* where a leap began, 1/256 cells */
static int from_y;

/* The place of a chest on the ground below (x, y), 1/256 cells; as it is if there
 * is no ground close by. */
static int ground(int x, int y){
  int c = x >> 8;
  int r = (y >> 8) - 8;
  for (int i = 0; i < 40; i++) if (IS_FIRM(CELL_MAT(world_at(c, r + i)))) return i ? ((r + i) << 8) - RIDE : y;
  return y;
}

/* The echo turns its head to a place. */
static void look_at(int x, int y){
  echo.look = num_angle(num_clamp(x - echo.x, -20000, 20000), num_clamp(y - echo.y, -20000, 20000));
}

/* It stands and looks at Wick. */
static void stand(void){
  echo.run = 0;
  echo.vx = 0;
  echo.vy = 0;
  echo.mode = HERO_HOLDS;
  echo.facing = wick.x < echo.x ? -1 : 1;
  look_at(wick.x, wick.y);
  hero_follow(&echo, echo.x, ground(echo.x, echo.y), 0, -256);
}

/* A tick of running to a place on the ground (1/256 cells). Returns 1 there. Walls
 * and doors are no obstacle to it. */
static int run_to(int x, int speed){
  int way = x < echo.x ? -1 : 1;
  int next = num_toward(echo.x, x, speed);
  int floor = ground(next, echo.y);
  /* Over a gap it flies straight on: wherever it runs the ground behind one is as high as before. */
  int holds = num_abs(floor - echo.y) < 1400 && floor != echo.y || IS_FIRM(CELL_MAT(world_at(next >> 8, (echo.y + RIDE + 300) >> 8)));
  echo.facing = way;
  echo.run = way * speed;
  echo.look = way > 0 ? 0 : TURN / 2;
  echo.vx = way * speed;
  echo.vy = 0;
  echo.mode = holds ? HERO_HOLDS : HERO_FLIES;
  hero_follow(&echo, next, holds ? num_toward(echo.y, floor, 700) : echo.y, 0, -256);
  return next == x;
}

/* A tick of going straight down through what is loose, as Wick does when he dashes. */
static void dive(void){
  echo.mode = HERO_FLIES;
  echo.vx = 0;
  echo.vy = 1300;
  echo.look = TURN / 4;
  scene_edit(EDIT_DIG, echo.x >> 8, (echo.y >> 8) + 7, 13, 0, 0);
  if (gone % 3 == 0) sound_play(SFX_BURROW, 170, 300);
  spark_burst(SPARK_DUST, echo.x, echo.y + 800, 5, 500, 0, -400, 30, skin_mix(226, 214, 240, 0), 2);
  hero_follow(&echo, echo.x, echo.y + echo.vy, 0, -256);
}

/* A leap to a place in so many ticks, `high` cells above the straight line. Returns
 * 1 in the tick in which it lands. */
static int leap_to(int x, int y, int ticks, int high){
  if (gone == 1){
    from_x = echo.x;
    from_y = echo.y;
    sound_play(SFX_LEAP, 60, 200);
  }
  int t = num_min(gone, ticks);
  int up = 4 * high * t * (ticks - t) / ticks;                /* in cells x ticks */
  int nx = from_x + (x - from_x) / ticks * t;
  int ny = from_y + (y - from_y) / ticks * t - (up << 8) / ticks;
  echo.vx = nx - echo.x;
  echo.vy = ny - echo.y;
  echo.run = 0;
  echo.mode = t < ticks ? HERO_FLIES : HERO_HOLDS;
  if (num_abs(echo.vx) > 60) echo.facing = echo.vx < 0 ? -1 : 1;
  echo.look = num_angle(echo.facing * 256, num_clamp(echo.vy / 6, -200, 200));
  hero_follow(&echo, nx, ny, 0, -256);
  return t == ticks;
}

/* ---- Where it goes: farewell, the organ, and the blue one below ---- */

static int farewell_x0;              /* cells: it is said between here */
static int farewell_x1;              /* and here, where a door of crystal is */
static int farewell_y;               /* on this floor */
static int farewell_sill;            /* the floor before that door, which may lie lower: the echo stands on it */
static int farewell_id;              /* the signal of the door there */
static int farewell;                 /* number of the thing, or -1 */

#define MEETINGS 8
#define BLUE_RUNS 0
#define BLUE_DIVES 1                 /* runs, and goes down through what is loose there */
#define BLUE_STAYS 2                 /* until the hearth burns */
/* Where the blue one can be met. */
struct Meeting {
  int x;                             /* cells */
  int y;
  int to;                            /* where it runs, cells */
  int how;
  int late;                          /* only once Wick has the salt that it burns; else only before that */
  int thing;
};
static struct Meeting meetings[MEETINGS];
static int meeting_count;
static int met;                      /* the one that is going on */
static int blue_seen;                /* it has noticed that Wick sees it, once at least */
static int blue_rests;               /* ticks until it can be met again */
#define SHY 92                       /* cells: closer than that nobody may come */
#define BLUE_RESTS 150               /* ticks after which it can be somewhere else at the earliest, */
#define BLUE_UNSEEN 20               /* and that so many cells outside the picture: he has just seen it go */

/* On to the next step of what is being led. */
static void next(void){
  step++;
  gone = 0;
}

/* From now on the echo is led through one of its scenes. */
static void begin(int what){
  lead = what;
  step = 0;
  gone = 0;
}

#define DOORWAY 24                   /* cells: the door lies so deep in the wall, and he may be standing right before it */
/* Is Wick where the echo could say farewell to him now? */
static int is_time_to_go(void){
  int x = wick.x >> 8;
  return farewell >= 0 && saved.lamps[play.stratum] & 2 && !game_done(farewell) && x > farewell_x0 && x < farewell_x1 + DOORWAY && num_abs(farewell_y - (wick.y >> 8)) < 90;
}

#define COMES 40                     /* ticks from the second lamp until it is there, */
#define PARTS 34                     /* for which the two of them look at each other, */
#define LOOKS_BACK 50                /* and for which it stands before the door and looks back */
#define OPENS 26                     /* ticks in which that door gives way */
#define BEFORE_DOOR 20               /* cells */
#define STROLLS 330                  /* how fast it goes to the door, 1/256 cells in a tick: he shall see it go */
#define CALLS 80                     /* ticks from one of its calls to the next */
#define LEFT_ALONE 420               /* cells: whoever is as far away as that has gone another way */
/* A few lights fly from its mouth towards a place (1/256 cells), and do not quite get there. */
static void beckon(int to_x, int to_y, int note){
  sound_play(SFX_CHOIR, 120, note);
  for (int i = 0; i < 10; i++){
    int time = 40 + num_random(20);
    int x = echo.x + echo.facing * 2200 + num_spread(400);
    int y = echo.y - 1400 + num_spread(400);
    spark_add(SPARK_GLINT, x, y, num_clamp(to_x - x, -30000, 30000) / 70 + num_spread(40), num_clamp(to_y - y, -9000, 9000) / 70 + num_spread(90) - 60, time, fire_tone(num_random(3) ? HUE_SULPHUR : HUE_MAGNESIUM, 4 + num_random(3)), 1 + (i & 1) + SPARK_ADD);
  }
}

/* It stands, and now and then it calls Wick. */
static void wait_for_him(void){
  stand();
  echo.mouth = gone % CALLS < 24 ? 180 : 0;
  if (gone % CALLS == 4) beckon(wick.x, wick.y - 1200, pedal_note(gone / CALLS % 2 * 2));
}

/* The distance between the two of them, cells. */
static int apart(void){ return num_length(num_clamp(wick.x - echo.x >> 8, -4000, 4000), num_clamp(wick.y - echo.y >> 8, -4000, 4000)); }

/* The place at the left end of the pedals where it waits before it plays, 1/256 cells. */
static int before_pedals(void){ return (organ_x - PEDALS * PEDAL_WIDE / 2 - 14) << 8; }

/* The second lamp burns, and the echo steps out of Wick. For the first time it does something that he has not done: it goes
 * to the door, looks back at him, and goes through; the door is no obstacle to it, and stays open behind it. It waits for him
 * before the organ. He can do whatever he likes meanwhile, and the picture keeps both of them if he stays near. */
static void say_farewell(void){
  int door = (farewell_x1 + DOORWAY / 2) << 8;
  if (step && apart() > LEFT_ALONE){
    echo_vanish();
    lead = LEAD_NONE;
    return;
  }
  if (step && num_abs(wick.x - door) >> 8 < SCREEN_W / 2) game_watch(door, -1);
  if (step == 0){
    if (!is_time_to_go()) lead = LEAD_NONE;
    else if (gone > COMES){
      echo_go(ECHO_ACTS);
      echo_appear(wick.x, ground(wick.x, (farewell_sill - 12) << 8));
      sound_play(SFX_CHOIR, 170, 170);
      next();
    }
  } else if (step == 1){
    /* Side by side, or he would not see that there are two. */
    if (gone < PARTS / 2) run_to(echo.x + (echo.x < door ? 200 : -200), 200);
    else stand();
    if (gone > PARTS) next();
  } else if (step == 2){
    if (run_to(door - (BEFORE_DOOR << 8), STROLLS)) next();
  } else if (step == 3){
    stand();
    echo.mouth = gone < 34 ? 180 : 0;
    if (gone == 8) beckon(wick.x, wick.y - 1200, pedal_note(0));
    if (gone > LOOKS_BACK) next();
  } else if (step == 4){
    echo.facing = 1;
    echo.look = 0;
    hero_follow(&echo, echo.x, echo.y, 0, -256);
    if (gone == 1){
      game_do(farewell);
      spark_fire(SPARK_GLINT, door, echo.y - 4000, 40, 700, 200, -200, HUE_SULPHUR);
      sound_play(SFX_CHOIR, 220, pedal_note(5));
    }
    if (gone > OPENS) next();
  } else if (organ >= 0 && !game_done(organ)){
    if (!run_to(before_pedals(), 560)) return;
    begin(LEAD_ORGAN);
    step = 1;
  } else if (run_to((farewell_x1 + 80) << 8, 560)){
    echo_vanish();
    lead = LEAD_NONE;
  }
}

#define LEAP_TICKS 32                /* from pedal to pedal */
#define HOLD_TICKS 13                /* and for which it stays on each */
#define HEARS_X 150                  /* cells from the middle of the organ: it plays when he is as close as that */
#define HEARS_Y 110
#define PATIENT 660                  /* ticks after which it strikes the last note as well */
#define NOTICES 30                   /* and after which it sees that he stands on that pedal already */
#define SEES_HOLE 50                 /* and for which the picture stays with the hole after that */
/* The steps of the duet, after it has come (0) and has waited for him (1): */
#define PLAYS 2                      /* one for each note but the last, */
#define ITS_NOTES (PSALM - 1)
#define ASKS (PLAYS + ITS_NOTES)     /* then it sits beside the pedal of that one, and looks from him to it and back, */
#define HELPS (ASKS + 1)             /* or strikes that one too; */
#define RINGS (HELPS + 1)            /* and then all pipes sound, and the glass breaks: */
#define LEAPS (RINGS + 1)            /* it leaps into the hole, */
#define SINKS (LEAPS + 1)            /* and down */
#define IS_GONE (SINKS + 1)

/* The pane that is nearer to it. */
static struct Disc* nearest_disc(void){
  struct Disc* d = &discs[0];
  for (int i = 1; i < disc_count; i++) if (num_abs(discs[i].x - (echo.x >> 8)) < num_abs(d->x - (echo.x >> 8))) d = &discs[i];
  return d;
}

/* The glass in the floor cannot stand that. */
static void break_discs(void){
  play_all();
  game_flash(120);
  game_shake(1400);
  sound_play(SFX_BLAST, 170, 200);
  sound_play(SFX_GLASS, 256, 180);
  for (int i = 0; i < disc_count; i++){
    struct Disc* d = &discs[i];
    scene_edit(EDIT_BOX, d->x, d->y, d->w, DISC_THICK, 0);
    foes_shatter((d->x + d->w / 2) << 8, (d->y + 3) << 8, 34, 700, 1);
    foes_shatter((d->x + d->w / 2) << 8, (d->y + 3) << 8, 20, 400, 2);
    game_do(d->thing);
  }
  game_do(organ);
}

/* It runs back over the pedals, which sound softly one after the other, to the one beside that of the last note; sings that one
 * note, and looks from him to the pedal and back. When he comes on it all of the psalm has been played. If he does not, the echo
 * is patient, but not for ever. */
static void ask_for_note(void){
  int last = psalm[PSALM - 1];
  if (!run_to(pedal_x(last) + PEDAL_WIDE << 8, 700)){
    tread(1, &echo, 0);
    gone = 0;
    return;
  }
  stand();
  if (gone % CALLS < 34) look_at(pedal_x(last) << 8, organ_y << 8);
  hero_follow(&echo, echo.x, echo.y, 0, -256);
  echo.mouth = gone % CALLS < 24 ? 180 : 0;
  if (gone % CALLS == 6) beckon(pedal_x(last) << 8, organ_y << 8, pedal_note(last));
  if (came_on == last + 1 || (trodden[0] == last + 1 && gone > NOTICES)){
    strike(last, 1);
    step = RINGS;
    gone = 0;
  } else if (gone > PATIENT) next();
}

/* It plays what it has learned, better than he could have done it, but for the last note; and shows the way down. */
static void play_organ(void){
  int here = num_abs((wick.x >> 8) - organ_x) < HEARS_X && num_abs((wick.y >> 8) - organ_y) < HEARS_Y;
  if (step && step < RINGS && apart() > LEFT_ALONE){
    echo_vanish();
    lead = LEAD_NONE;
    return;
  }
  if (step >= PLAYS && step < LEAPS) game_watch(organ_x << 8, (organ_y - 70) << 8);
  if (step >= PLAYS && step < LEAPS) sky_want(pedal_hue(psalm[num_min(step - PLAYS, PSALM - 1)]), 200, step < RINGS ? 16 : 0);
  if (step >= LEAPS) game_watch((nearest_disc()->x + nearest_disc()->w / 2) << 8, (organ_y + 40) << 8);
  if (step == 0){
    if (sound_voice()) gone = 0;
    if (gone < 30) return;
    echo_go(ECHO_ACTS);
    echo_appear(before_pedals(), (organ_y << 8) - RIDE);
    sound_play(SFX_CHOIR, 150, 170);
    next();
  } else if (step == 1){
    wait_for_him();
    if (here && gone > 40) next();
  } else if (step < ASKS){
    int i = psalm[step - PLAYS];
    if (gone <= LEAP_TICKS){
      if (leap_to(pedal_x(i) << 8, (organ_y << 8) - RIDE, LEAP_TICKS, 30)) tread(1, &echo, 1);
      return;
    }
    tread(1, &echo, 0);
    echo.look = i < 5 ? 640 + 64 : 896 - 64;
    hero_follow(&echo, echo.x, echo.y, 0, -256);
    if (gone > LEAP_TICKS + HOLD_TICKS) next();
  } else if (step == ASKS) ask_for_note();
  else if (step == HELPS){
    if (!leap_to(pedal_x(psalm[PSALM - 1]) << 8, (organ_y << 8) - RIDE, LEAP_TICKS, 30)) return;
    tread(1, &echo, 1);
    next();
  } else if (step == RINGS){
    stand();
    if (gone == 22) break_discs();
    if (gone > 62) next();
  } else if (step == LEAPS){
    struct Disc* d = nearest_disc();
    if (leap_to((d->x + d->w / 2) << 8, (organ_y + 4) << 8, 46, 40)) next();
  } else if (step == SINKS){
    if (leap_to(echo.x, (organ_y + 200) << 8, 60, 0) || gone > 40){
      echo_vanish();
      next();
    }
  } else if (gone > SEES_HOLE) lead = LEAD_NONE;
}

/* It is only looking for something. */
static void be_blue(void){
  struct Meeting* m = &meetings[met];
  echo_wear(HUE_SULPHUR);
  int far = num_length(num_clamp((wick.x >> 8) - m->x, -900, 900), num_clamp((wick.y >> 8) - m->y, -900, 900));
  if (step == 0){
    stand();
    if (far > 330){
      echo_go(ECHO_NONE);
      lead = LEAD_NONE;
      return;
    }
    if (gone % 90 == 0 && far < 200) sound_play(SFX_CHOIR, 50, foes_note(HUE_SULPHUR));
    if (m->how == BLUE_STAYS && saved.lamps[play.stratum] & LIT_HEARTH && gone > 1) next();
    else if (m->how != BLUE_STAYS && far < SHY){
      sound_play(SFX_CHOIR, 110, foes_note(HUE_SULPHUR) * 2);
      blue_seen = 1;
      next();
    }
    return;
  }
  if (m->how == BLUE_STAYS){
    /* The end of its looking. It rises, and comes apart into light. */
    echo.mode = HERO_FLIES;
    echo.look = 768;
    echo.vy = -100;
    hero_follow(&echo, echo.x + num_sin(gone * 9) / 40, echo.y - num_min(gone * 2, 150), 0, -256);
    int x;
    int y;
    int nx;
    int ny;
    hero_spine(&echo, num_random(30), &x, &y, &nx, &ny);
    spark_add(SPARK_GLINT, x, y, num_spread(60), -100 - num_random(200), 50 + num_random(50), fire_tone(num_random(4) ? HUE_SULPHUR : HUE_CARBON, 4 + num_random(3)), 1 + SPARK_ADD);
    if (gone % 40 == 1) sound_play(SFX_CHOIR, 150, foes_note(foes_rainbow(gone / 40 * 2)));
    if (gone < 160) return;
  } else if (step == 1){
    if (run_to(m->to << 8, 660) || gone > 400) next();
    return;
  } else if (m->how == BLUE_DIVES && gone < 13){
    dive();
    return;
  }
  spark_fire(SPARK_GLINT, echo.x, echo.y, 40, 700, 0, -200, HUE_SULPHUR);
  sound_play(SFX_CHOIR, 120, foes_note(HUE_SULPHUR));
  game_do(m->thing);
  echo_vanish();
  lead = LEAD_NONE;
  blue_rests = BLUE_RESTS;
}

/* Is it time for something? Not for somebody who has only come to fight the Choir once
 * more: what the echo had to do here is another story. */
static void look_for_lead(void){
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  int lit = saved.lamps[play.stratum];
  if (play.died || play.held || deep_boss || echo_state > ECHO_FOLLOWS) return;
  if (is_time_to_go()){
    begin(LEAD_FAREWELL);
    return;
  }
  if (organ >= 0 && (lit & 3) == 3 && !game_done(organ) && num_abs(x - organ_x) < 170 && y > organ_y - 180 && y < organ_y + 4){
    begin(LEAD_ORGAN);
    return;
  }
  for (int i = 0; i < meeting_count; i++){
    struct Meeting* m = &meetings[i];
    if (game_done(m->thing) || num_abs(m->x - x) > 260 || num_abs(m->y - y) > 170) continue;
    if (m->how != BLUE_STAYS && m->late != (saved.salts >> HUE_SULPHUR & 1)) continue;
    if (m->how != BLUE_STAYS && blue_seen && (blue_rests || game_near(m->x << 8, m->y << 8, BLUE_UNSEEN))) continue;
    met = i;
    begin(LEAD_BLUE);
    echo_go(ECHO_ACTS);
    echo_appear(m->x << 8, ground(m->x << 8, (m->y - 10) << 8));
    return;
  }
}

/* ---- Looks ---- */

#define CHORD 4                      /* pipes: from so many on each has only one lamp, and its pedal none; else they have three,
                                      * and a picture has room for LAMPS of them (light.h) */
#define GLOWS 20                     /* from here on a pedal's pipe is seen to sound */
static int chord;                    /* do so many sound in this picture? */

/* A plank of brass with a large stone of its hue at the end that looks at us. It goes
 * down under a foot. The first one of the psalm beats together with its note on the sheet, and so does the last one when the
 * echo leaves that to Wick. */
static void draw_pedal(int i){
  struct Pedal* p = &pedals[i];
  int x = pedal_x(i) << 8;
  int y = (organ_y - (p->under ? 2 : PEDAL_HIGH)) << 8;
  int hue = pedal_hue(i);
  int heat = p->glow > 30 ? 3 + (p->glow >> 7) + (p->glow >> 8) : -1;
  int wanted = lead == LEAD_ORGAN ? step == ASKS && i == psalm[PSALM - 1] : heard == 0 && i == psalm[0] && !game_done(bubble) && lead == LEAD_NONE;
  int beats = wanted ? num_sin(play.time * BEAT) + 4096 >> 11 : 0;
  skin_open();
  skin_limb(x - 1000, y + 500, 620, x - 1000, (organ_y << 8) + 100, 620, SKIN_LEATHER);
  skin_limb(x + 1000, y + 500, 620, x + 1000, (organ_y << 8) + 100, 620, SKIN_LEATHER);
  skin_layer = 2;
  skin_limb(x - 1420, y, 520, x + 1420, y, 520, heat < 0 ? SKIN_BRASS : SKIN_FIRE(hue, heat));
  skin_layer = 3;
  skin_ball(x, y + 500, 1240, SKIN_BRASS);
  skin_layer = 4;
  skin_ball(x, y + 500, 960 + beats * 90, SKIN_FIRE(hue, num_max(heat, 4 + (beats > 2))));
  skin_close(0);
  if (beats) fire_lamp(x, y, 13, hue, beats * 160);
  if (heat > 0 && !chord) fire_lamp(x, y, 20, hue, p->glow * 4);
}

#define PIPE_FOOT 60                 /* cells above the floor */
/* Light that climbs through a pipe, and stands above it if the pedal has been struck. */
static void draw_pipe(int i){
  struct Pedal* p = &pedals[i];
  int hue = pedal_hue(i);
  int x = organ_x + pipe_x[i];
  int top = organ_y + pipe_y[i];
  int away = (i * 2 + 1 - PEDALS) * 2;
  glass_ray(x, organ_y - PIPE_FOOT, x, top, hue, p->glow);
  if (chord) fire_lamp(x << 8, (top + (organ_y - PIPE_FOOT - top) * 2 / 5) << 8, 36, hue, p->glow * 6);
  else for (int k = 1; k < 4; k += 2) fire_lamp(x << 8, (top + (organ_y - PIPE_FOOT - top) * k / 5) << 8, 27, hue, p->glow * 5);
  if (!p->loud) return;
  if (p->glow > 90) glass_ray(x + 3, organ_y - PIPE_FOOT, x + 3, top, hue, p->glow / 2);
  glass_ray(x + 1, top, x + away, top - 50 - (p->glow >> 1), hue, p->glow);
}

#define SHEET_UP 58                  /* cells from the floor to the middle of the sheet, */
#define NOTE_STEP 17                 /* and from note to note */
/* The psalm on a strip of paper, each note in the hue of its pedal: those that have been struck shine, and the next
 * one beats. */
static void draw_sheet(void){
  int y = (organ_y - SHEET_UP) << 8;
  int x = (organ_x << 8) + (wrong ? num_spread(300) : 0);
  int lit = game_done(bubble) ? PSALM : heard;
  if (lead == LEAD_ORGAN) lit = step >= RINGS ? PSALM : num_clamp(step - PLAYS + (step < ASKS && gone > LEAP_TICKS), 0, PSALM - 1);
  skin_open();
  skin_limb(x - (PSALM * NOTE_STEP << 7), y, 2000, x + (PSALM * NOTE_STEP << 7), y, 2000, SKIN_BONE);
  for (int i = 0; i < PSALM; i++){
    int at = x + ((i * 2 + 1 - PSALM) * NOTE_STEP << 7);
    int up = y + 500 - psalm[i] % 7 * 180;
    int beats = i == lit ? num_sin(play.time * BEAT) + 4096 >> 11 : 0;
    int hue = pedal_hue(psalm[i]);
    skin_layer = 2;
    skin_limb(at + 800, up, 220, at + 800, up - 2100, 220, SKIN_COAL);
    skin_ball(at, up, 1080, SKIN_COAL);
    skin_layer = 3;
    skin_ball(at, up, 800 + beats * 90, SKIN_FIRE(hue, wrong ? 1 : i < lit ? 5 : 3 + (beats > 1) + (beats > 2)));
    /* Two of them share a lamp: there are not many in a picture, and the pipes want some as well. */
    if (i < lit && (i & 1 || i == lit - 1)) fire_lamp(at, up, 19, hue, 800);
  }
  skin_close(0);
}

/* What there is to play, all pedals, and light in the pipes of those that have been touched. The ball glows the more the more
 * of the psalm has been played, and strokes close on the pedal that the echo leaves to him. */
static void draw_pedals(void){
  int sound = 0;
  if (!game_near(organ_x << 8, organ_y << 8, 250)) return;
  for (int i = 0; i < PEDALS; i++) sound += pedals[i].glow > GLOWS;
  chord = sound >= CHORD;
  draw_sheet();
  for (int i = 0; i < PEDALS; i++){
    draw_pedal(i);
    if (pedals[i].glow > GLOWS) draw_pipe(i);
  }
  if (!game_done(bubble)) fire_lamp(bubble_x << 8, bubble_y << 8, 16 + heard * 2, HUE_CARBON, 700 + heard * 260 + (num_sin(play.time * BEAT) >> 4));
  if (lead == LEAD_ORGAN && step == ASKS && gone > 10) thing_mark(pedal_x(psalm[PSALM - 1]) << 8, (organ_y - 6) << 8, 12);
}

/* ---- For stratum6.c ---- */

/* No organ, no bubble, no farewell, and nobody to be met. */
void organ_clear(void){
  organ = -1;
  bubble = -1;
  farewell = -1;
  disc_count = 0;
  cracked = 0;
  blue_seen = 0;
  blue_rests = 0;
  meeting_count = 0;
  lead = LEAD_NONE;
}

/* The pedals, what the organ holds, and where the echo goes its own way. */
int organ_thing(struct Thing* t, int number){
  char* k = t->kind;
  if (thing_same(k, "pedals")){
    organ = number;
    organ_x = t->x;
    organ_y = land_floor(t->x, t->y - 16);
    psalm_id = t->value;
    nave_shrugs(-1, organ_x - PEDALS * PEDAL_WIDE / 2, organ_y, PEDALS * PEDAL_WIDE, PEDAL_DEEP);
  } else if (thing_same(k, "bubble")) build_bubble(t, number);
  else if (thing_same(k, "disc")){
    if (disc_count >= DISCS) return 1;
    struct Disc* d = &discs[disc_count++];
    d->x = t->x;
    d->y = t->y;
    d->w = t->value;
    d->thing = number;
    if (organ < 0 || !game_done(organ)) salt_window(d->x, d->y, d->w, DISC_THICK, CRYSTAL);
  } else if (thing_same(k, "farewell")){
    farewell = number;
    farewell_x0 = t->x;
    farewell_x1 = t->x + t->value * TILE;
    farewell_id = t->more;
    farewell_y = land_floor(t->x, t->y - 16);
    farewell_sill = land_floor(farewell_x1 - TILE / 2, farewell_y - TILE);
  } else if (thing_same(k, "blue")){
    if (meeting_count >= MEETINGS) return 1;
    struct Meeting* m = &meetings[meeting_count++];
    m->x = t->x;
    m->y = t->y;
    m->to = t->value * TILE;
    m->how = thing_same(t->word, "digs") ? BLUE_DIVES : thing_same(t->word, "stays") ? BLUE_STAYS : BLUE_RUNS;
    m->late = t->more;
    m->thing = number;
  } else return 0;
  return 1;
}

/* The organ is silent. A scene with the echo that was going on is broken off, and begins
 * again when Wick comes back. */
void organ_rest(void){
  if (lead) echo_go(ECHO_NONE);
  lead = LEAD_NONE;
  heard = 0;
  chord_time = 0;
  trodden[0] = 0;
  trodden[1] = 0;
  for (int i = 0; i < PEDALS; i++){
    pedals[i].glow = 0;
    pedals[i].loud = 0;
  }
}

int organ_farewell(void){ return lead == LEAD_FAREWELL && step > 0; }

/* It goes ahead of him or has done so: only a reflection is left of it. */
int organ_echo_free(void){ return farewell >= 0 && (game_done(farewell) || lead == LEAD_FAREWELL); }

/* Signals first; then the scene that is going on, or a look for one that could begin. */
void organ_tick(void){
  if (organ >= 0 && game_near(organ_x << 8, organ_y << 8, 300)) tick_pedals();
  if (bubble >= 0 && !game_done(bubble) && thing_signal(bubble_id)) burst_bubble();
  if (bubble >= 0) tick_stone();
  if (!cracked && disc_count && game_done(bubble) && !game_done(organ)) crack_discs();
  if (cracked && !game_done(organ)) tick_cracks();
  if (farewell >= 0){
    if (game_done(farewell)) thing_send(farewell_id, 1);
    /* Before that nobody gets in by its door, however short the way there is. */
    else draught_bar(farewell_x1 - TILE, farewell_sill - 4 * TILE, 3 * TILE, 4 * TILE);
  }
  if (blue_rests) blue_rests--;
  if (lead == LEAD_NONE) look_for_lead();
  if (lead == LEAD_NONE) return;
  gone++;
  if (lead == LEAD_FAREWELL) say_farewell();
  else if (lead == LEAD_ORGAN) play_organ();
  else be_blue();
}

/* The pedals only: the organ itself is a picture on the wall. */
void organ_draw(void){
  if (organ >= 0) draw_pedals();
}
