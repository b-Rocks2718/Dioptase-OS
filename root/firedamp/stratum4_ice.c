/* What is of ice and bronze in the Rime Vaults: bells whose ringing breaks thin
 * ice, icicles, braziers, and the blocks that frozen creatures become. Main
 * process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
#include "land.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "beast.h"
#include "flame.h"
#include "thing.h"
#include "sound.h"
#include "strata.h"
#include "draught.h"
#include "stratum4.h"

static int part_bell;
static int part_clapper;
static int part_link;
static int part_bowl;
static int part_icicle;
static int part_crust;               /* the ice that Tam's breath leaves on a brazier */


#define HEARD 520                    /* cells from which nothing is heard any more */

/* How much of a sound at a place (cells) reaches Wick: 256 beside it. */
static int heard(int x, int y){
  int dx = num_clamp((wick.x >> 8) - x, -2000, 2000);
  int dy = num_clamp((wick.y >> 8) - y, -2000, 2000);
  return num_clamp(256 - num_length(dx, dy) * 256 / HEARD, 0, 256);
}

/* Is the cell there ice? */
static int ice_at(int x, int y){
  return CELL_MAT(world_at(x, y)) == ICE;
}

/* Is there ice at two or more of seven places within r cells of one? */
static int iced(int x, int y, int r){
  int n = ice_at(x, y);
  for (int i = 0; i < 6; i++) n += ice_at(x + (num_cos(i * TURN / 6) * r >> 12), y + (num_sin(i * TURN / 6) * r >> 12));
  return n >= 2;
}

/* A flame made of balls that stands on a place; size is half its width in 1/256
 * cells. It is widest and hottest at its foot and leans about further up. */
static void flame_on(int x, int y, int size, int hue, int seed){
  int t = play.time + seed * 37;
  skin_open();
  for (int k = 0; k < 6; k++){
    int sway = num_sin(t * 29 + k * 190) * k * size >> 17;
    int lick = num_sin(t * 43 + k * 77 + seed * 200) * k * size >> 18;
    skin_ball(x + sway, y - k * size / 2 - lick, size * (7 - k) / 8, SKIN_FIRE(hue, 5 - (k + 1) / 2));
  }
  skin_layer = 2;
  skin_ball(x, y - size / 4, size * 3 / 8, SKIN_FIRE(hue, 7));
  skin_ball(x + (num_sin(t * 29 + 190) * size >> 18), y - size * 3 / 4, size / 4, SKIN_FIRE(hue, 6));
  skin_close(0);
}

/* The beast that stands for a thing of mine so that fire can hit it: it is there
 * while its place (1/256 cells) is near the picture. Beasts far away are
 * forgotten by thing.c and their places given to others, so `slot` is checked
 * every time. Returns it, or NULL. */
#define STAND_IN 190                 /* cells outside the picture */
static struct Beast* stand_in(int* slot, char* name, int x, int y, int index){
  struct Beast* b = *slot >= 0 ? &beasts[*slot] : NULL;
  if (b && (!b->kind || b->kind->name != name || b->e != index)) b = NULL;
  if (!b && game_near(x, y, STAND_IN)){
    b = beast_spawn(name, x, y);
    if (b) b->e = index;
  }
  *slot = b ? beast_number(b) : -1;
  return b;
}
static char* name_bell = "rimebell";
static char* name_pan = "rimepan";

/* ---- Icicles ---- */

/* They hang until Wick passes below, a bell rings or fire touches their root;
 * then they tremble for a moment, and fall. What they hit they hurt, friend or
 * foe, and thin ice they go through. */
#define ICICLES 48
#define ICICLE_GONE 0
#define ICICLE_HANGS 1
#define ICICLE_TREMBLES 2
#define ICICLE_FALLS 3
#define ICICLE_LONG 38               /* cells at its painted size */
#define ICICLE_WARNS 28              /* ticks it trembles when Wick has come below */
#define ICICLE_ASIDE 11              /* cells left and right of it in which Wick sets it off, */
#define ICICLE_BELOW 150             /* and so far below */
#define ICICLE_HARM 10
#define ICICLE_HARM_FOE 34
#define ICICLE_WEIGHT 46             /* 1/256 cells that it falls faster with every tick, */
#define ICICLE_FASTEST 1400          /* up to this */
#define ICICLE_BLUNT 1500            /* what hits is so far above its tip, 1/256 cells, */
#define ICICLE_ROUND 1100            /* and so large */
#define WICK_ROUND 700               /* and Wick, as beast_strike counts him */
/* One of them, hanging or on its way down. */
struct Icicle {
  int x;                             /* cells: its root under the ceiling */
  int y;
  int state;
  int timer;                         /* ticks left to tremble */
  int at;                            /* while it falls: its root, 1/256 cells */
  int vy;
  int size;                          /* 256 as painted */
  int map;                           /* one of the map's: it grows again with a rest */
};
static struct Icicle icicles[ICICLES];
static int icicle_count;             /* those of the map come first */

/* From its root down to its tip, 1/256 cells. */
static int icicle_tip(struct Icicle* c){
  return ICICLE_LONG * c->size;
}

/* One that hangs begins to tremble, with a crack that is heard, and falls
 * after `wait` ticks. */
static void loosen(struct Icicle* c, int wait){
  if (c->state != ICICLE_HANGS) return;
  c->state = ICICLE_TREMBLES;
  c->timer = wait;
  sound_play(SFX_ICE, 110 * heard(c->x, c->y) >> 8, 470 + num_random(90));
}

void rime_icicle(int x, int y, int wait){
  struct Icicle* c = NULL;
  for (int i = icicle_count; i < ICICLES && !c; i++) if (icicles[i].state == ICICLE_GONE) c = &icicles[i];
  if (!c) return;
  while (y > WORLD_RIM && !IS_FIRM(CELL_MAT(world_at(x, y - 1)))) y--;
  c->x = x;
  c->y = y;
  c->size = 230 + num_random(90);
  c->map = 0;
  c->state = ICICLE_HANGS;
  loosen(c, wait);
}

/* It breaks where its tip has met something (1/256 cells), and is gone. */
static void shatter(struct Icicle* c, int x, int y){
  c->state = ICICLE_GONE;
  sound_play(SFX_GLASS, 190 * heard(x >> 8, y >> 8) >> 8, 330 + num_random(120));
  spark_burst(SPARK_SPARK, x, y - 512, 9, 800, 0, -260, 26, skin_tone[C_RIME + 2], 1);
  spark_burst(SPARK_DUST, x, y - 512, 5, 300, 0, -80, 34, skin_tone[C_RIME + 1], 2);
  /* It goes through a thin sheet, and what is left of both falls on as snow. */
  scene_edit(EDIT_TURN, x >> 8, y >> 8, 5, ICE, SNOW);
}

/* A tick of one. Hanging, it comes loose when Wick is below it with nothing in
 * between, when fire is at its root or when what it hung from has gone;
 * falling, it harms Wick or the first creature it meets, bells and braziers
 * excepted, and breaks on that or on the ground. */
static void tick_icicle(struct Icicle* c){
  if (c->state == ICICLE_HANGS){
    int dx = (wick.x >> 8) - c->x;
    int dy = (wick.y >> 8) - c->y;
    if ((play.time & 3) == 0 && num_abs(dx) < ICICLE_ASIDE && dy > 0 && dy < ICICLE_BELOW && !play.died){
      /* Only if nothing is between them. */
      int tip = (c->y << 8) + icicle_tip(c) + 512;
      int way = grip_ray(c->x << 8, tip, 0, 256, dy);
      if (way < 0 || way > (wick.y - tip)) loosen(c, ICICLE_WARNS);
    } else if ((play.time & 7) == 0){
      int mat = CELL_MAT(world_at(c->x, c->y + 2));
      if (mat == FLAME || mat == BURNING) loosen(c, 12);
      else if (!IS_FIRM(CELL_MAT(world_at(c->x, c->y - 1)))) loosen(c, 4);      /* what it hung from is gone */
    }
  } else if (c->state == ICICLE_TREMBLES){
    if ((c->timer & 7) == 0) spark_add(SPARK_DUST, (c->x << 8) + num_spread(700), (c->y << 8) + 300, num_spread(60), 90, 30, skin_tone[C_RIME + 1], 1);
    if (--c->timer > 0) return;
    c->state = ICICLE_FALLS;
    c->at = c->y << 8;
    c->vy = 0;
  } else if (c->state == ICICLE_FALLS){
    int mask[2];
    mask[0] = 0;
    mask[1] = 0;
    c->vy = num_min(c->vy + ICICLE_WEIGHT, ICICLE_FASTEST);
    c->at += c->vy;
    int x = c->x << 8;
    int tip = c->at + icicle_tip(c);
    if (beast_strike(x, tip - ICICLE_BLUNT, ICICLE_ROUND, ICICLE_HARM)){
      shatter(c, x, tip);
      return;
    }
    int hit = beast_at(x, tip - 800, 500, mask);
    if (hit >= 0 && beasts[hit].kind->name != name_bell && beasts[hit].kind->name != name_pan){
      beast_harm(&beasts[hit], ICICLE_HARM_FOE, HUES, x, tip, 0, c->vy);
      shatter(c, x, tip);
    } else if (grip_firm(x, tip) || c->at > (world->height << 8)) shatter(c, x, tip);
  }
}

int rime_icicle_danger(int x, int y, int ticks){
  for (int i = 0; i < ICICLES; i++){
    struct Icicle* c = &icicles[i];
    if (c->state < ICICLE_TREMBLES || num_abs((c->x << 8) - x) > ICICLE_ROUND + WICK_ROUND) continue;
    int falls = c->state == ICICLE_FALLS;
    int at = falls ? c->at : c->y << 8;
    int v = falls ? c->vy : 0;
    for (int t = falls ? 0 : c->timer; t < ticks; t++){
      v = num_min(v + ICICLE_WEIGHT, ICICLE_FASTEST);
      at += v;
    }
    if (v && num_abs(at + icicle_tip(c) - ICICLE_BLUNT - y) < ICICLE_FASTEST + WICK_ROUND) return ICICLE_HARM;
  }
  return 0;
}

/* It shakes while it trembles. */
static void draw_icicle(struct Icicle* c){
  int x = c->x << 8;
  int y = c->state == ICICLE_FALLS ? c->at : c->y << 8;
  if (!game_near(x, y + icicle_tip(c) / 2, 30)) return;
  int shake = c->state == ICICLE_TREMBLES ? num_sin(play.time * 170 + c->x * 40) >> 7 : 0;
  int wide = c->size;
  /* One that has just come loose from a bare ceiling grows while it trembles. */
  if (!c->map && c->state == ICICLE_TREMBLES) wide = c->size * num_max(40 - c->timer, 10) / 40;
  skin_open();
  skin_part(part_icicle, x, y, shake, 0, num_min(wide, c->size), c->size);
  skin_close(0);
}

/* ---- Rings ---- */

/* The sound of a bell goes out as a ring. Where it passes, ice breaks that is
 * thin: ice with no more ice a block away to both sides, or above and below. A
 * wall two blocks thick only gets a crack down its middle, and needs a second
 * stroke; the glacier does not care. */
