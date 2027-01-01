/* The game without the machine: plays a script, or by turns with somebody who writes a
 * line at a time.
 *
 *   play [-root GEODE2] [-save DIR] [-pics DIR] [-new | -world NAME | -sand SEED [survival]] [-film N] SCRIPT
 *
 * SCRIPT - is standard input; saved games go to the directory after -save.
 *
 * With -record FILE what is done is written to a file as a recording (replay.h), and no
 * pictures are made. Use a fresh -world. Give, set pick and place may prepare the
 * start before the first tick. A later test edit, load or entry ends the recording.
 * Use -replay FILE to play it back and check the state at each checkpoint.
 *
 * With -new the game begins as a new one; with -world in that world, at its start. A
 * line is a command, # begins a comment:
 *
 *   hold KEYS SECONDS     hold keys: w a s d (walk) j (jump) r (run) e (use) l (left
 *                         button: dig, strike) p (right button: put) c (down), several at
 *                         once; - for none
 *   turn YAW PITCH        by so many degrees to the right, and up, in one soft movement
 *   face YAW PITCH        look that way: 0 east, 90 south; up is positive
 *   at X Y Z              look at a point
 *   go X Z [SECONDS]      walk towards a point until close to it (at most 20 seconds)
 *   ride X Y Z [SECONDS]  walk to a point of the body one stands on, bracing on whale calls
 *   sail X Y Z [SECONDS]  at the helm: bring oneself to a place with the ship
 *   at_whale X Y Z        look at a point of the whale
 *   cut X Y Z             look at a block of the world and dig until it is gone
 *   lay X Y Z ID          put what one holds on the block below that place; when one has been
 *                         pushed away, go back to where the last walk led, and try again
 *   carve X Y Z           look at a block of the body one stands on and dig until it is gone
 *   brace [SECONDS]       step to nearby shelter on the whale until its call passes
 *   level                 look straight ahead
 *   pixel X Y             look at what is at this place of the picture, 320 x 236
 *   film N                from now on a picture every N ticks, PICS/fNNNN.png; 0 for no more
 *   walk X Y Z [N]        the same by the shortest way over the blocks, to within N blocks
 *   tap KEYS              press and let go
 *   helm 1|0              take the helm of the ship one is on, or let go of it
 *   slot N                choose a place of the belt
 *   shot NAME             a picture, PICS/NAME.png
 *   tell                  where one is, what one has, what is near
 *   until COND [SECONDS]  wait: ground, lamp N, sun N, near X Y Z R, dry, over Y
 *                         whale (on its back), whale_at X Y Z R, heard N (sound since
 *                         launch), alive, flag MASK, pick N, world N, block X Y Z ID,
 *                         bodies N W (so many things that move are at least W wide),
 *                         thing KIND STATE (one of that kind is in that state)
 *   expect COND           test now, exiting with 1 at the end if any failed
 *   place X Y Z YAW       (for tests) be there
 *   give NAME N           (for tests) N blocks of a kind
 *   block X Y Z NAME      (for tests) a block is that
 *   fill X Y Z X Y Z NAME (for tests) all blocks from one corner to the other are that
 *   set NAME VALUE        (for tests) suns, lamps, flags, gifts, pick of this world; lift
 *                         0..8 (how much lighter the dark is shown);
 *                         "set belt 0" empties the belt
 *   enter NAME            (for tests) another world
 *   hear 0|1              tell sounds
 *   lightsum              a sum over all light of the world
 *   lightkeep FILE        write the light in the air to a file
 *   lightdiff FILE        and say where it is another now
 *   save, load
 *   ready                 print "ready": for programs that talk with this one
 *
 * In the sandbox (-sand SEED, or -sand SEED survival) all places are those of the window
 * (win.h) but where it says so:
 *
 *   sand SEED [survival]  begin a new world there
 *   goto X Z [Y]          be at a place of the world, on the ground unless it says how high
 *   realm N X Z [Y]       the same in another realm: 0 the Surface, 1 the Hollow, 2 the Edge
 *   gateway N X Z         the same as if one came out of a gate there
 *   hour N                it is that time, in 24ths of a day; 0 is sunrise, 16 sunset
 *   have ITEM N           (for tests) so many of an item, by number or by the name of a block
 *   mob KIND [N]          (for tests) that many of a kind of creature, close by
 *   weather N             0 as it comes, 1 clear, 2 clouds, 3 it falls; at once
 *   loot ITEM N           (for tests) so many of it fall out of the air three blocks ahead
 *   hurt N                (for tests) lose so many points of health
 *   nearest BLOCK [HIGH]  the three nearest of that kind that can be seen from some side, no more
 *                         than so many blocks above or below
 *   prospect STEPS        of a hundred stairs dug down from the ground, one block down for each step
 *                         and so many steps long, how many come past coal, copper, iron
 *   bar HEART LIFE MOST   (for tests) a guardian's bar for half a second
 *   sandset NAME VALUE    (for tests) tools, lantern, hearts, health, most, level, day, beaten,
 *                         sight (so many blocks one sees), lights (so many of the Eclipse are won),
 *                         beings (1: all are known, 2: some, and some only seen), hints (-1: none is needed)
 *   sandtell              where one is in the world, the hour, health and pack
 *   sandsum SEED          sums over the land of a seed (s_check.c), as geode2 sandsum prints them
 *   realm N [X Z]         to another realm: 0 the Surface, 1 the Hollow, 2 the Edge
 *   wintest N SEED        run about at random until the window has moved N times, and compare
 *                         it with one that is brought up new (wintest.c)
 *   keepcut N SEED        change and save a world N times, half of them without coming to the end
 *   sandsave, sandload    save it, go on with what is saved
 *   leave                 leave the world as the pause does; and
 *   clock N               the tick is N and the dice are fresh: what comes then has to be the same
 *                         whatever has been played before in this program (tools/host/cross.sh)
 *   key NAME [N]          press a key N times: a letter, a figure, tab enter back space, up
 *                         down left right
 *   type WORD             letter by letter
 *   point X Y             the mouse is there in the picture
 *   click X Y [right] [shift] [N]   and a button is pressed there, for N ticks
 *   wheel N               so many steps of it, towards oneself positive
 *   page NUMBER           a page of menu.h (PAGE_*) opens and gets what key, type, point and
 *                         click do, until it says that something is to be done
 *   sandshot              keep a small view of the world, as leaving it does
 *   arena, foes, ...      fights: see fights.h
 *   recipes               can everything be made, and nothing out of nothing? (recipes.h) */
#include "host.h"
#include "../../game.h"
#include "../../body.h"
#include "../../air.h"
#include "../../assets.h"
#include "../../blocks.h"
#include "../../replay.h"
#include "../../sand.h"
#include "../../menu.h"
#include "../../s_lore.h"
#include "../../far.h"
#include "../../s_mob.h"

char* fgets(char* s, int n, void* f);
char* strstr(const char* a, const char* b);
void* fdopen(int fd, const char* mode);
double strtod(const char* s, char** end);
int abs(int a);
extern int stand_in_tell;
extern int stand_in_heard[SFX_COUNT];
extern char* host_root;
extern char* host_saves;

static struct Frame frame;
static unsigned short picture[VIEW_W * VIEW_H];
static char pics[400] = ".";
static int film;                     /* a picture every so many ticks, or 0 */
static int film_count;
static int failures;
static struct Input in;
static int last_keys;
static const char* record;           /* the file a recording goes to, or 0 */
static int recording;                /* 1: it has begun */
static int whale_brace_until;        /* tick until which an active whale call needs shelter */
static int whale_last_ballast = -1;  /* ballast seen on previous tick to tell weight cuts from calls */
static int whale_last_call;
static int whale_last_breach;

static void tell_sand(void);
static void prospect(int steps);
int win_test(int shifts, unsigned seed, int every);
int keep_cut_test(int times, unsigned seed);

/* Find the active whale body, or -1 if this world has none. */
static int find_whale_body(void){
  for (int i = 0; i < BODIES_MAX; ++i) if (bodies[i].used && bodies[i].kind == BODY_WHALE) return i;
  return -1;
}

/* Convert a world point (16.16) into a body's local coordinates (16.16), inverse of body_out. */
static void body_in(struct Body* b, int wx, int wy, int wz, int* lx, int* ly, int* lz){
  int dx = wx - b->x;
  int dz = wz - b->z;
  int c = fx_cos((b->yaw & 65535) >> 4);
  int s = fx_sin((b->yaw & 65535) >> 4);
  int rx = fx_mul(dx, c) + fx_mul(dz, s);
  int rz = fx_mul(dz, c) - fx_mul(dx, s);
  *lx = rx + (b->w << FIX_SHIFT) / 2;
  *ly = wy - b->y;
  *lz = rz + (b->d << FIX_SHIFT) / 2;
}

/* Body the player currently rides (including brief air steps over its deck), or -1. */
static int riding_body(void){
  if (pl.on_body >= 0 && bodies[pl.on_body].used) return pl.on_body;
  for (int pass = 0; pass < 2; ++pass){
    for (int i = 0; i < BODIES_MAX; ++i){
      struct Body* b = &bodies[i];
      if (!b->used) continue;
      if (pass == 0 && b->kind != BODY_WHALE) continue;
      int lx, ly, lz;
      body_in(b, pl.x, pl.y, pl.z, &lx, &ly, &lz);
      if (lx >= -FIX_ONE && lx <= ((b->w + 1) << FIX_SHIFT) &&
          lz >= -FIX_ONE && lz <= ((b->d + 1) << FIX_SHIFT) &&
          ly >= -FIX_ONE && ly <= ((b->h + 4) << FIX_SHIFT)) return i;
    }
  }
  return -1;
}

