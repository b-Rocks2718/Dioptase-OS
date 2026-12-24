/* Tam, who sat down: the carter who froze beside the hearth of the Rime Vaults.
 * Wick does not fight him but the ice that has grown on him, three slabs on his
 * shoulders and his chest, each of several pieces. A spit melts a little of a
 * piece, and that grows back while a brazier of his hall is dark; a lance breaks
 * a whole piece off, and that is gone for good. The two braziers feed Wick's
 * flame, which every lance is paid with; his breath goes for the one that Wick
 * rests at, and a hard blow while he draws it makes him choke on it. He strikes
 * out without knowing what he does. When the last slab has burst he kneels and
 * holds out his hands, and a warm fire that stays between them long enough lets
 * him sit down again and sleep. He is painted (data/4.fig) and moves by the moves
 * of tools/parts/poses4.py. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
#include "skin.h"
#include "act.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "beast.h"
#include "flame.h"
#include "thing.h"
#include "deep.h"
#include "rival.h"
#include "land.h"
#include "draught.h"
#include "sound.h"
#include "words.h"
#include "stratum4.h"

static int part_body;
static int part_head;
static int part_blink;
static int part_hand;
static int part_fist;
static int part_slab_a;
static int part_slab_b;
static int part_crown;
static int part_spike;
static int tam_sits;
static int tam_wakes;
static int tam_stands;
static int tam_slams;
static int tam_sweeps;
static int tam_throws;
static int tam_hurt;
static int tam_kneels;
static int tam_warms;
static int tam_sleeps;

static char* name_tam = "tam";
static struct Kind* kind_tam;

#define TAM_SIZE 218                 /* 256 as painted: a little smaller, so that the hall and all of him fit the picture */
#define TAM_FOOT 75                  /* painted pixels from his place down to the floor */
#define TAM_LIFE 1800                /* of all his ice together */
#define TAM_ENDS 5000                /* points no blow of the game has: a test script ends the fight with them */

#define TAM_FROZEN 0                 /* sits under his ice, as he has for years */
#define TAM_WAKES 1
#define TAM_STANDS 2                 /* between two things he does */
#define TAM_TURNS 3                  /* round to the side Wick is on */
#define TAM_SLAMS 4
#define TAM_THROWS 5
#define TAM_SWEEPS 6
#define TAM_BREATHES 7
#define TAM_HURT 8                   /* a slab has burst */
#define TAM_LOOKS 9                  /* at his hands */
#define TAM_KNEELS 10                /* the ice is gone */
#define TAM_HOLDS 11                 /* out his hands, to whatever is warm */
#define TAM_SLEEPS 12
#define TAM_LOWERS 13                /* his fists again, without having struck */
#define TAM_RAISES 14                /* them once more, to strike a second time */

/* The map's signal that is on from the moment his last ice has burst, and off
 * again when he sits in his ice for another fight: whatever in the map waits
 * for the end of the fighting, a door or a test walk, asks for it. */
#define BARE_SIGNAL 61

/* Ticks of his moves at which things happen, as they were painted. */
#define WAKE_PUSHES 58               /* tam-wakes: he pushes himself up */
#define SLAM_LANDS 40                /* tam-slams: both fists are on the floor */
#define SLAM_REACH 98                /* painted pixels from his middle to where a fist lands */
#define SWEEP_FROM 37                /* tam-sweeps: between these his hand is on the floor */
#define SWEEP_TO 46
#define THROW_FORMS 12               /* tam-throws: ice begins to grow in his fist, */
#define THROW_DRAWN 16               /* his arms are drawn back as far as they go, */
#define THROW_LEAVES 43              /* and the block leaves his hand */
#define THROW_LEADS 14               /* ticks that it is aimed ahead of Wick, */
#define THROW_FAR 190                /* and cells from his middle beyond which it is aimed at nothing */
#define KNEEL_LEANS 19               /* tam-kneels: he leans forward on his knees, */
#define WAKE_LEANS 58                /* and tam-wakes shows the same on his way up */
#define WARM_NEAR 45                 /* tam-warms: his hands are closest to the fire, as tam-sleeps begins */

#define FROZEN_MOST 420              /* ticks he sits if nothing wakes him */
#define STIR_TICKS 44                /* the ice on his head trembles so long before it bursts */
/* His cry, the fourth of the bosses': ice creaks as it is pushed, then a tired
 * groan under which it gives way. It begins when the ice on his head begins to
 * tremble: so the groan comes as that bursts, and is at its fullest when he
 * pushes himself up. And again whenever a slab has burst. */
#define TAM_CRY (SFX_CRY + 3)
#define CRY_SINKS 12                 /* of 256: his voice is so much lower for every slab that is gone */
#define CRY_LASTS 280                /* ticks until it is over, at its lowest: he does not begin again before */
#define TURN_TICKS 16
#define LOOK_TICKS 120
#define FIST_HARM 42
#define FIST_ROUND 28                /* cells around where a fist lands: from the cold beside his boots outwards */
#define RIDGE_HARM 24
#define LUMP_HARM 38
#define SWEEP_HARM 38
#define MILD_HARM 2                  /* where the great ones do not fight with all they have, a so manieth part of all these */
#define SWEEP_ROUND 21               /* cells around the middle of his hand */

/* ---- His ice ---- */

#define SLABS 3
#define SLAB_LEFT 0                  /* on the shoulder that is on the left of the picture, whichever way he faces */
#define SLAB_RIGHT 1
#define SLAB_CHEST 2
/* One of the three slabs of ice on him, made of pieces of one size. */
struct Slab {
  int left;                          /* pieces that are still there; 0: it has burst */
  int melted;                        /* points that have gone from the outermost of them, and that can grow back */
  int heat;                          /* points that fire has put into it and that it has not given way to yet */
  int x;                             /* its middle now, 1/256 cells */
  int y;
  int flash;                         /* 0..15 after a blow */
};
/* Where each is on his trunk as he was painted, in pixels from his hip: its
 * joint, how far above that its middle is, its radius for what strikes it, and
 * its pieces. */
static short slab_x[SLABS] = {-43, 47, 3};
static short slab_y[SLABS] = {-65, -63, -43};
static short slab_up[SLABS] = {14, 14, 0};
static short slab_round[SLABS] = {27, 27, 37};
static short slab_pieces[SLABS] = {5, 5, 6};
#define PIECES 16                    /* of all of them */

#define CROWN_X 0                    /* the ice on his head while he sits frozen, painted pixels from his place */
#define CROWN_Y -68
#define MEND_NEAR 12                 /* cells beyond a slab's rim in which a blow still counts for it */
#define REGROW_EVERY 12              /* ticks for a point of what has melted to grow back, for each brazier that is dark, */
#define REGROW_MILD 24               /* and where the great ones do not fight with all they have */
#define ICE_TAKES 48                 /* of 256: how much of a blow of fire gets into the ice, where a lance breaks off a piece; */
#define ICE_TAKES_HEAVY 96           /* of a heavy one, */
#define ICE_TAKES_MOST 160           /* and of any in the shaft, where not every run has a lance, or the flame for many, and on the gentle level */
#define HEAVY 40                     /* points of a blow that makes him choke while he draws breath: a bomb's, a lance's */
#define SLAB_LEAST 112               /* of 256: how large a slab still is when nearly nothing is left of it */

/* What he does, in the order in which he does it, for 0, 1 and 2 slabs gone. */
static signed char plan[12] = {
  TAM_SLAMS, TAM_THROWS, TAM_SLAMS, TAM_BREATHES,
  TAM_SWEEPS, TAM_THROWS, TAM_SLAMS, TAM_BREATHES,
  TAM_SLAMS, TAM_BREATHES, TAM_THROWS, TAM_BREATHES
};
#define PLAN_LONG 4
/* And how long he takes over it, 256 as his moves were painted: free of one slab
 * he is quicker, and with the last one he has hardly the heart for it. */
static short paces[SLABS] = {256, 216, 300};
#define SWEEP_FAR 150                /* cells from his middle beyond which his hand reaches nobody, */
#define SWEEP_OVER 30                /* and above the floor from which Wick has leapt over it, however it swings up at its end */
#define HANGS_HIGH 44                /* cells above the floor from which Wick counts as hanging somewhere */

/* All that is known of him during a fight; cleared when one begins. */
struct Tam {
  int x;                             /* his place, from which his moves are drawn, 1/256 cells */
  int y;
  int floor;                         /* the floor under him, 1/256 cells */
  int hip_x;                         /* where his trunk begins just now, and how it leans */
  int hip_y;
  int lean;
  int side;                          /* 1: as painted, his working arm on the right; -1: mirrored */
  int phase;                         /* slabs that are gone */
  int pace;                          /* 256: his moves at their own speed; more is slower */
  int idle;                          /* time of his breathing while he stands, 1/256 ticks */
  int next;                          /* what he does when he has turned */
  int pause;                         /* ticks he stands before the next thing */
  int row;                           /* things he has done in this phase */
  int crown;                         /* the ice on his head is still there */
  int stirs;                         /* ticks since something woke him, while he still sits */
  int woken;                         /* a blow did */
  int nod;                           /* his head turned by so much more, */
  int bowed;                         /* and hanging by so much */
  int swept;                         /* his hand has hit Wick in this sweep */
  int blows_at;                      /* the brazier his breath is for, or -1 */
  int blow_x;                        /* where it goes, 1/256 cells */
  int blow_y;
  int close;                         /* ticks Wick has been right beside him; it goes down twice as fast away from him */
  int warmth;                        /* 0..WARM_FULL at the end */
  int told;                          /* bits: what was said in this fight */
  int last;                          /* the slab struck last, */
  int last_time;                     /* and when */
  int rang;                          /* when ice last cracked aloud, */
  int steamed;                       /* and when a wisp of steam last went up from it */
  int piece;                         /* points of one piece of his ice, */
  int most;                          /* and of all that he had as the fight began */
  int jolt;                          /* ticks for which his head is still thrown back after one has broken off */
  int cries;                         /* ticks his cry still lasts */
  int part;                          /* what has got into the ice below a whole point, in 1/256 */
  int cool;                          /* play.form_cool when he last thought: more than that, and a special has been thrown since */
  int lanced;                        /* play.time when a lance has gone through him */
  int pale;                          /* blows of pale fire that his ice has taken */
  int wasted;                        /* points of his ice that have melted and grown back, since the lance's icon last hung there */
  int landed;                        /* play.time when his fists last came down, 0: not yet */
  int fed;                           /* what Wick has got from the braziers since his last breath, sixteenths of a point, */
  int moves;                         /* and the things he has done since then */
  int spared;                        /* he has raised his fists and lowered them again, */
  int looked;                        /* and has looked at his hands */
  int again;                         /* he does the same thing a second time in a row */
  int falls_x;                       /* where the block in the air will come down, 1/256 cells */
  int falls_y;
  struct Slab slab[SLABS];
};
static struct Tam tam;
#define TOLD_HANDS 1
#define TOLD_BREATH 2
#define TOLD_DARK 4

/* So many of his painted pixels, in 1/256 cells. */
static int span(int pixels){
  return pixels * TAM_SIZE;
}

/* How far he is in his move, slower when the ice has nearly gone. */
static int paced(struct Beast* b){
  return b->timer * 256 / tam.pace;
}

/* What a blow of so many points does where this fight is fought. */
static int harm(int points){
  return game_bites() ? points : points / MILD_HARM;
}

/* So many ticks of a move, as it was painted, are so many now. */
static int still_takes(int ticks){
  return ticks * tam.pace / 256;
}

/* Has his move come to this tick just now? */
static int comes(struct Beast* b, int tick){
  return (b->timer - 1) * 256 / tam.pace < tick && paced(b) >= tick;
}

/* ---- What he looks like ---- */

#define BREATH_IN 64                 /* ticks he draws it in, */
#define BREATH_TURNS 10              /* comes forward, */
#define BREATH_OUT 64                /* blows, */
#define BREATH_UP 22                 /* and stands up again */
#define SPARES_AT 33                 /* tam-slams: his fists are as high as they go, */
#define LOWERS_TICKS 80              /* and in so many ticks he has let them sink again */
#define RAISES_AT 46                 /* or, after they have struck, he takes them up from there */
#define RAISES_TICKS 26              /* in so many ticks, */
#define RAISES_HOLDS 12              /* and holds them up for a moment before they come down again */

/* The move he shows and how far he is in it. His breath has no move of its own:
 * he draws back as for a throw, comes forward as he does to kneel, and gets up as
 * he did when he woke. */
