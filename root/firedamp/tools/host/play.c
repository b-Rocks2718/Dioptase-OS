/* Plays the game on the development machine from a script, for looking at it and
 * for testing it. tools/play.py builds and runs this and turns its pictures into
 * PNG files.
 *
 *   play <directory of the game> <output directory> <stratum, 0 for the title> <script>
 *
 * The script is words, done one after the other (with - as the script, line by line
 * as they arrive on the standard input, each answered with "ready"):
 *
 *   wait N               N ticks go by with the keys as they are
 *   KEYS N               the same with these keys held: right 40, up+jump 12
 *                        (left right up down jump fire special dash brace)
 *   tap KEY              pressed for 3 ticks (also: use map pause enter tab next
 *                        prev form back 1..8, and any letter)
 *   press KEY, release KEY
 *   mouse X Y            where the pointer is on the 640 x 480 screen
 *   drag X Y N           it goes there in N ticks
 *   wheel N              and its wheel is turned by N notches
 *   shot NAME            a picture
 *   hits NAME            the same, with a red line around everything that fire can hit
 *   film NAME N K        K pictures, N ticks apart, the keys stay as they are;
 *                        with keys: film NAME right+jump N K
 *   every N              from now on a picture every N ticks, whatever else goes on
 *                        (0: no longer), for the whole of a long replay on one sheet
 *   movie NAME           from now on every picture is appended to that file or pipe,
 *                        a PPM each, 60 for a second
 *   hear NAME            from now on what is to be heard is written there, a timeline
 *                        that tools/sound/render.py turns into sound
 *   steer X Y N          hold the arrows (and leap) towards a place of the map, in
 *                        characters, as a player would, for at most N ticks
 *   guard N R            stand and spit at the nearest enemy that can be seen within
 *                        R cells, aiming one of eight ways, and leap over a weevil
 *                        that charges, until none is left or N ticks have gone by
 *   waves N R            the same through the waves of the brawl Wick is in, going
 *                        after enemies of its room that are farther or behind
 *                        something, until it is won or N ticks have gone by (R at
 *                        most 150, how far the game bends spits towards enemies)
 *   mother N             fight the Mother of Moths of stratum 2 as a player who
 *                        knows her would, for at most N ticks (see boss_fight)
 *   goto X Y             put the hero at a place of the map, in characters
 *   to KIND N            put it beside thing N of a kind: to lamp 0, to altar 0
 *   nth KIND K           the same for the K-th thing of a kind in the map's list
 *   onward N             take the way out to stratum N, unless he is there already
 *   walk KIND N          go to thing N of a kind on foot, or to where such a creature
 *                        begins, like "walk valve 1": it looks for a way that Wick
 *                        can go, plays it, and fires at what comes near. nthwalk
 *                        KIND K goes to the K-th in the list, walkto X Y to a
 *                        place in characters. Fails if it does not get there
 *   noway X Y            fail if it does: for what has to be shut
 *   chess N              fight the boss with the keys for at most N ticks: again and
 *                        again it tries out, in a copy of the game, what a handful of
 *                        things a player might do would cost and bring, and does the
 *                        best. Ends when the boss is gone or nothing can be taken from
 *                        it any more. Fails if Wick dies
 *   clumsy K             from now on such a fight is up to K ticks late with what it has
 *                        decided, as somebody is who has to see it first: for what a
 *                        fight costs a player who is not perfect
 *   stand X              along the ground to a column of the map, in characters, and stop right there
 *   stander N K          stand where he is and spit at the boss with the mouse without pause, and with K 1 let his
 *                        special out as well, taking whatever comes, for at most N ticks or until one of them has
 *                        fallen: the player who never moves and never looks at the lanterns. Says how it went
 *   melt DX DY N         how fast the boss falls at the very least: Wick hangs so many cells from its middle, comes to
 *                        no harm, and spits and lets his special out at it with the mouse without pause, for at most
 *                        N ticks; prints how its life goes down
 *   engine N             fight Old Hundredweight as somebody does who has understood it, for at most N ticks
 *   foreman K N          the same against the Foreman, for at most N ticks: K 0 careful, 1 middling, 2 careless; 3 and 4
 *                        stay at one of his levers, the right or the left one (foreman.h)
 *   tam K N              the same against Tam until his ice is gone, with the keys alone: K 0 careful, 1 middling,
 *                        2 careless, 3 stands still and spits, 4 stands still beside a brazier, 5 never uses the
 *                        lance, 6 only just learning it, 7 knows him well (tam.h)
 *   choir K N            the same against the Choir: K 0 careful, 1 middling, 2 careless; 3 sees everything at once, 4 stands
 *                        still and spits, 5 keeps one salt for all of the face (choir.h)
 *   fight N              fight whoever is there like a player of middling skill, for
 *                        at most N ticks, or until nobody is left; prints how it went
 *   versus NAME N        the same against creatures of that name only, until none of them is about
 *   chase NAME N         run after a creature of that name without firing, for at most N ticks,
 *                        until none of them is there any more; fails if it is still there
 *   think N              the same by somebody who knows the enemy and thinks ahead (think.c);
 *                        takes about a minute for a minute
 *   shoot KIND N T       fire at thing N of a kind with the mouse for T ticks; shootat X Y T
 *                        at a place, in map characters
 *   lands DX DY WITH     spit (fire or special) at a place so many cells from Wick with the mouse, and print
 *                        how close to it that comes
 *   near NAME            wait until such an enemy is within 60 cells (at most 600 ticks)
 *   spawn NAME DX DY     an enemy beside the hero, cells
 *   mark N               all enemies there are get this mark (MARK_ of beast.h)
 *   seed N               other random numbers from here on
 *   god 1                nothing hurts any more (0: again)
 *   story 1              several walks follow each other in one game: expect does not mind more salts, gifts and
 *                        forms than it was told, nor how large the flame is, which tags there are, or a death
 *   alone 1              no creature is about any more (0: again)
 *   full                 a full flame
 *   give                 every salt, form and gift
 *   kill                 the boss, or else all enemies, take 9999 points
 *   poke FIELD N         a field of the boss, or else of the nearest enemy: life state timer a b c d e f
 *   die                  Wick's fire goes out, whatever he wears
 *   hurt N               the boss, or else all enemies, lose N points whatever
 *                        protects them, but keep the last one
 *   tale N               picture story N: 0 the prologue, 1..6 a hearth burns, 7 the end
 *   light                all three lamps of the stratum burn
 *   won                  so does its boss: `again' shows how it is after him
 *   done KIND K          the K-th thing of a kind in the map's list has been used up (tears, levers, brawls)
 *   again                the stratum is built anew, as after the title: for what `done' changes
 *   resume               the same, and he wakes up where he would if he went on from the title
 *   hearths N            all that burns in the first N strata does; 7: the story is over
 *   deep N FLOOR         a new run in the deep shaft number N, at that floor (of the strata "hearths" named, or of all), with
 *                        whatever chance has given on the way
 *   great N MOOD         and there the hall of the great one of stratum N, with what else is wrong with it (MOOD_ of
 *                        deep.h; 0: nothing)
 *   floor N MOOD         or an ordinary floor of stratum N
 *   landing              in the deep shaft, with the lift's offers on the screen: take one of them, and go down, by
 *                        turns the first way and the second
 *   promises S F         build the first F floors of S shafts, and fail if one of them is not what was said of it on
 *                        the landing above, if one of two ways is better than the other in every respect, or if
 *                        something on its map is out of reach
 *   rival N              the great one of stratum N once more, as from the title; 0: all seven in a row
 *   set NAME N           a field of saved: hue form heat most embers gifts forms salts ring worn tallies level aim
 *                        (and flame in 1/16 points, ember in ticks, lamps: the lamps of this stratum, rest: where he
 *                        wakes up, a lamp or 1000 and the number of another thing, and known: a bit for each of the
 *                        keys that need no cap over him any more, see teach.c)
 *   atleast NAME BITS    say whether all these bits are set in such a field (most,
 *                        flame, embers: whether it is at least that much): a proof
 *                        that something was reached; the play ends with 4 if one was not
 *   state                print what is going on
 *   draught              print where the draught leads from here, and how far that is
 *   follows              could Wick go the way that the draught shows from here? Prints every stretch of it
 *                        between two holds that takes him much longer than it should, or that nobody gets over
 *   cost                 print how much work the last picture was
 *   lights               print every lamp of the last picture: where it is, in cells and from Wick, its reach and its colour
 *   expect NAME N        fail unless a saved field or the lamps have this value
 *   try N NAME V ( ... ) what is between the brackets again and again, until the field of that name (as for
 *                        expect; also signal7 for that signal, tag7 for that tag, 1 if he has it, col and row,
 *                        where Wick is, in characters, and boss, what the great one is at, its state)
 *                        is V; fail if it still is not after N times. A way that is not found and an expect
 *                        that is not met in there only end that attempt
 *   signal ID N          fail unless that map signal has this value
 *   used KIND K          fail unless the K-th thing of a kind in the map's list has been used up, like a chest that was
 *                        opened; creatures are counted by their names, as for nthwalk
 *   await ID N           wait until that signal is on; fail if it is not after N ticks
 *   around N             print the materials of the cells N to each side of Wick
 *   origin               what the next three count from: where Wick is now, cells
 *   block DX DY W H MAT  a block of a material (its number, 0: nothing) with its upper left corner there
 *   put DX DY VX VY      Wick is there, in the air, with that speed (1/256 cells a tick)
 *   upon DX DY R BACK    fail unless he is within R cells of that place and his back points up, down, left or
 *                        right, which says what he holds on to; "air" if it has to be nothing, "any" for all
 *   beasts               print every beast and where it is
 *   cells X Y W H        the matter of a part of the map (in characters), a letter
 *                        for every two cells each way: see cells() for the letters
 *   chart NAME           the whole stratum as a plan with its things, at half size
 *   reach                which things can be got at, and how (see below)
 *   bot SEED N           random keys for N ticks, with checks that nothing is broken;
 *                        in the deep shaft it also gets through the landings
 *   roam SEED N          the same stress without use or menu keys that can leave the map
 *   brawl N              a fighter for rooms full of water, for at most N ticks or until no enemy
 *                        is about: it finds its way out of the water, and takes sodium for what
 *                        swims. Only keys, and only what a player sees
 *   swim X Y N           swim straight to a place of the map, at most N ticks, off whatever is in the way
 *   until x|y <|> V N    keys stay as they are until Wick is left or right of, above or below a place of
 *                        the map, at most N ticks
 *   weir N               fight the Weir like a player of middling skill, for at most N ticks
 *                        or until one of the two is dead; prints how it went. "care" and "clumsy"
 *                        before it make it a worse one
 *   recover N            after a defeat: go on until he can act once more, at most N ticks, and say how many it took
 *   does STATE N         keys stay as they are until the boss does number STATE of the
 *                        things it can do, at most N ticks
 *   who                  print all creatures that are there: where, life, state
 *   cost N               keys stay as they are for N ticks; prints what a picture costs: cells
 *                        awake, changes to the world, lamps, words of creatures
 *   awake NAME N         a picture of the cells that are awake in the next N ticks, around what is seen
 *   duel N CARE          fight for at most N ticks, or until nobody has been about for a while (duel.h);
 *                        of 100 decisions it looks at what is coming in CARE
 *   hunt NAME N          go after all enemies of that name that are not far, or of any with "any",
 *                        for at most N ticks
 *   care N               how careful it is at that (see duel); 90 if nothing is said
 *   ears K               from now on "duel" and "hunt" see as late and as badly as the K-th player of the word "choir",
 *                        and need as long as that one to burn another salt
 *   clerk SEED N         the same with Enter, which soon leads into all menus
 *   aim N                fight like `fight', but with the pointer, which moves no faster than a hand does
 *   words                show a hint as long as they get, for a look at where it stands
 *   say N                Marl says line N (script.h), for a film
 *   reads N              from now on print whatever stands written on the screen for N ticks (0: no more), with the tick
 *                        and where Wick is then: for a look at how much there is to read
 *   hands SEED N         for the crucible: the mouse goes everywhere, pours, clears,
 *                        and all keys of the bench are pressed
 *   quit                 end the game properly and stop
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "../../plat.h"
#include "../../num.h"
#include "../../world.h"
#include "../../sim.h"
#include "../../grip.h"
#include "../../skin.h"
#include "../../scene.h"
#include "../../crew.h"
#include "../../land.h"
#include "../../input.h"
#include "../../stratum1.h"
#include "../../stratum7_last.h"
#include "../../game.h"
#include "../../beast.h"
#include "../../flame.h"
#include "../../thing.h"
#include "../../spit.h"
#include "../../strata.h"
#include "../../ui.h"
#include "../../deep.h"
#include "../../rival.h"
#include "host.h"
#include "path.h"
#include "../../draught.h"
#include "eel.h"
#include "think.h"

static char* out_dir;
static int god;
static int alone;
static int hearths = 7;              /* the last stratum whose hearth burns, for the deep shaft, see "hearths" */
static int quiet;

/* Say which word of the script went wrong, and stop with 2. */
static void fail(char* what, char* word){
  fprintf(stderr, "play: %s: %s\n", what, word ? word : "(end of the script)");
  exit(2);
}

/* ---- Keys ---- */

/* What a key is called in a script. */
struct KeyName { char* name; int key; };
static struct KeyName key_names[] = {
  {"left", KEY_LEFT}, {"right", KEY_RIGHT}, {"up", KEY_UP}, {"down", KEY_DOWN}, {"jump", ' '}, {"fire", 'x'}, {"special", 'c'},
  {"dash", 'v'}, {"brace", KEY_SHIFT}, {"use", 'e'}, {"map", 'm'}, {"pause", 'p'}, {"enter", KEY_ENTER}, {"tab", KEY_TAB},
  {"next", 'i'}, {"prev", 'u'}, {"form", 'o'}, {"back", KEY_BACKSPACE}, {"space", ' '}, {"click", KEY_CLICK_LEFT}, {"click2", KEY_CLICK_RIGHT},
  {"1", '1'}, {"2", '2'}, {"3", '3'}, {"4", '4'}, {"5", '5'}, {"6", '6'}, {"7", '7'}, {"8", '8'}, {0, 0}
};

/* The keys of a word like up+jump. Returns how many, 0 if it is none. */
static int keys_of(char* word, int* keys){
  char part[64];
  int n = 0;
  while (*word){
    int len = strcspn(word, "+");
    if (len > 60) return 0;
    memcpy(part, word, len);
    part[len] = 0;
    word += len + (word[len] == '+');
    int i = 0;
    while (key_names[i].name && strcmp(key_names[i].name, part)) i++;
    int letter = part[0] >= 'a' && part[0] <= 'z' && !part[1];
    if ((!key_names[i].name && !letter) || n >= 8) return 0;
    keys[n++] = letter ? part[0] : key_names[i].key;
  }
  return n;
}

/* ---- Time ---- */

static int alive = 1;
static double busy;                  /* seconds spent in the game */
static int pictures;
static int crowded;                  /* ticks in which the scene had no room for more changes to the world */
static char crowded_at[60];          /* the first of them */
static int glaring;                  /* pictures that had no room for another lamp */
static char glaring_at[80];          /* the first of them */
static int film_every;               /* see "every" */
static FILE* movie;                  /* see "movie" */

/* ---- What there is to read (see "reads") ---- */

#define ROWS 60
#define COLS 80
#define FIRST_LETTER_TILE 64         /* hud.c, TILE_FONT: two tiles for each letter from FONT_FIRST on, the upper one first */
static int reads;                    /* so long something has to stand there, 0: nothing is printed */
static char line_now[60][84];        /* what each row says, */
static int line_since[60];           /* since when, */
static char line_told[60][84];       /* and what has been printed of it last */

/* The letters of one row, with blanks where there are none; "" if it is not one that letters begin on. */
static void line_of(int row, char* out){
  int any = 0;
  for (int col = 0; col < COLS; col++){
    int tile = plat_cells[row * COLS + col] & 255;
    int below = plat_cells[(row + 1) * COLS + col] & 255;
    int is = tile >= FIRST_LETTER_TILE && !(tile & 1) && below == tile + 1;
    out[col] = is ? FONT_FIRST + (tile - FIRST_LETTER_TILE) / 2 : ' ';
    any |= is;
  }
  int end = any ? COLS : 0;
  while (end && out[end - 1] == ' ') end--;
  out[end] = 0;
}

/* Print what has stood there for long enough and is new, one row after the other. */
static void read_screen(void){
  for (int row = 0; row < ROWS - 1; row++){
    char now[84];
    line_of(row, now);
    if (strcmp(now, line_now[row])){
      strcpy(line_now[row], now);
      line_since[row] = pictures;
    }
    if (pictures - line_since[row] < reads || !strcmp(now, line_told[row])) continue;
    strcpy(line_told[row], now);
    char* text = now + strspn(now, " ");
    if (*text) printf("reads %d.%d at %.1f %.1f row %d: %s\n", play.stratum, play.time, wick.x / 4096.0, wick.y / 4096.0, row, text);
  }
}

/* One tick of the game, one picture if they are wanted, and the time it took. */
static void frame(void){
  struct timespec a, b;
  if (!alive) return;
  if (god){
    play.flame = num_max(play.flame, game_most() / 2);
    play.ember = 0;
    play.safe = num_max(play.safe, 5);
  }
  if (alone) beast_clear();
  host_frames++;
  clock_gettime(CLOCK_MONOTONIC, &a);
  alive = game_frame(1);
  clock_gettime(CLOCK_MONOTONIC, &b);
  busy += (b.tv_sec - a.tv_sec) + (b.tv_nsec - a.tv_nsec) * 1e-9;
  pictures++;
  if (reads) read_screen();
  if (host_scene && host_scene->edits >= SCENE_EDITS && !crowded++) snprintf(crowded_at, sizeof crowded_at, "tick %d of stratum %d", play.time, play.stratum);
  if (host_scene && host_scene->lamps >= LAMPS && !glaring++) snprintf(glaring_at, sizeof glaring_at, "tick %d of stratum %d, at %d,%d", play.time, play.stratum, wick.x >> 12, wick.y >> 12);
  if (film_every && host_paint && pictures % film_every == 0){
    char path[600];
    snprintf(path, sizeof path, "%s/t-%06d.ppm", out_dir, pictures);
    host_shot(path);
  }
  if (movie && host_paint) host_shot_to(movie);
  if (!alive && !quiet) printf("the game has ended\n");
}

/* Several, with the keys as they are. */
static void frames(int n){ for (int i = 0; i < n; i++) frame(); }

/* A picture of now. If none are painted at the moment, one is. */
static void shot(char* name){
  char path[600];
  int paint = host_paint;
  if (!paint){
    /* Two pictures, so that light and all have settled. */
    host_paint = 1;
    frame();
  }
  snprintf(path, sizeof path, "%s/%s.ppm", out_dir, name);
  host_shot(path);
  host_paint = paint;
}

/* A picture with a red line around everything that fire can hit: what is painted and
 * what can be hit should be about the same. */