/* Reset whale-call tracking after a world entry or save load. */
static void whale_watch_reset(void){
  int wi = find_whale_body();
  whale_brace_until = 0;
  whale_last_ballast = wi >= 0 ? bodies[wi].ballast : -1;
  whale_last_call = stand_in_heard[SFX_WHALE_CALL];
  whale_last_breach = stand_in_heard[SFX_WHALE_BREACH];
}

static const char* world_names[WORLD_COUNT] = {"island", "underwood", "still_sea", "drift", "works", "hush", "sampler", "ember", "nursery", "obsidian", "rind", "meadow", "hearts"};

static int pages_shown;             /* a page of the menus is open */

/* Draw what is in a frame into `picture`. */
static void render(struct Frame* f){
  g_view = f->view;
  g_sky_pix = g_view->sky;
  render_begin(&f->cam);
  models_begin(f);
  for (int i = 0; i < g_view->item_count; ++i){
    render_item(i);
    models_item(i);
  }
  render_present(picture, 0, VIEW_H);
  overlay_begin(f);
  overlay_rows(f, picture, 0, VIEW_H);
}

static void shoot(const char* path, int zoom){
  if (record) return;
  game_draw(&frame);
  if (pages_shown){
    frame.flats = 0;
    frame.box = 0;
    pages_draw(&frame);
  }
  render(&frame);
  if (sand_on && lore_wants()) lore_shot(picture);
  host_png(path, picture, VIEW_W, VIEW_H, zoom);
}

/* A great light that crosses the world, or a star that falls, is what everybody at the
 * machine turns to. Each is told of when it was in plain view for a moment, whichever way
 * the player looked. */
#define CALLS 8
struct Call {
  int x;                             /* where it goes down */
  int z;
  int first;                         /* where it was first and last seen from here: angles */
  int last;
  int to;                            /* and where it went down, as an angle and in blocks */
  int far;
  int up;
};
static struct Call calls[CALLS];     /* since the last "tell" */
static int calls_seen;

/* Is nothing before a place, seen from the eye? */
static int in_sight(int x, int y, int z){
  int ex = pl.x;
  int ey = pl.y + pl.eye;
  int ez = pl.z;
  int far = fx_near_hypot(fx_near_hypot(x - ex, z - ez), y - ey);
  int steps = (far >> (FIX_SHIFT - 1)) + 1;
  for (int i = 1; i < steps; ++i){
    double part = (double)i / steps;
    int type = world_get((ex + (int)((x - ex) * part)) >> FIX_SHIFT, (ey + (int)((y - ey) * part)) >> FIX_SHIFT, (ez + (int)((z - ez) * part)) >> FIX_SHIFT);
    if (g_blocks[type].flags & BF_SOLID) return 0;
  }
  return 1;
}

static void watch_calls(void){
  int at[3];
  int to[3];
  if (!spark_calling(at, to) || pl.wet == 2 || !in_sight(at[0], at[1], at[2])) return;
  int now = fx_atan2(at[2] - pl.z, at[0] - pl.x);
  struct Call* c = calls_seen ? &calls[calls_seen - 1] : 0;
  if (!c || c->x != to[0] || c->z != to[2]){
    if (calls_seen == CALLS) return;
    c = &calls[calls_seen++];
    c->x = to[0];
    c->z = to[2];
    c->first = now;
  }
  c->last = now;
  c->to = fx_atan2(to[2] - pl.z, to[0] - pl.x);
  c->far = fx_near_hypot(to[0] - pl.x, to[2] - pl.z) >> FIX_SHIFT;
  c->up = (to[1] - pl.y) >> FIX_SHIFT;
}

/* One tick with these keys down. */
static void tick(int keys, int turn, int look){
  if (pages_shown){
    in.held = keys;
    in.pressed = keys & ~last_keys;
    last_keys = keys;
    g_ticks += 1;
    int what = pages_tick(&in);
    if (what) printf("the page says %d\n", what);
    if (what == PAGES_WORLD && pages_world()) printf("no world\n");
    if (what) pages_shown = 0;
    in.scroll = 0;
    in.key = 0;
    in.cross = 0;
    return;
  }
  in.held = keys;
  in.pressed = keys & ~last_keys;
  in.turn = turn;
  in.look = look;
  last_keys = keys;
  if (record){
    if (!recording) replay_begin();
    recording = 1;
    replay_note(&in);
  }
  game_tick(&in);
  watch_calls();
  in.slot = 0;
  in.scroll = 0;
  in.key = 0;
  in.cross = 0;
  int wi = find_whale_body();
  if (wi >= 0){
    int calls = stand_in_heard[SFX_WHALE_CALL];
    int breaches = stand_in_heard[SFX_WHALE_BREACH];
    int ball = bodies[wi].ballast;
    if (calls != whale_last_call || breaches != whale_last_breach){
      if (ball == whale_last_ballast && ball > 0 && riding_body() == wi) whale_brace_until = g_ticks + 132;
    }
    whale_last_call = calls;
    whale_last_breach = breaches;
    whale_last_ballast = ball;
  }
  if (film && g_ticks % film == 0){
    char path[600];
    sprintf(path, "%s/film%04d.png", pics, film_count++);
    shoot(path, 1);
  }
}

/* A key of the sandbox by its name, down for four ticks. */
static void press_key(const char* name){
  int key = name[1] ? 0 : name[0];
  int hold = 0;
  int cross = 0;
  if (!strcmp(name, "tab")) key = KEY_TAB;
  if (!strcmp(name, "enter")) key = UI_KEY_ENTER;
  if (!strcmp(name, "back")) key = UI_KEY_BACK;
  if (!strcmp(name, "space")) key = ' ';
  if (!strcmp(name, "right")) cross = 1;
  if (!strcmp(name, "left")) cross = 2;
  if (!strcmp(name, "down")) cross = 4;
  if (!strcmp(name, "up")) cross = 8;
  if (key == KEY_TAB || key == 'b') hold = IN_PALETTE;
  if (key == 'm') hold = IN_MAP;
  if (key == 'n') hold = IN_BOOK;
  if (key == 'v') hold = IN_PICK;
  if (key == 'g') hold = IN_BUILD;
  if (key == 'u') hold = IN_UNDO;
  if (key == 'y') hold = IN_REDO;
  if (key == 'h') hold = IN_BARE;
  if (key == 'z') hold = IN_ROOT;
  if (key == 'x') hold = IN_BELL;
  if (key == 't') hold = IN_TIME;
  if (key == 'f') hold = IN_FLY;
  if (key == 'e' || key == UI_KEY_ENTER) hold = IN_USE;
  if (key == 'p' || key == UI_KEY_BACK) hold = IN_MENU;
  if (key == 'w') hold = IN_FORWARD;
  if (key == 'a') hold = IN_LEFT;
  if (key == 's') hold = IN_BACK;
  if (key == 'd') hold = IN_RIGHT;
  if (key >= '1' && key <= '9') in.slot = key - '0';
  in.key = key;
  for (int i = 0; i < 4; ++i){
    in.cross = cross;
    tick(hold, 0, 0);
  }
  tick(0, 0, 0);
}

/* The controls that letters stand for. */
static int keys_of(const char* s){
  int k = 0;
  for (; *s; ++s){
    if (*s == 'w') k |= IN_FORWARD;
    if (*s == 's') k |= IN_BACK;
    if (*s == 'a') k |= IN_LEFT;
    if (*s == 'd') k |= IN_RIGHT;
    if (*s == 'j') k |= IN_JUMP;
    if (*s == 'r') k |= IN_RUN;
    if (*s == 'e') k |= IN_USE;
    if (*s == 'l') k |= IN_DIG;
    if (*s == 'p') k |= IN_PUT;
    if (*s == 'c') k |= IN_DOWN;
    if (*s == 'f') k |= IN_FLY;
    if (*s == 'b') k |= IN_PALETTE;
    if (*s == 't') k |= IN_TIME;
    if (*s == 'z') k |= IN_ROOT;
    if (*s == 'x') k |= IN_BELL;
  }
  return k;
}

static int wrap(int a){ return ((a + 32768) & 65535) - 32768; }

/* Turn to a heading (65536 to the turn) within some ticks, holding keys. */
static void turn_to(int yaw, int pitch, int keys){
  for (int i = 0; i < 40; ++i){
    int dy = wrap(yaw - pl.yaw);
    int dp = pitch - pl.pitch;
    if (fx_abs(dy) < 4 && fx_abs(dp) < 4) break;
    tick(keys, fx_abs(dy) < 600 ? dy : dy / 4, fx_abs(dp) < 600 ? dp : dp / 4);
  }
}

static const char* block_name(int type);
static int block_number(const char* name);

/* How many bits are set. */
static int bits(unsigned v){
  int n = 0;
  for (; v; v &= v - 1) n += 1;
  return n;
}