static int showing(struct Beast* b, int* time){
  int t = paced(b);
  *time = b->timer;
  if (b->state == TAM_FROZEN){
    *time = b->age;
    return tam_sits;
  }
  if (b->state == TAM_WAKES) return tam_wakes;
  if (b->state == TAM_HURT) return tam_hurt;
  if (b->state == TAM_KNEELS) return tam_kneels;
  if (b->state == TAM_HOLDS) return tam_warms;
  if (b->state == TAM_SLEEPS) return tam_sleeps;
  *time = t;
  if (b->state == TAM_SLAMS) return tam_slams;
  if (b->state == TAM_LOWERS){
    *time = num_max(SPARES_AT - b->timer * SPARES_AT / LOWERS_TICKS, 0);
    return tam_slams;
  }
  if (b->state == TAM_RAISES){
    *time = num_max(RAISES_AT - b->timer * (RAISES_AT - SPARES_AT) / RAISES_TICKS, SPARES_AT);
    return tam_slams;
  }
  if (b->state == TAM_SWEEPS) return tam_sweeps;
  if (b->state == TAM_THROWS) return tam_throws;
  if (b->state == TAM_BREATHES){
    if (t < BREATH_IN){
      *time = num_min(t * THROW_DRAWN / 20, THROW_DRAWN);
      return tam_throws;
    }
    t -= BREATH_IN;
    if (t < BREATH_TURNS / 2){
      *time = THROW_DRAWN - t * THROW_DRAWN / (BREATH_TURNS / 2);
      return tam_throws;
    }
    if (t < BREATH_TURNS){
      *time = (t - BREATH_TURNS / 2) * KNEEL_LEANS / (BREATH_TURNS / 2);
      return tam_kneels;
    }
    t -= BREATH_TURNS;
    if (t < BREATH_OUT){
      *time = KNEEL_LEANS;
      return tam_kneels;
    }
    *time = WAKE_LEANS + t - BREATH_OUT;
    return tam_wakes;
  }
  *time = tam.idle >> 8;
  return tam_stands;
}

/* How wide he is drawn: while he turns round he gets narrower, and wide again the
 * other way. He is as thick as he is broad, so he never gets thinner than a man
 * seen from the side. */
#define NARROW 132
static int wide_now(struct Beast* b){
  if (b->state != TAM_TURNS) return 256;
  int away = num_abs(b->timer - TURN_TICKS / 2);
  return num_clamp(NARROW + away * (256 - NARROW) / (TURN_TICKS / 2), NARROW, 256);
}

/* What is left of a slab, points, */
static int ice_left(int which){
  return tam.slab[which].left * tam.piece - tam.slab[which].melted;
}

/* and how large it is for that, 256 as it was painted. */
static int slab_size(int which){
  return SLAB_LEAST + (256 - SLAB_LEAST) * ice_left(which) / num_max(slab_pieces[which] * tam.piece, 1);
}

/* A point of his trunk, in painted pixels from his hip, as a place. */
static void on_trunk(int x, int y, int* px, int* py){
  int dx = span(tam.side < 0 ? -x : x);
  int dy = span(y);
  int c = num_cos(tam.lean) >> 4;
  int s = num_sin(tam.lean) >> 4;
  *px = tam.hip_x + ((dx * c - dy * s) >> 8);
  *py = tam.hip_y + ((dx * s + dy * c) >> 8);
}

/* The ice of a shoulder stays on its side of the hall when he turns round: so a
 * slab is on the one or the other of his painted shoulders, by the way he faces. */
static int painted(int which){
  return which != SLAB_CHEST && tam.side < 0 ? 1 - which : which;
}

/* Where his trunk is in the pose he has now, and his slabs with it. */
static void find_trunk(struct Beast* b){
  int time;
  int move = showing(b, &time);
  if (!act_where(move, time, tam.x, tam.y, 0, tam.side < 0, TAM_SIZE, part_body, &tam.hip_x, &tam.hip_y, &tam.lean)){
    tam.hip_x = tam.x;
    tam.hip_y = tam.y;
    tam.lean = 0;
  }
  int wide = wide_now(b);
  tam.hip_x = tam.x + (tam.hip_x - tam.x) * wide / 256;
  for (int i = 0; i < SLABS; i++){
    struct Slab* s = &tam.slab[i];
    int at = painted(i);
    on_trunk(slab_x[at], slab_y[at] - slab_up[at], &s->x, &s->y);
    s->x = tam.x + (s->x - tam.x) * wide / 256;
  }
}

/* The wrist of his working arm at a tick of a move, and the way its hand points
 * (length 256). Returns 0 if the pose has neither a hand nor a fist there. */
static int wrist_at(int move, int time, int* x, int* y, int* dx, int* dy){
  int angle;
  act_nth(1);
  if (!act_where(move, time, tam.x, tam.y, 0, tam.side < 0, TAM_SIZE, part_fist, x, y, &angle)){
    act_nth(1);
    if (!act_where(move, time, tam.x, tam.y, 0, tam.side < 0, TAM_SIZE, part_hand, x, y, &angle)) return 0;
  }
  *dx = tam.side * num_cos(angle) >> 4;
  *dy = tam.side * num_sin(angle) >> 4;
  return 1;
}

/* The same in the pose he has now. */
static int wrist(struct Beast* b, int* x, int* y, int* dx, int* dy){
  int time;
  int move = showing(b, &time);
  return wrist_at(move, time, x, y, dx, dy);
}

#define PALM 15                      /* painted pixels from the wrist to the middle of the hand */
#define MOUTH_X 4                    /* his mouth, painted pixels from the joint of his head */
#define MOUTH_Y -13
/* Where his mouth is just now (1/256 cells), as his head is turned and bowed;
 * a place above his shoulders if the move shown has no head. */
static void mouth(struct Beast* b, int* x, int* y){
  int time;
  int angle;
  int move = showing(b, &time);
  if (!act_where(move, time, tam.x, tam.y, 0, tam.side < 0, TAM_SIZE, part_head, x, y, &angle)){
    *x = tam.x;
    *y = tam.y - span(90);
    return;
  }
  angle += tam.side * (tam.nod + tam.bowed);
  int dx = span(tam.side * MOUTH_X);
  int dy = span(MOUTH_Y);
  *x += (dx * (num_cos(angle) >> 4) - dy * (num_sin(angle) >> 4)) >> 8;
  *y += (dx * (num_sin(angle) >> 4) + dy * (num_cos(angle) >> 4)) >> 8;
}

/* ---- The hall ---- */

#define HALL_WIDE 300                /* cells to either side of him that belong to his hall */
#define HALL_HIGH 260
#define GATES_SHOWN 30               /* so much of what is beyond its ends the picture shows in a fight: the shut gates */

/* Is this brazier one of his hall? */
static int in_hall(int n){
  int x;
  int y;
  rime_brazier_place(n, &x, &y);
  return num_abs(x - tam.x) < HALL_WIDE << 8 && y < tam.floor && y > tam.floor - (HALL_HIGH << 8);
}

/* Does none of the braziers of the hall burn? */
static int both_dark(void){
  for (int i = 0; i < rime_braziers(); i++) if (in_hall(i) && rime_brazier_lit(i)) return 0;
  return 1;
}

/* Shards of ice from a place: glints that fly, dust, and a few flakes of snow
 * that stay where they land. */
static void shards(int x, int y, int count, int speed){
  spark_burst(SPARK_SPARK, x, y, count, speed, 0, -300, 34, skin_tone[C_RIME + 2], 1);
  spark_burst(SPARK_DUST, x, y, count / 2, speed / 2, 0, -120, 46, skin_tone[C_RIME + 1], 2);
  for (int i = 0; i < count / 4; i++) spark_carry(x + num_spread(2000), y + num_spread(2000), num_spread(speed), -num_random(speed), CELL(SNOW, COL_SNOW + num_random(4)));
}

/* A piece of his ice that has broken off: it comes down, turning, and goes to
 * splinters on the floor. It hurts nobody. */
#define CHUNKS 4
#define CHUNK_FALLS 44               /* its gravity */
#define CHUNK_SIZE 84                /* 256 as the ice on his head was painted */
struct Chunk {
  int x;                             /* 1/256 cells; 0: a free place */
  int y;
  int vx;
  int vy;
  int turn;
};
static struct Chunk chunks[CHUNKS];

/* One comes off at a place, away from his middle. */
static void chunk_off(int x, int y){
  for (int i = 0; i < CHUNKS; i++){
    struct Chunk* c = &chunks[i];
    if (c->x) continue;
    c->x = x;
    c->y = y;
    c->vx = (x < tam.x ? -1 : 1) * (150 + num_random(260));
    c->vy = -500 - num_random(200);
    c->turn = num_random(TURN);
    return;
  }
}

/* A tick of one. */
static void chunk_tick(struct Chunk* c){
  c->vy += CHUNK_FALLS;
  c->x += c->vx;
  c->y += c->vy;
  c->turn += c->vx > 0 ? 17 : -17;
  if (c->y < tam.floor - (6 << 8) && !grip_firm(c->x, c->y)) return;
  shards(c->x, num_min(c->y, tam.floor - (6 << 8)), 16, 900);
  sound_play(SFX_ICE, 200, 200 + num_random(50));
  c->x = 0;
}

/* ---- Ridges ---- */

/* Where a fist lands the floor's ice stands up in a ridge that runs away from
 * it. It can be leapt over; a wall stops it, and so does a block of ice, which
 * it breaks. */
#define RIDGES 4
#define RIDGE_SPEED 800              /* 1/256 cells a tick */
#define RIDGE_HIGH 22                /* cells above the ground that it reaches, */
#define RIDGE_WIDE 9                 /* and to either side of its front */
#define RIDGE_STEP 8                 /* cells of rise or drop that it takes in its stride */
#define RIDGE_LASTS 130
#define RIDGE_SPIKES 5
/* One ridge on its way. */
struct Ridge {
  int x;                             /* its front, 1/256 cells */
  int y;                             /* the ground under it, cells */
  int way;                           /* -1 or 1; 0: a free place */
  int age;
  int until;                         /* it ends there in any case, 1/256 cells */
};
static struct Ridge ridges[RIDGES];
static short spike_tall[RIDGE_SPIKES] = {84, 170, 186, 128, 66}; /* from its front backwards, 256 as painted */

/* A ridge sets out from a place on his floor in a direction, if one is free. */
static void ridge(int x, int way, int until){
  for (int i = 0; i < RIDGES; i++){
    struct Ridge* r = &ridges[i];
    if (r->way) continue;
    r->x = x;
    r->y = tam.floor >> 8;
    r->way = way;
    r->age = 0;
    r->until = until;
    return;
  }
}

/* ---- Blocks ---- */

/* The block he throws grows in his fist, flies in an arc and stays where it
 * lands, as ice: something to stand on, or to hide behind when a ridge comes. */
#define LUMP_NONE 0
#define LUMP_GROWS 1                 /* in his fist */
#define LUMP_FLIES 2
#define LUMP_FALLS 40                /* its gravity */
#define LUMP_ROUND 11                /* cells */
#define BLOCKS 3
#define BLOCK_ROUND 9                /* cells of the heap it leaves */
#define BLOCK_LASTS 1500             /* ticks */
/* The block he holds or has thrown: there is only ever one. */
struct Lump {
  int state;
  int x;                             /* 1/256 cells */
  int y;
  int vx;
  int vy;
  int size;                          /* 0..256 while it grows */
  int turn;
};
/* A heap of ice that a thrown block has left on the floor. */
struct Block {
  int x;                             /* cells; 0: a free place */
  int y;
  int age;
};
static struct Lump lump;
static struct Block blocks[BLOCKS];

/* A block that lies there breaks into snow, thrown away from (x, y). */
static void crumble(struct Block* k, int from_x, int from_y){
  if (!k->x) return;
  scene_edit(EDIT_TURN, k->x, k->y, BLOCK_ROUND + 2, ICE, SNOW);
  scene_edit(EDIT_DIG, k->x, k->y, BLOCK_ROUND + 2, num_clamp(from_x - k->x, -20, 20), num_clamp(from_y - k->y, -20, 20));
  sound_play(SFX_GLASS, 170, 200 + num_random(60));
  shards(k->x << 8, k->y << 8, 14, 700);
  k->x = 0;
}

/* The blocks within r cells of a place break. */
static void crumble_at(int x, int y, int r){
  for (int i = 0; i < BLOCKS; i++){
    struct Block* k = &blocks[i];
    if (k->x && num_abs(k->x - x) < r + BLOCK_ROUND && num_abs(k->y - y) < r + BLOCK_ROUND) crumble(k, x, y + 6);
  }
}

/* The block in the air has met something: it bursts, and on a floor that is
 * free it leaves a heap of ice. */
static void lands(int stays){
  int x = lump.x >> 8;
  int y = lump.y >> 8;
  lump.state = LUMP_NONE;
  game_shake(1000);
  sound_play(SFX_CRUMBLE, 220, 260);
  sound_play(SFX_ICE, 230, 220);
  shards(lump.x, lump.y, 22, 900);
  beast_strike(lump.x, lump.y, (LUMP_ROUND + 6) << 8, harm(LUMP_HARM));
  if (!stays || (num_abs((wick.x >> 8) - x) < BLOCK_ROUND + 8 && num_abs((wick.y >> 8) - y) < BLOCK_ROUND + 8)) return;
  struct Block* k = &blocks[0];
  for (int i = 1; i < BLOCKS; i++) if (k->x && (!blocks[i].x || blocks[i].age > k->age)) k = &blocks[i];
  crumble(k, x, y);
  k->x = x;
  k->y = y;
  k->age = 0;
  scene_edit(EDIT_LAY, x, y, BLOCK_ROUND, ICE, 256);
}