static void hits(char* name){
  static unsigned char rgb[SCREEN_H * 2][SCREEN_W * 2 * 3];
  static char in[SCREEN_H * 2 + 1][SCREEN_W * 2 + 1];
  char path[600];
  shot(name);
  snprintf(path, sizeof path, "%s/%s.ppm", out_dir, name);
  FILE* f = fopen(path, "r+b");
  if (!f) fail("cannot be opened again", path);
  for (int lines = 0; lines < 1;) if (fgetc(f) == '\n') lines++;
  long from = ftell(f);
  if (fread(rgb, 1, sizeof rgb, f) != sizeof rgb) fail("is shorter than the picture", path);
  for (int y = 0; y < SCREEN_H * 2; y++) for (int x = 0; x < SCREEN_W * 2; x++){
    int none[2] = {0, 0};
    in[y + 1][x + 1] = beast_at((scene->view.x << 8) + x * 128, (scene->view.y << 8) + y * 128, 0, none) >= 0;
    if (in[y + 1][x + 1] == in[y][x + 1] && in[y + 1][x + 1] == in[y + 1][x]) continue;
    unsigned char* at = &rgb[y][x * 3];
    at[0] = 255;
    at[1] = 20;
    at[2] = 20;
  }
  fseek(f, from, SEEK_SET);
  fwrite(rgb, 1, sizeof rgb, f);
  fclose(f);
}

/* ---- What is going on ---- */

/* A line about Wick and one about each enemy that is near, for the word "state". */
static void state(void){
  int n = 0;
  for (int i = 0; i < BEASTS; i++) n += beasts[i].kind != 0;
  printf("tick %d stratum %d at %.1f %.1f (cell %d %d) mode %d v %d %d flame %d/%d ember %d died %d hue %d form %d embers %d enemies %d held %d lamps %d boss %d music %d said %d back %d %d run %d sense %d view %d %d\n",
         play.time, play.stratum, wick.x / 4096.0, wick.y / 4096.0, wick.x >> 8, wick.y >> 8, wick.mode, wick.vx, wick.vy, play.flame >> 4, game_most() >> 4,
         play.ember, play.died, saved.hue, saved.form, saved.embers, n, play.held, saved.lamps[play.stratum], thing_boss >= 0 ? beasts[thing_boss].life : -1, host_music, host_spoken, wick.nx, wick.ny, wick.run, wick.sense, scene->view.x, scene->view.y);
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (b->kind && (b->far < 160 || i == thing_boss)) printf("  %s at %d %d life %d/%d state %d timer %d far %d sees %d burning %d chill %d thing %d\n",
                                         b->kind->name, (b->x >> 8) - (wick.x >> 8), (b->y >> 8) - (wick.y >> 8), b->life, b->most, b->state, b->timer, b->far, b->sees, b->burning, b->chill, b->thing);
  }
}

/* Every beast there is, wherever it is, with its place in characters. */
static void beasts_all(void){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (b->kind) printf("  %s at %.1f %.1f life %d/%d state %d far %d sees %d thing %d\n", b->kind->name, b->x / 4096.0, b->y / 4096.0, b->life, b->most, b->state, b->far, b->sees, b->thing);
  }
}

/* The matter of a part of the map as letters, one for every two by two cells
 * (the top left one of them): blank air and gas, f flame, ~ liquid, : loose
 * matter, # rock and the like, M metal, G glass, W wood, v vine, root and moss,
 * x web, * burning, F fuse, R rope, and ? anything else. */
static void cells(int x, int y, int w, int h){
  static char letters[MATS];
  memset(letters, '?', sizeof letters);
  for (int m = 0; m < GAS_END; m++) letters[m] = ' ';
  for (int m = GAS_END; m < LIQUID_END; m++) letters[m] = '~';
  for (int m = LIQUID_END; m < LOOSE_END; m++) letters[m] = ':';
  letters[FLAME] = 'f';
  letters[ROCK] = letters[BEDROCK] = letters[OBSIDIAN] = '#';
  letters[HARDROCK] = 'H';
  letters[DIRT] = 'd';
  letters[BRICK] = 'B';
  letters[METAL] = letters[HOTMETAL] = 'M';
  letters[GLASS] = letters[CRYSTAL] = letters[ICE] = 'G';
  letters[WOOD] = 'W';
  letters[VINE] = letters[MOSS] = letters[FUNGUS] = 'v';
  letters[WEB] = 'x';
  letters[BURNING] = letters[COKE] = '*';
  letters[FUSE] = 'F';
  letters[ROPE] = 'R';
  printf("cells from %d %d (x across, y down, a letter for 2 cells):\n", x, y);
  for (int j = 0; j < h; j += 2){
    printf("  %4d ", y + j);
    for (int i = 0; i < w; i += 2) putchar(letters[CELL_MAT(world_at(x + i, y + j)) & (MATS - 1)]);
    putchar('\n');
  }
}

/* What the pictures of the next n ticks cost, on average: the cells that are awake,
 * by material, the changes to the world, by kind, with the cells they look at, and
 * what is drawn. */
static void cost(int n){
  static long awake[MATS], count[20], cells[20];
  long all = 0, lamps = 0, words = 0, specks = 0, most = 0;
  memset(awake, 0, sizeof awake);
  memset(count, 0, sizeof count);
  memset(cells, 0, sizeof cells);
  for (int t = 0; t < n; t++){
    frame();
    struct Scene* s = host_scene;
    int x0 = num_clamp((s->view.x - 96) & ~31, 32, WORLD_W - 32 - 512);
    int y0 = num_max(s->view.y - 96, WORLD_RIM + 8);
    int y1 = num_min(s->view.y + 332, world->height - WORLD_RIM - 8);
    long now = 0;
    for (int y = y0; y < y1; y++) for (int w = x0 >> 5; w < (x0 + 512) >> 5; w++){
      unsigned bits = world_wake[world->now][(y << WAKE_SHIFT) + w];
      for (int b = 0; bits; b++, bits >>= 1) if (bits & 1){
        awake[CELL_MAT(world_at((w << 5) + b, y))]++;
        now++;
      }
    }
    all += now;
    if (now > most) most = now;
    for (int i = 0; i < s->edits; i++){
      struct Edit* e = &s->edit[i];
      int k = e->kind;
      count[k]++;
      cells[k] += k == EDIT_BOX || k == EDIT_SWAP ? e->r * e->a : k == EDIT_CELL || k == EDIT_FORCE ? 1 : k == EDIT_DOOR ? 2000 : 22 * e->r * e->r / 7;
    }
    lamps += s->lamps;
    words += s->bodies;
    specks += s->specks;
  }
  printf("cost of a picture: %ld cells awake (most %ld):", all / n, most);
  for (int m = 0; m < MATS; m++) if (awake[m] >= n) printf(" material %d %ld,", m, awake[m] / n);
  printf(" lamps %.1f, words of creatures %ld, specks %ld;", (double)lamps / n, words / n, specks / n);
  for (int k = 0; k < 20; k++) if (count[k]) printf(" edit %d: %.2f with %ld cells,", k, (double)count[k] / n, cells[k] / n);
  printf("\n");
}

/* A plan of all that is simulated around the picture, one pixel for each cell, where
 * those shine that are awake: the more of the next n ticks, the brighter. */
static void awake_plan(char* name, int n){
  static unsigned char seen[WAKE_WORDS / WAKE_W][WORLD_W];
  char path[600];
  memset(seen, 0, sizeof seen);
  for (int t = 0; t < n; t++){
    frame();
    for (int y = 0; y < world->height; y++) for (int w = 0; w < WAKE_W; w++){
      unsigned bits = world_wake[world->now][(y << WAKE_SHIFT) + w];
      for (int b = 0; bits; b++, bits >>= 1) if (bits & 1) seen[y][(w << 5) + b] = num_min(seen[y][(w << 5) + b] + 255 / n + 1, 255);
    }
  }
  int x0 = num_clamp((scene->view.x - 96) & ~31, 32, WORLD_W - 32 - 512);
  int y0 = num_clamp(scene->view.y - 96, WORLD_RIM + 8, world->height - 428);
  snprintf(path, sizeof path, "%s/%s.ppm", out_dir, name);
  FILE* f = fopen(path, "wb");
  fprintf(f, "P6 512 428 255\n");
  for (int y = y0; y < y0 + 428; y++) for (int x = x0; x < x0 + 512; x++){
    int mat = CELL_MAT(world_at(x, y));
    int in = x >= scene->view.x && x < scene->view.x + SCREEN_W && y >= scene->view.y && y < scene->view.y + SCREEN_H;
    int lit = seen[y][x];
    int dim = in ? 1 : 2;
    fputc(num_max(lit, (mat >= LIQUID_END ? 90 : 0) / dim), f);
    fputc(num_max(lit * 3 / 4, (mat >= LIQUID_END ? 90 : 0) / dim), f);
    fputc((mat >= LIQUID_END ? 90 : mat >= GAS_END ? 150 : 24) / dim, f);
  }
  fclose(f);
}

/* What shone in the last picture. */
static void lights(void){
  struct Scene* s = scene_last();
  printf("%d lamps, at most %d\n", s->lamps, LAMPS);
  for (int i = 0; i < s->lamps; i++){
    struct Lamp* l = &s->lamp[i];
    printf("  %d %d, from Wick %d %d: reach %d, colour %d %d %d\n", l->x >> 8, l->y >> 8, l->x - wick.x >> 8, l->y - wick.y >> 8, l->reach, l->red, l->green, l->blue);
  }
}

/* How much work the last picture gave the machine. A lamp costs by the blocks it
 * reaches, which is what limits the pictures a second first: the light of all lamps
 * and the matter are worked out one after the other. */
static void work(void){
  int now = 0;
  while (scene_numbered(now) != scene) now++;
  struct Scene* s = scene_numbered((now + SCENES - 1) % SCENES);
  int blocks = 0;
  int awake = 0;
  int kinds[MATS] = {0};
  for (int i = 0; i < s->lamps; i++) blocks += s->lamp[i].reach * s->lamp[i].reach * 3;
  for (int y = s->view.y; y < s->view.y + SCREEN_H; y++) for (int x = s->view.x; x < s->view.x + SCREEN_W; x++){
    if (!(world_wake[world->now][(y << WAKE_SHIFT) + (x >> 5)] >> (x & 31) & 1)) continue;
    awake++;
    kinds[CELL_MAT(world_at(x, y))]++;
  }
  int most = 0;
  for (int i = 1; i < MATS; i++) if (kinds[i] > kinds[most]) most = i;
  printf("work: tick %d, %d lamps over %d blocks, %d cells awake (%d of material %d), %d specks, %d words of bodies, %d edits, %d plates\n",
         play.time, s->lamps, blocks, awake, kinds[most], most, s->specks, s->bodies, s->edits, s->shows);
  printf("  reach of the lamps:");
  for (int i = 0; i < s->lamps; i++) printf(" %d", s->lamp[i].reach);
  printf("\n");
  /* The creatures (the orders are those of skin.c): a ball costs by its pixels and
   * a little by itself, and every creature is laid over the picture as a sheet as
   * large as its outline. */
  int* w = s->body;
  int* end = w + s->bodies;
  int balls = 0;
  int pixels = 0;
  int sheets = 0;
  int bodies = 0;
  int own_balls = 0;
  int own_pixels = 0;
  int own_sheet = 0;
  while (w < end){
    int kind = w[0] & 15;
    int n = 0;
    int r = 0;
    if (kind == 1) n = 1, r = w[3];
    else if (kind == 2) n = 1, r = w[3];
    else if (kind == 3) n = num_max(num_abs(w[4] - w[1]), num_abs(w[5] - w[2])) / num_max((w[3] + w[6]) / 4, 200) + 2, r = (w[3] + w[6]) / 2;
    own_balls += n;
    own_pixels += n * ((r >> 4) * (r >> 4) * 201 >> 14);
    if (kind == 0){
      int x0 = num_max(w[2], s->view.x);
      int y0 = num_max(w[3], s->view.y);
      int x1 = num_min(w[4], s->view.x + SCREEN_W);
      int y1 = num_min(w[5], s->view.y + SCREEN_H);
      own_sheet = x1 > x0 && y1 > y0 ? (x1 - x0) * (y1 - y0) : 0;
      own_balls = own_pixels = 0;
      if (!own_sheet){
        w += w[1];
        continue;
      }
    }
    if (kind == 5){
      bodies++;
      balls += own_balls;
      pixels += own_pixels;
      sheets += own_sheet;
      if (own_balls > 60 || own_sheet > 12000) printf("  a body of %d balls, %d pixels, on a sheet of %d\n", own_balls, own_pixels, own_sheet);
    }
    w += kind == 0 ? 6 : kind == 1 || kind == 7 ? 4 : kind == 2 ? 6 + (int)sizeof(char*) / 4 : kind == 3 ? 7 : kind == 4 || kind == 5 ? 3 : 8;
  }
  printf("  %d bodies of %d balls, %d pixels, on sheets of %d\n", bodies, balls, pixels, sheets);
}

/* ---- The whole stratum in one picture ---- */

static unsigned char* chart_rgb;
static int chart_w;
static int chart_h;

/* One pixel of the chart, if it is on it. */
static void dot(int x, int y, int r, int g, int b){
  if (x < 0 || y < 0 || x >= chart_w || y >= chart_h) return;
  unsigned char* p = chart_rgb + (y * chart_w + x) * 3;
  p[0] = r;
  p[1] = g;
  p[2] = b;
}

/* What each material looks like on a chart: plain colours that can be told
 * apart, whatever the look of the stratum. */
static int chart_ink[MATS] = {
  0x20242c, 0x5a5a60, 0x9aa0a8, 0xa040c0, 0x101828, 0x6a7a20, 0xffa040, 0, 0x2a62d8, 0x7a5a10, 0x2c2018, 0x80e020, 0xff5a00, 0x40e0c0, 0xe8d8a0, 0x281038,
  0xd8c070, 0x8a8078, 0x706868, 0x383840, 0xe8f0f8, 0x505050, 0xf0d8d8, 0xf0e040, 0x90c050, 0xff8020, 0, 0, 0x7d6a5c, 0x54484e, 0x8a5c30, 0xb06048,
  0xc89040, 0x2e2a30, 0xa0d8f0, 0x90a0b0, 0xe0a0f0, 0xb0f0e0, 0x4a9040, 0x60b030, 0xd070a0, 0xe0e0e0, 0xf0e0b0, 0x403060, 0xff9030, 0xff6020, 0xff7040, 0x302830,
  0xc04020, 0xb08040, 0xe8e0c8, 0xff2040, 0xff40ff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

/* The whole stratum at half size in those colours, with a line every 16
 * characters; play.py writes the names of the things beside their places. Open
 * sky is dark blue, a wall behind is dark grey. */
static void chart(char* name){
  char path[600];
  chart_w = land->width * TILE / 2;
  chart_h = land->height * TILE / 2;
  chart_rgb = calloc(chart_w * chart_h, 3);
  for (int y = 0; y < chart_h; y++){
    for (int x = 0; x < chart_w; x++){
      int at = (y * 2 << WORLD_SHIFT) + x * 2;
      int c = world_cells[at];
      int ink = chart_ink[CELL_MAT(c)];
      if (!c) ink = world_wall[at] ? 0x24262c : 0x141c40;
      int more = (x & 127) == 0 || (y & 127) == 0 ? 24 : 0;
      dot(x, y, num_min(255, (ink >> 16) + more), num_min(255, (ink >> 8 & 255) + more), num_min(255, (ink & 255) + more));
    }
  }
  /* The way of the draught from where Wick is. */
  static unsigned short way[4096];
  int n = draught_way(way, 4096);
  for (int i = 0; i < n; i++)
    for (int k = 0; k < 9; k++) dot((way[i] & (MAP_W - 1)) * 8 + 3 + k % 3, way[i] / MAP_W * 8 + 3 + k / 3, 255, 220, 40);
  snprintf(path, sizeof path, "%s/%s.ppm", out_dir, name);
  FILE* f = fopen(path, "wb");
  fprintf(f, "P6 %d %d 255\n", chart_w, chart_h);
  fwrite(chart_rgb, 3, chart_w * chart_h, f);
  fclose(f);
  free(chart_rgb);
  snprintf(path, sizeof path, "%s/%s.txt", out_dir, name);
  f = fopen(path, "w");
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    fprintf(f, "%d %d %s %s %d %d\n", t->x / 2, t->y / 2, t->kind, t->word[0] ? t->word : "-", t->value, t->more);
  }
  fclose(f);
}

/* ---- Can it be reached? ---- */

/* From the hero's place the body, a disc of BODY cells, is moved through the
 * world as it is built. "free": through open space and what flows. "burn": also
 * through what a plain flame removes. "dig": and through loose and soft ground.
 * "hues": and through crusts of the Damp whose salts he has, crystal, glass, ice and
 * obsidian. "later": and through the other crusts. "wall": not even so. Doors that a
 * signal opens count as open for "free" in the second number. Then come steps of 4
 * cells. A bowl only has to be reached by fire, which also gets through gaps ("fire"). */
#define BODY 4
#define WAYS_THERE 6
#define FIRE_ONLY 5
static int hardness(int cell){
  int mat = CELL_MAT(cell);
  if (mat < LIQUID_END) return 0;
  if (mat == WOOD || mat == VINE || mat == MOSS || mat == WEB || mat == FUNGUS || mat == ROPE || mat == FUSE || mat == TALLOW || mat == COKE || mat == BURNING) return 1;
  if (mat < LOOSE_END || mat == DIRT || mat == COAL) return 2;
  if (mat == WARD) return saved.salts >> WARD_HUE(CELL_COL(cell)) & 1 ? 3 : 4;
  if (mat == CRYSTAL || mat == GLASS || mat == ICE || mat == OBSIDIAN || mat == HOTMETAL) return 3;
  return 9;
}

/* What opens on its own or for a signal: the area it takes up, in cells. Returns 0 for
 * everything else. The slabs and bars of the Drowned Cistern are explained in
 * stratum3.c; behind its "peep" is a wall that a sneeze blows away. */
static int moves(struct Thing* t, int* x0, int* y0, int* x1, int* y1){
  char* k = t->kind;
  int flat = !strcmp(k, "plug") || !strcmp(k, "hatch");
  int peep = !strcmp(k, "peep");
  if (!flat && !peep && strcmp(k, "door") && strcmp(k, "gate") && strcmp(k, "flood") && strcmp(k, "grate")) return 0;
  *x0 = t->x - 32;
  *x1 = flat || peep ? t->x + t->value * TILE + 32 : t->x + 32;
  *y0 = flat ? t->y - 32 : peep ? t->y - 20 : t->y - 104;
  *y1 = flat ? t->y + 32 : peep ? t->y + 12 : t->y + 16;
  return 1;
}

/* For the word "reach": which things of the map can be got at, and what one has to be
 * able to do for that. It goes over a map of squares of four cells, first where
 * nothing is in the way, then through what burns, and so on. */