/* Say in words what somebody at the keys would know. */
static void tell(void){
  printf("at %.2f %.2f %.2f, looking %d degrees, %d up; lamp %.1f of 12; %s%s%s\n", pl.x / 65536.0, pl.y / 65536.0, pl.z / 65536.0,
         pl.yaw * 360 / 65536, pl.pitch * 360 / 65536, pl.lamp / 65536.0, pl.ground ? "standing" : pl.climbing ? "climbing" : pl.wet ? "in water" : "in the air",
         pl.wet == 2 ? ", under water" : "", pl.lost ? ", the lamp is OUT" : "");
  printf("belt:");
  for (int i = 0; i < BELT; ++i) if (st.count[i]) printf(" %s%d %s x%d%s", i == st.slot ? "[" : "", i + 1, block_name(st.kind[i]), st.count[i], i == st.slot ? "]" : "");
  printf("; pick %d\n", st.pick);
  static const char* winds[8] = {"east", "south-east", "south", "south-west", "west", "north-west", "north", "north-east"};
  for (int i = 0; i < calls_seen; ++i){
    struct Call* c = &calls[i];
    printf("a great light crossed the sky: first seen in the %s, last in the %s; it went down in the %s, some %d blocks from here%s\n",
           winds[((c->first + 256) & 4095) >> 9], winds[((c->last + 256) & 4095) >> 9], winds[((c->to + 256) & 4095) >> 9], (c->far + 5) / 10 * 10,
           c->up > 12 ? ", higher up" : c->up < -12 ? ", lower down" : "");
  }
  calls_seen = 0;
  if (pl.refused) printf("what you put under yourself falls to dust\n");
  int aimed = pl.aim_body >= 0 && pl.aim ? BODY_AT(&bodies[pl.aim_body], pl.aim_x, pl.aim_y, pl.aim_z) : world_get(pl.aim_x, pl.aim_y, pl.aim_z);
  if (pl.aim) printf("aiming at %s%s, %s\n", block_name(aimed), pl.aim_body >= 0 ? " of something that moves" : "", pl.aim == 2 ? "which this pick does not cut" : "within reach");
  if (pl.edge) printf("they stand at an edge and look down over it; an outline shows where the block in the hand would go, before their feet\n");
  if (pl.helm >= 0) printf("a helm is here%s\n", pl.steers ? ", and they hold it" : "");
  if (game_choosing()) printf("the world is dim, and the other burning lamps shine through the walls%s\n", game_choosing() == 2 ? "; one of them is before you, and E is shown" : "");
  else if (thing_near) printf("E would use something here (%s)\n", thing_near->kind == THING_LAMP ? thing_near->state ? "a burning lamp post" : "a dark lamp post" : thing_near->kind == THING_SHARD ? "a hanging light" : thing_near->kind == THING_MOTE || thing_near->kind == THING_KEEPSAKE ? "something small that shines" : "something large");
  if (!thing_near && player_touches()) printf("E would touch the %s\n", block_name(world_get(pl.aim_x, pl.aim_y, pl.aim_z)));
  printf("here: %d lamps, %d suns, %d motes\n", bits((unsigned)HERE->lamps), bits((unsigned)HERE->suns), bits((unsigned)HERE->motes));
}

/* Is a condition true? */
/* So many of an item there are anywhere: with the player, in chests, lying about, left behind, built into
 * the land or a ship, in all realms. */
static int goods(int item){
  int n = pack_goods(item) + loot_goods(item, 0) + body_goods(item, 0) + keep_goods(item);
  if (item == BLOCK_DOOR) n += keep_goods(BLOCK_DOOR_OPEN);
  for (int r = SB_SURFACE; r <= SB_EDGE; ++r){
    keep_realm(r);
    n += body_goods(item, 1) + grave_goods(item);
    if (r != win_realm) n += loot_goods(item, 1);
  }
  keep_realm(win_realm);
  return n;
}

static int holds(char* s){
  double v[4] = {0, 0, 0, 0};
  char word[32];
  int n = 0;
  while (*s == ' ') ++s;
  while (*s && *s != ' ' && *s != '\n' && n < 31) word[n++] = *s++;
  word[n] = 0;
  for (int i = 0; i < 4; ++i) v[i] = strtod(s, &s);
  if (!strcmp(word, "ground")) return pl.ground;
  if (!strcmp(word, "whale")) return pl.on_body >= 0 && bodies[pl.on_body].kind == BODY_WHALE;
  if (!strcmp(word, "whale_at")){
    int wi = find_whale_body();
    if (wi < 0) return 0;
    int wx, wy, wz;
    body_out(&bodies[wi], (int)(v[0] * 65536), (int)(v[1] * 65536), (int)(v[2] * 65536), &wx, &wy, &wz);
    int dx = wx - pl.x;
    int dy = wy - pl.y;
    int dz = wz - pl.z;
    return fx_near_hypot(fx_near_hypot(dx, dz), dy) < (int)(v[3] * 65536);
  }
  if (!strcmp(word, "thing")){
    for (int i = 0; i < thing_count; ++i) if (things[i].kind == (int)v[0] && things[i].state == (int)v[1]) return 1;
    return 0;
  }
  if (!strcmp(word, "bodies")){
    /* Exactly so many things that move and are at least so wide. */
    int count = 0;
    for (int i = 0; i < BODIES_MAX; ++i) count += bodies[i].used && bodies[i].w >= (int)v[1];
    return count == (int)v[0];
  }
  if (!strcmp(word, "pack")) return pack_count((int)v[0]) == (int)v[1];
  if (!strcmp(word, "had")) return (sb.had[(int)v[0] >> 5] >> ((int)v[0] & 31) & 1) == (unsigned)v[1];
  if (!strcmp(word, "goods")){
    int n = goods((int)v[0]);
    if (n != (int)v[1]) printf("%d of item %d: pack %d, about %d, ships %d, land and chests %d\n", n, (int)v[0], pack_goods((int)v[0]), loot_goods((int)v[0], 0), body_goods((int)v[0], 0), keep_goods((int)v[0]));
    return n == (int)v[1];
  }
  if (!strcmp(word, "heard")) return v[0] >= 0 && v[0] < SFX_COUNT && stand_in_heard[(int)v[0]] > 0;
  if (!strcmp(word, "dry")) return !pl.wet;
  if (!strcmp(word, "alive")) return !pl.lost;
  if (!strcmp(word, "lamp")) return HERE->lamps >> (int)v[0] & 1;
  if (!strcmp(word, "sun")) return HERE->suns >> (int)v[0] & 1;
  if (!strcmp(word, "flag")) return (HERE->flags & (int)v[0]) != 0;
  if (!strcmp(word, "pick")) return st.pick >= (int)v[0];
  if (!strcmp(word, "over")) return pl.y >= (int)(v[0] * 65536);
  if (!strcmp(word, "world")) return st.world == (int)v[0];
  if (!strcmp(word, "block")) return world_get((int)v[0], (int)v[1], (int)v[2]) == (int)v[3];
  if (!strcmp(word, "near")){
    int dx = pl.x - (int)(v[0] * 65536);
    int dy = pl.y - (int)(v[1] * 65536);
    int dz = pl.z - (int)(v[2] * 65536);
    return fx_near_hypot(fx_near_hypot(dx, dz), dy) < (int)(v[3] * 65536);
  }
  printf("unknown condition %s\n", word);
  return 0;
}

/* Walk to a point: turn towards it and go; a jump when something is in the way. */
static void go(double x, double z, double most){
  int tx = (int)(x * 65536);
  int tz = (int)(z * 65536);
  int stuck = 0;
  int before = 0x7FFFFFFF;
  for (int i = 0; i < (int)(most * 60); ++i){
    int dx = tx - pl.x;
    int dz = tz - pl.z;
    int far = fx_near_hypot(dx, dz);
    if (far < 13000) break;
    int dy = wrap((fx_atan2(dz, dx) << 4) - pl.yaw);
    if (i % 20 == 0){
      stuck = before - far < 6000 ? stuck + 1 : 0;
      before = far;
    }
    int keys = fx_abs(dy) < 6000 ? IN_FORWARD : 0;
    if (stuck && i % 40 < 20) keys |= IN_JUMP;
    tick(keys, dy / 3, -pl.pitch / 8);
    if (stuck > 6) break;
  }
  tick(0, 0, 0);
}

/* Nearest shelter spot (under bone ribs or beside blossom trunks) in whale-local 16.16 coords. */
static void whale_shelter_pt(int lx, int ly, int lz, int* sx, int* sz){
  double x = lx / 65536.0;
  double y = ly / 65536.0;
  double z = lz / 65536.0;
  double bx = x;
  double bz = 7.5;
  if (y < 7.0){
    bx = x < 12.0 ? 11.5 : 13.5;
    bz = 9.2;
  } else if (z < 3.8 && y < 11.2){
    bx = x < 14.2 ? 14.6 : (x > 22.0 ? 21.5 : x);
    bz = 2.4;
  } else if (z > 11.2 && y < 11.2){
    bx = x < 14.2 ? 14.6 : (x > 22.0 ? 21.5 : x);
    bz = 12.6;
  } else if (z < 3.8 && x >= 7.5 && x <= 12.5){
    bx = x < 8.5 ? 8.5 : (x > 11.5 ? 11.5 : x);
    bz = 2.4;
  } else if (z > 11.2 && x >= 7.5 && x <= 12.5){
    bx = x < 8.5 ? 8.5 : (x > 11.5 ? 11.5 : x);
    bz = 12.6;
  } else {
    if (x < 14.5){ bx = 11.5; bz = z < 7.5 ? 5.6 : 9.4; }
    else if (x < 19.5){ bx = 17.5; bz = 8.6; }
    else { bx = 21.5; bz = 6.6; }
  }
  *sx = (int)(bx * 65536.0);
  *sz = (int)(bz * 65536.0);
}

/* One closed-loop steering tick towards a local point on body b, purely through struct Input. */
static void body_step_towards(struct Body* b, int tx, int ty, int tz, int jump){
  int wx, wy, wz;
  body_out(b, tx, ty, tz, &wx, &wy, &wz);
  int dx = wx - pl.x;
  int dz = wz - pl.z;
  int dy = wrap((fx_atan2(dz, dx) << 4) - pl.yaw);
  int dp = -900 - pl.pitch;
  int keys = fx_abs(dy) < 5500 ? IN_FORWARD : 0;
  if (jump) keys |= IN_JUMP;
  tick(keys, fx_clamp(dy / 2, -2600, 2600), fx_clamp(dp / 4, -800, 800));
}