/* A tick of the block in the air: it falls in its arc, turning, and bursts on
 * Wick, on a wall or on the floor, where it stays as a heap. */
static void fly(void){
  lump.vy += LUMP_FALLS;
  lump.x += lump.vx;
  lump.y += lump.vy;
  lump.turn += lump.vx > 0 ? 21 : -21;
  if (play.time % 3 == 0) spark_add(SPARK_FLAKE, lump.x + num_spread(1500), lump.y + num_spread(1500), 0, 30, 30, skin_tone[C_RIME + 2], 1);
  if (beast_strike(lump.x, lump.y, LUMP_ROUND << 8, harm(LUMP_HARM))) lands(0);
  else if (grip_firm(lump.x, lump.y + (BLOCK_ROUND << 7))) lands(1);
  else if (grip_firm(lump.x + (lump.vx > 0 ? LUMP_ROUND << 7 : -(LUMP_ROUND << 7)), lump.y) || lump.y > world->height << 8) lands(0);
}

/* ---- Blows ---- */

/* The life the framework and the bar on the screen see: what is left of his ice,
 * and one point that nothing takes, since he does not die. */
static int total(void){
  int sum = 1;
  for (int i = 0; i < SLABS; i++) sum += ice_left(i);
  return sum;
}

/* His ice as it is when a fight begins, in whole pieces: as many as his life comes
 * to, which from then on is theirs. In a gentle game and high up in the shaft he has
 * fewer of them, not smaller ones, since every one is the price of a lance; and what
 * was broken off him in fights that were lost is missing. */
static void freezes(struct Beast* b){
  tam.piece = num_max(b->most * 100 / (100 - game_scars()), TAM_LIFE) / PIECES;
  for (int i = 0; i < SLABS; i++) tam.slab[i].left = slab_pieces[i];
  for (int i = PIECES - (b->most + tam.piece / 2) / tam.piece; i > 0; i--){
    /* From where the most of it is still there. */
    int most = SLAB_CHEST;
    for (int k = 0; k < SLABS; k++) if (tam.slab[k].left * slab_pieces[most] > tam.slab[most].left * slab_pieces[k]) most = k;
    tam.slab[most].left--;
  }
  b->most = total();
  b->life = b->most;
  tam.most = b->most;
}

/* A slab has had all it can take: shards, and for a moment what was ice is
 * steam. With the last one the fight is over; the hall goes quiet. */
#define BURST_STEAM 26               /* cells of it, see rime_puff */
#define STEAM_ASIDE 44               /* painted pixels from his middle and */
#define STEAM_ABOVE 44               /* above his chest to where its steam shows beside his head */
static void burst(struct Beast* b, int which){
  struct Slab* s = &tam.slab[which];
  s->melted = 0;
  s->heat = 0;
  tam.phase++;
  tam.row = tam.phase == 1 ? PLAN_LONG - 1 : 0;        /* with two slabs left his breath comes first */
  tam.nod = 0;
  game_stop(7);
  game_shake(2400);
  game_flash(70);
  sound_play(SFX_GLASS, 256, 150);
  sound_play(SFX_BLAST, 220, 200);
  shards(s->x, s->y, 44, 1500);
  /* Clouds are drawn behind all that is alive: the steam of a shoulder goes up
   * beside him, that of his chest behind his shoulders on both sides. */
  if (which == SLAB_CHEST){
    for (int side = -1; side <= 1; side += 2) rime_puff(tam.x + side * span(STEAM_ASIDE), s->y - span(STEAM_ABOVE), BURST_STEAM * 2 / 3);
  } else rime_puff(s->x + (s->x - tam.x) / 3, s->y - span(STEAM_ABOVE) / 4, BURST_STEAM);
  if (lump.state == LUMP_GROWS){
    lump.state = LUMP_NONE;
    shards(lump.x, lump.y, 12, 600);
  }
  if (tam.phase < SLABS){
    tam.pace = paces[tam.phase];
    /* Two slabs may burst within a breath: then the one groan is for both. */
    if (!tam.cries){
      tam.cries = CRY_LASTS;
      sound_play(TAM_CRY, 256, 256 - tam.phase * CRY_SINKS);
    }
    beast_go(b, TAM_HURT);
    return;
  }
  /* The burst hides that he is from now on shown as he was painted. What the
   * game has said about his ice and his braziers is of no use any more. */
  tam.side = 1;
  for (int i = 0; i < RIDGES; i++) ridges[i].way = 0;
  sound_music(MUSIC_NONE);
  game_taught();
  thing_send(BARE_SIGNAL, 1);
  beast_go(b, TAM_KNEELS);
}

/* He has been hit hard while he drew breath, or before it had put out the fire:
 * it comes out of him as a cloud of steam, and the brazier goes on burning. */
#define BREATH_PUTS_OUT 20           /* ticks of blowing after which a brazier is out */
static void chokes(struct Beast* b){
  if (b->state != TAM_BREATHES || paced(b) >= BREATH_IN + BREATH_TURNS + BREATH_PUTS_OUT) return;
  int x;
  int y;
  mouth(b, &x, &y);
  rime_puff(x + tam.side * span(26), y, 24);
  sound_play(SFX_PUFF, 256, 110);
  sound_play(SFX_BOSS_HURT, 230, 130);
  if (rime_brazier_lit(tam.blows_at)) spark_fire(SPARK_EMBER, tam.blow_x, tam.blow_y, 40, 800, 0, -420, HUE_CARBON);
  tam.nod = 0;
  tam.blows_at = -1;
  beast_go(b, TAM_HURT);
}

/* A piece has broken off a slab, for good: it comes down, his head is thrown
 * back, and he groans, higher the less of that slab is left. */
#define JOLT_TICKS 16
#define JOLT_BACK 5                  /* so far his head is turned back for each of them */
static void breaks(struct Beast* b, int which){
  struct Slab* s = &tam.slab[which];
  s->left--;
  s->flash = 15;
  tam.jolt = JOLT_TICKS;
  chunk_off(s->x, s->y);
  shards(s->x, s->y, 24, 1200);
  game_shake(1500);
  game_stop(3);
  sound_play(SFX_GLASS, 240, 250 - s->left * 16 + num_random(20));
  sound_play(SFX_BOSS_HURT, 170, 170 - s->left * 6);
  chokes(b);
  if (!s->left) burst(b, which);
}

/* So many points of a slab have gone: piece after piece breaks off it. */
static void melts(struct Beast* b, int which, int points){
  struct Slab* s = &tam.slab[which];
  if (!s->left) return;
  s->melted += points;
  while (s->left && s->melted >= tam.piece){
    s->melted -= tam.piece;
    breaks(b, which);
  }
  b->life = total();
}

/* Fire of so many points has got into a slab at a place. His ice is his life,
 * and it goes no faster than any great one falls (beast_bears): what is too
 * much at once stays in it as heat, and works on in there. The first blow wakes
 * him. */
static void bites(struct Beast* b, int which, int points, int x, int y){
  struct Slab* s = &tam.slab[which];
  int now = num_min(beast_bears(b, points), points);
  s->heat = num_min(s->heat + points - now, ice_left(which));
  s->flash = num_max(s->flash, points > 2 ? 13 : 6);
  tam.last = which;
  tam.last_time = play.time;
  if (b->state == TAM_FROZEN) tam.woken = 1;
  if (points > 2 && play.time - tam.rang > 5){
    tam.rang = play.time;
    game_alarm();
    sound_play(SFX_ICE, 130, 190 + ice_left(which) * 120 / num_max(slab_pieces[which] * tam.piece, 1) + num_random(30));
    spark_burst(SPARK_SPARK, x, y, 3 + num_min(points / 5, 8), 800, 0, -150, 24, skin_tone[C_RIME + 2], 1);
  }
  melts(b, which, now);
}

/* The heat that is left in his ice from hard blows works on. */
#define HEAT_WORKS 3                 /* points a tick, if he bears them */
static void gives(struct Beast* b){
  for (int i = 0; i < SLABS && tam.phase < SLABS; i++){
    struct Slab* s = &tam.slab[i];
    if (!s->heat || !s->left) continue;
    int now = num_min(beast_bears(b, num_min(s->heat, HEAT_WORKS)), s->heat);
    s->heat -= now;
    if (now) melts(b, i, now);
  }
}

/* Where fire bites into his ice a little of it goes up as steam. The game's own
 * clouds are drawn behind everything alive and he would hide them: these few
 * wisps are his, drawn in front of his ice. Only now and then one, or the fight
 * would be fought in a fog. */
#define STEAMS 6
#define STEAM_EVERY 16               /* ticks between two wisps, at least */
#define STEAM_SIZE 700               /* 1/256 cells: the largest ball of a wisp from the weakest blow, up to twice that from a strong one */
#define STEAM_RISES 110              /* 1/256 cells a tick */
#define STEAM_GROWS 8                /* ticks until it is as large as it gets, */
#define STEAM_LASTS 34               /* and until it is gone */
#define STEAM_BRIGHT 236             /* of 255: how bright it is when it appears, */
#define STEAM_DIM 140                /* and when it is about to be gone */
struct Steam {
  int x;                             /* 1/256 cells */
  int y;
  int size;                          /* of its largest ball, see STEAM_SIZE */
  int age;                           /* ticks, counted from 1; 0: there is none */
};
static struct Steam steam[STEAMS];
static int next_steam;

/* A wisp at a place. The oldest goes if there are too many. */
static void steam_up(int x, int y, int size){
  struct Steam* s = &steam[next_steam];
  next_steam = (next_steam + 1) % STEAMS;
  s->x = x;
  s->y = y;
  s->size = size;
  s->age = 1;
}

/* Every tick: each rises, and after STEAM_LASTS it is gone. */
static void steam_rises(void){
  for (int i = 0; i < STEAMS; i++){
    struct Steam* s = &steam[i];
    if (!s->age) continue;
    s->y -= STEAM_RISES;
    if (++s->age > STEAM_LASTS) s->age = 0;
  }
}

/* Three balls each, which lean to one side or the other by turns. Pale steam
 * on pale ice would not be seen: it is lit as by the fire that made it, a
 * white with a little of the ice's blue in it, and goes dim as it thins out. */
static void draw_steam(void){
  for (int i = 0; i < STEAMS; i++){
    struct Steam* s = &steam[i];
    if (!s->age) continue;
    int part = s->age < STEAM_GROWS ? 110 + s->age * 146 / STEAM_GROWS : 256 - (s->age - STEAM_GROWS) * 200 / (STEAM_LASTS - STEAM_GROWS);
    int r = s->size * part >> 8;
    int side = i & 1 ? -1 : 1;
    int bright = STEAM_BRIGHT - (STEAM_BRIGHT - STEAM_DIM) * s->age / STEAM_LASTS;
    skin_open();
    /* What turns glowing white into that tone, as fire_blaze does it. */
    skin_tint = skin_mix(bright * 7 / 8, bright * 15 / 16, bright, 1) - skin_tone[SKIN_WHITE] & ~3;
    skin_ball(s->x, s->y, r, SKIN_WHITE);
    skin_ball(s->x + side * r * 7 / 8, s->y - r * 5 / 8, r * 3 / 4, SKIN_WHITE);
    skin_ball(s->x - side * r * 5 / 8, s->y - r * 9 / 8, r * 5 / 8, SKIN_WHITE);
    skin_close(0);
  }
}

/* A lance that has met him at a place goes on through him in the direction of
 * Wick's look: the first slab on that line loses a piece, as far as what has
 * been struck before does not see to that already. The last lance of all ends it at
 * once, however much he has borne just before: whoever has done all there is to do
 * does not have to wait until the heat of it has worked. Returns whether there is
 * a slab: if not the lance goes through his coat for nothing. */
#define LANCE_WIDE 900               /* 1/256 cells to each side of its middle */
static int pierced(struct Beast* b, int x, int y){
  int dx = num_cos(wick.aim) >> 4;
  int dy = num_sin(wick.aim) >> 4;
  int first = -1;
  int least = 1 << 30;
  for (int i = 0; i < SLABS; i++){
    struct Slab* s = &tam.slab[i];
    int to_x = num_clamp(s->x - x, -80000, 80000);
    int to_y = num_clamp(s->y - y, -80000, 80000);
    int along = (to_x * dx + to_y * dy) / 256;
    int r = span(slab_round[i]) * slab_size(i) / 256;
    if (!s->left || along < -r || num_abs(to_x * dy - to_y * dx) / 256 > r + LANCE_WIDE || along - r >= least) continue;
    least = along - r;
    first = i;
  }
  if (first < 0) return 0;
  struct Slab* s = &tam.slab[first];
  int gone = s->melted + s->heat;
  if (gone < s->left * tam.piece) bites(b, first, tam.piece - gone % tam.piece, s->x, s->y);
  if (tam.phase == SLABS - 1 && s->melted + s->heat >= s->left * tam.piece) melts(b, first, s->left * tam.piece - s->melted);
  return 1;
}

/* A blow has met his coat, or a boot: it does nothing to him, and the framework
 * lets it be seen and heard. All the ice that is on him glints, as if it had
 * been asked. */
