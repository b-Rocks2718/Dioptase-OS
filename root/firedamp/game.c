/* The game: time, camera, messages, what is on the screen besides the world, and
 * the way from one place to the next; see game.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "edit.h"
#include "grip.h"
#include "land.h"
#include "light.h"
#include "shade.h"
#include "skin.h"
#include "scene.h"
#include "crew.h"
#include "fire.h"
#include "spark.h"
#include "flow.h"
#include "beast.h"
#include "spit.h"
#include "mote.h"
#include "mist.h"
#include "flame.h"
#include "sight.h"
#include "thing.h"
#include "draught.h"
#include "strata.h"
#include "input.h"
#include "hud.h"
#include "board.h"
#include "sound.h"
#include "script.h"
#include "words.h"
#include "save.h"
#include "screens.h"
#include "deep.h"
#include "rival.h"
#include "crucible.h"
#include "sign.h"
#include "teach.h"
#include "game.h"

struct Look* game_look;
struct Ui* game_ui;
struct Ui* game_cards;

static struct Pad pad;
static int special_held;
static int special_now;
static int aim_x;
static int aim_y;
static int running = 1;

/* ---- The camera ---- */

static int camera_x;                 /* middle of the picture, 1/256 cells */
static int camera_y;
static int lead_x;                   /* how far it looks ahead */
static int lead_y;
static int peek;                     /* ticks up or down has been held while standing */

/* The picture's corner stays inside the world, and inside an arena. */
static int fit(int at, int size, int from, int to){
  if (to - from < size) return (from + to - size) / 2;
  return num_clamp(at, from, to - size);
}

/* The part of the world that is in the picture: around the camera, inside the edges of
 * the map, and trembling if something has shaken it. The far view moves a quarter as
 * fast. */
static void place_view(void){
  int x0 = WORLD_RIM;
  int y0 = WORLD_RIM;
  int x1 = (land->width << TILE_SHIFT) - WORLD_RIM;
  int y1 = world->height - WORLD_RIM;
  int x = fit((camera_x >> 8) - SCREEN_W / 2, SCREEN_W, x0, x1);
  int y = fit((camera_y >> 8) - SCREEN_H / 2, SCREEN_H, y0, y1);
  if (play.shake > 100){
    x = num_clamp(x + num_spread(play.shake >> 8), x0, x1 - SCREEN_W);
    y = num_clamp(y + num_spread(play.shake >> 8), y0, y1 - SCREEN_H);
  }
  scene->view.x = x;
  scene->view.y = y;
  scene->view.far_x = x / 4 + play.far[0];
  scene->view.far_y = num_clamp(y * (VISTA_H - SCREEN_H) / num_max(world->height - SCREEN_H, 1) + play.far[1], 0, VISTA_H - SCREEN_H);
}

/* The picture shows more of what is above Wick than of the ground it runs on. */
#define ABOVE 5400
#define PAN_MOST 1500                /* how far it goes in a tick on its way to show something, and back */

/* What is to be watched: see game_watch in game.h. */
#define WATCH_X (124 << 8)           /* so far from him, and he is still in the picture */
#define WATCH_Y (84 << 8)
#define WATCH_EASE 44                /* ticks in which the camera finds its usual pace again; */
#define WATCH_FAR (12 << 8)          /* and while it goes gently he can get so much farther from its middle, not more */
static int watch_x;
static int watch_y;
static int watch_time;               /* ticks left */
static int watch_ease;

void game_watch(int x, int y){
  watch_x = x;
  watch_y = y;
  watch_time = 2;
}

/* While one of the great ones is about the picture leans over towards it, for Wick to see
 * what it is up to: by a part of the way there, at most so many cells. */
#define LEAN_X (56 << 8)
#define LEAN_Y (28 << 8)
static int lean_x;
static int lean_y;

/* Bring lean_x and lean_y a step nearer to that. */
static void lean_over(void){
  struct Beast* b = thing_boss >= 0 ? &beasts[thing_boss] : NULL;
  int x = 0;
  int y = 0;
  if (b && b->kind && (b->shown || !(b->kind->flags & KIND_HIDDEN))){
    x = num_clamp((b->x - wick.x) / 3, -LEAN_X, LEAN_X);
    y = num_clamp((b->y - wick.y) / 4, -LEAN_Y, LEAN_Y);
  }
  lean_x += (x - lean_x) / 22;
  lean_y += (y - lean_y) / 22;
}

/* The camera runs a little ahead of Wick, looks up or down when he stands and somebody
 * holds that key, and goes where a room, a show or a stratum wants it instead. With
 * jump it is there at once. */
static void move_camera(int jump){
  int ahead = -wick.ny * wick.facing >> 3;                  /* -32 .. 32 */
  if (wick.mode == HERO_FLIES) ahead = num_clamp(wick.vx >> 4, -36, 36);
  lead_x += ((ahead << 8) - lead_x) / 24;
  peek = pad.y && !pad.x && wick.run == 0 ? num_clamp(peek + (pad.y > 0 ? 1 : -1), -60, 60) : num_toward(peek, 0, 4);
  int look = num_abs(peek) > 24 ? (peek > 0 ? 56 : -56) << 8 : wick.mode == HERO_FLIES && wick.vy > 700 ? 40 << 8 : 0;
  lead_y += (look - lead_y) / 18;
  lean_over();
  int x = wick.x + lead_x + lean_x;
  int y = wick.y + lead_y + lean_y - ABOVE;
  int most = play.held && !play.rush ? (play.pan ? play.pan : PAN_MOST) : 1 << 30;
  if (play.look[0]){
    x = play.look[0] << 8;
    y = play.look[1] << 8;
  }
  if (watch_time){
    watch_time--;
    /* A look at something else comes first, and is no time to be gentle either. */
    watch_ease = play.pan ? 0 : WATCH_EASE;
    if (watch_x >= 0 && !play.look[0]) x = num_clamp(watch_x, wick.x - WATCH_X, wick.x + WATCH_X);
    if (watch_y >= 0 && !play.look[0]) y = num_clamp(watch_y, wick.y - WATCH_Y, wick.y + WATCH_Y);
  } else if (watch_ease) watch_ease--;
  int* in = play.arena[2] ? play.arena : play.frame;
  if (in[2] && (in == play.arena || !play.look[0])){
    int rim = in == play.arena ? play.rim : 0;
    x = (fit((x >> 8) - SCREEN_W / 2, SCREEN_W, in[0] - rim, in[2] + rim) + SCREEN_W / 2) << 8;
    y = (fit((y >> 8) - SCREEN_H / 2, SCREEN_H, in[1], in[3]) + SCREEN_H / 2) << 8;
  }
  if (jump){
    camera_x = x;
    camera_y = y;
    return;
  }
  camera_x += num_clamp((x - camera_x) / (11 + watch_ease / 2), -most, most);
  camera_y += num_clamp((y - camera_y) / (9 + watch_ease / 2), -most, most);
  if (watch_ease){
    /* A fall is faster than that. */
    int far = num_max(num_abs(x - wick.x), WATCH_X + WATCH_FAR);
    camera_x = num_clamp(camera_x, wick.x - far, wick.x + far);
    far = num_max(num_abs(y - wick.y), WATCH_Y + WATCH_FAR);
    camera_y = num_clamp(camera_y, wick.y - far, wick.y + far);
  }
}

int game_near(int x, int y, int more){
  x = (x >> 8) - scene->view.x;
  y = (y >> 8) - scene->view.y;
  return x >= -more && y >= -more && x < SCREEN_W + more && y < SCREEN_H + more;
}

void game_shake(int strength){
  play.shake = num_min(num_max(play.shake, strength), 2800);
}

void game_stop(int ticks){ play.stop = num_max(play.stop, ticks); }

/* The hue that the light of the present flash has, -1: white. */
static int flash_hue = -1;
void game_flash_in(int strength, int hue){
  if (strength < play.flash) return;
  play.flash = num_min(strength, 160);
  flash_hue = hue;
}

void game_flash(int strength){ game_flash_in(strength, -1); }

void game_alarm(void){ play.fight = 0; }

/* In hundredths of what was meant: gentle, as it was meant, merciless. */
static short harm[3] = {50, 100, 140};
int game_blow(int points){ return (points * (harm[num_clamp(saved.level, 0, 2)] + num_min(deep_floor * 3, 100)) + 50) / 100; }

int game_most_with(int more){
  int most = saved.most + more;
  if (WORN(TALLY_TAM)) most += most / 4;
  return most << 4;
}

int game_most(void){ return game_most_with(0); }

int game_done(int thing){
  return thing >= 0 && thing < DONE_WORDS * 32 && saved.done[play.stratum * DONE_WORDS + (thing >> 5)] >> (thing & 31) & 1;
}

void game_do(int thing){
  if (thing >= 0 && thing < DONE_WORDS * 32) saved.done[play.stratum * DONE_WORDS + (thing >> 5)] |= 1 << (thing & 31);
}

struct Plate* game_plate(char* name){ return ui_plate(game_ui, name); }

/* ---- Messages ---- */

static int box_time;                 /* ticks that a box with text has been there; 0: none */
static int box_long;                 /* the letters in it */
static int box_read;                 /* a key that closes it was pressed before it could be closed */
static char note[80];
static int note_time;
static char* hint;
static int hint_time;                /* ticks that it is still there, */
static int hint_age;                 /* and has been, as far as it could be seen */
static int hint_far;                 /* cells from where it came to where nobody needs it any more */
static int hint_asked;               /* he has asked for it with E: it does not wait until Marl is silent */
static int hint_fight;               /* it came in a brawl, or with a great one there */
#define HINT_STAYS 600
#define HINT_READ 240                /* ticks a hint has at least before anything else takes its place */
#define HINT_OVER 90                 /* and one in all whose cause has passed meanwhile */
#define HINT_LEARNT 40               /* and still has after what it asks for has been done */
#define BOX_STAYS 34                 /* and a box, so that nobody closes it in the heat of the moment: whoever is running
                                      * or spitting along closes it only when there was a tick more for every letter in it */
#define BOX_SEEN 12                  /* E or Enter this long after it has come is meant for it */
#define BOX_WRITTEN(letters) ((letters) * 2 / 3 + 1)     /* ticks until all of it stands there: three letters in two */
#define NOTE_STAYS 210
#define NOTE_GOES 20                 /* the last of them, in which it is dim */
static char* lessons[4];             /* the next hints, waiting until the one before has been read */
static int lesson_count;
static int hint_x;                   /* where Wick was when it came, cells */
static int hint_y;
static int line = -1;                /* what Marl is saying */
static int line_time;                /* ticks it is still there: those for reading it, and then */
#define LINE_STAYS 150               /* so many more */
static int line_age;
static int next_line = -1;           /* and what comes after a moment, */
static int next_wait;
static int next_x;                   /* and where Wick was when that was decided, cells */
static int next_y;
#define NEXT_FAR 420                 /* so far away from there it is not said any more */

void game_note(char* text){
  int i = 0;
  for (; text[i] && i < 79; i++) note[i] = text[i];
  note[i] = 0;
  note_time = NOTE_STAYS;
}

/* ---- What wants another fire ---- */