#define RINGS 6
#define RING_SPEED 5                 /* cells a tick */
#define RING_STEP 6                  /* cells between the places looked at along it */
#define RING_BREAKS 36               /* places broken in a tick at most */
#define BRITTLE 17                   /* cells to where the ice must have ended */
#define RING_HARM 30                 /* what it does to the frozen */
struct Ring {
  int x;                             /* cells */
  int y;
  int r;                             /* how far it has come */
  int reach;                         /* 0: a free place */
};
static struct Ring rings[RINGS];
int rime_rang;
int rime_rang_x;
int rime_rang_y;
int rime_rang_reach;

void rime_ring(int x, int y, int reach){
  struct Ring* g = &rings[0];
  for (int i = 1; i < RINGS; i++) if (g->reach && (!rings[i].reach || rings[i].r > g->r)) g = &rings[i];
  g->x = x;
  g->y = y;
  g->r = 0;
  g->reach = reach;
  rime_rang++;
  rime_rang_x = x;
  rime_rang_y = y;
  rime_rang_reach = reach;
}

/* Is ice at a place (cells) thin, as said above: no ice BRITTLE cells away to
 * both sides, or none above and below? */
static int thin(int x, int y){
  return (!ice_at(x - BRITTLE, y) && !ice_at(x + BRITTLE, y)) || (!ice_at(x, y - BRITTLE) && !ice_at(x, y + BRITTLE));
}

/* Is a place (cells) in the band the ring has crossed in this tick? */
static int in_ring(struct Ring* g, int x, int y){
  int dx = x - g->x;
  int dy = y - g->y;
  if (num_abs(dx) > g->r || num_abs(dy) > g->r) return 0;
  int d = dx * dx + dy * dy;
  int inner = g->r - RING_SPEED;
  return d <= g->r * g->r && d > inner * inner;
}

/* A tick of one: it grows by RING_SPEED cells, and along its new rim thin ice
 * breaks, icicles come loose and the frozen are harmed. At its reach it ends. */
static void spread_ring(struct Ring* g){
  g->r += RING_SPEED;
  if (g->r >= g->reach){
    g->reach = 0;
    return;
  }
  int n = g->r * 6434 / (RING_STEP * 1024);                /* 2 pi r / step */
  int turn = num_random(TURN);
  int broke = 0;
  for (int i = 0; i < n && broke < RING_BREAKS; i++){
    int a = turn + i * TURN / n;
    int x = g->x + (num_cos(a) * g->r >> 12);
    int y = g->y + (num_sin(a) * g->r >> 12);
    if (!ice_at(x, y) || !thin(x, y)) continue;
    scene_edit(EDIT_TURN, x, y, 4, ICE, broke & 1 ? SNOW : AIR);
    spark_add(SPARK_SPARK, x << 8, y << 8, num_spread(500), -num_random(500), 22 + num_random(16), skin_tone[C_RIME + 2], 1);
    if ((broke & 3) == 0) spark_carry(x << 8, y << 8, num_spread(400), -200 - num_random(400), CELL(SNOW, COL_SNOW + (broke >> 2 & 3)));
    broke++;
  }
  if (broke && (g->r / RING_SPEED) % 3 == 0) sound_play(SFX_ICE, (120 + broke * 3) * heard(g->x, g->y) >> 8, 250 + num_random(120));
  for (int i = 0; i < ICICLES; i++){
    struct Icicle* c = &icicles[i];
    if (c->state == ICICLE_HANGS && in_ring(g, c->x, c->y)) loosen(c, 6 + num_random(16));
  }
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (b->kind && b->chill >= CHILL_FROZEN && !(b->kind->flags & KIND_BOSS) && in_ring(g, b->x >> 8, b->y >> 8))
      beast_harm(b, RING_HARM, HUES, b->x, b->y - 256, 0, 0);
  }
}

/* A circle of pale points that grows fainter as it widens. */
static void draw_ring(struct Ring* g){
  if (!game_near(g->x << 8, g->y << 8, g->r)) return;
  int n = num_min(g->r * 2, 220);
  int faint = g->r * 40 / g->reach;
  unsigned tone = shade_dimmed(skin_mix(170, 214, 255, 1), 8 + faint);
  int left = scene->view.x;
  int top = scene->view.y;
  for (int i = 0; i < n; i++){
    int a = i * TURN / n + g->r * 3;
    int x = g->x + (num_cos(a) * g->r >> 12);
    int y = g->y + (num_sin(a) * g->r >> 12);
    if (x <= left || y <= top || x >= left + SCREEN_W || y >= top + SCREEN_H) continue;
    scene_speck(x << 8, y << 8, 1 + SPARK_ADD, tone);
  }
}

/* ---- Chimes ---- */

/* A row of lights that waits for bells to be struck in an order: the first so
 * many digits of its number are their notes. When all are lit its signal is on
 * for good. A wrong note puts them out again. Nothing of it goes by the clock:
 * a light that burns goes on burning until a wrong bell is struck.
 * What a stroke does to the row is its answer, and is seen and heard wherever
 * the bell hangs: the picture goes to the lights, one more of them comes on
 * with a note that is higher each time, or those that burnt go out in smoke,
 * with three notes that fall. */
#define CHIMES 4
#define CHIME_NOTES 8
#define CHIME_APART 20               /* cells from light to light */
#define CHIME_LARGE 2900             /* half the height of the light of note 0, 1/256 cells, */
#define CHIME_LESS 260               /* how much smaller every higher note is, */
#define CHIME_SMALL 1080             /* and the least */
#define SOUR_NOTES 3                 /* the notes that fall when a wrong bell has been struck, */
#define SOUR_APART 7                 /* ticks from one to the next, */
#define SOUR_PITCH 190               /* the pitch of the first, */
#define SOUR_FALLS 38                /* and how much lower each next one is */
#define CHIME_ASKED 200              /* ticks for which its dark lights blink when its door has been hit */
#define CHIME_GLIMMER 14              /* cells of wall around a dark row that its own faint light shows */
#define CHIME_STRAY 240               /* ticks after a fight until a wrong stroke counts: before that it was a stray shot */
struct Chime {
  int x;                             /* cells: the middle of the row */
  int y;
  int signal;
  int count;
  int notes[CHIME_NOTES];
  int got;                           /* lights that burn */
  int thing;
  int opens;                         /* ticks its door still waits for the picture; 0: it does not */
  int asked;                         /* ticks its dark lights still blink */
  int sour;                          /* ticks of the falling notes that are still to come */
  int mixed;                         /* its notes differ: which bell comes when has to be worked out */
};
static struct Chime chimes[CHIMES];
static int chime_count;

/* Where the light of a row with a number is, 1/256 cells along the row. */
static int light_x(struct Chime* c, int n){
  return (c->x << 8) - (c->count - 1 - n * 2) * CHIME_APART * 128;
}

/* What a row of lights opens is shown, if it is not in the picture: the picture
 * goes over to the door as it does for a lever (thing_show), and the door waits
 * for it. */
#define DOOR_LOOK 80                 /* ticks the picture stays on the door */
#define DOOR_WAITS 110               /* ticks the door waits for the picture, at most */
#define DOOR_MIDDLE 24               /* cells from a door's place on the map up to its middle */
#define SHOW_INSIDE 40               /* cells from the picture's edge within which a place does not count as seen */
#define SHOW_THERE 70                /* and so far inside it the picture has come to it */

/* The middle of the door of a row of lights, in cells. Returns 0 if it has none. */
static int chime_door(struct Chime* c, int* x, int* y){
  if (thing_find("door", c->signal, x, y) < 0) return 0;
  *y -= DOOR_MIDDLE;
  return 1;
}

/* All its lights burn. The door opens at once where that is seen, and in the
 * middle of a fight, during which the picture does not leave Wick. */
static void chime_opens(struct Chime* c){
  int x;
  int y;
  int busy = play.held || play.died || play.arena[2] || thing_signal(SIGNAL_FIGHT);
  if (busy || !chime_door(c, &x, &y) || game_near(x << 8, y << 8, -SHOW_INSIDE)){
    thing_send(c->signal, 1);
    return;
  }
  thing_show(x, y, DOOR_LOOK);
  c->opens = DOOR_WAITS;
}

/* The light that is waited for next glints; and when all burn, the door opens
 * as soon as the picture has come to it. */
static void tick_chime(struct Chime* c){
  int x;
  int y;
  if (c->asked) c->asked--;
  if (c->sour && --c->sour % SOUR_APART == 0){
    int nth = SOUR_NOTES - 1 - c->sour / SOUR_APART;
    sound_play(SFX_SOCKET, num_max(210 * heard(c->x, c->y) >> 8, 90), SOUR_PITCH - nth * SOUR_FALLS);
  }
  if (c->got < c->count){
    /* The light that is waited for next. */
    thing_glint(light_x(c, c->got), c->y << 8, c->x + c->got);
    /* Whoever is in the room that is shown as one picture with the row has
     * something to work out there, and is not lost. */
    if (c->mixed && play.frame[2] && c->x >= play.frame[0] && c->x < play.frame[2] && c->y >= play.frame[1] && c->y < play.frame[3]) rime_at_bells();
    return;
  }
  if (!c->opens) return;
  c->opens--;
  if (c->opens && chime_door(c, &x, &y) && !game_near(x << 8, y << 8, -SHOW_THERE)) return;
  c->opens = 0;
  thing_send(c->signal, 1);
}

/* Would a note change nothing in a row: the bell that counted last, struck
 * once more? */
static int repeats(struct Chime* c, int note){
  return c->got && note == c->notes[c->got - 1] && note != c->notes[c->got];
}

/* A note has come to a row of lights that waits for it, from a bell at a place
 * (cells). A wrong one puts out the lights that burn, each in a puff of smoke,
 * and is refused at the light whose turn it was, so that it is seen which one
 * waits, and at the bell, which may be all that is in sight. The row begins
 * anew, with this bell if it is the one that it begins with. While somebody
 * fights Wick a wrong one is let pass: that shot was meant for the owl. */
static void chime_takes(struct Chime* c, int note, int x, int y){
  if (c->got >= c->count || repeats(c, note)) return;
  if (note != c->notes[c->got]){
    if (play.fight < CHIME_STRAY){
      c->asked = CHIME_ASKED / 2;
      return;
    }
    unsigned dust = skin_mix(60, 62, 70, 0);
    int stays = note == c->notes[0];
    for (int i = stays; i <= c->got; i++) spark_burst(SPARK_DUST, light_x(c, i), c->y << 8, 8, 400, 0, -60, 30, dust, 2);
    spark_burst(SPARK_DUST, x << 8, y << 8, 10, 500, 0, -60, 34, dust, 2);
    c->asked = CHIME_ASKED / 2;
    c->sour = SOUR_NOTES * SOUR_APART;
    c->got = stays;
    if (c->mixed) rime_bells_wrong();
    return;
  }
  spark_burst(SPARK_GLINT, light_x(c, c->got), c->y << 8, 7, 600, 0, -40, 20, fire_tone(HUE_SODIUM, 6), 1 + SPARK_ADD);
  c->got++;
  sound_play(SFX_SOCKET, num_max(230 * heard(c->x, c->y) >> 8, 90), 200 + c->got * 40);
  if (c->got < c->count) return;
  game_do(c->thing);
  spark_fire(SPARK_SPARK, c->x << 8, c->y << 8, 30, 1000, 0, -100, HUE_SODIUM);
  chime_opens(c);
}