#define GLINTS 9
static void coat_takes(struct Beast* b, int x, int y){
  if (b->state == TAM_FROZEN) tam.woken = 1;
  if (play.time - tam.rang <= 9) return;
  tam.rang = play.time;
  spark_burst(SPARK_DUST, x, y, 3, 300, 0, -60, 20, skin_mix(120, 130, 150, 0), 1);
  for (int i = 0; i < SLABS; i++){
    struct Slab* s = &tam.slab[i];
    if (!s->left) continue;
    s->flash = num_max(s->flash, GLINTS);
    for (int k = 0; k < 4; k++) spark_add(SPARK_GLINT, s->x + num_spread(5000), s->y + num_spread(4000), 0, 0, 14 + num_random(10), fire_tone(HUE_CRYOLITE, 6), 1 + (k & 1) + SPARK_ADD);
  }
}

#define PALE_SHOWS 5                 /* blows of pale fire that mend his ice before the salt that is wanted shows, and so many until it does again */
/* Fire reaches only his ice: the blow counts for the slab it is nearest to, and
 * only a part of it gets in; what is less than a point is kept for the next
 * one, so that the many small ones of a jet count for what they are. A lance
 * goes through him, and breaks a piece off the first slab on its way. Pale fire is
 * no blow to ice but mends what has melted. Nothing that happens here takes
 * life from him as the framework counts it: that is kept as the sum of his
 * slabs. So the framework is told here that a blow into his ice was felt
 * (beast_took); without that every spit would clink and fall off him grey, as
 * from one who does not feel it. For his coat and for pale fire that is the
 * right answer. Because the harm is counted here, what the framework lets
 * through to a great one at a time is asked here too (beast_bears), and his
 * kind says so (KIND_PACED): a script's `kill`, which comes with TAM_ENDS
 * points or more, then ends him at once. */
static int tam_struck(struct Beast* b, int points, int hue, int x, int y){
  if (points >= TAM_ENDS) return points;
  /* Icicles and falls, and fire that only stands around him. */
  if (hue >= HUES || (x == b->x && y == b->y)) return 0;
  if (saved.form == FORM_LANCE && play.form_cool > tam.cool && tam.lanced != play.time && hue != HUE_CRYOLITE){
    /* Harder than a bomb, whatever it breaks. A spit that comes in the same tick comes after it. */
    tam.lanced = play.time;
    chokes(b);
    if (pierced(b, x, y)) beast_took = 1;
    else coat_takes(b, x, y);
    return 0;
  }
  int best = -1;
  int least = MEND_NEAR << 8;
  for (int i = 0; i < SLABS; i++){
    struct Slab* s = &tam.slab[i];
    if (!s->left) continue;
    int far = num_length(num_clamp(x - s->x, -30000, 30000), num_clamp(y - s->y, -30000, 30000)) - span(slab_round[i]) * slab_size(i) / 256;
    if (far >= least) continue;
    least = far;
    best = i;
  }
  if (best < 0){
    coat_takes(b, x, y);
    return 0;
  }
  if (hue == HUE_CRYOLITE){
    struct Slab* s = &tam.slab[best];
    s->melted = num_max(s->melted - points, 0);
    s->heat = num_max(s->heat - points, 0);
    s->flash = 6;
    b->life = total();
    if (++tam.pale % PALE_SHOWS == 0) game_wants(HUE_CARBON);
    if (play.time - tam.rang > 9){
      tam.rang = play.time;
      sound_play(SFX_FREEZE, 150, 300);
      spark_burst(SPARK_GLINT, s->x, s->y, 6, 500, 0, 0, 20, fire_tone(HUE_CRYOLITE, 5), 1 + SPARK_ADD);
    }
    return 0;
  }
  int in = points * (deep_floor || !game_bites() ? ICE_TAKES_MOST : points >= HEAVY ? ICE_TAKES_HEAVY : ICE_TAKES) + tam.part;
  tam.part = in & 255;
  if (in >> 8) bites(b, best, in >> 8, x, y);
  else tam.slab[best].flash = num_max(tam.slab[best].flash, 6);
  if (play.time - tam.steamed >= STEAM_EVERY){
    tam.steamed = play.time;
    steam_up(x, y, STEAM_SIZE + num_min(in >> 2, STEAM_SIZE));
  }
  if (points >= HEAVY) chokes(b);
  /* Whoever has the lance, has not thought of it in this fight, and has melted as
   * much as a whole piece in vain sees its icon where his fire has met the ice. */
  if (tam.wasted >= tam.piece && !tam.lanced && saved.forms >> FORM_LANCE & 1){
    tam.wasted = 0;
    game_wants(WANTS_FORM + FORM_LANCE);
  }
  beast_took = num_max(in >> 8, 1);
  return 0;
}

#define LEGS_WIDE 40                 /* painted pixels to either side of his middle that his legs and boots take up as he stands */
#define LEGS_HIGH 74                 /* and up from the floor */
/* What is thrown meets his slabs, or his legs, his trunk and his head, which stop
 * it. While there is ice on his chest it goes on past his coat until it is there:
 * the ice gets smaller and smaller, and his sides would shield the last of it from
 * whoever has no lance to go through them. */
static int tam_touches(struct Beast* b, int x, int y, int r){
  for (int i = 0; i < SLABS; i++){
    struct Slab* s = &tam.slab[i];
    if (!s->left) continue;
    int all = (r + span(slab_round[i]) * slab_size(i) / 256) >> 4;
    int dx = num_clamp(x - s->x, -100000, 100000) >> 4;
    int dy = num_clamp(y - s->y, -100000, 100000) >> 4;
    if (num_abs(dx) <= all && num_abs(dy) <= all && dx * dx + dy * dy <= all * all) return i + 1;
  }
  if (b->state > TAM_WAKES && b->state < TAM_KNEELS && num_abs(x - tam.x) < span(LEGS_WIDE) + r && y > tam.floor - span(LEGS_HIGH)) return SLABS + 1;
  int px;
  int py;
  on_trunk(0, -44, &px, &py);
  int all = (r + span(42)) >> 4;
  int dx = num_clamp(x - px, -100000, 100000) >> 4;
  int dy = num_clamp(y - py, -100000, 100000) >> 4;
  if (!tam.slab[SLAB_CHEST].left && num_abs(dx) <= all && num_abs(dy) <= all && dx * dx + dy * dy <= all * all) return SLABS + 1;
  on_trunk(6, -108, &px, &py);
  all = (r + span(24)) >> 4;
  dx = num_clamp(x - px, -100000, 100000) >> 4;
  dy = num_clamp(y - py, -100000, 100000) >> 4;
  return num_abs(dx) <= all && num_abs(dy) <= all && dx * dx + dy * dy <= all * all ? SLABS + 1 : 0;
}

/* A test script has taken life from him and not from a slab: take it from the
 * thickest, so that both say the same again. */
static void settle(struct Beast* b){
  while (b->kind && tam.phase < SLABS && total() > b->life){
    int most = 0;
    for (int i = 1; i < SLABS; i++) if (ice_left(i) > ice_left(most)) most = i;
    int life = b->life;
    melts(b, most, num_min(total() - life, ice_left(most)));
    b->life = life;
  }
}

/* Aim is taken at his place, so that is kept on a slab: the one struck last
 * while that is not long ago, else the one nearest to Wick; one that has all it
 * needs in it to burst does not count while there is another. The place is the
 * rim that is turned to Wick, for whoever aims with the keys only gets so far. */
#define RIM_PART 3                   /* quarters of its radius from its middle */
static void aim(struct Beast* b){
  int best = -1;
  int least = 1 << 30;
  for (int i = 0; i < SLABS; i++){
    struct Slab* s = &tam.slab[i];
    if (!s->left) continue;
    int far = num_length(num_clamp(wick.x - s->x, -120000, 120000) >> 3, num_clamp(wick.y - s->y, -120000, 120000) >> 3);
    if (i == tam.last && play.time - tam.last_time < 150) far -= 1000;
    if (s->heat >= ice_left(i)) far += 100000;
    if (far >= least) continue;
    least = far;
    best = i;
  }
  if (best < 0){
    on_trunk(0, -44, &b->x, &b->y);
    return;
  }
  struct Slab* s = &tam.slab[best];
  int dx = num_clamp(wick.x - s->x, -120000, 120000) >> 3;
  int dy = num_clamp(wick.y - s->y, -120000, 120000) >> 3;
  int far = num_length(dx, dy) + 1;
  int r = num_min(span(slab_round[best]) * slab_size(best) / 256 * RIM_PART / 4, far * 4);
  b->x = s->x + dx * (r >> 4) / far * 16;
  b->y = s->y + dy * (r >> 4) / far * 16;
}

/* ---- What is said ---- */

/* The fight shows what it is about. Whoever has lost it often enough to be told
 * anything (game_teach sees to that) is told as well, each thing when it happens
 * and once in a fight. */
static void tells(int bit, char* text){
  if (tam.told & bit || game_reading()) return;
  if (game_teach(text)) tam.told |= bit;
}

/* ---- What he does ---- */

/* He stands for so many ticks, as he is paced, before he chooses what is next. */
static void stand(struct Beast* b, int pause){
  tam.pause = pause * tam.pace / 256;
  tam.again = 0;
  tam.nod = 0;
  beast_go(b, TAM_STANDS);
}

/* How long he stands between two things: longest when he is nearly free. */
static int breather(void){
  return tam.phase == 0 ? 22 : tam.phase == 1 ? 14 : 32;
}

/* Free of one slab he does all that he does with his hands twice in a row, if he
 * fights with all he has. Is this the time for the second one? */
static int once_more(void){
  int yes = tam.phase == 1 && !tam.again && game_bites();
  tam.again = yes;
  return yes;
}

/* He begins a move, with the sound that announces it. */
static void start(struct Beast* b, int what){
  beast_go(b, what);
  tam.swept = 0;
  /* Low and long as they are, these two carry far at little loudness. */
  if (what == TAM_SLAMS) sound_play(SFX_ROAR, 120, 130);
  if (what == TAM_SWEEPS) sound_play(SFX_ROAR, 100, 190);
  if (what == TAM_BREATHES) sound_play(SFX_WARN, 220, 170);
}

/* Which brazier his breath is for: of those that burn, the one that is nearest
 * to Wick. Returns -1 if none does. */
static int pan_for_breath(void){
  int best = -1;
  int least = 1 << 30;
  for (int i = 0; i < rime_braziers(); i++){
    int x;
    int y;
    if (!in_hall(i) || !rime_brazier_lit(i)) continue;
    rime_brazier_place(i, &x, &y);
    if (num_abs(x - wick.x) >= least) continue;
    least = num_abs(x - wick.x);
    best = i;
  }
  return best;
}

/* The next thing, and to which side: Wick's, but his breath goes where a brazier
 * burns. Whoever has got much of his flame from one brings that breath on
 * himself; if it would have come now in any case it is that one, so that there are
 * never two in a row. What would reach nobody is left for something that does. */
#define FED_MUCH 4                   /* a so manieth part of a full flame */
#define FED_MOVES 2                  /* things he does at least between two breaths */
static void choose(struct Beast* b){
  int side = wick.x < tam.x ? -1 : 1;
  int far = num_abs(wick.x - tam.x) >> 8;
  int high = tam.floor - wick.y > HANGS_HIGH << 8;
  int what = plan[tam.phase * PLAN_LONG + tam.row % PLAN_LONG];
  if (what != TAM_BREATHES && tam.fed > game_most() / FED_MUCH && tam.moves >= FED_MOVES) what = TAM_BREATHES;
  else tam.row++;
  tam.moves++;
  if (what == TAM_BREATHES){
    int pan = pan_for_breath();
    if (pan < 0) what = TAM_SLAMS;
    else {
      tam.blows_at = pan;
      tam.fed = 0;
      tam.moves = 0;
      rime_brazier_place(pan, &tam.blow_x, &tam.blow_y);
      side = tam.blow_x < tam.x ? -1 : 1;
    }
  }
  if (what == TAM_SWEEPS && (far > SWEEP_FAR || high)) what = high ? TAM_SLAMS : TAM_THROWS;
  if (what == TAM_THROWS && lump.state != LUMP_NONE) what = TAM_SLAMS;
  if (side == tam.side){
    start(b, what);
    return;
  }
  tam.next = what;
  beast_go(b, TAM_TURNS);
}

/* Where a fist will come down, on the left (-1) or on the right (1) of him. */
static int fist_x(int side){ return tam.x + side * span(SLAM_REACH); }