static void reach(void){
  static char* names[WAYS_THERE] = {"free", "burn", "dig", "hues", "later", "fire"};
  int w = WORLD_W / 4;
  int h = world->height / 4;
  int* hard = calloc(w * h, sizeof(int));
  int* steps[WAYS_THERE];
  int* queue = malloc(w * h * sizeof(int));
  for (int y = 0; y < h; y++){
    for (int x = 0; x < w; x++){
      int most = 0;
      for (int j = -BODY; j <= BODY; j += 2)
        for (int i = -BODY; i <= BODY; i += 2)
          if (i * i + j * j <= BODY * BODY){
            int k = hardness(world_at(x * 4 + 2 + i, y * 4 + 2 + j));
            if (k > most) most = k;
          }
      hard[y * w + x] = most;
    }
  }
  for (int i = 0; i < land->things; i++){
    int x0, y0, x1, y1;
    if (!moves(&land->thing[i], &x0, &y0, &x1, &y1)) continue;
    for (int y = y0 / 4; y <= y1 / 4; y++)
      for (int x = x0 / 4; x <= x1 / 4; x++)
        if (x >= 0 && y >= 0 && x < w && y < h && hard[y * w + x] == 9) hard[y * w + x] = 10;
  }
  for (int k = 0; k < WAYS_THERE; k++){
    int in = 0;
    int out = 0;
    steps[k] = malloc(w * h * sizeof(int));
    for (int i = 0; i < w * h; i++) steps[k][i] = -1;
    if (k == FIRE_ONLY){
      /* From wherever Wick gets to, through every gap. */
      for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++){
          int open = 0;
          for (int j = 0; j < 16; j++) open += CELL_MAT(world_at(x * 4 + (j & 3), y * 4 + (j >> 2))) < LIQUID_END;
          hard[y * w + x] = open > 3 ? 0 : 99;
          if (steps[k - 1][y * w + x] < 0) continue;
          steps[k][y * w + x] = steps[k - 1][y * w + x];
          queue[in++] = y * w + x;
        }
    }
    int start = (wick.y >> 10) * w + (wick.x >> 10);
    /* The hero may be standing in a corner: begin at the nearest free place. */
    for (int r = 0; r < 6 && hard[start] > k && k != FIRE_ONLY; r++)
      for (int d = -r; d <= r; d++) for (int e = -r; e <= r; e++)
        if (hard[start + e * w + d] <= k){ start += e * w + d; r = 6; d = e = 99; }
    if (k != FIRE_ONLY){
      steps[k][start] = 0;
      queue[in++] = start;
    }
    while (out < in){
      int at = queue[out++];
      int near[4] = {at - 1, at + 1, at - w, at + w};
      for (int i = 0; i < 4; i++){
        int to = near[i];
        if (to < 0 || to >= w * h || steps[k][to] >= 0) continue;
        if (hard[to] > k && hard[to] != 10) continue;
        steps[k][to] = steps[k][at] + 1;
        queue[in++] = to;
      }
    }
  }
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    char* kind = t->kind;
    if (!strcmp(kind, "stamp") || !strcmp(kind, "stampm") || !strcmp(kind, "hang") || !strcmp(kind, "wall") || !strcmp(kind, "light") || !strcmp(kind, "spot")) continue;
    int found = -1;
    int dist = 0;
    int ways = strcmp(kind, "bowl") ? FIRE_ONLY : WAYS_THERE;
    for (int k = 0; k < ways && found < 0; k++){
      for (int r = 0; r < 7 && found < 0; r++)
        for (int d = -r; d <= r; d++) for (int e = -r; e <= r; e++){
          int x = t->x / 4 + d;
          int y = t->y / 4 + e;
          if (x < 0 || y < 0 || x >= w || y >= h || steps[k][y * w + x] < 0 || found >= 0) continue;
          found = k;
          dist = steps[k][y * w + x];
        }
    }
    printf("reach %-8s %-10s %3d %3d at %5.1f %5.1f  %s %d\n", kind, t->word[0] ? t->word : "-", t->value, t->more, t->x / 16.0, t->y / 16.0, found < 0 ? "wall" : names[found], dist);
  }
  free(hard);
  free(queue);
  for (int k = 0; k < WAYS_THERE; k++) free(steps[k]);
}

/* ---- A player that tries everything ---- */

/* What must be true at all times. On the title page, and while the picture gets dark
 * before a run in the deep shaft, his flame is still that of another game. */
#define DARK_TICKS 60
static void check(void){
  static int above;                  /* ticks for which he has had more flame than there is room for */
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  if (x < WORLD_RIM || y < WORLD_RIM || x >= WORLD_W - WORLD_RIM || y >= world->height - WORLD_RIM){
    printf("BROKEN: the hero has left the world at %d %d, tick %d\n", x, y, play.time);
    exit(3);
  }
  above = play.stratum && play.flame > game_most() + 16 ? above + 1 : 0;
  if (play.flame < 0 || above > DARK_TICKS || saved.embers < 0){
    printf("BROKEN: flame %d of %d, embers %d, tick %d\n", play.flame, game_most(), saved.embers, play.time);
    exit(3);
  }
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (b->kind && !(b->kind->flags & KIND_BOSS) && (b->x < -99999 || b->y < -99999 || b->x > (WORLD_W << 8) + 99999 || b->y > (world->height << 8) + 99999)){
      printf("BROKEN: %s has left the world at %d %d, tick %d\n", b->kind->name, b->x >> 8, b->y >> 8, play.time);
      exit(3);
    }
  }
}

/* A tick of a fight. */
static void checked(void){
  frame();
  check();
}

#define BOT_ROAM 0
#define BOT_MAP 1
#define BOT_MENU 2

/* Gameplay stress can stay in the current run or cover the menu transitions. */
static void bot(int seed, int n, int mode){
  unsigned r = seed * 2654435761u + 1;
  int dir = 0;
  int left = 0;
  static int dirs[8][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
  for (int i = 0; i < n && alive; i++){
    r = r * 1103515245 + 12345;
    unsigned q = r >> 12;
    if (--left < 0){
      dir = q % 8;
      left = 10 + (q >> 4) % 70;
    }
    host_key(KEY_RIGHT, dirs[dir][0] > 0);
    host_key(KEY_LEFT, dirs[dir][0] < 0);
    host_key(KEY_DOWN, dirs[dir][1] > 0);
    host_key(KEY_UP, dirs[dir][1] < 0);
    if (q % 23 == 0) host_key(' ', !input_held[' ']);
    if (q % 31 == 0) host_key('x', !input_held['x']);
    if (q % 97 == 0) host_key('c', !input_held['c']);
    if (q % 61 == 0) host_key('v', !input_held['v']);
    if (mode >= BOT_MAP && q % 211 == 0) host_key('e', !input_held['e']);
    if (q % 307 == 0) host_key('i', !input_held['i']);
    if (q % 401 == 0) host_key('o', !input_held['o']);
    if (mode >= BOT_MAP && q % 1009 == 0) host_key('m', !input_held['m']);
    /* In the deep shaft it goes down from the landings, and begins again after the last page. */
    int page = mode == BOT_MAP && deep_floor && (deep_landing || play.died);
    if ((mode == BOT_MENU || page) && q % 71 == 0) host_key(KEY_ENTER, !input_held[KEY_ENTER]);
    frame();
    check();
  }
  for (int i = 0; i < 256; i++) host_key(i, 0);
}

/* ---- A hand that steers ---- */

#define STEER_STUCK 40               /* ticks without headway before it tries another way */
#define STEER_TRY 36                 /* ticks that another way is tried */

/* Hold the arrows and the leap key that steer as asked, and let go of the rest of them. */
static void steer_keys(int kx, int ky, int jump){
  host_key(KEY_RIGHT, kx > 0);
  host_key(KEY_LEFT, kx < 0);
  host_key(KEY_DOWN, ky > 0);
  host_key(KEY_UP, ky < 0);
  host_key(' ', jump);
}

/* What is under a place ahead of Wick: 0 ground to run on, 1 nothing (a drop),
 * 2 water or the like. */
static int under(int x, int y){
  for (int down = 2; down <= 30; down += 2){
    int mat = CELL_MAT(world_at(x, y + down));
    if (mat >= GAS_END && mat < LIQUID_END) return 2;
    if (IS_FIRM(mat)) return 0;
  }
  return 1;
}

/* Is there a gap or a pool just ahead of Wick on the side kx, with ground again
 * within a leap beyond it? That is what a player leaps over. */
static int gap_ahead(int kx){
  int x0 = wick.x >> 8;
  int y0 = wick.y >> 8;
  if (!under(x0 + kx * 12, y0)) return 0;
  for (int ahead = 18; ahead <= 100; ahead += 6) if (!under(x0 + kx * ahead, y0)) return 1;
  return 0;
}

/* Holds the keys that a player would hold to bring Wick to (x, y), in cells, until
 * he is within `close` cells of it or `most` ticks have gone by. Like a player it
 * knows only where Wick is, what he holds on to and where it wants to go. It holds
 * the arrows towards the goal (Wick runs on along walls and ceilings while they
 * are held), climbs a wall that is in the way, leaps when the goal is above or a
 * gap or water is ahead, and lets go of a ceiling when the goal is below. When
 * Wick has made no headway for a while it tries, in turn, a leap, the other way
 * round, the arrow up or down alone and the arrow across alone. Says how it
 * went. */
static int steer(int x, int y, int most, int close){
  int best = 1 << 30;
  int since = 0;
  int plan = 0;                      /* 0 towards it, 1 leap, 2 back, 3 up or down alone, 4 across alone */
  int plan_left = 0;
  int tried = 0;
  int jump_left = 0;
  int side = 1;                      /* which way to look for an edge when the goal is straight below */
  for (int i = 0; i < most && alive; i++){
    int dx = x - (wick.x >> 8);
    int dy = y - (wick.y >> 8);
    int d = num_length(num_clamp(dx, -4000, 4000), num_clamp(dy, -4000, 4000));
    if (d <= close){
      steer_keys(0, 0, 0);
      if (!quiet) printf("steer: at %d %d after %d ticks (tick %d)\n", x / TILE, y / TILE, i, play.time);
      return 1;
    }
    if (d < best - 3){
      best = d;
      since = 0;
    } else since++;
    int holds = wick.mode == HERO_HOLDS;
    int ground = holds && wick.ny < -150;
    int ceiling = holds && wick.ny > 100;
    int kx = dx > 4 ? 1 : dx < -4 ? -1 : 0;
    int ky = dy > 6 ? 1 : dy < -6 ? -1 : 0;
    int jump = 0;
    /* On a floor "down" does nothing but spoil the climb over what is in the
     * way, unless the goal is well below. */
    if (ground && dy <= 16) ky = 0;
    /* Held up by a wall in the way of a goal that is not well below: climb it. */
    if (holds && kx && wick.nx * kx < -150 && dy < 20 && since > 8) ky = -1;
    if (plan_left > 0 && --plan_left == 0) plan = 0;
    if (since > STEER_STUCK && !plan_left){
      tried++;
      plan = 1 + tried % 4;
      plan_left = STEER_TRY;
      since = 0;
      best = d;
      side = -side;
      jump_left = 0;
    }
    if (plan == 1){
      /* A leap, held high, towards the goal or away from where it stuck. */
      if (plan_left == STEER_TRY - 1) jump_left = 22;
      if (!kx) kx = side;
      ky = dy < 0 ? -1 : 0;
    } else if (plan == 2) kx = kx ? -kx : side;
    else if (plan == 3){
      if (!ky) ky = side;
      kx = 0;
    } else if (plan == 4){
      if (!kx) kx = side;
      ky = 0;
    } else if (dy > 16 && ceiling){
      /* Below: let go. */
      if (!jump_left) jump_left = 3;
    } else if (dy > 16 && ground && num_abs(dx) < 24){
      /* Straight below: run to an edge. */
      kx = side;
    } else if (dy < -24 && ground && num_abs(dx) < 90 && !jump_left && since > 6) jump_left = 22;
    else if (ground && kx && dy < 24 && num_abs(dx) > 20 && !jump_left && gap_ahead(kx)) jump_left = 22;
    if (wick.mode == HERO_FLIES && dy < 0 && wick.vy < 0 && input_held[' ']) jump = 1;
    if (jump_left > 0){
      /* The key goes down at the start of a leap and is held while it rises. */
      jump = jump_left < 22 || !input_held[' '];
      jump_left--;
    }
    steer_keys(kx, ky, jump);
    if (getenv("STEER_TRACE") && i % 10 == 0) printf("  steer %d: at %.1f %.1f mode %d n %d %d keys %d %d %d plan %d since %d\n", i, wick.x / 4096.0, wick.y / 4096.0, wick.mode, wick.nx, wick.ny, kx, ky, jump, plan, since);
    frame();
  }
  steer_keys(0, 0, 0);
  if (!quiet) printf("steer: did not get to %d %d, stuck at %.1f %.1f (tick %d)\n", x / TILE, y / TILE, wick.x / 4096.0, wick.y / 4096.0, play.time);
  return 0;
}

/* ---- A hand that fights ---- */

/* The nearest enemy within `most` cells that a player would aim at: alive, not
 * a switch or the like, not hidden, and with nothing firm between it and Wick.
 * NULL if there is none. */
static struct Beast* foe_seen(int most){
  struct Beast* best = NULL;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->life <= 0 || (b->kind->flags & KIND_CALM) || ((b->kind->flags & KIND_HIDDEN) && !b->shown) || !b->sees) continue;
    if (b->far < most && (!best || b->far < best->far)) best = b;
  }
  return best;
}

/* A weevil of stratum 2 that comes at Wick along his floor, close: one that has
 * lowered its snout and runs at him, which a player leaps over straight up (it
 * runs on into whatever is behind him, which throws it on its back), or one
 * that only walks into him, which he leaps over towards its back, away from its
 * snout. Returns 0 for none, else the way to steer in the leap: 2 for straight
 * up, -1 or 1 across. (Its states as in stratum2_beasts.c.) */
#define WEEVIL_WALKS 0
#define WEEVIL_CHARGES 1
#define WEEVIL_WINDUP 30
#define WEEVIL_LEAP 60               /* cells from Wick at which he leaps over a charge */
#define WEEVIL_STEP 34               /* and over one that walks */
#define WEEVIL_INSIDE 12             /* or from inside one, whichever way it looks */
static int weevil_comes(void){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || strcmp(b->kind->name, "weevil") || (b->state != WEEVIL_CHARGES && b->state != WEEVIL_WALKS)) continue;
    int dx = (wick.x - b->x) >> 8;
    if (num_abs((wick.y - b->y) >> 8) >= 40) continue;
    if (num_abs(dx) < WEEVIL_INSIDE) return -b->facing;
    if (dx * b->facing <= 0) continue;
    if (b->state == WEEVIL_CHARGES && b->timer >= WEEVIL_WINDUP && num_abs(dx) < WEEVIL_LEAP) return 2;
    if (b->state == WEEVIL_WALKS && num_abs(dx) < WEEVIL_STEP) return -b->facing;
  }
  return 0;
}

/* Wick stands (Shift held, so that the arrows only aim) and spits at the nearest
 * enemy within `most` cells, aiming as a player does with the arrows, one of
 * eight ways, until none is left or `ticks` have gone by; leaps over a weevil
 * that comes at him (see weevil_comes). Says how it went. */
static int guard(int ticks, int most){
  int i = 0;
  int leap = 0;                      /* ticks left of a leap */
  int across = 0;                    /* the way it steers in it */
  for (; i < ticks && alive; i++){
    struct Beast* b = foe_seen(most);
    if (!b) break;
    int comes = leap == 0 && wick.mode == HERO_HOLDS ? weevil_comes() : 0;
    if (comes){
      leap = 30;
      across = comes == 2 ? 0 : comes;
    }
    if (leap > 0){
      /* The jump held for a high leap, and down again. */
      host_key(KEY_SHIFT, 0);
      host_key('x', 0);
      steer_keys(across, 0, leap > 16);
      leap--;
      frame();
      continue;
    }
    int dx = (b->x - wick.x) >> 8;
    int dy = (b->y - wick.y) >> 8;
    int kx = num_abs(dx) * 2 >= num_abs(dy) ? (dx > 0) - (dx < 0) : 0;
    int ky = num_abs(dy) * 2 >= num_abs(dx) ? (dy > 0) - (dy < 0) : 0;
    host_key(KEY_SHIFT, 1);
    host_key('x', 1);
    steer_keys(kx, ky, 0);
    frame();
  }
  steer_keys(0, 0, 0);
  host_key(KEY_SHIFT, 0);
  host_key('x', 0);
  struct Beast* left = foe_seen(most);
  if (!quiet) printf("guard: %s after %d ticks (tick %d), flame %d\n", left ? left->kind->name : "none left", i, play.time, play.flame >> 4);
  return !left;
}

/* The map's thing of the brawl whose room Wick is in or nearest to, or -1. */
static int brawl_here(void){
  int best = -1;
  int best_d = 1 << 30;
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    if (!thing_same(t->kind, "brawl")) continue;
    int cx = (t->x + (t->value << TILE_SHIFT) / 2) - (wick.x >> 8);
    int cy = (t->y + (t->more << TILE_SHIFT) / 2) - (wick.y >> 8);
    int d = num_length(num_clamp(cx, -4000, 4000), num_clamp(cy, -4000, 4000));
    if (d < best_d){
      best_d = d;
      best = i;
    }
  }
  return best;
}

/* The nearest enemy in the room of a brawl (the map's thing t) that a player
 * would see on the screen, whether there is a clear line to it or not, or NULL. */
static struct Beast* foe_in_room(int t){
  struct Thing* r = &land->thing[t];
  struct Beast* best = NULL;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    int x = b->x >> 8;
    int y = b->y >> 8;
    if (!b->kind || b->life <= 0 || (b->kind->flags & KIND_CALM) || ((b->kind->flags & KIND_HIDDEN) && !b->shown)) continue;
    if (x < r->x || y < r->y || x >= r->x + (r->value << TILE_SHIFT) || y >= r->y + (r->more << TILE_SHIFT)) continue;
    if (!best || b->far < best->far) best = b;
  }
  return best;
}

/* Spits at an enemy for n ticks, aiming one of eight ways, though nothing is
 * clear between them: a player who sees it in a heap of spores or behind silk
 * spits at it all the same, and what hides it burns away. */
static void spit_through(struct Beast* b, int n){
  for (int k = 0; k < n && alive && b->kind && b->life > 0; k++){
    int dx = (b->x - wick.x) >> 8;
    int dy = (b->y - wick.y) >> 8;
    int kx = num_abs(dx) * 2 >= num_abs(dy) ? (dx > 0) - (dx < 0) : 0;
    int ky = num_abs(dy) * 2 >= num_abs(dx) ? (dy > 0) - (dy < 0) : 0;
    host_key(KEY_SHIFT, 1);
    host_key('x', 1);
    steer_keys(kx, ky, 0);
    frame();
  }
  steer_keys(0, 0, 0);
  host_key(KEY_SHIFT, 0);
  host_key('x', 0);
}

/* Fights through the brawl of the room Wick stands in: spits at whatever comes
 * within `most` cells with a clear line to it (see guard); when there is none,
 * goes for a while towards the nearest enemy in the room, as a player goes after
 * one that is too far or behind something; else waits for the next wave. A
 * player whose spits do not tell on an enemy (all eight ways are blocked, by a
 * loom, say) goes towards it as well: so does this hand when the one it spat at
 * has lost nothing in two rounds; next to one that is hidden (in a heap of the
 * spores of stratum 2, say) it spits at it (spit_through). Until the brawl is
 * won or `ticks` have gone
 * by. Says how it went. `most` should not be more than the 150 cells within
 * which the game bends a spit towards an enemy, or the spits, which go only
 * eight ways, miss. */