/* The stroke of a bell goes to the lights it counts for as a point of light, so
 * that it is seen which bell belongs to which row; when it gets there the note
 * is taken. All of them are as long on their way, whatever the distance: so the
 * notes arrive in the order in which they were struck. */
#define WISPS 6
#define WISP_FLIES 30                /* ticks */
#define WISP_TAIL 5                  /* points of light behind it */
#define WISP_WAITS 40                /* ticks one waits at its bell while the picture goes ahead of it to the lights, */
#define WISP_LOOK 60                 /* and for so many the picture stays with them */
struct Wisp {
  int x;                             /* where it set out, cells */
  int y;
  int chime;
  int note;
  int age;                           /* ticks on its way; 0: a free place */
  int waits;                         /* ticks until it sets out */
};
static struct Wisp wisps[WISPS];

/* Where one is after so many ticks, 1/256 cells: on a bow from the bell to the
 * middle of the row. */
static void wisp_place(struct Wisp* w, int age, int* x, int* y){
  struct Chime* c = &chimes[w->chime];
  int dx = (c->x - w->x) << 8;
  int dy = (c->y - w->y) << 8;
  int bow = num_sin(age * (TURN / 2) / WISP_FLIES) >> 4;   /* 0 .. 256 .. 0 */
  *x = (w->x << 8) + dx / WISP_FLIES * age - (dy >> 8) * bow / 6;
  *y = (w->y << 8) + dy / WISP_FLIES * age + (dx >> 8) * bow / 6;
}

/* Is a creature that is awake at Wick: one that counts as a fight, is not
 * frozen, and sees him from within THREAT cells? Those that sleep have given up
 * what they saw (stratum4_beasts.c). */
#define THREAT 200
static int threatened(void){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (b->kind && !(b->kind->flags & KIND_CALM) && b->sees && b->far < THREAT && b->chill < CHILL_FROZEN) return 1;
  }
  return 0;
}

/* A bell at a place (cells) has sounded a note: it goes to every row of lights
 * that has this note among its own. A bell of another row is neither right nor
 * wrong there. */
static void chime_hears(int note, int x, int y){
  for (int i = 0; i < chime_count; i++){
    struct Chime* c = &chimes[i];
    int counts = 0;
    for (int k = 0; k < c->count; k++) counts |= c->notes[k] == note;
    if (!counts || c->got >= c->count) continue;
    struct Wisp* w = NULL;
    for (int k = 0; k < WISPS && !w; k++) if (!wisps[k].age) w = &wisps[k];
    if (!w){
      chime_takes(c, note, x, y);
      continue;
    }
    w->x = x;
    w->y = y;
    w->chime = i;
    w->note = note;
    w->age = 1;
    w->waits = 0;
    /* A bell that is struck where its lights are not seen: the picture goes to
     * them (thing_show) and is there before the note is, so that what the note
     * does is seen. Not for a stroke that changes nothing, and not while a
     * creature is at Wick, who would stand and wait for the picture. */
    if (repeats(c, note) || game_near(c->x << 8, c->y << 8, -SHOW_INSIDE) || threatened() || !thing_show(c->x, c->y, WISP_LOOK)) continue;
    w->waits = WISP_WAITS;
  }
}

/* One on its way: it flies, and at the end the lights take its note. */
static void tick_wisp(struct Wisp* w){
  struct Chime* c = &chimes[w->chime];
  if (w->waits){
    w->waits--;
    return;
  }
  if (++w->age > WISP_FLIES){
    w->age = 0;
    chime_takes(c, w->note, w->x, w->y);
    return;
  }
  /* On its way to lights that are not in the picture it is followed. */
  if (game_near(c->x << 8, c->y << 8, -SHOW_INSIDE)) return;
  int x;
  int y;
  wisp_place(w, w->age, &x, &y);
  game_watch(x, y);
}

/* A point of light with a short tail. */
static void draw_wisp(struct Wisp* w){
  int x;
  int y;
  wisp_place(w, w->age, &x, &y);
  if (w->waits || !game_near(x, y, 20)) return;
  for (int k = 1; k <= WISP_TAIL && k < w->age; k++){
    int tx;
    int ty;
    wisp_place(w, w->age - k, &tx, &ty);
    scene_speck(tx, ty, 1 + SPARK_ADD, shade_dimmed(fire_tone(HUE_SODIUM, 6), k * 9));
  }
  scene_speck(x, y, 2 + SPARK_ADD, fire_tone(HUE_SODIUM, 7));
  fire_lamp(x, y, 5, HUE_SODIUM, 420);
}

/* One light of a row: a little bell of bronze with its light inside. One that burns
 * fills it, one that is dark is a small glow in the middle. r: half its height,
 * 1/256 cells; tone: how bright its fire is, 0..7. */
static void draw_light(int x, int y, int r, int burns, int tone){
  skin_layer = 1;
  skin_ball(x, y - r * 7 / 8, r * 3 / 16, C_BRONZE + 2);
  skin_limb(x, y - r * 7 / 16, r * 7 / 16, x, y + r * 3 / 8, r * 11 / 16, C_BRONZE + 1);
  skin_limb(x - r * 13 / 16, y + r * 7 / 8, r * 3 / 16, x + r * 13 / 16, y + r * 7 / 8, r * 3 / 16, C_BRONZE + 2);
  skin_layer = 2;
  skin_limb(x, y - r * 3 / 8, r / 4, x, y + r * 5 / 16, r / 2, C_BOWL);
  skin_layer = 3;
  skin_ball(x, y + r / 8, burns ? r / 2 : r * 3 / 16, SKIN_FIRE(HUE_SODIUM, tone));
}

/* The row. The lower the note, the larger the bell: that is how the order is told. */
static void draw_chime(struct Chime* c){
  if (!game_near(c->x << 8, c->y << 8, 40)) return;
  int y = c->y << 8;
  skin_open();
  for (int i = 0; i < c->count; i++){
    int r = num_max(CHIME_LARGE - c->notes[i] * CHIME_LESS, CHIME_SMALL);
    draw_light(light_x(c, i), y, r, i < c->got, i < c->got ? 6 : c->asked & 16 ? 5 : 2);
  }
  skin_close(0);
  /* When all of them burn they light the door below as well; and a dark row has
   * a glimmer of its own on the wall, so that it is found. */
  if (c->got >= c->count) fire_lamp(c->x << 8, y, 22, HUE_SODIUM, 760);
  else if (c->got) fire_lamp((light_x(c, 0) + light_x(c, c->got - 1)) / 2, y, 8 + c->got * 2, HUE_SODIUM, 500);
  else fire_lamp(c->x << 8, y, CHIME_GLIMMER, HUE_SODIUM, 260);
}

/* ---- Bells ---- */

/* A bell hangs under a ceiling on a link of chain. Fire that strikes it makes it
 * ring, and so does a blow on the end of its rope, if it has one. Ice around the
 * bell, or around the end of the rope, which is tied to its clapper, holds it
 * still: then there is only a dull knock, until the ice has gone. */
#define BELLS 16
#define BELL_BIG 352                 /* the size of note 0, 256 as painted, */
#define BELL_LESS 28                 /* and how much smaller every higher note is */
#define BELL_HANGS 1792              /* 1/256 cells from the ceiling to its hook */
#define BELL_MIDDLE 16               /* cells from its hook to the middle of its body, as painted */
#define BELL_TALL 32
#define BELL_ROUND 13                /* its radius for what strikes it, */
#define BELL_ROUND_LEAST 2700        /* which is never less than this, 1/256 cells: the smallest is not the hardest to ring */
#define BELL_REST 34                 /* ticks between two strokes */
#define BELL_KICK 220                /* swing a stroke gives it, in 1/16 of an angle unit a tick */
#define BELL_REACH 92                /* cells the highest note carries, */
#define BELL_REACH_MORE 9            /* and so many more for every note below it */
#define ROPE_ASIDE 18                /* cells from the hook to where the rope hangs, as painted */
#define ROPE_END 1400                /* radius of its handle, 1/256 cells */
#define ROPE_ICED 2                  /* cells around the handle within which ice holds it */
#define BELL_LAMP 640                /* radius of the lamp on its link, 1/256 cells */
#define HELD_BELL 1
#define HELD_ROPE 2
/* One bell and its rope. */
struct Bell {
  int x;                             /* cells: where it hangs from the ceiling */
  int y;
  int note;                          /* 0 the lowest .. 7 */
  int rope;                          /* cells of rope below its rim, 0 for none */
  int slot;                          /* its beast, or -1 */
  int swing;                         /* 1/16 angle units from hanging straight */
  int speed;
  int rang;                          /* tick of its last stroke */
  int held;                          /* HELD_ bits: ice has it */
};
static struct Bell bells[BELLS];
static int bell_count;
static int bell_pitch[8] = {128, 152, 171, 192, 228, 256, 304, 342};
#define CRUMBS 5                     /* crumbs of ice that a knock shakes off a rope that is frozen fast */
#define CRUMBS_WIDE 900              /* 1/256 cells to each side of the rope's end where they come off */
#define CRUMBS_LAST 46               /* ticks: as long as they need down to what stands under it */
#define KNOCKS_TOLD 3                 /* dull knocks on a bell that ice holds after which it is said what would free it */
static int knocks;                   /* how many of them there have been in this visit */
static int knocks_told;              /* and that has been said */

/* How large it is drawn, 256 as painted: the lower its note, the larger. */
static int bell_size(struct Bell* l){
  return BELL_BIG - l->note * BELL_LESS;
}

/* The middle of its body, 1/256 cells. */
static void bell_middle(struct Bell* l, int* x, int* y){
  *x = l->x << 8;
  *y = (l->y << 8) + BELL_HANGS + BELL_MIDDLE * bell_size(l);
}

/* The handle at the end of its rope, 1/256 cells. */
static void bell_handle(struct Bell* l, int* x, int* y){
  *x = (l->x << 8) + ROPE_ASIDE * bell_size(l);
  *y = (l->y << 8) + BELL_HANGS + BELL_TALL * bell_size(l) + (l->rope << 8);
}

/* Has the row of lights that waits for a note taken it? Then the lamp on that
 * bell burns too. Returns -1 if no row waits for the note: such a bell has no lamp. */
static int bell_counts(int note){
  int found = -1;
  for (int i = 0; i < chime_count; i++){
    struct Chime* c = &chimes[i];
    for (int k = 0; k < c->count; k++){
      if (c->notes[k] != note) continue;
      if (k < c->got) return 1;
      found = 0;
    }
  }
  return found;
}

/* It sounds: it swings away from the side it was struck on (side 1: to the
 * right), its ring goes out, and the rows of lights hear its note. */