static int struck_x;                 /* where his fire has met something last, 1/256 cells, */
static int struck_y;
static int struck_time;              /* and when: play.time */
static int wants_what;               /* what was hit there yields to that salt or form (game_wants), */
static int wants_time;               /* whose icon hangs there for so many ticks more */
static int wants_x;
static int wants_y;
#define WANTS_SHOWS 110              /* ticks */
#define WANTS_OVER 5120              /* 1/256 cells: so far over the place */

void game_struck(int x, int y){
  struck_x = x;
  struck_y = y;
  struck_time = play.time;
}

void game_wants(int what){
  int hit = struck_time == play.time;                      /* else it was no spit: then it hangs over him */
  /* It stays where it is while he goes on spitting. */
  if (wants_time < WANTS_SHOWS / 3 || wants_what != what){
    wants_x = hit ? struck_x : wick.x;
    wants_y = (hit ? struck_y : wick.y - WANTS_OVER) - WANTS_OVER;
    sound_play(SFX_NO, 150, 256);
  }
  wants_what = what;
  wants_time = WANTS_SHOWS;
  if (what >= WANTS_FORM){
    int form = what - WANTS_FORM;
    if (saved.forms >> form & 1) teach_keys(saved.form == form ? KEYS_SPECIAL : KEYS_FORM, WANTS_SHOWS * 2);
  } else if (saved.salts >> what & 1 && saved.hue != what) teach_keys(KEYS_SALT, WANTS_SHOWS * 2);
}

/* What has been said and taught lately, for whoever wants to read it again. */
#define TOLD 12
#define TOLD_LETTERS 124             /* no hint and no line of Marl's is longer */
struct Told {
  int when;                          /* the how-manieth it was; 0: nothing yet */
  int by_marl;                       /* it was said, not only written */
  char text[TOLD_LETTERS];
};
static struct Told told[TOLD];
static int told_all;                 /* so many there have been */

void game_keep(char* text, int by_marl){
  struct Told* t = told;
  int n = 0;
  if (crucible_on || play.stratum == STRATUM_TITLE) return;
  /* The same again counts once; else it takes the place of the oldest. */
  for (int i = 0; i < TOLD; i++) if (told[i].when < t->when) t = &told[i];
  for (int i = 0; i < TOLD; i++) if (told[i].when && thing_same(told[i].text, text)) t = &told[i];
  for (; text[n] && n < TOLD_LETTERS - 1; n++) t->text[n] = text[n];
  t->text[n] = 0;
  t->by_marl = by_marl;
  t->when = ++told_all;
}

char* game_kept(int back, int* by_marl){
  for (int i = 0; i < TOLD; i++){
    int later = 0;
    for (int k = 0; k < TOLD; k++) later += told[k].when > told[i].when;
    if (!told[i].when || later != back) continue;
    *by_marl = told[i].by_marl;
    return told[i].text;
  }
  return NULL;
}

/* Another game knows nothing of it. */
static void forget(void){ for (int i = 0; i < TOLD; i++) told[i].when = 0; }

#define LACK_SHOWS 80                /* ticks */
static int lack;                     /* points of flame that something would have cost */
static int lack_time;                /* ticks for which the lantern still shows that */

void game_lacks(int points){
  lack = points;
  lack_time = LACK_SHOWS;
  sound_play(SFX_NO, 200, 256);
}

/* Words at the foot of the picture, whatever they are about. */
static void write_hint(char* text){
  hint = text;
  hint_time = HINT_STAYS;
  hint_age = 0;
  hint_far = 190;
  hint_asked = 0;
  hint_fight = thing_left() || thing_boss >= 0;
  hint_x = wick.x >> 8;
  hint_y = wick.y >> 8;
  game_keep(text, 0);
}

/* How a great one is beaten everybody is to find out in peace: until he has lost to it twice nothing of that is written. */
static int is_told_too_soon(void){ return thing_boss >= 0 && game_tries() < TRIES_SILENT; }

int game_hint(char* text){
  if (is_told_too_soon()) return 0;
  write_hint(text);
  return 1;
}

/* What something says when it is asked: longer than a hint of itself, and until he goes away from there. */
void game_tell(char* text){
  write_hint(text);
  hint_time = hud_length(text) * 3 + 130;
  hint_far = 90;
  hint_asked = 1;
}

void game_story(char* text){ write_hint(text); }

/* Is there something that he has not had the time to read yet: a hint that came a moment ago, or what he has asked for,
 * which stays just as long as that takes? */
static int is_new(void){ return hint_time && (hint_age < HINT_READ || hint_asked); }

/* A lesson, after those that he has not had the time to read yet. */
int game_teach(char* text){
  if (is_told_too_soon()) return 0;
  if (!is_new()) write_hint(text);
  else if (lesson_count < 4) lessons[lesson_count++] = text;
  return 1;
}

/* What cannot wait. What he was still reading comes again after it, before all else. */
int game_warn(char* text){
  if (is_told_too_soon()) return 0;
  if (is_new() && hint != text){
    lesson_count = num_min(lesson_count + 1, 4);
    for (int i = lesson_count - 1; i > 0; i--) lessons[i] = lessons[i - 1];
    lessons[0] = hint;
  }
  write_hint(text);
  return 1;
}

/* The player has just done what a hint asks for: take it off the screen soon. */
void game_learnt(char* text){
  if (hint == text) hint_time = num_min(hint_time, HINT_LEARNT);
}

/* What a hint is about is over, and he may not have done anything for it: it goes as soon as he could have read it, for
 * what is no longer true is worse than nothing. */
void game_past(char* text){
  if (hint == text) hint_time = num_min(hint_time, num_max(HINT_OVER - hint_age, HINT_LEARNT));
}

/* He has understood: the lesson goes, and the ones behind it with it. */
void game_taught(void){
  hint_time = num_min(hint_time, 20);
  lesson_count = 0;
}

int game_speaks(void){ return line + 1; }

int game_reading(void){ return box_time || next_line >= 0 || is_new(); }

/* Is there a note to read at the moment? */
int game_noted(void){ return note_time > 0; }

void game_say(int n, int again){
  if (n < 0 || n >= SAYS) return;
  if (!again && saved.tubes[n >> 5] >> (n & 31) & 1) return;
  saved.tubes[n >> 5] |= 1 << (n & 31);
  line = n;
  line_age = 0;
  line_time = hud_length(script_text[n]) * 4 + LINE_STAYS;
  if (hint_asked) hint_time = 0;    /* whoever wants to listen has done with what he asked for before */
  game_keep(script_text[n], 1);
  sound_say(n);
}

/* The first line of each stratum's three for its lamps. */
static short lamp_lines[STRATA] = {
  0, SAY_CINDER_LAMP_1, SAY_ROOT_LAMP_1, SAY_CISTERN_LAMP_1, SAY_RIME_LAMP_1, SAY_SLAG_LAMP_1, SAY_SALT_LAMP_1, SAY_DAMP_LAMP_1, 0
};

/* Marl says something about this place, so many ticks after whatever is said now. */
static void say_later(int line, int ticks){
  next_line = line;
  next_wait = ticks;
  next_x = wick.x >> 8;
  next_y = wick.y >> 8;
}

void game_line(int first, int n){
  if (first != SAY_CINDER_LAMP_1 || play.stratum < 1 || play.stratum > STRATUM_LAST) return;
  say_later(lamp_lines[play.stratum] + n - 1, 150);
}

/* Large letters in light, painted for the great moments. */
static struct Plate* banner;
static int banner_y;
static int banner_time;              /* ticks it has been there */
static int banner_from;              /* the row it stood in while a place was built; it goes up from there and out of the way */
#define BANNER_Y 34
#define BANNER_COMES 26
#define BANNER_STAYS 130
#define BANNER_HASTE 70              /* that long only while something fights */
#define BANNER_GOES 60

void game_announce(char* plate){
  struct Plate* p = game_plate(plate);
  if (!p) return;
  banner = p;
  banner_y = BANNER_Y;
  banner_from = BANNER_Y;
  banner_time = 0;
}

int game_quiet(void){ return !(box_time || note_time || hint_time || lesson_count || line >= 0 || next_line >= 0 || banner || sound_voice()); }

static int fade = 128;               /* the whole picture: 0 clear .. 128 black */
static int fading = -1;              /* 1 it gets dark, -1 light */
#define FADE_CARD 84                 /* the first picture after a card with the name of the place is only as dark as that, */
#define FADE_SPARES 48               /* and the name in it is less dark by so much: its brightest tones cannot rise any higher */

#define PLACE_FROM 40                /* the name of a place has been there for as long when the place can be seen, */
#define PLACE_RISES 36               /* and goes up to its row in so many ticks */

/* The plate comes out of the dark, stays, and goes; sooner if there is a fight to look at, and at once if the picture goes
 * to a door that he has just opened. */
static void draw_banner(void){
  if (!banner) return;
  if (banner_time < BANNER_STAYS && ((thing_boss >= 0 && banner_time >= BANNER_HASTE) || thing_shows())){
    banner_time = BANNER_STAYS;
    if (thing_shows()) note_time = num_min(note_time, NOTE_GOES);          /* what stood below it goes with it */
  }
  int over = banner_time - BANNER_STAYS;
  int dim = banner_time < BANNER_COMES ? (BANNER_COMES - banner_time) * 5 : over > 0 ? over * 128 / BANNER_GOES : num_random(4);
  if (banner_from != BANNER_Y){
    int k = num_clamp(banner_time - PLACE_FROM, 0, PLACE_RISES);
    banner_y = banner_from + (BANNER_Y - banner_from) * k * (2 * PLACE_RISES - k) / (PLACE_RISES * PLACE_RISES);
  }
  /* The name of a place has shone already while the place was built. */
  if (fading < 0) dim -= num_min(fade, FADE_SPARES);
  if (over >= BANNER_GOES) banner = NULL;
  else scene_show(banner, (SCREEN_W - banner->w) / 2, banner_y, dim);
}

/* While something is shown and the keys do nothing, black bars close in from above and below. Then neither the lantern
 * nor a hint has a place in the picture. */
#define CURTAIN_HIGH 40              /* screen pixels */
#define CURTAIN_PACE 2               /* in a tick */
static int curtain;                  /* how high they are */
static int in_scene(void){ return curtain > 0 || (play.held && play.rush); }

/* Time goes by for everything that is written on the screen, and what waited for its
 * turn gets it. */
static void tick_messages(void){
  banner_time++;
  if (note_time) note_time--;
  if (wants_time) wants_time--;
  /* A hint is about a place, and nobody needs it in the next room; but where he is shut in with a great one it is about
   * the fight, wherever that carries him. While Marl speaks, and in a scene, it is not to be seen, and waits, unless it
   * has been learnt or asked for. */
  int waits = line >= 0 && !hint_asked;
  int gone = waits ? 0 : 50;
  if (hint_time > gone && thing_boss < 0 && (num_abs((wick.x >> 8) - hint_x) > hint_far || num_abs((wick.y >> 8) - hint_y) > num_min(hint_far, 130))) hint_time = gone;
  /* What has been said in a fight is about that fight. */
  if (hint_fight && !thing_left() && thing_boss < 0){
    hint_fight = 0;
    game_past(hint);
  }
  if (hint_time && !waits && (!in_scene() || hint_time <= HINT_LEARNT)){
    hint_time--;
    hint_age++;
  }
  if (lesson_count && !is_new()){
    game_hint(lessons[0]);
    lesson_count--;
    for (int i = 0; i < lesson_count; i++) lessons[i] = lessons[i + 1];
  }
  if (line >= 0){
    line_age++;
    if (line_time > 0) line_time--;
    if (!line_time && !sound_voice()) line = -1;
  }
  /* Marl does not begin over what he has asked for: that stays in the picture while Marl speaks. */
  int reads = hint_time && hint_asked && !in_scene();
  if (next_line >= 0 && line < 0 && !reads && !box_time && --next_wait <= 0){
    /* It is about a place too, and nobody would know what is meant far from there. */
    if (num_abs((wick.x >> 8) - next_x) + num_abs((wick.y >> 8) - next_y) < NEXT_FAR) game_say(next_line, 0);
    next_line = -1;
  }
}

