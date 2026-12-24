/* Title, menus, map and story pictures; see screens.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "land.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "input.h"
#include "hud.h"
#include "board.h"
#include "sound.h"
#include "script.h"
#include "words.h"
#include "save.h"
#include "thing.h"
#include "strata.h"
#include "game.h"
#include "deep.h"
#include "draught.h"
#include "rival.h"
#include "crucible.h"
#include "flame.h"
#include "screens.h"

/* ---- Menus: a list, one line of which is chosen ---- */

#define ENTRIES 40
/* A line of a list. */
struct Entry {
  char* label;
  char* more;                        /* at the right end, or NULL */
  int id;
  int off;                           /* cannot be chosen */
};
static struct Entry entries[ENTRIES];
static int entry_count;
static int chosen;
static int came_from;                /* the screen that a smaller one goes back to, */
static int came_chosen;              /* and what was chosen there */
static int age;                      /* ticks since the screen appeared */
#define MENU_WAKES 14                /* ticks before one that has come out of the game takes a key: it may be meant */
#define RESULT_WAKES 40              /* for Wick; and one that comes at the end of a fight */
static int sleeps;                   /* how many of them are left */
static int has_save;
static int asked;                    /* "new game" was chosen once and has to be confirmed */

/* Add a line to the list. With id 0 it is a heading. */
static void entry(char* label, char* more, int id, int off){
  if (entry_count >= ENTRIES) return;
  struct Entry* e = &entries[entry_count++];
  e->label = label;
  e->more = more;
  e->id = id;
  e->off = off;
}

/* Begin a new list. */
static void menu_clear(void){ entry_count = 0; }

/* The mouse has a pointer of its own in here: the machine tells how it moves, not
 * where the one of the window is. What the pointer is moved over is chosen, a click
 * picks it. A screen without places for a pointer takes a click for a key. */
#define POINTER_STAYS 240            /* refreshes that it can be seen after it was moved */
static int spots;                    /* how many places this picture has shown so far, */
static int spots_before;             /* and all of those in the picture before */
static int over = -1;                /* the number of the one the pointer is on, or -1; */
static int over_before = -1;         /* the same for the picture before */
static int moving;                   /* the mouse was moved since then */
static int clicked;                  /* what menu_key told last came from the mouse */

/* Something with the number i can be chosen in this rectangle of cells. Tells
 * whether the pointer was moved on it. */
static int spot(int i, int col, int row, int cols, int rows){
  int x = input_x >> 3;
  int y = input_y >> 3;
  spots++;
  if (x < col || y < row || x >= col + cols || y >= row + rows) return 0;
  over = i;
  return moving;
}

/* The keys as menus see them. */
#define DO_UP 1
#define DO_DOWN 2
#define DO_LEFT 3
#define DO_RIGHT 4
#define DO_PICK 5
#define DO_BACK 6

static int early;                    /* which of them, a bit each, do no harm and count before a list wakes, */
static int recalls;                  /* and whether the keys that call the map do: they send it away again */

/* The way that a key moves what is chosen, or 0. */
static int menu_way(int key){
  if (key == KEY_UP || key == 'w') return DO_UP;
  if (key == KEY_DOWN || key == 's') return DO_DOWN;
  if (key == KEY_LEFT || key == 'a') return DO_LEFT;
  if (key == KEY_RIGHT || key == 'd') return DO_RIGHT;
  return 0;
}

/* The next thing that the player has done, or 0; -1 means nothing to a menu. */
static int menu_raw;                 /* the key itself */
static int menu_key(void){
  clicked = 0;
  if (game_leaves()){                /* what has been chosen stays chosen */
    while (input_key()) ;
    input_wheel = 0;
    return 0;
  }
  if (sleeps > 0){
    int k;
    input_wheel = 0;
    while ((k = input_key()) != 0){
      if (early >> menu_way(k) & 1) return menu_way(k);
      if (k == 'e' && early >> DO_PICK & 1) return DO_PICK;
      if (recalls && (k == 'm' || k == KEY_TAB)) return DO_BACK;
    }
    return 0;
  }
  if (input_wheel){
    int down = input_wheel > 0;
    input_wheel -= down ? 1 : -1;
    return down ? DO_DOWN : DO_UP;
  }
  int key = input_key();
  menu_raw = key;
  if (!key) return 0;
  if (key == KEY_CLICK_LEFT){
    clicked = 1;
    if (!spots_before) return DO_PICK;
    if (over_before < 0) return -1;
    chosen = over_before;
    return DO_PICK;
  }
  if (menu_way(key)) return menu_way(key);
  if (key == ' ' || key == KEY_ENTER || key == 'j' || key == 'e' || key == 'z' || key == 'x') return DO_PICK;
  if (key == KEY_BACKSPACE || key == 'p' || key == 'q' || key == 'k' || key == 'c' || key == 'm' || key == KEY_TAB || key == KEY_CLICK_RIGHT) return DO_BACK;
  return -1;
}

/* Choose the next line up or down that can be chosen. The list has two ends, and not a circle's way from the first
 * line to "Quit". */
static void menu_move(int step){
  for (int i = chosen + step; i >= 0 && i < entry_count; i += step){
    if (!entries[i].id) continue;
    chosen = i;
    sound_play(SFX_MENU_MOVE, 130, 256);
    return;
  }
}

#define TITLE_COLS 34                /* of a list without a width, for the pointer */

/* Draw the list from a cell on, `cols` wide, or with what an entry has to add
 * right behind it if that is 0; at most `rows` lines of it, those around the
 * chosen one. None is marked as chosen before the list takes keys. */
static void menu_draw(int col, int row, int cols, int rows){
  int first = 0;
  if (entry_count > rows) first = num_clamp(chosen - rows / 2, 0, entry_count - rows);
  for (int i = first; i < entry_count && i < first + rows; i++){
    struct Entry* e = &entries[i];
    int on = i == chosen && e->id && sleeps <= 0;
    int ink = e->off || sleeps > 0 ? INK_DIM : on ? (age & 16 ? INK_GOLD : INK_FIRE) : e->id ? INK_TEXT : INK_DIM;
    int y = row + (i - first) * 2;
    if (on) hud_text(col - 2, y, INK_FIRE, ">");
    hud_text(col, y, ink, e->label);
    int more = !on ? INK_DIM : e->off ? INK_BAD : INK_GOLD;
    if (e->more && cols) hud_text_right(col + cols, y, more, e->more);
    else if (e->more) hud_text(col + hud_length(e->label) + 2, y, more, e->more);
    if (e->id && spot(i, col - 2, y, cols ? cols + 4 : TITLE_COLS, 2) && chosen != i){
      chosen = i;
      sound_play(SFX_MENU_MOVE, 130, 256);
    }
  }
}

/* A frame of data/ui in the middle, or darkness if there is none. */
static void frame(char* name, int dim){
  struct Plate* p = game_plate(name);
  if (p) scene_show(p, (SCREEN_W - p->w) / 2, (SCREEN_H - p->h) / 2, dim);
}

/* ---- The belt ---- */

/* What Wick has got together is on a belt below the boards: how large his flame is and what a spit does, then the salts
 * that do not burn now, the specials, the gifts, what he has to pay in the deep shaft, and the tags that he wears; closer
 * together the more there are. */
#define BELT_Y 200                   /* cells: its upper edge, */
#define BELT_ON 4                    /* and from there to that of the pictures on it */
#define BELT_ROW 52                  /* its numbers */
#define BELT_FLAME 24                /* cells: the left edges of the flame, */
#define BELT_SALT 70                 /* of the salt that burns, */
#define BELT_FIRST 112               /* of the first small picture, */
#define BELT_LAST 264                /* and of the last one, if there are many */
#define BELT_STEP 18                 /* from one to the next, if there are few */
#define BELT_PLACE 3                 /* of the two sprites on it, after those of what hangs on a landing */

/* A number to the right of a picture on it, and what it would become (0: nothing else). */
static void belt_number(int x, int now, int then){
  char* n = word_with("#", now);
  int col = (x + ICON_W / 2 + 3) / 4;                     /* the first one that the picture does not cover */
  hud_text(col, BELT_ROW, INK_TEXT, n);
  if (then && then != now) hud_text(col + hud_length(n), BELT_ROW, INK_GOLD, word_with(">#", then));
}

/* Show it. What is looked at would make so much flame (game_most) and such spits of what he has; 0: it changes nothing. */
static void belt_show(int most, int harm){
  struct Plate* p = game_plate("frame-belt");
  struct Icon* burns = hud_find(game_salt_icons[saved.hue]);
  struct Offer own;
  int many = 0;
  for (int c = deep_carried(-1); c >= 0; c = deep_carried(c)) many++;
  int step = many > 1 ? num_min((BELT_LAST - BELT_FIRST) / (many - 1), BELT_STEP) : 0;
  if (board_wants(saved.worn, BOARD_BELT | saved.salts | saved.forms << 8 | saved.gifts << 14 | descent.prices << 18 | saved.hue << 21)){
    int x = BELT_FIRST - BOARD_X;
    for (int c = deep_carried(-1); c >= 0; c = deep_carried(c)){
      deep_describe(&own, c);
      board_icon(hud_find(own.icon), x, 0, 0);
      x += step;
    }
  }
  if (p) scene_show(p, (SCREEN_W - p->w) / 2, BELT_Y, 0);
  else hud_veil(2, BELT_Y / 4, 76, 6);
  board_lay(BELT_Y + BELT_ON, SMALL_W);
  hud_icon(BELT_PLACE, hud_find("flame"), BELT_FLAME * 2, (BELT_Y + BELT_ON) * 2);
  belt_number(BELT_FLAME, game_most() >> 4, most >> 4);
  hud_icon(BELT_PLACE + 1, burns, BELT_SALT * 2, (BELT_Y + BELT_ON) * 2);
  belt_number(BELT_SALT, flame_power(saved.hue), harm);
}

/* ---- Title ---- */

#define PICK_CONTINUE 1
#define PICK_NEW 2
#define PICK_DEEP 3
#define PICK_OPTIONS 4
#define PICK_KEYS 5
#define PICK_QUIT 6
#define PICK_TAGS 7
#define PICK_LEAVE 8
#define PICK_BACK 9
#define PICK_HEAT 10
#define PICK_FLAME 11
#define PICK_RING 12
#define PICK_TRAVEL 13
#define PICK_HEAL 14
#define PICK_VOICE 15
#define PICK_MUSIC 16
#define PICK_EFFECTS 17
#define PICK_LEVEL 18
#define PICK_AIM 19
#define PICK_CRUCIBLE 23
#define PICK_NOTES 24
#define PICK_HALL 25
#define PICK_MORNING 26
#define PICK_KEEP 27
#define PICK_FETCH 28
#define PICK_RIVALS 29
#define PICK_ROW 30
#define PICK_KIT 31
#define PICK_RETURN 32
#define PICK_TOLD 33
#define PICK_ANEW 34
#define PICK_RIVAL 40                /* + stratum */
#define PICK_BRIGHT 35
#define PICK_WAGERS 36
#define PICK_ABOVE 39
#define PICK_SAID 38
#define PICK_WAY 100                 /* + stratum * 4 + lamp */

/* What the title offers, which depends on what has been played. */
static void title_list(void){
  menu_clear();
  if (has_save) entry("Go on", saved.lamps[STRATUM_LAST] & LIT_HEARTH ? "the hearths burn" : word_stratum[num_clamp(saved.stratum, 0, 8)], PICK_CONTINUE, 0);
  entry(asked ? "New fire: the old one goes out. Sure?" : "New fire", NULL, PICK_NEW, 0);
  if (saved.lamps[1] & LIT_HEARTH) entry("The deep shaft", saved.deepest ? word_with("floor #", saved.deepest) : NULL, PICK_DEEP, 0);
  int beaten = 0;
  for (int s = 1; s <= STRATUM_LAST; s++) beaten += rival_known(s);
  if (beaten) entry("The great ones", word_with("# of 7 beaten", beaten), PICK_RIVALS, 0);
  entry("The crucible", crucible_notes() ? word_with("# of 32", crucible_notes()) : NULL, PICK_CRUCIBLE, 0);
  if (saved.finished) entry("The morning", NULL, PICK_MORNING, 0);
  entry("Options", NULL, PICK_OPTIONS, 0);
  entry("Keys", NULL, PICK_KEYS, 0);
  /* The disk of the machine is only kept by whoever leaves it in good order. */
  entry("Quit", has_save && chosen == entry_count ? "then exit and Q, so that the disk is kept" : NULL, PICK_QUIT, 0);
  chosen = num_min(chosen, entry_count - 1);
}

/* What comes of choosing something, for whoever does not know yet: a line or two of 40
 * letters, or NULL. On the title it is one line, in the middle between two others. */
#define TELLS_COL 43
static char* entry_tells(int id, int screen){
  if (id == PICK_TOLD) return "The map shows the nearest tag or warm stone.";
  if (id == PICK_DEEP) return "A new mine every time. How far down?";
  if (id == PICK_RIVALS) return "Those you have beaten, against the clock.";
  if (id == PICK_CRUCIBLE) return "All the matter of the mine, in a vessel.";
  if (id == PICK_RETURN) return "You wake there with all your flame. So does everything else down here.";
  if (id == PICK_LEAVE && deep_floor) return "The shaft waits for you.";
  if (id == PICK_LEAVE && !crucible_on && !rival_on)
    return screen == SCREEN_LAMP ? "This lamp keeps the fire." : saved.rest >= REST_THING ? "You go on from the last light." : "You go on from the last lamp.";
  return NULL;
}

/* The title: a list under the letters, which stratum0.c draws. */
static int title_frame(int ticks){
  int next = SCREEN_TITLE;
  int key;
  if (title_sunk()){
    if (title_sunk() == 256) game_tale(0);
    return next;
  }
  if (!game_leaves()) title_list();  /* else what has begun may have changed `saved`, and it stays as it was */
  if (moving) title_wake();
  while ((key = menu_key()) != 0){
    title_wake();
    if (key == DO_UP) menu_move(-1);
    if (key == DO_DOWN) menu_move(1);
    if (key == DO_UP || key == DO_DOWN) asked = 0;
    if (key != DO_PICK) continue;
    int id = entries[chosen].id;
    sound_play(SFX_MENU_PICK, 200, 256);
    came_from = SCREEN_TITLE;
    if (id == PICK_CONTINUE) game_start(saved.stratum, saved.rest);
    else if (id == PICK_NEW){
      if (has_save && !asked){
        asked = 1;
        continue;
      }
      save_fresh();
      title_sink();
    } else if (id == PICK_OPTIONS) next = SCREEN_OPTIONS;
    else if (id == PICK_KEYS) next = SCREEN_KEYS;
    else if (id == PICK_DEEP) next = SCREEN_SHAFT;
    else if (id == PICK_RIVALS) next = SCREEN_RIVALS;
    else if (id == PICK_MORNING) game_tale(STRATUM_LAST);
    else if (id == PICK_CRUCIBLE){
      crucible_begin();
      game_start(STRATUM_CRUCIBLE, -1);
    }
    else if (id == PICK_QUIT) game_quit();
    break;
  }
  menu_draw(29, entry_count > 8 ? 38 : 40, 0, 10);
  if (entries[chosen].id != PICK_NEW) asked = 0;
  char* tells = entry_tells(entries[chosen].id, SCREEN_TITLE);
  if (tells) hud_text(TELLS_COL - hud_length(tells) / 2, 57, INK_DIM, tells);
  hud_text(2, 57, INK_DIM, "by Claude Opus 5.6");
  hud_text_right(78, 57, INK_DIM, "for Dioptase");
  return next;
}