/* Both fists come down. */
static void slam(struct Beast* b){
  int floor = tam.floor;
  tam.landed = play.time;
  game_shake(2400);
  game_stop(3);
  sound_play(SFX_BLAST_BIG, 170, 150);
  sound_play(SFX_CRUMBLE, 190, 170);
  for (int side = -1; side <= 1; side += 2){
    int x = fist_x(side);
    beast_strike(x, floor - (12 << 8), FIST_ROUND << 8, harm(FIST_HARM));
    spark_burst(SPARK_DUST, x, floor - 512, 22, 1200, 0, -500, 46, skin_tone[C_RIME + 1], 2);
    spark_burst(SPARK_SPARK, x, floor - 512, 14, 1300, 0, -500, 30, skin_tone[C_RIME + 2], 1);
    crumble_at(x >> 8, (floor >> 8) - 6, 16);
    /* A ridge runs outwards, and one inwards that ends between his feet. */
    ridge(x + side * (16 << 8), side, tam.x + side * (HALL_WIDE << 8));
    ridge(x - side * (16 << 8), -side, tam.x + side * (8 << 8));
  }
  /* The whole hall shakes: whoever hangs on a wall or under the ceiling, or
   * stands on something high, comes down, unless he holds on. */
  rime_shaken(tam.x, floor);
  /* And the ceiling lets go of what it has: more of it the colder the hall is. */
  int count = 3 + tam.phase;
  for (int i = 0; i < count; i++){
    int x = i == 0 ? wick.x >> 8 : (tam.x >> 8) + (num_random(2) ? 1 : -1) * (56 + num_random(130));
    rime_icicle(x, (floor >> 8) - 70, 44 + i * 13);
  }
}

/* While he has his fists up the floor under them shows where they will come
 * down: snow trembles there, and pale light gathers (draw_marks). With one slab
 * left he once has not the heart for it, and lets them sink again. */
#define SLAM_SHOWS 8                 /* ticks of tam-slams after which that begins */
static void slams(struct Beast* b){
  int t = paced(b);
  if (comes(b, 10)) sound_play(SFX_WARN, 230, 200);
  if (t >= SLAM_SHOWS && t < SLAM_LANDS){
    for (int side = -1; side <= 1; side += 2)
      if (num_random(SLAM_LANDS) < t) spark_add(SPARK_DUST, fist_x(side) + num_spread(FIST_ROUND << 8), tam.floor - 300, num_spread(60), -90 - num_random(150), 22, skin_tone[C_RIME + 2], 1);
  }
  if (tam.phase == SLABS - 1 && !tam.spared && comes(b, SPARES_AT)){
    tam.spared = 1;
    beast_go(b, TAM_LOWERS);
    return;
  }
  if (comes(b, SLAM_LANDS)) slam(b);
  if (comes(b, RAISES_AT) && once_more()){
    beast_go(b, TAM_RAISES);
    return;
  }
  if (act_over(tam_slams, t)) stand(b, breather());
}

/* His fists go up a second time; from where they are highest it is the end of
 * the same move once more. */
static void raises(struct Beast* b){
  if (b->timer == 4) sound_play(SFX_WARN, 230, 220);
  if (b->timer < RAISES_TICKS + RAISES_HOLDS) return;
  beast_go(b, TAM_SLAMS);
  b->timer = still_takes(SPARES_AT);
}

/* Ticks until his fists come down, or -1 if he does not strike with them. */
static int fists_land(struct Beast* b){
  if (b->state == TAM_SLAMS && paced(b) < SLAM_LANDS) return still_takes(SLAM_LANDS - paced(b));
  if (b->state == TAM_RAISES) return RAISES_TICKS + RAISES_HOLDS - b->timer + still_takes(SLAM_LANDS - SPARES_AT);
  return -1;
}

/* A tick of his throw: the block grows in his fist with a warning, leaves it
 * aimed at where Wick will be, and he stands again when the move is over. */
static void throws(struct Beast* b){
  int x;
  int y;
  int dx;
  int dy;
  if (comes(b, THROW_FORMS)){
    lump.state = LUMP_GROWS;
    lump.size = 0;
    lump.turn = 0;
    sound_play(SFX_FREEZE, 200, 200);
    sound_play(SFX_WARN, 220, 256);
  }
  if (lump.state == LUMP_GROWS && wrist(b, &x, &y, &dx, &dy)){
    lump.x = x + dx * span(14) / 256;
    lump.y = y + dy * span(14) / 256;
    lump.size = num_min(lump.size + 256 / (THROW_LEAVES - THROW_FORMS - 8), 256);
    if (b->timer % 3 == 0) spark_add(SPARK_GLINT, lump.x + num_spread(4000), lump.y + num_spread(4000), 0, 0, 12, fire_tone(HUE_CRYOLITE, 5), 1 + SPARK_ADD);
  }
  if (comes(b, THROW_LEAVES) && lump.state == LUMP_GROWS){
    /* To where Wick is, in an arc that takes longer the farther it is; the
     * second of two to where he runs to from there. */
    int ticks = 40 + (num_abs(wick.x - lump.x) >> 11);
    int to_x = num_clamp(wick.x + wick.vx * (tam.again ? ticks : THROW_LEADS), tam.x - (THROW_FAR << 8), tam.x + (THROW_FAR << 8));
    int to_y = wick.y;
    lump.state = LUMP_FLIES;
    lump.size = 256;
    lump.vx = (to_x - lump.x) / ticks;
    lump.vy = (to_y - lump.y) / ticks - LUMP_FALLS * ticks / 2;
    tam.falls_x = to_x;
    tam.falls_y = land_floor(to_x >> 8, to_y >> 8) << 8;
    sound_play(SFX_WHOOSH, 200, 330);
  }
  if (!act_over(tam_throws, paced(b))) return;
  if (once_more()) start(b, TAM_THROWS);
  else stand(b, breather());
}

/* Is somebody at this height above the hand that goes along the floor? */
static int over_hand(int y){ return tam.floor - y > SWEEP_OVER << 8; }

/* A tick of his sweep: after the warning his hand goes along the floor, harms
 * Wick once, and takes blocks and loose snow with it. */
static void sweeps(struct Beast* b){
  int t = paced(b);
  int x;
  int y;
  int dx;
  int dy;
  if (comes(b, 8)) sound_play(SFX_WARN, 220, 220);
  if (comes(b, SWEEP_FROM)) sound_play(SFX_WHOOSH, 256, 200);
  if (t >= SWEEP_FROM && t <= SWEEP_TO && wrist(b, &x, &y, &dx, &dy)){
    x += dx * span(PALM) / 256;
    y += dy * span(PALM) / 256;
    if (!tam.swept && !over_hand(wick.y) && beast_strike(x, y, SWEEP_ROUND << 8, harm(SWEEP_HARM))) tam.swept = 1;
    /* What lies in its way goes with it. */
    crumble_at(x >> 8, y >> 8, 14);
    scene_edit(EDIT_SWEEP, x >> 8, y >> 8, 18, tam.side * 4, -1);
    spark_burst(SPARK_DUST, x, y + (8 << 8), 5, 700, tam.side * 800, -350, 34, skin_tone[C_RIME + 2], 2);
    spark_burst(SPARK_FLAKE, x, y + (8 << 8), 3, 500, tam.side * 500, -500, 40, skin_tone[C_RIME + 1], 1);
  }
  if (!act_over(tam_sweeps, t)) return;
  if (once_more()) start(b, TAM_SWEEPS);
  else stand(b, breather());
}

#define BREATH_NEAR 5                /* cells from the middle of the stream that it is wide at his mouth, */
#define BREATH_SPREADS 20            /* and so many more where it ends */
#define BREATH_GROWS 9               /* ticks until it has reached its end */
#define BREATH_SPECKS 180            /* points of light it is drawn with */
#define BREATH_COLD 26               /* what a tick in it adds to the cold in Wick */
#define BREATH_DRAINS 6              /* and takes from its flame, sixteenths */

/* He draws breath, and blows it at a brazier: that goes out and is left under
 * ice, and whoever stands in the stream freezes through. A hard blow before it
 * has come to that chokes him (chokes). */
static void breathes(struct Beast* b){
  int t = paced(b);
  int mx;
  int my;
  mouth(b, &mx, &my);
  if (t < BREATH_IN){
    /* The air of the hall goes into him, and the flames lean his way. */
    tam.nod = -num_min(t * 2, 44);
    sound_loop(LOOP_WIND, 110 + t * 2);
    if (t > 12) tells(TOLD_BREATH, "When he draws breath, a lance stops him.");
    for (int i = 0; i < rime_braziers(); i++){
      int x;
      int y;
      if (!in_hall(i) || !rime_brazier_lit(i) || (i != tam.blows_at && t % 3)) continue;
      rime_brazier_place(i, &x, &y);
      spark_add(SPARK_GLINT, x + num_spread(2000), y - num_random(3000), (mx - x) / 9, (my - y) / 9, 20, fire_tone(HUE_CARBON, 4 + num_random(3)), 1 + SPARK_ADD);
    }
    return;
  }
  t -= BREATH_IN;
  if (t < BREATH_TURNS){
    tam.nod = -44 + t * 44 / BREATH_TURNS;
    return;
  }
  t -= BREATH_TURNS;
  if (t >= BREATH_OUT){
    if (t >= BREATH_OUT + BREATH_UP) stand(b, breather());
    return;
  }
  tam.nod = num_sin(t * 40) >> 8;
  if (comes(b, BREATH_IN + BREATH_TURNS)) sound_play(SFX_WHOOSH, 256, 110);
  sound_loop(LOOP_WIND, 256);
  int ax = (tam.blow_x - mx) >> 8;
  int ay = (tam.blow_y - my) >> 8;
  int length = num_max(num_length(ax, ay), 1);
  if (t & 1){
    int v = (length << 8) / 22;
    spark_add(SPARK_DUST, mx, my, ax * v / length + num_spread(300), ay * v / length + num_spread(300), 22 + num_random(12), skin_tone[C_RIME + 2], 2);
  }
  if (t == BREATH_PUTS_OUT || (t > BREATH_PUTS_OUT && rime_brazier_lit(tam.blows_at))) rime_brazier_freeze(tam.blows_at);
  /* Is Wick in the stream? It gets wider towards its end. */
  int wx = (wick.x - mx) >> 8;
  int wy = (wick.y - my) >> 8;
  int along = num_clamp((wx * ax + wy * ay) * 256 / (length * length), 0, 256);
  int off = num_length(wx - ax * along / 256, wy - ay * along / 256);
  if (off > BREATH_NEAR + BREATH_SPREADS * along / 256 || play.died) return;
  rime_chill(BREATH_COLD);
  flame_drinks(BREATH_DRAINS);
  if (wick.mode != HERO_HOLDS) wick.vx += ax * 40 / length;
  if (t % 5 == 0) spark_add(SPARK_GLINT, wick.x + num_spread(1500), wick.y + num_spread(1500), 0, 0, 14, fire_tone(HUE_CRYOLITE, 5), 1 + SPARK_ADD);
}

/* He sits as he has sat for years, until light or a blow gets through to him:
 * then the ice on his head trembles, and bursts. */
static void sits(struct Beast* b){
  if (!tam.stirs && (!both_dark() || tam.woken || b->timer > FROZEN_MOST)) tam.stirs = 1;
  if (!tam.stirs) return;
  if (tam.stirs == 1){
    tam.cries = CRY_LASTS;
    sound_play(TAM_CRY, 256, 256);
  }
  tam.stirs++;
  int x = tam.x + span(CROWN_X);
  int y = tam.y + span(CROWN_Y - 12);
  if (tam.stirs % 9 == 2){
    sound_play(SFX_ICE, 130 + tam.stirs * 2, 260 + tam.stirs * 3);
    spark_burst(SPARK_SPARK, x, y, 3, 500, 0, -100, 20, skin_tone[C_RIME + 2], 1);
  }
  if (tam.stirs < STIR_TICKS) return;
  tam.crown = 0;
  game_shake(1100);
  sound_play(SFX_GLASS, 256, 190);
  shards(x, y, 32, 1300);
  beast_go(b, TAM_WAKES);
}

/* What has melted of his ice grows back, `out` points of every slab at a time,
 * from the braziers that are dark: the cold can be seen to come over from there. */
static void regrows(struct Beast* b, int out){
  int any = 0;
  for (int i = 0; i < SLABS; i++){
    struct Slab* s = &tam.slab[i];
    if (!s->left || !s->melted || s->heat) continue;
    any = 1;
    if (b->age % (game_bites() ? REGROW_EVERY : REGROW_MILD) == 0){
      int back = num_min(s->melted, out);
      s->melted -= back;
      tam.wasted += back;
    }
    int from = num_random(rime_braziers());
    if (b->age % 3 || !in_hall(from) || rime_brazier_lit(from)) continue;
    int x;
    int y;
    int part = num_random(224);
    rime_brazier_place(from, &x, &y);
    int dx = s->x - x;
    int dy = s->y - y;
    spark_add(SPARK_GLINT, x + dx / 256 * part + num_spread(1500), y + dy / 256 * part + num_spread(1500), dx / 40, dy / 40, 26, fire_tone(HUE_CRYOLITE, 5 + num_random(2)), 1 + SPARK_ADD);
  }
  b->life = total();
  if (!any) return;
  if (b->age % 50 == 0) sound_play(SFX_FREEZE, 90, 330);
  tells(TOLD_DARK, "What melts grows back while a brazier is dark. What a lance breaks off does not.");
}

/* Over the half of the hall whose brazier is dark the ceiling freezes: again and
 * again an icicle grows there, trembles and falls, every other one where Wick
 * is. Where it burns there are none but those that he shakes loose. */