static int row_time;                 /* pictures for which all the salts or the specials still show, see draw_row */

/* The row below a note: under the name on a plate, or where that would be, or high up over a fight, but not over what is
 * chosen from. */
static int below_note(void){ return banner ? (banner_y + banner->h) / 4 + 4 : thing_boss < 0 && !thing_left() ? 15 : row_time > 0 ? 12 : 9; }

/* The row below a text that stands high up in a fight. One of two lines needs a row more than a note, or its first line
 * would lie over the lantern's icons, or over that. */
static int below_lines(int foot, char* text){ return foot + (hud_wrap(0, 0, 62, 0, text, 0, 0) > 1); }

/* Only one thing to read at the foot of the picture: what Marl says, and then the hint. What he has asked for himself
 * stands further up while Marl speaks. In a fight all of it does: the picture hardly moves then, and its foot is the floor
 * on which it goes on, in the hall of a great one as in a brawl. */
static void draw_messages(void){
  int fight = (thing_boss >= 0 || thing_left()) && !curtain && !box_time;
  /* The row below the text: at the foot of the picture, above the bench, or out of the way of a box, whose salt has its name
   * below the lantern. */
  int foot = crucible_on ? 47 : box_time ? 14 : curtain ? 58 - (curtain + 7) / 8 : 57;
  draw_banner();
  int high = below_note() + (note_time > 0 ? 4 : 0);
  if (note_time > 0) hud_caption(below_note(), HUD_COLS - 4, note_time > NOTE_GOES ? INK_GOLD : INK_DIM, note, 999);
  if (line >= 0) hud_caption(fight ? below_lines(high, script_text[line]) : foot, 62, INK_TEXT, script_text[line], line_age * 2 / 3);
  if (!hint_time || !hint || box_time || in_scene()) return;
  if (line < 0 && !fight) hud_caption(foot, 62, INK_GOLD, hint, 999);
  else if (line < 0 || hint_asked) hud_caption(below_lines(line >= 0 && fight ? high + 5 : high, hint), 62, INK_GOLD, hint, 999);
}

/* ---- What is always on the screen ---- */

#define PLACE_FLAME 0                /* sprites: later ones in front */
#define PLACE_LANTERN 1              /* its upper half, and 2 the lower */
#define PLACE_SALT 3
#define PLACE_FORM 4
#define PLACE_EMBER 5
#define PLACE_LAMPS 6                /* .. 8 */
#define PLACE_OVER 9                 /* in a box, or over what can be used */
#define LANTERN_X 8
#define LANTERN_Y 6
#define LANTERN_WICK 20              /* from its top to the sprite of the flame, which stands on the wick */
#define LAMPS_X 540                  /* the first of the stratum's three, */
#define LAMPS_STEP 30                /* and from one to the next */

static struct Icon* icon_lantern[2];
static struct Icon* icon_salt[HUES];
static struct Icon* icon_form[FORMS];
static struct Icon* icon_ember;
static struct Icon* icon_lamp[2];
static struct Icon* icon_blank;      /* the flame's, which is painted anew every time */
static int kit_time;                 /* ticks the smaller icons stay */
static int shown_embers;
static int shown_hue = -1;
static int shown_form = -1;
static int shown_lamps;              /* how many of the three burn in the corner of the picture */
static int lamp_time;                /* ticks for which the last one of them flickers up */
#define LAMP_FLICKERS 130
char* game_salt_icons[HUES] = {"salt-0", "salt-1", "salt-2", "salt-3", "salt-4", "salt-5", "salt-6", "salt-7"};
char* game_form_icons[FORMS] = {"form-jet", "form-bomb", "form-nova", "form-lance", "form-brazier", "form-wisps"};
char* game_gift_icons[4] = {"gift-0", "gift-1", "gift-2", "gift-3"};

/* Look them all up once: hud_find compares names, which is too slow for every picture. */
static void find_icons(void){
  icon_lantern[0] = hud_find("lantern-0");
  icon_lantern[1] = hud_find("lantern-1");
  for (int i = 0; i < 8; i++) icon_salt[i] = hud_find(game_salt_icons[i]);
  for (int i = 0; i < FORMS; i++) icon_form[i] = hud_find(game_form_icons[i]);
  icon_ember = hud_find("ember");
  icon_lamp[0] = hud_find("lamp-off");
  icon_lamp[1] = hud_find("lamp-on");
  icon_blank = hud_find("pointer");
}

struct Icon* game_want_icon(int what){ return what < WANTS_FORM ? icon_salt[what] : icon_form[what - WANTS_FORM]; }

/* The flame in the lantern: heat rises through a small field and cools. The
 * lantern (data/ui) has clear glass from column 8 to 23, down to the wick. */
#define FIRE_W 16
#define FIRE_H 31
#define BEHIND_FLAME 0x0211                 /* what is behind the flame */
static unsigned char heat[512];
static void draw_lantern(void){
  volatile unsigned short* out = hud_pixels(PLACE_FLAME);
  /* The place has to be its own by now: else what a page has shown there would have a flame in it when that comes back. */
  if (!hud_holds(PLACE_FLAME, icon_blank)) return;
  int full = num_max(game_most(), 1);
  int tall = play.died ? 0 : play.ember ? 2 : (5 + play.flame * 23 / full) >> (play.smothered != 0);     /* rows, about */
  int cool = 260 / (tall + 1);
  int sway = num_sin(play.time * 23) >> 11;                /* -2 .. 1 */
  int ink[8];
  for (int i = 0; i < 8; i++) ink[i] = fire_screen(saved.hue, i);
  for (int x = 0; x < FIRE_W; x++){
    int d = num_abs(x * 2 - FIRE_W + 1);
    heat[FIRE_H * FIRE_W + x] = d > 11 || !tall ? 0 : 255 - d * 9 - num_random(50);
  }
  for (int y = 0; y < FIRE_H; y++){
    unsigned char* h = heat + y * FIRE_W;
    int row = (y + 1) * ICON_W + 8;
    int lean = y & 7 ? 0 : sway;                           /* tongues bend here and there */
    for (int x = 0; x < FIRE_W; x++){
      int from = num_clamp(x + lean, 1, FIRE_W - 2);
      int v = (h[FIRE_W + from] * 2 + h[FIRE_W + from - 1] + h[FIRE_W + from + 1]) >> 2;
      /* It cools at the sides first: that makes the point. */
      v -= num_random(cool) + (num_abs(x * 2 - FIRE_W + 1) * cool >> 6);
      h[x] = v < 0 ? 0 : v;
      out[row + x] = v < 56 ? BEHIND_FLAME : ink[num_min(3 + ((v - 56) >> 5), 7)];
    }
  }
}

/* What has just been lost of a bar is to be seen for a moment, and then runs out. */
struct Loss {
  int now;
  int was;
  int wait;                          /* pictures until it does */
};
#define LOSS_STAYS 26
static struct Loss wick_loss;
static struct Loss boss_loss;

/* The bar is this long now. Returns how long it was. */
static int lost(struct Loss* l, int now){
  if (now < l->now) l->wait = LOSS_STAYS;
  l->now = now;
  if (l->wait > 0) l->wait--;
  else l->was -= (l->was - now) / 12 + 1;
  l->was = num_max(l->was, now);
  return l->was;
}

/* The tag that has done something shows for a moment, with the name of whoever helps from beyond. */
#define PLACE_TAG 11
#define TAG_SHOWS 84                 /* ticks */
#define TAG_POPS 9                   /* the first of them, in which it comes up from below */
#define TAG_STAYS 26                 /* it gives way to another one only after so many */
#define TAG_Y 78
static struct Icon* tag_icon;
static int tag_at = -1;
static int tag_time;

void game_tag(int tally){
  int still = tag_time > 0 && tag_at == tally;
  if (!still && tag_time > TAG_SHOWS - TAG_STAYS && tally != TALLY_MARL && tally != TALLY_DAGNY) return;
  tag_time = still ? num_max(tag_time, TAG_SHOWS / 2) : TAG_SHOWS;
  if (still) return;
  tag_at = tally;
  tag_icon = game_tally_icon(tally);
}

/* Put it below the lantern. */
static void draw_tag(void){
  if (tag_time <= 0) return;
  tag_time--;
  int in = num_max(TAG_POPS - (TAG_SHOWS - tag_time), 0);
  hud_icon(PLACE_TAG, tag_icon, LANTERN_X, TAG_Y + in * in / 3);
  hud_text(6, (TAG_Y + 8) / 8, tag_time > 16 ? INK_GOLD : INK_DIM, word_tally[tag_at]);
}

/* All the salts, or all the specials, that he has, in the order in which the keys go through them: for a while after he has
 * chosen another one. That is in the light, with its name behind the last of them, and the others lie in the dark. Below
 * each salt is the number that is its key. */
#define KIT_ICONS_Y 18               /* screen pixels: the upper edge of these and of the smaller icons */
#define ROW_SHOWS 150                /* pictures */
#define ROW_FROM 2                   /* cells from the edge of the board to the first of them, */
#define ROW_STEP 20                  /* and from one to the next: so the numbers stand just below them */
#define ROW_DIGITS 6                 /* the row of these */
static int row_of;                   /* 0 the salts, 1 the specials */
static void draw_row(void){
  int has = row_of ? saved.forms : saved.salts;
  int now = row_of ? saved.form : saved.hue;
  int paints = board_wants(has, BOARD_ROW | row_of << 4 | now);
  int x = ROW_FROM;
  for (int i = 0; i < (row_of ? FORMS : HUES); i++){
    if (!(has >> i & 1)) continue;
    struct Icon* icon = row_of ? icon_form[i] : icon_salt[i];
    if (i == now) hud_icon(PLACE_SALT, icon, (BOARD_X + x) * 2, KIT_ICONS_Y);
    else if (paints) board_icon(icon, x, 0, 1);
    if (!row_of) hud_text((BOARD_X + x + SMALL_W / 2) / 4, ROW_DIGITS, i == now ? INK_TEXT : INK_DIM, word_with("#", i + 1));
    x += ROW_STEP;
  }
  board_lay(KIT_ICONS_Y / 2, SMALL_W);
  hud_text((BOARD_X + x) / 4 + 1, 3, row_of ? INK_GOLD : fire_ink(now), row_of ? word_form[now] : word_hue[now]);
}

/* In a room whose picture stands still he can climb up to where his lantern hangs, or the lamps of the stratum. What is there
 * makes room then, and only the bar stays. Is he behind it: left of `right` and right of `left`, above `low`, all in screen
 * pixels? `was` is the last answer. */