static void strike_bell(struct Bell* l, int side){
  int x;
  int y;
  bell_middle(l, &x, &y);
  l->rang = play.time;
  l->speed += side * BELL_KICK;
  sound_play(SFX_BELL, num_max(256 * heard(x >> 8, y >> 8) >> 8, 50), bell_pitch[l->note & 7]);
  rime_ring(x >> 8, y >> 8, BELL_REACH + (7 - l->note) * BELL_REACH_MORE);
  spark_burst(SPARK_GLINT, x, y, 6, 500, 0, 0, 18, fire_tone(HUE_SODIUM, 5), 1 + SPARK_ADD);
  chime_hears(l->note, x >> 8, y >> 8);
}

/* Where fire meets it: 1 for its body, 2 for the handle of its rope, 0 for
 * neither. */
static int bell_touches(struct Beast* b, int x, int y, int r){
  struct Bell* l = &bells[b->e & (BELLS - 1)];
  int bx;
  int by;
  bell_middle(l, &bx, &by);
  int all = r + num_max(BELL_ROUND * bell_size(l), BELL_ROUND_LEAST);
  if (num_abs(x - bx) < all && num_abs(y - by) < all && ((x - bx) >> 4) * ((x - bx) >> 4) + ((y - by) >> 4) * ((y - by) >> 4) < (all >> 4) * (all >> 4)) return 1;
  if (!l->rope) return 0;
  bell_handle(l, &bx, &by);
  all = r + ROPE_END;
  return num_abs(x - bx) < all && num_abs(y - by) < all ? 2 : 0;
}

/* Fire has met it or its rope: it rings, but not sooner than BELL_REST ticks
 * after its last stroke. Held by ice it only knocks: a dull sound, splinters
 * of ice where the fire struck, and where the rope is frozen fast crumbs of
 * that ice come down: on what stands under it. What would free it is said only
 * to whoever has knocked KNOCKS_TOLD times. It never takes harm. */
static int bell_struck(struct Beast* b, int points, int hue, int x, int y){
  struct Bell* l = &bells[b->e & (BELLS - 1)];
  /* Fire that only burns around it does not strike it. */
  if (x == b->x && y == b->y) return 0;
  b->flash = 9;
  if (l->held){
    if (play.time - l->rang < BELL_REST / 2) return 0;
    l->rang = play.time - BELL_REST / 2;
    sound_play(SFX_CLANG, 80, 150);
    sound_play(SFX_ICE, 120, 380 + num_random(60));
    spark_burst(SPARK_SPARK, x, y, 5, 500, 0, -100, 18, skin_tone[C_RIME + 2], 1);
    if (l->held & HELD_ROPE){
      int hx;
      int hy;
      bell_handle(l, &hx, &hy);
      for (int i = 0; i < CRUMBS; i++) spark_add(SPARK_SPARK, hx + num_spread(CRUMBS_WIDE), hy, num_spread(40), 160 + i * 40, CRUMBS_LAST, skin_tone[C_RIME + 2], 1 + (i & 1));
    }
    if (++knocks >= KNOCKS_TOLD && !knocks_told) knocks_told = game_hint("Ice holds it fast.");
    return 0;
  }
  if (play.time - l->rang >= BELL_REST) strike_bell(l, x < b->x ? 1 : -1);
  return 0;
}

/* A tick of one: it swings out, its stand-in is kept where it hangs, and every
 * few ticks it is looked at whether ice still holds it or its rope. */
static void tick_bell(struct Bell* l, int index){
  int x;
  int y;
  int hx;
  int hy;
  bell_middle(l, &x, &y);
  bell_handle(l, &hx, &hy);
  l->speed -= l->swing / 24 + l->speed / 40;
  l->swing += l->speed;
  struct Beast* b = stand_in(&l->slot, name_bell, x, y, index);
  if (!b && !(l->rope && game_near(hx, hy, STAND_IN))) return;
  if (b) b->shown = 1;
  thing_glint(x - 7 * bell_size(l), y - 5 * bell_size(l), l->x + l->y);
  if ((play.time + index * 3) % 8) return;
  int held = iced(x >> 8, y >> 8, 9 * bell_size(l) >> 8);
  if (l->rope && iced(hx >> 8, hy >> 8, ROPE_ICED)) held |= HELD_ROPE;
  /* Set free, it swings out by itself. */
  if (l->held && !held && play.time > 30) strike_bell(l, 1);
  l->held = held;
}

/* The link it hangs from, its rope on an arm of iron if it has one, the clapper
 * and the bell, and the lamp that says whether its note counts. */
static void draw_bell(struct Bell* l){
  int x;
  int y;
  int hx;
  int hy;
  int size = bell_size(l);
  bell_middle(l, &x, &y);
  bell_handle(l, &hx, &hy);
  if (!game_near(x, y, 60) && !(l->rope && game_near(hx, hy, 20))) return;
  int hook_x = l->x << 8;
  int hook_y = (l->y << 8) + BELL_HANGS;
  int angle = l->swing >> 4;
  int flash = l->slot >= 0 && beasts[l->slot].kind ? beasts[l->slot].flash : 0;
  skin_open();
  skin_part(part_link, hook_x, l->y << 8, 0, 0, 256, 256);
  if (l->rope){
    /* An arm of iron beside the bell, and the rope that hangs from it. */
    int top = hook_y + 3 * size;
    skin_limb(hook_x, top, 260, hx, top, 200, SKIN_IRON);
    skin_limb(hx, top, 130, hx - (angle << 2), hy, 130, SKIN_LEATHER);
    skin_layer = 2;
    skin_ball(hx - (angle << 2), hy, 520, C_BRONZE + 2);
    skin_ball(hx - (angle << 2), hy + 500, 330, C_BRONZE + 1);
  }
  /* The clapper lags behind the bell. */
  skin_layer = 3;
  int cx = hook_x - (num_sin(angle) * 17 * size >> 12);
  int cy = hook_y + (num_cos(angle) * 17 * size >> 12);
  skin_part(part_clapper, cx, cy, angle - (l->speed >> 3), 0, size, size);
  skin_layer = 4;
  skin_part(part_bell, hook_x, hook_y, angle, 0, size, size);
  /* On the link it hangs from, a lamp like those of the row that waits for it:
   * dark until its note has been taken there, and dark again when the row is. */
  int counts = bell_counts(l->note);
  int lamp_y = (l->y << 8) + BELL_HANGS / 2;
  if (counts >= 0){
    skin_layer = 5;
    skin_ball(hook_x, lamp_y, BELL_LAMP + 190, SKIN_IRON);
    skin_layer = 6;
    skin_ball(hook_x, lamp_y, BELL_LAMP, SKIN_FIRE(HUE_SODIUM, counts ? 6 : 1));
  }
  skin_close(flash);
  if (counts > 0) fire_lamp(hook_x, lamp_y, 9, HUE_SODIUM, 520);
}

/* ---- Braziers ---- */

/* An iron bowl that burns once fire has got into it, and keeps the cold away
 * from whoever is near; right beside it Wick's flame grows again, as it does in
 * anything that burns, and fast while he rests: one sees it flow over to him.
 * Fire that is spat lights it, and so does Wick himself when he brushes it: he
 * is fire. Most burn for good. Those of Tam's hall can be blown out by pale
 * fire, which lights none, and by his breath, which leaves them under ice; and
 * they hold only so much: the fire in them goes down as it feeds him and grows
 * again, and one that has to bring an ember back gives all it has, and has to
 * cool down before it can be lit again. Where the great ones do not fight with
 * all they have (game_bites) that costs it nothing, and it burns on. */
#define PANS 20
#define PAN_SIZE 400                 /* 256 as painted */
#define PAN_FIRE 24                  /* cells from its foot to the bottom of its fire */
#define PAN_WIDE 22                  /* cells from its middle to where a spit still meets the bowl, */
#define PAN_HALF 18                  /* and from the middle of its height down to its foot and up to its rim */
#define PAN_TOUCH 22                 /* cells from that middle within which Wick has brushed it */
#define PAN_RIM 11                   /* cells from its middle to the rim of its bowl */
#define PAN_WARMS 96                 /* cells in which it keeps the cold away */
#define PAN_FEEDS 44                 /* cells in which Wick's flame grows by it */
#define PAN_STEAM 24                 /* cells of steam that stand over one that was blown out, see rime_puff */
#define PAN_ICE 90                   /* ticks that Wick's fire has to be beside one that is under ice until that has melted, */
#define PAN_ICE_NEAR 34              /* cells from its middle within which it does, */
#define PAN_ICE_SPIT 18              /* and what a spit of warm fire takes of it */
#define PAN_HOLDS (90 * 16)          /* what one of Tam's holds for Wick, sixteenths of a point, */
#define PAN_GROWS 2000               /* and ticks until it is as full again */
#define PAN_COOLS 900                /* ticks before one that has given all can be lit again */
struct Pan {
  int x;                             /* cells: the middle of its foot */
  int y;                             /* the row below it */
  int fickle;                        /* it can be blown out, and is out again after a rest */
  int lit;
  int thing;
  int slot;
  int smoke;                         /* ticks it still smokes after being blown out */
  int ice;                           /* what is left of the ice on it, see PAN_ICE */
  int fuel;                          /* what it has for Wick, up to PAN_HOLDS; only of those that can be blown out */
  int cools;                         /* ticks until it can be lit again after it has given all */
  int refused;                       /* it has already answered whoever stands at it, and does not burn */
};
static struct Pan pans[PANS];
static int pan_count;

int rime_braziers(void){ return pan_count; }
int rime_brazier_lit(int n){ return n >= 0 && n < pan_count && pans[n].lit; }

void rime_brazier_place(int n, int* x, int* y){
  *x = 0;
  *y = 0;
  if (n < 0 || n >= pan_count) return;
  *x = pans[n].x << 8;
  *y = (pans[n].y - PAN_FIRE) << 8;
}

void rime_brazier_freeze(int n){
  if (n < 0 || n >= pan_count || !pans[n].fickle) return;
  rime_brazier_blow(n);
  if (!pans[n].ice) sound_play(SFX_FREEZE, 220 * heard(pans[n].x, pans[n].y) >> 8, 200);
  pans[n].ice = PAN_ICE;
}

void rime_brazier_blow(int n){
  if (n < 0 || n >= pan_count || !pans[n].lit || !pans[n].fickle) return;
  struct Pan* p = &pans[n];
  p->lit = 0;
  p->smoke = 150;
  sound_play(SFX_PUFF, 200 * heard(p->x, p->y) >> 8, 170);
  spark_burst(SPARK_DUST, p->x << 8, (p->y - PAN_FIRE - 6) << 8, 14, 500, 0, -200, 50, skin_mix(96, 100, 112, 0), 2);
  rime_puff(p->x << 8, (p->y - PAN_FIRE - 8) << 8, PAN_STEAM);
  scene_edit(EDIT_CLEAR, p->x, p->y - PAN_FIRE - 8, 12, 0, 0);
}