static int walk(int x, int y, int near);

/* For the word "waves": what a player does in a room that has shut its bars. */
static int waves(int ticks, int most){
  int t = brawl_here();
  int i = 0;
  int vain = 0;                      /* rounds of spitting that did the enemy no harm */
  if (t < 0) fail("there is no brawl in this stratum", 0);
  quiet++;
  while (i < ticks && alive && !game_done(t)){
    struct Beast* far;
    struct Beast* b = foe_seen(most);
    if (b && vain < 2){
      int n = num_min(30, ticks - i);
      int life = b->life;
      guard(n, most);
      i += n;
      vain = b->kind && b->life >= life ? vain + 1 : 0;
    } else if ((far = b ? b : foe_in_room(t)) != NULL){
      /* Into reach of it if there is a clear line to it, else up to it: along
       * a way that Wick can go (walk), straight where there is none. */
      int near = b || !far->sees ? 20 : most * 2 / 3;
      int start = play.time;
      vain = 0;
      if (!far->sees && far->far <= near + 8) spit_through(far, num_min(30, ticks - i));
      else if (walk(far->x >> 8, far->y >> 8, near) < 0 && play.time == start) steer(far->x >> 8, far->y >> 8, num_min(40, ticks - i), near);
      if (play.time == start) frame();
      i += play.time - start;
    } else {
      frame();
      i++;
    }
  }
  quiet--;
  if (!quiet) printf("waves: %s after %d ticks (tick %d), flame %d\n", game_done(t) ? "won" : "not won", i, play.time, play.flame >> 4);
  return game_done(t);
}

/* ---- A hand for the Mother of Moths (stratum 2) ---- */

/* Her states and moments as in stratum2_mother.c, and the lanterns'. A player
 * sees them as her poses: the wings go up before a gust, the eyes blaze before
 * a swoop or a rush, she shivers before she sheds; and sees which lanterns are
 * still in their silk. */
#define MO_FEEDS 2
#define MO_GUSTS 3
#define MO_SWOOPS 4
#define MO_SHEDS 5
#define MO_FALLS 7
#define MO_RAGES 8
#define MO_STORMS 9
#define MO_GUST_STRIKES 37
#define MO_SWOOP_WARNS 42
#define MO_SHED_WARNS 34
#define MO_RAGE_WARNS 36
#define MO_RAGE_CYCLE 110
#define LAMP_BARE 0
#define LAMP_WRAPPED 1
#define LAMP_WARY 40                 /* cells across from a lantern within which he keeps her from it, once one has
                                      * fallen on her (at the full pace) */
#define BOSS_LEAD 12                 /* ticks before her body would reach him at which one who has seen her coming
                                      * dashes: no sooner, for a dash up is over before a rush is there */
#define BOSS_DODGE 30                /* ticks a dodge takes: the dash, and waiting for her to go by */
#define BOSS_REACTS 8                /* ticks from her setting off to the dash: a quick player who expects it
                                      * (BOSS_REACTS in the environment plays a slower one) */
#define BOSS_NEAR 70                 /* cells across: closer than this, back off */
#define BOSS_FAR 150                 /* farther than this, come closer: spits are bent to her within that */

/* Is nothing firm on the straight line between two places (1/256 cells)? */
static int line_clear(int x0, int y0, int x1, int y1){
  int n = num_length((x1 - x0) >> 8, (y1 - y0) >> 8) / 4 + 1;
  for (int k = 1; k < n; k++){
    int x = x0 + (int)((long long)(x1 - x0) * k / n);
    int y = y0 + (int)((long long)(y1 - y0) * k / n);
    if (IS_FIRM(CELL_MAT(world_at(x >> 8, y >> 8)))) return 0;
  }
  return 1;
}

/* Where on the floor to stand to spit at a place (1/256 cells), in cells across:
 * straight below it or where it is up at a slant of one in one, with a clear
 * line to it (the brass galleries stand under some of the lanterns), the
 * nearest such place to Wick; -1 if there is none. */
static int spot_for(int tx, int ty){
  int up = (wick.y - ty) >> 8;
  int best = -1;
  for (int k = -1; k <= 1; k++){
    int x = (tx >> 8) + k * up;
    if (x < play.arena[0] + 12 || x > play.arena[2] - 12) continue;
    if (!line_clear(x << 8, wick.y - 2000, tx, ty)) continue;
    if (best < 0 || num_abs(x - (wick.x >> 8)) < num_abs(best - (wick.x >> 8))) best = x;
  }
  return best;
}

/* The spot (as spot_for) nearest to Wick from which to spit at a lantern still
 * in its silk; -1 if there is none. *lantern is the lantern. */
static int lantern_spot(struct Beast** lantern){
  int best = -1;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* l = &beasts[i];
    if (!l->kind || strcmp(l->kind->name, "hall-lamp") || l->state != LAMP_WRAPPED) continue;
    int x = spot_for(l->x, l->y);
    if (x >= 0 && (best < 0 || num_abs(x - (wick.x >> 8)) < num_abs(best - (wick.x >> 8)))){
      best = x;
      *lantern = l;
    }
  }
  return best;
}

/* Spit one of eight ways towards a place, standing (Shift held, so that the
 * arrows only aim). */
static void aim_at(int x, int y){
  int dx = (x - wick.x) >> 8;
  int dy = (y - wick.y) >> 8;
  int kx = num_abs(dx) * 2 >= num_abs(dy) ? (dx > 0) - (dx < 0) : 0;
  int ky = num_abs(dy) * 2 >= num_abs(dx) ? (dy > 0) - (dy < 0) : 0;
  host_key(KEY_SHIFT, 1);
  host_key('x', 1);
  host_key('v', 0);
  steer_keys(kx, ky, 0);
}

/* Run one way across, not spitting. Wick runs round the end of a gallery onto
 * its underside: from there, and from a wall he would only climb, he lets go
 * (a leap from a ceiling is a drop). */
static void run_across(int kx){
  int holds = wick.mode == HERO_HOLDS;
  int off = holds && (wick.ny > 100 || (num_abs(wick.nx) > 150 && wick.nx * kx > 0));
  host_key(KEY_SHIFT, 0);
  host_key('x', 0);
  host_key('v', 0);
  steer_keys(kx, 0, off && !input_held[' ']);
}

/* Is there room for Wick's chest at (x, y), 1/256 cells? */
static int room_for(int x, int y){
  return !grip_firm(x, y) && !grip_firm(x - 768, y) && !grip_firm(x + 768, y) && !grip_firm(x, y - 768) && !grip_firm(x, y + 768);
}

/* The way to dash out of the line along which her body comes, as a player reads
 * it from how she moves: on as she goes now. Tries the eight ways and staying,
 * Wick's dash stopped by what is firm, and takes the one that keeps him
 * farthest from her body over the next 36 ticks. */
static void best_dodge(struct Beast* m, int* kx, int* ky){
  int f = m->f;
  long long fx = m->x;
  long long fy = m->y + 30 * f;
  long long vx = m->vx;
  long long vy = m->vy;
  long long rx = 22 * f + 2500;      /* her body's half width and height, and Wick's */
  long long ry = 48 * f + 2000;
  long long best = -1;
  *kx = 0;
  *ky = 0;
  for (int k = 0; k < 9; k++){
    int ax = k % 3 - 1;
    int ay = k / 3 - 1;
    int step = ax && ay ? 1060 : 1500;
    long long wx = wick.x;
    long long wy = wick.y;
    long long worst = 1LL << 60;
    for (int t = 0; t < 36; t++){
      if (t < 11 && (ax || ay) && room_for((int)wx + ax * step, (int)wy + ay * step)){
        wx += ax * step;
        wy += ay * step;
      }
      long long ex = (wx - (fx + vx * t)) * 256 / rx;
      long long ey = (wy - (fy + vy * t)) * 256 / ry;
      if (ex * ex + ey * ey < worst) worst = ex * ex + ey * ey;
    }
    if (worst > best){
      best = worst;
      *kx = ax;
      *ky = ay;
    }
  }
}

/* In how many ticks her body, going on as it goes, reaches where Wick is now;
 * 99 if it does not within 40. */
static int reach_ticks(struct Beast* m){
  long long rx = 22 * m->f + 2500;   /* her body's half width and height, and Wick's */
  long long ry = 48 * m->f + 2000;
  for (int t = 0; t < 40; t++){
    long long ex = (wick.x - (m->x + (long long)m->vx * t)) * 256 / rx;
    long long ey = (wick.y - (m->y + 30LL * m->f + (long long)m->vy * t)) * 256 / ry;
    if (ex * ex + ey * ey < 65536) return t;
  }
  return 99;
}

/* Where across (cells) the nearest place is at which something firm overhead
 * covers all of Wick, as the brass galleries of her hall do; -1 if none. */
static int shelter_x(void){
  int wx = wick.x >> 8;
  int wy = wick.y >> 8;
  int best = -1;
  for (int x = play.arena[0] + 6; x < play.arena[2] - 6; x++){
    int covered = 1;
    for (int k = -3; k <= 3 && covered; k++){
      int roof = 0;
      for (int y = wy - 90; y < wy - 12 && !roof; y++) roof = IS_FIRM(CELL_MAT(world_at(x + k, y)));
      covered = roof;
    }
    if (covered && (best < 0 || num_abs(x - wx) < num_abs(best - wx))) best = x;
  }
  return best;
}

/* With BOSS_LEDGER in the environment, the hands that fight a boss keep a
 * ledger by the boss's state: the ticks it spent in each, the harm it took and
 * the life it won back there, and the flame Wick lost and won meanwhile. */
static int ledger_ticks[16];
static int ledger_harm[16];
static int ledger_heal[16];
static int ledger_hurt[16];
static int ledger_warm[16];

/* One tick of the fight, played and written down. With BOSS_LEDGER=2 every
 * loss of Wick's is printed too, with the boss's state and the one before. */
static void ledger_frame(void){
  static int before = -1;
  static int now = -1;
  struct Beast* m = thing_boss >= 0 && beasts[thing_boss].kind ? &beasts[thing_boss] : NULL;
  struct Kind* kind = m ? m->kind : NULL;
  int state = m ? m->state & 15 : 0;
  int life = m ? m->life : 0;
  int flame = play.flame;
  if (state != now){
    before = now;
    now = state;
  }
  frame();
  if (!m) return;
  if (play.flame < flame && getenv("BOSS_LEDGER") && atoi(getenv("BOSS_LEDGER")) > 1)
    printf("ledger: tick %d, Wick lost %d; her state %d (timer %d), before it %d\n", play.time, (flame - play.flame) >> 4, state, m->timer, before);
  ledger_ticks[state]++;
  if (m->kind == kind && m->life < life) ledger_harm[state] += life - m->life;
  if (m->kind == kind && m->life > life) ledger_heal[state] += m->life - life;
  if (play.flame < flame) ledger_hurt[state] += flame - play.flame;
  if (play.flame > flame) ledger_warm[state] += play.flame - flame;
}

/* Print the ledger, and clear it. */
static void ledger_print(void){
  if (!getenv("BOSS_LEDGER")) return;
  for (int k = 0; k < 16; k++){
    if (ledger_ticks[k]) printf("ledger: state %d, %d ticks, harm %d, healed %d, Wick lost %d, won %d\n", k, ledger_ticks[k], ledger_harm[k], ledger_heal[k], ledger_hurt[k] >> 4, ledger_warm[k] >> 4);
    ledger_ticks[k] = ledger_harm[k] = ledger_heal[k] = ledger_hurt[k] = ledger_warm[k] = 0;
  }
}

/* Fights the Mother of Moths as a player would who has understood her, until she
 * has fallen or `ticks` have gone by: holds on (Shift) while her wings are up,
 * dashes away from a swoop the moment she sets off (up if a wall is too close
 * for that) and up from a rush, gets out from under her scales; between her
 * attacks burns the silk off the lantern nearest to him (standing where the
 * brass leaves a clear line to it), spits at her from such a place while she
 * drinks under a lantern (which brings it down on her) and at her while she
 * lies, and otherwise keeps at a spitting distance from her and spits. Says how
 * it went. */
static int boss_fight(int ticks){
  int dodge = 0;                     /* ticks left of a dodge */
  int dodge_kx = 0;
  int dodge_ky = 0;
  int i = 0;
  int started = 0;
  int reacts = getenv("BOSS_REACTS") ? atoi(getenv("BOSS_REACTS")) : BOSS_REACTS;
  /* BOSS_SLIPS in the environment: the percentage of her attacks that this
   * player does not see coming, and meets as if nothing were happening: no
   * dodge, a gust on the run without Shift (as somebody who aims with the
   * mouse would), and no step from under her scales. */
  int slips = getenv("BOSS_SLIPS") ? atoi(getenv("BOSS_SLIPS")) : 0;
  unsigned luck = 12345 + play.time * 2654435761u;
  int was = -1;
  int was_t = 0;
  int slip = 0;
  int late = reacts;                 /* this attack is seen so late: reacts, and up to half as much more */
  int dodged = 0;                    /* the dodge of this attack has begun */
  int ripe = 0;                      /* the moment for it has come (BOSS_LEAD) */
  int falls = 0;                     /* times she has gone down, under a lantern or spent */
  quiet++;
  for (; i < ticks && alive; i++){
    if (thing_boss < 0 || !beasts[thing_boss].kind){
      if (started || play.died) break;
      steer_keys(0, 0, 0);
      frame();
      continue;
    }
    started = 1;
    struct Beast* m = &beasts[thing_boss];
    int t = m->timer;
    int hall_x0 = play.arena[0];
    int hall_x1 = play.arena[2];
    int wx = wick.x >> 8;
    int body_x = m->x;
    int body_y = m->y + 30 * m->f;
    int dx = (body_x >> 8) - wx;
    int away = dx > 0 ? -1 : 1;
    int room = away > 0 ? hall_x1 - wx : wx - hall_x0;
    int holds = wick.mode == HERO_HOLDS;
    if (getenv("BOSS_TRACE") && (i % 30 == 0 || (m->a == 3 && atoi(getenv("BOSS_TRACE")) > 1)))
      printf("  boss %d: her state %d timer %d life %d phase %d at %d %d; Wick at %.1f %.1f flame %d dodge %d\n", i, m->state, t, m->life, m->a,
             dx, ((m->y >> 8) - (wick.y >> 8)), wick.x / 4096.0, wick.y / 4096.0, play.flame >> 4, dodge);
    /* A new attack: a new state, or the same begun again (a second swoop). */
    int attack = m->state * 1000 + (m->state == MO_RAGES ? t / MO_RAGE_CYCLE : 0);
    if (attack != was || t < was_t){
      was = attack;
      luck = luck * 1103515245u + 12345u;
      slip = (int)(luck >> 16) % 100 < slips;
      luck = luck * 1103515245u + 12345u;
      late = reacts + (int)(luck >> 16) % (reacts / 2 + 1);
      dodged = 0;
      ripe = 0;
      if (m->state == MO_FALLS) falls++;
    }
    was_t = t;
    /* A swoop or a rush has set off: whoever has seen it (late ticks after) dashes
     * out of its line when it is close (BOSS_LEAD), or at once if it already is. */
    int set_off = (m->state == MO_SWOOPS && t >= MO_SWOOP_WARNS) || (m->state == MO_RAGES && t % MO_RAGE_CYCLE >= MO_RAGE_WARNS && t % MO_RAGE_CYCLE < MO_RAGE_WARNS + 40);
    if (set_off && reach_ticks(m) <= BOSS_LEAD) ripe = 1;
    int seen = m->state == MO_SWOOPS ? t >= MO_SWOOP_WARNS - 1 + late : t % MO_RAGE_CYCLE >= MO_RAGE_WARNS - 1 + late;
    int swoops = !slip && !dodged && ripe && seen && m->state == MO_SWOOPS;
    int rushes = !slip && !dodged && ripe && seen && m->state == MO_RAGES;
    if (swoops || rushes) dodged = 1;
    if (dodge > 0){
      /* A dodge goes on: the dash key at its start, the arrows while it lasts. */
      host_key(KEY_SHIFT, 0);
      host_key('x', 0);
      host_key('v', dodge == BOSS_DODGE);
      if (dodge > BOSS_DODGE - 12) steer_keys(dodge_kx, dodge_ky, 0);
      else steer_keys(0, 0, 0);
      dodge--;
    } else if (swoops || rushes){
      /* She has set off at where he was: out of her line. */
      best_dodge(m, &dodge_kx, &dodge_ky);
      dodge = BOSS_DODGE;
      host_key('v', dodge_kx || dodge_ky);
      host_key(KEY_SHIFT, 0);
      host_key('x', 0);
      steer_keys(dodge_kx, dodge_ky, 0);
    } else if (slip && m->state == MO_GUSTS && t <= MO_GUST_STRIKES + 2){
      /* Her wings are up and he has not seen it: he runs on, not holding on. */
      run_across(room > 40 ? away : -away);
    } else if (!slip && m->state == MO_GUSTS && t <= MO_GUST_STRIKES + 2){
      /* Her wings are up: hold on, and spit at her meanwhile. */
      if (holds) aim_at(body_x, body_y);
      else {
        host_key('x', 0);
        steer_keys(0, 0, 0);
      }
    } else if (!slip && m->state == MO_SHEDS && num_abs(dx) < 90){
      run_across(away);
    } else if (!slip && m->state == MO_STORMS && t >= late){
      /* She screams under the roof and dust comes down: fire will rain. Under
       * the nearest brass gallery, and stay there. */
      int x = shelter_x();
      if (x >= 0 && num_abs(x - wx) > 1) run_across(x > wx ? 1 : -1);
      else {
        host_key(KEY_SHIFT, 0);
        host_key('x', 0);
        steer_keys(0, 0, 0);
      }
    } else {
      struct Beast* l = NULL;
      /* What she does now is seen late, too: her drinking, and that she lies. */
      int feeding = m->state == MO_FEEDS && t >= late;
      int lying = m->state == MO_FALLS && t >= late;
      /* Is she out of the way of a spit sent straight up? The game bends a spit
       * to an enemy within 37 degrees of where the arrows point. */
      int up_y = (wick.y - m->y) >> 8;
      int clear_up = num_abs(dx) * 4 > up_y * 3 || num_length(dx, up_y) > 150;
      int spot = feeding ? spot_for(body_x, body_y) : -1;
      /* Once a lantern has fallen on her she keeps away from one that he
       * stands under: away from a bare one, so that she goes to drink. */
      int wary = -1;
      for (int k = 0; k < BEASTS && falls && !feeding && !lying && m->a < 3; k++){
        struct Beast* b = &beasts[k];
        if (b->kind && !strcmp(b->kind->name, "hall-lamp") && b->state == LAMP_BARE && num_abs((b->x >> 8) - wx) < LAMP_WARY + 8) wary = b->x >> 8;
      }
      if (wary >= 0 && spot < 0){
        int off = wary > wx ? -1 : 1;
        if ((off < 0 && wx - hall_x0 < 30) || (off > 0 && hall_x1 - wx < 30)) off = -off;
        run_across(off);
      } else if (spot >= 0){
        /* She drinks: to where a spit goes straight to her, and spit. */
        if (num_abs(spot - wx) > 6) run_across(spot > wx ? 1 : -1);
        else aim_at(body_x, body_y);
      } else if (!feeding && !lying && (spot = m->a < 3 ? lantern_spot(&l) : -1) >= 0 && clear_up && m->state != MO_SWOOPS && m->state != MO_GUSTS){
        /* Bare a lantern for her: to where there is a clear line to it, and
         * spit. */
        if (num_abs(spot - wx) > 6) run_across(spot > wx ? 1 : -1);
        else aim_at(l->x, l->y);
      } else if (!feeding && !lying && num_abs(dx) < BOSS_NEAR && room > 40) run_across(away);
      else if (num_abs(dx) > BOSS_FAR) run_across(-away);
      else aim_at(body_x, body_y);
    }
    ledger_frame();
  }
  ledger_print();
  steer_keys(0, 0, 0);
  host_key(KEY_SHIFT, 0);
  host_key('x', 0);
  host_key('v', 0);
  quiet--;
  int won = (saved.lamps[play.stratum] & LIT_BOSS) != 0;
  if (!quiet) printf("boss: %s after %d ticks (tick %d), flame %d, her life %d\n", won ? "won" : play.died ? "Wick's fire went out" : "not won", i, play.time, play.flame >> 4,
                     thing_boss >= 0 ? beasts[thing_boss].life : 0);
  return won;
}