/* ---- Resting and pausing ---- */

/* An entry that costs embers, or tells that there is no more to buy. */
static void price(char* label, int cost, int id){
  entry(label, cost ? word_with("# embers", cost) : "no more", id, !cost || cost > saved.embers);
}

/* ---- What lies hidden ----
 * Tags and warm stones are out of the way, and nobody looks for what he has never heard of. At a lamp the pipes tell
 * where the nearest of them is, for embers, and from then on it is on the map. */
#define PRICE_TOLD 30
#define LATER 1000                   /* characters that one is further off which cannot be had yet */
static int newest = -1;              /* the thing that was told of just now, or -1 */

/* Is a thing of the map one of those, and Wick has not got it? */
static int is_hidden(int i){
  return (thing_same(land->thing[i].kind, "tally") || thing_same(land->thing[i].kind, "heart")) && !game_done(i);
}

/* Its bit in saved.told. */
static int told_bit(int i){
  int before = 0;
  while (i-- > 0) before += thing_same(land->thing[i].kind, "tally") || thing_same(land->thing[i].kind, "heart");
  return 1 << before;
}

/* The next one to tell of, or -1 when all are found or on the map. */
static int hidden_next(void){
  int best = -1;
  int least = 0;
  for (int i = 0; i < land->things; i++){
    if (!is_hidden(i) || saved.told[play.stratum] & told_bit(i)) continue;
    struct Thing* t = &land->thing[i];
    int far = (num_abs(t->x - (wick.x >> 8)) + num_abs(t->y - (wick.y >> 8))) / TILE + (t->more ? LATER : 0);
    if (best >= 0 && far >= least) continue;
    best = i;
    least = far;
  }
  return best;
}

#define FLAME_STEP 10                /* points that "A larger flame" adds */

/* The lists of the game itself: at a lamp, in a pause, in a pause of the crucible. */
static int list_frame(int screen, int ticks){
  int next = screen;
  int key;
  menu_clear();
  if (screen == SCREEN_LAMP){
    entry("Go on", NULL, PICK_BACK, 0);
    price("Hotter fire", save_price_heat(), PICK_HEAT);
    price("A larger flame", save_price_flame(), PICK_FLAME);
    if (saved.ring) price("Room for another tag", save_price_ring(), PICK_RING);
    if (saved.tallies) entry("Tags of the Stokers", NULL, PICK_TAGS, 0);
    if (!deep_floor) price("Listen for what is hidden", hidden_next() < 0 ? 0 : PRICE_TOLD, PICK_TOLD);
    entry("Follow the pipes to another lamp", NULL, PICK_TRAVEL, 0);
    entry("Mend what burnt or fell here", NULL, PICK_HEAL, 0);
    entry("Leave for today", NULL, PICK_LEAVE, 0);
  } else if (crucible_on){
    entry("Go on", NULL, PICK_BACK, 0);
    entry("The notebook", word_with("# of 32", crucible_notes()), PICK_NOTES, 0);
    entry("Keep what is in it", word_with("on shelf #", crucible_shelf + 1), PICK_KEEP, 0);
    entry("Bring something back", crucible_kept() ? word_with("from shelf #", crucible_shelf + 1) : word_with("shelf # is empty", crucible_shelf + 1), PICK_FETCH, !crucible_kept());
    entry("Where it stands", word_stratum[crucible_hall], PICK_HALL, 0);
    entry("Options", NULL, PICK_OPTIONS, 0);
    entry("Keys", NULL, PICK_KEYS, 0);
    entry("Leave for today", NULL, PICK_LEAVE, 0);
  } else {
    entry("Go on", NULL, PICK_BACK, 0);
    if (rival_on) entry(rival_row ? "All seven from the start" : "This fight from the start", NULL, PICK_ANEW, 0);
    entry("What your fire can do", NULL, PICK_KIT, 0);
    entry("What was said", NULL, PICK_SAID, 0);
    if (saved.tallies) entry("Tags of the Stokers", NULL, PICK_TAGS, 0);
    if (deep_floor) entry("The shift's wagers", word_with("# of 24 won", wager_paid()), PICK_WAGERS, 0);
    if (!deep_floor && !rival_on) entry(saved.rest < 0 ? "Back to where you came in" : saved.rest >= REST_THING ? "Back to the last light" : saved.rest > 2 ? "Back to the hearth" : "Back to the last lamp", NULL, PICK_RETURN, 0);
    entry("Options", NULL, PICK_OPTIONS, 0);
    entry("Keys", NULL, PICK_KEYS, 0);
    entry("Leave for today", NULL, PICK_LEAVE, 0);
  }
  chosen = num_min(chosen, entry_count - 1);
  while ((key = menu_key()) != 0){
    if (key == DO_UP) menu_move(-1);
    if (key == DO_DOWN) menu_move(1);
    if (key == DO_BACK) next = SCREEN_PLAY;
    struct Entry* e = &entries[chosen];
    if (e->id == PICK_HALL && (key == DO_LEFT || key == DO_RIGHT || key == DO_PICK)){
      crucible_other_hall(key == DO_LEFT ? -1 : 1);
      sound_play(SFX_MENU_MOVE, 130, 256);
      continue;
    }
    if ((e->id == PICK_KEEP || e->id == PICK_FETCH) && (key == DO_LEFT || key == DO_RIGHT)){
      crucible_shelf = (crucible_shelf + (key == DO_LEFT ? SHELVES - 1 : 1)) % SHELVES;
      sound_play(SFX_MENU_MOVE, 130, 256);
      break;
    }
    if (key != DO_PICK) continue;
    if (e->off){
      sound_play(SFX_NO, 180, 256);
      continue;
    }
    sound_play(e->id == PICK_HEAT || e->id == PICK_FLAME || e->id == PICK_RING || e->id == PICK_TOLD ? SFX_BUY : SFX_MENU_PICK, 200, 256);
    came_from = screen;
    if (e->id == PICK_BACK) next = SCREEN_PLAY;
    else if (e->id == PICK_HEAT){
      saved.embers -= save_price_heat();
      saved.heat++;
    } else if (e->id == PICK_FLAME){
      saved.embers -= save_price_flame();
      saved.spare[0]++;
      saved.most += FLAME_STEP;
      play.flame = game_most();
    } else if (e->id == PICK_RING){
      saved.embers -= save_price_ring();
      saved.ring++;
    } else if (e->id == PICK_TOLD){
      saved.embers -= PRICE_TOLD;
      newest = hidden_next();
      saved.told[play.stratum] |= told_bit(newest);
      next = SCREEN_MAP;
    } else if (e->id == PICK_TAGS) next = SCREEN_TAGS;
    else if (e->id == PICK_KIT) next = SCREEN_KIT;
    else if (e->id == PICK_SAID) next = SCREEN_SAID;
    else if (e->id == PICK_WAGERS) next = SCREEN_WAGERS;
    else if (e->id == PICK_NOTES) next = SCREEN_NOTES;
    else if (e->id == PICK_KEEP || e->id == PICK_FETCH){
      if (e->id == PICK_KEEP) crucible_keep();
      else crucible_fetch();
      next = SCREEN_PLAY;
    } else if (e->id == PICK_TRAVEL) next = SCREEN_TRAVEL;
    else if (e->id == PICK_OPTIONS) next = SCREEN_OPTIONS;
    else if (e->id == PICK_KEYS) next = SCREEN_KEYS;
    else if (e->id == PICK_HEAL) game_start(play.stratum, saved.rest);
    else if (e->id == PICK_LEAVE) game_leave();
    else if (e->id == PICK_RETURN) game_return();
    else if (e->id == PICK_ANEW){
      rival_begin(rival_on, rival_row);
      game_start(rival_on, -1);
    }
    if (e->id == PICK_HEAL || e->id == PICK_LEAVE || e->id == PICK_RETURN || e->id == PICK_ANEW) next = SCREEN_PLAY;
    break;
  }
  if (screen == SCREEN_LAMP) game_save();
  /* Another hall is behind it: the crucible is set up anew. */
  if (next == SCREEN_PLAY && crucible_moved()){
    crucible_carry();
    game_start(STRATUM_CRUCIBLE, -1);
  }
  frame("frame-panel", 0);
  if (!game_plate("frame-panel")) hud_veil(14, 12, 52, 36);
  hud_text_center(15, INK_GOLD, screen == SCREEN_LAMP ? "By the light" : "A moment's rest");
  menu_draw(20, 20, 40, 9);
  char* tells = sleeps > 0 ? NULL : entry_tells(entries[chosen].id, screen);
  if (tells) hud_wrap(20, 39, 40, INK_DIM, tells, 1, 999);
  if (screen == SCREEN_LAMP) hud_text_center(17, INK_FIRE, word_with("# embers", saved.embers));
  if (!crucible_on) belt_show(entries[chosen].id == PICK_FLAME ? game_most_with(FLAME_STEP) : 0, entries[chosen].id == PICK_HEAT ? flame_power_at(saved.hue, saved.heat + 1) : 0);
  return next;
}

/* ---- The deep shaft ---- */

#define PICK_RESUME 20
#define PICK_DOWN 21
#define PICK_AGAIN 22
#define PICK_PACK 37

static int wager_at;                 /* what is looked at on the board of the wagers: a hook, or from WAGERS on a place at the
                                        hearth */
static int shaft;                    /* the one that is offered */
static int waits;                    /* the floor of a run that was left */
static int gives_up;                 /* the entry that was picked once, and would be the end of that run; or 0 */
static int above;                    /* how many floors he wants to leave out, see deep_begin */

/* How many things he takes along; and whether a place for one more is empty that he has something for. */
static int packs(void){
  int n = 0;
  for (int i = 0; i < TAKES; i++) n += wager_takes(i) != 0;
  return n;
}

/* The same for that place. */
static int packs_more(void){
  for (int i = 0; i < TAKES; i++) if (wager_open(i) && !wager_takes(i) && deep_next(i, -1, -1) >= 0) return 1;
  return 0;
}

/* What comes of choosing something on that page. */
static char* shaft_tells(int id){
  if (gives_up) return word_with("The run that waits on floor # would be over. Enter once more, if you want that.", waits);
  if (id == PICK_RESUME) return "Everything is there as you left it.";
  if (id == PICK_DOWN) return "Left and right: another one. The same name is always the same shaft.";
  if (id == PICK_AGAIN) return "The same shaft as on your deepest run.";
  if (id == PICK_ABOVE) return above ? word_with("Below a great one that you have passed. You choose # things there first.", deep_racks(above)) : "From the top. You have been further down: you may begin there.";
  if (id == PICK_PACK) return packs() ? wager_kit("You start each run with ") : "Nothing yet. Every four wagers that are won give you one thing for the start of each run.";
  if (id == PICK_WAGERS) return "What the Stokers say no fire can do, and what you get for doing it.";
  return "";
}

/* The deep shaft from the title: go on, a new one, or the best one again. */
static int shaft_frame(int ticks){
  static char again[40];
  int next = SCREEN_SHAFT;
  int key;
  if (age <= ticks){
    waits = deep_waits();
    if (came_from != SCREEN_SHAFT) shaft = deep_any();    /* back from the wagers it is the one that was chosen */
    if (above >= saved.deepest) above = 0;                 /* it may be another story now */
    gives_up = 0;
  }
  int n = 0;
  for (char* s = "Again: "; *s; s++) again[n++] = *s;
  for (char* s = deep_name(saved.best); *s; s++) again[n++] = *s;
  again[n] = 0;
  menu_clear();
  if (waits) entry("Go on down", word_with("from floor #", waits), PICK_RESUME, 0);
  entry(deep_name(shaft), "< >", PICK_DOWN, 0);
  if (saved.deepest) entry(again, word_with("floor #", saved.deepest), PICK_AGAIN, 0);
  if (above || deep_above(0)) entry("Where you begin", word_with("< floor # >", above + 1), PICK_ABOVE, 0);
  entry("What you take along", packs_more() ? (age & 32 ? "one more!" : "") : packs() ? word_with("# of 5", packs()) : "nothing yet", PICK_PACK, 0);
  entry("The shift's wagers", word_with("# of 24 won", wager_paid()), PICK_WAGERS, 0);
  entry("Back", NULL, PICK_BACK, 0);
  chosen = num_min(chosen, entry_count - 1);
  while ((key = menu_key()) != 0){
    int id = entries[chosen].id;
    if (key == DO_UP) menu_move(-1);
    if (key == DO_DOWN) menu_move(1);
    if ((key == DO_LEFT || key == DO_RIGHT) && id == PICK_DOWN){
      shaft = deep_any();
      sound_play(SFX_MENU_MOVE, 130, 256);
    }
    if (key == DO_BACK) next = SCREEN_TITLE;
    if (key == DO_PICK) id = entries[chosen].id;           /* a click chooses as well */
    if (id == PICK_ABOVE && (key == DO_LEFT || key == DO_RIGHT || key == DO_PICK)){
      above = deep_above(above);
      sound_play(SFX_MENU_MOVE, 130, 256);
      break;                         /* the list says so in the next picture */
    }
    if (key != DO_PICK) continue;
    if (waits && gives_up != id && (id == PICK_DOWN || id == PICK_AGAIN)){
      gives_up = id;
      sound_play(SFX_NO, 120, 330);
      continue;
    }
    sound_play(SFX_MENU_PICK, 200, 256);
    came_from = SCREEN_SHAFT;
    if (id == PICK_BACK) next = SCREEN_TITLE;
    else if (id == PICK_WAGERS || id == PICK_PACK){
      if ((id == PICK_PACK) != (wager_at >= WAGERS)) wager_at = id == PICK_PACK ? WAGERS : 0;
      next = SCREEN_WAGERS;
    } else {
      if (id != PICK_RESUME || !deep_resume()) deep_begin(id == PICK_AGAIN ? saved.best : shaft, above);
      game_start(deep_stratum(), -1);
    }
    break;
  }
  frame("frame-panel", 0);
  if (!game_plate("frame-panel")) hud_veil(14, 12, 52, 36);
  hud_text_center(15, INK_GOLD, "The deep shaft");
  hud_wrap(20, 18, 40, INK_TEXT, "There is no bottom. The air eats your flame. Go up in time to keep the embers.", 1, 999);
  menu_draw(20, 24, 40, 7);
  if (gives_up != entries[chosen].id) gives_up = 0;
  if (sleeps <= 0) hud_wrap(20, 39, 40, gives_up ? INK_BAD : INK_DIM, shaft_tells(entries[chosen].id), 1, 999);
  return next;
}