#define FREEZES_EVERY 70             /* ticks between two of them, for each half */
#define FREEZES_NEAR 56              /* cells from his middle where they begin, */
#define FREEZES_WIDE 130             /* and how far beyond that they come down */
#define FREEZES_WAIT 50              /* ticks one trembles */
static void ceiling(struct Beast* b){
  if (b->state == TAM_FROZEN || b->state == TAM_WAKES || b->state == TAM_HURT || b->state == TAM_LOOKS) return;
  for (int i = 0; i < rime_braziers(); i++){
    int x;
    int y;
    if ((b->age + i * FREEZES_EVERY / 2) % FREEZES_EVERY || !in_hall(i) || rime_brazier_lit(i)) continue;
    rime_brazier_place(i, &x, &y);
    int side = x < tam.x ? -1 : 1;
    int far = (wick.x - tam.x) * side >> 8;
    if (far < FREEZES_NEAR || far > FREEZES_NEAR + FREEZES_WIDE || num_random(2)) far = FREEZES_NEAR + num_random(FREEZES_WIDE);
    rime_icicle((tam.x >> 8) + side * far, (tam.floor >> 8) - 70, FREEZES_WAIT);
  }
}

/* The air right beside him bites, whatever burns. A brazier that is dark lets
 * the cold into the hall, from its side of the picture, and his ice grow back;
 * while both burn it is as warm in there as in any room. */
#define AURA 58                      /* cells to either side of his middle, as far as his boots, */
#define AURA_HIGH 130                /* and up from the floor */
#define AURA_COLD 9
#define AURA_GRACE 50                /* ticks before it takes from the flame, a sixteenth a tick */
static void chills(struct Beast* b){
  int out = 0;
  int sides = 0;
  for (int i = 0; i < rime_braziers(); i++){
    int x;
    int y;
    if (!in_hall(i) || rime_brazier_lit(i)) continue;
    rime_brazier_place(i, &x, &y);
    out++;
    sides |= x < tam.x ? 1 : 2;
  }
  int dx = num_abs(wick.x - tam.x) >> 8;
  int up = (tam.floor - wick.y) >> 8;
  if (dx < AURA && up < AURA_HIGH && !play.died){
    rime_chill(AURA_COLD);
    sides = 3;
    tam.close = num_min(tam.close + 1, AURA_GRACE + 1);
    if (tam.close > AURA_GRACE) flame_drinks(1);
  } else tam.close = num_max(tam.close - 2, 0);
  if (b->state != TAM_FROZEN){
    rime_draught(out);
    if (sides) rime_frost_from(sides);
  }
  if (play.time % 11 == 0){
    struct Slab* s = &tam.slab[num_random(SLABS)];
    if (s->left) spark_add(SPARK_FLAKE, s->x + num_spread(5000), s->y + num_spread(4000), num_spread(40), 50 + num_random(60), 90, skin_tone[C_RIME + 2], 1);
  }
  if (b->state != TAM_FROZEN && out) regrows(b, out);
  if (out) ceiling(b);
}

/* The end: no blow, but a fire between his hands for long enough. Pale fire
 * does not count. On one of his mittens counts as well: the place is a box
 * around both of them as tam-warms paints them. */
#define WARM_WIDE 56                 /* cells to either side of the place between his mittens, */
#define WARM_OVER 50                 /* above it */
#define WARM_UNDER 14                /* and below */
#define WARM_FULL 300                /* ticks of it that he needs */
#define WARM_CALLS 720               /* ticks after which it is said what he does, to whoever has not come to him */
#define WARM_PALE 100                /* ticks of pale fire between his hands from one time that the salt he wants shows to the next */
#define WARM_X 0                     /* that place, painted pixels from his */
#define WARM_Y 60
static void holds(struct Beast* b){
  int x = tam.x + span(WARM_X);
  int y = tam.y + span(WARM_Y);
  int dx = (wick.x - x) >> 8;
  int dy = (wick.y - y) >> 8;
  int near = num_abs(dx) < WARM_WIDE && dy > -WARM_OVER && dy < WARM_UNDER && !play.died && !play.ember;
  rime_warms();
  if (near && saved.hue == HUE_CRYOLITE){
    /* He shivers, and draws his head in. */
    near = 0;
    tam.jolt = b->timer / 3 % 2 * 3;
    if (b->timer % 10 == 0) spark_add(SPARK_GLINT, x + num_spread(5000), y + num_spread(3000), 0, 0, 18, fire_tone(HUE_CRYOLITE, 5), 1 + SPARK_ADD);
    if (++tam.pale % WARM_PALE == 0) game_wants(HUE_CARBON);
  }
  if (!near && !tam.warmth && b->timer > WARM_CALLS && !(tam.told & TOLD_HANDS)){
    tam.told |= TOLD_HANDS;
    game_story("He holds out his hands.");
  }
  if (near){
    /* Ilse's tag makes fires warm twice as fast: also Wick's own for him. */
    int twice = WORN(TALLY_ILSE);
    if (twice) game_tag(TALLY_ILSE);
    tam.warmth = num_min(tam.warmth + (twice ? 2 : 1), WARM_FULL);
    sound_loop(LOOP_FIRE, 90 + tam.warmth / 2);
    if (b->timer % 4 == 0) spark_fire(SPARK_EMBER, wick.x + num_spread(1500), wick.y - 800, 1, 260, 0, -300, saved.hue);
    /* What was frozen in his coat runs down. */
    if (b->timer % 7 == 0) spark_add(SPARK_DUST, tam.x + num_spread(span(50)), tam.y - span(num_random(80)), 0, 200, 50, skin_tone[C_RIME + 1], 1);
  } else if (tam.warmth > 0 && b->timer % 3 == 0) tam.warmth--;
  if (tam.warmth >= WARM_FULL && b->timer % act_length(tam_warms) == WARM_NEAR) beast_go(b, TAM_SLEEPS);
}

/* He sits down, and sleeps. Nothing dies here, and from now on he is part of the
 * hall. For the game the fight is over as it is for every boss, in the same
 * order as when one dies (beast.c): the gates open, then the game is told, which
 * takes the time of the fight, keeps Wick safe for a while and saves. The stratum
 * has a quiet end (strata.h), so nothing bursts and the words are said here. */
#define SLEEP_SITS 80                /* tam-sleeps: he has sat down, */
#define SLEEP_LIGHTS 26              /* and one after the other the fires of his hall come back by themselves */
#define SLEEP_STAYS 40               /* ticks from the end of the move until all is over */
static void sleeps(struct Beast* b){
  int since = b->timer - SLEEP_SITS;
  rime_warms();
  if (since == 0){
    sound_play(SFX_LAND, 200, 120);
    spark_burst(SPARK_DUST, tam.x, tam.floor - 512, 14, 600, 0, -100, 40, skin_mix(150, 150, 160, 0), 2);
  }
  for (int i = 0; i < rime_braziers(); i++) if (in_hall(i) && !rime_brazier_lit(i) && since > 0 && since % SLEEP_LIGHTS == 0){
    rime_brazier_light(i);
    break;
  }
  if (b->timer < act_length(tam_sleeps) + SLEEP_STAYS) return;
  game_note(word_boss_end[play.stratum]);
  b->kind = NULL;
  thing_boss_dies();
  game_boss_dies();
}

/* The map's lines "goal-11", one after the other: what Marl says to whoever asks
 * on the map how it goes on in his hall. */
#define ADVICE_ICE 0
#define ADVICE_DARK 1
#define ADVICE_HANDS 2
#define ADVICE_STONE 3
/* From now on it is this one, until another is true. */
static void advises(int which){ draught_stays(land_says("goal-11", which)); }

/* A tick of him in a fight: what happens to his ice and around him first, then
 * the state he is in, from frozen through his moves to kneeling, holding out
 * his hands and sleep. */
static void tam_think(struct Beast* b){
  /* The shaft has another life for him than the story, and says so when he has come. */
  if (b->most != tam.most) freezes(b);
  settle(b);
  if (!b->kind) return;
  tam.idle += 65536 / tam.pace;
  if (tam.cries) tam.cries--;
  if (tam.jolt) tam.jolt--;
  steam_rises();
  find_trunk(b);
  if (b->state != TAM_FROZEN) advises(tam.phase >= SLABS ? ADVICE_HANDS : both_dark() ? ADVICE_DARK : ADVICE_ICE);
  for (int i = 0; i < SLABS; i++) if (tam.slab[i].flash) tam.slab[i].flash--;
  tam.fed += rime_fed();
  if (tam.phase < SLABS) gives(b);
  if (tam.phase < SLABS) chills(b);
  if (b->state == TAM_FROZEN) sits(b);
  else if (b->state == TAM_WAKES){
    if (b->timer == WAKE_PUSHES){
      /* What he was frozen into gives way under him; his groan is in the air. */
      game_shake(700);
      sound_play(SFX_ICE, 256, 130);
    }
    if (act_over(tam_wakes, b->timer)) stand(b, 40);
  } else if (b->state == TAM_STANDS){
    tam.bowed = num_toward(tam.bowed, tam.phase == SLABS - 1 ? 26 : 0, 2);
    if (b->timer >= tam.pause) choose(b);
  } else if (b->state == TAM_TURNS){
    if (b->timer == TURN_TICKS / 2) tam.side = -tam.side;
    if (b->timer >= TURN_TICKS) start(b, tam.next);
  } else if (b->state == TAM_SLAMS) slams(b);
  else if (b->state == TAM_RAISES) raises(b);
  else if (b->state == TAM_LOWERS){
    tam.bowed = num_toward(tam.bowed, 60, 2);
    if (b->timer >= LOWERS_TICKS) stand(b, breather());
  } else if (b->state == TAM_THROWS) throws(b);
  else if (b->state == TAM_SWEEPS) sweeps(b);
  else if (b->state == TAM_BREATHES) breathes(b);
  else if (b->state == TAM_HURT){
    if (b->timer >= act_length(tam_hurt)){
      if (tam.phase == SLABS - 1 && !tam.looked) beast_go(b, TAM_LOOKS);
      else stand(b, 24);
    }
  } else if (b->state == TAM_LOOKS){
    /* One slab is left. He looks at his hands for a while, once, and is slower after. */
    tam.looked = 1;
    tam.bowed = num_toward(tam.bowed, 76, 3);
    if (b->timer >= LOOK_TICKS) stand(b, 30);
  } else if (b->state == TAM_KNEELS){
    rime_warms();
    tam.bowed = num_toward(tam.bowed, 0, 3);
    if (act_over(tam_kneels, b->timer)) beast_go(b, TAM_HOLDS);
  } else if (b->state == TAM_HOLDS) holds(b);
  else if (b->state == TAM_SLEEPS) sleeps(b);
  tam.cool = play.form_cool;
  if (b->kind) aim(b);
}

/* ---- Drawing ---- */

/* The colder he is the bluer; at the end the fire gives him back his colour. */
static unsigned tint(struct Beast* b){
  if (tam.phase >= SLABS){
    int warm = b->state == TAM_SLEEPS ? 9 : tam.warmth * 9 / WARM_FULL;
    return TONE(warm, warm / 3, 0) << 2;
  }
  int cold = b->state == TAM_FROZEN ? 4 : SLABS - tam.phase;
  return TONE(0, cold, cold * 3) << 2;
}

/* A slab where his trunk carries it just now: smaller with every piece that has
 * gone, trembling when the next is nearly through, and red with the heat that
 * works in it. */
static void draw_slab(int which, int wide, int mirror){
  struct Slab* s = &tam.slab[which];
  if (!s->left) return;
  int x;
  int y;
  int at = painted(which);
  on_trunk(slab_x[at], slab_y[at], &x, &y);
  x = tam.x + (x - tam.x) * wide / 256;
  int size = TAM_SIZE * slab_size(which) / 256;
  int heat = num_min(s->heat * 12 / tam.piece, 12);
  if (heat || (s->melted + s->heat) * 4 > tam.piece * 3) x += num_sin(play.time * 230 + which * 300) >> 5;
  skin_open();
  if (heat) skin_tint = TONE(heat, heat / 3, 0) << 2;
  skin_part(which == SLAB_CHEST ? part_slab_b : part_slab_a, x, y, tam.lean, which == SLAB_CHEST ? mirror : which == SLAB_LEFT, size * wide >> 8, size);
  skin_close(s->flash);
  if (heat) fire_lamp(s->x, s->y, 8 + heat, HUE_STRONTIUM, 200 + heat * 30);
}

/* A piece that comes down. */
static void draw_chunk(struct Chunk* c){
  int up = 14 * CHUNK_SIZE;
  skin_open();
  skin_part(part_crown, c->x - (up * (num_sin(c->turn) >> 4) >> 8), c->y + (up * (num_cos(c->turn) >> 4) >> 8), c->turn, 0, CHUNK_SIZE, CHUNK_SIZE);
  skin_close(3);
}

/* Pale light on the floor where something is about to come down: his fists, his
 * hand on its way along it, and the block in the air. */
static void draw_marks(struct Beast* b){
  int t = paced(b);
  int comes_in = fists_land(b);
  if (comes_in >= 0 && comes_in < SLAM_LANDS - SLAM_SHOWS)
    for (int side = -1; side <= 1; side += 2) fire_lamp(fist_x(side), tam.floor - (5 << 8), 18 - comes_in / 4, HUE_CRYOLITE, 800 - comes_in * 16);
  if (b->state == TAM_SWEEPS && t < SWEEP_TO)
    for (int i = 1; i <= 3; i++) fire_lamp(tam.x + tam.side * ((10 + i * 36) << 8), tam.floor - (5 << 8), 8, HUE_CRYOLITE, 120 + t * 12);
  if (lump.state == LUMP_FLIES) fire_lamp(tam.falls_x, tam.falls_y - (5 << 8), 13, HUE_CRYOLITE, 640);
}