/* ---- A fight that is won by play ---- */

#define FIGHT_NEAR 62                /* cells: it keeps its distance to what it shoots at */
#define FIGHT_FAR 118
#define FIGHT_HAND 34                /* pixels the pointer moves in a tick */
#define FIGHT_SLOW 9                 /* ticks a danger has to last before a player has seen it */

/* Is a place in the picture, or not further than `more' cells outside? */
static int in_picture(int x, int y, int more){
  return x >> 8 > scene->view.x - more && x >> 8 < scene->view.x + SCREEN_W + more && y >> 8 > scene->view.y - more && y >> 8 < scene->view.y + SCREEN_H + more;
}

/* The enemy to shoot at: the nearest that can be seen and hurt, or if all of them
 * are behind something, the nearest of these. */
static struct Beast* fight_whom(void){
  struct Beast* best = NULL;
  int least = 0;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || !in_picture(b->x, b->y, 0)) continue;
    if ((b->kind->flags & (KIND_HIDDEN | KIND_CALM)) && !b->shown) continue;
    int far = b->far + (b->sees ? 0 : 1000);
    if (best && far >= least) continue;
    best = b;
    least = far;
  }
  return best;
}

/* Is something on its way to him that he should not wait for? The side it comes
 * from, -1 or 1, or 0. */
static int fight_danger(void){
  for (int i = 0; i < SPITS; i++){
    struct Spit* s = &spits[i];
    if (s->side != SPIT_THEIRS) continue;
    int dx = (s->x - wick.x) >> 8;
    int dy = (s->y - wick.y) >> 8;
    if (num_abs(dx) < 52 && num_abs(dy) < 52 && dx * (s->vx >> 4) + dy * (s->vy >> 4) < 0) return dx < 0 ? -1 : 1;
  }
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || (b->kind->flags & KIND_CALM) || b->far > 90) continue;
    int dx = (b->x - wick.x) >> 8;
    int dy = (b->y - wick.y) >> 8;
    int comes = -(dx * (b->vx >> 4) + dy * (b->vy >> 4));
    if (b->far < 24 || comes > num_max(b->far, 1) * 40) return dx < 0 ? -1 : 1;
  }
  return 0;
}

/* For the word "aim": the pointer follows the enemy as a hand would, and Wick keeps
 * his distance. */
static void aim(int n){
  int began = play.time;
  int had = play.flame;
  int alone = 0;
  int seen = 0;
  int busy_until = 0;                /* a leap or a dash that has begun */
  int go = 0;
  int stuck = 0;
  int was_x = wick.x;
  int least = play.flame;
  for (int i = 0; i < n && alive && !play.died; i++){
    struct Beast* b = fight_whom();
    alone = b ? 0 : alone + 1;
    if (alone > 200) break;
    int hue = heart_front();
    if (b && hue >= 0 && saved.hue != hue && i % 24 == 0) host_key('1' + hue, 1);
    else for (int k = 0; k < HUES; k++) host_key('1' + k, 0);
    if (b){
      int far = num_max(b->far, 1);
      int lead = num_min(far * 256 / 1450, 40);
      int px = ((b->x + b->vx * lead / 2 >> 8) - scene->view.x) * 2;
      int py = ((b->y + b->vy * lead / 2 >> 8) - scene->view.y) * 2;
      input_x += num_clamp(px - input_x, -FIGHT_HAND, FIGHT_HAND);
      input_y += num_clamp(py - input_y, -FIGHT_HAND, FIGHT_HAND);
      input_moved = host_frames;
      int side = wick.x < b->x ? -1 : 1;
      if (i % 10 == 0){
        int dx = num_abs(b->x - wick.x) >> 8;
        go = dx < FIGHT_NEAR ? side : dx > FIGHT_FAR ? -side : num_abs(go) > 1 ? 0 : go;
        if (stuck > 24) go = -go;
        stuck = 0;
      }
    }
    if (num_abs(wick.x - was_x) < 90 && go) stuck++;
    was_x = wick.x;
    int from = fight_danger();
    seen = from ? seen + 1 : 0;
    if (i >= busy_until){
      host_key(' ', 0);
      host_key('v', 0);
      if (seen > FIGHT_SLOW){
        if (i & 16) host_key('v', 1);
        else host_key(' ', 1);
        go = i & 32 ? from : -from;
        busy_until = i + 18;
        seen = 0;
      }
    }
    host_key(KEY_LEFT, go < 0);
    host_key(KEY_RIGHT, go > 0);
    host_key(KEY_CLICK_LEFT, b != NULL);
    frame();
    check();
    least = num_min(least, play.flame);
  }
  for (int i = 0; i < 256; i++) host_key(i, 0);
  int left = 0;
  for (int i = 0; i < BEASTS; i++) if (beasts[i].kind && in_picture(beasts[i].x, beasts[i].y, 100) && !(beasts[i].kind->flags & KIND_CALM)) left++;
  printf("aim: %d ticks, flame %d to %d, at least %d%s, %d enemies left\n", play.time - began, had >> 4, play.flame >> 4, least >> 4, play.died ? ", LOST" : "", left);
}

/* The same for the crucible. */
static void hands(int seed, int n){
  static char keys[] = "uiuiuitttyyfghhnb12345678 xcvdaws,.r";
  unsigned r = seed * 2654435761u + 1;
  int to_x = 320;
  int to_y = 200;
  for (int i = 0; i < n && alive; i++){
    r = r * 1103515245 + 12345;
    unsigned q = r >> 8;
    if (i % 23 == 0){
      to_x = q % 640;
      to_y = (q >> 10) % 420;
    }
    input_x += (to_x - input_x) / 6;
    input_y += (to_y - input_y) / 6;
    if (q % 41 == 0) host_key(KEY_CLICK_LEFT, !input_held[KEY_CLICK_LEFT]);
    if (q % 173 == 0) host_key(KEY_CLICK_RIGHT, !input_held[KEY_CLICK_RIGHT]);
    if (q % 151 == 0) input_wheel += (int)(q >> 12) % 7 - 3;
    if (q % 29 == 0){
      int k = keys[(q >> 9) % (sizeof keys - 1)];
      host_key(k, 1);
      frame();
      host_key(k, 0);
    }
    if (q % 4001 == 0){
      host_key('r', 1);
      frame();
      host_key('r', 0);
    }
    frame();
    check();
  }
  for (int i = 0; i < 256; i++) host_key(i, 0);
}

/* ---- A player that fights in and above water ---- */

/* The closest enemy that means business and is on the screen, or in a fight
 * behind bars anywhere in the room, but then only those that belong to it. */
static struct Beast* closest(void){
  struct Beast* best = NULL;
  int barred = thing_signal(SIGNAL_FIGHT);
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || (b->kind->flags & KIND_CALM) || !game_near(b->x, b->y, barred ? 200 : 4)) continue;
    if (barred && (b->thing < 0 || strcmp(land->thing[b->thing].kind, "wave"))) continue;
    if ((b->kind->flags & KIND_HIDDEN) && !b->shown) continue;
    if (!best || b->far + (b->sees ? 0 : 60) < best->far + (best->sees ? 0 : 60)) best = b;
  }
  return best;
}

/* Fight whatever is there for at most n ticks, or until nobody is left for a while. */
#define BRAWL_QUIET 90
static void brawl(int n){
  int quiet_for = 0;
  int began = play.time;
  int least = 1 << 20;
  int deaths = saved.deaths;
  int barred = 0;                    /* it is a fight behind bars: when they open it is over */
  for (int i = 0; i < n && alive && quiet_for < BRAWL_QUIET && saved.deaths == deaths; i++){
    struct Beast* b = closest();
    if (thing_signal(SIGNAL_FIGHT)) barred = 1;
    quiet_for = thing_signal(SIGNAL_FIGHT) || (b && !barred) ? 0 : quiet_for + 1;
    brawl_keys(b);
    frame();
    least = num_min(least, play.flame >> 4);
  }
  for (int i = 0; i < 256; i++) host_key(i, 0);
  printf("brawl %s after %d ticks, flame %d, at least %d\n", saved.deaths != deaths ? "LOST" : quiet_for < BRAWL_QUIET ? "goes on" : "won", play.time - began, play.flame >> 4, least);
}

/* Swim to a place (cells) in a straight line, for at most n ticks: the keys point
 * there, and whatever it has taken hold of on the way it leaps off again. */
#define SWIM_NEAR 7                  /* cells: there it is */
#define SWIM_LEAPS 9                 /* ticks between two leaps */
static void swim(int x, int y, int n){
  for (int i = 0; i < n && alive; i++){
    int dx = x - (wick.x >> 8);
    int dy = y - (wick.y >> 8);
    if (num_abs(dx) <= SWIM_NEAR && num_abs(dy) <= SWIM_NEAR) break;
    host_key(KEY_LEFT, dx < -SWIM_NEAR / 2);
    host_key(KEY_RIGHT, dx > SWIM_NEAR / 2);
    host_key(KEY_UP, dy < -SWIM_NEAR / 2);
    host_key(KEY_DOWN, dy > SWIM_NEAR / 2);
    host_key(' ', wick.mode == HERO_HOLDS && i % SWIM_LEAPS == 0);
    frame();
  }
  for (int i = 0; i < 256; i++) host_key(i, 0);
}

/* ---- A player that knows the way ---- */

/* Somebody who can be fought, not a lever or a keg. */
static int is_foe(struct Beast* b){ return b->kind && !(b->kind->flags & KIND_CALM) && b->life > 0; }

/* Is there something to fire at? */
static int foe_near(int cells){
  for (int i = 0; i < BEASTS; i++) if (is_foe(&beasts[i]) && beasts[i].far < cells && beasts[i].sees) return 1;
  return 0;
}

/* Do one step of a way that path.c has found, and fire at whoever is near meanwhile. */
static void play_stroke(struct Stroke* s){
  host_key(KEY_RIGHT, s->x > 0);
  host_key(KEY_LEFT, s->x < 0);
  host_key(KEY_DOWN, s->y > 0);
  host_key(KEY_UP, s->y < 0);
  if (s->leap || !s->hold) host_key(' ', 0);
  if (s->leap || s->hold) host_key(' ', 1);
  if (s->dash) host_key('v', 1);
  host_key('x', foe_near(110));
  for (int t = 0; t < s->ticks && alive; t++){
    frame();
    host_key('v', 0);
  }
}

/* All keys are up. */
static void let_go(void){ for (int i = 0; i < 256; i++) host_key(i, 0); }

/* Go to within `near` cells of a place, cells. Returns the ticks it took, or -1 if that
 * would be more than walk_most. */
#define WALK_MOST 5000
static int walk_most = WALK_MOST;
#define WAY_MOST 600
#define BURNS_MOST 4                 /* so often he spits at what bars the way before he looks for another side */
#define TAKEN_ALONG -2               /* a way out has taken him to another stratum */
static int walk(int x, int y, int near){
  static struct Stroke way[600];
  int began = play.time;
  int stratum = play.stratum;
  int fails = 0;
  int burns = 0;
  /* In a menu time stands still, and nobody walks. */
  for (int turns = 0; turns < WALK_MOST && alive && play.time - began < walk_most && fails < 12; turns++){
    if (play.stratum != stratum){
      let_go();
      return TAKEN_ALONG;
    }
    if (num_length((wick.x >> 8) - x, (wick.y >> 8) - y) <= near){
      let_go();
      return play.time - began;
    }
    if (play.held || play.died || play.stop){
      let_go();
      if (play.held) host_key(' ', 1);
      frame();
      continue;
    }
    int count;
    int dx, dy;
    path_dash = HAS_GIFT(GIFT_DASH) != 0;
    int found = path_plan(&wick, x, y, near, way, WAY_MOST, &count);
    if (getenv("FIREDAMP_WAYS")) printf("  at %.1f %.1f: way %d of %d strokes, %d steps left\n", wick.x / 4096.0, wick.y / 4096.0, found, count, path_far);
    /* Fire that opens nothing after several tries hits something else, or somebody who stands in between: he goes on from
     * another side. */
    int tired = burns > 0 && burns % BURNS_MOST == 0;
    if (found == PATH_PART && count < 12 && !tired && path_blocked(wick.x, wick.y, &dx, &dy)){
      /* Set it alight, then lean on it: what glows gives way. Pale fire only makes more ice. */
      burns++;
      if (burns > 30) fails++;
      let_go();
      if (saved.hue == HUE_CRYOLITE){
        host_key('1', 1);
        frames(2);
        host_key('1', 0);
      }
      host_key(KEY_SHIFT, 1);
      host_key(KEY_RIGHT, dx > 0);
      host_key(KEY_LEFT, dx < 0);
      host_key(KEY_DOWN, dy > 0);
      host_key(KEY_UP, dy < 0);
      host_key('x', 1);
      frames(40);
      host_key(KEY_SHIFT, 0);
      frames(50);
      let_go();
      continue;
    }
    if (found == PATH_NONE || !count || tired){
      /* Something may still move out of the way. Or a dash has dug him into the earth, which the plan does not know of:
       * then he leaps out of the hole as anybody would, to one side after the other. */
      static signed char side_x[8] = {0, -1, 1, -1, 1, -1, 1, 0};
      static signed char side_y[8] = {0, 0, 0, -1, -1, 1, 1, 1};
      int to = tired ? burns / BURNS_MOST & 7 : HAS_GIFT(GIFT_BURROW) ? fails & 7 : 0;
      if (tired) burns++;
      else fails++;
      let_go();
      host_key(KEY_RIGHT, side_x[to] > 0);
      host_key(KEY_LEFT, side_x[to] < 0);
      host_key(KEY_DOWN, side_y[to] > 0);
      host_key(KEY_UP, side_y[to] < 0);
      host_key(' ', to != 0);
      frames(20);
      let_go();
      continue;
    }
    for (int i = 0; i < count && alive; i++){
      play_stroke(&way[i]);
      if (num_abs(wick.x - way[i].at_x) > 5 << 8 || num_abs(wick.y - way[i].at_y) > 5 << 8) break;
    }
  }
  let_go();
  return -1;
}

/* Is there something to hold on to around the middle of a character? */
static int has_hold(int at){
  struct Grip g;
  grip_feel(&g, ((at & (MAP_W - 1)) * TILE + 8) << 8, (at / MAP_W * TILE + 8) << 8, 0, 0);
  return g.near > 0 && g.near < GRIP_NONE;
}

/* Go along the way that the draught shows, in thought, from one hold to the next one at least this many characters on, and
 * find out how long that takes. */
#define FOLLOW_STEP 5
#define FOLLOW_SLOW 26               /* ticks for each character above which a stretch is too slow (he runs one in 7), */
#define FOLLOW_GRACE 60              /* on top of these */
static void follows(void){
  static unsigned short way[4096];
  static struct Stroke strokes[600];
  int n = draught_way(way, 4096);
  int bad = 0;
  int from = -1;
  path_dash = HAS_GIFT(GIFT_DASH) != 0;
  for (int i = 0; i < n; i++){
    if (!has_hold(way[i]) || (from >= 0 && i - from < FOLLOW_STEP && i < n - 1)) continue;
    if (from >= 0){
      struct Hero h = wick;
      int count;
      int ticks = 0;
      int x = (way[i] & (MAP_W - 1)) * TILE + 8;
      int y = way[i] / MAP_W * TILE + 8;
      hero_place(&h, (way[from] & (MAP_W - 1)) * TILE + 8 << 8, way[from] / MAP_W * TILE + 8 << 8);
      int found = path_plan(&h, x, y, 14, strokes, 600, &count);
      for (int k = 0; k < count; k++) ticks += strokes[k].ticks;
      if (found != PATH_WHOLE || ticks > (i - from) * FOLLOW_SLOW + FOLLOW_GRACE){
        printf("  follows: from %.1f %.1f to %.1f %.1f, %d characters: %s, %d ticks\n", (way[from] & (MAP_W - 1)) + .5, way[from] / MAP_W + .5, x / 16.0, y / 16.0,
               i - from, found == PATH_WHOLE ? "a detour" : found == PATH_PART ? "only a part of it" : "no way", ticks);
        bad++;
      }
    }
    from = i;
  }
  printf("follows: %d characters from %.1f %.1f, %d bad stretches\n", n, wick.x / 4096.0, wick.y / 4096.0, bad);
}

/* ---- A player that looks ahead ---- */

/* What a player can do for a moment: direction keys, a leap or a dash at its
 * beginning, standing braced to aim. It fires all the while. */
struct Choice {
  signed char x;
  signed char y;
  char leap;
  char dash;
  char brace;
};
#define CHOICES 15
static struct Choice choices[CHOICES] = {
  {0, 0, 0, 0, 1}, {0, -1, 0, 0, 1}, {-1, -1, 0, 0, 1}, {1, -1, 0, 0, 1}, {-1, 0, 0, 0, 1}, {1, 0, 0, 0, 1},
  {-1, 0, 0, 0, 0}, {1, 0, 0, 0, 0}, {-1, 0, 1, 0, 0}, {1, 0, 1, 0, 0}, {0, -1, 1, 0, 0}, {-1, -1, 1, 0, 0}, {1, -1, 1, 0, 0},
  {-1, 0, 0, 1, 0}, {1, 0, 0, 1, 0}
};
#define DUEL_STEP 16                 /* ticks between two decisions */
#define DUEL_AHEAD 44                /* ticks it looks beyond the thing it decides on */
#define DUEL_CARE 2                  /* points of the boss that a sixteenth of its own flame is worth to it */
#define DUEL_STAYS 48                /* what it gives, in 1/64 of such points, for going on as before */
#define DUEL_STALL 360               /* ticks without taking anything from the boss after which it stops */
#define DUEL_LOST (-1 << 28)         /* the worth of dying */
static int duel_late;                /* see "clumsy" */

/* The keys of a try, for so many ticks. A leap is held on until Wick stands
 * again. `on`: it only goes on with a try it has begun, and leaps and dashes no
 * second time. */