/* Three tags on their hooks; the middle of each, cells. */
static short offer_x[OFFERS] = {88, 160, 232};
#define OFFER_Y 84
/* What else can be chosen there: a way down, or back to where they hung; other tags; and to go home. */
#define GO_ON 3                      /* + number of the way */
#define GET_OTHERS 5
#define GO_HOME 6
/* Between the rules of its frame (tools/boards.py): */
#define TELLS_ROW 30                 /* what is said of the one that is chosen, */
#define DOES_ROW 36                  /* and what comes of picking it; */
#define WAYS_ROW 39                  /* the ways; */
#define FOOT_ROW 44                  /* and the rest */
#define FOOTER_Y 226                 /* cells: what is below the belt */
#define DEAF_SHOWN 40                /* ticks, see landing_deaf */
static int landing_ways;             /* how many ways there are */
static int landing_took;             /* how many tags have been taken */
static int landing_sure;             /* what was picked once and has to be picked again, or -1 */
static int landing_hook;             /* the hook that was chosen last */
static int landing_deaf;             /* ticks for which the line about Enter is lit, because another key was tried */

/* How many still hang there. */
static int landing_left(void){
  int n = 0;
  for (int i = 0; i < OFFERS; i++) n += offers[i].code >= 0;
  return n;
}

/* Is this one of the things that can be chosen now? */
static int landing_has(int i){
  if (i < 0 || i > GO_HOME) return 0;
  if (i < OFFERS) return offers[i].code >= 0;
  if (i < GET_OTHERS) return i - GO_ON < landing_ways;
  if (i == GET_OTHERS) return !landing_took && landing_left();
  return deep_landing == LANDING_LIFT;
}

/* Where a key leads from there. The hooks, the ways below them and what stands at the foot are in one row for it; from the
 * hooks one also gets straight down, and back up to the one that he was at, and from the end of the foot straight up. */
static void landing_move(int key){
  int step = key == DO_LEFT || key == DO_UP ? -1 : 1;
  int i = chosen + step;
  if (chosen < OFFERS && key == DO_UP) return;
  if (chosen < OFFERS && key == DO_DOWN) i = GO_ON;
  if (chosen == GO_ON && key == DO_UP && landing_has(landing_hook)) i = landing_hook;
  if (chosen == GO_HOME && key == DO_UP) i = GO_ON + landing_ways - 1;
  while (i >= 0 && i <= GO_HOME && !landing_has(i)) i += step;
  if (!landing_has(i)) return;
  chosen = i;
  sound_play(SFX_MENU_MOVE, 130, 256);
}

/* Take the one that is chosen: the first is free. */
static void landing_take(void){
  int price = landing_took ? deep_price_more() : 0;
  if (saved.embers < price){
    sound_play(SFX_NO, 180, 256);
    return;
  }
  saved.embers -= price;
  if (landing_took) deep_bought();
  deep_take(chosen);
  if (!landing_took && deep_next_rack()){
    chosen = 1;
    sound_play(SFX_CLANG, 200, 300);
    wager_heard(0);
    return;
  }
  /* What the others would do is another thing now. */
  for (int i = 0; i < OFFERS; i++) if (offers[i].code >= 0) deep_describe(&offers[i], offers[i].code);
  landing_took++;
  wager_hooks(landing_took);
  chosen = GO_ON;
  /* The first comes off its hook; one more is bought, as everything else is. */
  if (price) sound_play(SFX_BUY, 200, 256);
  else sound_play(SFX_CLANG, 200, 300);
  sound_sting(STING_FOUND);
  /* A wager that this has won is heard with it, in the same picture: a sting asked for twice in one picture begins
   * once, where one in the next would begin again. */
  wager_heard(0);
}

/* What is chosen has been picked. Returns the screen that comes next. */
static int landing_pick(void){
  int left = landing_left();
  if (chosen < OFFERS){
    if (!landing_has(chosen)) return SCREEN_LANDING;
    landing_take();
    /* Where there is nothing more to decide one is back at once; but nobody goes down without having said so. */
    if (chosen != GO_ON || deep_landing == LANDING_LIFT || (landing_left() && saved.embers >= deep_price_more())) return SCREEN_LANDING;
  } else if (chosen == GET_OTHERS){
    if (saved.embers < deep_price()) sound_play(SFX_NO, 180, 256);
    else {
      saved.embers -= deep_price();
      descent.others++;
      deep_offer(1);
      chosen = 1;
      sound_play(SFX_BUY, 200, 256);
    }
    return SCREEN_LANDING;
  } else if (landing_sure != chosen && (chosen == GO_HOME || (left && !landing_took))){
    /* Home for good, or on without a tag that costs nothing: not by accident. */
    landing_sure = chosen;
    sound_play(SFX_NO, 120, 330);
    return SCREEN_LANDING;
  }
  sound_play(SFX_MENU_PICK, 200, 256);
  if (chosen == GO_HOME){
    descent.home = 1;
    wager_home();
    screen_open(SCREEN_LEDGER);
    return SCREEN_LEDGER;
  }
  int down = deep_landing == LANDING_LIFT;
  deep_go(chosen - GO_ON);
  if (down) game_start(deep_stratum(), -1);
  return SCREEN_PLAY;
}

/* Something that can be chosen, in words, beside a mark if it is. */
static void landing_line(int i, int col, int row, int cols, int ink, char* s){
  int on = i == chosen;
  if (on) hud_text(col - 2, row, INK_FIRE, ">");
  hud_text(col, row, on ? (age & 16 ? INK_GOLD : INK_FIRE) : ink, s);
  if (!spot(i, col - 2, row, cols, 2) || on) return;
  chosen = i;
  sound_play(SFX_MENU_MOVE, 130, 256);
}

/* At the foot of the picture, below the belt, how it stands with the shift's wagers: those that were won just now, by turns, or the one
 * that this run is nearest to. */
#define NEWS_READ 180                /* ticks for each */
static void landing_wager(void){
  char* news = wager_news(age / NEWS_READ);
  if (news) hud_text(4, 57, age & 16 ? INK_GOLD : INK_FIRE, news);
  int i = news ? -1 : wager_picked() >= 0 ? wager_picked() : wager_nearest();
  if (i < 0) return;
  int col = 4 + hud_length(word_tally[i]);
  hud_text(4, 57, INK_DIM, word_tally[i]);
  hud_text(col, 57, INK_DIM, ":");
  hud_text(col + 2, 57, INK_DIM, wager_text(i));
  col += 3 + hud_length(wager_text(i));
  char* now = word_with("#/", num_max(wager_now(i), 0));
  hud_text(col, 57, INK_TEXT, now);
  hud_text(col + hud_length(now), 57, INK_TEXT, word_with("#", wager_goal(i)));
}

/* A landing of the deep shaft: one of the tags that hang there can be taken, and others for embers; two ways lead on
 * down, and one can also go up again. A place on a floor where tags hang is the same without those. */
static int landing_frame(int ticks){
  int key;
  int down = deep_landing == LANDING_LIFT;
  if (age <= ticks){
    deep_offer(0);
    landing_ways = down ? deep_ways() : 1;
    chosen = 1;
    landing_took = 0;
    landing_sure = -1;
    landing_deaf = 0;
    if (down) deep_leave();
  }
  if (landing_deaf > 0) landing_deaf -= ticks;
  while ((key = menu_key()) != 0){
    if (key >= DO_UP && key <= DO_RIGHT) landing_move(key);
    if (key == DO_BACK && menu_raw == KEY_BACKSPACE && down && !landing_took){
      deep_leave();
      sound_play(SFX_MENU_PICK, 200, 256);
      game_leave();
      return SCREEN_LANDING;
    }
    if (key != DO_PICK) continue;
    /* Whoever comes in here with a finger on the fire, or goes on spitting because he believes that he is out again, shall
     * not buy anything with that, nor go down. */
    if (!clicked && menu_raw != KEY_ENTER && menu_raw != 'e'){
      landing_deaf = DEAF_SHOWN;
      continue;
    }
    int next = landing_pick();
    if (next != SCREEN_LANDING) return next;
  }
  if (landing_sure != chosen) landing_sure = -1;
  if (chosen < OFFERS) landing_hook = chosen;
  wager_heard(ticks);
  frame("frame-landing", 0);
  if (!game_plate("frame-landing")) hud_veil(8, 9, 64, 38);
  /* One more tag can be bought. */
  int price = deep_price_more();
  int more = landing_took && landing_left() && saved.embers >= price;
  hud_text(12, 11, INK_GOLD, down ? deep_name(descent.shaft) : "Somebody left these here");
  if (down) hud_text(12 + hud_length(deep_name(descent.shaft)), 11, INK_GOLD, word_with(", below floor #", deep_floor));
  hud_text_right(68, 11, INK_FIRE, word_with("# embers", saved.embers));
  for (int i = 0; i < OFFERS; i++){
    struct Offer* o = &offers[i];
    if (o->code < 0) continue;
    int x = offer_x[i];
    int swing = i == chosen ? num_sin(age * 12) >> 10 : 0;
    if (hud_find(o->icon)) hud_icon(i, hud_find(o->icon), x * 2 - ICON_W / 2 + swing, OFFER_Y * 2 - ICON_W / 2);
    int n = hud_length(o->name);
    hud_text(x / 4 - n / 2, OFFER_Y / 4 + 6, i == chosen ? INK_FIRE : landing_took && !more ? INK_DARK : INK_DIM, o->name);
    if (spot(i, x / 4 - 8, OFFER_Y / 4 - 5, 16, 14) && chosen != i){
      chosen = i;
      sound_play(SFX_MENU_MOVE, 130, 256);
    }
  }
  char* does = "Enter: take it";
  int poor = 0;
  if (chosen < OFFERS && landing_has(chosen)){
    int lines = hud_wrap(12, TELLS_ROW, 56, INK_TEXT, offers[chosen].text, 1, 999);
    if (offers[chosen].cost) hud_text(12, TELLS_ROW + lines++ * 2, INK_DIM, word_with("# flame", offers[chosen].cost));
    if (offers[chosen].price) hud_text(12, TELLS_ROW + lines * 2, INK_BAD, offers[chosen].price);
    if (landing_took) does = price ? word_with("Enter: take it too, for # embers", price) : "Enter: take it too, for nothing";
    else if (descent.racks > 1) does = descent.racks == 2 ? "Enter: take it. One more rack comes down after it" : word_with("Enter: take it. # more racks come down after it", descent.racks - 1);
    else if (!price) does = "Enter: take it. A second one is yours, too";
    poor = landing_took && saved.embers < price;
  } else if (chosen >= GO_ON && chosen < GET_OTHERS){
    int danger = deep_danger(ways[chosen - GO_ON].mood) + 2 * ways[chosen - GO_ON].boss;
    if (down) hud_text(12, TELLS_ROW, danger > 2 ? INK_BAD : danger > 1 ? INK_FIRE : INK_TEXT, deep_way_tells(chosen - GO_ON));
    if (down) hud_text(12, TELLS_ROW + 2, INK_GOLD, deep_way_pays(chosen - GO_ON));
    does = landing_sure == chosen ? "Enter once more, if none of the tags is any good"
         : more ? price ? word_with("Enter: that way. Up: one more tag, for # embers", price) : "Enter: that way. Up: one more tag, for nothing"
         : down ? "Enter: down that way" : "Enter: go on";
  } else if (chosen == GET_OTHERS){
    hud_text(12, TELLS_ROW, INK_TEXT, "Others, for these. It costs more every time.");
    does = word_with("Enter: send for them, for # embers", deep_price());
    poor = saved.embers < deep_price();
  } else if (chosen == GO_HOME){
    hud_text(12, TELLS_ROW, INK_TEXT, "Enough of it. The embers are for the story.");
    does = landing_sure == chosen ? "Enter once more: up, and this run is over" : "Enter: go home";
  }
  hud_text_center(DOES_ROW, poor ? INK_DARK : landing_sure >= 0 || landing_deaf > 0 ? INK_FIRE : INK_DIM, does);
  for (int i = 0; i < landing_ways; i++) landing_line(GO_ON + i, 14, WAYS_ROW + i * 2, 56, INK_TEXT, down ? deep_way(i) : "Back to where they hung");
  if (landing_has(GET_OTHERS)) landing_line(GET_OTHERS, 14, FOOT_ROW, 28, saved.embers < deep_price() ? INK_DARK : INK_DIM, word_with("Other tags, # embers", deep_price()));
  if (landing_has(GO_HOME)) landing_line(GO_HOME, 48, FOOT_ROW, 22, INK_DIM, word_with("Home, # embers", saved.embers));
  int hangs = chosen < OFFERS && landing_has(chosen);
  belt_show(hangs ? offers[chosen].most : 0, hangs ? offers[chosen].harm : 0);
  /* Whatever goes on behind the words below it, an eighth of its light is enough. */
  for (int i = 0; i < 3; i++) scene_shade(8, FOOTER_Y, SCREEN_W - 16, SCREEN_H - FOOTER_Y);
  landing_wager();
  if (down && !landing_took) hud_text_right(76, 57, INK_TEXT, "Backspace: stop for now");
  return SCREEN_LANDING;
}

static char* take_next(void);

/* The end of a run in the deep shaft: how far it went, above the list of what can come now. */
#define LEDGER_ROW 38
static int ledger_frame(int ticks){
  int next = SCREEN_LEDGER;
  int key;
  menu_clear();
  entry("The same shaft again", NULL, PICK_AGAIN, 0);
  entry("Another one", NULL, PICK_DOWN, 0);
  if (wager_open(0)) entry("What you take along", NULL, PICK_WAGERS, 0);
  entry("Enough", NULL, PICK_LEAVE, 0);
  while ((key = menu_key()) != 0){
    if (key == DO_UP) menu_move(-1);
    if (key == DO_DOWN) menu_move(1);
    if (key != DO_PICK) continue;
    int id = entries[chosen].id;
    int again = descent.shaft;
    int left_out = descent.above;
    sound_play(SFX_MENU_PICK, 200, 256);
    if (id == PICK_WAGERS){
      came_from = SCREEN_LEDGER;
      wager_at = WAGERS;
      return SCREEN_WAGERS;
    }
    deep_end(1);
    if (id == PICK_LEAVE) game_leave();
    else {
      deep_begin(id == PICK_AGAIN ? again : deep_any(), left_out);
      game_start(deep_stratum(), -1);
    }
    return SCREEN_LEDGER;
  }
  frame("frame-panel", 0);
  if (!game_plate("frame-panel")) hud_veil(14, 12, 52, 36);
  if (game_leaves()) return next;    /* what there is to tell is already that of the next run */
  wager_heard(ticks);
  hud_text_center(15, INK_GOLD, deep_name(descent.shaft));
  hud_text(20, 18, INK_DIM, descent.home ? "Wick came up again from" : "The fire went out on");
  hud_text_right(60, 18, INK_FIRE, word_with("floor #", deep_floor));
  hud_text(20, 20, INK_DIM, "It burned for");
  hud_text_right(60, 20, INK_TEXT, word_clock(saved.ticks));
  hud_text(20, 22, INK_DIM, "Foes");
  hud_text_right(60, 22, INK_TEXT, word_with("#", saved.kills));
  int row = 24;
  if (descent.bosses){
    hud_text(20, row, INK_DIM, "Great ones");
    hud_text_right(60, row, INK_TEXT, word_with("#", descent.bosses));
    row += 2;
  }
  if (descent.home){
    hud_text(20, row, INK_DIM, "Embers for the story");
    hud_text_right(60, row, INK_FIRE, word_with("#", saved.embers));
    row += 2;
  }
  if (deep_floor > saved.deepest && age & 16) hud_text_center(row, INK_GOLD, "Nobody ever came so far.");
  row += 3;
  if (descent.won){
    hud_text(20, row, INK_DIM, "Paid:");
    row += 2 * hud_wrap(26, row, 34, INK_GOLD, wager_names(descent.won), 1, 999);
  }
  /* What the next run begins with, or what the next few wagers are good for, as long as there is room above the list. */
  char* kit = wager_kit("With you next time: ");
  if (kit && row + 2 * hud_wrap(0, 0, 40, 0, kit, 0, 0) <= LEDGER_ROW) row += 2 * hud_wrap(20, row, 40, INK_TEXT, kit, 1, 999);
  if (descent.won && row + 2 <= LEDGER_ROW) hud_text(20, row, INK_DIM, take_next());
  menu_draw(24, LEDGER_ROW, 32, 4);
  belt_show(0, 0);                   /* it is the last time that he has it all */
  return next;
}