/* The block in his fist or in the air, with a pale light of its own. It shines
 * brighter than the ice on him, or it would not be seen when it comes past that:
 * he throws to where Wick is, also when that is behind him. */
#define LUMP_SHINES 12               /* of 15 */
static void draw_lump(void){
  if (lump.state == LUMP_NONE) return;
  int size = TAM_SIZE * lump.size / 256 * 3 / 4;
  /* The painted piece turns around its middle, which is above its joint. */
  int up = 14 * size;
  skin_open();
  skin_part(part_crown, lump.x - (up * (num_sin(lump.turn) >> 4) >> 8), lump.y + (up * (num_cos(lump.turn) >> 4) >> 8), lump.turn, 0, size, size);
  skin_close(LUMP_SHINES * lump.size / 256);
  fire_lamp(lump.x, lump.y, 9, HUE_CRYOLITE, 500);
}

/* A row of spikes that lean the way it runs, the tallest behind its front. */
static void draw_ridge(struct Ridge* r){
  skin_open();
  for (int i = 0; i < RIDGE_SPIKES; i++){
    int tall = spike_tall[i];
    if (r->age < 5) tall = tall * (r->age + 1) / 6;
    skin_part(part_spike, r->x - r->way * i * (6 << 8), (r->y << 8) + 512, TURN / 2 + r->way * (i * 10 - 24), i & 1, 300, tall);
  }
  skin_close(4);
  /* Those that end between his feet do not get far enough for a light of their own. */
  if ((r->until - r->x) * r->way > 0 && num_abs(r->until - tam.x) > span(SLAM_REACH)) fire_lamp(r->x, (r->y - 8) << 8, 8, HUE_CRYOLITE, 460);
}

/* His breath: points of light that stream along it and spread, each on its own
 * line. While he draws it in they come from the fire that it is for, warm where
 * they leave that and pale before they are at his mouth, and the cold that
 * gathers there shines brighter and brighter: that is the moment to strike.
 * When he blows they are all pale and fly the other way. */
#define BREATH_DRAWN 110             /* points of light while he draws it in */
static void draw_breath(struct Beast* b){
  int t = paced(b);
  if (b->state != TAM_BREATHES || t >= BREATH_IN + BREATH_TURNS + BREATH_OUT) return;
  int in = t < BREATH_IN;
  int mx;
  int my;
  mouth(b, &mx, &my);
  if (t < BREATH_IN + BREATH_TURNS){
    int much = num_min(t, BREATH_IN);
    fire_lamp(mx, my, 6 + much / 4, HUE_CRYOLITE, 200 + much * 14);
  }
  if (!in && t < BREATH_IN + BREATH_TURNS) return;
  int ax = (tam.blow_x - mx) >> 8;
  int ay = (tam.blow_y - my) >> 8;
  int length = num_max(num_length(ax, ay), 1);
  int since = in ? t : t - BREATH_IN - BREATH_TURNS;
  int reach = in ? 256 : num_min(since * 256 / BREATH_GROWS, 256);
  int count = in ? num_min(BREATH_DRAWN * t / 24, BREATH_DRAWN) : BREATH_SPECKS;
  for (int i = 0; i < count; i++){
    unsigned roll = (unsigned)i * 2654435761u;
    int along = (int)(roll >> 24) + (in ? -1 : 1) * b->timer * (10 + (int)(roll >> 20 & 7));
    along &= 255;
    if (along > reach) continue;
    int aside = ((int)(roll >> 8 & 511) - 256) * (BREATH_NEAR + BREATH_SPREADS * along / 256) + (num_sin(b->timer * 40 + i * 97) >> 4);
    int x = mx + (ax * along + (-ay * aside / length)) ;
    int y = my + (ay * along + (ax * aside / length));
    unsigned tone = in ? along > 110 ? fire_tone(HUE_CARBON, 2 + (i & 1)) : fire_tone(HUE_CRYOLITE, 4 + (i & 3)) : shade_dimmed(fire_tone(HUE_CRYOLITE, 4 + (i & 3)), along * 10 / 256);
    scene_speck(x, y, (in ? 1 + (i & 1) : 1 + (along + (i & 127)) / 128) + SPARK_ADD, tone);
  }
  if (in) return;
  fire_lamp(mx + (tam.blow_x - mx) / 3, my + (tam.blow_y - my) / 3, 14, HUE_CRYOLITE, 520);
  fire_lamp(mx + (tam.blow_x - mx) * 2 / 3, my + (tam.blow_y - my) * 2 / 3, 16, HUE_CRYOLITE, 520);
}

/* He as the framework draws him in a fight, and as rime_tam_draw draws the one
 * who sits frozen before it: his painted move in the tint of how cold he is,
 * then the ice on him, what he has thrown and raised, and his light. */
static void tam_draw(struct Beast* b){
  int time;
  int move = showing(b, &time);
  int wide = wide_now(b);
  int mirror = tam.side < 0;
  int stands = b->state == TAM_STANDS || b->state == TAM_TURNS || b->state == TAM_LOOKS;
  int turned = tam.nod + tam.bowed - tam.jolt * JOLT_BACK;
  skin_open();
  skin_tint = tint(b);
  if (turned) act_turn(part_head, turned);
  if (stands && b->age % 170 < 6) act_swap(part_head, part_blink);
  if (wide != 256) act_squash(wide, 256);
  act_draw(move, time, tam.x, tam.y, 0, mirror, TAM_SIZE);
  skin_close(0);
  if (tam.crown){
    int shake = tam.stirs ? num_sin(tam.stirs * 260) * tam.stirs >> 14 : 0;
    skin_open();
    skin_part(part_crown, tam.x + span(mirror ? -CROWN_X : CROWN_X), tam.y + span(CROWN_Y), shake, mirror, TAM_SIZE, TAM_SIZE);
    skin_close(tam.stirs ? 3 : 0);
  }
  for (int i = 0; i < SLABS; i++) draw_slab(i, wide, mirror);
  draw_steam();
  for (int i = 0; i < CHUNKS; i++) if (chunks[i].x) draw_chunk(&chunks[i]);
  draw_lump();
  draw_marks(b);
  for (int i = 0; i < RIDGES; i++) if (ridges[i].way) draw_ridge(&ridges[i]);
  /* His ice has a light of its own; at the end it is the fire's. */
  int px;
  int py;
  on_trunk(0, -44, &px, &py);
  if (tam.phase < SLABS) fire_lamp(px, py, 24, HUE_CRYOLITE, 260 + (SLABS - tam.phase) * 110);
  else if (tam.warmth || b->state == TAM_SLEEPS){
    int warmth = b->state == TAM_SLEEPS ? WARM_FULL : tam.warmth;
    fire_lamp(tam.x + span(WARM_X), tam.y + span(WARM_Y - 10), 14 + warmth * 22 / WARM_FULL, HUE_CARBON, 400 + warmth * 3);
  }
  draw_breath(b);
}

/* ---- Around him ---- */

static int ridge_rang;               /* play.time when a ridge last crackled */

/* It follows the ground over small steps. A wall ends it, and so does a block of
 * ice, which breaks. */
static void tick_ridge(struct Ridge* r){
  r->x += r->way * RIDGE_SPEED;
  r->age++;
  int x = r->x >> 8;
  int y = r->y - RIDGE_STEP;
  int stopped = IS_FIRM(CELL_MAT(world_at(x, y)));
  while (!stopped && y < r->y + RIDGE_STEP && !IS_FIRM(CELL_MAT(world_at(x, y)))) y++;
  if (y >= r->y + RIDGE_STEP) stopped = 1;
  for (int i = 0; i < BLOCKS; i++) if (blocks[i].x && num_abs(blocks[i].x - x) < BLOCK_ROUND + 2 && num_abs(blocks[i].y - r->y) < BLOCK_ROUND * 2) stopped = 1;
  if ((r->x - r->until) * r->way > 0 || r->age > RIDGE_LASTS){
    r->way = 0;
    return;
  }
  if (stopped){
    r->way = 0;
    crumble_at(x, r->y - 5, 4);
    if (ridge_rang != play.time) sound_play(SFX_ICE, 200, 240);
    ridge_rang = play.time;
    spark_burst(SPARK_SPARK, r->x, (r->y - 6) << 8, 10, 900, 0, -400, 26, skin_tone[C_RIME + 2], 1);
    return;
  }
  r->y = y;
  /* Those that set out together crackle as one: the same sound begun twice in
   * a tick is only twice as loud. */
  if (r->age % 5 == 0 && ridge_rang != play.time){
    ridge_rang = play.time;
    sound_play(SFX_ICE, 110, 300 + r->age * 3);
  }
  spark_add(SPARK_SPARK, r->x, (y - 3) << 8, -r->way * 200 + num_spread(260), -400 - num_random(500), 22, skin_tone[C_RIME + 2], 1);
  int dx = num_abs((wick.x >> 8) - x);
  int up = y - (wick.y >> 8);
  if (dx < RIDGE_WIDE && up >= 0 && up < RIDGE_HIGH) flame_hurt(harm(RIDGE_HARM), r->x, y << 8);
}

/* ---- What a player can see coming ---- */

#define WICK_ROUND 700               /* Wick as beast_strike counts him, 1/256 cells */
#define CEILING_SETTLES 150          /* ticks after his fists came down in which icicles fall */

/* Are two places that lie so far apart (1/256 cells) within r of each other? */
static int within(int dx, int dy, int r){
  if (num_abs(dx) > r || num_abs(dy) > r) return 0;
  return (dx >> 4) * (dx >> 4) + (dy >> 4) * (dy >> 4) <= (r >> 4) * (r >> 4);
}

int rime_tam_shows(int what){
  struct Beast* b = thing_boss >= 0 ? &beasts[thing_boss] : NULL;
  if (!b || !b->kind || b->kind->think != tam_think) return 0;
  int t = paced(b);
  if (what == TAM_FISTS) return fists_land(b) >= 0 ? num_max(b->timer, 1) : 0;
  if (what == TAM_HAND) return b->state == TAM_SWEEPS && t <= SWEEP_TO ? num_max(b->timer, 1) : 0;
  if (what == TAM_BREATH) return b->state == TAM_BREATHES && t < BREATH_IN + BREATH_TURNS + BREATH_OUT ? num_max(b->timer, 1) : 0;
  if (what == TAM_BLOCK) return lump.state == LUMP_FLIES ? num_abs(lump.turn / 21) + 1 : 0;
  if (what == TAM_ICICLES) return tam.landed && play.time - tam.landed < CEILING_SETTLES ? play.time - tam.landed + 1 : 0;
  return ridges[what - TAM_RIDGES].way ? ridges[what - TAM_RIDGES].age + 1 : 0;
}

/* What a ridge does at a place, `t` ticks after its front was at from_x: it runs over what lies on the floor. */
static int ridge_danger(int from_x, int way, int until, int t, int x, int y){
  int at = from_x + way * RIDGE_SPEED * t;
  if (t < 0 || (at - until) * way > 0 || num_abs(at - x) >= RIDGE_WIDE << 8) return 0;
  int ground = (tam.floor >> 8) - RIDGE_STEP;
  while (ground < tam.floor >> 8 && !IS_FIRM(CELL_MAT(world_at(at >> 8, ground)))) ground++;
  return (ground << 8) - y < RIDGE_HIGH << 8 ? harm(RIDGE_HARM) : 0;
}