#define ASIDE_NEAR 20                /* so many around it as well, */
#define ASIDE_FAR 40                 /* and so many until it comes back */
static int is_behind(int left, int right, int low, int was){
  int x = ((wick.x >> 8) - scene->view.x) * 2;
  int y = ((wick.y >> 8) - scene->view.y) * 2;
  int more = was ? ASIDE_FAR : ASIDE_NEAR;
  return x > left - more && x < right + more && y < low + more;
}

/* The lantern with Wick's flame in it, how much of it there is, what burns, and for a
 * while after a change also what can be changed. */
#define KIT_RIGHT 200                /* screen pixels: about as far as the smaller icons and their number reach */
static void draw_status(void){
  static int aside;                  /* he is behind the lantern or what is beside it, */
  static int lamps_aside;            /* or behind the lamps */
  int full = num_max(game_most(), 1);
  int long_ = num_min(full >> 4, 240);
  int part = play.flame * long_ / full;
  int ink = play.flame * 4 < full && play.time & 16 ? INK_BAD : fire_ink(saved.hue);
  aside = is_behind(0, LANTERN_X + ICON_W, LANTERN_Y + ICON_W * 2, aside) || is_behind(0, KIT_RIGHT, KIT_ICONS_Y + ICON_W, aside);
  lamps_aside = is_behind(LAMPS_X, LAMPS_X + LAMPS_STEP * 3, LANTERN_Y + ICON_W, lamps_aside);
  if (!aside){
    hud_icon(PLACE_FLAME, icon_blank, LANTERN_X, LANTERN_Y + LANTERN_WICK);
    hud_icon(PLACE_LANTERN, icon_lantern[0], LANTERN_X, LANTERN_Y);
    hud_icon(PLACE_LANTERN + 1, icon_lantern[1], LANTERN_X, LANTERN_Y + ICON_W);
    draw_lantern();
  }
  if (play.ember){
    /* How long there still is. */
    ink = play.time & 16 ? INK_BAD : INK_TEXT;
    hud_bar(6, 1, long_, play.ember * long_ / flame_last(), 0, ink);
  } else if (lack_time > 0 && --lack_time & 8){
    /* How far it would have to reach. */
    hud_bar(6, 1, long_, num_min(lack * 16 * long_ / full, long_), 0, INK_BAD);
  } else hud_bar(6, 1, long_, part, lost(&wick_loss, part), play.drunk >= DRUNK_SEEN && play.time & 8 ? INK_LOST : ink);
  if (saved.forms && saved.form != FORM_JET && !play.ember){
    /* From here on there is enough of it for the special he has chosen. */
    int cost = flame_cost(saved.form) << 4;
    hud_notch(6, 2, cost * long_ / full, play.flame > cost ? INK_TEXT : INK_BAD);
  }
  /* What changes shows itself for a while, and all of it does where he comes in: after a death, too, he sees that he has
   * lost nothing. */
  if ((shown_embers != saved.embers && !play.arena[2]) || shown_hue != saved.hue || shown_form != saved.form || play.time < 3) kit_time = 260;
  if (shown_hue >= 0 && (shown_hue != saved.hue || shown_form != saved.form)){
    row_of = shown_form != saved.form;
    row_time = ROW_SHOWS;
  }
  if (shown_embers < saved.embers) shown_embers += (saved.embers - shown_embers + 7) / 8;
  if (shown_embers > saved.embers) shown_embers = saved.embers;
  shown_hue = saved.hue;
  shown_form = saved.form;
  /* The caps of keys that he is shown just now have the places of two of these. */
  int caps = teach_shows();
  int clear = !play.ember && caps != TEACH_OVER && !aside;
  int shows = kit_time > 0 && clear && !caps;
  int x = 48;
  if (shows) kit_time--;
  if (shows && row_time > 0){
    row_time--;
    draw_row();
    x = 0;
  } else if (clear && saved.forms && (shows || saved.forms & (saved.forms - 1))){
    /* Which of several specials it is stays to be seen, as his fire shows which salt it is. */
    hud_icon(PLACE_FORM, icon_form[saved.form], x, KIT_ICONS_Y);
    x += 36;
  }
  if (shows && x){
    if (saved.salts & (saved.salts - 1)){
      hud_icon(PLACE_SALT, icon_salt[saved.hue], x, KIT_ICONS_Y);
      x += 36;
    }
    hud_icon(PLACE_EMBER, icon_ember, x, KIT_ICONS_Y);
    hud_text(x / 8 + 4, 3, INK_FIRE, word_with("#", shown_embers));
  }
  draw_tag();
  if (deep_floor) hud_text_right(HUD_COLS - 2, 1, INK_GOLD, word_with("floor #", deep_floor));
  else if (rival_on) hud_text_right(HUD_COLS - 2, 1, INK_GOLD, word_clock(rival_time()));
  else if (play.stratum >= 1 && play.stratum <= STRATUM_LAST && !(saved.lamps[play.stratum] & LIT_BOSS) && !play.arena[2]){
    int lit = 3 - play.lamps_left;
    if (lit > shown_lamps && play.time > 2) lamp_time = LAMP_FLICKERS;
    shown_lamps = lit;
    if (lamp_time > 0) lamp_time--;
    if (lamps_aside) return;
    for (int i = 0; i < 3; i++) hud_icon(PLACE_LAMPS + i, icon_lamp[i < lit && !(i == lit - 1 && lamp_time & 8)], LAMPS_X + i * LAMPS_STEP, LANTERN_Y);
    if (strata[play.stratum].status) strata[play.stratum].status(LAMPS_X - LAMPS_STEP, LANTERN_Y);
  }
}

/* An arrow at the edge of the picture for a great one that is beyond it, or for somebody else whom he follows (game_points).
 * way: 0 right, 1 down, 2 left, 3 up. */
#define PLACE_ARROW 10
#define ARROW_RED 0x033F             /* 0x0BGR, as the sprites are */
#define ARROW_GOLD 0x02CF
#define ARROW_THICK 7                /* pixels along its way, */
#define ARROW_HALF 11                /* and across it */
#define ARROW_EDGE 2                 /* dark ones around it */
static void paint_arrow(int way, int colour){
  volatile unsigned short* out = hud_pixels(PLACE_ARROW);
  for (int i = 0; i < ICON_W * ICON_W; i++){
    int x = i % ICON_W - ICON_W / 2;
    int y = i / ICON_W - ICON_W / 2;
    int along = way == 0 ? x : way == 1 ? y : way == 2 ? -x : -y;
    int across = num_abs(way & 1 ? x : y);
    int behind = 9 - along - across;                        /* how far the tip is ahead, along either of its strokes */
    out[i] = behind >= 0 && behind < ARROW_THICK && across <= ARROW_HALF ? colour
           : behind >= -ARROW_EDGE && behind < ARROW_THICK + ARROW_EDGE && across <= ARROW_HALF + ARROW_EDGE ? 0 : ICON_CLEAR;
  }
}

/* It is there as soon as that one is out of the picture, and nudges the way it points: twice as fast if there is no time to
 * lose. */
#define BEYOND 16                    /* cells past the edge of the picture from where on it counts as gone */
static void draw_arrow(struct Beast* b, int colour, int fast){
  static int painted = -1;           /* the way and the colour in which it is there */
  if (play.held || play.died || game_near(b->x, b->y, BEYOND)) return;
  int x = (b->x >> 8) - scene->view.x;
  int y = (b->y >> 8) - scene->view.y;
  int out_x = num_max(-x, x - SCREEN_W);
  int out_y = num_max(-y, y - SCREEN_H);
  int way = out_x >= out_y ? x < 0 ? 2 : 0 : y < 0 ? 3 : 1;
  int beat = play.time >> (fast ? 2 : 3) & 3;
  int push = beat == 3 ? 1 : beat;
  x = num_clamp(x, 10, SCREEN_W - 10) * 2 + (way == 0 ? push : way == 2 ? -push : 0) * 2;
  y = num_clamp(y, 40, SCREEN_H - 26) * 2 + (way == 1 ? push : way == 3 ? -push : 0) * 2;
  hud_icon(PLACE_ARROW, icon_blank, x - ICON_W / 2, y - ICON_W / 2);
  /* As with the mark for the mouse. */
  if (!hud_holds(PLACE_ARROW, icon_blank)) painted = -1;
  else if (painted != (colour << 2 | way)){
    painted = colour << 2 | way;
    paint_arrow(way, colour);
  }
}

static int arrow_gold;               /* play.time until which the arrow is gold, see game_arrow_gold */

void game_arrow_gold(void){ arrow_gold = play.time + 2; }

/* That to the great one of this place: red, or gold as long as somebody says so. (play.time begins again with each
 * stratum.) */
static void point_to_boss(struct Beast* b){
  int gold = arrow_gold - play.time > 0 && arrow_gold - play.time <= 2;
  draw_arrow(b, gold ? ARROW_GOLD : ARROW_RED, gold);
}

static int points_to;                /* the number of a creature + 1, or 0: see game_points */
static int points_hue;

void game_points(int beast, int hue){
  points_to = beast + 1;
  points_hue = hue;
}

static int tries;                    /* fights with the great one of this stratum since he came here, */
static int scars;                    /* and what it keeps of them, see game_scars */

int game_tries(void){ return deep_floor || rival_on ? 0 : num_max(tries - (thing_boss >= 0), 0); }

/* What a great one has left, at the foot of the picture. */
static void draw_boss(void){
  if (points_to && beasts[points_to - 1].kind) draw_arrow(&beasts[points_to - 1], fire_screen(points_hue, 5), 0);
  points_to = 0;
  if (thing_boss < 0 || !beasts[thing_boss].kind) return;
  struct Beast* b = &beasts[thing_boss];
  if (b->life <= 1 && b->kind->ends) return;               /* it is beaten, and plays its last scene */
  int part = num_max(b->life, 0) * (320 - game_scars() * 320 / 100) / num_max(b->most, 1);
  hud_bar(20, 57, 320, part, lost(&boss_loss, part), INK_BLOOD);
  /* What hides is not given away. */
  if (b->shown || !(b->kind->flags & KIND_HIDDEN)) point_to_boss(b);
}

/* ---- Boxes with text ---- */

static char* box_title;
static char* box_text;
static char* box_more;
static char* box_how;                /* and what to do with it, for whoever has only this one */
static struct Icon* box_icon;
static int box_keys;                 /* the keys for it, KEYS_ of teach.h, or -1 */

/* Nobody reads two things at once: Marl breaks off when a box opens, and begins that line again when it has closed, unless
 * all of it has been there for a moment already: nobody wants to be told the same thing twice. */
#define BREAK_OFF 40                 /* ticks from the closing of the box to that */
#define READ_ALREADY 45              /* that moment, in ticks */
static void break_off(void){
  if (line < 0) return;
  if (line_age < hud_length(script_text[line]) * 3 / 2 + READ_ALREADY){        /* it is written at two letters in three ticks */
    saved.tubes[line >> 5] &= ~(1 << (line & 31));
    say_later(line, BREAK_OFF);
  }
  line = -1;
  sound_hush();
}

void game_show(char* title, char* text){
  break_off();
  box_title = title;
  box_text = text;
  box_more = NULL;
  box_how = NULL;
  box_icon = NULL;
  box_keys = -1;
  box_long = hud_length(text);
  box_time = 1;
  box_read = 0;
  play.held = 1;
}