void rime_brazier_light(int n){
  if (n < 0 || n >= pan_count || pans[n].lit) return;
  struct Pan* p = &pans[n];
  p->ice = 0;
  p->cools = 0;
  p->lit = 1;
  p->fuel = num_max(p->fuel, PAN_HOLDS / 2);
  p->smoke = 0;
  if (!p->fickle) game_do(p->thing);
  sound_play(SFX_WHOOSH, 220 * heard(p->x, p->y) >> 8, 300);
  spark_fire(SPARK_EMBER, p->x << 8, (p->y - PAN_FIRE) << 8, 30, 700, 0, -300, HUE_CARBON);
}

/* Pale fire has met one that is dark: frost shows on the iron, and the crystal of a warm salt over it. */
static void pan_refuses(struct Pan* p){
  game_wants(HUE_CARBON);
  spark_burst(SPARK_GLINT, p->x << 8, (p->y - PAN_FIRE) << 8, 8, 400, 0, -60, 22, fire_tone(HUE_CRYOLITE, 5), 1 + SPARK_ADD);
}

/* One that has given all it had does not catch fire yet: a cough of smoke. */
static void pan_smokes(struct Pan* p){
  sound_play(SFX_PUFF, 120 * heard(p->x, p->y) >> 8, 380);
  spark_burst(SPARK_DUST, p->x << 8, (p->y - PAN_FIRE - 4) << 8, 7, 420, 0, -260, 46, skin_mix(80, 84, 96, 0), 2);
}

/* Warm fire is at a dark one. */
static void pan_warmed(int n){
  if (pans[n].cools) pan_smokes(&pans[n]);
  else rime_brazier_light(n);
}

/* So much of the ice on one melts: it steams and drips, and with the last of it
 * the fire that has melted it gets in. */
static void pan_thaws(int n, int much){
  struct Pan* p = &pans[n];
  p->ice -= much;
  int x = (p->x << 8) + num_spread(3000);
  int y = (p->y - PAN_FIRE - 4) << 8;
  if (much > 1 || p->ice % 6 == 0){
    sound_play(SFX_ICE, 100, 300 + (PAN_ICE - p->ice) * 2 + num_random(40));
    spark_add(SPARK_DUST, x, y, num_spread(80), -190, 40, skin_mix(176, 190, 214, 0), 2);
    spark_add(SPARK_SPARK, x, y + 1500, num_spread(120), 0, 26, skin_tone[C_RIME + 1], 1);
  }
  if (p->ice > 0) return;
  p->ice = 0;
  sound_play(SFX_GLASS, 170 * heard(p->x, p->y) >> 8, 300);
  spark_burst(SPARK_SPARK, p->x << 8, y, 14, 800, 0, -260, 26, skin_tone[C_RIME + 2], 1);
  rime_brazier_light(n);
}

/* Fire has been spat at it: a warm one lights it, or melts the ice on it, and
 * pale fire blows out one of Tam's. */
static int pan_struck(struct Beast* b, int points, int hue, int x, int y){
  int n = b->e;
  if (n < 0 || n >= pan_count || hue >= HUES) return 0;
  b->flash = 9;
  if (hue != HUE_CRYOLITE && pans[n].ice) pan_thaws(n, PAN_ICE_SPIT);
  else if (hue != HUE_CRYOLITE) pan_warmed(n);
  else if (pans[n].lit) rime_brazier_blow(n);
  else pan_refuses(&pans[n]);
  return 0;
}

/* Where fire meets it: the bowl as wide as it is painted, down to the foot of
 * its stem. Its radius alone would let a spit pass the rim on either side. */
static int pan_touches(struct Beast* b, int x, int y, int r){
  return num_abs(x - b->x) < (PAN_WIDE << 8) + r && num_abs(y - b->y) < (PAN_HALF << 8) + r;
}

/* While Wick rests beside a bowl that burns his flame grows by it: slowly at
 * first, then so fast that a full one takes FED_FULL ticks. That is plain to
 * see: sparks stream over to him, thicker the faster it goes, and he shines. As
 * long as he spits, and for a moment after a blow, he does not rest. */
#define FED_FULL 400
#define FED_RISES 20                 /* ticks until it goes as fast as that */
#define FED_SPIT 12                  /* ticks for which a spit breaks it off, */
#define FED_BLOW 40                  /* and a blow */
#define FED_FLIES 18                 /* ticks that a spark takes over to him */
static int fed;                      /* how far it has risen, 0 .. FED_RISES */
static int fed_at;                   /* play.time when he was last beside one, */
static int fed_waits;                /* and before which it does not go on */
static int fed_part;                 /* what he has got below a sixteenth of a point, in 1/FED_FULL, */
static int fed_sum;                  /* and all of it since somebody asked, sixteenths (rime_fed) */

int rime_fed(void){
  int sum = fed_sum;
  fed_sum = 0;
  return sum;
}

/* Is a bowl's fire flowing over to him just now? */
static int is_fed(void){ return fed > 0 && play.time - fed_at < 2 && play.flame < game_most(); }

/* A tick beside a bowl whose fire is at x, y (1/256 cells). */
static void feed(struct Pan* p, int x, int y){
  if (play.time - fed_at > 1 || play.time < fed_at) fed = 0;
  fed_at = play.time;
  if (fed_waits > play.time + FED_BLOW) fed_waits = 0;   /* the clock has begun anew */
  if (wick.hurt) fed_waits = play.time + FED_BLOW;
  else if (play.cool || play.form_cool) fed_waits = num_max(fed_waits, play.time + FED_SPIT);
  fed = play.time < fed_waits ? 0 : num_min(fed + 1, FED_RISES);
  if (!fed || play.flame >= game_most()) return;
  fed_part += game_most() * fed / FED_RISES;
  int more = num_min(fed_part / FED_FULL, p->fuel);
  fed_part %= FED_FULL;
  if (p->fickle) p->fuel -= more;
  if (!more) return;
  play.flame += more;
  fed_sum += more;
  sound_loop(LOOP_FIRE, 180 + fed);
  if (play.time % 3 == 0 || fed > num_random(FED_RISES)){
    int from_x = x + num_spread(2600);
    int from_y = y - num_random(2600);
    /* Such a spark loses an eighth of its speed in every tick. */
    spark_add(SPARK_GLINT, from_x, from_y, (wick.x - from_x) / 7, (wick.y - from_y) / 7, FED_FLIES, fire_tone(HUE_CARBON, 5 + num_random(3)), 1 + num_random(2) + SPARK_ADD);
  }
  if (play.flame < game_most()) return;
  play.flame = game_most();
  sound_play(SFX_MOTE, 110, 330);
  spark_fire(SPARK_EMBER, wick.x, wick.y - 600, 12, 500, 0, -200, HUE_CARBON);
}

/* A tick of one: its stand-in is kept where the bowl is, Wick lights it in
 * passing, or melts the ice on it, and while it burns it warms and feeds him. */
static void tick_pan(struct Pan* p, int index){
  int x = p->x << 8;
  int y = (p->y - PAN_FIRE + 6) << 8;
  struct Beast* b = stand_in(&p->slot, name_pan, x, y, index);
  if (p->smoke > 0) p->smoke--;
  if (p->cools > 0) p->cools--;
  if (p->lit && p->fuel < PAN_HOLDS){
    int now = play.time % PAN_GROWS;
    p->fuel = num_min(p->fuel + PAN_HOLDS * (now + 1) / PAN_GROWS - PAN_HOLDS * now / PAN_GROWS, PAN_HOLDS);
  }
  /* An ember is taken in by any of them, lit or dark, but for one that still has
   * to cool down: its last sparks fly here. */
  if (!p->cools) flame_offer(p->x, p->y - PAN_FIRE);
  if (!b) return;
  if (p->ice){
    if (b->far < PAN_ICE_NEAR && !play.died && (saved.hue != HUE_CRYOLITE || play.ember)) pan_thaws(index, 1);
  } else if (!p->lit && b->far < PAN_TOUCH && !play.died){
    /* He brushes it. An ember has heat enough for that as well, whatever
     * fire it was. */
    if (!p->refused || !p->cools){
      if (saved.hue != HUE_CRYOLITE || play.ember) pan_warmed(index);
      else if (!p->refused) pan_refuses(p);
    }
    p->refused = 1;
  } else p->refused = 0;
  /* Aim is taken at one that is out, and fire goes past one that burns, but for
   * pale fire that can put it out. */
  b->shown = !p->lit;
  b->spent = p->lit && (!p->fickle || saved.hue != HUE_CRYOLITE);
  if (!p->lit){
    if (!p->ice && !p->cools) thing_glint(x - (PAN_RIM << 8), (p->y - PAN_FIRE) << 8, p->x);
    /* Thinner and thinner until it can be lit again. */
    if (p->smoke && play.time % (p->cools ? 5 + (PAN_COOLS - p->cools) / 80 : 5) == 0) spark_add(SPARK_DUST, x + num_spread(1500), y - 3000, num_spread(60), -160, 60, skin_mix(80, 84, 96, 0), 2);
    return;
  }
  if (play.time % 3 == 0){
    scene_edit(EDIT_POUR, p->x + num_spread(9), p->y - PAN_FIRE - 3, 3, FLAME, 56);
    spark_fire(SPARK_EMBER, x + num_spread(2600), y - 2600, 1, 200, 0, -240, HUE_CARBON);
  }
  if (b->far < PAN_WARMS){
    rime_warms();
    sound_loop(LOOP_FIRE, 190 - b->far);
  }
  if (b->far >= PAN_FEEDS || play.died) return;
  if (!play.ember){
    feed(p, x, y - 2000);
    return;
  }
  flame_gain(12);
  if (!p->fickle || !game_bites()) return;
  /* All its fire goes into him. */
  p->lit = 0;
  p->fuel = 0;
  p->cools = PAN_COOLS;
  p->smoke = PAN_COOLS;
  scene_edit(EDIT_CLEAR, p->x, p->y - PAN_FIRE - 8, 12, 0, 0);
  for (int i = 0; i < 24; i++){
    int from_x = x + num_spread(3000);
    int from_y = y - num_random(5000);
    spark_add(SPARK_GLINT, from_x, from_y, (wick.x - from_x) / 7, (wick.y - from_y) / 7, FED_FLIES + num_random(8), fire_tone(HUE_CARBON, 5 + num_random(3)), 2 + SPARK_ADD);
  }
}

/* The bowl, and its fire and light while it burns. */
static void draw_pan(struct Pan* p){
  int x = p->x << 8;
  int y = p->y << 8;
  if (!game_near(x, y - 6000, 70)) return;
  int flash = p->slot >= 0 && beasts[p->slot].kind ? beasts[p->slot].flash : 0;
  skin_open();
  skin_part(part_bowl, x, y, 0, 0, PAN_SIZE, PAN_SIZE);
  skin_close(flash);
  if (p->ice){
    /* Crooked, as it has grown in the wind, and smaller the more of it has melted. */
    int size = 90 + 70 * p->ice / PAN_ICE;
    skin_open();
    skin_part(part_crust, x, y - ((PAN_FIRE - 12) << 8), 0, p->x & 16, size, size);
    skin_close(flash);
    fire_lamp(x, y - (PAN_FIRE << 8), 16, HUE_CRYOLITE, 420);
    return;
  }
  if (!p->lit){
    /* As over a lamp that is out: it waits for a fire that stays. */
    if (!p->cools) thing_ghost(x, y - (PAN_FIRE << 8), p->x);
    return;
  }
  int waver = (num_sin(play.time * 27 + p->x * 9) + num_sin(play.time * 41 + p->x * 5)) >> 8;
  int full = p->fuel * 256 / PAN_HOLDS;
  flame_on(x, y - (PAN_FIRE << 8), 800 + full * 1300 / 256, HUE_CARBON, p->x);
  fire_lamp(x, y - ((PAN_FIRE + 10) << 8), 26 + full * 20 / 256, HUE_CARBON, 900 + full * 600 / 256 + waver * 6);
}