int rime_tam_danger(int what, int x, int y, int ticks){
  struct Beast* b = thing_boss >= 0 ? &beasts[thing_boss] : NULL;
  if (what == TAM_ICICLES) return rime_icicle_danger(x, y, ticks);
  if (!b || !b->kind || !rime_tam_shows(what)) return 0;
  int t = paced(b);
  if (what == TAM_FISTS){
    int since = ticks - fists_land(b);
    if (since < 0) return 0;
    int points = 0;
    for (int side = -1; side <= 1; side += 2){
      int at = tam.x + side * span(SLAM_REACH);
      if (since == 0 && within(x - at, y - tam.floor + (12 << 8), (FIST_ROUND << 8) + WICK_ROUND)) points = harm(FIST_HARM);
      points = num_max(points, ridge_danger(at + side * (16 << 8), side, tam.x + side * (HALL_WIDE << 8), since, x, y));
      points = num_max(points, ridge_danger(at - side * (16 << 8), -side, tam.x + side * (8 << 8), since, x, y));
    }
    return points;
  }
  if (what == TAM_HAND){
    int at = t + ticks * 256 / tam.pace;
    int hx;
    int hy;
    int dx;
    int dy;
    if (at < SWEEP_FROM || at > SWEEP_TO || tam.swept || over_hand(y) || !wrist_at(tam_sweeps, at, &hx, &hy, &dx, &dy)) return 0;
    return within(x - hx - dx * span(PALM) / 256, y - hy - dy * span(PALM) / 256, (SWEEP_ROUND << 8) + WICK_ROUND) ? harm(SWEEP_HARM) : 0;
  }
  if (what == TAM_BREATH){
    int from = BREATH_IN + BREATH_TURNS;
    if (ticks < still_takes(from - t) || ticks > still_takes(from + BREATH_OUT - t)) return 0;
    int mx;
    int my;
    mouth(b, &mx, &my);
    int ax = (tam.blow_x - mx) >> 8;
    int ay = (tam.blow_y - my) >> 8;
    int length = num_max(num_length(ax, ay), 1);
    int wx = (x - mx) >> 8;
    int wy = (y - my) >> 8;
    int along = num_clamp((wx * ax + wy * ay) * 256 / (length * length), 0, 256);
    return num_length(wx - ax * along / 256, wy - ay * along / 256) <= BREATH_NEAR + BREATH_SPREADS * along / 256;
  }
  if (what == TAM_BLOCK){
    int bx = lump.x + lump.vx * ticks;
    int by = lump.y + lump.vy * ticks + LUMP_FALLS * ticks * (ticks + 1) / 2;
    if (by > tam.floor + (LUMP_ROUND << 8)) return 0;
    /* Where it bursts it reaches a little farther. */
    int r = (by > tam.floor - (LUMP_ROUND + 9 << 8) ? LUMP_ROUND + 6 : LUMP_ROUND) * 256 + WICK_ROUND;
    return within(x - bx, y - by, r) ? harm(LUMP_HARM) : 0;
  }
  struct Ridge* r = &ridges[what - TAM_RIDGES];
  return ridge_danger(r->x, r->way, r->until, ticks, x, y);
}

/* ---- Before the fight and after it ---- */

/* Where he sits before the fight and sleeps when all is over, in cells: the
 * place of the map's boss. */
static int seat_x;                   /* 0: this map has no Tam */
static int seat_floor;

/* Until the fight begins there is no creature in the hall. He sits in his ice
 * as he has for years, drawn by the same code from a creature that is in no
 * list: nothing can strike it, and nothing wakes it. */
static struct Beast statue;

/* The lamplighter's walk runs over the ceiling of his hall, the map's arena,
 * with gratings in its floor. Who goes along it while he still sits below looks
 * down at him: the picture stays on the hall, as it does in a fight. */
#define WALK_HIGH 50                 /* cells above the hall's ceiling that the walk reaches, */
#define WALK_FLOOR 12                /* and its floor is so thick */
#define WALK_IN 24                   /* cells from the hall's ends where the look down begins, on the side Wick comes from, */
#define WALK_END 80                  /* and on the other, where there is something to pick up */
#define LOOK_ABOVE 40                /* cells above the hall's ceiling that the picture shows then */
static int hall_x;                   /* the hall's upper left corner, cells; x 0: the map has none */
static int hall_y;
static int hall_wide;
static int looking;                  /* the picture is held on the hall by the walk */

/* What he has kept warm in his mitten all these years is the map's heart with
 * this signal. */
#define STONE_SIGNAL 60
#define STONE_AFTER 110              /* ticks that he sleeps until it rolls out of there */
#define STONE_STAYS 240              /* and that the landing of the shaft stays shut: time to take it */
static int stone;                    /* its number among the things of the map, or -1 */
static int slept;                    /* ticks */
/* A tick of his sleep with Wick in his hall: after a while his hand opens, but not
 * while the picture is away from it to show the hearth. So it does for somebody who
 * went away before that, or without the stone, and has come back. */
static void lets_go(void){
  if (stone < 0 || game_done(stone)) return;
  advises(ADVICE_STONE);
  if (thing_signal(STONE_SIGNAL)) return;
  deep_stay(STONE_STAYS);
  if (thing_shows() || ++slept < STONE_AFTER) return;
  thing_send(STONE_SIGNAL, 1);
  sound_play(SFX_MOTE, 200, 180);
  spark_fire(SPARK_SPARK, (seat_x << 8) + span(WARM_X), (seat_floor << 8) - span(TAM_FOOT - WARM_Y), 14, 500, 0, -200, HUE_STRONTIUM);
}

/* Does he still sit frozen in his hall, with no fight on? */
static int waits(void){
  return seat_x && thing_boss < 0 && !(saved.lamps[play.stratum] & LIT_BOSS);
}

/* Hold the picture on the hall while Wick is on the walk above it, and let it
 * go again. Wick stays inside what the picture is held on, so the look down
 * ends well before either end of that. */
static void look_down(void){
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  int on = hall_x && waits() && !play.died && x > hall_x + WALK_IN && x < hall_x + hall_wide - WALK_END
    && y > hall_y - WALK_HIGH && y < hall_y - WALK_FLOOR;
  if (on){
    play.arena[0] = hall_x;
    play.arena[1] = hall_y - LOOK_ABOVE;
    play.arena[2] = hall_x + hall_wide;
    play.arena[3] = hall_y - LOOK_ABOVE + SCREEN_H;
  } else if (looking) play.arena[2] = 0;
  looking = on;
}

#define COMPANY_UNDER 44             /* cells below the place between his hands down to which Wick sits with him */
#define COMPANY_EVERY 110            /* ticks for a point of warmth to come back from him, */
#define COMPANY_STILL 90             /* once Wick has sat still for so many */

/* Is the fight over for good, and he asleep in his hall? */
static int asleep(void){
  return seat_x && thing_boss < 0 && (saved.lamps[play.stratum] & LIT_BOSS);
}

/* What goes on in his hall whether or not he fights: ridges, the block in the
 * air, heaps that crumble with age, the look down from the walk, and Wick
 * sitting with him when he sleeps. */
void rime_tam_tick(void){
  for (int i = 0; i < RIDGES; i++) if (ridges[i].way) tick_ridge(&ridges[i]);
  for (int i = 0; i < CHUNKS; i++) if (chunks[i].x) chunk_tick(&chunks[i]);
  if (lump.state == LUMP_FLIES) fly();
  for (int i = 0; i < BLOCKS; i++){
    struct Block* k = &blocks[i];
    if (k->x && ++k->age > BLOCK_LASTS) crumble(k, k->x, k->y + 6);
  }
  look_down();
  if (waits()){
    statue.age++;
    find_trunk(&statue);
  }
  if (!asleep()) return;
  if (num_abs(wick.x - (seat_x << 8)) < HALL_WIDE << 8 && num_abs(wick.y - (seat_floor << 8)) < HALL_HIGH << 8) lets_go();
  /* Wick can sit with him whenever it comes back: what it gave him he gives.
   * With him is wherever its fire warmed him, between his mittens and on them
   * (holds), and on the floor under them: who has warmed him from his side
   * and stays there is not left out. */
  int x = (seat_x << 8) + span(WARM_X);
  int y = (seat_floor << 8) - span(TAM_FOOT - WARM_Y);
  int dy = (wick.y - y) >> 8;
  if (num_abs(wick.x - x) >= WARM_WIDE << 8 || dy <= -WARM_OVER || dy > COMPANY_UNDER || play.died) return;
  rime_warms();
  if (play.still < COMPANY_STILL || play.time % COMPANY_EVERY) return;
  flame_gain(1);
  spark_fire(SPARK_EMBER, x + num_spread(3000), y - (20 << 8), 2, 200, (wick.x - x) / 90, 60, HUE_CARBON);
}

/* Before the fight and after it he is no creature: he sits there in his ice, or
 * asleep, and breathes. */
void rime_tam_draw(void){
  int x = seat_x << 8;
  int y = (seat_floor << 8) - span(TAM_FOOT);
  if (!seat_x || !game_near(x, y, 110)) return;
  if (waits()){
    tam_draw(&statue);
    return;
  }
  if (!asleep()) return;
  int breath = num_sin(play.time * 5) >> 10;
  skin_open();
  skin_tint = TONE(9, 3, 0) << 2;
  act_squash(256, 256 + breath);
  act_draw(tam_sleeps, act_length(tam_sleeps), x, y + breath * 60, 0, 0, TAM_SIZE);
  skin_close(0);
  thing_draw_stones();
  if (play.time % 230 < 12 && play.time % 4 == 0)
    spark_add(SPARK_DUST, x + span(26), y - span(86), 70 + num_random(40), -30 - num_random(30), 40, skin_mix(170, 176, 190, 0), 2);
}

/* What flies and runs through the hall is gone. */
static void calm(void){
  for (int i = 0; i < RIDGES; i++) ridges[i].way = 0;
  for (int i = 0; i < STEAMS; i++) steam[i].age = 0;
  for (int i = 0; i < CHUNKS; i++) chunks[i].x = 0;
  lump.state = LUMP_NONE;
}

static void tam_begin(struct Beast* b);

/* Wick has rested, or wakes up after a fight that was lost: he sits in his ice
 * again, in all that the next fight will find on him. */
void rime_tam_rest(void){
  calm();
  if (looking) play.arena[2] = 0;
  looking = 0;
  if (!seat_x || (saved.lamps[play.stratum] & LIT_BOSS)) return;
  statue.x = seat_x << 8;
  statue.y = (seat_floor - 8) << 8;
  statue.kind = kind_tam;
  statue.most = beast_life(kind_tam);
  statue.life = statue.most;
  deep_came(&statue);
  statue.state = TAM_FROZEN;
  statue.timer = 0;
  tam_begin(&statue);
}

/* A map has been loaded: where he sits and how wide his hall is, if it has him. */
void rime_tam_enter(void){
  int y;
  seat_x = 0;
  hall_x = 0;
  slept = 0;
  statue.age = 0;
  for (int i = 0; i < BLOCKS; i++) blocks[i].x = 0;
  if (thing_find("boss", -1, &seat_x, &y) < 0){
    seat_x = 0;
    rime_tam_rest();
    return;
  }
  while (y < world->height && !IS_FIRM(CELL_MAT(world_at(seat_x, y)))) y++;
  seat_floor = y;
  int unused;
  /* Whoever fights him once more does it for the fight, not for the stone. */
  stone = rival_on ? -1 : thing_find("heart", STONE_SIGNAL, &unused, &unused);
  int arena = thing_find("arena", -1, &hall_x, &hall_y);
  if (arena < 0) hall_x = 0;
  else hall_wide = land->thing[arena].value << TILE_SHIFT;
  rime_tam_rest();
}

/* He appears when Wick comes into his hall: where the map says, on the floor
 * below that. What an earlier fight left lying is cleared away. */
static void tam_begin(struct Beast* b){
  int y = b->y >> 8;
  int* p = (int*)&tam;
  while (y < world->height && !IS_FIRM(CELL_MAT(world_at(b->x >> 8, y)))) y++;
  for (int i = 0; i < (int)sizeof(struct Tam) / 4; i++) p[i] = 0;
  tam.x = b->x;
  tam.floor = y << 8;
  tam.y = tam.floor - span(TAM_FOOT);
  tam.side = 1;
  tam.pace = paces[0];
  tam.crown = 1;
  tam.blows_at = -1;
  freezes(b);
  for (int i = 0; i < BLOCKS; i++) crumble(&blocks[i], blocks[i].x, blocks[i].y + 6);
  calm();
  thing_send(BARE_SIGNAL, 0);
  /* He goes on breathing where the picture of him left off. */
  if (b != &statue){
    b->age = statue.age;
    play.rim = GATES_SHOWN;
  }
  find_trunk(b);
  aim(b);
}

/* Only a test script's `kill` gets here: he is asleep at once, and the words
 * are said as when he has sat down. */
static void tam_dies(struct Beast* b){
  calm();
  game_note(word_boss_end[play.stratum]);
}

/* His painted parts and moves. */
void rime_tam_dress(void){
  part_body = skin_figure("tam-body");
  part_head = skin_figure("tam-head");
  part_blink = skin_figure("tam-blink");
  part_hand = skin_figure("tam-hand");
  part_fist = skin_figure("tam-fist");
  part_slab_a = skin_figure("tam-ice-a");
  part_slab_b = skin_figure("tam-ice-b");
  part_crown = skin_figure("tam-ice-c");
  part_spike = skin_figure("icicle");
  tam_sits = act_find("tam-sits");
  tam_wakes = act_find("tam-wakes");
  tam_stands = act_find("tam-stands");
  tam_slams = act_find("tam-slams");
  tam_sweeps = act_find("tam-sweeps");
  tam_throws = act_find("tam-throws");
  tam_hurt = act_find("tam-hurt");
  tam_kneels = act_find("tam-kneels");
  tam_warms = act_find("tam-warms");
  tam_sleeps = act_find("tam-sleeps");
}

/* His kind. His life is the sum of his ice, kept here (tam_struck). */
void rime_tam_init(void){
  struct Kind* k = beast_kind(name_tam, TAM_LIFE, 9000, 0, tam_think, tam_draw);
  kind_tam = k;
  k->flags = KIND_BOSS | KIND_PACED;
  k->line = "His coat does not feel the fire. His ice does.";
  k->begin = tam_begin;
  k->dies = tam_dies;
  k->struck = tam_struck;
  k->touches = tam_touches;
  k->embers = 0;
  k->motes = 0;
}