static void attempt(struct Choice* t, int ticks, int on){
  host_key(KEY_SHIFT, t->brace);
  host_key(KEY_RIGHT, t->x > 0);
  host_key(KEY_LEFT, t->x < 0);
  host_key(KEY_DOWN, t->y > 0);
  host_key(KEY_UP, t->y < 0);
  host_key('x', 1);
  if (!on){
    if (t->leap || wick.mode != HERO_FLIES) host_key(' ', 0);
    if (t->leap) host_key(' ', 1);
    if (t->dash) host_key('v', 1);
  }
  for (int i = 0; i < ticks && alive; i++){
    frame();
    host_key('v', 0);
  }
}

/* What the great one has left; 0 if there is none. */
static int boss_life(void){ return thing_boss >= 0 ? beasts[thing_boss].life : 0; }

/* What a try is worth: a child process, which has the whole game as it is now,
 * does it and then stands and fires for a while; what that took from the boss
 * counts for it, what it cost of the flame against it, and a little the distance
 * that is left to the boss, so that it goes nearer when it reaches nothing. */
static int foresee(struct Choice* t){
  int ends[2];
  int worth = DUEL_LOST;
  if (pipe(ends)) fail("chess", "no pipe");
  fflush(stdout);
  int child = fork();
  if (child < 0) fail("chess", "no process for looking ahead");
  if (!child){
    int flame = play.flame;
    int life = boss_life();
    quiet = 1;
    film_every = 0;
    host_paint = 0;
    host_save = NULL;
    host_hear(NULL);
    attempt(t, DUEL_STEP, 0);
    attempt(&choices[0], DUEL_AHEAD, 1);
    worth = ((life - boss_life()) - (flame - play.flame) * DUEL_CARE) * 64;
    if (thing_boss >= 0) worth -= num_length((beasts[thing_boss].x - wick.x) >> 8, (beasts[thing_boss].y - wick.y) >> 8);
    if (!alive || play.died || play.ember) worth = DUEL_LOST;
    if (write(ends[1], &worth, sizeof worth) != sizeof worth) _exit(1);
    _exit(0);
  }
  close(ends[1]);
  if (read(ends[0], &worth, sizeof worth) != sizeof worth) worth = DUEL_LOST;
  close(ends[0]);
  waitpid(child, NULL, 0);
  return worth;
}

/* Fight the boss for at most so many ticks. */
static void chess(int most){
  int began = play.time;
  int last = -1;
  int least = boss_life();
  int since = play.time;
  while (alive && thing_boss >= 0 && !play.died && play.time - began < most && play.time - since < DUEL_STALL){
    int best = 0;
    int best_worth = 0;
    for (int i = 0; i < CHOICES; i++){
      int worth = foresee(&choices[i]) + (i == last ? DUEL_STAYS : 0);
      if (i && worth <= best_worth) continue;
      best = i;
      best_worth = worth;
    }
    /* Somebody clumsy goes on with the last thing for a moment first. */
    int late = duel_late && last >= 0 ? ((unsigned)play.time * 2654435761u >> 16) % (duel_late + 1) : 0;
    late = num_min(late, DUEL_STEP);
    if (late) attempt(&choices[last], late, 1);
    attempt(&choices[best], DUEL_STEP - late, 0);
    last = best;
    if (boss_life() < least){
      least = boss_life();
      since = play.time;
    }
  }
  let_go();
  if (!quiet) printf("chess: %d ticks, flame %d of %d, boss %d\n", play.time - began, play.flame >> 4, game_most() >> 4, thing_boss >= 0 ? boss_life() : -1);
  if (play.died){
    state();
    fprintf(stderr, "play: Wick died in the fight at tick %d\n", play.time);
    exit(2);
  }
}


/* Along the ground to a column, cells: with a held key while it is far, then with
 * short taps, since he does not stop at once. Returns 0 if that does not succeed; the
 * time for which the game holds him, because the picture is elsewhere or a text waits
 * for a key, does not count. */
#define STAND_MOST 400
#define STAND_HELD 1500
#define STAND_PUSHES 150             /* ticks after which he presses the key for longer: on a slope a tap may not move him */
static int stand(int x){
  let_go();
  for (int still = 0, t = 0, held = 0; t < STAND_MOST && held < STAND_HELD && alive;){
    int off = x - (wick.x >> 8);
    int near = num_abs(off) <= 2;
    int go = !near && (num_abs(off) > 9 || t % 5 <= t / STAND_PUSHES);
    still = near ? still + 1 : 0;
    host_key(KEY_RIGHT, go && off > 0);
    host_key(KEY_LEFT, go && off < 0);
    if (still > 8) return 1;
    if (play.held){
      held++;
      let_go();
      host_key(' ', 1);
    } else t++;
    frame();
  }
  let_go();
  return 0;
}

#include "duel.h"
#include "foreman.h"
#include "tam.h"
#include "choir.h"

/* Somebody who has understood Old Hundredweight fights it, with the mouse. While it runs he hangs
 * on one of the posts of its hall, out of the reach of its chimney, and spits at the wagons; when
 * they are gone, at its face. Before it runs into the bars he is at the other end, on a post or on
 * the ledge above the tunnel. When it has braked below him he gets down in front of it, where he
 * reaches its face, and stays out of the reach of the steam along the ground. When it has run into the
 * bars he goes after it. He holds on whenever it might shake the hall, moves on when a coal comes, and
 * climbs back after a fall. */
#define PERCH_Y 82
#define POST_LEFT 68                 /* columns of the map */
#define POST_RIGHT 88
#define HALL_MIDDLE 78
#define ENGINE_LEAVES 190            /* it stands, and in a moment there will be steam along the ground */

/* Is this post still there? */
static int post_stands(int post){ return CELL_MAT(world_at(post * 16 + 8, 84 * 16)) == METAL; }

/* Where to be while it runs, cells. */
static void engine_perch(struct Beast* b, int* x, int* y){
  int comes = (b->state == 0 ? b->x < HALL_MIDDLE * 4096 : b->facing > 0) ? -1 : 1;
  int side = wick.x < HALL_MIDDLE * 4096 ? -1 : 1;
  if (s1_train_plan() == RUN_RAMS) side = comes;
  else if (!post_stands(side < 0 ? POST_LEFT : POST_RIGHT)) side = post_stands(side < 0 ? POST_RIGHT : POST_LEFT) ? -side : side;
  int post = side < 0 ? POST_LEFT : POST_RIGHT;
  *x = post_stands(post) ? post * 16 + 8 - side * 14 : side < 0 ? 984 : 1512;
  *y = post_stands(post) ? PERCH_Y * 16 : 1290;
}

/* Where it hurts most right now: the nearest wagon that is still there, or else its face, or what is to be
 * seen of the engine from behind. */
static void engine_aim(struct Beast* b, int* x, int* y){
  int back = b->state == 3;
  *x = b->x + b->facing * (back ? -48 : 52) * 256;
  *y = b->y - (back ? 40 : 30) * 256;
  if (b->state != 1 && !back) return;
  for (int i = 0; i < 3; i++){
    int which = back ? i : 2 - i;
    int wx = b->x - b->facing * ((95 + which * 60) << 8);
    if (b->kind->touches(b, wx, b->y - (20 << 8), 256) != which + 3 || !in_picture(wx, b->y, back ? 60 : 0)) continue;
    *x = wx + (b->state == 1 ? b->vx : 0);
    *y = b->y - (20 << 8);
  }
}

/* For at most so many ticks. */
static void engine_fight(int most){
  int began = pictures;
  int had = saved.deaths;
  int start = play.flame;
  int low = play.flame;
  int hits = 0;
  int hurt = 0;
  int last = play.flame;
  int away = 0;                      /* ticks for which it goes out of the way of something */
  int way = 1;
  int lost[8] = {0};                 /* flame, by what it was doing */
  saved.aim = 1;
  while (alive && thing_boss >= 0 && saved.deaths == had && pictures - began < most){
    struct Beast* b = &beasts[thing_boss];
    int f = b->facing;
    int floor = b->y >> 8;
    int gx, gy, near = 12;
    int x, y;
    low = num_min(low, play.flame);
    hits += wick.hurt > hurt;
    hurt = wick.hurt;
    if (play.flame < last - 16) lost[b->state & 7] += last - play.flame >> 4;
    last = play.flame;
    engine_perch(b, &gx, &gy);
    engine_aim(b, &x, &y);
    if (b->state == 5){
      let_go();
      frame();
      continue;
    }
    int down = 0;
    if (b->state == 2){
      int ahead = (b->x >> 8) + f * 126;
      int fits = ahead > play.arena[0] + 12 && ahead < play.arena[2] - 12;
      /* No room before it: then behind its last wagon that is still there. */
      if (fits){
        gx = ahead;
        gy = floor - 5;
        near = 18;
        down = 1;
      }
    }
    if (b->state == 3 && b->timer > 90 && b->timer < 170){
      gx = num_clamp((x >> 8) - f * 86, play.arena[0] + 14, play.arena[2] - 14);
      gy = floor - 5;
      near = 18;
      down = 1;
    }
    let_go();
    if (num_length((wick.x >> 8) - gx, (wick.y >> 8) - gy) > near + 8 && !(down && num_abs((wick.x >> 8) - gx) < near + 8 && (wick.y >> 8) > gy - 16)){
      walk_most = 24;
      if (walk(gx, gy, near) < 0 && wick.mode == HERO_HOLDS && wick.run == 0) frames(4);
      walk_most = WALK_MOST;
      continue;
    }
    if (wick.mode != HERO_HOLDS || (!down && wick.ny < -170 && gy == PERCH_Y * 16)){
      /* Close to it, in the air; or on top of it, where the bridge has burnt away: down along its side. */
      int on = wick.mode == HERO_HOLDS;
      int off = (wick.x >> 8) - gx;
      host_key((off > 0) == on ? KEY_RIGHT : KEY_LEFT, 1);
      host_key(KEY_DOWN, on);
      frame();
      continue;
    }
    int shows = in_picture(x, y, -8);
    input_x += num_clamp(((x >> 8) - scene->view.x) * 2 - input_x, -FIGHT_HAND, FIGHT_HAND);
    input_y += num_clamp(((y >> 8) - scene->view.y) * 2 - input_y, -FIGHT_HAND, FIGHT_HAND);
    input_moved = host_frames;
    if (away) away--;
    else if (fight_danger() && b->state != 0){
      away = 14;
      way = down ? (wick.x < b->x ? -1 : 1) : (wick.y >> 8) > PERCH_Y * 16 ? -1 : 1;
    }
    host_key(KEY_CLICK_LEFT, shows);
    host_key(KEY_CLICK_RIGHT, shows && num_length((x - wick.x) >> 8, (y - wick.y) >> 8) < 90 && play.flame > game_most() / 2);
    host_key(KEY_SHIFT, !away);
    if (away) host_key(down ? (way > 0 ? KEY_RIGHT : KEY_LEFT) : way > 0 ? KEY_DOWN : KEY_UP, 1);
    frame();
  }
  let_go();
  printf("engine: %s after %d ticks, flame %d to %d, at least %d, hurt %d times, its life %d; lost while it was away %d, ran %d, stood %d, was stunned %d, braked %d\n",
         saved.deaths > had ? "LOST" : thing_boss < 0 ? "won" : "no end", pictures - began, start >> 4, play.flame >> 4, low >> 4, hits,
         thing_boss >= 0 ? beasts[thing_boss].life : 0, lost[0], lost[1], lost[2], lost[3], lost[4]);
}

/* A fighter of middling skill: it decides anew five times a second, stands and
 * fires at whom it sees, backs off with a leap from whoever comes close, and goes
 * after those it does not see; in a room that has been shut for a fight only after
 * those that fight there. For the crust in stratum 7 it takes the colour it sees
 * there. It stops after `most` ticks, when a boss, such a fight or Wick himself is
 * finished, or when there has been nobody for three seconds. Returns the ticks it
 * took. */
static int fight_low;                /* the least flame it had */
static int fight_hits;               /* how often it was hurt */
static char* fight_only;             /* leave all others alone, or NULL */
static int fight(int most){
  static struct Stroke way[600];
  int began = pictures;               /* a new life begins its time at 0 */
  int alone = 0;
  int hurt = 0;
  int had = saved.deaths;
  int boss = 0;
  int room = 0;
  fight_low = play.flame;
  fight_hits = 0;
  unsigned r = began * 2654435761u + 77;
  while (alive && pictures - began < most && alone < 15 && saved.deaths == had){
    boss |= thing_boss >= 0;
    if (boss && thing_boss < 0) break;
    room |= thing_signal(SIGNAL_FIGHT);
    if (room && !thing_signal(SIGNAL_FIGHT)) break;
    r = r * 1103515245 + 12345;
    unsigned q = r >> 12;
    if (play.flame < fight_low) fight_low = play.flame;
    if (wick.hurt > hurt) fight_hits++;
    hurt = wick.hurt;
    struct Beast* near = NULL;
    struct Beast* seen = NULL;
    int seen_count = 0;
    for (int i = 0; i < BEASTS; i++){
      struct Beast* b = &beasts[i];
      if (!is_foe(b) || (fight_only && strcmp(b->kind->name, fight_only))) continue;
      if (thing_signal(SIGNAL_FIGHT) && (b->thing < 0 || strcmp(land->thing[b->thing].kind, "wave"))) continue;
      if (!near || b->far < near->far) near = b;
      if (b->sees && b->far < 190){
        seen_count++;
        if (!seen || b->far < seen->far) seen = b;
      }
    }
    let_go();
    if (play.held || play.died || play.stop){
      if (play.held) host_key(' ', 1);
      frames(2);
      continue;
    }
    if (!near || near->far > 330){
      if (thing_boss < 0 && !thing_signal(SIGNAL_FIGHT)) alone++;
      frames(12);
      continue;
    }
    alone = 0;
    int crust = heart_front();
    if (crust >= 0 && saved.hue != crust){
      host_key('1' + crust, 1);
      frame();
      host_key('1' + crust, 0);
    }
    if (!seen){
      int count = 0;
      path_dash = HAS_GIFT(GIFT_DASH) != 0;
      int found = near->far < 40 ? PATH_NONE : path_plan(&wick, near->x >> 8, near->y >> 8, 60, way, 600, &count);
      if (found == PATH_NONE || !count){
        host_key(q & 1 ? KEY_LEFT : KEY_RIGHT, 1);
        host_key(' ', q >> 1 & 1);
        host_key('x', 1);
        frames(16);
      } else for (int i = 0; i < count && i < 6; i++) play_stroke(&way[i]);
      continue;
    }
    int dx = (seen->x - wick.x) >> 8;
    int away = dx > 0 ? KEY_LEFT : KEY_RIGHT;
    host_key('x', 1);
    if (seen->far < 46){
      host_key(away, 1);
      if (q % 3) host_key(' ', 1);
      if (HAS_GIFT(GIFT_DASH) && q % 5 == 0) host_key('v', 1);
      frames(14);
    } else if (seen->far > 130){
      host_key(dx > 0 ? KEY_RIGHT : KEY_LEFT, 1);
      if (q % 4 == 0) host_key(' ', 1);
      frames(12);
    } else {
      if (saved.forms && (seen_count > 1 || seen->life > 30) && play.flame > game_most() * 6 / 10 && q % 4 == 0) host_key('c', 1);
      frames(12);
    }
  }
  let_go();
  return pictures - began;
}

/* Run after the nearest creature of a name. A plan is followed for as long as the
 * creature has not run far from where it was when the plan was made. Returns 0 if it is
 * still there after `most` ticks. */
#define CHASE_MOVED 40               /* cells */
#define CHASE_NEAR 12                /* cells: so close he goes to it */
static int chase(char* name, int most){
  static struct Stroke way[600];
  int began = pictures;
  while (alive && pictures - began < most && !play.died){
    struct Beast* b = NULL;
    for (int i = 0; i < BEASTS; i++){
      struct Beast* o = &beasts[i];
      if (o->kind && !strcmp(o->kind->name, name) && (!b || o->far < b->far)) b = o;
    }
    if (!b) return 1;
    int x = b->x >> 8;
    int y = b->y >> 8;
    int count = 0;
    path_dash = HAS_GIFT(GIFT_DASH) != 0;
    if (play.held || play.stop || path_plan(&wick, x, y, CHASE_NEAR, way, 600, &count) == PATH_NONE || !count){
      let_go();
      frames(6);
      continue;
    }
    for (int i = 0; i < count && alive && b->kind && num_abs((b->x >> 8) - x) < CHASE_MOVED && num_abs((b->y >> 8) - y) < CHASE_MOVED; i++) play_stroke(&way[i]);
  }
  let_go();
  return 0;
}

/* ---- The script ---- */

static char* script;

/* The next word of the script, or NULL at its end. A # is a comment up to the end of
 * its line. */
static char* next_word(void){
  static char word[256];
  int n = 0;
  while (*script == ' ' || *script == '\n' || *script == '\t' || *script == '#'){
    if (*script == '#') while (*script && *script != '\n') script++;
    else script++;
  }
  while (*script && *script != ' ' && *script != '\n' && *script != '\t' && n < 255) word[n++] = *script++;
  word[n] = 0;
  return n ? word : 0;
}

/* The next word as a number, decimal or 0x. */
static int number(void){
  char* w = next_word();
  char* end;
  if (!w) fail("a number is missing", 0);
  int v = strtol(w, &end, 0);
  if (*end) fail("not a number", w);
  return v;
}

/* The next word as a number with a fraction, for places in characters. */
static double decimal(void){
  char* w = next_word();
  if (!w) fail("a number is missing", 0);
  return atof(w);
}

/* Wick is there at once, and the camera with him. */
static void put(int x, int y){
  hero_place(&wick, x << 8, y << 8);
  scene->forget = 1;
  frames(1);
}

/* On the ground at a thing of the map. */
static void beside(struct Thing* t){
  int y = land_floor(t->x, num_max(t->y - 16, WORLD_RIM)) - 6;
  int x = t->x;
  if (!strcmp(t->kind, "tally") || !strcmp(t->kind, "heart")) y = t->y;
  else if (strcmp(t->kind, "start")) x -= 26;
  if (y > t->y + 60) y = t->y;
  put(x, y);
}

/* Change something about the boss, or else about the nearest enemy. */
static void poke(char* field, int n){
  struct Beast* b = thing_boss >= 0 ? &beasts[thing_boss] : NULL;
  if (!b) for (int i = 0; i < BEASTS; i++) if (beasts[i].kind && (!b || beasts[i].far < b->far)) b = &beasts[i];
  if (!b) return;
  if (!strcmp(field, "life")) b->life = n;
  else if (!strcmp(field, "state")) beast_go(b, n);
  else if (!strcmp(field, "timer")) b->timer = n;
  else if (strlen(field) == 1 && *field >= 'a' && *field <= 'f') (&b->a)[*field - 'a'] = n;
  else fail("no such field", field);
}

/* What a promise of a way is worth, as deep.c has it. */
static int worth(int promise){ return promise == DEEP_TAG || promise == DEEP_TWICE ? 3 : promise == DEEP_HOARD ? 2 : promise == DEEP_SPRING; }