void game_picture(char* icon){ box_icon = hud_find(icon); }

void game_keys(int which){ box_keys = which; }

struct Icon* game_tally_icon(int tally){
  static char name[10];
  int at = 6;
  for (int i = 0; i < 6; i++) name[i] = "tally-"[i];
  if (tally > 9) name[at++] = '0' + tally / 10;
  name[at++] = '0' + tally % 10;
  name[at] = 0;
  return hud_find(name);
}

/* The box with a tag's name, whose it was and what it does; with the first one also what one does with it. */
static void show_tally(int tally){
  game_show(word_tally[tally], word_tally_trade[tally]);
  box_icon = game_tally_icon(tally);
  /* Whoever is handed the last one is not to think of what it is good for just then: the page of the tags tells that. */
  if (tally == TALLY_MARL) return;
  box_more = word_tally_does[tally];
  box_long += hud_length(box_more);
  if (num_bits(saved.tallies) == 1) box_how = "Rest at a lamp to put it on.";
}

/* Shut in with foes nobody reads: then there is only the tag itself to be seen for a moment, and its text comes when it is
 * quiet again. */
#define TALLY_QUIET 60               /* ticks after the last blow */
static int tally_waits = -1;         /* which it is about */
void game_show_tally(int tally){
  sound_sting(STING_FOUND);
  if (thing_left()){
    tally_waits = tally;
    game_tag(tally);
  } else show_tally(tally);
}

/* The text that has waited for a quiet moment comes when there is one. */
static void tick_tally(void){
  if (tally_waits < 0 || thing_left() || thing_shows() || play.fight < TALLY_QUIET || play.held || play.died) return;
  show_tally(tally_waits);
  tally_waits = -1;
}

void game_read(char* text){
  game_show(NULL, text);
}

/* The text comes letter by letter; how high it stands depends on how much there is of
 * it. */
#define BOX_KEYS_X 512               /* screen pixels: the middle of the caps in the upper right corner of the frame */
#define BOX_KEYS_Y 330
static void draw_box(void){
  struct Plate* frame = game_plate("frame-text");
  if (frame) scene_show(frame, (SCREEN_W - frame->w) / 2, 148, 0);
  else hud_veil(5, 37, 70, 18);
  int row = box_title ? 40 : 42;
  int col = box_icon ? 17 : 10;
  int cols = 70 - col;
  if (box_icon) hud_icon(PLACE_OVER, box_icon, 88, 348);
  if (box_keys >= 0) hud_keys(PLACE_KEYS, teach_caps(box_keys), BOX_KEYS_X, BOX_KEYS_Y, teach_pressed(box_keys, box_time));
  if (box_title){
    hud_text(col, row, INK_GOLD, box_title);
    row += 3;
  }
  int lines = hud_wrap(0, 0, cols, 0, box_text, 0, 0);
  hud_wrap(col, row, cols, INK_TEXT, box_text, 1, box_time * 3 / 2);
  row += lines * 2 + 1;
  if (box_more) hud_wrap(col, row, cols, INK_FIRE, box_more, 1, box_time * 3 / 2 - hud_length(box_text));
  if (box_time <= BOX_STAYS || box_time < BOX_WRITTEN(box_long)) return;
  if (box_how) hud_text(col, row + 3, INK_DIM, box_how);
  if (play.time + box_time & 32) hud_text(69, 50, INK_FIRE, ">");
}

/* ---- From one place to another ---- */

#define THEN_NOTHING 0
#define THEN_ENTER 1                 /* stratum then_a, at place then_b */
#define THEN_WAKE 2                  /* the fire went out; or, if then_a, he wants to go back to where he rested */
#define THEN_TITLE 3
#define THEN_TALE 4
#define THEN_QUIT 5
static int faded = -1;               /* the last fade the painters were told */
static int then;
static int then_a;
static int then_b;
static int hearth_time;              /* ticks since a hearth began to burn here */

/* How many pictures a second there are, for who wants to know: key 0. */
static int speed_shown;
static int speed_pictures;           /* since speed_from */
static int speed_from;               /* a frame of the screen */
static int speed;

/* Pictures in the last second of the screen, for those who want to know (Options). */
static void count_speed(void){
  int now = plat_frames();
  speed_pictures++;
  if (now - speed_from < 60) return;
  speed = speed_pictures * 60 / (now - speed_from);
  speed_pictures = 0;
  speed_from = now;
}
static int screen;                   /* SCREEN_ of screens.h: what has the keys */

/* The picture goes dark, and when nothing can be seen any more `what' is done. A
 * second wish on the way there is too late. */
static void dark(int what, int a, int b){
  if (then) return;
  fading = 1;
  then = what;
  then_a = a;
  then_b = b;
}

/* To another stratum, down to its entrance or up to where its way down begins. */
void game_go(int stratum){
  play.held = 1;
  dark(THEN_ENTER, stratum, stratum < play.stratum ? 3 : -1);
}

/* The pattern with a digit in the place of its #. Good until the next call. */
static char* numbered(char* pattern, int n){
  static char name[32];
  int i = 0;
  for (; pattern[i]; i++) name[i] = pattern[i] == '#' ? '0' + n : pattern[i];
  name[i] = 0;
  return name;
}

/* A card with the name of the place, for the seconds in which it is built. It is shown
 * twice because the crew works on two pictures. */
static void loading(int stratum){
  struct Plate* p = game_plate(deep_floor == 1 ? "deep" : stratum == STRATUM_CRUCIBLE ? "crucible" : numbered("place-#", stratum));
  for (int i = 0; i < 2; i++){
    hud_wipe();
    if (stratum && !p) hud_text_center(28, INK_GOLD, word_stratum[stratum]);
    if (deep_floor) hud_text_center(38, INK_FIRE, word_with("floor #", deep_floor));
    if (deep_floor) hud_text_center(41, INK_DIM, deep_name(descent.shaft));
    hud_flush();
    scene->blank = 1;
    scene->steps = 0;
    shade_fade(0);
    if (p) scene_show(p, (SCREEN_W - p->w) / 2, (SCREEN_H - p->h) / 2, 0);
    crew_show();
  }
  crew_rest();
  /* It stays there for the first moments of the stratum. */
  if (p) fade = FADE_CARD;
  banner = p;
  banner_y = p ? (SCREEN_H - p->h) / 2 : 0;
  banner_from = banner_y;
  banner_time = deep_floor ? BANNER_STAYS + 20 : PLACE_FROM;
  hint_time = 0;
  lesson_count = 0;
  note_time = 0;
  /* Whatever Marl was saying was about the place he comes from. */
  line = -1;
  next_line = -1;
  sound_hush();
}

/* With the camera on him. */
void game_stand(int x, int y){
  /* Under the topmost rock there is no floor to be found: he falls in from there. */
  y = num_max(land_floor(x, num_max(y - 16, WORLD_RIM)) - 6, WORLD_RIM + 8);
  hero_place(&wick, x << 8, y << 8);
  wick.hue = saved.hue;
  hero_dress(saved.hue);
  move_camera(1);
  flame_reset();
}

/* A thing of the map may stand beside a wall or a pit: on which side of it is room for him, on ground as high as its own? In
 * cells from its middle. */
#define ASIDE 20
static int free_side(int x, int y){
  int floor = land_floor(x, y - TILE);
  for (int side = ASIDE; side >= -ASIDE; side -= ASIDE * 2){
    int here = num_abs(land_floor(x + side, y - TILE) - floor);
    int beyond = num_abs(land_floor(x + side * 3 / 2, y - TILE) - floor);
    if (num_max(here, beyond) < TILE / 2) return side;
  }
  return 0;
}

/* Where he begins: at lamp 0..2 (rest), at the hearth (3), beside another thing (from REST_THING on), or at the entrance
 * (-1) - and for a great one alone, or after it has put him out, wherever its hall lets him in (REST_DOOR). */
#define REST_DOOR 4
static void put_wick(int rest){
  int x = 64;
  int y = 64;
  int found = -1;
  int door = deep_boss || rest == REST_DOOR;
  if (rest == 3) found = thing_find("hearth", -1, &x, &y);
  if (door){
    /* Where the map says, or at the door of the hall, on the side that is not in it.
     * A hall that one falls into from above has no door: there it is the gate that the
     * three lamps open. */
    found = thing_find("stand", -1, &x, &y);
    if (found < 0){
      int hall = 0;
      int unused;
      thing_find("arena", -1, &hall, &unused);
      found = thing_find("gate", 3, &x, &y);
      if (found < 0) found = thing_find("gate", 0, &x, &y);
      x += x < hall + 320 ? -40 : 40;
    }
  }
  if (rest >= 0 && rest < 3) found = thing_find("lamp", rest, &x, &y);
  if (deep_landing) found = thing_find("lift", -1, &x, &y);                    /* he goes on from there */
  if (!door && rest >= REST_THING && rest < REST_THING + land->things){
    found = rest - REST_THING;
    x = land->thing[found].x;
    y = land->thing[found].y;
    x += free_side(x, y);
  } else if (found >= 0 && !door) x += rest == 3 ? -50 : ASIDE;
  if (found < 0) thing_find("start", -1, &x, &y);
  if (crucible_on) crucible_seat(&x, &y);
  game_stand(x, y);
}

/* Take away everything that moves. */
static void clear_all(void){
  beast_clear();
  spit_clear();
  spark_clear();
  mote_clear();
  thing_boss = -1;
  play.arena[2] = 0;
  play.rim = 0;
  play.frame[2] = 0;
  play.look[0] = 0;
  play.rush = 0;
  play.pan = 0;
  play.far[0] = 0;
  play.far[1] = 0;
  play.held = 0;
  play.time = 0;
  play.fight = 9999;
}

/* The look and the figures of the stratum that is there: always at the same
 * places in shared memory, where the workers know them. */
#define LOOK_MOST 2097152
#define FIGURES_MOST 524288
static struct Figures* figures;

/* Copy a stratum's file into shared memory. Returns its size, 0 if it is not
 * there, -1 if it is larger than most. */
static int fetch(char* pattern, int stratum, void* to, int most){
  int bytes = 0;
  void* from = plat_map_file(numbered(pattern, stratum), &bytes);
  if (!from) return 0;
  if (bytes > most) return -1;
  copy_words(to, from, (bytes + 31) >> 5 << 3);
  return bytes;
}

/* Read a stratum's files; returns 0 if something is wrong with them. */
static int read_stratum(int stratum){
  int args[2];
  int bytes = 0;
  int made = (deep_floor && !deep_boss) || crucible_on;    /* it is on no map */
  char* map = made ? NULL : (char*)plat_map_file(numbered("/firedamp/data/#.map", stratum), &bytes);
  args[0] = stratum;
  args[1] = 0;
  if (crucible_on){
    crucible_map();
    stratum = crucible_hall;
  } else if (made) deep_map();
  else if (map) args[1] = land_read(map, bytes);
  if (args[1]) plat_log("firedamp: the map of stratum %d is wrong in line %d\n", args);
  /* Not every stratum has painted figures of its own. */
  figures->count = 0;
  figures->colours = 0;
  figures->moves = 0;
  if ((!map && !made) || fetch("/firedamp/data/#.look", stratum, game_look, LOOK_MOST) <= 0 || fetch("/firedamp/data/#.fig", stratum, figures, FIGURES_MOST) < 0){
    plat_log("firedamp: the files of stratum %d are missing in /firedamp/data, or too large\n", args);
    return 0;
  }
  return !args[1];
}