/* ---- The frozen ---- */

/* A creature that pale fire has frozen stiff becomes a block: once it has come
 * to rest, ice fills the place where it is, and it stays in there for a while.
 * Wick can stand on that. What falls far before it comes to rest breaks. */
#define SHELLS 8
#define SHELL_LASTS 420              /* ticks, unless it is broken first */
#define SHELL_SETTLES 3              /* ticks without moving before the ice forms */
#define SHELL_FALL 26                /* cells of fall that break it */
#define SHELL_FALL_HARM 40
/* A frozen creature and the block of ice around it. */
struct Shell {
  struct Kind* kind;                 /* of the creature in it; NULL: a free place */
  int slot;
  int x;                             /* where it is kept, 1/256 cells */
  int y;
  int ice_x;                         /* the middle of its block, cells */
  int ice_y;
  int from;                          /* the height it began to fall from */
  int still;                         /* ticks it has not moved */
  int r;                             /* cells of ice around the middle; 0 until it has formed */
};
static struct Shell shells[SHELLS];

/* A tick of one. Until the creature has come to rest it is only followed, and a
 * long fall before that harms it; then the ice forms around it and it is kept
 * in its place. When it thaws or dies the block goes, to nothing or to snow. */
static void tick_shell(struct Shell* s){
  struct Beast* b = &beasts[s->slot];
  if (b->kind != s->kind || b->doomed || b->chill < CHILL_FROZEN){
    /* It is free again, or in pieces. */
    int dead = b->kind != s->kind || b->doomed;
    if (s->r){
      scene_edit(EDIT_TURN, s->ice_x, s->ice_y, s->r + 1, ICE, dead ? SNOW : AIR);
      spark_burst(SPARK_SPARK, s->ice_x << 8, s->ice_y << 8, 14, 900, 0, -200, 30, skin_tone[C_RIME + 2], 1);
      sound_play(SFX_GLASS, 170 * heard(s->ice_x, s->ice_y) >> 8, dead ? 240 : 380);
    }
    s->kind = NULL;
    return;
  }
  if (s->r){
    b->x = s->x;
    b->y = s->y;
    b->vx = 0;
    b->vy = 0;
    return;
  }
  s->still = num_abs(b->x - s->x) + num_abs(b->y - s->y) < 200 ? s->still + 1 : 0;
  s->x = b->x;
  s->y = b->y;
  if (s->still < SHELL_SETTLES) return;
  if (b->y - s->from > SHELL_FALL << 8){
    beast_harm(b, SHELL_FALL_HARM, HUES, b->x, b->y + 256, 0, 0);
    if (!b->kind || b->doomed || b->chill < CHILL_FROZEN) return;
  }
  int x;
  int y;
  s->r = rime_block(b, &x, &y);
  s->ice_x = x >> 8;
  s->ice_y = y >> 8;
  b->chill = CHILL_FROZEN + SHELL_LASTS;
  scene_edit(EDIT_POUR, s->ice_x, s->ice_y, s->r, ICE, 256);
  sound_play(SFX_FREEZE, 200 * heard(s->ice_x, s->ice_y) >> 8, 240);
}

/* A tick of all of them, and a look at a quarter of the creatures for one that
 * has been frozen since and has no shell yet. Bosses and things that only stand
 * in for something get none. */
static void tick_shells(void){
  for (int i = 0; i < SHELLS; i++) if (shells[i].kind) tick_shell(&shells[i]);
  /* Who has been frozen since the last look? */
  for (int i = (play.time & 3); i < BEASTS; i += 4){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->chill < CHILL_FROZEN || (b->kind->flags & (KIND_BOSS | KIND_CALM))) continue;
    struct Shell* free = NULL;
    int known = 0;
    for (int k = 0; k < SHELLS; k++){
      if (!shells[k].kind) free = &shells[k];
      else if (shells[k].slot == i) known = 1;
    }
    if (known || !free) continue;
    free->kind = b->kind;
    free->slot = i;
    free->x = b->x;
    free->y = b->y;
    free->from = b->y;
    free->still = 0;
    free->r = 0;
  }
}

/* ---- The great bell ---- */

/* It is frozen into the glacier and nobody can strike it. When the hearth
 * burns again it strikes by itself, four times: the hour the vaults have been
 * waiting for. */
#define TOLLS 4
#define TOLL_FIRST 50                /* ticks after the hearth has caught fire */
#define TOLL_APART 52
static int great_x;                  /* cells; 0 if the map has none */
static int great_y;
static int hearth_burnt;             /* it did when last looked at */
static int toll_time;                /* ticks since it began to toll; 0: it does not */

/* Begins the strokes when the hearth catches fire, and gives each of them: the
 * sound, a shake, a ring from the bell and snow from the ceiling; after the last
 * one the game says what time it is. */
static void tick_toll(void){
  int burns = saved.lamps[play.stratum] & LIT_HEARTH;
  if (burns && !hearth_burnt) toll_time = 1;
  hearth_burnt = burns;
  if (!toll_time) return;
  int beat = toll_time - TOLL_FIRST;
  toll_time++;
  if (beat < 0 || beat % TOLL_APART) return;
  if (beat / TOLL_APART >= TOLLS){
    toll_time = 0;
    return;
  }
  sound_play(SFX_BELL, 256, 96);
  game_shake(500);
  if (great_x) rime_ring(great_x, great_y, 240);
  /* What the ceiling has held for years lets go. */
  for (int i = 0; i < 26; i++){
    int x = scene->view.x + num_random(SCREEN_W);
    int y = scene->view.y + num_random(SCREEN_H / 2);
    if (!IS_FIRM(CELL_MAT(world_at(x, y)))) spark_add(SPARK_FLAKE, x << 8, y << 8, num_spread(40), 60 + num_random(90), 120 + num_random(80), skin_tone[C_RIME + 2], 1);
  }
  if (beat / TOLL_APART == TOLLS - 1) game_story("Four o'clock.");
}

/* ---- Shafts ---- */

/* Pale light that falls in from outside through a gap far above. It is much
 * stronger than a lamp, so that snow under it is white, and what drifts down
 * through it glints. Nothing of it warms. */
#define SHAFTS 12
#define SHAFT_NEAR 190               /* cells beside the picture from which one still shines into it */
#define SHAFT_FLAKE 7                /* ticks between two flakes in one */
#define SHAFT_WIDE 44                /* cells to each side in which they drift */
struct Shaft {
  int x;                             /* cells: where the light seems to come from */
  int y;
  int reach;                         /* blocks at which it has faded out */
  int strength;                      /* 1024 = full; a lamp has 800 */
};
static struct Shaft shafts[SHAFTS];
static int shaft_count;

/* Its light, and now and then a flake that drifts down through it. */
static void draw_shaft(struct Shaft* f, int index){
  if (!game_near(f->x << 8, f->y << 8, SHAFT_NEAR)) return;
  scene_lamp(f->x << 8, f->y << 8, f->reach, f->strength * 196 >> 8, f->strength * 232 >> 8, f->strength);
  if ((play.time + index * 3) % SHAFT_FLAKE) return;
  int x = f->x + num_spread(SHAFT_WIDE);
  int y = f->y - 30 + num_random(50);
  if (IS_FIRM(CELL_MAT(world_at(x, y)))) return;
  spark_add(SPARK_FLAKE, x << 8, y << 8, num_spread(30), 50 + num_random(60), 140 + num_random(90), skin_tone[C_RIME + 2], 1);
}

/* ---- */

/* The first free row under the ceiling above a place. Ice does not count as a
 * ceiling if `through` is set: a bell hangs from the stone, whatever has grown
 * around it. */
static int ceiling(int x, int y, int through){
  while (y > WORLD_RIM){
    int mat = CELL_MAT(world_at(x, y - 1));
    if (IS_FIRM(mat) && !(through && (mat == ICE || mat == SNOW))) break;
    y--;
  }
  return y;
}

/* ---- Thin ice ---- */

/* A floor of thin ice that has given way stays open: who went down through it
 * and comes back another day with pale fire, which it bears, finds the way up
 * as it was left. */
#define SHEETS 8
#define SHEET 5                      /* cells a sheet of thin ice is thick */
#define SHEET_LOOKS 32               /* ticks between two looks whether they are whole */
struct Sheet {
  int x;                             /* its upper left corner, cells */
  int y;
  int w;
  int thick;
  int thing;                         /* in the map's list; -1 once it is known to be broken */
};
static struct Sheet sheets[SHEETS];
static int sheet_count;

/* Thin ice along the upper edge of a row of characters: a floor that does not
 * bear a warm body for long. */
static void lay_sheet(struct Thing* t, int number){
  if (sheet_count >= SHEETS) return;
  struct Sheet* s = &sheets[sheet_count++];
  s->x = t->x;
  s->y = t->y;
  s->w = t->value * TILE;
  s->thick = t->more ? t->more : SHEET;
  s->thing = number;
  for (int y = s->y; y < s->y + s->thick; y++)
    for (int x = s->x; x < s->x + s->w; x++) world_put(x, y, land_cell(ICE, x, y));
}

/* What broke earlier is taken out again when the stratum is entered. */
static void open_sheets(void){
  for (int i = 0; i < sheet_count; i++){
    struct Sheet* s = &sheets[i];
    if (!game_done(s->thing)) continue;
    for (int y = s->y; y < s->y + s->thick; y++)
      for (int x = s->x; x < s->x + s->w; x++) if (CELL_MAT(world_at(x, y)) == ICE) world_put(x, y, 0);
    s->thing = -1;
  }
}

/* A sheet that is whole glints, each time at another place along it: that is
 * how it is told from ice that bears. */
#define SHEET_RIM 3                  /* cells at each end where it does not */
static void tick_sheets(void){
  for (int i = 0; i < sheet_count; i++){
    struct Sheet* s = &sheets[i];
    if (s->thing < 0) continue;
    unsigned turn = (unsigned)(play.time >> 4) * 2654435761u >> 16;
    int x = s->x + SHEET_RIM + (turn + i * 11) % num_max(s->w - SHEET_RIM * 2, 1);
    if (CELL_MAT(world_at(x, s->y)) == ICE) thing_glint(x << 8, s->y << 8, i);
    if ((play.time + i) % SHEET_LOOKS || CELL_MAT(world_at(s->x + s->w / 2, s->y + s->thick / 2)) == ICE) continue;
    game_do(s->thing);
    s->thing = -1;
  }
}