/* ---- The great ones ---- */

/* From the title: which of the great ones to fight again. After such a fight: how it
 * went, and whether to try once more. */
static int rivals_frame(int ticks){
  int next = SCREEN_RIVALS;
  int key;
  menu_clear();
  if (rival_known(0)) entry("All seven, one after the other", rival_best(0) ? word_clock(rival_best(0)) : NULL, PICK_ROW, 0);
  for (int s = 1; s <= STRATUM_LAST; s++)
    if (rival_known(s)) entry(rival_on == s && !rival_row ? "Once more" : word_boss[s], word_clock(rival_best(s)), PICK_RIVAL + s, 0);
  entry(rival_on ? "Enough" : "Back", NULL, PICK_BACK, 0);
  if (age <= ticks && rival_on)
    for (int i = 0; i < entry_count; i++) if (entries[i].id == (rival_row ? PICK_ROW : PICK_RIVAL + rival_on)) chosen = i;
  while ((key = menu_key()) != 0){
    if (key == DO_UP) menu_move(-1);
    if (key == DO_DOWN) menu_move(1);
    if (key != DO_PICK && key != DO_BACK) continue;
    int id = key == DO_BACK ? PICK_BACK : entries[chosen].id;
    sound_play(SFX_MENU_PICK, 200, 256);
    if (id != PICK_BACK){
      rival_begin(id - PICK_RIVAL, id == PICK_ROW);
      game_start(rival_on, -1);
    } else if (rival_on) game_leave();
    else next = SCREEN_TITLE;
    break;
  }
  frame("frame-panel", 0);
  if (!game_plate("frame-panel")) hud_veil(14, 12, 52, 36);
  if (game_leaves()) return next;    /* as in the ledger */
  if (!rival_on){
    hud_text_center(15, INK_GOLD, "The great ones");
    hud_wrap(20, 18, 40, INK_TEXT, "Each waits in its hall as it did when you first came there. You have what you had then, and the tags you wear now.", 1, 999);
  } else {
    hud_text_center(15, INK_GOLD, rival_row ? "All seven" : word_boss[rival_on]);
    hud_text(20, 18, INK_DIM, rival_over == RIVAL_WON ? "Beaten in" : rival_row ? "Your fire went out before" : "Your fire went out after");
    hud_text_right(60, 18, INK_FIRE, rival_row && rival_over != RIVAL_WON ? word_boss[rival_on] : word_clock(rival_time()));
    if (rival_first && age & 16) hud_text_center(21, INK_GOLD, "It never took you less.");
  }
  menu_draw(20, 27, 40, 9);
  return next;
}

/* ---- Tags ---- */

/* The board (frame-hearth) has hooks for all tags, 8 in a row, and the ring
 * around the hearth has places for those that are worn. There are not enough
 * sprites for all of them: only the row that is looked at and the ring have
 * sharp ones, the others are painted half as large into a plate. */
#define HOOKS 8                      /* in a row */
#define HOOK_X(i) (34 + (i) % HOOKS * 36)                  /* cells: the middle of a tag */
#define HOOK_Y(i) (24 + (i) / HOOKS * 28)
#define HOOKS_Y 14                   /* the upper edge of the plate with the small ones */
#define RING_PLACES 6
static short ring_x[RING_PLACES] = {76, 110, 110, 76, 42, 42};
static short ring_y[RING_PLACES] = {128, 148, 188, 208, 188, 148};

static int tag_at;                   /* what is looked at: a hook, or from TALLIES_ALL on a place of the ring */
static int tag_hook;                 /* the last hook that was */

/* Paint those of these tags (a bit each) that hang on the board outside of a row. */
static void paint_hooks(int row, int tags){
  for (int i = 0; i < TALLIES_ALL; i++)
    if (i / HOOKS != row && tags >> i & 1) board_icon(game_tally_icon(i), HOOK_X(i) - SMALL_W / 2 - BOARD_X, HOOK_Y(i) - SMALL_W / 2 - HOOKS_Y, 0);
}

/* The tags on the ring, a bit each. In the deep shaft all work at once, more than it has places for: there they stay on
 * their hooks, where each can be seen. */
static int on_ring(void){ return deep_floor ? 0 : saved.worn; }

/* How many that are. */
static int tag_count(void){
  int n = 0;
  for (int i = 0; i < TALLIES_ALL; i++) n += on_ring() >> i & 1;
  return n;
}

/* The tag at a hook, or on a place of the ring; -1 if there is none. */
static int tag_there(int at){
  if (at < TALLIES_ALL) return at;
  at -= TALLIES_ALL;
  for (int i = 0; i < TALLIES_ALL; i++) if (on_ring() >> i & 1 && at-- == 0) return i;
  return -1;
}

/* Where a key leads from there: along a row of hooks, from row to row, and below the last of them to the ring, if there
 * is anything on it. */
static int tag_step(int at, int key){
  int worn = tag_count();
  if (at >= TALLIES_ALL){
    if (key == DO_UP) return TALLIES_ALL - HOOKS + tag_hook % HOOKS;
    if (key == DO_DOWN) return tag_hook % HOOKS;
    if (key == DO_LEFT) return at > TALLIES_ALL ? at - 1 : TALLIES_ALL + worn - 1;
    if (key == DO_RIGHT) return at < TALLIES_ALL + worn - 1 ? at + 1 : TALLIES_ALL;
    return at;
  }
  if (key == DO_UP) return at >= HOOKS ? at - HOOKS : worn ? TALLIES_ALL : at + TALLIES_ALL - HOOKS;
  if (key == DO_DOWN) return at < TALLIES_ALL - HOOKS ? at + HOOKS : worn ? TALLIES_ALL : at % HOOKS;
  if (key == DO_LEFT) return at % HOOKS ? at - 1 : at + HOOKS - 1;
  if (key == DO_RIGHT) return at % HOOKS < HOOKS - 1 ? at + 1 : at - HOOKS + 1;
  return at;
}

/* The stratum in which a tag is found: how many there are up to its end. */
static char tags_until[8] = {0, 4, 7, 10, 14, 18, 21, 24};
static int stratum_of_tag(int tag){
  int s = 1;
  while (s < STRATUM_LAST && tag >= tags_until[s]) s++;
  return s;
}

/* How many of the tags of a stratum have been found, for whoever wonders where to look again. */
static char* tags_told(int stratum){
  static char told[8][12];
  int found = 0;
  for (int i = tags_until[stratum - 1]; i < tags_until[stratum]; i++) found += saved.tallies >> i & 1;
  char* s = told[stratum];
  char* words = "0 of 0 tags";
  for (int i = 0; i < 12; i++) s[i] = words[i];
  s[0] += found;
  s[5] += tags_until[stratum] - tags_until[stratum - 1];
  return s;
}

/* Show a tag with its middle at a place of the picture, in cells. */
static void tag_icon(int place, int tag, int x, int y){
  hud_icon(place, game_tally_icon(tag), x * 2 - ICON_W / 2, y * 2 - ICON_W / 2);
}

/* Show the board with these tags on it: those of the row that is looked at have sprites. */
static void show_hooks(int tags){
  int row = tag_hook / HOOKS;
  if (board_wants(tags, BOARD_TAGS + row)) paint_hooks(row, tags);
  board_lay(HOOKS_Y, BOARD_H);
  for (int i = row * HOOKS; i < (row + 1) * HOOKS; i++) if (tags >> i & 1) tag_icon(i % HOOKS, i, HOOK_X(i), HOOK_Y(i));
}

/* The board and the ring: which tags there are, what they do, and at a lamp which are
 * worn. */
static int tags_frame(int ticks){
  int next = SCREEN_TAGS;
  int key;
  int at = tag_at;
  int lamp = came_from == SCREEN_LAMP;
  if (tag_there(at) < 0) at = 0;
  while ((key = menu_key()) != 0){
    int was = at;
    at = tag_step(at, key);
    if (was != at) sound_play(SFX_MENU_MOVE, 130, 256);
    if (key == DO_BACK) next = came_from == SCREEN_TITLE ? SCREEN_PLAY : came_from;
    if (clicked && key == DO_PICK) at = over_before;
    int tag = tag_there(at);
    if (key == DO_PICK && tag >= 0 && saved.tallies >> tag & 1){
      if (!lamp || (!(saved.worn >> tag & 1) && tag_count() >= saved.ring)) sound_play(SFX_NO, 180, 256);
      else {
        saved.worn ^= 1 << tag;
        sound_play(SFX_CLANG, 90, 420);
        play.flame = num_min(play.flame, game_most());
        at = tag;                    /* off the ring, and the look goes with it to its hook */
      }
    }
  }
  for (int i = 0; i < TALLIES_ALL; i++){
    if (spot(i, HOOK_X(i) / 4 - 4, HOOK_Y(i) / 4 - 3, 9, 7) && at != i){
      at = i;
      sound_play(SFX_MENU_MOVE, 130, 256);
    }
  }
  for (int i = 0; i < num_min(tag_count(), RING_PLACES); i++){
    if (spot(TALLIES_ALL + i, (ring_x[i] - 10) >> 2, (ring_y[i] - 10) >> 2, 5, 5) && at != TALLIES_ALL + i){
      at = TALLIES_ALL + i;
      sound_play(SFX_MENU_MOVE, 130, 256);
    }
  }
  tag_at = at;
  if (at < TALLIES_ALL) tag_hook = at;
  frame("frame-hearth", 0);
  if (!game_plate("frame-hearth")) hud_veil(4, 4, 72, 50);
  show_hooks(saved.tallies & ~on_ring());
  int n = 0;
  for (int i = 0; i < TALLIES_ALL && n < RING_PLACES; i++){
    if (!(on_ring() >> i & 1)) continue;
    tag_icon(HOOKS + n, i, ring_x[n], ring_y[n]);
    n++;
  }
  /* Places in the ring that are still to be paid for, or that nobody needs. */
  for (int i = deep_floor ? 0 : saved.ring; i < RING_PLACES; i++) hud_veil((ring_x[i] - 10) >> 2, (ring_y[i] - 10) >> 2, 5, 5);
  if (at < TALLIES_ALL) hud_icon(15, hud_find("pointer"), HOOK_X(at) * 2 - 15, HOOK_Y(at) * 2 - 15);
  else hud_icon(15, hud_find("pointer"), ring_x[at - TALLIES_ALL] * 2 - 15, ring_y[at - TALLIES_ALL] * 2 - 15);
  hud_text_center(24, INK_GOLD, "The Stokers' tags");
  at = tag_there(at);
  if (saved.tallies >> at & 1){
    int worn = saved.worn >> at & 1;
    tag_icon(14, at, 162, 140);
    hud_text(47, 34, INK_GOLD, word_tally[at]);
    int lines = hud_wrap(40, 39, 32, INK_TEXT, word_tally_trade[at], 1, 999);
    hud_wrap(40, 40 + lines * 2, 32, INK_FIRE, word_tally_does[at], 1, 999);
    hud_text(40, 50, INK_DIM, deep_floor ? "Here all of them work at once." : !lamp ? worn ? "At a lamp you can take it off." : "At a lamp you can wear it." : worn ? "Enter: take it off" : tag_count() < saved.ring ? "Enter: wear it" : "The ring is full: take one off.");
  } else {
    hud_text(40, 33, INK_DIM, "An empty hook.");
    hud_text(40, 38, INK_DIM, deep_floor ? "Here tags hang on the landings." : "Somebody worked in");
    if (!deep_floor) hud_text(40, 40, INK_TEXT, word_stratum[stratum_of_tag(at)]);
  }
  return next;
}

/* ---- The shift's wagers ---- */

/* What there is to be had for every fourth, in full. */
static char* take_text[6] = {
  "A salt to take along, from the first floor on.", "A special to take along.", "A gift to take along.", "A tag to take along.",
  "A second tag to take along.", "Gold, from the nose to the tip of the tail."
};

/* What the next few of them are good for, in a line of words. */
static char* take_next(void){
  static char line[64];
  int paid = wager_paid();
  int place = paid / WAGER_EVERY;
  int n = 0;
  if (place > TAKE_GOLD) return "All of them have paid.";
  for (char* s = word_with("# more, for ", (place + 1) * WAGER_EVERY - paid); *s; s++) line[n++] = *s;
  for (char* s = wager_gives(place); *s; s++) line[n++] = *s;
  for (char* s = place == TAKE_GOLD ? " all over" : " to take along"; *s; s++) line[n++] = *s;
  line[n] = 0;
  return line;
}

/* The board with a hook for every Stoker, on which hang the tags of those who had to pay, and around the hearth what the
 * shift gives Wick to take along: something new at a place comes with a key. During a run it is for the next one. */