/* See "promises" at the top. */
static void promises(int shafts, int floors){
  static char* kinds[8] = {0, 0, 0, "offer", "spring", 0, "cache", 0};
  int kept = 0;
  int seen[MOODS] = {0};
  int been = play.stratum;
  deep_end(0);
  for (int i = 1; i <= STRATUM_LAST; i++) saved.lamps[i] = i <= hearths ? LIT_LAMPS | LIT_BOSS | LIT_HEARTH | LIT_SEEN : 0;
  for (int s = 0; s < shafts; s++){
    deep_begin(s * 41, 0);
    while (deep_floor < floors){
      deep_landing = LANDING_LIFT;
      int n = deep_ways();
      struct DeepWay* a = &ways[0];
      struct DeepWay* b = &ways[1];
      if (n == 2){
        int harder = deep_danger(b->mood) - deep_danger(a->mood);
        int better = worth(b->promise) - worth(a->promise);
        if (harder > 0 ? better <= 0 : harder < 0 ? better >= 0 : num_abs(better) > 1) fail("one way is better than the other", deep_way(0));
        if (a->stratum == b->stratum && a->mood == b->mood) fail("two ways that are the same", deep_way(0));
      }
      struct DeepWay way = ways[(s + deep_floor) % n];
      deep_go((s + deep_floor) % n);
      if (deep_boss != way.boss || deep_mood != way.mood || deep_stratum() != way.stratum) fail("the way leads somewhere else", deep_way(0));
      if (deep_boss) continue;
      play.stratum = way.stratum;
      deep_map();
      seen[deep_mood]++;
      int x, y;
      if (thing_find("start", -1, &x, &y) < 0 || thing_find("lift", -1, &x, &y) < 0) fail("no cage, or no lift", deep_way(0));
      if (!deep_whole()) fail("something on the map cannot be got at", deep_way(0));
      if (!way.promise) continue;
      kept++;
      if (deep_promised() < 0 || strcmp(land->thing[deep_promised()].kind, kinds[way.promise])){
        printf("shaft %d, floor %d, stratum %d, mood %d\n", descent.shaft, deep_floor, way.stratum, way.mood);
        fail("what was promised is not there", kinds[way.promise]);
      }
    }
    deep_end(0);
  }
  play.stratum = been;
  printf("promises: %d kept on %d floors; moods", kept, shafts * (floors - 1));
  for (int i = 0; i < MOODS; i++) printf(" %d", seen[i]);
  printf("\n");
}

/* Fields available to both the setup commands and the replay assertions. */
static int* saved_field(char* name){
  struct { char* name; int* at; } fields[] = {
    {"hue", &saved.hue}, {"form", &saved.form}, {"heat", &saved.heat}, {"most", &saved.most}, {"embers", &saved.embers}, {"gifts", &saved.gifts},
    {"forms", &saved.forms}, {"salts", &saved.salts}, {"ring", &saved.ring}, {"worn", &saved.worn}, {"tallies", &saved.tallies}, {"level", &saved.level},
    {"aim", &saved.aim}, {"flame", &play.flame}, {"ember", &play.ember}, {"lamps", &saved.lamps[play.stratum]}, {"rest", &saved.rest}, {"lake", &saved.spare[3]},
    {"stratum", &play.stratum}, {"finished", &saved.finished}, {"wagers", &saved.wagers},
    {"along0", &saved.along[0]}, {"along1", &saved.along[1]}, {"along2", &saved.along[2]}, {"along3", &saved.along[3]}, {"along4", &saved.along[4]},
    {"along5", &saved.along[5]}, {"known", &saved.tubes[3]}
  };
  for (unsigned i = 0; i < sizeof fields / sizeof fields[0]; i++) if (!strcmp(fields[i].name, name)) return fields[i].at;
  fail("no such field", name);
  return NULL;
}

/* Fire at a place, cells, with the mouse, which may aim afterwards if it could before. */
static void shoot(int x, int y, int ticks){
  int aims = saved.aim;
  saved.aim = 1;
  for (int i = ticks; i > 0 && alive; i--){
    input_x = (x - scene->view.x) * 2;
    input_y = (y - scene->view.y) * 2;
    input_moved = host_frames;
    host_key(KEY_CLICK_LEFT, 1);
    frame();
  }
  host_key(KEY_CLICK_LEFT, 0);
  saved.aim = aims;
}

/* See "stander" at the top. */
static void stander(int ticks, int special){
  int began = play.time;
  int deaths = saved.deaths;
  int aims = saved.aim;
  saved.aim = 1;
  for (; ticks > 0 && alive && thing_boss >= 0 && saved.deaths == deaths; ticks--){
    struct Beast* b = &beasts[thing_boss];
    if (!b->kind) break;
    input_x = ((b->x >> 8) - scene->view.x) * 2;
    input_y = ((b->y >> 8) + 20 - scene->view.y) * 2;
    input_moved = host_frames;
    host_key(KEY_CLICK_LEFT, 1);
    host_key(KEY_CLICK_RIGHT, special);
    steer_keys(0, 0, 0);
    if (getenv("BOSS_TRACE") && play.time % 300 == 0)
      printf("  stander %d: Wick at %.1f %.1f holds %d flame %d; her state %d life %d\n", play.time - began, wick.x / 4096.0, wick.y / 4096.0, wick.mode, play.flame >> 4, b->state, b->life);
    ledger_frame();
  }
  ledger_print();
  host_key(KEY_CLICK_LEFT, 0);
  host_key(KEY_CLICK_RIGHT, 0);
  saved.aim = aims;
  int won = (saved.lamps[play.stratum] & LIT_BOSS) != 0;
  printf("boss: stander %s after %d ticks, flame %d, her life %d\n", won ? "won" : saved.deaths > deaths ? "Wick's fire went out" : "not won", play.time - began,
         play.flame >> 4, thing_boss >= 0 && beasts[thing_boss].kind ? beasts[thing_boss].life : 0);
}

/* See "melt" at the top. */
static void melt(int dx, int dy, int ticks){
  int aims = saved.aim;
  int began = play.time;
  int most = 0;
  int left = 0;
  int tenth = 10;
  saved.aim = 1;
  for (; ticks > 0 && alive && thing_boss >= 0; ticks--){
    struct Beast* b = &beasts[thing_boss];
    if (!b->kind) break;
    left = b->life;
    most = num_max(most, left);
    if (left * 10 <= most * (tenth - 1)){
      printf("melt: %2d tenths left after %4d ticks, state %d\n", tenth - 1, play.time - began, b->state);
      while (tenth > 1 && left * 10 <= most * (tenth - 1)) tenth--;
    }
    hero_place(&wick, b->x + (dx << 8), b->y + (dy << 8));
    wick.vy = 0;
    play.flame = game_most();
    play.safe = num_max(play.safe, 5);
    input_x = ((b->x >> 8) - scene->view.x) * 2;
    input_y = ((b->y >> 8) - scene->view.y) * 2;
    input_moved = host_frames;
    host_key(KEY_CLICK_LEFT, 1);
    host_key(KEY_CLICK_RIGHT, 1);
    frame();
  }
  host_key(KEY_CLICK_LEFT, 0);
  host_key(KEY_CLICK_RIGHT, 0);
  saved.aim = aims;
  printf("melt: %d of %d left after %d ticks (%d.%d s), hue %d heat %d worn %x\n", thing_boss >= 0 ? left : 0, most,
         play.time - began, (play.time - began) / 60, (play.time - began) % 60 / 6, saved.hue, saved.heat, saved.worn);
}

/* A proof that something has been reached, which does not stop the play: all
 * bits of `bits` are set in the field (for most, flame and embers: it is at
 * least that much). Says so either way, and counts what failed. */
static int unmet;
static void atleast(char* name, int bits){
  int v = *saved_field(name);
  int amount = !strcmp(name, "most") || !strcmp(name, "flame") || !strcmp(name, "embers");
  if (amount ? v >= bits : (v & bits) == bits) printf("atleast %s %d: yes (tick %d)\n", name, bits, play.time);
  else {
    printf("atleast %s %d: NO, it is %d (tick %d)\n", name, bits, v, play.time);
    unmet++;
  }
}

/* Besides the fields of what is saved: "deaths", "col" and "row" for where Wick is, "boss" for the state of the great one
 * (-1 without one), "signal7" (or "signal-7") for that signal of the map, and "tag7" for whether that tag is found. */
static int field_now(char* name){
  if (!strcmp(name, "boss")) return thing_boss >= 0 ? beasts[thing_boss].state : -1;
  if (!strcmp(name, "col")) return wick.x >> 12;
  if (!strcmp(name, "row")) return wick.y >> 12;
  if (!strncmp(name, "tag", 3) && name[3]) return saved.tallies >> atoi(name + 3) & 1;
  if (!strncmp(name, "signal", 6) && name[6]) return thing_signal(atoi(name + 6 + (name[6] == '-')));
  return !strcmp(name, "lamps") ? saved.lamps[play.stratum] : !strcmp(name, "deaths") ? saved.deaths : *saved_field(name);
}

/* What is between the brackets of "try" is done again until a field has its value. */
#define TRIES 4
struct Try {
  char* from;                         /* in the script, behind the bracket */
  char field[24];
  int wanted;
  int left;
};
static struct Try tries[TRIES];
static int try_count;

/* A "try" begins: remember what for, how often, and where in the script its bracket
 * opens. */
static void try_from_here(void){
  if (try_count == TRIES) fail("too many tries within each other", 0);
  struct Try* t = &tries[try_count++];
  t->left = number();
  char* w = next_word();
  if (!w) fail("a field is missing", 0);
  snprintf(t->field, sizeof t->field, "%s", w);
  t->wanted = number();
  if (!(w = next_word()) || strcmp(w, "(")) fail("expected ( after try N FIELD V, but found", w);
  t->from = script;
}

static int story;                    /* one walk follows the other in one game */

/* Is this field as it has to be? In a story whoever has more than was expected of somebody who begins there is not wrong,
 * and what lies beside the way nobody has to have: of the tags only the last one counts, which is the one just found. */
static int as_wanted(char* name, int wanted, int got){
  if (wanted == got) return 1;
  if (!story) return 0;
  if (!strcmp(name, "most") || !strcmp(name, "deaths")) return 1;
  if (!strcmp(name, "tallies")) while (wanted & (wanted - 1)) wanted &= wanted - 1;
  int bits = !strcmp(name, "tallies") || !strcmp(name, "salts") || !strcmp(name, "gifts") || !strcmp(name, "forms");
  return bits && (got & wanted) == wanted;
}

/* Its bracket closes: go on, or back to where it opened. */
static void try_again(void){
  if (!try_count) fail("a ) without a try", 0);
  struct Try* t = &tries[try_count - 1];
  if (as_wanted(t->field, t->wanted, field_now(t->field))) try_count--;
  else if (--t->left > 0) script = t->from;
  else fail("after all tries this field still has another value", t->field);
}

/* What does not work within a try is only the end of this attempt: the rest of it is
 * left out up to its bracket, where it is decided whether there is another one.
 * Returns 0 outside of a try, where it is the end of everything. */
static int only_a_try(void){
  if (!try_count) return 0;
  int deep = 0;
  for (char* w = next_word(); w; w = next_word()){
    if (!strcmp(w, "(")) deep++;
    else if (!strcmp(w, ")") && deep-- == 0) break;
  }
  try_again();
  return 1;
}

/* Keep assertions read-only and print the live position on failure. */
static void expect(char* name, int wanted, int got){
  if (as_wanted(name, wanted, got)) return;
  state();
  fprintf(stderr, "play: at tick %d expected %s = %d, observed %d\n", play.time, name, wanted, got);
  if (!only_a_try()) exit(2);
}

/* The number of the k-th thing of a kind, or of a creature of that name, in the map's list. */
static int listed(char* name, int k){
  for (int i = 0; i < land->things; i++){
    int foe = !strcmp(land->thing[i].kind, "foe") && !strcmp(land->thing[i].word, name);
    if ((foe || !strcmp(land->thing[i].kind, name)) && k-- == 0) return i;
  }
  fail("no such thing", name);
  return -1;
}

/* For what is built in a place just to try how he moves on it. */
static int origin_x;
static int origin_y;

/* Fail unless Wick is within r cells of a place, counted from the origin, and holds on
 * to something so that his back points that way: "up" on the ground, "down" under a
 * ceiling, "left" and "right" on a wall, "air" if he holds on to nothing; "any" asks only for the place. */
static void upon(int dx, int dy, int r, char* back){
  int x = (wick.x >> 8) - origin_x;
  int y = (wick.y >> 8) - origin_y;
  char* is = wick.mode != HERO_HOLDS ? "air" : wick.ny < -200 ? "up" : wick.ny > 200 ? "down" : wick.nx < -200 ? "left" : wick.nx > 200 ? "right" : "aslant";
  if (num_abs(x - dx) <= r && num_abs(y - dy) <= r && (!strcmp(back, "any") || !strcmp(is, back))) return;
  state();
  fprintf(stderr, "play: at tick %d expected Wick within %d cells of %d %d with his back %s, observed him at %d %d with his back %s\n", play.time, r, dx, dy, back, x, y, is);
  if (!only_a_try()) exit(2);
}

/* The script, word by word, until it ends or the game does. What the words mean is at
 * the top of this file. */