/* Is local position (lx, ly, lz) on the whale exposed to rolls/heaves/gusts? */
static int whale_exposed(int lx, int ly, int lz){
  if (ly >= (7 << FIX_SHIFT)) return 1;
  return lx >= (12 << FIX_SHIFT) && lx < (16 << FIX_SHIFT) && lz >= (7 << FIX_SHIFT) && lz < (9 << FIX_SHIFT);
}

/* Should the player hold shelter on the whale right now? */
static int whale_bracing(struct Body* b, int lx, int ly, int lz){
  if (b->kind != BODY_WHALE || b->ballast <= 0) return 0;
  if (!whale_exposed(lx, ly, lz)) return 0;
  return g_ticks < whale_brace_until;
}

/* Look at a point. */
static void look_at(double x, double y, double z){
  int dx = (int)(x * 65536) - pl.x;
  int dy = (int)(y * 65536) - pl.y - pl.eye;
  int dz = (int)(z * 65536) - pl.z;
  int up = fx_atan2(dy, fx_hypot(dx, dz));
  turn_to(fx_atan2(dz, dx) << 4, (up > 2048 ? up - 4096 : up) << 4, 0);
}

static int walk(int x, int y, int z, int near);

static int stood[3];                 /* where the last "walk" has led to */

/* Dig at a block until it is gone; whoever has been blown or pushed away goes back to where
 * they stood. Returns 0 if it does not go. */
/* At the helm of a ship: bring the one who holds it to a place, however the ship lay before.
 * It goes on for a while when the keys are let go, so they are let go in time. 0 if the helm
 * was lost, or the time was not enough. */
#define STOPS 34                     /* ticks of its pace that a ship still goes, on the level and up */
#define STOPS_UP 17
static int sail(double x, double y, double z, double seconds){
  for (int t = 0; t < seconds * 60; ++t){
    if (!pl.steers) return 0;
    struct Body* ship = &bodies[pl.helm];
    int dx = (int)(x * 65536) - pl.x;
    int dy = (int)(y * 65536) - pl.y;
    int dz = (int)(z * 65536) - pl.z;
    int far = fx_near_hypot(dx, dz);
    int pace = fx_near_hypot(ship->vx, ship->vz);
    int off = far > 40000 ? wrap((fx_atan2(dz, dx) << 4) - pl.yaw) : 0;
    int keys = 0;
    if (far < 50000 && fx_abs(dy) < 30000 && pace < 900 && fx_abs(ship->vy) < 900) return 1;
    if (far > 40000 && fx_abs(off) < 2500 && far > pace * STOPS) keys |= IN_FORWARD;
    if (dy - ship->vy * STOPS_UP > 20000) keys |= IN_JUMP;
    if (dy - ship->vy * STOPS_UP < -20000) keys |= IN_DOWN;
    tick(keys, fx_abs(off) < 600 ? off : off / 6, 0);
  }
  return 0;
}

static int cut(int x, int y, int z){
  for (int i = 0; i < 8 && world_get(x, y, z) != BLOCK_AIR; ++i){
    look_at(x + 0.5, y + 0.5, z + 0.5);
    tick(0, 0, 0);
    if (!pl.aim || pl.aim_x != x || pl.aim_y != y || pl.aim_z != z){
      /* Back to the place; if that does not help, something has grown before it. */
      if (i & 1) for (int k = 0; k < 24; ++k) tick(IN_DIG, 0, 0);
      else walk(stood[0], stood[1], stood[2], 0);
      continue;
    }
    for (int k = 0; k < 90 && world_get(x, y, z) != BLOCK_AIR; ++k) tick(IN_DIG, 0, 0);
    tick(0, 0, 0);
  }
  return world_get(x, y, z) == BLOCK_AIR;
}

/* Put what is in the hand to a place, on the block below it, until it is there: only while
 * one looks at that side, or it would go somewhere else. Returns 0 if it never is. */
static int lay(int x, int y, int z, int type){
  for (int i = 0; i < 8; ++i){
    look_at(x + 0.5, y - 0.01, z + 0.5);
    tick(0, 0, 0);
    if (!pl.aim || pl.aim_x != x || pl.aim_y != y - 1 || pl.aim_z != z){
      for (int k = 0; k < 20; ++k) tick(0, 0, 0);
      walk(stood[0], stood[1], stood[2], 0);
      continue;
    }
    for (int k = 0; k < 4; ++k) tick(IN_PUT, 0, 0);
    tick(0, 0, 0);
    if (world_get(x, y, z) == type) return 1;
    for (int k = 0; k < 24; ++k) tick(0, 0, 0);
  }
  return 0;
}

/* Hold shelter on the whale until the active call ends (or for `secs` if > 0). */
static void brace_on_whale(double secs){
  int end_tick = secs > 0 ? g_ticks + (int)(secs * 60 + 0.5) : whale_brace_until;
  if (end_tick <= g_ticks){ tick(0, 0, 0); return; }
  while (g_ticks < end_tick && !pl.lost){
    int bi = riding_body();
    if (bi < 0 || bodies[bi].kind != BODY_WHALE){ tick(0, 0, 0); continue; }
    int lx, ly, lz;
    body_in(&bodies[bi], pl.x, pl.y, pl.z, &lx, &ly, &lz);
    if (!whale_exposed(lx, ly, lz)){ tick(0, 0, 0); continue; }
    int sx, sz;
    whale_shelter_pt(lx, ly, lz, &sx, &sz);
    int far = fx_near_hypot(sx - lx, sz - lz);
    if (far > 26000) body_step_towards(&bodies[bi], sx, ly, sz, 0);
    else tick(0, 0, 0);
    if (secs <= 0 && whale_brace_until > end_tick) end_tick = whale_brace_until;
  }
  tick(0, 0, 0);
}

/* Walk to a local point on the body currently ridden, steering every tick and bracing on whale calls. */
static int ride_to(double x, double y, double z, double most, int line_no){
  int tx = (int)(x * 65536.0);
  int ty = (int)(y * 65536.0);
  int tz = (int)(z * 65536.0);
  int limit = (int)((most > 0 ? most : 22.0) * 60.0);
  int cap = limit + 2400;
  int stuck = 0;
  int before = 0x7FFFFFFF;
  int move_ticks = 0;
  for (int i = 0; i < cap && move_ticks < limit; ++i){
    if (pl.lost) return 0;
    int bi = riding_body();
    if (bi < 0){
      if (pl.y < (30 << FIX_SHIFT)){
        printf("line %d: ride fell off body before reaching %.1f %.1f %.1f\n", line_no, x, y, z);
        return 0;
      }
      tick(0, 0, 0);
      continue;
    }
    struct Body* b = &bodies[bi];
    int lx, ly, lz;
    body_in(b, pl.x, pl.y, pl.z, &lx, &ly, &lz);
    if (whale_bracing(b, lx, ly, lz)){
      int sx, sz;
      whale_shelter_pt(lx, ly, lz, &sx, &sz);
      if (fx_near_hypot(sx - lx, sz - lz) > 26000) body_step_towards(b, sx, ly, sz, 0);
      else tick(0, 0, 0);
      stuck = 0;
      before = 0x7FFFFFFF;
      continue;
    }
    int far = fx_near_hypot(tx - lx, tz - lz);
    if (far < 36000 && fx_abs(ty - ly) < 140000){
      tick(0, 0, 0);
      return 1;
    }
    if (pl.climbing && ty < ly - 32768){
      /* Let go of a trunk or rope we brushed past while heading down. */
      tick(IN_DOWN, 0, 0);
      continue;
    }
    move_ticks += 1;
    if (move_ticks % 24 == 0){
      stuck = before - far < 6000 ? stuck + 1 : 0;
      before = far;
    }
    int want_jump = stuck >= 2 && (move_ticks % 24 < 6) && (ty >= ly - 32768 || far >= 131072);
    body_step_towards(b, tx, ty, tz, want_jump);
  }
  int bi = riding_body();
  if (bi >= 0){
    int lx, ly, lz;
    body_in(&bodies[bi], pl.x, pl.y, pl.z, &lx, &ly, &lz);
    printf("line %d: ride timed out going to %.1f %.1f %.1f (at %.1f %.1f %.1f)\n", line_no, x, y, z, lx / 65536.0, ly / 65536.0, lz / 65536.0);
  } else printf("line %d: ride timed out going to %.1f %.1f %.1f\n", line_no, x, y, z);
  return 0;
}