static int wagers_frame(int ticks){
  int next = SCREEN_WAGERS;
  int key;
  int at = wager_at;
  while ((key = menu_key()) != 0){
    int was = at;
    if (at >= WAGERS){
      int place = at - WAGERS;
      if (key == DO_UP) at = WAGERS - HOOKS + tag_hook % HOOKS;
      if (key == DO_LEFT) at = WAGERS + (place + RING_PLACES - 1) % RING_PLACES;
      if (key == DO_RIGHT) at = WAGERS + (place + 1) % RING_PLACES;
    } else if (key == DO_DOWN) at = at + HOOKS < WAGERS ? at + HOOKS : WAGERS;
    else if (key != DO_UP || at >= HOOKS) at = tag_step(at, key);
    if (was != at) sound_play(SFX_MENU_MOVE, 130, 256);
    if (key == DO_BACK) next = came_from;
    if (clicked && key == DO_PICK) at = over_before;
    if (key != DO_PICK) continue;
    if (at < WAGERS ? saved.wagers >> at & 1 : !wager_open(at - WAGERS)) sound_play(SFX_NO, 180, 256);
    else if (at < WAGERS){
      wager_pick(at);
      sound_play(SFX_CLANG, 90, 420);
      save_write_of(deep_story());
    } else {
      wager_change(at - WAGERS);
      hero_dress(saved.hue);
      sound_play(SFX_CLANG, 90, 420);
      save_write_of(deep_story());
    }
  }
  for (int i = 0; i < WAGERS + RING_PLACES; i++){
    int place = i - WAGERS;
    int here = i < WAGERS ? spot(i, HOOK_X(i) / 4 - 4, HOOK_Y(i) / 4 - 3, 9, 7) : spot(i, (ring_x[place] - 10) >> 2, (ring_y[place] - 10) >> 2, 5, 5);
    if (!here || at == i) continue;
    at = i;
    sound_play(SFX_MENU_MOVE, 130, 256);
  }
  wager_at = at;
  if (at < WAGERS) tag_hook = at;
  frame("frame-hearth", 0);
  if (!game_plate("frame-hearth")) hud_veil(4, 4, 72, 50);
  show_hooks(saved.wagers);
  /* What there is to take along; what is still to be earned lies in the dark. */
  struct Offer o;
  for (int i = 0; i < RING_PLACES; i++){
    if (!wager_open(i)) hud_veil((ring_x[i] - 10) >> 2, (ring_y[i] - 10) >> 2, 5, 5);
    else if (i == TAKE_GOLD ? wager_gold() : wager_takes(i)){
      if (i != TAKE_GOLD) deep_describe(&o, wager_takes(i));
      hud_icon(HOOKS + i, hud_find(i == TAKE_GOLD ? "heat" : o.icon), ring_x[i] * 2 - ICON_W / 2, ring_y[i] * 2 - ICON_W / 2);
    }
  }
  int place = at - WAGERS;
  int x = place < 0 ? HOOK_X(at) : ring_x[place];
  int y = place < 0 ? HOOK_Y(at) : ring_y[place];
  hud_icon(HUD_ICONS - 1, hud_find("pointer"), x * 2 - 15, y * 2 - 15);
  /* On the hook of the one that is picked out an ember glows. (The tags are painted, so their sprites are free.) */
  int kept = wager_picked();
  if (kept >= 0) hud_icon(0, hud_find("ember"), HOOK_X(kept) * 2 - ICON_W / 2, HOOK_Y(kept) * 2 - ICON_W / 2);
  hud_text_center(24, INK_GOLD, word_with("The shift's wagers: # of 24 won", wager_paid()));
  if (place < 0){
    int won = saved.wagers >> at & 1;
    if (won) tag_icon(14, at, 162, 140);
    hud_text(won ? 47 : 40, 34, INK_GOLD, word_tally[at]);
    /* The text is one line or two, and there is room for one more before the next one. */
    int row = 38 + hud_wrap(40, 37, 32, INK_TEXT, wager_text(at), 1, 999) * 2;
    int now = wager_now(at);
    if (won) hud_text(40, row, INK_FIRE, "You have won that one.");
    else if (deep_floor && now < 0) hud_text(40, row, INK_BAD, "Not on this run any more.");
    else if (deep_floor){
      char* n = word_with("On this run: # of", now);
      hud_text(40, row, INK_FIRE, n);
      hud_text(41 + hud_length(n), row, INK_FIRE, word_with("#", wager_goal(at)));
    }
    if (!won) hud_text(40, 45, INK_DIM, word_with("It pays # embers for the story.", WAGER_PAYS));
    hud_wrap(40, won ? 45 : 47, 32, INK_DIM, take_next(), 1, 999);
    if (!won) hud_text(40, 50, wager_picked() == at ? INK_GOLD : INK_DIM, wager_picked() == at ? "The map tells how it stands." : "Enter: keep it in sight");
  } else {
    int open = wager_open(place);
    hud_text(40, 33, INK_GOLD, word_with("For # wagers that were won", (place + 1) * WAGER_EVERY));
    int lines = hud_wrap(40, 36, 32, INK_TEXT, take_text[place], 1, 999);
    if (open && place < TAKE_GOLD){
      int row = 37 + lines * 2;
      if (wager_takes(place)) deep_describe(&o, wager_takes(place));
      hud_text(40, row, INK_FIRE, wager_takes(place) ? o.name : deep_next(place, -1, -1) < 0 ? "You have none yet." : "Nothing, this time.");
      if (wager_takes(place)) hud_wrap(40, row + 2, 32, INK_DIM, o.text, 1, 999);
    }
    hud_text(40, 50, INK_DIM, !open ? "Not so many yet." : place == TAKE_GOLD ? "Enter: gold, or not" : deep_floor ? "Enter: another, for the next run" : "Enter: something else");
  }
  return next;
}

/* ---- What the fire can do ---- */

#define KIT_FORM 8                   /* of all there is to be found: first the salts, then the specials, */
#define KIT_GIFT 14                  /* and the gifts, for which there is only one sprite left: that is for the one that is looked at */
#define KIT_ALL 18
#define KIT_X 108                    /* cells: the middle of the first one in a row */
#define KIT_Y 57
#define KIT_STEP 21
#define KIT_ROW 24                   /* from row to row */
static short kit_first[4] = {0, 8, 14, 18};                 /* of each row, and the end of the last one */
static short kit_from[KIT_ALL] = {0, 1, 2, 3, 3, 5, 4, 6, 1, 2, 3, 4, 5, 6, 1, 4, 2, 5};  /* the stratum where it is found */
static int kit_at;                   /* the one that is looked at */

/* Has Wick got it? */
static int kit_has(int i){
  if (i < KIT_FORM) return !i || saved.salts >> i & 1;
  if (i < KIT_GIFT) return saved.forms >> (i - KIT_FORM) & 1;
  return saved.gifts >> (i - KIT_GIFT) & 1;
}

/* All salts, specials and gifts, and what is to be known about the one that is looked at.
 * Salts and specials can be chosen here as well as with their keys. */
static int kit_frame(int ticks){
  static char* row_names[3] = {"Salts", "Specials", "Gifts"};
  int next = SCREEN_KIT;
  int key;
  if (age <= ticks) kit_at = saved.hue;
  int at = kit_at;
  while ((key = menu_key()) != 0){
    int was = at;
    int row = at < KIT_FORM ? 0 : at < KIT_GIFT ? 1 : 2;
    int first = kit_first[row];
    int many = kit_first[row + 1] - first;
    if (key == DO_LEFT) at = first + (at - first + many - 1) % many;
    if (key == DO_RIGHT) at = first + (at - first + 1) % many;
    if (key == DO_UP || key == DO_DOWN){
      row = (row + (key == DO_DOWN ? 1 : 2)) % 3;
      at = num_min(kit_first[row] + at - first, kit_first[row + 1] - 1);
    }
    if (was != at) sound_play(SFX_MENU_MOVE, 130, 256);
    if (key == DO_BACK) next = came_from;
    if (clicked && key == DO_PICK) at = over_before;
    if (key != DO_PICK || at >= KIT_GIFT) continue;
    if (!kit_has(at)) sound_play(SFX_NO, 180, 256);
    else if (at < KIT_FORM) flame_hue(at);
    else {
      saved.form = at - KIT_FORM;
      sound_play(SFX_MENU_PICK, 200, 256);
    }
  }
  frame("frame-map", 0);
  if (!game_plate("frame-map")) hud_veil(6, 6, 68, 46);
  hud_text_center(8, INK_GOLD, "What your fire can do");
  if (board_wants(0, BOARD_GIFTS | saved.gifts))
    for (int i = 0; i < 4; i++) if (kit_has(KIT_GIFT + i)) board_icon(hud_find(game_gift_icons[i]), KIT_X + i * KIT_STEP - SMALL_W / 2 - BOARD_X, 0, 0);
  board_lay(KIT_Y + 2 * KIT_ROW - SMALL_W / 2, SMALL_W);
  for (int row = 0; row < 3; row++){
    int y = KIT_Y + row * KIT_ROW;
    hud_text(13, y / 4 - 1, INK_DIM, row_names[row]);
    for (int i = kit_first[row]; i < kit_first[row + 1]; i++){
      int x = KIT_X + (i - kit_first[row]) * KIT_STEP;
      if (spot(i, (x - KIT_STEP / 2) / 4, y / 4 - 3, KIT_STEP / 4, 6) && at != i){
        at = i;
        sound_play(SFX_MENU_MOVE, 130, 256);
      }
      if (!kit_has(i)) hud_text(x / 4, y / 4 - 1, INK_DARK, "?");
      else if (row < 2 || i == at)
        hud_icon(num_min(i, KIT_GIFT), hud_find(row > 1 ? game_gift_icons[i - KIT_GIFT] : row ? game_form_icons[i - KIT_FORM] : game_salt_icons[i]), x * 2 - ICON_W / 2, y * 2 - ICON_W / 2);
      if (i == at) hud_icon(KIT_GIFT + 1, hud_find("pointer"), x * 2 - 15, y * 2 - 15);
    }
  }
  kit_at = at;
  if (!kit_has(at)){
    /* Where it lies is told of a stratum that he has left behind him. What is still ahead is his to find. */
    int missed = !deep_floor && saved.lamps[kit_from[at]] & LIT_HEARTH;
    hud_text(13, 32, INK_DIM, deep_floor ? "Perhaps it hangs on the next landing." : missed ? "Not found yet. It must be somewhere in" : "Not found yet.");
    if (missed) hud_text(13, 34, INK_TEXT, word_stratum[kit_from[at]]);
    return next;
  }
  int form = at - KIT_FORM;
  hud_text(13, 32, INK_GOLD, at < KIT_FORM ? word_hue[at] : at < KIT_GIFT ? word_form[form] : word_gift[at - KIT_GIFT]);
  if (at < KIT_FORM) hud_text_right(68, 32, INK_DIM, word_with("key #", at + 1));
  else if (at < KIT_GIFT) hud_text_right(68, 32, INK_DIM, word_with(form == FORM_JET ? "# flame a second" : "# flame", flame_cost(form)));
  int lines = hud_wrap(13, 35, 54, INK_TEXT, at < KIT_FORM ? word_hue_text[at] : at < KIT_GIFT ? word_form_text[form] : word_gift_text[at - KIT_GIFT], 1, 999);
  if (at < KIT_FORM) hud_wrap(13, 36 + lines * 2, 54, INK_FIRE, word_hue_use[at], 1, 999);
  if (at < KIT_GIFT) hud_text(13, 47, INK_DIM, at < KIT_FORM ? saved.hue == at ? "This is what burns now." : "Enter: burn this one" : saved.form == form ? "This is your special now." : "Enter: let this be your special");
  return next;
}

/* ---- Options ---- */

static char* level_names[3] = {"gentle", "as it was meant", "merciless"};
static char* bright_names[4] = {"as it was painted", "a little brighter", "brighter", "darker"};

/* How loud something is, 0..8, as a row of strokes. The text stays until the third
 * call after this. */
static char* dots(int n){
  static char bars[3][12];
  static int which;
  char* b = bars[which];
  which = (which + 1) % 3;
  for (int i = 0; i < 8; i++) b[i] = i < n ? '|' : '.';
  b[8] = 0;
  return b;
}

/* The options. What is changed counts at once, and can be heard. */
static int options_frame(int ticks){
  int next = SCREEN_OPTIONS;
  int key;
  menu_clear();
  entry("Marl's voice", dots(saved.voice), PICK_VOICE, 0);
  entry("Music", dots(saved.music), PICK_MUSIC, 0);
  entry("Sounds", dots(saved.effects), PICK_EFFECTS, 0);
  entry("The Damp is", level_names[num_clamp(saved.level, 0, 2)], PICK_LEVEL, 0);
  entry("The mouse aims", saved.aim ? "yes" : "no", PICK_AIM, 0);
  entry("The picture is", bright_names[saved.bright & 3], PICK_BRIGHT, 0);
  entry("Back", NULL, PICK_BACK, 0);
  chosen = num_min(chosen, entry_count - 1);
  while ((key = menu_key()) != 0){
    int id = entries[chosen].id;
    int step = key == DO_LEFT ? -1 : key == DO_RIGHT || key == DO_PICK ? 1 : 0;
    if (key == DO_UP) menu_move(-1);
    if (key == DO_DOWN) menu_move(1);
    if (key == DO_BACK || (key == DO_PICK && id == PICK_BACK)) next = came_from;
    if (!step) continue;
    if (id == PICK_VOICE) saved.voice = (saved.voice + step + 9) % 9;
    if (id == PICK_MUSIC) saved.music = (saved.music + step + 9) % 9;
    if (id == PICK_EFFECTS) saved.effects = (saved.effects + step + 9) % 9;
    /* Whoever comes here in the middle of a fight that is too much and presses Enter gets it gentler, and not worse. */
    if (id == PICK_LEVEL) saved.level = (saved.level + (key == DO_PICK ? -1 : step) + 3) % 3;
    if (id == PICK_AIM) saved.aim = !saved.aim;
    if (id == PICK_BRIGHT) saved.bright = (saved.bright + step + 4) & 3;
    sound_levels(saved.voice, saved.music, saved.effects);
    sound_play(SFX_MENU_PICK, 200, 256);
    if (id == PICK_VOICE) sound_say(SAY_AGAIN_4);
  }
  if (next == SCREEN_TITLE && has_save) save_write();      /* in a game that goes on the next lamp does it */
  frame("frame-panel", 0);
  if (!game_plate("frame-panel")) hud_veil(14, 12, 52, 36);
  hud_text_center(15, INK_GOLD, "Options");
  menu_draw(20, 20, 40, 9);
  return next;
}

/* ---- Keys ---- */

/* What a key does, and which one it is by where his hands are, as in teach.c: on the arrows and to their left, on W A S D and
 * the letters opposite, or on W A S D and the mouse. All of them work for everybody at any time. */
#define KEY_LINES 13
#define KEY_COLS 4                   /* texts for each */
static char* key_lines[52] = {     /* KEY_LINES * KEY_COLS */
  "run, climb, aim", "arrows", "W A S D", "W A S D",
  "leap; held: higher", "space", "space", "space",
  "let go of a ceiling", "down, held", "S, held", "S, held",
  "dash", "V", "L", "V",
  "spit fire", "X", "J", "left button",
  "a special", "C", "K", "right button",
  "stand still to aim", "shift", "shift", "the cross",
  "another salt", "R, 1..8", "U I, 1..8", "wheel, 1..8",
  "another special", "F", "O", "F",
  "rest, read, pull", "E", "E", "E",
  "map, and ask Marl", "M", "M", "M",
  "what fire can do", "tab", "tab", "tab",
  "pause", "enter", "P, enter", "P, enter"
};

static char* crucible_lines[30] = {
  "WASD, arrows", "Wick: he runs, leaps and spits in there",
  "left button", "pour; on the bench: choose",
  "right button", "take away",
  "wheel or , .", "a finer or a broader brush",
  "U I", "another sample",
  "1..8", "the salt in the fire",
  "T", "a tap that keeps running",
  "Y", "a drain that never fills",
  "N B", "something prepared",
  "R", "an empty vessel",
  "F", "let time creep, or stand still",
  "G", "more light, or none",
  "H", "a beast",
  "M", "the notebook",
  "P or enter", "three shelves to keep it, and other halls"
};

/* Is there anything yet that a line of key_lines is good for? Before a game has begun
 * all of them are told as they are. */