/* ---- Panes ---- */

/* A pane of ice that has grown across the mouth of a niche: what lies behind it
 * is seen and not had. It is thin, and thin ice does not put up with warmth. A
 * warm fire that is spat at it, or a warm salamander that leans on it, and it
 * cracks from top to bottom; a moment later it is water and runs out. Pale fire
 * is cold and only knocks on it. One that has gone stays away, like a floor of
 * thin ice that has given way. */
#define PANES 2
#define PANE 5                       /* cells thick */
#define PANE_GIVES 26                /* ticks from the crack until it is water: as long as thin ice bears a warm body (stratum4.c) */
#define PANE_LEANS 11                /* cells from its faces within which Wick leans on it */
#define PANE_MEETS 3                 /* cells before its faces where what is spat meets it: sooner than it meets the ice */
struct Pane {
  int x;                             /* its upper left corner, cells */
  int y;
  int h;
  int gives;                         /* ticks until it is water; 0: it has no crack */
  int thing;                         /* in the map's list; -1 once it has gone */
  int slot;                          /* its stand-in, which is what a spit meets */
};
static struct Pane panes[PANES];
static int pane_count;
static char* name_pane = "rimepane";

/* Its ice is put into the world where nothing firm is: so many characters
 * high, from this corner down. */
static void lay_pane(struct Thing* t, int number){
  if (pane_count >= PANES) return;
  struct Pane* p = &panes[pane_count++];
  p->x = t->x;
  p->y = t->y;
  p->h = t->value * TILE;
  p->thing = number;
  for (int y = p->y; y < p->y + p->h; y++)
    for (int x = p->x; x < p->x + PANE; x++) if (!IS_FIRM(CELL_MAT(world_at(x, y)))) world_put(x, y, land_cell(ICE, x, y));
}

/* What gave way earlier is taken out again when the stratum is entered. */
static void open_panes(void){
  for (int i = 0; i < pane_count; i++){
    struct Pane* p = &panes[i];
    p->slot = -1;
    p->gives = 0;
    if (!game_done(p->thing)) continue;
    for (int y = p->y; y < p->y + p->h; y++)
      for (int x = p->x; x < p->x + PANE; x++) if (CELL_MAT(world_at(x, y)) == ICE) world_put(x, y, 0);
    p->thing = -1;
  }
}

/* It cracks: its ice turns white in a line from top to bottom, and PANE_GIVES
 * ticks later it is water. */
static void crack_pane(struct Pane* p){
  if (p->gives || p->thing < 0) return;
  p->gives = PANE_GIVES;
  for (int y = p->y + 3; y < p->y + p->h; y += 6){
    scene_edit(EDIT_TURN, p->x + PANE / 2, y, 2, ICE, ICE);
    spark_add(SPARK_GLINT, (p->x + PANE / 2) << 8, y << 8, num_spread(160), num_spread(160), 16, fire_tone(HUE_CRYOLITE, 5), 1 + SPARK_ADD);
  }
  sound_play(SFX_ICE, num_max(190 * heard(p->x, p->y + p->h / 2) >> 8, 60), 430 + num_random(60));
}

/* Where what is spat meets it: its ice, and PANE_MEETS cells before both faces. */
static int pane_touches(struct Beast* b, int x, int y, int r){
  struct Pane* p = &panes[b->e & (PANES - 1)];
  return num_abs(x - b->x) < ((PANE / 2 + 1 + PANE_MEETS) << 8) + r && num_abs(y - b->y) < (p->h << 7) + r;
}

/* Fire has been spat at it: a warm one cracks it; pale fire knocks, frost
 * glints where it met the ice, and the crystal of warm fire hangs there. */
static int pane_struck(struct Beast* b, int points, int hue, int x, int y){
  struct Pane* p = &panes[b->e & (PANES - 1)];
  if (hue >= HUES || p->thing < 0) return 0;
  if (hue != HUE_CRYOLITE){
    crack_pane(p);
    return 0;
  }
  sound_play(SFX_ICE, 70, 560);
  spark_burst(SPARK_GLINT, x, y, 5, 400, 0, -60, 18, fire_tone(HUE_CRYOLITE, 5), 1 + SPARK_ADD);
  game_struck(x, y);
  game_wants(HUE_CARBON);
  return 0;
}

/* A tick of one that is whole: its stand-in is kept in its middle while it is
 * near the picture; a warm Wick who has come up against it cracks it; and when
 * its time is up, or something else has broken it, it is gone for good. */
static void tick_pane(struct Pane* p, int index){
  if (p->thing < 0) return;
  int x = (p->x << 8) + PANE * 128;
  int y = (p->y << 8) + (p->h << 7);
  struct Beast* b = stand_in(&p->slot, name_pane, x, y, index);
  if (!b) return;
  b->shown = 1;
  int broken = CELL_MAT(world_at(p->x + PANE / 2, p->y + p->h / 2)) != ICE;
  int dx = (wick.x >> 8) - p->x;
  int dy = (wick.y >> 8) - p->y;
  int leans = dx >= -PANE_LEANS && dx < PANE + PANE_LEANS && dy >= 0 && dy < p->h;
  if (!p->gives && !broken){
    if (saved.hue != HUE_CRYOLITE && !play.died && !play.ember && leans) crack_pane(p);
    return;
  }
  if (!broken && --p->gives) return;
  scene_edit(EDIT_SWAP, p->x, p->y, PANE, p->h, ICE | WATER << 6);
  /* Whoever leans on it has stopped there, as before every wall that gives no
   * hold, and would stand until he lets go of the key. The wall is gone: he
   * walks on through the gap. */
  if (leans) hero_afresh(&wick);
  for (int k = 3; k < p->h; k += 5)
    spark_add(SPARK_SPARK, x, (p->y + k) << 8, num_spread(700), -num_random(500), 20 + num_random(16), skin_tone[C_RIME + 2], 1);
  sound_play(SFX_GLASS, num_max(210 * heard(x >> 8, y >> 8) >> 8, 60), 300 + num_random(60));
  game_do(p->thing);
  p->thing = -1;
  p->gives = 0;
  b->kind = NULL;
  p->slot = -1;
}

/* ---- Hatches ---- */

/* An iron grating on a hinge at the mouth of a shaft whose floor of thin ice
 * gives way. As long as the fall is the only way to what lies at the shaft's
 * foot it stands open, upright against the wall at the east end of the mouth.
 * Once a signal says that there is another way in, it falls shut as soon as
 * Wick is above the mouth and clear of it, and nobody falls down there by
 * mistake any more. Whoever comes up the shaft lifts it, and it falls shut
 * again behind him. It is iron in the world's own cells, laid by edits that
 * the world's process carries out: so the guide's way knows it too. */
#define HATCHES 2
#define HATCH 4                      /* cells thick */
#define HATCH_CLEAR 10               /* cells beside the mouth, and above where the grating stands, that Wick has left before it falls */
#define HATCH_LIFTS 44               /* cells below it from which somebody who comes up lifts it */
#define HATCH_UNKNOWN -1             /* Hatch.shut when a map has just been entered: nothing of it is in the world yet */
struct Hatch {
  int x;                             /* the upper left corner of the mouth, cells, */
  int y;
  int w;                             /* and how wide it is */
  int signal;                        /* while this is off it stands open */
  int shut;
};
static struct Hatch hatches[HATCHES];
static int hatch_count;

/* It falls shut, or is lifted: the iron is taken away where it was and built
 * where it is from now on. Loud is how much of that is heard, 0 for nothing:
 * when a map is entered it is found as it was left. */
static void move_hatch(struct Hatch* h, int shut, int loud){
  int stood = h->x + h->w - HATCH;
  if (h->shut == 0) scene_edit(EDIT_BOX, stood, h->y - h->w, HATCH, h->w, 0);
  if (h->shut == 1) scene_edit(EDIT_BOX, h->x, h->y, h->w, HATCH, 0);
  if (shut) scene_edit(EDIT_BUILD, h->x, h->y, h->w, HATCH, METAL);
  else scene_edit(EDIT_BUILD, stood, h->y - h->w, HATCH, h->w, METAL);
  h->shut = shut;
  loud = loud * heard(h->x + h->w / 2, h->y) >> 8;
  if (!loud) return;
  sound_play(SFX_CLANG, loud, shut ? 120 : 210);
  if (!shut) return;
  sound_play(SFX_LAND, loud, 200);
  for (int k = 2; k < h->w; k += 6)
    spark_add(SPARK_DUST, (h->x + k) << 8, h->y << 8, num_spread(200), -60 - num_random(120), 26 + num_random(12), skin_mix(96, 100, 112, 0), 2);
}

/* A tick of one. Shut, it waits for somebody who comes up under it. Open, it
 * falls when its signal is on and Wick is above the mouth, outside the room it
 * needs to come down. */
static void tick_hatch(struct Hatch* h){
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  int beside = x >= h->x - HATCH_CLEAR && x < h->x + h->w + HATCH_CLEAR;
  int under = beside && y >= h->y && y < h->y + HATCH + HATCH_LIFTS;
  int in_way = beside && y >= h->y - h->w - HATCH_CLEAR;
  int falls = thing_signal(h->signal) && y < h->y && !in_way && !play.died;
  if (h->shut == HATCH_UNKNOWN) move_hatch(h, falls, 0);
  else if (h->shut && under) move_hatch(h, 0, 150);
  else if (!h->shut && falls) move_hatch(h, 1, 256);
}

/* ---- What is laid into the world cell by cell ---- */

/* A girder of iron that has come down and leans from a ledge onto something
 * lower: a straight bar GIRDER cells thick, from the ledge's lip so many cells
 * to the side ("west": to the left) and so many down. Iron holds a salamander
 * at any slant, and no fire takes it away. At its foot it goes GIRDER_IN cells
 * on into what it rests on, so that no gap is left at a ragged rim; what is firm
 * stays as it is. */
#define GIRDER 5
#define GIRDER_IN 8
static void lay_girder(struct Thing* t){
  int across = t->word[0] == 'w' ? -t->value : t->value;
  int steps = num_max(t->value, t->more);
  for (int i = 0; steps && i <= steps + GIRDER_IN; i++){
    int x = t->x + across * i / steps;
    int y = t->y + t->more * i / steps;
    for (int k = 0; k < GIRDER; k++) if (!IS_FIRM(CELL_MAT(world_at(x, y + k)))) world_put(x, y + k, land_cell(METAL, x, y + k));
  }
}

/* ---- Where the guide's way does not lead ---- */

/* A box of the map that the draught is told to keep out of (draught_bar): water
 * that a warm body does not cross, and ice that only the lance opens. The way
 * that is looked for knows neither. To it water is something to swim through,
 * and a wall of ice a door that may as well be reached from its far side.
 * Two more are kept out of only for a time. A shaft of ice, until Wick has
 * pale fire: the way takes the rock behind its thin walls for a hold and
 * leads up it, where nothing else climbs. And thin ice that is the way on
 * from a room, until the lamp of that room burns: to the way a fall is the
 * shortest of all, and it would lead down past the lamp. */