/* Aim at block (bx, by, bz) of the ridden body and dig until it is air, bracing if the whale calls. */
static int carve_block(int bx, int by, int bz, int line_no){
  int bi = riding_body();
  if (bi < 0){
    printf("line %d: carve %d %d %d while not on a body\n", line_no, bx, by, bz);
    return 0;
  }
  int home_lx, home_ly, home_lz;
  body_in(&bodies[bi], pl.x, pl.y, pl.z, &home_lx, &home_ly, &home_lz);
  int aim_miss = 0;
  for (int i = 0; i < 600; ++i){
    if (pl.lost) return 0;
    bi = riding_body();
    if (bi < 0) return 0;
    struct Body* b = &bodies[bi];
    if (bx < 0 || by < 0 || bz < 0 || bx >= b->w || by >= b->h || bz >= b->d) return 1;
    if (BODY_AT(b, bx, by, bz) == BLOCK_AIR){
      tick(0, 0, 0);
      return 1;
    }
    int lx, ly, lz;
    body_in(b, pl.x, pl.y, pl.z, &lx, &ly, &lz);
    if (whale_bracing(b, lx, ly, lz)){
      int sx, sz;
      whale_shelter_pt(lx, ly, lz, &sx, &sz);
      if (fx_near_hypot(sx - lx, sz - lz) > 26000) body_step_towards(b, sx, ly, sz, 0);
      else tick(0, 0, 0);
      aim_miss = 0;
      continue;
    }
    /* If bracing pulled us out of digging range, return to our carving spot first. */
    if (fx_near_hypot(home_lx - lx, home_lz - lz) > 48000){
      body_step_towards(b, home_lx, home_ly, home_lz, 0);
      aim_miss = 0;
      continue;
    }
    int y_off = aim_miss > 20 ? 56000 : FIX_HALF;
    int wx, wy, wz;
    body_out(b, (bx << FIX_SHIFT) + FIX_HALF, (by << FIX_SHIFT) + y_off, (bz << FIX_SHIFT) + FIX_HALF, &wx, &wy, &wz);
    int dx = wx - pl.x;
    int dy_w = wy - pl.y - pl.eye;
    int dz = wz - pl.z;
    int up = fx_atan2(dy_w, fx_hypot(dx, dz));
    int want_yaw = (fx_atan2(dz, dx) << 4) & 65535;
    int want_pitch = (up > 2048 ? up - 4096 : up) << 4;
    int d_yaw = wrap(want_yaw - pl.yaw);
    int d_pitch = want_pitch - pl.pitch;
    int aimed = fx_abs(d_yaw) < 1600 && fx_abs(d_pitch) < 1600;
    if (aimed && (pl.aim_body != bi || pl.aim_x != bx || pl.aim_y != by || pl.aim_z != bz)) aim_miss += 1;
    else aim_miss = 0;
    tick(aimed ? IN_DIG : 0, fx_clamp(d_yaw / 2, -2600, 2600), fx_clamp(d_pitch / 2, -2000, 2000));
  }
  printf("line %d: carve timed out on %d %d %d\n", line_no, bx, by, bz);
  return 0;
}

/* ---- finding the way ----
 *
 * walk X Y Z: the shortest way on foot over the blocks as they are now, a step of one up
 * or any drop down at a time, climbing where there is something to climb; then it is
 * gone, as somebody at the keys would. */
#define CELLS 7372800                /* 240 * 240 * 128 */
static unsigned char* way;           /* how a cell was reached: 1..4 from a side, 5 from below (climbing); 0 not */
static signed char* way_dy;
static int* way_queue;

static int solid(int x, int y, int z){ return g_blocks[world_get(x, y, z)].flags & BF_SOLID; }
static int stand(int x, int y, int z){ return !solid(x, y, z) && !solid(x, y + 1, z) && (solid(x, y - 1, z) || world_get(x, y, z) == BLOCK_WATER); }
#define CELL_NO(x, y, z) (((x) * 240 + (z)) * 128 + (y))

/* Would one have to step over a railing with nothing behind it? Nobody does (player.c). */
static int railed_off(int x, int y, int z, int d){
  if (!(g_blocks[world_get(x, y, z)].flags & BF_RAIL)) return 0;
  for (int k = -3; k <= 1; ++k) if (solid(x + dir_x[d], y + k, z + dir_z[d])) return 0;
  return 1;
}

/* Go to a place on foot. 1 if one got there. */
static int walk_by(int tx, int ty, int tz, int near, int climbing){
  if (!way){
    way = malloc(CELLS);
    way_dy = malloc(CELLS);
    way_queue = malloc(CELLS * 4);
  }
  memset(way, 0, CELLS);
  int sx = pl.x >> 16;
  int sy = (pl.y + 2000) >> 16;
  int sz = pl.z >> 16;
  for (int k = 0; k < 3 && !stand(sx, sy, sz); ++k) sy -= 1;
  int in_at = 1;
  int out_at = 0;
  int found = -1;
  way_queue[0] = CELL_NO(sx, sy, sz);
  way[way_queue[0]] = 9;
  while (out_at < in_at && found < 0){
    int c = way_queue[out_at++];
    int y = c % 128;
    int z = c / 128 % 240;
    int x = c / 128 / 240;
    if (abs(x - tx) <= near && abs(z - tz) <= near && abs(y - ty) <= 1 + near) found = c;
    for (int d = 0; d < 4; ++d){
      int nx = x + dir_x[d];
      int nz = z + dir_z[d];
      if (nx < 1 || nz < 1 || nx > 238 || nz > 238) continue;
      int ny = y;
      if (solid(nx, y, nz)){
        if (railed_off(nx, y, nz, d)) continue;
        if (solid(x, y + 2, z) || !stand(nx, y + 1, nz)){
          /* Up something that can be climbed. */
          if (!climbing || !(g_blocks[world_get(nx, y, nz)].flags & BF_CLIMB)) continue;
          int top = y + 1;
          while (top < 125 && solid(nx, top, nz) && !solid(x, top + 1, z)) ++top;
          if (!stand(nx, top, nz)) continue;
          ny = top;
        } else ny = y + 1;
      } else {
        if (solid(nx, y + 1, nz)) continue;
        while (ny > 1 && !stand(nx, ny, nz)) --ny;
        if (ny <= 1) continue;
      }
      int n = CELL_NO(nx, ny, nz);
      if (way[n]) continue;
      way[n] = (unsigned char)(d + 1);
      way_dy[n] = (signed char)(ny - y);
      way_queue[in_at++] = n;
    }
  }
  if (found < 0) return 0;
  /* Back along it, then forward. */
  static int steps[20000];
  int count = 0;
  for (int c = found; way[c] != 9 && count < 20000;){
    steps[count++] = c;
    int d = way[c] - 1;
    int y = c % 128 - way_dy[c];
    int z = c / 128 % 240 - dir_z[d];
    int x = c / 128 / 240 - dir_x[d];
    c = CELL_NO(x, y, z);
  }
  for (int i = count - 1; i >= 0; --i){
    int x = (steps[i] / 128 / 240 << 16) + 32768;
    int z = (steps[i] / 128 % 240 << 16) + 32768;
    int y = steps[i] % 128 << 16;
    int patience = 60 + (y > pl.y + 70000 ? (y - pl.y) / 2000 : 0) + (pl.y > y ? (pl.y - y) / 8000 : 0);
    int last = i == 0;
    for (int k = 0; k < patience; ++k){
      int dx = x - pl.x;
      int dz = z - pl.z;
      int far = fx_near_hypot(dx, dz);
      if (far < (last ? 12000 : 26000) && abs(pl.y - y) < 20000) break;
      int dy = wrap((fx_atan2(dz, dx) << 4) - pl.yaw);
      int keys = fx_abs(dy) < 5000 ? IN_FORWARD : 0;
      if (pl.wet) keys |= pl.y < y ? IN_JUMP : 0;
      tick(keys, dy / 2, -pl.pitch / 8);
    }
    if (pl.lost) return 0;
  }
  tick(0, 0, 0);
  return 1;
}

/* On foot if that is possible, else climbing as well. */
static int walk(int x, int y, int z, int near){
  return walk_by(x, y, z, near, 0) || (!pl.lost && walk_by(x, y, z, near, 1));
}

/* Turn so that what is at a place of the picture comes into its middle. */
static void look_at_pixel(double px, double py){
  int pitch = fx_clamp(pl.pitch >> 4, -PITCH_MAX, PITCH_MAX);
  int right = (int)(px * 65536) - (VIEW_W / 2 << FIX_SHIFT);
  int above = (VIEW_H / 2 << FIX_SHIFT) - (int)(py * 65536);
  int forward = FOCAL * fx_cos(pitch) - fx_mul(above, fx_sin(pitch));
  int up = FOCAL * fx_sin(pitch) + fx_mul(above, fx_cos(pitch));
  int turn = fx_atan2(right >> 4, forward >> 4);
  int tilt = fx_atan2(up >> 4, fx_hypot(right >> 4, forward >> 4));
  turn_to((pl.yaw + (turn << 4)) & 65535, (tilt > 2048 ? tilt - 4096 : tilt) << 4, 0);
}

/* The recording is complete. */
static void write_record(void){
  unsigned* words;
  int n = replay_end(&words);
  void* out = fopen(record, "wb");
  if (!out || (int)fwrite(words, 4, n, out) != n) exit(2);
  fclose(out);
  printf("%s: %u ticks, %d bytes\n", record, words[1], n * 4);
}

/* Keep the light of the world in a file, or compare it with one that was kept: how many
 * cells of air and how many corners of faces that can be seen have another light now, and
 * how far off the worst is. */