#define LINE_DASH 3
#define LINE_SPECIAL 5
#define LINE_SALT 7
#define LINE_CHOICE 8
static int key_works(int line){
  if (!play.stratum) return 1;
  if (line == LINE_SPECIAL) return saved.forms != 0;
  if (line == LINE_DASH) return HAS_GIFT(GIFT_DASH);
  if (line == LINE_SALT) return (saved.salts & ~1) != 0;
  if (line == LINE_CHOICE) return (saved.forms & (saved.forms - 1)) != 0;
  return 1;
}

/* What the keys do, here or in the crucible. */
#define KEYS_COL 12                  /* of what they do, */
#define KEYS_HAND_COL 33             /* of the first of the three ways to hold one's hands, */
#define KEYS_HAND_COLS 13            /* and from one to the next */
static int keys_frame(int ticks){
  int next = SCREEN_KEYS;
  int key;
  while ((key = menu_key()) != 0) if (key > 0) next = came_from;
  frame("frame-map", 0);
  if (!game_plate("frame-map")) hud_veil(6, 6, 68, 46);
  hud_text_center(8, INK_GOLD, "Keys");
  if (crucible_on){
    for (int i = 0; i < 15; i++){
      hud_text(12, 14 + i * 2, INK_FIRE, crucible_lines[i * 2]);
      hud_text(29, 14 + i * 2, INK_TEXT, crucible_lines[i * 2 + 1]);
    }
    hud_text_center(49, INK_DIM, "Nothing in here can go wrong for good.");
    return next;
  }
  /* Which hands a column is for: the arrows, the letters, and the letters with the mouse. */
  int middle = (KEYS_HAND_COL + 2) * 8;
  hud_keys(0, "< >", middle + 12, 110, 0);
  hud_keys(2, "A D", middle + KEYS_HAND_COLS * 8 + 12, 110, 0);
  hud_keys(4, "(", middle + KEYS_HAND_COLS * 16 + 12, 110, 0);
  for (int i = 0; i < KEY_LINES; i++){
    int row = 17 + i * 2 + i / 3;
    int works = key_works(i);
    hud_text(KEYS_COL, row, works ? INK_TEXT : INK_DIM, works ? key_lines[i * KEY_COLS] : "not found yet");
    for (int h = 0; h < 3; h++) hud_text(KEYS_HAND_COL + h * KEYS_HAND_COLS, row, works ? INK_FIRE : INK_DARK, key_lines[i * KEY_COLS + 1 + h]);
  }
  hud_text_center(49, INK_DIM, "Fire is your life, your light and your weapon.");
  return next;
}

/* ---- What was said ---- */

#define SAID_COL 19                  /* of the words; before them stands whose they are */
#define SAID_COLS 50
#define SAID_ROW 13                  /* the first one */
#define SAID_END 48                  /* and where the page ends */

/* What Marl has said and what was taught lately, the newest first: as much of it as there is room for. */
static int said_frame(int ticks){
  int next = SCREEN_SAID;
  int key;
  int row = SAID_ROW;
  int by_marl;
  int n = 0;
  while ((key = menu_key()) != 0) if (key > 0) next = came_from;
  frame("frame-map", 0);
  if (!game_plate("frame-map")) hud_veil(6, 6, 68, 46);
  hud_text_center(8, INK_GOLD, "What was said");
  char* s = game_kept(0, &by_marl);
  if (!s) hud_text_center(28, INK_DIM, "Nothing yet.");
  while (s){
    int high = hud_wrap(0, 0, SAID_COLS, 0, s, 0, 0) * 2;
    if (row + high > SAID_END) break;
    if (by_marl) hud_text(SAID_COL - 7, row, INK_GOLD, "Marl");
    hud_wrap(SAID_COL, row, SAID_COLS, n ? INK_TEXT : INK_FIRE, s, 1, 999);
    row += high + 1;
    s = game_kept(++n, &by_marl);
  }
  return next;
}

/* ---- What was found out in the crucible ---- */

#define NOTES_ROWS (NOTES / 2)       /* two columns */

/* The crucible's notebook: what has been seen, and riddles for the rest. */
static int notes_frame(int ticks){
  int next = SCREEN_NOTES;
  int key;
  int full = crucible_notes() == NOTES;
  if (age <= ticks){
    /* It opens at the riddle that he has in mind, or at the first that is left. */
    chosen = num_max(crucible_riddle, 0);
    while (crucible_noted(chosen) && chosen < NOTES - 1) chosen++;
    if (full) chosen = 0;
  }
  while ((key = menu_key()) != 0){
    int was = chosen;
    if (key == DO_UP) chosen = (chosen + NOTES - 1) % NOTES;
    if (key == DO_DOWN) chosen = (chosen + 1) % NOTES;
    if (key == DO_LEFT || key == DO_RIGHT) chosen = (chosen + NOTES_ROWS) % NOTES;
    if (was != chosen) sound_play(SFX_MENU_MOVE, 130, 256);
    if (key == DO_BACK) next = SCREEN_PLAY;
    if (full && menu_raw == 'n'){
      crucible_last_page();
      sound_play(SFX_MAP, 170, 220);                       /* a page is turned */
      next = SCREEN_PLAY;
    }
  }
  if (next == SCREEN_PLAY) crucible_riddle = crucible_noted(chosen) ? -1 : chosen;
  for (int i = 0; i < NOTES; i++) if (spot(i, 12 + i / NOTES_ROWS * 30, 10 + i % NOTES_ROWS * 2, 28, 2)) chosen = i;
  frame("frame-map", 0);
  if (!game_plate("frame-map")) hud_veil(6, 6, 68, 46);
  hud_text_center(6, INK_GOLD, "The notebook");
  hud_text_right(68, 6, INK_FIRE, word_with("# of 32", crucible_notes()));
  for (int i = 0; i < NOTES; i++){
    int known = crucible_noted(i);
    int col = 14 + i / NOTES_ROWS * 30;
    int row = 10 + i % NOTES_ROWS * 2;
    int on = i == chosen;
    if (on) hud_text(col - 2, row, INK_FIRE, ">");
    hud_text(col, row, on ? age & 16 ? INK_GOLD : INK_FIRE : known ? INK_TEXT : INK_DIM, known ? note_name[i] : "- - -");
  }
  char* text = crucible_noted(chosen) ? note_told[chosen] : note_riddle[chosen];
  int lines = hud_wrap(0, 0, 54, 0, text, 0, 0);
  hud_wrap(13, 47 - lines, 54, crucible_noted(chosen) ? INK_TEXT : INK_GOLD, text, 1, 999);
  if (full) hud_text(13, 49, age & 32 ? INK_GOLD : INK_FIRE, "N  one more page");
  hud_text_right(67, 49, INK_DIM, "M  back to the vessel");
  return next;
}

/* ---- To another lamp ---- */

/* To another lamp that burns, in this stratum or in another one. */
static int travel_frame(int ticks){
  int next = SCREEN_TRAVEL;
  int key;
  menu_clear();
  for (int s = 1; s <= STRATUM_LAST; s++){
    if (!(saved.lamps[s] & LIT_SEEN)) continue;
    entry(word_stratum[s], tags_told(s), 0, 0);
    for (int k = 0; k < 4; k++)
      if (saved.lamps[s] >> (k == 3 ? 4 : k) & 1) entry(word_lamp[s * 4 + k], s == play.stratum && k == saved.rest ? "here" : NULL, PICK_WAY + s * 4 + k, 0);
  }
  entry("Stay", NULL, PICK_BACK, 0);
  /* It opens at the lamp that he is at: most ways go to one near by. */
  for (int i = 0; i < entry_count && age <= ticks; i++) if (entries[i].id == PICK_WAY + play.stratum * 4 + saved.rest) chosen = i;
  chosen = num_min(chosen, entry_count - 1);
  if (!entries[chosen].id) menu_move(1);
  while ((key = menu_key()) != 0){
    if (key == DO_UP) menu_move(-1);
    if (key == DO_DOWN) menu_move(1);
    if (key == DO_BACK) next = came_from;
    if (key != DO_PICK) continue;
    int id = entries[chosen].id;
    sound_play(SFX_MENU_PICK, 200, 256);
    next = came_from;
    if (id >= PICK_WAY){
      game_start((id - PICK_WAY) >> 2, (id - PICK_WAY) & 3);
      next = SCREEN_PLAY;
    }
    break;
  }
  frame("frame-panel", 0);
  if (!game_plate("frame-panel")) hud_veil(14, 12, 52, 36);
  hud_text_center(15, INK_GOLD, "Follow the pipes");
  menu_draw(20, 20, 40, 9);
  return next;
}

/* ---- Map ---- */

/* A picture of its own: a pixel for 8 x 8 cells. */
#define CHART_W 256
#define CHART_H 192
/* The map as a plate, drawn when it is opened. */
struct Chart {
  struct Plate plate;
  unsigned tones[256];
  unsigned char pixels[49152];       /* CHART_W x CHART_H */
};
static struct Chart* chart;

#define INK_UNKNOWN 0
#define INK_ROOM 1
#define INK_SOLID 2
#define INK_RIM 3
#define INK_WATER 4
#define INK_LAVA 5
#define INK_WALLED 6
#define INK_GLOOM 7
#define INK_GAS 8
#define INK_ONWARD 9                 /* here the mine goes on, and nobody has looked yet */
#define INK_TRAIL 10                 /* the first of TRAIL_INKS, of which one after the other lights up */
#define TRAIL_INKS 4

/* Whether Wick has seen a place of the map, given in pairs of characters. */
static int seen(int col, int row){
  if (col < 0 || row < 0 || col >= MAP_W || row >= MAP_H) return 0;
  return saved.seen[play.stratum * SEEN_WORDS + (row << 2) + (col >> 5)] >> (col & 31) & 1;
}

/* What a place of the world is drawn with. */
static int chart_ink(int x, int y){
  int mat = CELL_MAT(world_at(x, y));
  if (IS_FIRM(mat)) return mat == BRICK || mat == METAL || mat == WOOD ? INK_WALLED : INK_SOLID;
  if (mat == LAVA) return INK_LAVA;
  if (mat == GLOOM) return INK_GLOOM;
  if (IS_LIQUID(mat)) return INK_WATER;
  if (mat == FIREDAMP || mat == BLACKDAMP || mat == MIASMA) return INK_GAS;
  return INK_ROOM;
}

/* Does open space at a place of the chart lead to one that has not been seen? The
 * edge is dashed. */
static int goes_on(int x, int y){
  if ((x + y) % 5 > 2) return 0;
  for (int k = 0; k < 4; k++){
    int bx = x + (k == 0) - (k == 1);
    int by = y + (k == 2) - (k == 3);
    if (seen(bx >> 1, by >> 1) || bx < 3 || by < 3 || bx * 8 + 4 >= (land->width - 1) << TILE_SHIFT || by * 8 + 4 >= world->height - TILE) continue;
    int ink = chart_ink(bx * 8 + 4, by * 8 + 4);
    if (ink != INK_SOLID && ink != INK_WALLED) return 1;
  }
  return 0;
}

/* The map says no more than he wants to know. When he asks for the first time the way to what comes next lights up on it,
 * and stays there until something else comes next. Only then come words: the second time Marl tells what is there, and the
 * third time how it is done. On a floor of the shaft Marl is silent, and the way is there at once. */
#define ASKED_WAY 1
#define ASKED_ALL 3
static int asks;                     /* how often he has: 0 to ASKED_ALL, */
static char* asked_for;              /* what about: her advice, NULL in the shaft, */
static int asked_where;              /* and where: a stratum, or a floor below all of them */

/* Is it still the same that comes next? */
static void ask_anew(char* advice){
  int where = deep_floor ? 100 + deep_floor : play.stratum;
  if (advice == asked_for && where == asked_where) return;
  asked_for = advice;
  asked_where = where;
  asks = 0;
}

/* The way that the draught takes to what comes next, a dot for every other character from where Wick is, as far as he has
 * seen the mine and a few dots into the dark. Where something stands in it that he can dig or burn away the dots are
 * crosses: there he has to go straight through. */
#define TRAIL_MOST 400
#define TRAIL_BEYOND 3
static int cross_mat;                /* what stands at the first of the crosses, AIR if there is none, */
static int cross_wet;                /* and whether that is under water */
static int trail_long;               /* so many places on that way are known, 0 if none is */
static void draw_trail(void){
  static unsigned short way[400];
  int n = asks >= ASKED_WAY ? draught_way(way, TRAIL_MOST) : 0;
  int beyond = 0;
  trail_long = n;
  cross_mat = AIR;
  for (int i = 2; i < n && beyond < TRAIL_BEYOND; i += 2){
    int col = way[i] & (MAP_W - 1);
    int row = way[i] / MAP_W;
    unsigned char* p = &chart->pixels[row * 2 * CHART_W + col * 2];
    int ink = INK_TRAIL + (i >> 1) % TRAIL_INKS;
    int digs = draught_digs(way[i - 1]);
    if (!digs) digs = draught_digs(way[i]);
    if (!seen(col, row)) beyond++;
    p[0] = ink;
    p[CHART_W + 1] = ink;
    if (digs){
      p[2] = ink;
      p[CHART_W * 2] = ink;
      p[CHART_W * 2 + 2] = ink;
      if (!cross_mat){
        int from = way[i - 2];
        cross_mat = digs;
        cross_wet = CELL_MAT(world_at(((from & (MAP_W - 1)) << TILE_SHIFT) + TILE / 2, (from / MAP_W << TILE_SHIFT) + TILE / 2)) == WATER;
      }
    } else {
      p[1] = ink;
      p[CHART_W] = ink;
    }
  }
}

/* Draw what has been seen of the present stratum. */
static int chart_gas;                /* some has been seen */
static void draw_chart(void){
  unsigned char* p = chart->pixels;
  chart_gas = 0;
  for (int y = 0; y < CHART_H; y++){
    for (int x = 0; x < CHART_W; x++, p++){
      *p = INK_UNKNOWN;
      if (y * 8 + 4 >= world->height || !seen(x >> 1, y >> 1)) continue;
      int ink = chart_ink(x * 8 + 4, y * 8 + 4);
      if (ink == INK_SOLID || ink == INK_WALLED){
        /* What is solid shows only where it borders on a room. */
        int near = 0;
        for (int k = 0; k < 4 && !near; k++){
          int beside = chart_ink(x * 8 + 4 + (k == 0) * 8 - (k == 1) * 8, num_clamp(y * 8 + 4 + (k == 2) * 8 - (k == 3) * 8, 20, world->height - 20));
          near = beside != INK_SOLID && beside != INK_WALLED;
        }
        ink = !near ? INK_UNKNOWN : ink == INK_SOLID ? INK_RIM : INK_WALLED;
      } else if (goes_on(x, y)) ink = INK_ONWARD;
      if (ink == INK_GAS) chart_gas = 1;
      *p = ink;
    }
  }
  draw_trail();
}