/* The music that belongs here when nothing happens. */
static void music(void){
  sound_music(play.stratum == 0 ? MUSIC_TITLE : deep_floor ? MUSIC_DEEP : crucible_on ? MUSIC_HEARTH : MUSIC_STRATUM + play.stratum - 1);
}

int game_build(int stratum){
  if (!read_stratum(stratum)) return 0;
  if (crucible_on) crucible_dress();
  look_rims(game_look);
  shade_look(game_look);
  skin_figures(1, figures);
  int lent = crucible_on ? crucible_hall : stratum;        /* whose look and creatures these are */
  land->edge = 0;
  if (strata[lent].dress) strata[lent].dress();
  if (deep_boss) deep_bricks();
  land_begin(game_look, stratum + 1);
  crew_share(land_rows, land->height);
  crew_share(land_rims, land->height);
  thing_build();
  if (crucible_on) crucible_build();
  crew_share(land_finish, land->height);
  return 1;
}

/* Build a stratum and put Wick at a place in it, see put_wick. */
static void enter(int stratum, int rest){
  tries = 0;
  scars = 0;
  loading(stratum);
  if (deep_landing) banner = NULL;                         /* the floor is behind him: only its landing is still to come */
  play.stratum = stratum;
  if (deep_boss) saved.lamps[stratum] = LIT_LAMPS;
  if (stratum >= 1 && stratum <= STRATUM_LAST){
    saved.stratum = stratum;
    saved.rest = rest;
    saved.lamps[stratum] |= LIT_SEEN;
  }
  if (!game_build(stratum)){
    running = 0;
    return;
  }
  clear_all();
  hearth_time = 0;
  thing_enter();
  sight_enter();
  hero_slips = NULL;
  if (strata[stratum].enter) strata[stratum].enter();
  if (deep_floor) deep_enter();
  if (crucible_on) crucible_enter();
  put_wick(rest);
  rival_enter();
  draught_enter();
  for (int i = 0; i < 3; i++) scene->ambient[i] = deep_dims(game_look->ambient[i]);
  scene->forget = 1;
  scene->blank = 0;
  game_save();
  music();
}

#define SCAR_PART 5                  /* it keeps one of so many points that a try has cost it, */
#define SCARS_MOST 20                /* percent of its life at the most: he is to win because he has learnt how it fights */

int game_scars(void){ return rival_on || deep_floor || saved.level > 1 ? 0 : scars; }

#define BITES_FROM 11                /* the floor of the deep shaft from which on they do */
int game_bites(void){ return saved.level > 0 && (!deep_floor || deep_floor >= BITES_FROM); }

/* The great one has won: a part of what it has lost stays lost. */
static void keep_scars(struct Beast* b){
  int left = b->life * 100 / num_max(b->most, 1);
  scars = num_min(scars + (100 - num_clamp(left, 0, 100)) / SCAR_PART, SCARS_MOST);
}

/* Marl comforts whoever has gone out, but not every time: a great one takes several
 * tries, and there are only five of these sentences. */
#define COMFORT_APART 14400          /* ticks of playing from one to the next: four minutes */
static int comforted;                /* when that was last, in ticks of playing; 0: not yet */
static void comfort(void){
  static int said;                   /* not the same twice in a row */
  said = (said + 1 + num_random(4)) % 5;
  if (comforted && num_abs(saved.ticks - comforted) < COMFORT_APART) return;
  comforted = saved.ticks;
  game_say(SAY_AGAIN_1 + said, 1);
}

/* After the last ember: back to where Wick rested last, or to the door of the hall if
 * it was a great one that put him out, or of the room if it was a fight behind bars:
 * nobody shall have to walk there for every try. The world stays as it is, but the
 * enemies are back. The same without having gone out, if he only wants to go back
 * (`asked`): then always to where he rested. */
static void wake_up(int asked){
  int again = thing_boss >= 0 && !asked;
  if (again) keep_scars(&beasts[thing_boss]);
  int x;
  int y;
  int outside = !asked && thing_outside(&x, &y);
  saved.deaths += !asked;
  banner = NULL;
  if (deep_floor){
    /* Not in the deep shaft. */
    screen = SCREEN_LEDGER;
    screen_open(screen);
    return;
  }
  if (rival_on){
    game_rivals();
    return;
  }
  clear_all();
  thing_rest();
  thing_enter();
  if (outside && !again) game_stand(x, y);
  else put_wick(again ? REST_DOOR : saved.rest);
  draught_enter();
  scene->forget = 1;
  if (play.stratum != 0 && !asked) comfort();
  music();
  game_save();
}

/* A run in the deep shaft is only written down on its landings, and what Wick has in
 * a fight of rival.h is not his. */
void game_save(void){ if (play.stratum && !deep_floor && !rival_on) save_write(); }

/* A great one wakes: its name in large letters, its music, and Marl has something to
 * say a little later. */
void game_boss(void){
  if (!tries++ || rival_on) game_announce(numbered("boss-#", play.stratum));
  sound_sting(STING_BOSS);
  sound_music(strata[play.stratum].boss_music);
  rival_met();
  if (deep_boss) return;
  if (play.stratum == 1) say_later(SAY_CINDER_BOSS, 200);
}

void game_boss_dies(void){
  game_taught();
  hint_time = 0;
  if (!strata[play.stratum].quiet_end){
    game_stop(14);
    game_flash(140);
    game_shake(2800);
    sound_play(SFX_BOSS_DIES, 256, 256);
    game_note(word_boss_end[play.stratum]);
  }
  sound_music(MUSIC_NONE);
  play.safe = 240;
  next_line = -1;
  rival_beat();
  game_save();
}

/* The hearth of a stratum has been lit, which is what one goes down there for. */
void game_hearth(void){
  hearth_time = 1;
  game_announce("hearth-lit");
  sound_sting(STING_HEARTH);
  game_save();
}

/* He sits down at a lamp: a full flame, everybody who was put out is back, and the
 * bench is open. */
void game_rest(void){
  play.flame = game_most();
  play.watch = 0;
  clear_all();
  thing_rest();
  thing_enter();
  sound_play(SFX_REVIVE, 150, 200);
  game_save();
  banner = NULL;                     /* that a lamp burns has been read by then, and need not be said again afterwards */
  screen = SCREEN_LAMP;
  screen_open(screen);
}

void game_wakes_at(int n){
  if (saved.rest == REST_THING + n || deep_floor || rival_on) return;
  saved.rest = REST_THING + n;
  game_save();
}

/* ---- One tick, one picture ---- */

/* What has been in the picture is on the map from now on. A bit for each character. */
static void mark_seen(void){
  int col0 = scene->view.x + 8 >> TILE_SHIFT;
  int row0 = scene->view.y + 8 >> TILE_SHIFT;
  for (int r = row0; r < row0 + SCREEN_H / TILE && r < MAP_H; r++){
    int* bits = saved.seen + play.stratum * SEEN_WORDS + (r << 2);
    for (int c = col0; c < col0 + SCREEN_W / TILE && c < MAP_W; c++) bits[c >> 5] |= 1 << (c & 31);
  }
}

/* Whoever has run up a wall without meaning to does not know at first how to get down again; and in other games who leaps
 * with "down" held drops through the floor, while here he has to hold it for a moment beside an edge. */
#define HANGS 100                    /* ticks until it is shown, for as long as he hangs there */
#define DOWN_GOES 12                 /* and it goes when he does not any more, */
#define DOWN_SHOWS 150               /* or so many after such a leap */
static void teach_down(void){
  static int hung;
  if (thing_boss >= 0 || thing_left()) return;
  if (hung > HANGS / 2 && pad.y > 0) teach_did(KEYS_OFF);
  hung = wick.mode == HERO_HOLDS && wick.ny > 200 && wick.wet < 5 && !play.held && !play.died ? hung + 1 : 0;
  if (hung >= HANGS) teach_keys(KEYS_OFF, DOWN_GOES);
  else if (wick.did & DID_LEAP && wick.vy < 0 && pad.y > 0 && !pad.x && !pad.fire) teach_keys(KEYS_OFF, DOWN_SHOWS);
}

#define FORM_SHOWN 240               /* ticks for which he sees, after he has let a special go, how to choose another one, */
#define FORM_SHOWS 6                 /* and how often: whoever has not wanted to by then knows it */
/* He presses the key for his special. In a fight that he is shut in with he has
 * other things to think of than how to choose another one. */
static void lets_go(void){
  static int shows;
  special_now = 1;
  teach_did(KEYS_SPECIAL);
  if (shows == FORM_SHOWS || !(saved.forms & (saved.forms - 1)) || thing_boss >= 0 || thing_left()) return;
  shows++;
  teach_keys(KEYS_FORM, FORM_SHOWN);
}

/* Keys that are held, once they have done something. */
static void teach_held(void){
  if (pad.fire && play.cool) teach_did(pad.y < 0 ? KEYS_UP : KEYS_SPIT);
  if (pad.brace) teach_did(KEYS_HOLD);
  if (wick.sails && pad.jump_held && wick.mode != HERO_HOLDS && wick.vy > 0) teach_did(KEYS_SAIL);
}

/* Whatever hero_tick says that he did in this tick, to be heard and with some dust. */
static void sound_of_hero(void){
  if (wick.did & DID_LEAP) sound_play(SFX_LEAP, 130, 240 + num_random(40));
  if (wick.did & DID_LAND){
    if (wick.hit > 250){
      sound_play(SFX_LAND, num_min(wick.hit / 5, 256), 256);
      if (wick.hit > 600) spark_burst(SPARK_DUST, wick.x - wick.nx * 4, wick.y - wick.ny * 4, 6, 300, 0, 0, 24, skin_mix(110, 100, 90, 0), 1);
    }
  }
  if (wick.did & DID_DASH){
    sound_play(SFX_DASH, 200, 256);
    spark_fire(SPARK_EMBER, wick.x, wick.y, 22, 620, -wick.dash_x / 3, -wick.dash_y / 3, saved.hue);
  }
  if (wick.did & DID_FAIL){
    sound_play(SFX_FIZZLE, 256, 256);
    spark_burst(SPARK_DUST, wick.x, wick.y, 4, 260, 0, 60, 16, skin_mix(110, 100, 90, 0), 1);
  }
  if (wick.did & DID_BUMP){
    sound_play(SFX_LAND, 200, 330);
    spark_burst(SPARK_DUST, wick.x - wick.nx * 3, wick.y - wick.ny * 3, 8, 420, 0, 0, 24, skin_tone[SKIN_STONE], 1);
  }
  if (wick.did & DID_PUFF){
    sound_play(SFX_PUFF, 190, 256);
    spark_burst(SPARK_DUST, wick.x, wick.y + 1200, 14, 500, 0, 300, 26, skin_mix(190, 200, 210, 0), 2);
  }
  if (wick.did & DID_STEP) sound_play(SFX_STEP, 26, 230 + num_random(60));
  if (wick.did & DID_SPLASH) sound_play(wick.in == LAVA ? SFX_WHOOSH : SFX_SPLASH, num_min(80 + num_abs(wick.vy) / 6, 230), wick.in == TAR ? 170 : 256);
  /* A dash leaves a streak of light. */
  if (wick.dash) for (int i = 0; i < 4; i++)
    spark_add(SPARK_GLINT, wick.x - wick.dash_x * i / 4 + num_spread(500), wick.y - wick.dash_y * i / 4 + num_spread(500), 0, 0, 12 + i * 2 + num_random(8), fire_tone(saved.hue, 6), (i & 1 ? 1 : 2) + SPARK_ADD);
}