static void compare_light(const char* path, int keep){
  void* f = fopen(path, keep ? "wb" : "rb");
  unsigned all = MAP_RECORDS << COLUMN_SHIFT;
  if (!f){
    printf("lightkeep, lightdiff: cannot open %s\n", path);
    failures += 1;
    return;
  }
  if (keep){
    fwrite(g_lite, 2, all, f);
    fwrite(g_vert, 2, all, f);
    fclose(f);
    return;
  }
  unsigned short* was = malloc(all * 4);
  if (fread(was, 2, all * 2, f) != all * 2) printf("lightdiff: %s is too short\n", path);
  fclose(f);
  int sun = 0, glow = 0, most = 0, hue = 0, open = 0;
  int corners = 0, corner_most = 0, seen = 0, worst = 0;
  for (int z = 0; z < WORLD_W; ++z) for (int x = 0; x < WORLD_W; ++x){
    int base = CELL(x, z) << COLUMN_SHIFT;
    for (int y = 0; y < WORLD_H; ++y){
      int a = was[base + y];
      int b = g_lite[base + y];
      if (!(b & LITE_BLOCKED)) open += 1;
      if ((a ^ b) & 0xDE00) sun += 1;
      int d = LITE_GLOW(b) - LITE_GLOW(a);
      if (d){
        glow += 1;
        if (abs(d) > abs(most)) most = d;
      } else if (LITE_GLOW(a) && LITE_HUE(a) != LITE_HUE(b)) hue += 1;
      if (g_vox[base + y] == BLOCK_AIR || x == 0 || z == 0 || x == WORLD_W - 1 || z == WORLD_W - 1 || y == 0 || y == WORLD_H - 1) continue;
      /* The corners of the faces towards what can be looked through. */
      for (int side = 0; side < 6; ++side){
        static int dx[6] = {1, -1, 0, 0, 0, 0};
        static int dy[6] = {0, 0, 0, 0, 1, -1};
        static int dz[6] = {0, 0, 1, -1, 0, 0};
        int next = world_get(x + dx[side], y + dy[side], z + dz[side]);
        if (g_look[next] == LOOK_SOLID || next == g_vox[base + y]) continue;
        for (int c = 0; c < 8; ++c){
          if (dx[side] && (c & 1) != (dx[side] > 0)) continue;
          if (dz[side] && (c >> 1 & 1) != (dz[side] > 0)) continue;
          if (dy[side] && (c >> 2) != (dy[side] > 0)) continue;
          int at = base + (c & 1) * 128 + (c >> 1 & 1) * 4096 + y + (c >> 2);
          seen += 1;
          if (was[all + at] == g_vert[at]) continue;
          corners += 1;
          int off = (g_vert[at] & 63) - (was[all + at] & 63);
          if (abs(off) > abs(corner_most)) corner_most = off;
          if (((was[all + at] ^ g_vert[at]) >> 10) != 0) worst += 1;
        }
      }
    }
  }
  free(was);
  printf("light: %d cells with air; sun or stop another in %d, glow in %d (at most by %d of 31), only the hue in %d\n", open, sun, glow, most, hue);
  printf("corners: %d of %d seen are others (glow at most by %d of 63), %d of them in sun or openness\n", corners, seen, corner_most, worst);
}

#include "sand_names.h"
#include "recipes.h"
#include "fights.h"