#define TILL_COLD 1                  /* Shun.till: until he has pale fire; */
#define TILL_LAMP 2                  /* and from here on: until that lamp of the stratum burns, 0 .. 2 */
struct Shun {
  short x;                           /* cells: its upper left corner, */
  short y;
  short w;                           /* and its size */
  short h;
  short till;                        /* 0: for good */
};
#define SHUNS 6
static struct Shun shuns[SHUNS];
static int shun_count;

/* Is the draught to keep out of it at present? */
static int shunned(struct Shun* s){
  if (s->till >= TILL_LAMP) return !(saved.lamps[play.stratum] >> (s->till - TILL_LAMP) & 1);
  return !s->till || !(saved.salts >> HUE_CRYOLITE & 1);
}

/* The lists of what the map has are filled while its world is built, and belong
 * to that world: before the first thing of a new one they are emptied. */
static int built = -1;               /* land->built of the world they belong to */
static void new_world(void){
  if (built == land->built) return;
  built = land->built;
  bell_count = 0;
  chime_count = 0;
  pan_count = 0;
  icicle_count = 0;
  shaft_count = 0;
  sheet_count = 0;
  pane_count = 0;
  hatch_count = 0;
  shun_count = 0;
  great_x = 0;
}

/* Ten to the power of n: the place of a digit in a chime's code. */
static int ten(int n){
  int v = 1;
  while (n-- > 0) v *= 10;
  return v;
}

int rime_ice_thing(struct Thing* t, int number){
  new_world();
  if (thing_same(t->kind, "bell")){
    if (bell_count >= BELLS) return 1;
    struct Bell* l = &bells[bell_count++];
    l->x = t->x;
    l->y = ceiling(t->x, t->y, 1);
    l->note = num_clamp(t->value, 0, 7);
    l->rope = t->more;
    return 1;
  }
  if (thing_same(t->kind, "chime")){
    if (chime_count >= CHIMES) return 1;
    struct Chime* c = &chimes[chime_count++];
    int digits = 1;
    while (digits < CHIME_NOTES && t->more >= ten(digits)) digits++;
    c->x = t->x;
    c->y = t->y;
    c->signal = t->value;
    c->thing = number;
    c->opens = 0;
    c->asked = 0;
    c->sour = 0;
    c->count = digits;
    c->mixed = 0;
    for (int i = 0; i < digits; i++){
      c->notes[i] = t->more / ten(digits - 1 - i) % 10;
      c->mixed |= c->notes[i] != c->notes[0];
    }
    return 1;
  }
  if (thing_same(t->kind, "brazier")){
    if (pan_count >= PANS) return 1;
    struct Pan* p = &pans[pan_count++];
    p->x = t->x;
    p->y = land_floor(t->x, num_max(t->y - TILE, WORLD_RIM));
    p->fickle = t->value;
    p->thing = number;
    return 1;
  }
  if (thing_same(t->kind, "icicle")){
    /* A row of them: so many, so many cells apart. */
    int n = num_max(t->value, 1);
    int apart = t->more ? t->more : 13;
    for (int i = 0; i < n && icicle_count < ICICLES - 16; i++){
      struct Icicle* c = &icicles[icicle_count++];
      c->x = t->x + (i * 2 - n + 1) * apart / 2;
      c->y = ceiling(c->x, t->y, 0);
      c->size = 200 + (c->x * 37 + i * 61) % 110;
      c->map = 1;
    }
    return 1;
  }
  if (thing_same(t->kind, "shaft")){
    if (shaft_count >= SHAFTS) return 1;
    struct Shaft* f = &shafts[shaft_count++];
    f->x = t->x;
    f->y = t->y;
    f->reach = num_clamp(t->value, 1, LAMP_REACH);
    f->strength = num_clamp(t->more, 1, LAMP_MOST);
    return 1;
  }
  if (thing_same(t->kind, "greatbell")){
    great_x = t->x;
    great_y = t->y;
    return 1;
  }
  if (thing_same(t->kind, "sheet")){
    lay_sheet(t, number);
    return 1;
  }
  if (thing_same(t->kind, "pane")){
    lay_pane(t, number);
    return 1;
  }
  if (thing_same(t->kind, "girder")){
    lay_girder(t);
    return 1;
  }
  if (thing_same(t->kind, "hatch")){
    /* So many characters wide, from this corner; and the signal it waits for. */
    if (hatch_count >= HATCHES) return 1;
    struct Hatch* h = &hatches[hatch_count++];
    h->x = t->x;
    h->y = t->y;
    h->w = t->value * TILE;
    h->signal = t->more;
    h->shut = HATCH_UNKNOWN;
    return 1;
  }
  if (thing_same(t->kind, "shun")){
    /* So many characters wide and high, from this corner. */
    if (shun_count >= SHUNS) return 1;
    struct Shun* s = &shuns[shun_count++];
    s->x = t->x;
    s->y = t->y;
    s->w = t->value * TILE;
    s->h = t->more * TILE;
    /* "cold", or "lamp" and the number of one. */
    s->till = t->word[0] == 'c' ? TILL_COLD : t->word[0] ? TILL_LAMP + (t->word[4] & 3) : 0;
    return 1;
  }
  return 0;
}

void rime_ice_rest(void){
  for (int i = 0; i < ICICLES; i++) icicles[i].state = i < icicle_count ? ICICLE_HANGS : ICICLE_GONE;
  for (int i = 0; i < RINGS; i++) rings[i].reach = 0;
  for (int i = 0; i < SHELLS; i++) shells[i].kind = NULL;
  for (int i = 0; i < bell_count; i++){
    struct Bell* l = &bells[i];
    l->slot = -1;
    l->swing = 0;
    l->speed = 0;
    l->rang = -BELL_REST;
  }
  for (int i = 0; i < chime_count; i++){
    struct Chime* c = &chimes[i];
    /* A door that still waited for the picture is open when Wick wakes. */
    if (c->opens) thing_send(c->signal, 1);
    c->opens = 0;
    if (!thing_signal(c->signal)) c->got = 0;
  }
  for (int i = 0; i < WISPS; i++) wisps[i].age = 0;
  for (int i = 0; i < pan_count; i++){
    struct Pan* p = &pans[i];
    p->slot = -1;
    p->smoke = 0;
    p->ice = 0;
    p->cools = 0;
    p->fuel = PAN_HOLDS;
    /* When Tam sleeps nobody blows out his any more. */
    p->lit = p->fickle ? (saved.lamps[play.stratum] & LIT_BOSS) != 0 : game_done(p->thing);
  }
  toll_time = 0;
  hearth_burnt = saved.lamps[play.stratum] & LIT_HEARTH;
}

char* rime_shut(int signal){
  for (int i = 0; i < chime_count; i++){
    struct Chime* c = &chimes[i];
    if (c->signal != signal) continue;
    c->asked = CHIME_ASKED;
    return c->count == 1 ? "Shut. Its little bell is dark." : "Shut. Its little bells are dark.";
  }
  return "Shut. It opens from the other side.";
}

void rime_ice_enter(void){
  /* A map without any of these things never came by rime_ice_thing. */
  new_world();
  open_sheets();
  open_panes();
  for (int i = 0; i < hatch_count; i++) hatches[i].shut = HATCH_UNKNOWN;
  knocks = 0;
  knocks_told = 0;
  for (int i = 0; i < bell_count; i++) bells[i].held = 0;
  for (int i = 0; i < chime_count; i++){
    struct Chime* c = &chimes[i];
    c->got = game_done(c->thing) ? c->count : 0;
    if (c->got) thing_send(c->signal, 1);
  }
  rime_ice_rest();
}

void rime_ice_tick(void){
  for (int i = 0; i < RINGS; i++) if (rings[i].reach) spread_ring(&rings[i]);
  for (int i = 0; i < bell_count; i++) tick_bell(&bells[i], i);
  for (int i = 0; i < WISPS; i++) if (wisps[i].age) tick_wisp(&wisps[i]);
  for (int i = 0; i < chime_count; i++) tick_chime(&chimes[i]);
  for (int i = 0; i < pan_count; i++) tick_pan(&pans[i], i);
  for (int i = 0; i < ICICLES; i++) if (icicles[i].state != ICICLE_GONE) tick_icicle(&icicles[i]);
  tick_shells();
  tick_toll();
  tick_sheets();
  for (int i = 0; i < pane_count; i++) tick_pane(&panes[i], i);
  for (int i = 0; i < hatch_count; i++) tick_hatch(&hatches[i]);
  /* The draught forgets in a tick what it has been told to keep out of. */
  for (int i = 0; i < shun_count; i++) if (shunned(&shuns[i])) draught_bar(shuns[i].x, shuns[i].y, shuns[i].w, shuns[i].h);
}

void rime_ice_draw(void){
  /* The frozen are kept where they froze, whatever the ground did to them in
   * between. */
  for (int i = 0; i < SHELLS; i++){
    struct Shell* s = &shells[i];
    if (!s->kind || !s->r || beasts[s->slot].kind != s->kind) continue;
    beasts[s->slot].x = s->x;
    beasts[s->slot].y = s->y;
  }
  for (int i = 0; i < bell_count; i++) draw_bell(&bells[i]);
  for (int i = 0; i < chime_count; i++) draw_chime(&chimes[i]);
  for (int i = 0; i < WISPS; i++) if (wisps[i].age) draw_wisp(&wisps[i]);
  for (int i = 0; i < pan_count; i++) draw_pan(&pans[i]);
  if (is_fed()) fire_lamp(wick.x, wick.y, 12 + fed / 4, HUE_CARBON, 260 + fed * 8);
  for (int i = 0; i < ICICLES; i++) if (icicles[i].state != ICICLE_GONE) draw_icicle(&icicles[i]);
  for (int i = 0; i < RINGS; i++) if (rings[i].reach) draw_ring(&rings[i]);
  for (int i = 0; i < shaft_count; i++) draw_shaft(&shafts[i], i);
}

void rime_ice_dress(void){
  part_bell = skin_figure("bell");
  part_clapper = skin_figure("clapper");
  part_link = skin_figure("link");
  part_bowl = skin_figure("bowl");
  part_icicle = skin_figure("icicle");
  part_crust = skin_figure("tam-ice-c");
}

/* The stand-ins neither act nor show: what they stand for is drawn above. */
static void still(struct Beast* b){
}

void rime_ice_init(void){
  struct Kind* k;
  k = beast_kind(name_bell, 99, 3000, 0, still, still);
  k->flags = KIND_CALM | KIND_HIDDEN;
  k->touches = bell_touches;
  k->struck = bell_struck;
  k->embers = 0;
  k->motes = 0;
  k = beast_kind(name_pan, 99, 3200, 0, still, still);
  k->flags = KIND_CALM | KIND_HIDDEN;
  k->touches = pan_touches;
  k->struck = pan_struck;
  k->embers = 0;
  k->motes = 0;
  k = beast_kind(name_pane, 99, 2400, 0, still, still);
  k->flags = KIND_CALM | KIND_HIDDEN;
  k->touches = pane_touches;
  k->struck = pane_struck;
  k->embers = 0;
  k->motes = 0;
}