/* Nobody leaves an arena while its boss lives. The title's is only for the
 * camera. */
static void keep_in(void){
  if (!play.arena[2] || play.stratum == STRATUM_TITLE) return;
  int x = num_clamp(wick.x, (play.arena[0] + 6) << 8, (play.arena[2] - 6) << 8);
  int y = num_clamp(wick.y, (play.arena[1] - 4) << 8, (play.arena[3] + 8) << 8);
  if (x != wick.x){
    wick.x = x;
    wick.vx = 0;
    wick.run = 0;
    wick.dash = 0;
  }
  if (y != wick.y){
    wick.y = y;
    wick.vy = 0;
  }
}

/* A sixtieth of a second for everything that is not the simulation of matter. The
 * order matters: first what is known about the world, then Wick, then those who react
 * to him, then what flies. */
static void tick(void){
  play.time++;
  saved.ticks++;
  if (play.fight < 99999) play.fight++;
  play.fight_near = play.fight < 240;
  tick_messages();
  tick_tally();
  play.shake -= (play.shake >> 3) + (play.shake > 0);
  play.flash -= (play.flash >> 3) + (play.flash > 0);
  if (play.stop){
    play.stop--;
    return;
  }
  if (play.died){
    if (play.died == 20) game_announce("fire-out");
    if (++play.died == 130) dark(THEN_WAKE, 0, 0);
  }
  int bound = play.held || play.died;
  if (bound){
    pad.x = 0;
    pad.y = 0;
    pad.jump = 0;
    pad.dash = 0;
    pad.fire = 0;
    special_held = 0;
    special_now = 0;
  }
  if (strata[play.stratum].steer && !play.died) strata[play.stratum].steer(&pad);
  if (!play.died) hero_tick(&wick, &pad);
  keep_in();
  sound_of_hero();
  teach_down();
  teach_held();
  teach_tick();
  flow_tick(wick.x, wick.y);
  thing_tick();
  draught_tick();
  if (strata[play.stratum].tick) strata[play.stratum].tick();
  if (deep_floor) deep_tick();
  rival_tick();
  if (crucible_on) crucible_tick();
  beast_tick();
  flame_tick(&pad, special_held, special_now, aim_x, aim_y);
  spit_news();
  spit_tick();
  mote_tick();
  mist_tick();
  spark_debris();
  spark_tick();
  move_camera(0);
  pad.jump = 0;
  pad.dash = 0;
  special_now = 0;
  if (play.time % 20 == 0) mark_seen();
  /* The music follows the danger slowly. */
  int goal = thing_boss >= 0 ? 256 : play.fight < 200 ? 256 : 0;
  play.danger = num_toward(play.danger, goal, goal ? 6 : 1);
}

/* How loud a loop is for what the simulation has counted of one kind (TALLY_) since
 * the last time, in a picture of so many ticks. What is out of sight counts a quarter.
 * A few cells can be heard, `half` of them make half of all the noise there can be, and
 * any number of them no more than that. */
static int loudness(int kind, int half, int ticks){
  static int was[2][TALLIES];
  int near = sim_news->tally[kind];
  int far = sim_news->far[kind];
  int n = num_max(near - was[0][kind], 0) + (num_max(far - was[1][kind], 0) >> 2);
  was[0][kind] = near;
  was[1][kind] = far;
  n = num_min(n / num_max(ticks, 1), 1 << 20);
  return n * 256 / (n + half);
}

/* What goes on around makes noise by itself. */
static void hear(int ticks){
  sound_loop(LOOP_FIRE, loudness(TALLY_FLAME, 600, ticks));
  sound_loop(LOOP_WATER, loudness(TALLY_WATER, 700, ticks));
  sound_loop(LOOP_LAVA, loudness(TALLY_LAVA, 100, ticks));
  sound_loop(LOOP_GRAIN, loudness(TALLY_GRAIN, 500, ticks));
  sound_loop(LOOP_HISS, num_max(loudness(TALLY_HISS, 40, ticks), loudness(TALLY_ACID, 40, ticks)));
  if (play.cold > 3 && wick.wet < 5) sound_loop(LOOP_GLOOM, num_min(play.cold * 9, 256));
  sound_danger(play.danger);
  sound_muffle(wick.wet > 6 ? 200 : 0);
}

/* Keys that act at once, and those that are held. */
#define MOUSE_HELD 600               /* refreshes after a movement of the mouse for which his hand counts as still being on it */
static void read_keys(void){
  int key;
  pad.x = (input_held['d'] | input_held[KEY_RIGHT]) - (input_held['a'] | input_held[KEY_LEFT]);
  pad.y = (input_held['s'] | input_held[KEY_DOWN]) - (input_held['w'] | input_held[KEY_UP]);
  pad.jump_held = input_held[' '] | input_held['z'];
  int aims = saved.aim && !crucible_on;                    /* the mouse has better things to do there */
  teach_hands(input_held[KEY_RIGHT] | input_held[KEY_LEFT] | input_held[KEY_DOWN] | input_held[KEY_UP], input_held['d'] | input_held['a'] | input_held['s'] | input_held['w'],
              aims && plat_frames() - input_moved < MOUSE_HELD);
  pad.fire = input_held['j'] | input_held['x'] | (aims && input_held[KEY_CLICK_LEFT]);
  pad.aims = input_held['j'] | input_held['x'] | input_held['k'] | input_held['c'];
  pad.brace = input_held[KEY_SHIFT] | input_held[KEY_SHIFT_RIGHT];
  play.brace = pad.brace;
  special_held = input_held['k'] | input_held['c'] | (aims && input_held[KEY_CLICK_RIGHT]);
  aim_x = 0;
  aim_y = 0;
  if (aims && (input_held[KEY_CLICK_LEFT] | input_held[KEY_CLICK_RIGHT])){
    aim_x = (scene->view.x + input_x / 2) << 8;
    aim_y = (scene->view.y + input_y / 2) << 8;
  }
  while ((key = input_key()) != 0){
    if (box_time){
      int runs = key == 'a' || key == 'd' || key == 'w' || key == 's' || (key >= KEY_RIGHT && key <= KEY_UP);
      int meant = key == 'e' || key == KEY_ENTER;
      /* What is still being written stands there at once: nothing is closed before it could be read. */
      if (!runs && box_time > (meant ? BOX_SEEN : BOX_STAYS) && box_time < BOX_WRITTEN(box_long)) box_time = BOX_WRITTEN(box_long);
      else if (box_time > (meant ? BOX_SEEN : BOX_STAYS + box_long)) box_read = 1;
      continue;
    }
    if (then) continue;
    if (crucible_on && crucible_key(key)) continue;
    if (key == ' ' || key == 'z'){
      pad.jump = 1;
      teach_did(wick.mode == HERO_HOLDS ? KEYS_LEAP : KEYS_PUFF);
    } else if (key == 'l' || key == 'v'){
      pad.dash = HAS_GIFT(GIFT_DASH);
      teach_did(pad.y < 0 ? KEYS_DASH_UP : KEYS_DASH);
    } else if (key == 'k' || key == 'c' || (saved.aim && key == KEY_CLICK_RIGHT)) lets_go();
    else if (key == 'i' || key == 'u' || key == 'r'){
      flame_next(key == 'u' ? -1 : 1);
      teach_did(KEYS_SALT);
    } else if (key == 'o' || key == 'f'){
      flame_form(1);
      teach_did(KEYS_FORM);
    } else if (key >= '1' && key <= '8'){
      flame_hue(key - '1');
      if (saved.hue == key - '1') teach_did(KEYS_SALT);    /* he knows how to change it, if not with those two keys */
    } else if (key == 'e') thing_use();
    else if (key == '0') speed_shown = !speed_shown;
    else if (key == 'm') screen = crucible_on ? SCREEN_NOTES : SCREEN_MAP;
    else if (key == KEY_TAB) screen = crucible_on ? SCREEN_NOTES : SCREEN_KIT;
    /* Whoever has just won need not wait for the end of the last scene. */
    else if (key == 'p' || key == KEY_ENTER) screen = rival_over == RIVAL_WON && (!rival_row || rival_on == STRATUM_LAST) ? SCREEN_RIVALS : SCREEN_PAUSE;
    if (screen == SCREEN_MAP) teach_did(KEYS_MAP);
    if (screen == SCREEN_KIT) teach_did(KEYS_KIT);
    if (screen != SCREEN_PLAY){
      sound_play(screen == SCREEN_MAP || screen == SCREEN_NOTES ? SFX_MAP : SFX_MENU_PICK, 180, 256);
      screen_open(screen);
      return;
    }
    if (key == 'i' || key == 'u' || key == 'r' || key == 'o' || key == 'f') kit_time = 260;
  }
  if (input_wheel && aims && !box_time && !then){
    flame_next(input_wheel < 0 ? -1 : 1);
    teach_did(KEYS_SALT);
    kit_time = 260;
  }
  if (!crucible_on) input_wheel = 0;
  if (box_read && box_time > BOX_STAYS){
    box_time = 0;
    box_read = 0;
    play.held = 0;
    sound_play(SFX_MENU_BACK, 140, 256);
  }
}

/* The key E hangs over what it would do something to, if that goes without saying ("E"); what it does not go without
 * saying for has a few words more ("E  sit down"), and what leads somewhere else only those. */
#define OFFER_BOB 5                  /* as a shift: it floats by a screen pixel or two */
static void draw_offer(void){
  int x;
  int y;
  char* offer = thing_offer(&x, &y);
  if (!offer) return;
  int key = offer[0] == 'E' && (!offer[1] || offer[1] == ' ');
  char* words = !key ? offer : offer[1] ? offer + 3 : "";
  int n = hud_length(words);
  /* The middle of all that, screen pixels, out of the way of the lantern, of a note, of a plate with a name, and of
   * whatever is said at the foot of the picture. */
  int half = (key ? ICON_W : 0) / 2 + n * 4;
  x = num_clamp((x - (scene->view.x << 8)) >> 7, half + 8, SCREEN_W * 2 - half - 8);
  y = num_clamp(((y - (scene->view.y << 8)) >> 7) - 12, note_time > 0 ? (below_note() + 3) * 8 : 72, 376);
  if (banner && y < banner_y * 2 + banner->h * 2 + 24) return;
  if (key) hud_key(PLACE_OVER, "E", x - n * 4, y + (num_sin(play.time * 14) >> 8 + OFFER_BOB), 0);
  if (n) hud_text((x + half) / 8 - n, (y - 8) / 8, INK_TEXT, words);
}

/* How many seconds an ember has left: above Wick himself, since nobody looks up at the lantern then. And over what would
 * give him his flame back there hangs a flame, which his sparks fly to (flame.c). */