static void command(char* line, int number){
  char* p = line;
  char word[32];
  char arg[300];
  int n = 0;
  while (*p == ' ') ++p;
  if (*p == '#' || *p == '\n' || !*p) return;
  while (*p && *p != ' ' && *p != '\n' && n < 31) word[n++] = *p++;
  word[n] = 0;
  while (*p == ' ') ++p;
  char* rest = p;
  n = 0;
  while (*p && *p != ' ' && *p != '\n' && n < 299) arg[n++] = *p++;
  arg[n] = 0;
  double v[5] = {0, 0, 0, 0, 0};
  char* q = rest;
  for (int i = 0; i < 5; ++i) v[i] = strtod(q, &q);
  double after = strtod(p, 0);
  /* What no player can do is not in a recording; it ends there. That a script saves the
   * game is left out. */
  if (recording && !strcmp(word, "save")) return;
  if (recording && (!strcmp(word, "load") || !strcmp(word, "enter") || !strcmp(word, "place") || !strcmp(word, "give") || !strcmp(word, "block") || !strcmp(word, "fill") || !strcmp(word, "set"))){
    write_record();
    exit(failures != 0);
  }
  if (!strcmp(word, "hold")){
    int k = keys_of(arg);
    for (int i = 0; i < (int)(after * 60 + 0.5); ++i) tick(k, 0, 0);
    tick(0, 0, 0);
  } else if (!strcmp(word, "tap")){
    tick(0, 0, 0);
    for (int i = 0; i < 4; ++i) tick(keys_of(arg), 0, 0);
    tick(0, 0, 0);
  } else if (!strcmp(word, "helm")){
    /* A ship can be jostled out of one's hands: whether one has it is seen here, not guessed. */
    if (pl.steers != (v[0] != 0)) for (int i = 0; i < 4; ++i) tick(IN_USE, 0, 0);
    tick(0, 0, 0);
    if (pl.steers != (v[0] != 0)){
      printf("line %d: the helm is %s\n", number, pl.steers ? "still held" : "out of reach");
      tell();
      failures += 1;
    }
    } else if (!strcmp(word, "turn")) turn_to((pl.yaw + (int)(v[0] * 65536 / 360)) & 65535, fx_clamp(pl.pitch + (int)(v[1] * 65536 / 360), -15400, 15400), 0);
  else if (!strcmp(word, "face")) turn_to((int)(v[0] * 65536 / 360) & 65535, (int)(v[1] * 65536 / 360), 0);
  else if (!strcmp(word, "pixel")) look_at_pixel(v[0], v[1]);
  else if (!strcmp(word, "level")) turn_to(pl.yaw, 0, 0);
  else if (!strcmp(word, "film")){
    film = (int)v[0];
    film_count = 0;
  } else if (!strcmp(word, "at")){
    look_at(v[0], v[1], v[2]);
  } else if (!strcmp(word, "sail")){
    if (!sail(v[0], v[1], v[2], v[3] > 0 ? v[3] : 60)){
      printf("line %d: the ship did not get there: %s", number, rest);
      tell();
      failures += 1;
    }
  } else if (!strcmp(word, "at_whale")){
    int whale = find_whale_body();
    int x, y, z;
    if (whale >= 0){
      body_out(&bodies[whale], (int)(v[0] * 65536), (int)(v[1] * 65536), (int)(v[2] * 65536), &x, &y, &z);
      look_at(x / 65536.0, y / 65536.0, z / 65536.0);
    }
  } else if (!strcmp(word, "cut")){
    if (!cut((int)v[0], (int)v[1], (int)v[2])){
      printf("line %d: is still there: %s", number, rest);
      tell();
      failures += 1;
    }
  } else if (!strcmp(word, "lay")){
    if (!lay((int)v[0], (int)v[1], (int)v[2], (int)v[3])){
      printf("line %d: could not be put there: %s", number, rest);
      tell();
      failures += 1;
    }
  } else if (!strcmp(word, "go")) go(v[0], v[1], v[2] > 0 ? v[2] : 20);
  else if (!strcmp(word, "ride")){
    if (!ride_to(v[0], v[1], v[2], v[3], number)) failures += 1;
  } else if (!strcmp(word, "carve")){
    if (!carve_block((int)v[0], (int)v[1], (int)v[2], number)) failures += 1;
  } else if (!strcmp(word, "brace")){
    brace_on_whale(v[0]);
  } else if (!strcmp(word, "walk")){
    for (int i = 0; i < 3; ++i) stood[i] = (int)v[i];
    if (!walk((int)v[0], (int)v[1], (int)v[2], (int)v[3])){
      printf("line %d: no way on foot to %d %d %d from %.1f %.1f %.1f\n", number, (int)v[0], (int)v[1], (int)v[2], pl.x / 65536.0, pl.y / 65536.0, pl.z / 65536.0);
      failures += 1;
    }
  } else if (!strcmp(word, "slot")){
    in.slot = (int)v[0];
    tick(0, 0, 0);
  } else if (!strcmp(word, "shot")){
    char path[600];
    sprintf(path, "%s/%s.png", pics, arg);
    shoot(path, 3);
  } else if (!strcmp(word, "tell")) tell();
  else if (!strcmp(word, "until")){
    int most = !strncmp(rest, "whale_at", 8) ? 12000 : 1200;
    int i = 0;
    while (i < most && !holds(rest)){
      tick(0, 0, 0);
      i += 1;
    }
    if (i == most){
      printf("line %d: never came: %s", number, rest);
      failures += 1;
    }
  } else if (!strcmp(word, "expect")){
    if (!holds(rest)){
      printf("line %d: is not so: %s", number, rest);
      tell();
      failures += 1;
    }
  } else if (!strcmp(word, "place")) player_place((int)(v[0] * 65536), (int)(v[1] * 65536), (int)(v[2] * 65536), (int)(v[3] * 65536 / 360) & 65535);
  else if (!strcmp(word, "give")) belt_add(block_number(arg), (int)after);
  else if (!strcmp(word, "block")){
    for (int i = 0; i < 3; ++i) strtod(rest, &rest);
    while (*rest == ' ') ++rest;
    n = 0;
    while (*rest && *rest != ' ' && *rest != '\n') arg[n++] = *rest++;
    arg[n] = 0;
    set_block((int)v[0], (int)v[1], (int)v[2], block_number(arg));
  } else if (!strcmp(word, "fill")){
    double far[3];
    for (int i = 0; i < 3; ++i) strtod(rest, &rest);
    for (int i = 0; i < 3; ++i) far[i] = strtod(rest, &rest);
    while (*rest == ' ') ++rest;
    n = 0;
    while (*rest && *rest != ' ' && *rest != '\n') arg[n++] = *rest++;
    arg[n] = 0;
    edit_begin();
    for (int z = (int)v[2]; z <= (int)far[2]; ++z) for (int x = (int)v[0]; x <= (int)far[0]; ++x) for (int y = (int)v[1]; y <= (int)far[1]; ++y) set_block(x, y, z, block_number(arg));
    edit_end();
  } else if (!strcmp(word, "set")){
    if (!strcmp(arg, "suns")) HERE->suns = (int)after;
    if (!strcmp(arg, "lamps")) HERE->lamps = (unsigned)after;
    if (!strcmp(arg, "flags")) HERE->flags = (int)after;
    if (!strcmp(arg, "gifts")) st.gifts = (int)after;
    if (!strcmp(arg, "pick")) st.pick = (int)after;
    if (!strcmp(arg, "lift")) air_lift((int)after);
    if (!strcmp(arg, "light")) pl.lamp = (int)(after * 65536);
    if (!strcmp(arg, "belt")) for (int i = 0; i < BELT; ++i) st.count[i] = 0;
    if (!strcmp(arg, "book")) st.book_have = (unsigned)after;
    if (!strcmp(arg, "book_seen")) st.book_seen = (unsigned)after;
  } else if (!strcmp(word, "enter")){
    st.free = 0;
    for (int w = 0; w < WORLD_COUNT; ++w) if (!strcmp(arg, world_names[w])) realm_enter(w, MARK_START, 0);
    whale_watch_reset();
  } else if (!strcmp(word, "fly")){
    pl.flying ^= 1;
  } else if (!strcmp(word, "lightsum")){
    unsigned sum = 1;
    unsigned plain = 1;              /* without the hues, which of two equal lights may give */
    unsigned blocks = 1;
    for (int z = 0; z < WORLD_W; ++z) for (int x = 0; x < WORLD_W; ++x){
      int c = CELL(x, z);
      for (int y = 0; y < WORLD_H; ++y) sum = (sum ^ g_lite[(c << COLUMN_SHIFT) + y]) * 16777619u, sum = (sum ^ g_vert[(c << COLUMN_SHIFT) + y]) * 16777619u;
      for (int y = 0; y < WORLD_H; ++y) blocks = (blocks ^ g_vox[(c << COLUMN_SHIFT) + y]) * 16777619u;
      for (int y = 0; y < WORLD_H; ++y) plain = (plain ^ (g_lite[(c << COLUMN_SHIFT) + y] & 0xFE1F)) * 16777619u;
      for (int k = 0; k < FACE_WORDS; ++k) sum = (sum ^ g_face[(c << FACE_SHIFT) + k]) * 16777619u;
    }
    printf("light %08x, without hues %08x, %d sources, blocks %08x\n", sum, plain, g_lighting->sources, blocks);
  } else if (!strcmp(word, "lightkeep") || !strcmp(word, "lightdiff")) compare_light(arg, word[5] == 'k');
  else if (!strcmp(word, "hear")) stand_in_tell = (int)v[0];
  else if (!strcmp(word, "save")) save_write();
  else if (!strcmp(word, "load")){
    if (save_read()) printf("nothing saved\n");
    else {
      int x = st.x;
      int y = st.y;
      int z = st.z;
      int yaw = st.yaw;
      realm_enter(st.world, MARK_LAMP, HERE->lamp);
      player_place(x, y, z, yaw);
      whale_watch_reset();
    }
  } else if (!strcmp(word, "sand")){
    sand_new(0, "TEST", (unsigned)v[0], strstr(rest, "survival") ? SB_SURVIVAL : SB_CREATIVE, SB_NORMAL);
  } else if (!strcmp(word, "leave")) sand_leave();
  else if (!strcmp(word, "clock")){
    g_ticks = (int)v[0];
    g_seed = 12345;
  } else if (!strcmp(word, "goto")){
    sand_travel(win_realm, (int)v[0], (int)v[2], (int)v[1]);
    for (int i = 0; i < 60; ++i) tick(0, 0, 0);
  } else if (!strcmp(word, "realm")){
    sand_travel((int)v[0], (int)v[1], (int)v[3], (int)v[2]);
    for (int i = 0; i < 60; ++i) tick(0, 0, 0);
  } else if (!strcmp(word, "gateway")){
    gate_try((int)v[0], (int)v[1], (int)v[2]);
    for (int i = 0; i < 60; ++i) tick(0, 0, 0);
  } else if (!strcmp(word, "hour")) sky_hour((int)(v[0] * DAY_TICKS / 24));
  else if (!strcmp(word, "have")){
    int item = arg[0] >= '0' && arg[0] <= '9' ? atoi(arg) : block_number(arg);
    pack_add(item, after > 0 ? (int)after : 1);
  } else if (!strcmp(word, "die")){
    sand_hurt(1000, pl.x, pl.z, 0);
    for (int i = 0; i < 210; ++i) tick(0, 0, 0);
  } else if (!strcmp(word, "tograve")){
    if (sb.grave.realm >= 0){
      sand_travel(sb.grave.realm, sb.grave.X, sb.grave.y, sb.grave.Z);
      for (int i = 0; i < 110; ++i) tick(0, 0, 0);
    }
  } else if (!strcmp(word, "stow")){
    /* stow X Y Z ITEM N: as if it had been in the chest there from the beginning. */
    unsigned words[24];
    for (int i = 0; i < 24; ++i) words[i] = 0;
    for (int i = 0; i < 4; ++i) strtod(rest, &rest);
    words[0] = (unsigned)v[3] | (unsigned)atoi(rest) << 16;
    keep_note(win_x + (int)v[0], (int)v[1], win_z + (int)v[2], NOTE_CHEST, words, 24);
  } else if (!strcmp(word, "shut")){
    if (pack_open()) press_key("b");
  } else if (!strcmp(word, "gift")){
    int item = arg[0] >= '0' && arg[0] <= '9' ? atoi(arg) : block_number(arg);
    pack_give(item, after > 0 ? (int)after : 1);
  } else if (!strcmp(word, "mob")){
    for (int i = 0; i < (v[1] > 1 ? (int)v[1] : 1); ++i) mob_new((int)v[0], pl.x + look_x * 6 + i * FIX_ONE, pl.y, pl.z + look_z * 6);
  } else if (!strcmp(word, "weather")){
    sb.weather = (int)v[0];
    for (int i = 0; i < 900; ++i){
      g_ticks += 1;
      weather_tick();
    }
    sky_hour(sb.time);
  } else if (!strcmp(word, "loot")){
    int item = arg[0] >= '0' && arg[0] <= '9' ? atoi(arg) : block_number(arg);
    loot(pl.x + look_x * 3, pl.y + FIX_ONE * 2, pl.z + look_z * 3, item, after > 0 ? (int)after : 1);
  } else if (!strcmp(word, "hurt")){
    pl.safe = 0;
    sand_hurt((int)v[0], pl.x - look_x, pl.z - look_z, 6000);
  } else if (!strcmp(word, "prospect")) prospect(fx_clamp((int)v[0], 1, 60));
  else if (!strcmp(word, "nearest")){
    int type = block_number(arg);
    int px = pl.x >> 16, py = pl.y >> 16, pz = pl.z >> 16, high = after > 0 ? (int)after : 12;
    int last = -1;
    for (int n = 0; n < 3; ++n){
      int best = 1 << 30, bx = 0, by = 0, bz = 0;
      for (int z = 4; z < WORLD_W - 4; ++z) for (int x = 4; x < WORLD_W - 4; ++x) for (int y = py - high > 2 ? py - high : 2; y <= py + high && y < WORLD_H - 2; ++y){
        if (world_get(x, y, z) != type) continue;
        int far = (x - px) * (x - px) + (z - pz) * (z - pz) + 2 * (y - py) * (y - py);
        if (far <= last || far >= best) continue;
        int open = 0;
        for (int d = 0; d < 6; ++d) open |= !(g_blocks[world_get(x + dir_x[d], y + dir_y[d], z + dir_z[d])].flags & BF_SOLID);
        if (open){ best = far; bx = x; by = y; bz = z; }
      }
      if (best == 1 << 30) break;
      last = best;
      printf("%s at %d %d %d, %d away\n", arg, bx, by, bz, (int)fx_isqrt(best));
    }
  } else if (!strcmp(word, "bar")){
    for (int i = 0; i < 30; ++i){
      sand_hud_guard((int)v[0], (int)v[1], (int)v[2]);
      tick(0, 0, 0);
    }
  } else if (!strcmp(word, "sandset")){
    int n = (int)after;
    if (!strcmp(arg, "tools")) sb.tools = n;
    if (!strcmp(arg, "lantern")) sb.lantern = n;
    if (!strcmp(arg, "hearts")) sb.hearts = n;
    if (!strcmp(arg, "health")) sb.health = n;
    if (!strcmp(arg, "most")) sb.most = n;
    if (!strcmp(arg, "level")) sb.level = n;
    if (!strcmp(arg, "day")) sb.day = n;
    if (!strcmp(arg, "beaten")) sb.beaten = n;
    if (!strcmp(arg, "lights")) eclipse_wins(n);
    if (!strcmp(arg, "sight")) sand_sight(n);
    if (!strcmp(arg, "beings")) for (int i = 0; i < 24; ++i) sb.beings[i] = (unsigned char)(n == 2 ? i % 3 ? i % 5 ? 1 : 255 : 0 : n ? 255 : 0);
    if (!strcmp(arg, "hints")) sb.hints = n;
  } else if (!strcmp(word, "sandsum")){
    unsigned sums[SUM_WORDS];
    int count = sand_check((unsigned)v[0], sums);
    for (int i = 0; i < count; i += 3) printf("sandsum: %x %x %x\n", sums[i], sums[i + 1], sums[i + 2]);
  } else if (!strcmp(word, "wintest")) failures += win_test((int)v[0], (unsigned)v[1], (int)v[2]);
  else if (!strcmp(word, "realm")){
    sand_travel((int)v[0], (int)v[1], 0, (int)v[2]);
    for (int i = 0; i < 60; ++i) tick(0, 0, 0);
  } else if (!strcmp(word, "keepcut")) failures += keep_cut_test((int)v[0], (unsigned)v[1]);
  else if (!strcmp(word, "sandtell")) tell_sand();
  else if (!strcmp(word, "key")) for (int i = 0; i < (after > 1 ? (int)after : 1); ++i) press_key(arg);
  else if (!strcmp(word, "type")){
    for (char* c = arg; *c; ++c){
      char one[2] = {*c, 0};
      press_key(one);
    }
  } else if (!strcmp(word, "point") || !strcmp(word, "click")){
    int right = strstr(rest, "right") != 0;
    int shift = strstr(rest, "shift") ? IN_RUN : 0;
    int n = (int)v[2] > 1 ? (int)v[2] : 1;
    in.point_x = (int)v[0];
    in.point_y = (int)v[1];
    tick(shift, 0, 0);
    if (word[0] == 'c'){
      in.key = right ? KEY_CLICK_RIGHT : KEY_CLICK_LEFT;
      for (int i = 0; i < n; ++i) tick(shift | (right ? IN_PUT : IN_DIG), 0, 0);
      tick(0, 0, 0);
    }
  } else if (!strcmp(word, "wheel")){
    in.scroll = (int)v[0];
    tick(0, 0, 0);
  } else if (!strcmp(word, "page")){
    pages_shown = 1;
    pages_open((int)v[0], 1);
  } else if (!strcmp(word, "sandshot")){
    game_draw(&frame);
    frame.flats = 0;
    frame.box = 0;
    render(&frame);
    pages_shot(picture);
  } else if (!strcmp(word, "recipes")) failures += recipes_check();
  else if (!strcmp(word, "autosave")) sand_save();                     /* as the game does by itself: a little in every tick from now on */
  else if (!strcmp(word, "sandsave")){
    /* To its end, as when somebody leaves: for a save that is cut short there is keepcut. */
    sand_save();
    keep_flush();
  }
  else if (!strcmp(word, "sandload")){
    /* As if the program had been begun anew: what is not saved is lost. */
    win_leave();
    if (sand_load(0, 1)) printf("nothing saved\n");
  } else if (!strcmp(word, "ready")){
    printf("ready\n");
    fflush(0);
  } else if (!fight_command(word, arg, v, after, rest)){
    printf("line %d: unknown command %s\n", number, word);
    failures += 1;
  }
}