/* Reserve the chart and mix its inks. Without it the map shows no more than its marks. */
static void chart_init(void){
  chart = (struct Chart*)plat_shared_pages(sizeof(struct Chart));
  if (!chart) return;
  chart->plate.w = CHART_W;
  chart->plate.h = CHART_H;
  chart->plate.tones = sizeof(struct Plate);
  chart->plate.pixels = sizeof(struct Plate) + 1024;
  /* A drawing in ink on the blue paper of the frame; gas is of the deep blue that it has in the mine. */
  static unsigned char rgb[30] = {
    0, 0, 0,  9, 26, 32,  0, 0, 0,  120, 170, 165,  20, 66, 128,  255, 90, 20,  200, 140, 60,  2, 4, 8,  12, 14, 112,  255, 150, 60
  };
  for (int i = 0; i < 10; i++) chart->tones[i] = skin_mix(rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2], 1) & ~SKIN_GLOWS;
}

#define CHART_X 32                   /* of the chart on the screen, cells */
#define CHART_Y 20

/* Marks on the map at a place of the world: letters, or an icon whose foot is
 * there. */
static void mark(int x, int y, int ink, char* s){
  hud_text((CHART_X + (x >> 3)) >> 2, (CHART_Y + (y >> 3)) / 4 - 1, ink, s);
}

static int marks;                    /* icons in use */
static void mark_icon(int x, int y, char* name){
  if (marks < HUD_ICONS - 1) hud_icon(marks++, hud_find(name), (CHART_X + (x >> 3)) * 2 - ICON_W / 2, (CHART_Y + (y >> 3)) * 2 - ICON_W + 4);
}

/* The name of a lamp or of the hearth, 3, that burns, over its icon: by these names the pipes lead there (travel_frame). */
#define NAME_OVER 6                  /* rows from the icon's foot */
static void mark_name(int x, int y, int lamp){
  char* name = word_lamp[play.stratum * 4 + lamp];
  int half = hud_length(name) / 2;
  hud_text(num_clamp(((CHART_X + (x >> 3)) >> 2) - half, 9, 71 - half * 2), (CHART_Y + (y >> 3)) / 4 - NAME_OVER, INK_DIM, name);
}

/* What stands at the first cross. */
static char* cross_words(void){
  switch (cross_mat){
  case WOOD: return cross_wet ? "x  sunken wood" : "x  wood";
  case COAL:
  case COKE: return "x  coal";
  case DIRT: return "x  earth";
  case MOSS:
  case VINE:
  case FUNGUS:
  case WEB: return "x  something grown";
  case TALLOW: return "x  tallow";
  case WARD: return "x  a crust";
  case POWDER: return "x  black powder";
  case BURNING: return "x  fire";
  }
  return cross_mat < LOOSE_END ? "x  a loose heap" : "x  straight through";
}

/* What is still to be done in this stratum: line n of it, or NULL. */
static char* map_errand(int lamps, int n){
  static char* cold[4] = {"The gate is open. Something waits.", "One more lamp.", "Two more lamps.", "Three lamps open the gate."};
  int left = 3 - (lamps & 1) - (lamps >> 1 & 1) - (lamps >> 2 & 1);
  if (deep_floor || lamps & LIT_HEARTH) return NULL;
  if (!(lamps & LIT_BOSS) && strata[play.stratum].errand) return strata[play.stratum].errand(n);
  return n ? NULL : lamps & LIT_BOSS ? "The hearth is waiting." : cold[left];
}

/* What was paid for at a lamp blinks on the map, and the pipes sound as its mark lights for the second time, when the
 * coins of the purchase are still: a tag rings, struck iron far off in them; a warm stone hums, and lower what is there
 * for later. */
#define PIPES_AT 51                  /* ticks after the map has opened: marks blink every 40 and are dark for 11 */
#define PIPES_RING 110               /* the clang, soft: 3.6 dB under the coins of the purchase at their peak, */
#define PIPES_RING_PITCH 230         /* and a little low */
#define PIPES_HUM 140                /* the hum of a socket, 2.5 dB under the coins as a whole: it lasts */
#define PIPES_LATER 110              /* and that for later, */
#define PIPES_LATER_PITCH 192        /* a fourth lower */
static void pipes(struct Thing* t){
  if (t->more) sound_play(SFX_SOCKET, PIPES_LATER, PIPES_LATER_PITCH);
  else if (thing_same(t->kind, "heart")) sound_play(SFX_SOCKET, PIPES_HUM, 256);
  else sound_play(SFX_CLANG, PIPES_RING, PIPES_RING_PITCH);
}

/* The next thing on this floor of the deep shaft, after what the dots lead to now, that he knows of and could want to get
 * to before the lift: by its number on the map, or -1 for the lift. */
static int next_aim(void){
  int known;
  for (int i = draught_aimed() + 1; deep_floor && !deep_boss && i < land->things; i++){
    struct Thing* t = &land->thing[i];
    if (!thing_same(t->kind, "lift") && deep_icon(i, &known) && (known || seen(t->x >> TILE_SHIFT, t->y >> TILE_SHIFT))) return i;
  }
  return -1;
}

/* A line of words around the name of what the dots can lead to down there. */
#define AIM_LETTERS 48
static char* aim_line(int which, char* before, int thing, char* after){
  static char lines[2][48];
  char* parts[3];
  char* line = lines[which];
  int n = 0;
  parts[0] = before;
  parts[1] = deep_aim_name(thing);
  parts[2] = after;
  for (int k = 0; k < 3; k++) for (char* s = parts[k]; *s && n < AIM_LETTERS - 1; s++) line[n++] = *s;
  line[n] = 0;
  return line;
}

/* What Marl answers when asked for words, 1, and for more, 2: the first sentence of the advice, and then the others, or
 * NULL if there are none. */
static char* answered(char* advice, int n){
  static char first[124];            /* land.c: no line of a map is longer */
  int letters = word_sentence(advice);
  if (n > 1) return advice[letters] ? advice + letters + 1 : NULL;
  for (int i = 0; i < letters; i++) first[i] = advice[i];
  first[letters] = 0;
  return first;
}

/* The map with lamps, gate and hearth, and a small salamander where Wick is. Marl hears along
 * the pipes: the lamps are on it from the start, the gate once they burn. */
static int map_frame(int ticks){
  static char* told;                 /* what Marl has said on this page last, */
  static int told_time;              /* for how long already, */
  static int said;                   /* and how far his asking has got on it: the way, or ASKED_WAY and so many answers */
  int next = SCREEN_MAP;
  int key;
  int lamps = saved.lamps[play.stratum];
  if (age <= ticks){
    told = NULL;
    said = 0;
  }
  char* advice = draught_advice();
  ask_anew(advice);
  if (draught_ponder() || age <= ticks) draw_chart();
  if (!said && asks >= ASKED_WAY) said = ASKED_WAY;
  int other = next_aim();            /* E sends the dots there, once they are there at all */
  int aims = deep_floor && !deep_boss;
  while ((key = menu_key()) != 0){
    if (key == DO_PICK && aims && (!asks || other != draught_aimed())){
      if (asks) draught_aim(other);
      asks = ASKED_ALL;
      draw_chart();
      sound_play(SFX_MENU_PICK, 180, 256);
      other = next_aim();
    } else if (key == DO_PICK && advice && said < ASKED_ALL){
      asks = num_max(asks, ++said);
      sound_play(SFX_MENU_PICK, 180, 256);
      if (said == ASKED_WAY){
        /* If there is no way to be shown, the words come at once. */
        draw_chart();
        if (trail_long > 2) continue;
        asks = num_max(asks, ++said);
      }
      char* more = answered(advice, said - ASKED_WAY);
      if (!more) continue;
      told = more;
      told_time = 0;
      sound_advise(play.stratum, more);
    } else if (key == DO_BACK || (key == DO_PICK && sleeps <= 0)) next = SCREEN_PLAY;
  }
  told_time += ticks;
  frame("frame-map", 0);
  if (chart){
    /* Where it goes on glows like embers one blows on. */
    int glow = 150 + (num_sin(age * 22) * 100 >> 12);
    chart->tones[INK_ONWARD] = skin_mix(glow, glow * 9 / 16, glow / 6, 1) & ~SKIN_GLOWS;
    /* A light runs along the way. */
    for (int i = 0; i < TRAIL_INKS; i++){
      int bright = (age / 8 + TRAIL_INKS - i) % TRAIL_INKS ? 150 : 255;
      chart->tones[INK_TRAIL + i] = skin_mix(bright, bright * 11 / 16, bright / 8, 1) & ~SKIN_GLOWS;
    }
    scene_show(&chart->plate, CHART_X, CHART_Y, 0);
  }
  /* On a floor of the shaft it says at the top where the dots run, for beside that stands what E would lead them to. */
  if (aims && asks) hud_text_center(2, INK_FIRE, aim_line(0, ". . to ", draught_aimed(), ""));
  else hud_text_center(2, INK_GOLD, deep_floor ? deep_name(descent.shaft) : word_stratum[play.stratum]);
  marks = 0;
  /* The halls that are still missing for the wager he has in sight. */
  for (int i = 0; deep_floor && !deep_boss && i < deep_hall_count(); i++){
    int hall_x;
    int hall_y;
    if (!wager_owes(i)) continue;
    deep_hall_middle(i, &hall_x, &hall_y);
    mark(hall_x, hall_y, age & 32 ? INK_GOLD : INK_DIM, "?");
  }
  int shut = 0;                      /* there is a door that Wick has seen and not opened */
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    /* The hall of a great one down the shaft is not where it stands in the story. */
    if (deep_floor && (thing_same(t->kind, "lamp") || thing_same(t->kind, "gate") || thing_same(t->kind, "hearth"))) continue;
    /* What was paid for just now blinks. */
    if (is_hidden(i) && !deep_floor && (WORN(TALLY_QUERN) || saved.told[play.stratum] & told_bit(i)) && (i != newest || age % 40 > 10))
      mark_icon(t->x, t->y + 12 * 8, thing_same(t->kind, "heart") ? "flame" : word_with("tally-#", t->value));
    int known = seen(t->x >> TILE_SHIFT, t->y >> TILE_SHIFT);
    if (deep_floor){
      int told_of;
      char* icon = deep_icon(i, &told_of);
      if (icon && (known || told_of)) mark_icon(t->x, t->y + 8 * 8, icon);
    }
    if (WORN(TALLY_QUERN) || thing_same(t->kind, "lamp")) known = 1;
    if (thing_same(t->kind, "gate") && (lamps & LIT_LAMPS) == LIT_LAMPS) known = 1;
    if (thing_same(t->kind, "hearth") && lamps & LIT_BOSS) known = 1;
    if (!known) continue;
    if (thing_same(t->kind, "lamp")) mark_icon(t->x, t->y, lamps >> t->value & 1 ? "lamp-on" : "lamp-off");
    if (thing_same(t->kind, "lamp") && lamps >> t->value & 1) mark_name(t->x, t->y, t->value);
    if (thing_same(t->kind, "hearth") && lamps & LIT_HEARTH) mark_name(t->x, t->y, 3);
    if (thing_same(t->kind, "gate") && t->value == 0) mark_icon(t->x, t->y, "gate");
    if (thing_same(t->kind, "hearth")) mark_icon(t->x, t->y, lamps & LIT_HEARTH ? "hearth-on" : "hearth-off");
    /* One that waits to be lit calls. */
    if (thing_same(t->kind, "hearth") && !(lamps & LIT_HEARTH) && age & 32) mark(t->x - 48, t->y - 40, INK_GOLD, "!");
    if (thing_same(t->kind, "door") && !game_done(i)){
      mark(t->x - 16, t->y - 16, INK_GOLD, "=");
      shut = 1;
    }
    if (WORN(TALLY_QUERN) && !game_done(i) && thing_same(t->kind, "cache")) mark(t->x, t->y, INK_GOLD, "$");
  }
  /* What opens the door that he has asked last calls as well, with a key. That is there while he himself is
   * not: they may be close to each other. */
  int x;
  int y;
  int keys = 0;
  for (; thing_opener(keys, &x, &y); keys++) if (!(age & 32) || age < 60) mark_icon(x, y + 8 * 8, "key");
  int ink;
  /* Drops of light where a stratum wants them: their middle is there. */
  for (int n = 0; !deep_floor && strata[play.stratum].charted && strata[play.stratum].charted(n, &x, &y, &ink); n++)
    hud_drop(((CHART_X + (x >> 3) + 2) >> 2) - 1, ((CHART_Y + (y >> 3) + 2) >> 2) - 1, ink);
  /* He himself, running on the spot. */
  if (!keys || age & 32 || age < 60) hud_icon(HUD_ICONS - 1, hud_find("here"), (CHART_X + (wick.x >> 11)) * 2 - 15, (CHART_Y + (wick.y >> 11)) * 2 - 15 - (age >> 4 & 1));
  static char* kinds[2] = {"tally", "heart"};
  static char* found_words[2] = {"tags", "warm stones"};
  int all[2];                        /* how many there are of these here, */
  int found[2];                      /* and found */
  for (int k = 0; k < 2; k++){
    all[k] = 0;
    found[k] = 0;
    for (int i = 0; i < land->things && !deep_floor; i++){
      if (!thing_same(land->thing[i].kind, kinds[k])) continue;
      all[k]++;
      found[k] += game_done(i);
    }
  }
  /* At the foot what was paid for comes first; else lines take turns. */
  char* errand = map_errand(lamps, 0);
  char* more = map_errand(lamps, 1);
  static char* lines[6];
  int count = 0;
  if (errand) lines[count++] = errand;
  if (more) lines[count++] = more;
  if (cross_mat) lines[count++] = cross_words();
  char* wager = wager_stands();
  if (wager) lines[count++] = wager;
  if (WORN(TALLY_QUERN)) lines[count++] = "$  something hidden";
  if (!count) lines[count++] = "";
  char* line = lines[age / 210 % count];
  if (newest >= 0) line = land->thing[newest].more ? "Something hums there, for later." : thing_same(land->thing[newest].kind, "heart") ? "The pipes hum: a warm stone, there." : "The pipes ring: a tag hangs there.";
  if (newest >= 0 && age >= PIPES_AT && age - ticks < PIPES_AT) pipes(&land->thing[newest]);
  if (told) hud_caption(56, 62, INK_TEXT, told, told_time * 3 / 2);
  else hud_text(9, 54, line == errand || line == more ? INK_TEXT : INK_GOLD, line);
  /* Beside it, from right to left: of how many, how many, of what. They make way for a long line. */
  int right = 71;
  int taken = 9 + hud_length(line);
  for (int k = 1; k >= 0 && !told; k--){
    char* of = word_with("#", all[k]);
    char* n = word_with("#/", found[k]);
    if (!all[k]) continue;
    if (right - hud_length(of) - hud_length(n) - hud_length(found_words[k]) - 2 < taken) break;
    hud_text_right(right, 54, INK_TEXT, of);
    right -= hud_length(of);
    hud_text_right(right, 54, INK_TEXT, n);
    right -= hud_length(n) + 1;
    hud_text_right(right, 54, INK_DIM, found_words[k]);
    right -= hud_length(found_words[k]) + 2;
  }
  if (aims && (!asks || other != draught_aimed())) hud_text(9, 2, INK_GOLD, aim_line(1, "E  to ", asks ? other : draught_aimed(), ""));
  else if (advice) hud_text(9, 2, INK_GOLD, !said ? "E  ask Marl" : said < ASKED_ALL ? "E  ask again" : "E  back");
  hud_text_right(71, 2, INK_FIRE, "- - goes on");
  if (shut) hud_text(22, 2, INK_GOLD, "= shut");
  if (chart_gas) hud_text(53, 2, INK(4, 4, 3), "gas");
  if (next != SCREEN_MAP){
    newest = -1;
    /* Shutting the map, or asking again, which shuts it, ends what Marl says softly. */
    if (told) sound_unadvise();
  }
  return next;
}