#define LAST_ABOVE 9                 /* rows */
#define HOPE_ABOVE 40                /* screen pixels between that and the middle of the icon */
static void draw_last(void){
  int x;
  int y;
  char* text = word_with("#", play.ember / 60 + 1);
  int n = hud_length(text);
  int col = ((wick.x >> 8) - scene->view.x) / 4 - n / 2;
  int row = ((wick.y >> 8) - scene->view.y) / 4 - LAST_ABOVE;
  hud_text(num_clamp(col, 1, HUD_COLS - 1 - n), num_clamp(row, 4, 46), play.time & 16 ? INK_BAD : INK_TEXT, text);
  if (!flame_hope(&x, &y)) return;
  x = (x - scene->view.x) * 2;
  y = (y - scene->view.y) * 2 - HOPE_ABOVE + (num_sin(play.time * 40) >> 10);
  hud_icon(PLACE_OVER, hud_find("flame"), num_clamp(x, 24, SCREEN_W * 2 - 24) - ICON_W / 2, num_clamp(y, 72, 400) - ICON_W / 2);
}

/* The mark that the mouse aims with: four strokes in the colour of the fire around a white point, with a dark edge. */
#define PLACE_AIM 15
#define AIM_STAYS 300                /* refreshes for which it is seen after the mouse has moved */
#define AIM_IN 4                     /* pixels from its middle to where a stroke begins, */
#define AIM_OUT 11                   /* and to its end */
static void paint_aim(int colour){
  volatile unsigned short* out = hud_pixels(PLACE_AIM);
  for (int i = 0; i < ICON_W * ICON_W; i++){
    /* How far from the middle, which is between two pixels, along a stroke and across it. */
    int dx = num_abs(2 * (i % ICON_W) + 1 - ICON_W) >> 1;
    int dy = num_abs(2 * (i / ICON_W) + 1 - ICON_W) >> 1;
    int along = num_max(dx, dy);
    int across = num_min(dx, dy);
    int inside = across == 0 && ((along >= AIM_IN && along <= AIM_OUT) || along == 0);
    int edge = across <= 1 && ((along >= AIM_IN - 1 && along <= AIM_OUT + 1) || along <= 1);
    out[i] = inside ? along ? colour : 0x0FFF : edge ? 0 : ICON_CLEAR;
  }
}

/* It is there for whoever uses the mouse, and only for as long. */
static void draw_aim(void){
  static int painted = -1;           /* in which hue it is there */
  int held = input_held[KEY_CLICK_LEFT] | input_held[KEY_CLICK_RIGHT];
  if (!saved.aim || crucible_on || play.held || play.died || (!held && plat_frames() - input_moved > AIM_STAYS)) return;
  hud_icon(PLACE_AIM, icon_blank, input_x - ICON_W / 2, input_y - ICON_W / 2);
  /* Whatever has used the place last leaves its picture there until the next hud_flush. */
  if (!hud_holds(PLACE_AIM, icon_blank)) painted = -1;
  else if (painted != saved.hue){
    painted = saved.hue;
    paint_aim(fire_screen(saved.hue, 6));
  }
}

/* From back to front. Everything in the scene is drawn by the crew later on; here it
 * only gets into the lists. */
static void draw_world(void){
  sign_clear();
  shade_shimmer(play.time);
  flame_draw();
  thing_draw();
  if (strata[play.stratum].draw) strata[play.stratum].draw();
  if (deep_floor) deep_draw();
  if (crucible_on) crucible_draw();
  spark_draw_clouds();
  beast_draw();
  if (!play.died) hero_draw(&wick);
  if (strata[play.stratum].front) strata[play.stratum].front();
  if (deep_floor) deep_draw_front();
  spit_draw();
  mote_draw();
  /* The sparks of the draught ask for their lamps after everything else: a picture has room for LAMPS (light.h), and in
   * a full one it is their glow on the walls that is missed least. Were they asked before a room's own fires, a dozen of
   * them would put those out for as long as they fly. */
  draught_draw();
  mist_draw();
  spark_draw();
  for (int i = 0; i < 3; i++) scene->ambient[i] = deep_dims(game_look->ambient[i]) + (flash_hue < 0 ? play.flash * 5 : play.flash * 5 * (128 + fire_part(flash_hue, i)) >> 8);
}

/* One picture of the world with everything on it. */
static void play_frame(int ticks){
  int live = screen == SCREEN_PLAY || play.stratum == STRATUM_TITLE;     /* time goes on */
  if (screen == SCREEN_PLAY) read_keys();
  if (live){
    if (crucible_on) crucible_hands();
    for (int i = 0; i < ticks; i++) tick();
    if (box_time) box_time += ticks;
    curtain = num_toward(curtain, play.held && !box_time && !then && !crucible_on ? CURTAIN_HIGH : 0, CURTAIN_PACE * ticks);
    if (hearth_time){
      hearth_time += ticks;
      if (hearth_time > 260){
        hearth_time = 0;
        play.held = 1;
        dark(THEN_TALE, play.stratum, 0);
      }
    }
  }
  scene->steps = live && !play.stop ? ticks : 0;
  if (crucible_on) scene->steps = crucible_steps(scene->steps);
  place_view();
  draw_world();
  hud_wipe();
  if (screen == SCREEN_PLAY){
    if (curtain) hud_curtain(curtain);
    if (crucible_on) crucible_status();
    else if (!in_scene()){
      draw_status();
      draw_boss();
      if (strata[play.stratum].over) strata[play.stratum].over();
      if (wants_time) sign_show(wants_x, wants_y, wants_what);
      sign_draw();
    }
    draw_messages();
    if (speed_shown) hud_text_right(HUD_COLS - 1, 7, INK_DIM, word_with("# pictures a second", speed));
    if (box_time) draw_box();
    else if (play.ember && !play.died) draw_last();
    else draw_offer();
    if (!box_time && !in_scene()) teach_draw();
    draw_aim();
    hear(ticks);
  } else screen = screen_frame(screen, ticks);
  if (deep_landing && screen == SCREEN_PLAY && !then && !box_time){
    screen = SCREEN_LANDING;
    screen_open(screen);
  }
}

/* The picture has become black: go on. */
static void change(void){
  int what = then;
  then = THEN_NOTHING;
  fading = -1;
  if (what == THEN_ENTER){
    screen = SCREEN_PLAY;
    enter(then_a, then_b);
  }
  else if (what == THEN_WAKE) wake_up(then_a);
  else if (what == THEN_TITLE){
    deep_end(0);
    rival_end();
    crucible_end();
    save_visit(0);
    forget();
    teach_forget();
    tally_waits = -1;
    enter(0, -1);
    screen = SCREEN_TITLE;
    screen_open(screen);
  } else if (what == THEN_TALE){
    screen = SCREEN_TALE;
    tale_begin(then_a);
  } else if (what == THEN_QUIT) running = 0;
}

/* Back to the title. */
void game_leave(void){ dark(THEN_TITLE, 0, 0); }

/* Is the picture on its way to something else already? */
int game_leaves(void){ return then != THEN_NOTHING; }

/* Back to where he rested last, of his own will. */
void game_return(void){ dark(THEN_WAKE, 1, 0); }

/* Out of the program, through the dark. */
void game_quit(void){ dark(THEN_QUIT, 0, 0); }

/* Show how it went, and what else there is to fight. */
void game_rivals(void){
  if (!rival_over) rival_over = RIVAL_LOST;
  screen = SCREEN_RIVALS;
  screen_open(screen);
}

/* Into a stratum, from the menus. */
void game_start(int stratum, int rest){ dark(THEN_ENTER, stratum, rest); }

/* A picture story, before what comes after it. */
void game_tale(int which){ dark(THEN_TALE, which, 0); }

/* After a picture story. */
void game_told(void){
  screen = SCREEN_PLAY;
  play.held = 0;
  scene->forget = 1;
  if (play.stratum) sound_music(MUSIC_HEARTH);
}

/* How much lighter the picture is for each saved.bright, 1/16 octaves. */
static int lifts[4] = {0, 10, 20, -8};

int game_frame(int ticks){
  count_speed();
  input_poll();
  if (screen == SCREEN_TALE){
    hud_wipe();
    scene->steps = 0;
    scene->blank = 1;
    screen = screen_frame(screen, ticks);
  } else play_frame(ticks);
  if (fading > 0){
    fade += ticks * 6;
    if (fade >= 128) fade = 128;
  } else if (fade > 0) fade = num_max(fade - ticks * 5, 0);
  int lift = lifts[saved.bright & 3];
  if (fade != faded || lift != shade_lift){
    shade_lift = lift;
    shade_fade(fade);
    faded = fade;
  }
  if (fade > 90) hud_wipe();
  hud_flush();
  sound_turn();
  scene->view.frame++;
  crew_show();
  if (fading > 0 && fade >= 128) change();
  return running;
}

int game_init(void){
  int n;
  num_init();
  unsigned char* noise = (unsigned char*)plat_map_file("/firedamp/data/noise", &n);
  game_ui = (struct Ui*)plat_map_file("/firedamp/data/ui", &n);
  game_cards = (struct Ui*)plat_map_file("/firedamp/data/cards", &n);
  game_look = (struct Look*)plat_shared_pages(LOOK_MOST);
  figures = (struct Figures*)plat_shared_pages(FIGURES_MOST);
  if (!noise || !game_ui || !game_look || !figures || world_init() || sim_init() || light_init() || shade_init(noise) || grip_init()
      || skin_init() || scene_init() || edit_init() || land_init() || crew_init() || hud_init() || flow_init() || spark_init()
      || spit_init() || beast_init() || save_init() || deep_init() || rival_init() || draught_init()) return -1;
  /* The title's look is also for what is shown before the first stratum is built. */
  if (fetch("/firedamp/data/#.look", STRATUM_TITLE, game_look, LOOK_MOST) <= 0) return -1;
  shade_look(game_look);
  skin_figures(0, (struct Figures*)plat_map_file("/firedamp/data/all.fig", &n));
  skin_figures(1, figures);
  fire_init();
  sound_init();
  thing_init();
  if (crucible_init()) return -1;
  strata_init();
  screens_init();
  save_fresh();
  return 0;
}

/* Begin at once in the deep shaft, with all that is in it. */
static void begin_deep(void){
  save_fresh();
  for (int i = 1; i <= STRATUM_LAST; i++) saved.lamps[i] = LIT_LAMPS | LIT_BOSS | LIT_HEARTH | LIT_SEEN;
  deep_begin(deep_any(), 0);
}

void game_begin(int first){
  hud_open(game_ui);
  find_icons();
  input_open();
  crew_start();
  /* After the others, or they would hold on to the pipe by which the process of
   * the sound notices that the game has died. */
  sound_start();
  sound_levels(saved.voice, saved.music, saved.effects);
  if (first){
    save_visit(1);
    if (first == STRATUM_DEEP){
      begin_deep();
      first = deep_stratum();
    } else if (first == STRATUM_CRUCIBLE){
      save_read();
      crucible_begin();
    } else save_equip(first);
    enter(first, -1);
    screen = SCREEN_PLAY;
  } else {
    enter(0, -1);
    screen = SCREEN_TITLE;
    screen_open(screen);
  }
}

void game_end(void){
  crew_stop();
  sound_stop();
  input_close();
  hud_close();
}