/* The state of the sandbox in a few lines. */
static void tell_sand(void){
  printf("world %d %.1f %d (window %.1f %.1f), realm %d, biome %d, day %d hour %.1f, health %d of %d%s, tools %d, tiles to come %d\n",
    win_x + (pl.x >> 16), pl.y / 65536.0, win_z + (pl.z >> 16), pl.x / 65536.0, pl.z / 65536.0, win_realm,
    terra_biome(win_x + (pl.x >> 16), win_z + (pl.z >> 16)), sb.day, sb.time * 24.0 / DAY_TICKS, sb.health, sb.most, pl.lost ? " LOST" : "", sb.tools, win_waiting());
  printf("pack:");
  for (int i = 0; i < PACK; ++i) if (sb.pack[i].count) printf(" %d:%s%s x%d", i, i == sb.slot ? ">" : "", item_name(sb.pack[i].item), sb.pack[i].count);
  printf("\n");
  struct Where at;
  for (int n = 0; n < GRAVES; ++n) if (grave_at(n, &at)) printf("a grave at %d %d %d\n", at.X, at.y, at.Z);
}

int main(int argc, char** argv){
  static char line[1000];
  const char* script = 0;
  int world = -1;
  int sand_seed = -1;
  int sand_mode = SB_CREATIVE;
  int fresh = 0;
  char* replay = 0;
  char* root = ".";
  for (int i = 1; i < argc; ++i){
    if (!strcmp(argv[i], "-root") && i + 1 < argc) root = argv[++i];
    else if (!strcmp(argv[i], "-save") && i + 1 < argc) host_saves = argv[++i];
    else if (!strcmp(argv[i], "-pics") && i + 1 < argc) sprintf(pics, "%s", argv[++i]);
    else if (!strcmp(argv[i], "-film") && i + 1 < argc) film = atoi(argv[++i]);
    else if (!strcmp(argv[i], "-record") && i + 1 < argc) record = argv[++i];
    else if (!strcmp(argv[i], "-replay") && i + 1 < argc) replay = argv[++i];
    else if (!strcmp(argv[i], "-new")) fresh = 1;
    else if (!strcmp(argv[i], "-sand") && i + 1 < argc){
      sand_seed = atoi(argv[++i]);
      if (i + 1 < argc && !strcmp(argv[i + 1], "survival")){
        ++i;
        sand_mode = SB_SURVIVAL;
      }
    }
    else if (!strcmp(argv[i], "-world") && i + 1 < argc){
      ++i;
      for (int w = 0; w < WORLD_COUNT; ++w) if (!strcmp(argv[i], world_names[w])) world = w;
    } else script = argv[i];
  }
  if (!script && !replay){
    printf("usage: play [-root GEODE2] [-pics DIR] [-new | -world NAME | -free SEED] [-film N] SCRIPT   (see tools/host/play.c)\n");
    return 2;
  }
  host_root = root;
  fx_init();
  if (world_init() || win_init() || far_init() || light_init() || tables_init() || render_init() || textures_load(SET_STORY, "/geode2/data/textures.dat") || textures_load(SET_SAND, "/geode2/data/sand.dat") ||
      models_load("/geode2/data/models.dat") || icons_load("/geode2/data/icons.dat") || sand_icons_load("/geode2/data/sandicons.dat") || held_load("/geode2/data/held.dat") || book_load("/geode2/data/book.dat") || overlay_init() || body_init()) return 2;
  edit_clear();
  if (replay){
    int at = replay_play(replay);
    if (at) printf("%s: %s %d\n", replay, at < 0 ? "cannot be played" : "is another game before tick", at);
    else printf("%s: as recorded\n", replay);
    return at != 0;
  }
  if (sand_seed >= 0){
    if (sand_new(0, "TEST", (unsigned)sand_seed, sand_mode, SB_NORMAL)) return 2;
  } else if (world >= 0){
    save_new();
    st.world = world;
    st.pick = 1;
    pl.lamp = lamp_full();
    if (realm_enter(world, MARK_START, 0)) return 2;
  } else if (fresh || save_read()) game_new(0);
  else {
    int x = st.x;
    int y = st.y;
    int z = st.z;
    int yaw = st.yaw;
    if (realm_enter(st.world, MARK_LAMP, HERE->lamp)) return 2;
    player_place(x, y, z, yaw);
    pl.lamp = lamp_full();
  }
  whale_watch_reset();
  void* file = strcmp(script, "-") ? fopen(script, "r") : fdopen(0, "r");
  if (!file) return 2;
  int number = 0;
  while (fgets(line, 1000, file)){
    number += 1;
    if (!strncmp(line, "quit", 4)) break;
    command(line, number);
  }
  if (record) write_record();
  if (failures) printf("%d failures\n", failures);
  return failures != 0;
}

/* Somebody who digs a stair with a small pick sees the blocks beside, below and before it. */
static void prospect(int steps){
  static const short ores[3] = {BLOCK_COAL_ORE, BLOCK_COPPER_ORE, BLOCK_IRON_ORE};
  static const signed char ways[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
  int found[3] = {0, 0, 0};
  int first[3] = {0, 0, 0};
  int stairs = 0;
  for (int i = 0; i < 100; ++i){
    int x = 66 + i % 5 * 24;
    int z = 66 + i / 5 % 5 * 24;
    int dx = i / 25 == 0 ? 1 : i / 25 == 1 ? -1 : 0;
    int dz = i / 25 == 2 ? 1 : i / 25 == 3 ? -1 : 0;
    int y = WORLD_H - 2;
    while (y > 2 && (!(g_blocks[world_get(x, y - 1, z)].flags & BF_SOLID) || g_blocks[world_get(x, y - 1, z)].dig == DIG_WOOD || (g_blocks[world_get(x, y - 1, z)].flags & BF_BURNS))) y -= 1;
    if (g_blocks[world_get(x, y, z)].flags & BF_LIQUID) continue;
    stairs += 1;
    int seen[3] = {0, 0, 0};
    for (int s = 1; s <= steps && y - s > 2; ++s) for (int up = 0; up < 3; ++up) for (int k = 0; k < 6; ++k){
      int type = world_get(x + dx * s + ways[k][0], y - s + up + ways[k][1], z + dz * s + ways[k][2]);
      for (int o = 0; o < 3; ++o) if (type == ores[o] && !seen[o]) seen[o] = s;
    }
    for (int o = 0; o < 3; ++o) if (seen[o]){
      found[o] += 1;
      first[o] += seen[o];
    }
  }
  printf("of %d stairs of %d steps: coal %d%% (step %d), copper %d%% (step %d), iron %d%% (step %d)\n", stairs, steps, found[0] * 100 / fx_max(stairs, 1), first[0] / fx_max(found[0], 1),
         found[1] * 100 / fx_max(stairs, 1), first[1] / fx_max(found[1], 1), found[2] * 100 / fx_max(stairs, 1), first[2] / fx_max(found[2], 1));
}

/* ---- names of blocks, for people ---- */
#include "block_names.h"

static const char* block_name(int type){
  if (sand_on) return type >= 0 && type < 256 ? sand_list[type] : "?";
  return type >= 0 && type < BLOCK_COUNT ? block_names[type] : "?";
}

static int block_number(const char* name){
  if (sand_on) for (int i = 0; i < 256; ++i) if (!strcmp(name, sand_list[i])) return i;
  for (int i = 0; i < BLOCK_COUNT && !sand_on; ++i) if (!strcmp(name, block_names[i])) return i;
  printf("no block is called %s\n", name);
  return 0;
}