static void run(void){
  char name[256];
  int keys[8];
  char* w;
  while (alive && (w = next_word())){
    int n = keys_of(w, keys);
    if (n){
      int t = number();
      for (int i = 0; i < n; i++) host_key(keys[i], 1);
      frames(t);
      for (int i = 0; i < n; i++) host_key(keys[i], 0);
    } else if (!strcmp(w, "wait")) frames(number());
    else if (!strcmp(w, "tap") || !strcmp(w, "press") || !strcmp(w, "release")){
      int what = w[0];
      char* k = next_word();
      if (!k || !(n = keys_of(k, keys))) fail("no such key", k);
      if (what != 'r') for (int i = 0; i < n; i++) host_key(keys[i], 1);
      if (what == 't') frames(3);
      if (what != 'p') for (int i = 0; i < n; i++) host_key(keys[i], 0);
      if (what == 't') frames(1);
    } else if (!strcmp(w, "landing")){
      for (int i = 0; i < 6 && deep_landing; i++){
        if (i == 1 && deep_floor & 1){
          host_key(KEY_DOWN, 1);
          frames(3);
          host_key(KEY_DOWN, 0);
        }
        host_key(KEY_ENTER, 1);
        frames(3);
        host_key(KEY_ENTER, 0);
        frames(30);
      }
    } else if (!strcmp(w, "mouse")){
      input_x = number();
      input_y = number();
      input_moved = host_frames;
    } else if (!strcmp(w, "wheel")) input_wheel += number();
    else if (!strcmp(w, "drag")){
      /* From where the pointer is, in so many ticks. */
      int from_x = input_x;
      int from_y = input_y;
      int to_x = number();
      int to_y = number();
      int n = number();
      for (int i = 1; i <= n; i++){
        input_x = from_x + (to_x - from_x) * i / n;
        input_y = from_y + (to_y - from_y) * i / n;
        frame();
      }
    } else if (!strcmp(w, "shot")){
      if (!(w = next_word())) fail("a name is missing", 0);
      snprintf(name, sizeof name, "%s", w);
      shot(name);
    } else if (!strcmp(w, "hits")){
      if (!(w = next_word())) fail("a name is missing", 0);
      snprintf(name, sizeof name, "%s", w);
      hits(name);
    } else if (!strcmp(w, "film")){
      if (!(w = next_word())) fail("a name is missing", 0);
      snprintf(name, sizeof name, "%s", w);
      w = next_word();
      n = w ? keys_of(w, keys) : 0;
      if (n && w[0] > '9') w = next_word();
      else n = 0;
      if (!w) fail("film: a number is missing", 0);
      int apart = atoi(w);
      int count = number();
      for (int i = 0; i < n; i++) host_key(keys[i], 1);
      for (int i = 0; i < count; i++){
        char one[300];
        frames(apart);
        snprintf(one, sizeof one, "%s-%02d", name, i);
        shot(one);
      }
      for (int i = 0; i < n; i++) host_key(keys[i], 0);
    } else if (!strcmp(w, "every")) film_every = number();
    else if (!strcmp(w, "movie") || !strcmp(w, "hear")){
      int sound = w[0] == 'h';
      char path[600];
      if (!(w = next_word())) fail("a name is missing", 0);
      snprintf(path, sizeof path, "%s/%s", out_dir, w);
      if (sound) host_hear(path);
      else if (!(movie = fopen(path, "ab"))) fail("cannot be written", path);
    }
    else if (!strcmp(w, "seed")) num_seed = number() * 2654435761u + 1;
    else if (!strcmp(w, "goto")){
      double x = decimal();
      double y = decimal();
      put(x * TILE, y * TILE);
    } else if (!strcmp(w, "to") || !strcmp(w, "nth")){
      int nth = w[0] == 'n';
      if (!(w = next_word())) fail("a kind is missing", 0);
      snprintf(name, sizeof name, "%s", w);
      int v = number();
      struct Thing* t = 0;
      for (int i = 0; i < land->things && !t; i++){
        if (strcmp(land->thing[i].kind, name)) continue;
        if (nth ? v-- == 0 : land->thing[i].value == v) t = &land->thing[i];
      }
      if (!t) fail("no such thing", name);
      beside(t);
    } else if (!strcmp(w, "walk") || !strcmp(w, "nthwalk") || !strcmp(w, "walkto")){
      int x, y;
      int rests = 0;
      if (w[4] == 't'){
        x = decimal() * TILE;
        y = decimal() * TILE;
        snprintf(name, sizeof name, "%d,%d", x / TILE, y / TILE);
      } else {
        int nth = w[0] == 'n';
        if (!(w = next_word())) fail("a kind is missing", 0);
        snprintf(name, sizeof name, "%s", w);
        int v = number();
        struct Thing* t = 0;
        for (int i = 0; i < land->things && !t; i++){
          int foe = !strcmp(land->thing[i].kind, "foe") && !strcmp(land->thing[i].word, name);
          if (strcmp(land->thing[i].kind, name) && !foe) continue;
          if (nth ? v-- == 0 : land->thing[i].value == v) t = &land->thing[i];
        }
        if (!t) fail("no such thing", name);
        rests = !strcmp(t->kind, "foe");
        x = t->x;
        y = strcmp(name, "tally") && strcmp(name, "heart") ? land_floor(t->x, num_max(t->y - 16, WORLD_RIM)) - 6 : t->y;
        /* What is on offer lies on top of its stand. */
        if (!strcmp(name, "altar") || !strcmp(name, "shrine") || !strcmp(name, "gift")) y -= 30;
      }
      int took = walk(x, y, 11);
      /* That is where a way out is for. */
      if (took == TAKEN_ALONG && !strcmp(name, "way")) took = 0;
      /* What stands there as a foe wants to be turned: he comes to rest beside it. */
      for (int k = 0; k < 4 && took >= 0 && rests; k++){
        frames(20);
        if (num_length((wick.x >> 8) - x, (wick.y >> 8) - y) > 16) took = walk(x, y, 11);
      }
      printf("%s %s: %d ticks, tick %d, at %.1f %.1f, flame %d, deaths %d\n", took < 0 ? "NO WAY to" : "walked to", name, took, play.time, wick.x / 4096.0, wick.y / 4096.0, play.flame >> 4, saved.deaths);
      if (took < 0 && !only_a_try()){
        shot("stuck");
        state();
        exit(4);
      }
    } else if (!strcmp(w, "onward")){
      /* Some walks end in the way out, others before it. */
      int to = number();
      struct Thing* t = 0;
      for (int i = 0; i < land->things && !t; i++) if (!strcmp(land->thing[i].kind, "way") && land->thing[i].value == to) t = &land->thing[i];
      if (t && play.stratum != to) walk(t->x, land_floor(t->x, t->y - 16) - 6, 11);
      frames(300);
      if (play.stratum != to){
        shot("stuck");
        state();
        fail("the way out has not taken him to that stratum", 0);
      }
    } else if (!strcmp(w, "noway")){
      int x = decimal() * TILE;
      int y = decimal() * TILE;
      if (walk(x, y, 11) >= 0){
        state();
        fail("a way leads to where none should", 0);
      }
    } else if (!strcmp(w, "chess")) chess(number());
    else if (!strcmp(w, "engine")) engine_fight(number());
    else if (!strcmp(w, "foreman")){
      int skill = number();
      foreman(skill, number());
    }
    else if (!strcmp(w, "tam")){
      int skill = number();
      tam_fight(skill, number());
    }
    else if (!strcmp(w, "choir")){
      int skill = number();
      choir(skill, number());
    }
    else if (!strcmp(w, "clumsy")) duel_late = number();
    else if (!strcmp(w, "chase")){
      if (!(w = next_word())) fail("a name is missing", 0);
      snprintf(name, sizeof name, "%s", w);
      int began = pictures;
      if (!chase(name, number())){
        state();
        fail("it was not caught", name);
      }
      printf("chased %s: %d ticks, tick %d\n", name, pictures - began, play.time);
    } else if (!strcmp(w, "fight") || !strcmp(w, "versus")){
      if (*w == 'v'){
        if (!(w = next_word())) fail("a name is missing", 0);
        snprintf(name, sizeof name, "%s", w);
        fight_only = name;
      }
      int had = saved.deaths;
      int took = fight(number());
      fight_only = NULL;
      printf("%s %d ticks, tick %d, at %.1f %.1f, flame %d, at least %d, hurt %d times, deaths %d\n", saved.deaths > had ? "fought and lost" : thing_boss >= 0 ? "fought no end" : "fought", took, play.time, wick.x / 4096.0, wick.y / 4096.0, play.flame >> 4, fight_low >> 4, fight_hits, saved.deaths - had);
    } else if (!strcmp(w, "stander")){
      int n = number();
      stander(n, number());
    } else if (!strcmp(w, "melt")){
      int dx = number();
      int dy = number();
      melt(dx, dy, number());
    } else if (!strcmp(w, "shootat")){
      int x = decimal() * TILE;
      int y = decimal() * TILE;
      shoot(x, y, number());
    } else if (!strcmp(w, "shoot")){
      if (!(w = next_word())) fail("a kind is missing", 0);
      snprintf(name, sizeof name, "%s", w);
      int v = number();
      struct Thing* t = 0;
      for (int i = 0; i < land->things && !t; i++) if (!strcmp(land->thing[i].kind, name) && land->thing[i].value == v) t = &land->thing[i];
      if (!t) fail("no such thing", name);
      shoot(t->x, t->y, number());
    } else if (!strcmp(w, "lands")){
      /* How close does what is spat with the mouse come to what it points at? */
      int x = wick.x + (number() << 8);
      int y = wick.y + (number() << 8);
      char* with = next_word();
      int best = 1 << 28;
      saved.aim = 1;
      int key = with && !strcmp(with, "special") ? KEY_CLICK_RIGHT : KEY_CLICK_LEFT;
      while (play.cool || play.form_cool) frame();
      spit_clear();
      for (int i = 0; i < 90; i++){
        input_x = ((x >> 8) - scene->view.x) * 2;
        input_y = ((y >> 8) - scene->view.y) * 2;
        input_moved = host_frames;
        host_key(key, i < 2);
        frame();
        for (int k = 0; k < SPITS; k++) if (spits[k].side == SPIT_OURS) for (int part = 0; part < 8; part++){
          int d = num_length(num_clamp(spits[k].x - spits[k].vx * part / 8 - x, -30000, 30000), num_clamp(spits[k].y - spits[k].vy * part / 8 - y, -30000, 30000));
          if (d < best) best = d;
        }
      }
      printf("%s of hue %d at %d %d: comes within %.1f cells\n", with, saved.hue, (x - wick.x) >> 8, (y - wick.y) >> 8, best / 256.0);
    } else if (!strcmp(w, "near")){
      if (!(w = next_word())) fail("a name is missing", 0);
      snprintf(name, sizeof name, "%s", w);
      for (int i = 0, found = 0; i < 600 && !found; i++){
        frame();
        for (int k = 0; k < BEASTS; k++) if (beasts[k].kind && !strcmp(beasts[k].kind->name, name) && beasts[k].far < 60) found = 1;
      }
    } else if (!strcmp(w, "spawn")){
      if (!(w = next_word())) fail("a name is missing", 0);
      snprintf(name, sizeof name, "%s", w);
      int dx = number();
      int dy = number();
      if (!beast_spawn(name, wick.x + (dx << 8), wick.y + (dy << 8))) fail("no such enemy", name);
    } else if (!strcmp(w, "steer")){
      double x = decimal();
      double y = decimal();
      int most = number();
      steer(x * TILE, y * TILE, most, 10);
    } else if (!strcmp(w, "guard")){
      int ticks = number();
      guard(ticks, number());
    } else if (!strcmp(w, "waves")){
      int ticks = number();
      waves(ticks, number());
    } else if (!strcmp(w, "mother")) boss_fight(number());
    else if (!strcmp(w, "mark")){
      int mark = number();
      for (int i = 0; i < BEASTS; i++) beasts[i].mark = mark;
    } else if (!strcmp(w, "god")) god = number();
    else if (!strcmp(w, "words")) game_hint("So many letters has a hint of two full lines, which is about the most that is ever told to anybody at one time in the mine.");
    else if (!strcmp(w, "say")) game_say(number(), 1);
    else if (!strcmp(w, "story")) story = number();
    else if (!strcmp(w, "alone")) alone = number();
    else if (!strcmp(w, "reads")) reads = number();
    else if (!strcmp(w, "full")) play.flame = game_most();
    else if (!strcmp(w, "give")){
      saved.salts = 255;
      saved.forms = 63;
      saved.gifts = 15;
      saved.ring = 6;
    } else if (!strcmp(w, "promises")){
      int shafts = number();
      promises(shafts, number());
    } else if (!strcmp(w, "deep")){
      /* The fire must not show on the pictures of a floor that is only looked at. */
      int shaft = number();
      int floor = number();
      deep_end(0);
      for (int i = 1; i <= STRATUM_LAST; i++) saved.lamps[i] = i <= hearths ? LIT_LAMPS | LIT_BOSS | LIT_HEARTH | LIT_SEEN : 0;
      deep_begin(shaft, 0);
      while (deep_floor < floor){
        deep_landing = LANDING_LIFT;
        deep_offer(0);
        deep_take(num_random(OFFERS));
        deep_go(num_random(WAYS));
      }
      game_start(deep_stratum(), -1);
    } else if (!strcmp(w, "great") || !strcmp(w, "floor")){
      /* As if the last way of the run had led there. */
      if (!deep_floor) fail("there is no run", 0);
      deep_boss = !strcmp(w, "great");
      descent.here.stratum = number();
      descent.here.mood = number();
      descent.here.promise = deep_boss ? DEEP_TWICE : 0;
      descent.here.boss = deep_boss;
      deep_mood = descent.here.mood;
      game_start(deep_stratum(), -1);
    } else if (!strcmp(w, "rival")){
      int n = number();
      rival_begin(n, n == 0);
      game_start(rival_on, -1);
    } else if (!strcmp(w, "tale")) game_tale(number());
    else if (!strcmp(w, "hearths")){
      hearths = number();
      for (int i = 1; i <= hearths; i++) saved.lamps[i] = LIT_LAMPS | LIT_BOSS | LIT_HEARTH | LIT_SEEN;
      saved.finished = hearths == STRATUM_LAST;
    } else if (!strcmp(w, "light")){
      saved.lamps[play.stratum] |= LIT_LAMPS;
      play.lamps_left = 0;
    } else if (!strcmp(w, "won")) saved.lamps[play.stratum] |= LIT_LAMPS | LIT_BOSS;
    else if (!strcmp(w, "done")){
      if (!(w = next_word())) fail("a kind is missing", 0);
      snprintf(name, sizeof name, "%s", w);
      int k = number();
      int i = 0;
      while (i < land->things && (strcmp(land->thing[i].kind, name) || k-- > 0)) i++;
      if (i >= land->things) fail("no such thing", name);
      game_do(i);
    } else if (!strcmp(w, "again") || !strcmp(w, "resume")){
      game_start(play.stratum, w[0] == 'a' ? -1 : saved.rest);
      frames(60);
    } else if (!strcmp(w, "kill")){
      /* A great one bears only so much at once. */
      int boss = thing_boss;
      for (int i = 0; i < 9 && thing_boss >= 0; i++) beast_harm(&beasts[boss], 9999, HUE_CARBON, beasts[boss].x, beasts[boss].y, 0, 0);
      for (int i = 0; i < BEASTS && boss < 0; i++) if (beasts[i].kind) beast_harm(&beasts[i], 9999, HUE_CARBON, beasts[i].x, beasts[i].y, 0, 0);
    } else if (!strcmp(w, "poke")){
      if (!(w = next_word())) fail("a field is missing", 0);
      snprintf(name, sizeof name, "%s", w);
      poke(name, number());
    } else if (!strcmp(w, "die")){
      for (int i = 0; i < 40 && !play.died; i++){
        play.safe = 0;
        play.shield = 0;
        flame_hurt(500, (wick.x >> 8) + 20, wick.y >> 8);
        frames(10);
      }
    } else if (!strcmp(w, "hurt")){
      int points = number();
      for (int i = 0; i < BEASTS; i++)
        if (beasts[i].kind && (thing_boss < 0 || i == thing_boss)){
          beasts[i].life = num_max(1, beasts[i].life - points);
          beasts[i].told = 60;
        }
    } else if (!strcmp(w, "set")){
      if (!(w = next_word())) fail("a name is missing", 0);
      snprintf(name, sizeof name, "%s", w);
      *saved_field(name) = number();
    } else if (!strcmp(w, "expect")){
      if (!(w = next_word())) fail("a field is missing", 0);
      snprintf(name, sizeof name, "%s", w);
      int got = field_now(name);
      expect(name, number(), got);
    } else if (!strcmp(w, "try")) try_from_here();
    else if (!strcmp(w, ")")){
      try_again();
    } else if (!strcmp(w, "signal")){
      int id = number();
      snprintf(name, sizeof name, "signal %d", id);
      expect(name, number(), thing_signal(id));
    } else if (!strcmp(w, "used")){
      char kind[32];
      if (!(w = next_word())) fail("a kind is missing", 0);
      snprintf(kind, sizeof kind, "%s", w);
      int k = number();
      snprintf(name, sizeof name, "%s %d used", kind, k);
      expect(name, 1, game_done(listed(kind, k)) != 0);
    } else if (!strcmp(w, "await")){
      int id = number();
      int most = number();
      for (int i = 0; i < most && alive && !thing_signal(id); i++) frame();
      snprintf(name, sizeof name, "signal %d", id);
      expect(name, 1, thing_signal(id));
    } else if (!strcmp(w, "around")){
      int r = number();
      for (int y = -r; y <= r; y++){
        for (int x = -r; x <= r; x++){
          int mat = CELL_MAT(world_at((wick.x >> 8) + x, (wick.y >> 8) + y));
          if (!x && !y) printf(" @");
          else if (mat) printf("%2d", mat);
          else printf(" .");
        }
        printf("\n");
      }
    } else if (!strcmp(w, "origin")){
      origin_x = wick.x >> 8;
      origin_y = wick.y >> 8;
    } else if (!strcmp(w, "block")){
      int dx = number();
      int dy = number();
      int bw = number();
      int bh = number();
      int mat = number();
      scene_edit(mat ? EDIT_BUILD : EDIT_BOX, origin_x + dx, origin_y + dy, bw, bh, mat);
    } else if (!strcmp(w, "put")){
      int dx = number();
      hero_place(&wick, (origin_x + dx) << 8, (origin_y + number()) << 8);
      wick.vx = number();
      wick.vy = number();
    } else if (!strcmp(w, "upon")){
      int dx = number();
      int dy = number();
      int r = number();
      if (!(w = next_word())) fail("a direction is missing", 0);
      upon(dx, dy, r, w);
    } else if (!strcmp(w, "atleast")){
      if (!(w = next_word())) fail("a name is missing", 0);
      snprintf(name, sizeof name, "%s", w);
      atleast(name, number());
    } else if (!strcmp(w, "duel")){
      int n = number();
      duel(n, number());
    } else if (!strcmp(w, "care")) hunt_care = number();
    else if (!strcmp(w, "ears")) choir_ears(number());
    else if (!strcmp(w, "hunt")){
      if (!(w = next_word())) fail("a name is missing", 0);
      snprintf(name, sizeof name, "%s", w);
      hunt(name, number(), hunt_care);
    } else if (!strcmp(w, "follows")) follows();
    else if (!strcmp(w, "draught")){
      int gx = 0;
      int gy = 0;
      int far = -1;
      static char* kinds[4] = {"nowhere, all is done", "along what is open", "through what is still shut", "nowhere: no way is known"};
      int leads = draught_leads(&gx, &gy, &far);
      printf("tick %d draught: from %.1f %.1f to %.1f %.1f, %d characters, %s", play.time, wick.x / 4096.0, wick.y / 4096.0, gx / 16.0, gy / 16.0, far, kinds[leads]);
      if (leads == 2){
        static unsigned short way[4096];
        int n = draught_way(way, 4096);
        if (n) printf("; the sparks stop at %.1f %.1f", (way[n - 1] & (MAP_W - 1)) + .5, way[n - 1] / MAP_W + .5);
      }
      printf("\n");
    } else if (!strcmp(w, "state")) state();
    else if (!strcmp(w, "lights")) lights();
    else if (!strcmp(w, "beasts") || !strcmp(w, "who")) beasts_all();
    else if (!strcmp(w, "cells")){
      int x = decimal() * TILE;
      int y = decimal() * TILE;
      int cw = decimal() * TILE;
      int ch = decimal() * TILE;
      cells(x, y, cw, ch);
    } else if (!strcmp(w, "cost")) cost(num_max(number(), 1));
    else if (!strcmp(w, "awake")){
      if (!(w = next_word())) fail("a name is missing", 0);
      snprintf(name, sizeof name, "%s", w);
      awake_plan(name, num_max(number(), 1));
    }
    else if (!strcmp(w, "work")) work();
    else if (!strcmp(w, "chart")){
      if (!(w = next_word())) fail("a name is missing", 0);
      chart(w);
    } else if (!strcmp(w, "reach")) reach();
    else if (!strcmp(w, "bot") || !strcmp(w, "roam") || !strcmp(w, "clerk")){
      int mode = *w == 'c' ? BOT_MENU : *w == 'b' ? BOT_MAP : BOT_ROAM;
      int seed = number();
      int ticks = number();
      int paint = host_paint;
      host_paint = 0;
      bot(seed, ticks, mode);
      host_paint = paint;
    } else if (!strcmp(w, "aim")) aim(number());
    else if (!strcmp(w, "think")) think(number(), checked);
    else if (!strcmp(w, "hands")){
      int seed = number();
      int ticks = number();
      int paint = host_paint;
      host_paint = 0;
      hands(seed, ticks);
      host_paint = paint;
    } else if (!strcmp(w, "brawl")) brawl(number());
    else if (!strcmp(w, "swim")){
      int x = decimal() * TILE;
      int y = decimal() * TILE;
      swim(x, y, number());
    }
    else if (!strcmp(w, "weir")){
      int had = saved.deaths;
      int began = play.time;
      int least = play.flame;
      eel_skill(duel_late, hunt_care);
      for (int i = number(); i > 0 && alive && !play.died && !(saved.lamps[play.stratum] & LIT_BOSS); i--){
        eel_keys();
        frame();
        least = num_min(least, play.flame);
      }
      let_go();
      printf("%s after %d ticks, flame %d, at least %d, deaths %d\n", play.died ? "lost" : saved.lamps[play.stratum] & LIT_BOSS ? "WON" : "not decided", play.time - began, play.flame >> 4, least >> 4, saved.deaths - had);
      eel_report();
    }
    else if (!strcmp(w, "recover")){
      /* After a defeat: until he can act once more. */
      int i = 0;
      int most = number();
      while (i < most && alive && (play.died || play.held)){
        frame();
        i++;
      }
      printf("acts again after %d ticks at %.1f %.1f, tick %d\n", i, (wick.x >> 8) / 16.0, (wick.y >> 8) / 16.0, play.time);
    }
    else if (!strcmp(w, "does")){
      int what = number();
      for (int i = number(); i > 0 && alive && (thing_boss < 0 || beasts[thing_boss].state != what); i--) frame();
      printf("boss %s %d, tick %d\n", thing_boss >= 0 && beasts[thing_boss].state == what ? "does" : "has NOT done", what, play.time);
    }
    else if (!strcmp(w, "stand")){
      if (!stand(decimal() * TILE)){
        state();
        if (!only_a_try()) fail("he does not get to stand there", 0);
      }
    }
    else if (!strcmp(w, "until")){
      int axis = (w = next_word()) ? w[0] : 0;
      int less = (w = next_word()) ? w[0] == '<' : 0;
      int at = decimal() * TILE;
      int most = number();
      for (int i = 0; i < most && alive; i++){
        int is = (axis == 'x' ? wick.x : wick.y) >> 8;
        if (less ? is < at : is > at) break;
        frame();
      }
    } else if (!strcmp(w, "blind")) host_paint = !number();
    else if (!strcmp(w, "quit")){
      game_quit();
      while (alive) frame();
    } else fail("no such word", w);
  }
}

/* See the top of this file. */
int main(int argc, char** argv){
  if (argc < 5){
    fprintf(stderr, "play <game> <output> <stratum> <script>\n");
    return 1;
  }
  host_root = argv[1];
  out_dir = argv[2];
  int stratum = atoi(argv[3]);
  script = argv[4];
  mkdir(out_dir, 0777);
  host_save = getenv("FIREDAMP_SAVE");
  if (game_init()) fail("game_init", "not enough memory, or data is not complete");
  game_begin(stratum);
  frames(2);
  if (!strcmp(script, "-")){
    static char line[4096];
    while (alive && fgets(line, sizeof line, stdin)){
      script = line;
      run();
      printf("ready\n");
      fflush(stdout);
    }
  } else run();
  game_end();
  printf("%d pictures, %.2f ms each\n", pictures, pictures ? busy * 1000 / pictures : 0);
  /* Doors that move in one step have been lost that way. */
  if (crowded) printf("CROWDED: in %d ticks, the first at %s, there were %d or more scene_edit(): what is beyond that is lost\n", crowded, crowded_at, SCENE_EDITS);
  if (glaring) printf("GLARING: in %d pictures, the first at %s, there were %d lamps: any more than that do not shine\n", glaring, glaring_at, LAMPS);
  if (unmet) printf("%d expectations were not met\n", unmet);
  return unmet ? 4 : 0;
}