/* ---- Stories in pictures ---- */

#define PARTS 28
/* A picture of a story, over which the view moves while something is said. */
struct Part {
  char* card;                        /* name of a plate of data/cards */
  int line;                          /* what Marl says, or -1 */
  int until;                         /* tick of the song at which the picture makes
                                        way, or 0: when its words are read */
  short x0;                          /* the window moves from here to there */
  short y0;
  short x1;
  short y1;
};
static struct Part parts[PARTS];
static int part_count;
static int tale;                     /* which */
static int tale_from;                /* its first part; */
static int tale_end;                 /* the one after its last */
static int tale_at;
static int tale_age;                 /* ticks of this part */
static int tale_length;              /* and how many it is meant to last */
static int tale_over;                /* nobody looks at it any more: this picture stays until what comes next is there */
static int song;                     /* ticks since the song of the morning began */
static int credits;                  /* ticks since they began, or 0 */

#define SONG_ENDS 6620               /* the last sung line is over; the names begin */

/* Add a picture to the stories: its card, its line, when it goes, and where the view
 * begins and ends. */
static void part(char* card, int line, int until, int x0, int y0, int x1, int y1){
  struct Part* p = &parts[part_count++];
  p->card = card;
  p->line = line;
  p->until = until;
  p->x0 = x0;
  p->y0 = y0;
  p->x1 = x1;
  p->y1 = y1;
}

/* All stories, one after the other: the prologue, a hearth burns, six times, and the
 * morning. */
static void parts_init(void){
  part("prologue-1", SAY_PROLOGUE_1, 0, 86, 66, 106, 82);
  part("prologue-2", SAY_PROLOGUE_2, 0, 113, 70, 79, 78);
  part("prologue-3", SAY_PROLOGUE_3, 0, 80, 82, 112, 66);
  part("prologue-4", SAY_PROLOGUE_4, 0, 66, 59, 126, 89);
  part("prologue-5", SAY_PROLOGUE_5, 0, 86, 69, 106, 79);
  part("hearth-1", SAY_CINDER_HEARTH, 0, 54, 74, 138, 74);
  part("hearth-2", SAY_ROOT_HEARTH, 0, 79, 83, 113, 65);
  part("hearth-3", SAY_CISTERN_HEARTH, 0, 122, 74, 70, 74);
  part("hearth-4", SAY_RIME_HEARTH, 0, 78, 68, 114, 80);
  part("hearth-5", SAY_SLAG_HEARTH, 0, 75, 64, 117, 84);
  part("hearth-6", SAY_SALT_HEARTH, 0, 96, 90, 96, 58);
  /* The morning keeps time with its song: everything there was, once more, each
   * picture to the line that is sung (see sung_at in script.c). */
  part("last-chair", SAY_DAMP_HEARTH, 500, 114, 72, 78, 76);
  part("dawn-1", -1, 800, 96, 85, 96, 63);
  part("dawn-3", SAY_DAMP_END, 1190, 80, 67, 88, 71);
  part("prologue-2", -1, 1740, 79, 78, 113, 70);
  part("prologue-1", -1, 2390, 106, 82, 86, 66);
  part("dawn-2", -1, 2940, 66, 77, 126, 71);
  part("hearth-1", -1, 3640, 138, 74, 54, 74);
  part("hearth-2", -1, 4190, 113, 65, 79, 83);
  part("prologue-5", -1, 4740, 106, 79, 86, 69);
  part("hearth-3", -1, 5390, 70, 74, 122, 74);
  part("hearth-6", -1, 5940, 96, 58, 96, 90);
  part("last-chair", -1, SONG_ENDS, 78, 76, 114, 72);
  part("dawn-3", -1, 0, 112, 81, 80, 67);
}

void tale_begin(int which){
  tale = which;
  tale_from = which == 0 ? 0 : 4 + which;
  tale_end = which == 0 ? 5 : which == 7 ? part_count : 5 + which;
  tale_at = tale_from;
  tale_age = 0;
  tale_over = 0;
  credits = 0;
  song = 0;
  if (which == 0) sound_music(MUSIC_PROLOGUE);
  if (which == 7){
    sound_music(MUSIC_DAWN);
    /* From here on it is finished, also for somebody who switches the machine off before the last name: it can be seen
     * again from the title. */
    if (!saved.finished){
      saved.finished = 1;
      game_save();
    }
  }
}

/* The names, and who made this. */
#define THANKS 9
static char* thanks[THANKS] = {
  "FIREDAMP",
  "Story, engine, and most of the mine: Claude Opus 5.6",
  "Pictures and lettering: GPT-6.3 Astra (Codex)",
  "Music, sound, Marl's voice, Rootwell: Claude Opus 5.5",
  "The Slag Foundry, and a faster machine: GPT-6.2 Sol (Codex)",
  "The Rime Vaults, and a better compiler: Claude Fable 5.2",
  "First to play it: Claude Sonnet 5.6. First to listen: Gemini 4 Neon",
  "Dioptase, all of it, from the first gate up: Brooks",
  "Thank you for keeping the fire."
};
#define NAME_TICKS 26                /* from one name on the board to the next */
#define THANKS_FROM 28               /* names until the first line under them */
#define CREDITS_READ ((THANKS_FROM + THANKS * 3 + 8) * NAME_TICKS)

/* What it took: how often the fire went out, and hours and minutes. */
static void draw_account(int row){
  char* a = saved.deaths == 0 ? "Your fire never went out, in " : saved.deaths == 1 ? "Your fire went out once, in " : word_with("Your fire went out # times, in ", saved.deaths);
  char* b = word_clock(saved.ticks / 60);
  int col = (HUD_COLS - hud_length(a) - hud_length(b) - 7) / 2;
  hud_text(col, row, INK_DIM, a);
  col += hud_length(a);
  hud_text(col, row, INK_TEXT, b);
  hud_text(col + hud_length(b), row, INK_DIM, " hours.");
}

/* The tallies come up one by one, those that were found bright and the others dark, then the names of those who made
 * this, for as long as somebody watches. */
static void draw_credits(int ticks){
  credits += ticks;
  int step = credits / NAME_TICKS;
  for (int i = 0; i < 24; i++){
    if (i > step) break;
    int have = saved.tallies >> i & 1;
    hud_text(8 + i % 6 * 11, 5 + i / 6 * 3, have ? INK_GOLD : INK_DARK, word_tally[i]);
  }
  for (int i = 0; i < THANKS; i++){
    if (step > THANKS_FROM + i * 3) hud_text_center(19 + i * 3 + (i > 0) + (i > 7), i ? INK_TEXT : INK_FIRE, thanks[i]);
  }
  if (step > THANKS_FROM + THANKS * 3 + 3) draw_account(49);
  if (credits > CREDITS_READ && credits & 64) hud_text_center(56, INK_DIM, "Enter");
}

/* The line that is being sung, in letters of its own. It comes and goes slowly. */
#define SUNG_FADE 40
static void draw_song(int y){
  int at = -1;
  for (int i = 0; i < SUNG_LINES; i++) if (song >= sung_at[i] - SUNG_FADE / 2) at = i;
  if (at < 0) return;
  int since = song - sung_at[at] + SUNG_FADE / 2;
  int left = sung_ticks[at] + SUNG_FADE / 2 - since;
  int bright = num_min(since, left);
  if (bright <= 0) return;
  static char name[8] = "sung-0";
  name[5] = '0' + at;
  scene_show(game_plate(name), (SCREEN_W - 300) / 2, y, num_clamp(128 - bright * 128 / SUNG_FADE, 0, 128));
}

/* Ticks that a picture is there in any case: a key pressed before was not meant for it. One of the past comes unasked and
 * only once, in the middle of the game, where he has his fingers on the keys. */
#define TALE_LEAST 30
#define TALE_SEEN 90
/* A story: one picture after the other, each until its line has been spoken or a key
 * was pressed, and the names at the end. */
static int tale_frame(int ticks){
  int key;
  int pressed = 0;
  int skipped = 0;
  int next = SCREEN_TALE;
  struct Part* p = &parts[tale_at];
  int names = tale_at == part_count - 1;
  int least = tale ? TALE_SEEN : TALE_LEAST;
  if (tale == 7) song += ticks;
  if (tale_age == 0){
    tale_length = p->until ? num_max(p->until - song, 200) : p->line >= 0 ? hud_length(script_text[p->line]) * 5 + 150 : 900;
    if (p->line >= 0){
      saved.tubes[p->line >> 5] |= 1 << (p->line & 31);
      sound_say(p->line);
    }
  }
  if (!tale_over) tale_age += ticks;
  int over = tale_age > tale_length && !sound_voice();
  while ((key = menu_key()) != 0){
    /* Whoever is still running when it comes has not asked for the next one. */
    if (key != DO_PICK && key != DO_BACK) continue;
    if (tale_age > least && !tale_over) pressed = 1;
    if (key == DO_BACK && (!tale || tale_age > least)) skipped = 1;
  }
  if (names){
    /* They stay for as long as somebody looks. */
    if (!credits) credits = 1;
    over = pressed && credits > 300;
    skipped = 0;
  } else if (pressed) over = 1;
  int k = num_min(tale_age * 256 / (tale_length + 60), 256);
  struct Plate* card = ui_plate(game_cards, p->card);
  /* Each picture comes out of the dark. */
  int dim = tale_age < 32 ? (32 - tale_age) * 4 : 0;
  if (names) dim = num_max(dim, num_min(credits, 68));
  scene->blank = 1;
  scene_window(card, 0, 0, SCREEN_W, SCREEN_H, p->x0 + (p->x1 - p->x0) * k / 256, p->y0 + (p->y1 - p->y0) * k / 256, dim);
  if (tale == 7) draw_song(names ? 178 : 172);
  if (names) draw_credits(ticks);
  else if (p->line == SAY_DAMP_END){
    /* The last words, as large as they are meant. */
    struct Plate* letters = game_plate("good-morning");
    if (letters && tale_age > 30) scene_show(letters, (SCREEN_W - letters->w) / 2, 172, num_clamp(128 - (tale_age - 30) * 2, 0, 128));
  } else if (p->line >= 0) hud_caption(56, 58, INK_TEXT, script_text[p->line], tale_age / 2);
  /* How to get on, as soon as that does something, and clearly at first. Over the song it would only be in the way. */
  int first = tale_at == tale_from;
  if (tale_age > least && !tale_over && (first || tale < 7)) hud_text_right(78, 1, first ? INK_GOLD : INK_DIM, tale_at < tale_end - 1 ? "Enter: go on   Backspace: past all of it" : "Enter: go on");
  if (tale_over || !over && !skipped) return next;
  sound_hush();
  /* The names at the very end are not passed over with the rest. */
  if (skipped && tale == 7) tale_at = tale_end - 2;
  if (tale_at < tale_end - 1 && !(skipped && tale < 7)){
    tale_at++;
    tale_age = 0;
    return next;
  }
  tale_over = 1;
  if (tale == 0) game_start(1, -1);
  else if (tale == 7) game_leave();
  else game_told();
  return tale == 0 || tale == 7 ? SCREEN_TALE : SCREEN_PLAY;
}

/* ---- All of them ---- */

/* Reserve what screens draw into, and lay out the stories. */
void screens_init(void){
  chart_init();
  board_init();
  parts_init();
}

void screen_open(int screen){
  age = 0;
  sleeps = screen == SCREEN_TITLE || screen == SCREEN_TALE ? 0 : screen == SCREEN_LEDGER || (screen == SCREEN_RIVALS && rival_on) ? RESULT_WAKES : MENU_WAKES;
  early = 1 << DO_LEFT | 1 << DO_RIGHT | 1 << DO_UP | 1 << DO_DOWN;
  recalls = screen == SCREEN_MAP || screen == SCREEN_KIT;
  if (screen == SCREEN_MAP) early |= 1 << DO_PICK;         /* E, for whoever knows by heart that it asks Marl */
  chosen = 0;
  asked = 0;
  if (screen == SCREEN_KIT) came_from = SCREEN_PLAY;       /* Tab opens it without a list in between */
  input_calm();
  input_wheel = 0;
  spots = 0;
  if (screen == SCREEN_TITLE){
    /* What was set in the meantime stays, even after a visit that is not saved. */
    static int settled;
    int voice = saved.voice;
    int music = saved.music;
    int effects = saved.effects;
    int level = saved.level;
    int aim = saved.aim;
    int bright = saved.bright;
    has_save = save_read() == 0;
    if (!has_save) save_fresh();
    if (settled){
      saved.voice = voice;
      saved.music = music;
      saved.effects = effects;
      saved.level = level;
      saved.aim = aim;
      saved.bright = bright;
    }
    settled = 1;
    sound_levels(saved.voice, saved.music, saved.effects);
  }
}

int screen_frame(int screen, int ticks){
  static int moved;                  /* when the mouse was moved, as far as was seen here */
  int next = screen;
  age += ticks;
  if (sleeps > 0) sleeps -= ticks;
  /* A hand that still aims when the list comes chooses nothing with that. */
  moving = sleeps <= 0 && input_moved != moved;
  moved = input_moved;
  spots_before = spots;
  over_before = over;
  spots = 0;
  over = -1;
  if (screen == SCREEN_TITLE) next = title_frame(ticks);
  else if (screen == SCREEN_TALE) next = tale_frame(ticks);
  else if (screen == SCREEN_MAP) next = map_frame(ticks);
  else if (screen == SCREEN_TAGS) next = tags_frame(ticks);
  else if (screen == SCREEN_KIT) next = kit_frame(ticks);
  else if (screen == SCREEN_SAID) next = said_frame(ticks);
  else if (screen == SCREEN_OPTIONS) next = options_frame(ticks);
  else if (screen == SCREEN_KEYS) next = keys_frame(ticks);
  else if (screen == SCREEN_TRAVEL) next = travel_frame(ticks);
  else if (screen == SCREEN_SHAFT) next = shaft_frame(ticks);
  else if (screen == SCREEN_LANDING) next = landing_frame(ticks);
  else if (screen == SCREEN_LEDGER) next = ledger_frame(ticks);
  else if (screen == SCREEN_WAGERS) next = wagers_frame(ticks);
  else if (screen == SCREEN_RIVALS) next = rivals_frame(ticks);
  else if (screen == SCREEN_NOTES) next = notes_frame(ticks);
  else next = list_frame(screen, ticks);
  if (spots && plat_frames() - input_moved < POINTER_STAYS) hud_icon(HUD_ICONS - 1, hud_find("pointer"), input_x - ICON_W / 2 + 1, input_y - ICON_W / 2 + 1);
  if (next != screen){
    if (screen == came_from) came_chosen = chosen;
    chosen = next == came_from && screen != came_from ? came_chosen : 0;
    age = 0;
    spots = 0;
    if (next == SCREEN_PLAY) sound_play(SFX_MENU_BACK, 150, 256);
  }
  return next;
}
