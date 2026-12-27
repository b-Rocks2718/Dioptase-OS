/* The House. What happens only here (realm.h).
 *
 * Four doors turn: one each in the hall, the kitchen, the dining room and the playroom. Each
 * wears the paper of the room that lies behind it, and its picture in chalk; something of that
 * room can be heard through it, and its light shows on the sill. Told to CLOSE it puts on its
 * other paper: that of the next room of the evening, or that of the room before. Behind each of
 * them is a lobby, all four the same body with the same light; whoever stands in one with both
 * leaves shut is moved into another, turned half round, and sees nothing of it.
 *
 * When supper, the guests and playing are over the clock strikes, the windows go dark, and
 * the door at the ceiling opens. At the ceiling the floor is a floor, too: RISE takes one
 * there where it is made of boards and near enough. */
#include "realm.h"
#include "minds.h"
#include "toy.h"
#include "../crt/string.h"

/* ---- The rooms of the evening ---- */

#define HALL 0
#define KITCHEN 1
#define DINING 2
#define PLAYROOM 3
#define ROOMS 4
#define NOWHERE -1

/* A turning door and its lobby. In its own directions x runs along the wall and y out of the
 * room; the leaf stands at y = 0.86 m, the one that is only painted at 7.14 m. */
struct Turning {
  int x;                             /* the middle of the sill, 16.16 m */
  int y;
  int z;
  int along;                         /* the heading of its own x */
  int leaf;                          /* pieces */
  int band[2];                       /* the paper round it: of the next room, of the one before */
  int sheet[3];                      /* the paper of the lobby: next, before, its own */
  int number;                        /* of its opening */
  int back;                          /* 1: it wears the paper of the room before */
  int turns;                         /* 1: when it falls shut its paper turns over */
  int want;                          /* 1: open */
  int level;                         /* 0 shut .. 256 */
  int side;                          /* the way it turns: 1 into the lobby, -1 into the room */
  int left;                          /* ticks nobody has been near it */
};
static struct Turning turning[ROOMS];
static int in_lobby;                 /* number of the lobby the player is in, or NOWHERE */
static int waits;                    /* ticks until something happens there */
static int crossed;                  /* the player has just come from another one */
static int room_now;                 /* the room of the evening they are in, or were last */

static int light_stove;
static int hand;                     /* the clock's piece */
static int hand_at;                  /* its angle, 65536 to the turn */
static int strikes;                  /* of the clock, that are still to come */
static int strike_wait;
static int candle_wait;              /* ticks until the newest stair candle catches flame */
static int candle_i;                 /* 0..7 index of that candle */
static int windows;                  /* how bright the hall's windows are, 0..16 */
static int up_lamps;
static int hall_blue;                /* the hall has the darkness of the night */
static int stove;
static int pot_wait;
static int hush;                     /* ticks for which nobody walks or hums upstairs */
static int tread;                    /* ticks of that walk */
static int tread_x;
static int tread_y;
static int hand_out;                 /* ticks since a hand came round the corner, 0 not */
static int hand_corner;
static int hand_rest;
static int rounds;                   /* how often the corridor has been longer than it is */
static int studied;

int arms_hear(int sign);             /* b_house.c */

#define STYLE_WINDOWS 40
#define STYLE_UP 41
#define STYLE_TEA 42

/* Piece-name suffix for one of the four evening rooms (HALL..PLAYROOM). */
static char* room_word(int room){ return room == HALL ? "hall" : room == KITCHEN ? "kitchen" : room == DINING ? "dining" : "playroom"; }
/* Wallpaper-piece suffix worn by the turning door leading toward `room`. */
static char* paper_word(int room){ return room == HALL ? "rose" : room == KITCHEN ? "tile" : room == DINING ? "stripe" : "blue"; }

/* The piece called a, b and, if there is one, c with lines between them. */
static int piece_called(char* a, char* b, char* c){
  char name[48];
  int n = 0;
  while (*a) name[n++] = *a++;
  name[n++] = '_';
  while (*b) name[n++] = *b++;
  if (c){
    name[n++] = '_';
    while (*c) name[n++] = *c++;
  }
  name[n] = 0;
  return region_piece(name);
}

/* Return 1 when the named House milestone thing has reached state 1. */
static int done(char* word){
  int t = thing_named(word);
  return t >= 0 && items[t].state == 1;
}

/* How many of the three parts of the evening are over. */
static int evening(void){ return done("KitchenDone") + done("DiningDone") + done("PlayDone"); }

/* Next room clockwise in the four-room evening cycle. */
static int room_after(int room){ return (room + 1) & 3; }
/* Previous room in the four-room evening cycle. */
static int room_before(int room){ return (room + 3) & 3; }
/* Target room currently behind `room`'s turning door, depending on which wallpaper it shows. */
static int leads_to(int room){ return turning[room].back ? room_before(room) : room_after(room); }

/* Where a place is, seen from a turning door. */
static void seen_from(struct Turning* t, int x, int y, int* lx, int* ly){
  int c = fx_cos(t->along);
  int s = fx_sin(t->along);
  int dx = x - t->x;
  int dy = y - t->y;
  *lx = BYDIR(dx, c) + BYDIR(dy, s);
  *ly = BYDIR(dy, c) - BYDIR(dx, s);
}

/* The band round it and the walls of the lobby behind it, as it leads now. */
static void dress(int room){
  struct Turning* t = &turning[room];
  piece_show(t->band[0], !t->back);
  piece_show(t->band[1], t->back);
  piece_show(t->sheet[0], !t->back);
  piece_show(t->sheet[1], t->back);
  piece_show(t->sheet[2], 0);
}

/* Ease a turning door leaf smoothly between shut (0) and 97 degrees open along its swing side. */
static void leaf_pose(struct Turning* t){
  int l = t->level;
  l = l * l / 256 * (768 - 2 * l) / 256;
  if (l) piece_turn(t->leaf, t->side * (DEGREES(97) * l >> 8));
  else {
    piece_turn(t->leaf, 0);
    g_piece[t->leaf].how = PIECE_AT_HOME;
  }
}

/* Bind all four turning doors, their leaves, wallpaper bands, and lobby sheets on region entry. */
static void turning_begin(void){
  static int number_of[4] = {10, 11, 13, 15};
  for (int i = 0; i < ROOMS; ++i){
    struct Turning* t = &turning[i];
    char* word = room_word(i);
    char name[24];
    int n = 0;
    for (char* s = "Turn_"; *s; ++s) name[n++] = *s;
    for (char* s = word; *s; ++s) name[n++] = *s;
    name[n] = 0;
    int k = thing_named(name);
    if (k < 0) continue;
    t->x = FROM_UNITS(thing_at(k)->x);
    t->y = FROM_UNITS(thing_at(k)->y);
    t->z = FROM_UNITS(thing_at(k)->z);
    t->along = thing_at(k)->yaw << 4;
    t->leaf = piece_called("Leaf", word, NULL);
    t->band[0] = piece_called("Band", word, paper_word(room_after(i)));
    t->band[1] = piece_called("Band", word, paper_word(room_before(i)));
    t->sheet[0] = piece_called("Lobby", word, paper_word(room_after(i)));
    t->sheet[1] = piece_called("Lobby", word, paper_word(room_before(i)));
    t->sheet[2] = piece_called("Lobby", word, paper_word(i));
    t->number = number_of[i];
    t->back = 0;
    t->turns = 0;
    t->want = 0;
    t->level = 0;
    t->side = 1;
    t->left = 0;
    dress(i);
    leaf_pose(t);
  }
  in_lobby = NOWHERE;
  room_now = NOWHERE;
  crossed = 0;
  waits = 0;
}

/* Command `room`'s turning door to swing open toward `side` (+1 lobby, -1 room) if closed. */
static void turning_open(int room, int side){
  struct Turning* t = &turning[room];
  if (t->want) return;
  if (t->level == 0) t->side = side;
  t->want = 1;
  t->left = 0;
  sound_at(SFX_DOOR_WOOD_OPEN, t->x, t->y, t->z + M(2), 230);
}

/* Command `room`'s turning door to close back into its frame. */
static void turning_shut(int room){
  struct Turning* t = &turning[room];
  if (!t->want) return;
  t->want = 0;
}

/* The paper of a shut door turns over: another room lies behind it. */
static void turning_over(int room){
  struct Turning* t = &turning[room];
  t->turns = 0;
  t->back = !t->back;
  dress(room);
  /* It runs round the frame once, so that whoever looks sees it. */
  int c = fx_cos(t->along);
  int s = fx_sin(t->along);
  for (int k = -3; k <= 3; ++k) for (int h = 1; h < 7; h += 2){
    if (fx_abs(k) < 2 && h < 5) continue;
    int side = CM(100) * k;
    dust_burst(t->x + BYDIR(side, c) + BYDIR(CM(12), s), t->y + BYDIR(side, s) - BYDIR(CM(12), c), t->z + M(h), leads_to(room) == PLAYROOM ? 0xBA9 : leads_to(room) == KITCHEN ? 0xADE : 0x9BE, 3, 1300);
  }
  sound_at(SFX_GOWN_CLOTH, t->x, t->y, t->z + M(3), 230);
  if (room_now == room) audio_effect(SFX_SIGN_SET, 90);
}

/* The door has fallen into its frame. It turns over only if somebody has come through it or has
 * told it to close; one that was opened and left alone stays as it was. */
static void turning_fell(int room){
  struct Turning* t = &turning[room];
  sound_at(SFX_DOOR_WOOD_CLOSE, t->x, t->y, t->z + M(2), 255);
  if (in_lobby == room) waits = 26;
  else if (t->turns) turning_over(room);
}

/* From one lobby into another, half turned round: x and y change their signs about the
 * middle, 4 m from the wall. */
static void cross_over(int from, int to){
  struct Turning* a = &turning[from];
  struct Turning* b = &turning[to];
  int lx;
  int ly;
  int turn = b->along - a->along + ANGLE_HALF;
  int c = fx_cos(b->along);
  int s = fx_sin(b->along);
  seen_from(a, pl.m.x, pl.m.y, &lx, &ly);
  lx = -lx;
  ly = M(8) - ly;
  int x = b->x + BYDIR(lx, c) - BYDIR(ly, s);
  int y = b->y + BYDIR(lx, s) + BYDIR(ly, c);
  int dz = b->z - a->z;
  int tc = fx_cos(turn);
  int ts = fx_sin(turn);
  int vx = BYDIR(pl.m.vx, tc) - BYDIR(pl.m.vy, ts);
  int vy = BYDIR(pl.m.vx, ts) + BYDIR(pl.m.vy, tc);
  int bx = pl.m.x - pl.px;
  int by = pl.m.y - pl.py;
  pl.m.x = x;
  pl.m.y = y;
  pl.m.z += dz;
  pl.px = x - (BYDIR(bx, tc) - BYDIR(by, ts));
  pl.py = y - (BYDIR(bx, ts) + BYDIR(by, tc));
  pl.pz += dz;
  pl.m.vx = vx;
  pl.m.vy = vy;
  pl.yaw = (pl.yaw + turn) & ANGLE_MASK;
  int zone = region_zone(pl.m.x, pl.m.y, player_z(pl.eye), -1, 0);
  if (zone >= 0) pl.zone = zone;
  piece_show(b->sheet[0], 0);
  piece_show(b->sheet[1], 0);
  piece_show(b->sheet[2], 1);
  /* It wears the other one, so that it turns over to the next room when it falls shut. */
  b->back = 1;
  b->turns = 1;
  a->turns = 0;
  piece_show(b->band[0], 0);
  piece_show(b->band[1], 1);
  in_lobby = to;
  crossed = 1;
  /* The dog comes along. */
  struct Beast* d = beast_find(BEAST_GOODDOG);
  if (d && beast_far(d) < M(30)){
    d->m.x = d->px = x;
    d->m.y = d->py = y;
    d->m.z = d->pz = pl.m.z;
    d->zone = (short)pl.zone;
  }
}

/* Which of the rooms a place is in. */
static int room_of(int x, int y, int z){
  if (x > M(-15) && x < M(15) && y > M(14) && y < M(58)) return HALL;
  if (x > M(-54) && x < M(-24) && y > M(14) && y < M(40) && z < M(-3)) return KITCHEN;
  if (x > M(24) && x < M(58) && y > M(16) && y < M(42) && z < M(-3)) return DINING;
  if (x > M(-17) && x < M(17) && y > M(64) && y < M(98) && z < M(6)) return PLAYROOM;
  return NOWHERE;
}

static void behind_sound(int room);

/* Track lobby presence, auto-close turning doors behind the player, and teleport seamlessly between paired lobbies. */
static void turning_tick(void){
  int room = room_of(pl.m.x, pl.m.y, pl.m.z);
  int lobby = NOWHERE;
  for (int i = 0; i < ROOMS; ++i){
    struct Turning* t = &turning[i];
    int lx;
    int ly;
    seen_from(t, pl.m.x, pl.m.y, &lx, &ly);
    int here = fx_abs(pl.m.z - t->z) < M(3) && fx_abs(lx) < CM(210);
    if (here && ly > CM(90) && ly < CM(720)) lobby = i;
    if (lobby == i && ly > CM(370) && !crossed) turning_shut(i);
    /* Behind whoever goes on it falls shut by itself. */
    if (t->want){
      int far = !(fx_abs(pl.m.z - t->z) < M(4)) || fx_near_hypot(lx, ly) > (crossed ? CM(270) : CM(430));
      t->left = far && lobby != i ? t->left + 1 : 0;
      if (t->left > (crossed ? 20 : 150)) turning_shut(i);
    }
    /* The leaf belongs to the lobby: only from there its opening may be left out. */
    g_shut[t->number] = (unsigned char)(t->level == 0 && lobby == i);
    /* It does not fall shut on whoever stands in it. */
    int between = here && ly > -CM(40) && ly < CM(150);
    int want = t->want ? 256 : between && t->level ? 110 : 0;
    if (t->level != want){
      t->level = fx_toward(t->level, want, want ? 7 : 10);
      leaf_pose(t);
      if (!t->level) turning_fell(i);
    }
  }
  if (lobby != in_lobby){
    if (lobby == NOWHERE) crossed = crossed && in_lobby != NOWHERE ? 2 : 0;
    else if (crossed != 1) crossed = 0;
    in_lobby = lobby;
  }
  /* Both leaves are shut: the lobby is another one, and its door opens. */
  if (in_lobby != NOWHERE && waits > 0 && --waits == 0){
    if (!crossed){
      cross_over(in_lobby, leads_to(in_lobby));
      waits = 14;
    } else turning_open(in_lobby, -1);
  }
  if (room != NOWHERE && room != room_now){
    /* Whoever comes some other way finds the door as it is by itself. */
    if (!crossed && turning[room].level == 0 && turning[room].back){
      turning[room].back = 0;
      turning[room].turns = 0;
      dress(room);
    }
    room_now = room;
  }
  if (crossed == 2 && in_lobby == NOWHERE && room != NOWHERE && !turning[room].want && !turning[room].level) crossed = 0;
  if (room != NOWHERE) behind_sound(room);
}

void house_play_door(int open){
  struct Turning* t = &turning[PLAYROOM];
  if (open) turning_open(PLAYROOM, 1);
  else if (t->want || t->level){
    t->turns = 1;
    turning_shut(PLAYROOM);
  } else turning_over(PLAYROOM);
}

/* A sign on one of the leaves. */
static int turning_sign(int sign, int x, int y, int z){
  for (int i = 0; i < ROOMS; ++i){
    struct Turning* t = &turning[i];
    int lx;
    int ly;
    seen_from(t, x, y, &lx, &ly);
    if (fx_abs(lx) > M(3) || z < t->z - CM(50) || z > t->z + CM(740) || ly < CM(-140) || ly > M(8)) continue;
    int far = ly > M(5);
    if (sign == SIGN_OPEN || sign == SIGN_PUSH || sign == SIGN_PULL){
      if (far){
        /* The other end: one door at a time. */
        if (t->want) turning_shut(i);
        else if (!waits && in_lobby == i) waits = 10;
        if (in_lobby == i) crossed = 0;
      } else turning_open(i, in_lobby == i ? -1 : 1);
      return 1;
    }
    if (sign == SIGN_CLOSE){
      if (in_lobby == i) turning_shut(i);
      else if (t->want || t->level){
        t->turns = 1;
        turning_shut(i);
      } else turning_over(i);
      return 1;
    }
    if (sign == SIGN_FIRE && !far){
      /* It will not burn: the paper only curls, and there it is again. */
      dust_burst(x, y, z, 0x345, 10, 1600);
      return 1;
    }
  }
  return 0;
}

/* ---- The evening ---- */

/* The clock's hand goes round a level axis that points at whoever looks at it. */
static void hand_pose(void){
  if (hand < 0) return;
  g_piece[hand].how = PIECE_TIPPED;
  g_piece[hand].yaw = ANGLE_QUARTER;
  g_piece[hand].tip = hand_at & ANGLE_MASK;
}

/* Swap the hall's lit and dark window pieces when bedtime strikes. */
static void windows_show(int lit){
  piece_show(region_piece("HallWin0_on"), lit);
  piece_show(region_piece("HallWin1_on"), lit);
  piece_show(region_piece("HallWin0_off"), !lit);
  piece_show(region_piece("HallWin1_off"), !lit);
}

static void evening_begin(void){
  int night = done("Bedtime");
  /* What waits for all three forgets how many there were; they do not. */
  int waits_for = thing_named("Bedtime");
  if (waits_for >= 0 && !night) items[waits_for].p[0] = evening();
  hand = region_piece("ClockHand");
  hand_at = evening() * (ANGLE_QUARTER / 3);
  hand_pose();
  strikes = 0;
  hall_blue = 0;
  candle_wait = 0;
  windows = night ? 0 : 16;
  up_lamps = night ? 16 : 0;
  windows_show(!night);
  g_style[STYLE_WINDOWS] = (unsigned char)windows;
  g_style[STYLE_UP] = (unsigned char)up_lamps;
}

/* In the hall the night has a colour: what no lamp reaches is blue, not black, so that one still
 * sees where the stairs are. */
#define NIGHT_DARK 0x36221A          /* 0xBBGGRR */
static void night_tick(void){
  int in_hall = fx_abs(pl.m.x) < M(16) && pl.m.y > M(2) && pl.m.y < M(66) && pl.m.z < M(23);
  int want = in_hall && strikes < 4 && done("Bedtime");
  if (want == hall_blue) return;
  hall_blue = want;
  if (want) realm_light(NIGHT_DARK, -1, 150);
  else realm_light(-1, -1, 60);
}

/* Step the hall clock hand toward the current evening count and toll the bedtime bell while dimming windows. */
static void evening_tick(void){
  night_tick();
  int to = evening() * (ANGLE_QUARTER / 3);
  if (hand_at != to){
    /* In jerks, as clocks go. */
    if (g_ticks % 16 == 0){
      hand_at = fx_toward(hand_at, to, 182);
      hand_pose();
      sound_at(SFX_WHEEL_ROLL, 0, M(57), M(7), 60);
    }
  }
  if (strikes && --strike_wait <= 0){
    strikes -= 1;
    strike_wait = 78;
    audio_effect(SFX_BELL, room_now == HALL ? 255 : 130);
    candle_i = 7 - strikes;
    candle_wait = 24;
    /* With every stroke it gets darker by two. */
    windows = fx_max(windows - 2, 0);
    if (strikes < 4) up_lamps = 16 - strikes * 4;
    g_style[STYLE_WINDOWS] = (unsigned char)windows;
    g_style[STYLE_UP] = (unsigned char)up_lamps;
    if (strikes == 4) windows_show(0);
    if (strikes == 0) audio_layers(4 | 1);
  }
  if (candle_wait && --candle_wait == 0){
    int cx = -M(12) - CM(20) + candle_i * CM(140);
    int cy = CM(4030);
    int cz = cx + CM(770);
    /* Carry the eye toward each stair candle after its stroke. */
    if (room_now == HALL) audio_effect(SFX_CANDLE_LIGHT, 155);
    else sound_at(SFX_CANDLE_LIGHT, cx, cy, cz, 190);
  }
}

/* ---- The kitchen ---- */

#define STOVE_X M(-46)
#define STOVE_Y (M(29) + CM(30))
#define POT_X (M(-50) - CM(10))
#define POT_Y (M(29) + CM(20))

/* Initialize the kitchen stove fire light and calm all porridge if supper is already finished. */
static void supper_begin(void){
  int cold = done("KitchenDone");
  light_stove = region_light("StoveFire");
  stove = cold ? 0 : 16;
  pot_wait = 300;
  piece_show(region_piece("StoveGlow"), !cold);
  if (cold) for (int i = 0; i < BEASTS_MAX; ++i) if (beasts[i].kind == BEAST_PORRIDGE) beast_mood(&beasts[i], MOOD_CALM);
}

/* Quench the boiling pot with a burst of steam, crust over all living porridge, and mark KitchenDone. */
static void supper_over(void){
  if (done("KitchenDone")) return;
  sound_at(SFX_GREAT_STEAM, POT_X, POT_Y, M(-6), 200);
  for (int i = 0; i < 26; ++i) spark_new(STOVE_X - (i * 7919 & 0x3FFFF), STOVE_Y + (i * 104729 & 0x3FFFF) - 131072, M(-12) + (i * 611953 & 0x3FFFF), 0, 0, 1500 + (i & 3) * 400, 90, 150, 0x333, SPARK_FLOAT);
  for (int i = 0; i < BEASTS_MAX; ++i) if (beasts[i].kind == BEAST_PORRIDGE && beasts[i].mood != MOOD_DEAD){
    beast_mood(&beasts[i], MOOD_CALM);
    sound_at(SFX_PORRIDGE_CRUST, beasts[i].m.x, beasts[i].m.y, beasts[i].m.z, 200);
  }
  tell_named("KitchenDone", 1);
  audio_moment(MOMENT_SECRET, 0);
}

/* Flicker or extinguish the stove light and boil new porridge creatures out of the pot while the player is in the kitchen. */
static void supper_tick(void){
  int cold = done("KitchenDone");
  if (light_stove >= 0){
    if (cold && stove && g_ticks % 7 == 0) stove -= 1;
    int k = stove;
    if (k > 12) k -= (g_ticks * 5 % 29 < 5) + (g_ticks / 6 % 5 == 0);
    g_style[g_region.lights[light_stove].style] = (unsigned char)k;
    if (cold && stove == 6) piece_show(region_piece("StoveGlow"), 0);
  }
  if (cold || room_now != KITCHEN || room_of(pl.m.x, pl.m.y, pl.m.z) != KITCHEN) return;
  /* It boils over, again and again, until somebody does something about it. */
  if (g_ticks % 5 == 0) spark_new(POT_X + (g_ticks * 7919 & 0x1FFFF) - 65536, POT_Y + (g_ticks * 104729 & 0x1FFFF) - 65536, M(-5), 0, 0, 1100, 70, 110, 0x222, SPARK_FLOAT);
  if (--pot_wait > 0) return;
  int many = 0;
  for (int i = 0; i < BEASTS_MAX; ++i) many += beasts[i].kind == BEAST_PORRIDGE && beasts[i].mood < MOOD_CALM;
  pot_wait = 540;
  if (many >= 6) return;
  struct Beast* b = beast_new(BEAST_PORRIDGE, STOVE_X + CM(60), POT_Y + (g_ticks & 1 ? M(2) : -M(3)), M(-6), 0, -1);
  if (!b) return;
  b->m.ground = 0;
  b->m.vx = 3000;
  b->m.vz = 2500;
  beast_mood(b, MOOD_LOOK);
  sound_at(SFX_PORRIDGE_SWELL, POT_X, POT_Y, M(-6), 230);
}

/* Signs at the kitchen stove or pot: COLD/SLEEP/CLOSE/DARK end supper; FIRE/WAKE/OPEN stoke the next boil-over. */
static int supper_sign(int sign, int x, int y, int z){
  int at_fire = fx_near_hypot(x - STOVE_X, y - STOVE_Y) < M(3) && z < M(-9);
  int at_pot = fx_near_hypot(x - POT_X, y - POT_Y) < CM(420) && z > M(-9) && z < M(-3);
  if ((!at_fire && !at_pot) || z > M(-3) || done("KitchenDone")) return 0;
  if (sign == SIGN_COLD || sign == SIGN_SLEEP || (sign == SIGN_CLOSE && at_pot) || (sign == SIGN_DARK && at_fire)){
    supper_over();
    return 1;
  }
  if (sign == SIGN_FIRE || sign == SIGN_WAKE || sign == SIGN_OPEN){
    pot_wait = 1;
    flare(STOVE_X, STOVE_Y, M(-11), M(12), 420, 170, 50, 60, pl.zone);
    return 1;
  }
  return 0;
}

/* ---- The guests ---- */

#define CHAIR_X M(34)
#define CHAIR_Y (M(30) + CM(50))
#define CHAIR_Z M(-14)
static int seated;                   /* ticks the player has been sitting in the empty chair */
static int broken;                   /* guests that lie in pieces */

/* All of them are at table again; nobody has seen them go. */
static void guests_sit(void){
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    if (b->kind != BEAST_GUEST || b->mood == MOOD_DEAD) continue;
    b->m.x = b->px = b->home_x;
    b->m.y = b->py = b->home_y;
    b->m.z = b->pz = b->home_z;
    b->m.vx = 0;
    b->m.vy = 0;
    if (b->thing >= 0) b->yaw = thing_at(b->thing)->yaw << 4;
    b->p[2] = 0;
    beast_mood(b, MOOD_CALM);
    beast_anim(b, GUEST_SIT_TURN, 0);
  }
}

/* Whoever sits down with them, small as the chair wants it, is a guest too: the light goes, and
 * when it comes back everybody is in their place and there is a bowl on the table. */
static void guests_tick(void){
  if (done("DiningDone")){
    if (seated && seated < 2000) seated += 1;
    g_style[STYLE_TEA] = 16;
    return;
  }
  int sits = pl.crouch && !pl.dead && fx_near_hypot(pl.m.x - CHAIR_X, pl.m.y - CHAIR_Y) < CM(85) && fx_abs(pl.m.z - CHAIR_Z) < M(1);
  int over = broken >= 5;
  if (!sits && !over && seated < 70){
    seated = 0;
    return;
  }
  seated += 1;
  /* The lamps over the table go out for a moment. */
  g_style[STYLE_TEA] = (unsigned char)(seated < 70 ? 16 : seated < 100 ? fx_max(16 - (seated - 70) / 2, 0) : seated < 150 ? 0 : fx_min((seated - 150) / 3, 16));
  if (seated == 40) sound_at(SFX_GUEST_SAUCER, CHAIR_X + M(6), CHAIR_Y, CHAIR_Z + M(1), 220);
  if (seated == 70){
    realm_light(0x020204, 460, 26);
    pl.safe = fx_max(pl.safe, 200);
    if (sits) pl.held = 150;
    sound_at(SFX_GUEST_SCRAPE, CHAIR_X + M(3), CHAIR_Y, CHAIR_Z + M(1), 200);
  } else if (seated > 70 && seated < 130 && seated % 11 == 0) sound_at(SFX_GUEST_SCRAPE, CHAIR_X + M(2 + seated % 7), CHAIR_Y + (seated & 1 ? M(2) : -M(2)), CHAIR_Z, 220);
  else if (seated == 134) guests_sit();
  else if (seated == 150){
    realm_light(-1, -1, 60);
    sound_at(SFX_BOWL, CHAIR_X + M(1), CHAIR_Y, CHAIR_Z + M(1), 255);
  } else if (seated == 215){
    tell_named("DiningDone", 1);
    if (!over){
      /* One was good to them. */
      st.kind |= 1 << BEAST_GUEST;
      audio_moment(MOMENT_KIND, 0);
      pl.flames = flames_most();
      pl.breath = breath_most();
    } else audio_moment(MOMENT_SECRET, 0);
  }
}

/* The bowl that has been put before them, too hot; and a warm light over the table. */
static void guests_draw(struct Frame* f){
  if (seated < 150 || broken >= 5) return;
  draw_figure(f, FIG_BOWL, 0, 0, CHAIR_X + CM(135), CHAIR_Y, CHAIR_Z + CM(82), 0, pl.zone);
  if (g_ticks % 9 == 0) spark_new(CHAIR_X + CM(135), CHAIR_Y, CHAIR_Z + M(1), 0, 0, 500, 60, 34, 0x222, SPARK_FLOAT);
  if (seated < 700) glim_add(f, CHAIR_X + CM(150), CHAIR_Y, CHAIR_Z + CM(170), M(4), 240, 170, 80, pl.zone);
}

/* ---- Where she was made ---- */

/* The first tries stand on their stands, stiff, one behind the other. When somebody has gone
 * past them, they come down. */
static int makers_wait;

/* Look up the i-th mannequin stand thing (Maker1..Maker3) in the upstairs workshop. */
static int maker(int i){
  char name[8];
  char* s = "Maker";
  int n = 0;
  while (*s) name[n++] = *s++;
  name[n++] = (char)('1' + i);
  name[n] = 0;
  return thing_named(name);
}

/* Wake each upstairs workshop gown stand from behind once the player walks past it. */
static void makers_tick(void){
  if (g_ticks % 4 || pl.m.z < M(9) || pl.m.z > M(15) || pl.m.y > M(90) || pl.m.x < M(24) || pl.m.y < M(68)) return;
  if (makers_wait > 0){
    makers_wait -= 4;
    return;
  }
  /* The one behind one's back first. */
  for (int i = 0; i < 3; ++i){
    int k = maker(i);
    if (k < 0 || items[k].beast >= 0) continue;
    if (pl.m.x < items[k].x + M(4)) return;
    tell_all(thing_at(k)->name, 1);
    makers_wait = 260;
    if (items[k].beast >= 0){
      struct Beast* b = &beasts[items[k].beast];
      beast_mood(b, MOOD_LOOK);
      b->seen_x = pl.m.x;
      b->seen_y = pl.m.y;
      b->seen_z = pl.m.z;
      b->seen_ago = 0;
    }
    sound_at(SFX_GOWN_CLOTH, items[k].x, items[k].y, items[k].z, 255);
    return;
  }
}

/* Draw still, scaled gown figures standing on any workshop stands not yet awakened. */
static void makers_draw(struct Frame* f){
  static int anim[3] = {GOWN_ROCK, GOWN_SEARCH, GOWN_SEE};
  static int at[3] = {0, 16, 34};
  static int size[3] = {218, 294, 371};
  if (pl.m.z < M(8) || pl.m.y > M(92)) return;
  for (int i = 0; i < 3; ++i){
    int k = maker(i);
    if (k < 0 || items[k].beast >= 0) continue;
    struct FigureDraw* d = draw_figure(f, FIG_GOWN, anim[i], at[i], items[k].x, items[k].y, items[k].z, ANGLE_QUARTER * 3, thing_at(k)->zone);
    if (d) d->scale = (short)size[i];
  }
}

/* ---- The lamps of the landing ---- */

/* A hanging lamp has two shades, one that shines and one that does not. */
static void shade_show(char* name){
  int l = region_light(name);
  if (l < 0) return;
  int lit = g_style[g_region.lights[l].style] > 4;
  char* s = lit ? "lit" : "out";
  int show = piece_called(name, s, NULL);
  int hide = piece_called(name, lit ? "out" : "lit", NULL);
  if (show >= 0 && g_piece[show].how == PIECE_AWAY){
    piece_show(show, 1);
    piece_show(hide, 0);
  }
}

void house_shade(char* name, int bright){
  int l = region_light(name);
  if (l < 0) return;
  g_style[g_region.lights[l].style] = (unsigned char)bright;
  shade_show(name);
}

/* Draw the inverted ceiling standing lamps in the hall and the floor lamp beside Mother's chair. */
static void lamps_draw(struct Frame* f){
  /* Two that stand on the ceiling of the hall, for whoever walks there. */
  if (pl.m.y > M(2) && pl.m.y < M(66)) for (int i = -1; i <= 1; i += 2){
    int hx = i * (M(3) + CM(40));
    int hy = M(56) + CM(60);
    struct FigureDraw* h = draw_figure(f, FIG_STANDING_LAMP, up_lamps > 4 ? 0 : 1, 0, hx, hy, M(22), 0, thing_at(thing_named("StairToNothing"))->zone);
    if (h){
      h->scale = 640;
      h->tip = -32768;
      h->light = draw_light_at(hx, hy - M(1), M(17), h->zone);
    }
    if (up_lamps) glow_add(f, hx, hy, M(18), 260, dimmed_colour(0xC85, up_lamps / 2), GLOW_ROUND, 0);
  }
  int l = region_light("LampChair");
  if (pl.m.z < M(9) || pl.m.y < M(94) || l < 0) return;
  int lit = g_style[g_region.lights[l].style];
  int x = M(16) + CM(20);
  int y = M(114) + CM(60);
  struct FigureDraw* d = draw_figure(f, FIG_STANDING_LAMP, lit > 3 ? 0 : 1, 0, x, y, M(15), 0, pl.zone);
  if (d) d->scale = 665;
  if (lit > 3) glow_add(f, x, y, M(15) + CM(400), 300, dimmed_colour(0x48C, lit / 2), GLOW_ROUND, 0);
}

/* With every stroke of eight a pair of candles begins to burn on the banisters of the stairs that
 * lead to nothing, from their foot to their end: from every side of the hall one row is seen. */
#define CANDLES 8

/* All that burn by now: as many as the clock has struck, or all of them on later visits. */
static void candles_draw(struct Frame* f){
  int lit = done("Bedtime") ? CANDLES - strikes : 0;
  if (!lit || pl.m.y < M(2) || pl.m.y > M(66) || pl.m.z > M(23)) return;
  int zone = thing_at(thing_named("StairToNothing"))->zone;
  for (int i = 0; i < 2 * lit; ++i){
    int k = i / 2;
    int x = -M(12) - CM(20) + k * CM(140);
    int y = M(43) + (i % 2 ? CM(268) : -CM(268));
    int foot = x + M(5) + CM(236);
    int bright = 12 + (fx_sin(g_ticks * (900 + i * 90) + i * 9000) >> 13) + (fx_sin(g_ticks * 2300 + i * 21000) >> 13);
    if (f->strokes < STROKES_MAX){
      struct Stroke* w = &f->stroke[f->strokes++];
      w->x0 = w->x1 = x;
      w->y0 = w->y1 = y;
      w->z0 = foot;
      w->z1 = foot + CM(26);
      w->size = 11;
      w->colour = (short)(0x9CD | STROKE_COVERS);
      w->over = 0;
    }
    glow_add(f, x, y, foot + CM(36), 26, dimmed_colour(0x6CF, bright), GLOW_ROUND, 0);
    glow_add(f, x, y, foot + CM(38), 150, dimmed_colour(0x125, bright), GLOW_ROUND, 0);
    /* One light for a pair; the first also shows where the stairs begin. */
    if (i % 2 == 0 && (k == 0 || k % 3 == 2)) glim_add(f, x - (k ? 0 : CM(80)), M(43), foot + CM(70), k ? M(5) : M(6), 17 * bright, 11 * bright, 5 * bright, zone);
  }
}

/* ---- The front ---- */

/* She drew two windows. One is dark until the Sea is done, the other until the Wood is; when
 * there is light in both, the door opens and the smoke begins to rise.
 * What has been seen to happen is remembered in the first word of the place: a bit for each
 * window, and one for the door. */
#define FRONT_DOOR 4
#define SMOKE_STEPS 26
static int glass[2];                 /* how bright they are, 0..16 */
static int front_wait;
static int asked;                    /* ticks since somebody spoke to the door that is shut, counting down */
static int window_x[2] = {-629146, 642253};
static int window_z[2] = {1068237, 1114112};

/* Return 1 when the region tied to front window k (0 Sea, 1 Wood) is completed. */
static int place_done(int k){ return (st.flags & (k ? SAVED_WOOD : SAVED_SEA)) != 0; }

/* Update front window k's lit/dark pane pieces and exterior light style from glass[k]. */
static void glass_show(int k){
  int lit = glass[k] > 0;
  piece_show(region_piece(k ? "FrontWin_wood_on" : "FrontWin_sea_on"), lit);
  piece_show(region_piece(k ? "FrontWin_wood_off" : "FrontWin_sea_off"), !lit);
  int l = region_light(k ? "Front_wood" : "Front_sea");
  if (l >= 0) g_style[g_region.lights[l].style] = (unsigned char)glass[k];
}

/* Return 1 once the front red door of the House stands open. */
static int red_open(void){
  int t = thing_named("Red");
  return t >= 0 && items[t].state == 1;
}

/* Restore previously seen front-window lights, red door state, and painted chimney smoke on entry. */
static void front_begin(void){
  int* own = region_own();
  for (int k = 0; k < 2; ++k){
    glass[k] = place_done(k) && own[0] >> k & 1 ? 16 : 0;
    glass_show(k);
  }
  if (own[0] & FRONT_DOOR && !red_open()) tell_named("Red", 1);
  piece_show(region_piece("Smoke"), !(own[0] & FRONT_DOOR));
  front_wait = 0;
  asked = 0;
}

/* Somebody stands in the valley, where one sees the house. */
static int before_house(void){ return pl.m.y > -M(78) && pl.m.y < 0 && pl.m.z < M(30) && !pl.dead && !game_fading(); }

/* Light each earned front window in view of the valley, then open the red door once both shine. */
static void front_tick(void){
  int* own = region_own();
  if (asked) asked -= 1;
  for (int k = 0; k < 2; ++k){
    if (!(own[0] >> k & 1) || glass[k] == 16) continue;
    /* It catches, goes out again, catches. */
    if (g_ticks % 7 == 0) glass[k] = glass[k] == 5 && g_ticks % 3 ? 2 : fx_min(glass[k] + 1, 16);
    glass_show(k);
    return;
  }
  if (own[0] & FRONT_DOOR || !before_house()) return;
  front_wait += 1;
  if (front_wait < 75) return;
  for (int k = 0; k < 2; ++k){
    if (!place_done(k) || own[0] >> k & 1) continue;
    own[0] |= 1 << k;
    front_wait = 0;
    glass[k] = 1;
    glass_show(k);
    audio_effect(SFX_LIGHT_ON, 200);
    audio_moment(MOMENT_SECRET, 0);
    return;
  }
  if (own[0] != 3 || front_wait < 110) return;
  own[0] |= FRONT_DOOR;
  tell_named("Red", 1);
  audio_effect(SFX_DOOR_GREAT_OPEN, 160);
  piece_show(region_piece("Smoke"), 0);
}

/* The door does not answer; but the dark window does, a little, in the colour that it lacks. */
static int front_sign(int sign, int x, int y, int z){
  if (red_open() || fx_abs(x) > M(4) || y < -M(3) || y > M(1) || z > M(9)) return 0;
  if (sign != SIGN_OPEN && sign != SIGN_PUSH && sign != SIGN_PULL && sign != SIGN_WAKE && sign != SIGN_FIRE) return 0;
  asked = 150;
  sound_at(SFX_GLASS, x, y, z + M(12), 150);
  return 1;
}

/* Draw dark-window colour hints, tiny silhouettes crossing lit panes, and rising chalk chimney smoke. */
static void front_draw(struct Frame* f){
  int* own = region_own();
  if (pl.m.y > 0 || pl.m.z > M(40)) return;
  int zone = pl.zone;
  for (int k = 0; k < 2; ++k){
    int x = window_x[k];
    int z = window_z[k];
    if (glass[k] == 0){
      if (!asked) continue;
      int bright = fx_min(fx_min(asked, 150 - asked), 40) / 4;
      glow_add(f, x, -M(1), z, 900, dimmed_colour(k ? 0x27A : 0x783, bright), GLOW_ROUND, 0);
      continue;
    }
    if (glass[k] < 12 || pl.m.y < -M(58)) continue;
    /* Behind the glass something small goes by, stays away for a while, comes back. */
    int at = g_ticks % 780 - 60;
    if (at < 0 || at > 420) continue;
    int back = g_ticks / 780 & 1;
    int along = (at - 210) * (k ? 940 : 900);
    int bx = x + (back ? -along : along);
    int bz = z + (fx_sin(g_ticks * (k ? 300 : 180)) << 2) + (k ? CM(40) : -CM(60));
    struct FigureDraw* d = draw_figure(f, k ? FIG_BIRD : FIG_FISH, 0, g_ticks, bx, -CM(30), bz, back ? ANGLE_HALF : 0, zone);
    if (d){
      d->look = LOOK_TINTED;
      d->much = 255;
      d->tint = k ? 60u << 1 | 34u << 11 | 20u << 21 : 8u << 1 | 52u << 11 | 62u << 21;
      d->scale = k ? 260 : 330;
    }
  }
  if (!(own[0] & FRONT_DOOR)) return;
  /* Chalk smoke that rises: the line winds, and the bends travel up along it. */
  int px = M(11);
  int pz = M(43) + CM(80);
  for (int i = 1; i <= SMOKE_STEPS && f->strokes < STROKES_MAX; ++i){
    int wide = CM(14 * i);
    int nx = M(11) + CM(26 * i) + BYDIR(wide, fx_sin(i * 6200 - g_ticks * 260));
    int nz = M(43) + CM(80) + CM(34 * i);
    struct Stroke* w = &f->stroke[f->strokes++];
    w->x0 = px;
    w->y0 = w->y1 = CM(20);
    w->z0 = pz;
    w->x1 = nx;
    w->z1 = nz;
    w->size = 48;
    w->colour = (short)dimmed_colour(0xABB, 13 - i * 10 / SMOKE_STEPS);
    w->over = 0;
    px = nx;
    pz = nz;
  }
}

/* ---- Pictures in chalk ---- */

/* The rooms as somebody drew them on the doors that lead there: a bowl with steam, a cup, a horse
 * on rockers, for the hall its clock, for the study a book, and a bed for what is upstairs.
 * Pairs of places, right and up; PEN: from there on another line. The clock's hand is drawn
 * where it stands now. */
#define PEN 99
#define MARK_MOST 60
#define MARKS 6
static signed char mark_line[MARKS][MARK_MOST] = {
  {-14, 8, -11, 0, -6, -5, 6, -5, 11, 0, 14, 8, -14, 8, PEN, 0, -5, 12, -7, 16, -4, 20, -6, 24, PEN, 0, 5, 12, 3, 16, 6, 20, 4, 24, PEN, PEN},
  {-10, 9, -7, -6, 5, -6, 8, 9, -10, 9, PEN, 0, 7, 6, 13, 5, 12, -1, 6, -2, PEN, 0, -14, -9, 12, -9, PEN, PEN},
  {-17, -7, -8, -12, 8, -12, 17, -7, PEN, 0, -8, -12, -7, 0, PEN, 0, 8, -12, 6, 0, PEN, 0, -9, 0, -10, 7, 3, 6, 7, 16, 11, 16, 16, 11, 14, 8, 9, 9, 7, 0, -9, 0, PEN, 0, -10, 7, -15, 1, PEN, PEN},
  {14, 3, 10, 13, 0, 17, -10, 13, -14, 3, -10, -7, 0, -11, 10, -7, 14, 3, PEN, 0, -8, -2, -12, -4, PEN, PEN},
  {0, -6, 0, 8, -8, 11, -15, 8, -15, -6, -8, -3, 0, -6, 8, -3, 15, -6, 15, 8, 8, 11, 0, 8, PEN, 0, -12, 5, -4, 6, PEN, 0, -12, 1, -4, 2, PEN, 0, 4, 6, 12, 5, PEN, 0, 4, 2, 12, 1, PEN, PEN},
  {-16, 14, -16, -10, PEN, 0, -16, -3, 15, -3, PEN, 0, 15, 5, 15, -10, PEN, 0, -14, -3, -14, 3, -7, 3, -6, -3, PEN, 0, -6, 2, 14, 2, PEN, PEN},
};
#define CLOCK_UP 3                   /* its axle, over the middle of the picture */

/* One line of such a picture. */
static void mark_stroke(struct Frame* f, int* at, int* right, int* up, int unit, int size, int colour, int u0, int v0, int u1, int v1){
  if (f->strokes >= STROKES_MAX) return;
  struct Stroke* w = &f->stroke[f->strokes++];
  w->x0 = at[0] + BYDIR(u0 * unit, right[0]) + BYDIR(v0 * unit, up[0]);
  w->y0 = at[1] + BYDIR(u0 * unit, right[1]) + BYDIR(v0 * unit, up[1]);
  w->z0 = at[2] + BYDIR(u0 * unit, right[2]) + BYDIR(v0 * unit, up[2]);
  w->x1 = at[0] + BYDIR(u1 * unit, right[0]) + BYDIR(v1 * unit, up[0]);
  w->y1 = at[1] + BYDIR(u1 * unit, right[1]) + BYDIR(v1 * unit, up[1]);
  w->z1 = at[2] + BYDIR(u1 * unit, right[2]) + BYDIR(v1 * unit, up[2]);
  w->size = (short)size;
  w->colour = (short)colour;
  w->over = 0;
}

void house_mark(struct Frame* f, int mark, int* at, int* right, int* up, int unit, int size, int colour){
  signed char* p = mark_line[mark];
  int pen = 0;
  for (int i = 0; i + 1 < MARK_MOST; i += 2){
    if (p[i] == PEN){
      if (p[i + 1] == PEN) break;
      pen = 0;
      continue;
    }
    if (pen) mark_stroke(f, at, right, up, unit, size, colour, p[i - 2], p[i - 1], p[i], p[i + 1]);
    pen = 1;
  }
  if (mark != MARK_CLOCK) return;
  /* The hand of the real one starts a sixth of a turn below level and goes a twelfth a room. */
  int a = -DEGREES(60) - hand_at;
  mark_stroke(f, at, right, up, unit, size, colour, 0, CLOCK_UP, fx_cos(a) * 10 >> 14, CLOCK_UP + (fx_sin(a) * 10 >> 14));
}

/* Whether all is well in the kitchen, the dining room or the playroom, 0..2. */
static int room_well(int k){ return done(k == 0 ? "KitchenDone" : k == 1 ? "DiningDone" : "PlayDone"); }

/* What is done is gold and thick; what is not is a thin grey line that is easily missed until
 * one asks for it. */
#define DONE_COLOUR 0x4CF
#define DONE_SIZE 13
#define LEFT_SIZE 7

/* On the leaves of the turning doors, for whoever is in the room: what lies behind. The clock is
 * white like the others until all three are gold: then it is time for it. */
static void behind_draw(struct Frame* f){
  static int up[3] = {0, 0, 16384};
  static int sill[4] = {0x6CB, 0x37F, 0x6BF, 0xD95};
  for (int i = 0; i < ROOMS; ++i){
    struct Turning* t = &turning[i];
    int lx;
    int ly;
    if (t->level || room_now != i || in_lobby != NOWHERE || fx_abs(pl.m.z - t->z) > M(12)) continue;
    seen_from(t, pl.m.x, pl.m.y, &lx, &ly);
    if (ly > 0) continue;
    int to = leads_to(i);
    int c = fx_cos(t->along);
    int s = fx_sin(t->along);
    int right[3];
    int at[3];
    int well = to == HALL ? evening() == 3 : room_well(to - KITCHEN);
    right[0] = c;
    right[1] = s;
    right[2] = 0;
    at[0] = t->x - BYDIR(CM(63), s);
    at[1] = t->y + BYDIR(CM(63), c);
    at[2] = t->z + CM(300);
    house_mark(f, to == HALL ? MARK_CLOCK : MARK_BOWL + to - KITCHEN, at, right, up, CM(5), well ? DONE_SIZE : LEFT_SIZE + 2, well ? DONE_COLOUR : 0xBCC);
    /* Its light under the leaf: a fire, a lamp over a cloth, candles, stars. */
    int k = 12 + (fx_sin(g_ticks * (to == KITCHEN ? 1700 : 190) + i * 9000) >> 13) + (fx_sin(g_ticks * 430) >> 13);
    int x = t->x - BYDIR(CM(60), s);
    int y = t->y + BYDIR(CM(60), c);
    if (f->strokes < STROKES_MAX){
      struct Stroke* w = &f->stroke[f->strokes++];
      w->x0 = x - BYDIR(CM(118), c);
      w->y0 = y - BYDIR(CM(118), s);
      w->x1 = x + BYDIR(CM(118), c);
      w->y1 = y + BYDIR(CM(118), s);
      w->z0 = w->z1 = t->z + CM(4);
      w->size = 10;
      w->colour = (short)dimmed_colour(sill[to], k);
      w->over = 0;
    }
    int hue = sill[to];
    glim_add(f, x + BYDIR(CM(70), s), y - BYDIR(CM(70), c), t->z + CM(20), M(3), (hue & 15) * k, (hue >> 4 & 15) * k, (hue >> 8 & 15) * k, pl.zone);
  }
}

/* What can be heard through a turning door, now and then, by whoever stands near it:
 * dull through oak, unmistakable at 3 m, faded smoothly to nothing by 11 m. */
static void behind_sound(int i){
  struct Turning* t = &turning[i];
  int to = leads_to(i);
  int far = fx_near_hypot(pl.m.x - t->x, pl.m.y - t->y);
  if (t->level || far >= M(11)) return;
  int k = fx_clamp((M(11) - far) * 256 / M(8), 0, 256);
  int gain = (k * k) >> 8;
  int z = t->z + M(2);
  if (to == HALL) hum_at(HUM_CLOCK, t->x, t->y, z, (125 * gain) >> 8);
  if (g_ticks % 130 != 60) return;
  if (to == KITCHEN) sound_at(done("KitchenDone") ? SFX_BOWL : SFX_BEHIND_KITCHEN, t->x, t->y, z, ((done("KitchenDone") ? 55 : 145) * gain) >> 8);
  else if (to == DINING) sound_at(SFX_BEHIND_DINING, t->x, t->y, z, (140 * gain) >> 8);
  else if (to == PLAYROOM) sound_at(done("PlayDone") ? SFX_GLASS : SFX_BEHIND_PLAY, t->x, t->y, z, ((done("PlayDone") ? 50 : 145) * gain) >> 8);
}

/* ---- What the door above waits for ---- */

static int above_asked;              /* ticks since somebody spoke to it, counting down */

/* Return 1 once the ceiling door above the hall (UpLeaf) is open. */
static int above_open(void){
  int t = thing_named("UpLeaf");
  return t < 0 || items[t].state == 1;
}

/* Spoken to, it shows which of them are still missing. */
static int above_sign(int sign, int x, int y, int z){
  if (fx_abs(x) > M(3) || y < M(55) || y > M(60) || z < M(15) || above_open()) return 0;
  if (sign != SIGN_OPEN && sign != SIGN_PUSH && sign != SIGN_PULL && sign != SIGN_WAKE) return 0;
  above_asked = 150;
  sound_at(SFX_GLASS, x, y, z, 130);
  return 1;
}

/* The three rooms on its leaf, the right way up for whoever stands on the ceiling. Each turns to
 * gold when all is well there. */
static void above_draw(struct Frame* f){
  static int right[3] = {-16384, 0, 0};
  static int up[3] = {0, 0, -16384};
  if (above_asked) above_asked -= 1;
  if (pl.m.y > M(59) || pl.m.y < M(14) || pl.m.z < M(2) || above_open()) return;
  for (int k = 0; k < 3; ++k){
    int well = room_well(k);
    int at[3];
    at[0] = CM(74 - 74 * k);
    at[1] = M(58) + CM(13);
    at[2] = M(18) + CM(80);
    int colour = well ? DONE_COLOUR : 0x534;
    if (!well && above_asked) colour = dimmed_colour(0xEEE, 8 + fx_abs(above_asked % 50 - 25) / 3);
    house_mark(f, MARK_BOWL + k, at, right, up, CM(2), well ? DONE_SIZE : LEFT_SIZE, colour | STROKE_COVERS);
    if (well) glow_add(f, at[0], M(58), at[2], 110, 0x135, GLOW_ROUND, 0);
  }
}

/* ---- The mark at the end of the stairs ---- */

/* The stairs that lead to nothing end at a board on which RISE is drawn, on its head. Whatever
 * is said to it, it turns the right way round in its own colour, and somebody made of chalk
 * shows how it is done: up, over, and on along the carpet that hangs there. */
#define BOARD_LIT 26                 /* ticks until it is lit, has turned, and until somebody comes, */
#define BOARD_TURNED 72
#define CLIMBS 92                    /* begins to rise, */
#define CLIMBED 176                  /* stands above, */
#define CLIMB_GONE 300               /* and is not there any more */
#define LANDING M(3)                 /* the two carpets */
#define HANGING M(11)
#define CHALK_X CM(120)              /* where they stand, between whoever asks and the board */
static int board_asked;              /* ticks since somebody spoke to it, 0: long ago */
static int board;                    /* number of the thing */
static int board_z;

/* Find the board when the House is entered. */
static void board_begin(void){
  board = thing_named("Bracket");
  board_asked = 0;
  if (board >= 0) board_z = items[board].z;
}

/* A sign that has come to the board. */
static int board_sign(int x, int y, int z){
  if (board < 0 || fx_abs(x - M(2)) > CM(70) || fx_abs(y - M(43)) > M(2) || z < LANDING - CM(20) || z > LANDING + CM(130)) return 0;
  if (!board_asked) board_asked = 1;
  return 1;
}

/* Its sounds, and when it is over. */
static void board_tick(void){
  if (!board_asked) return;
  int t = ++board_asked;
  /* The drawing makes room for the one that moves. */
  items[board].z = t < CLIMB_GONE ? board_z - M(60) : board_z;
  if (t == 3) audio_sign(WHO_DEEP, SIGN_RISE);
  if (t == BOARD_LIT) sound_at(SFX_GOWN_CLOTH, M(2), M(43), LANDING, 145);
  if (t == BOARD_TURNED) sound_at(SFX_MAP_CHALK, CHALK_X, M(43), LANDING + M(1), 155);
  if (t == CLIMBS) sound_at(SFX_RISE_PILLAR, CHALK_X, M(43), LANDING + M(1), 100);
  if (t >= CLIMBED && t < CLIMB_GONE - 40 && (t - CLIMBED) % 22 == 0) sound_at(SFX_STEP_CARPET, CHALK_X, M(43), HANGING, 220);
  if (t >= CLIMB_GONE) board_asked = 0;
}

/* Somebody as a child draws them: a head, a line, four lines more. x, z are their middle,
 * turned by `over`; `at` steps of their legs. */
static void chalk_one(struct Frame* f, int x, int z, int over, int arms, int at, int colour){
  static signed char line[40] = {0, 24, 0, -10, 0, 16, -16, 0, 0, 16, 16, 0, 0, -10, -8, -42, 0, -10, 8, -42,
    -8, 32, 0, 24, 0, 24, 8, 32, 8, 32, 0, 41, 0, 41, -8, 32, 0, 0, 0, 0};
  int right[3];
  int up[3];
  int c = fx_cos(over);
  int s = fx_sin(over);
  int p[3];
  /* They face the eye. */
  right[0] = BYDIR(g_eye_right[0], c);
  right[1] = BYDIR(g_eye_right[1], c);
  right[2] = -s;
  up[0] = BYDIR(g_eye_right[0], s);
  up[1] = BYDIR(g_eye_right[1], s);
  up[2] = c;
  p[0] = x;
  p[1] = M(43);
  p[2] = z;
  for (int i = 0; i < 9; ++i){
    signed char* q = &line[i * 4];
    int u = q[2];
    int v = q[3];
    if (i == 1 || i == 2) v += arms * 34 / 16;
    if (i == 3 || i == 4) u = at & 1 ? u : u / 3;
    mark_stroke(f, p, right, up, CM(2), 9, colour, q[0], q[1], u, v);
  }
}

/* The sign that turns the right way round, and whoever shows what it means. */
static void board_draw(struct Frame* f){
  int t = board_asked;
  if (!t || board < 0) return;
  int at[3];
  int right[3] = {0, 0, 0};
  int up[3] = {0, 0, 0};
  int fade = fx_min(CLIMB_GONE - t, 48) / 3;
  /* From its head to its feet. */
  int k = fx_clamp((t - BOARD_LIT) * 256 / (BOARD_TURNED - BOARD_LIT), 0, 256);
  int a = ANGLE_HALF - (ANGLE_HALF * (k * k / 256 * (768 - 2 * k) / 256) >> 8);
  right[1] = -fx_cos(a);
  right[2] = fx_sin(a);
  up[1] = fx_sin(a);
  up[2] = fx_cos(a);
  at[0] = M(2) - CM(24);
  at[1] = M(43);
  at[2] = board_z;
  sign_draw(f, SIGN_RISE, at, right, up, CM(31), g_sign[SIGN_RISE].strokes * 256, dimmed_colour(g_sign[SIGN_RISE].colour, fx_min(fade, t)), 0);
  glim_add(f, at[0] - CM(60), at[1], at[2] + CM(30), M(4), g_sign[SIGN_RISE].r * fade / 14, g_sign[SIGN_RISE].g * fade / 14, g_sign[SIGN_RISE].b * fade / 14, pl.zone);
  if (t < BOARD_TURNED) return;
  int colour = dimmed_colour(0xEEE, fx_min(fade, (t - BOARD_TURNED) / 2 + 1));
  int climb = fx_clamp((t - CLIMBS) * 256 / (CLIMBED - CLIMBS), 0, 256);
  int way = climb * climb / 256 * (768 - 2 * climb) / 256;
  int low = LANDING + CM(86);
  int high = HANGING - CM(86);
  int over = fx_clamp((climb - 90) * 3, 0, 256);
  int walks = t > CLIMBED ? t - CLIMBED : 0;
  chalk_one(f, CHALK_X - walks * 1300, low + ((high - low) >> 8) * way, ANGLE_HALF * over >> 8, climb > 0 && climb < 256 ? 16 : 0, walks / 11, colour);
}

/* ---- The painted doors ---- */

/* Whoever painted them had only been told about doors. They are paper, and answer as paper:
 * a chalk line of the handle turns and falls back, the sheet bulges, a corner curls, and now
 * and then somebody knocks back. No door does the same twice in a row.
 * They are found among the faces of the region, by their picture; the way it lies on the face
 * says where its right is and its top, so that those on their heads are like the others. */
#define PAINTED_MOST 200
#define ANSWERS 4                    /* doors that answer at the same time */
#define KNOCK_WAIT 34                /* ticks until it comes, and between two */
#define KNOCK_NEXT 17
#define HALF_PICTURE 16384
/* Active paper-door reaction animation anchored to a painted door face's local basis and half-extents. */
struct Answer {
  int left;                          /* ticks, 0: free */
  int age;
  int how;
  int at[3];                         /* the middle of the sheet, 16.16 m */
  int right[3];                      /* 2.14 */
  int up[3];
  int out[3];
  int wide;                          /* half of it, cm */
  int high;
};
static struct Answer answer[ANSWERS];
static short painted[PAINTED_MOST];  /* faces */
static signed char painted_last[PAINTED_MOST];
static int paints;
static unsigned painted_chance = 77;

/* What a door does. */
#define DOES_HANDLE 0                /* it goes down and springs back */
#define DOES_AJAR 1                  /* the line of the door opens a hand's width */
#define DOES_DROP 2                  /* the handle falls to the floor */
#define DOES_KNOCK 3                 /* 3 .. 5: one, two, three knocks */
#define DOES_BULGE 6                 /* 6: from the middle, 7: upwards from the foot */
#define DOES_CURL 8                  /* 8: the lower corners, 9: the upper ones */

/* Only what does not move: the leaves of real doors wear the same pictures. */
static void painted_begin(void){
  paints = 0;
  for (int i = 0; i < ANSWERS; ++i) answer[i].left = 0;
  for (int i = 0; i < g_region.head->npiece; ++i){
    struct Piece* p = &g_region.pieces[i];
    if (p->name >= 0 || (p->flags & (PIECE_MOVES | PIECE_HIDDEN))) continue;
    for (int k = p->face; k < p->face + p->nface && paints < PAINTED_MOST; ++k){
      struct Face* a = &g_region.faces[k];
      char* s = g_region.names + g_region.tex[a->tex];
      if (a->count != 4 || strncmp(s, "door_", 5)) continue;
      painted_last[paints] = -1;
      painted[paints++] = (short)k;
    }
  }
}

/* How a sheet lies, and how large it is. */
static void painted_place(int k, struct Answer* a){
  struct Face* s = &g_region.faces[k];
  struct TexMap* m = &g_region.maps[s->map];
  struct Plane* p = &g_region.planes[s->plane];
  int u = fx_max(fx_hypot3(m->ux, m->uy, m->uz), 1);
  int v = fx_max(fx_hypot3(m->vx, m->vy, m->vz), 1);
  a->right[0] = m->ux * 16384 / u;
  a->right[1] = m->uy * 16384 / u;
  a->right[2] = m->uz * 16384 / u;
  a->up[0] = -m->vx * 16384 / v;
  a->up[1] = -m->vy * 16384 / v;
  a->up[2] = -m->vz * 16384 / v;
  a->out[0] = s->back ? -p->nx : p->nx;
  a->out[1] = s->back ? -p->ny : p->ny;
  a->out[2] = s->back ? -p->nz : p->nz;
  /* The sheet may have been cut in two when the region was built, but the picture says where its
   * middle is: 64 texels from each side of 128. Here in 1/256 texel, HALF_PICTURE. */
  int s0 = ((m->ux * s->cx + m->uy * s->cy + m->uz * s->cz) >> 8) + m->u0;
  int t0 = ((m->vx * s->cx + m->vy * s->cy + m->vz * s->cz) >> 8) + m->v0;
  int du = (HALF_PICTURE - (s0 & (2 * HALF_PICTURE - 1))) * 256 / u;
  int dv = (HALF_PICTURE - (t0 & (2 * HALF_PICTURE - 1))) * 256 / v;
  a->at[0] = FROM_UNITS(s->cx) + FROM_UNITS(du * a->right[0] >> 14) - FROM_UNITS(dv * a->up[0] >> 14);
  a->at[1] = FROM_UNITS(s->cy) + FROM_UNITS(du * a->right[1] >> 14) - FROM_UNITS(dv * a->up[1] >> 14);
  a->at[2] = FROM_UNITS(s->cz) + FROM_UNITS(du * a->right[2] >> 14) - FROM_UNITS(dv * a->up[2] >> 14);
  a->wide = HALF_PICTURE * 100 / u;
  a->high = HALF_PICTURE * 100 / v;
}

/* A place on the sheet: cm to the right, up and out from its middle. */
static void painted_at(struct Answer* a, int u, int v, int n, int* p){
  for (int k = 0; k < 3; ++k) p[k] = a->at[k] + BYDIR(CM(u), a->right[k]) + BYDIR(CM(v), a->up[k]) + BYDIR(CM(n), a->out[k]);
}

/* How far a place is beside the sheet, cm; large if it is not at this wall at all. */
static int painted_far(struct Answer* a, int x, int y, int z){
  int d[3];
  int s[3] = {0, 0, 0};
  d[0] = x - a->at[0];
  d[1] = y - a->at[1];
  d[2] = z - a->at[2];
  if (fx_abs(d[0]) > M(5) || fx_abs(d[1]) > M(5) || fx_abs(d[2]) > M(5)) return 1000;
  for (int k = 0; k < 3; ++k){
    s[0] += BYDIR(d[k], a->right[k]);
    s[1] += BYDIR(d[k], a->up[k]);
    s[2] += BYDIR(d[k], a->out[k]);
  }
  if (fx_abs(s[2]) > CM(70)) return 1000;
  return fx_max(fx_abs(s[0]) * 25 / 16384 - a->wide, 0) + fx_max(fx_abs(s[1]) * 25 / 16384 - a->high, 0);
}

/* Pick a paper-door reaction (handle turn, ajar, drop, knocks, bulge, or curl) suited to `sign` and unlike `last`. */
static int painted_choose(int sign, int last){
  int how;
  do {
    int c = fx_random(&painted_chance, 6);
    if (sign == SIGN_OPEN || sign == SIGN_CLOSE) how = c == 5 ? DOES_KNOCK + fx_random(&painted_chance, 3) : c % 3;
    else if (sign == SIGN_PUSH || sign == SIGN_PULL) how = DOES_BULGE + (c & 1);
    else if (sign == SIGN_FIRE) how = DOES_CURL + (c & 1);
    else how = DOES_KNOCK + c % 3;
  } while (how == last);
  return how;
}

/* A sign that has come to one of them. */
static int painted_sign(int sign, int x, int y, int z){
  struct Answer a;
  struct Answer found;
  int best = -1;
  int nearest = 40;
  if (sign != SIGN_OPEN && sign != SIGN_CLOSE && sign != SIGN_PUSH && sign != SIGN_PULL && sign != SIGN_FIRE && sign != SIGN_WAKE && sign != SIGN_HELLO) return 0;
  for (int i = 0; i < paints; ++i){
    struct Face* s = &g_region.faces[painted[i]];
    if (fx_abs(FROM_UNITS(s->cx) - x) > M(5) || fx_abs(FROM_UNITS(s->cy) - y) > M(5) || fx_abs(FROM_UNITS(s->cz) - z) > M(5)) continue;
    painted_place(painted[i], &a);
    int far = painted_far(&a, x, y, z);
    if (far >= nearest) continue;
    nearest = far;
    best = i;
    found = a;
  }
  if (best < 0) return 0;
  /* In place of the oldest answer, or of the one that this door is giving still. */
  int k = 0;
  for (int i = 1; i < ANSWERS; ++i) if (answer[i].left < answer[k].left) k = i;
  for (int i = 0; i < ANSWERS; ++i) if (answer[i].left && answer[i].at[0] == found.at[0] && answer[i].at[1] == found.at[1] && answer[i].at[2] == found.at[2]) k = i;
  found.how = painted_choose(sign, painted_last[best]);
  /* Its other half, if it was cut, is the same door. */
  for (int i = 0; i < paints; ++i) if (g_region.faces[painted[i]].map == g_region.faces[painted[best]].map) painted_last[i] = (signed char)found.how;
  found.age = 0;
  found.left = found.how >= DOES_KNOCK && found.how < DOES_BULGE ? KNOCK_WAIT + KNOCK_NEXT * 3 + 30 : 80;
  answer[k] = found;
  if (found.how < DOES_KNOCK || found.how >= DOES_BULGE) sound_at(SFX_PAGE_TURN, found.at[0], found.at[1], found.at[2], sign == SIGN_FIRE ? 120 : 200);
  if (sign == SIGN_FIRE) sound_at(SFX_FIRE_CATCH, found.at[0], found.at[1], found.at[2], 90);
  return 1;
}

/* Paper dust from a place on it. */
static void painted_dust(struct Answer* a, int u, int v, int many){
  int p[3];
  painted_at(a, u, v, 6, p);
  dust_burst(p[0], p[1], p[2], 0xACD, many, 900);
}

/* Advance active painted-door reactions, emitting paper dust puffs and timed knocks behind the wallpaper. */
static void painted_tick(void){
  for (int i = 0; i < ANSWERS; ++i){
    struct Answer* a = &answer[i];
    if (!a->left) continue;
    a->left -= 1;
    a->age += 1;
    int t = a->age;
    int handle = a->wide * 7 / 10;
    if (a->how == DOES_HANDLE && (t == 6 || t == 24)) painted_dust(a, handle, -a->high / 12, 4);
    else if (a->how == DOES_AJAR && t == 38){
      painted_dust(a, handle, 0, 6);
      sound_at(SFX_SIGN_DUST, a->at[0], a->at[1], a->at[2], 130);
    } else if (a->how == DOES_DROP && t == 27){
      painted_dust(a, handle, 4 - a->high, 6);
      sound_at(SFX_SIGN_DUST, a->at[0], a->at[1], a->at[2], 150);
    } else if (a->how >= DOES_KNOCK && a->how < DOES_BULGE){
      int n = t - KNOCK_WAIT;
      if (n >= 0 && n % KNOCK_NEXT == 0 && n / KNOCK_NEXT <= a->how - DOES_KNOCK){
        sound_at(SFX_DOOR_KNOCK, a->at[0], a->at[1], a->at[2], 255);
        painted_dust(a, 0, a->high / 4, 5);
      }
    } else if (a->how >= DOES_BULGE && a->how < DOES_CURL && t == 14) painted_dust(a, 0, a->high, 6);
    else if (a->how >= DOES_CURL && t == 44) sound_at(SFX_PAGE_TURN, a->at[0], a->at[1], a->at[2], 130);
  }
}

/* A line of chalk between two places on the sheet, each cm right, up, out. */
static void painted_line(struct Frame* f, struct Answer* a, int u0, int v0, int n0, int u1, int v1, int n1, int colour){
  int p[3];
  int q[3];
  if (f->strokes >= STROKES_MAX) return;
  painted_at(a, u0, v0, n0, p);
  painted_at(a, u1, v1, n1, q);
  struct Stroke* w = &f->stroke[f->strokes++];
  w->x0 = p[0];
  w->y0 = p[1];
  w->z0 = p[2];
  w->x1 = q[0];
  w->y1 = q[1];
  w->z1 = q[2];
  w->size = 8;
  w->colour = (short)colour;
  w->over = 0;
}

/* Out and back with a little too much of it, 0 .. 256 .. 0. */
static int spring(int t, int out){
  if (t < out) return t * 256 / out;
  return fx_cos((t - out) * 2600) * fx_max(40 - (t - out), 0) / 2560;
}

/* How far the sheet stands off the wall in this place, cm. */
static int bulge(struct Answer* a, int u, int v){
  int over = a->how == DOES_BULGE ? 16384 - 16384 * fx_abs(v) / a->high : fx_max(fx_cos((v + a->high) * 9000 / a->high * 2 - a->age * 1100), 0);
  int across = 16384 - 11000 * fx_abs(u) / a->wide;
  int much = a->how == DOES_BULGE ? spring(a->age, 11) : fx_min(a->left * 6, 256);
  return 3 + fx_max((over >> 7) * (across >> 7) / 128 * much / 256 * 42 / 128, -2);
}

/* A line over the bulging sheet: from the front, too, one sees it bow away from the middle. */
static void bulge_line(struct Frame* f, struct Answer* a, int u0, int v0, int u1, int v1, int colour){
  int n0 = bulge(a, u0, v0);
  int n1 = bulge(a, u1, v1);
  painted_line(f, a, u0 + u0 * n0 / 90, v0 + v0 * n0 / 160, n0, u1 + u1 * n1 / 90, v1 + v1 * n1 / 160, n1, colour);
}

/* Render active painted-door chalk overlays: turning/falling handles, shaking frames, bulging lines, and curling corners. */
static void painted_draw(struct Frame* f){
  for (int i = 0; i < ANSWERS; ++i){
    struct Answer* a = &answer[i];
    int p[3];
    if (!a->left) continue;
    int t = a->age;
    int w = a->wide;
    int h = a->high;
    int colour = dimmed_colour(0xCDE, fx_min(fx_min(t * 3, a->left), 16));
    int u = w * 7 / 10;
    int v = -h / 12;
    if (a->how == DOES_HANDLE || a->how == DOES_DROP){
      /* From the knob towards the middle of the door. */
      int turn = a->how == DOES_HANDLE ? spring(t, 14) * 45 : fx_min(t, 9) * 1500;
      int down = a->how == DOES_DROP && t > 9 ? fx_min((t - 9) * (t - 9), v + h - 5) : 0;
      if (down == v + h - 5) turn = 0;
      int c = fx_cos(turn);
      int s = fx_sin(turn);
      painted_line(f, a, u, v - down, 4, u - (46 * c >> 14), v - down - (46 * s >> 14), 4, colour);
      painted_line(f, a, u, v - down + 8, 4, u, v - down - 8, 4, colour);
    } else if (a->how == DOES_AJAR || (a->how >= DOES_KNOCK && a->how < DOES_BULGE)){
      /* The line of the door: ajar, or shaking at every knock. */
      int c = 16384;
      int s = 0;
      int n = 3;
      if (a->how == DOES_AJAR){
        int open = t < 26 ? t * 130 : fx_max(3380 - (t - 26) * (t - 26) * 24, 0);
        c = fx_cos(open);
        s = fx_sin(open);
      } else {
        int k = t - KNOCK_WAIT;
        if (k < 0 || k / KNOCK_NEXT > a->how - DOES_KNOCK + 1) continue;
        n = 3 + (k / KNOCK_NEXT > a->how - DOES_KNOCK ? 0 : fx_max(9 - k % KNOCK_NEXT, 0) * (k & 1));
        colour = dimmed_colour(0xCDE, fx_max(15 - k % KNOCK_NEXT, 0));
      }
      int far = 2 * w * c >> 14;
      int off = n + (2 * w * s >> 14);
      painted_line(f, a, -w, -h + 2, n, far - w, -h + 2, off, colour);
      painted_line(f, a, -w, h, n, far - w, h, off, colour);
      painted_line(f, a, far - w, -h + 2, off, far - w, h, off, colour);
      painted_line(f, a, -w, -h + 2, n, -w, h, n, colour);
    } else if (a->how < DOES_CURL){
      for (int side = -1; side <= 1; side += 2){
        for (int k = -4; k < 4; ++k) bulge_line(f, a, side * w * 5 / 8, h * k / 4, side * w * 5 / 8, h * (k + 1) / 4, colour);
        for (int k = -2; k < 2; ++k) bulge_line(f, a, w * k / 2, side * h * 3 / 8, w * (k + 1) / 2, side * h * 3 / 8, colour);
      }
    } else {
      /* Both corners roll up and lie flat again; the fold glows like a spill. */
      int much = t < 34 ? t * 5 / 2 : fx_max(85 - (t - 34) * 4, 0);
      int up = a->how == DOES_CURL ? -1 : 1;
      if (much > 2) for (int side = -1; side <= 1; side += 2){
        int x = side * w;
        int y = up * h;
        colour = 0x27E;
        painted_line(f, a, x - side * much, y, 3, x, y - up * much, 3, colour);
        painted_line(f, a, x - side * much, y, 3, x - side * much * 3 / 4, y - up * much * 3 / 4, 3 + much / 3, colour);
        painted_line(f, a, x, y - up * much, 3, x - side * much * 3 / 4, y - up * much * 3 / 4, 3 + much / 3, colour);
      }
      painted_at(a, 0, up * h * 3 / 4, 60, p);
      glim_add(f, p[0], p[1], p[2], M(4), much * 4, much * 2, much / 2, pl.zone);
    }
  }
}

/* Which picture a bolted door wears: that of the room from which its bolt can be drawn. */
static int bolt_mark(int name){
  if (named(name, "PantryBolt")) return MARK_BOWL;
  if (named(name, "DresserBoltLeaf")) return MARK_CUP;
  if (named(name, "ShelfBolt")) return MARK_HORSE;
  if (named(name, "StudyLeaf")) return MARK_BOOK;
  return named(name, "BackBoltLeaf") ? MARK_BED : -1;
}

/* What is real has somebody's light behind it: it shows under the leaf, on the side from which
 * the bolt cannot be drawn; and there, in chalk, is where one has to come from, with a red bar
 * under it, as shut things are red on the map. */
static void sills_draw(struct Frame* f){
  for (int i = 0; i < g_region.head->nthing && i < THINGS_MAX; ++i){
    struct Thing* t = thing_at(i);
    if (t->kind != THING_DOOR || t->p[2] != 2 || items[i].state == 1) continue;
    if (fx_near_hypot(items[i].x - pl.m.x, items[i].y - pl.m.y) > M(26) || f->strokes >= STROKES_MAX) continue;
    int c = fx_cos(t->yaw << 4);
    int s = fx_sin(t->yaw << 4);
    if (items[i].piece < 0) continue;
    struct Piece* p = &g_region.pieces[items[i].piece];
    int x = FROM_UNITS((p->lo[0] + p->hi[0]) / 2) - BYDIR(CM(20), c);
    int y = FROM_UNITS((p->lo[1] + p->hi[1]) / 2) - BYDIR(CM(20), s);
    int k = 12 + (fx_sin(g_ticks * 170 + i * 9000) >> 13) + (fx_sin(g_ticks * 430) >> 13);
    int mark = bolt_mark(t->name);
    if (mark >= 0 && BYDIR(pl.m.x - x, c) + BYDIR(pl.m.y - y, s) < 0 && fx_abs(pl.m.z - items[i].z) < M(4)){
      static int up[3] = {0, 0, 16384};
      int right[3];
      int at[3];
      right[0] = s;
      right[1] = -c;
      right[2] = 0;
      at[0] = x;
      at[1] = y;
      at[2] = items[i].z + CM(200);
      house_mark(f, mark, at, right, up, CM(3), LEFT_SIZE, 0xBCC);
      mark_stroke(f, at, right, up, CM(3), 10, 0x23C, -20, -18, 20, -18);
      mark_stroke(f, at, right, up, CM(3), 10, 0x23C, 9, -14, 9, -22);
    }
    if (f->strokes >= STROKES_MAX) return;
    struct Stroke* w = &f->stroke[f->strokes++];
    w->x0 = x - BYDIR(CM(98), s);
    w->y0 = y + BYDIR(CM(98), c);
    w->x1 = x + BYDIR(CM(98), s);
    w->y1 = y - BYDIR(CM(98), c);
    w->z0 = w->z1 = items[i].z + CM(4);
    w->size = 9;
    w->colour = (short)dimmed_colour(0x6CF, k);
    w->over = 0;
    glim_add(f, x - BYDIR(CM(35), c), y - BYDIR(CM(35), s), items[i].z + CM(12), CM(230), 16 * k, 11 * k, 5 * k, pl.zone);
  }
}

/* ---- Who walks about upstairs ---- */

/* Steps on the ceiling that follow the player for a while and stop where they stop; when
 * somebody says a sign aloud, they stop at once and listen. */
static void upstairs_tick(void){
  struct Beast* m = beast_find(BEAST_MOTHER);
  if (m && (m->mood == MOOD_CALM || m->mood == MOOD_DEAD)) return;
  if (m && fx_near_hypot(m->m.x - pl.m.x, m->m.y - pl.m.y) < M(40)) return;
  int inside = pl.m.y > M(3) && pl.m.z < M(12);
  if (g_staff.sent == 1) hush = 420;
  if (hush){
    hush -= 1;
    return;
  }
  if (!inside) return;
  if (tread == 0){
    if (g_ticks % 1500 == 700){
      tread = 1;
      tread_x = pl.m.x + fx_cos(g_ticks * 77) * 40;
      tread_y = pl.m.y + fx_sin(g_ticks * 77) * 40;
    }
    hum_at(HUM_LULLABY_FAR, pl.m.x + M(5), pl.m.y, pl.m.z + M(12), 150);
    return;
  }
  tread += 1;
  if (tread % 44 == 0){
    int far = fx_max(fx_near_hypot(pl.m.x - tread_x, pl.m.y - tread_y), 1);
    int step = fx_min(far, M(1) + CM(40));
    tread_x += fx_mul(fx_div(pl.m.x - tread_x, far), step);
    tread_y += fx_mul(fx_div(pl.m.y - tread_y, far), step);
    sound_at(SFX_MOTHER_STEP, tread_x, tread_y, pl.m.z + M(8), 190);
    if (far < M(5)) dust_burst(tread_x, tread_y, pl.m.z + M(5), 0x567, 5, 500);
    if (far < CM(120) || tread > 700) tread = 0;
  }
}

#define HAND_TICKS 420
/* A hand feels round the corner of the corridor, along the wall, and goes away again. Only
 * the arm comes out of the wall: the rest of her is in it. */
static void hand_tick(void){
  static int corner_x[3] = {-25, -33, -41};
  static int corner_y[3] = {52, 60, 68};
  if (hand_rest) hand_rest -= 1;
  if (hand_out){
    hand_out += 1;
    if (hand_out % 60 == 20) sound_at(SFX_MOTHER_CLOTH, M(corner_x[hand_corner]), M(corner_y[hand_corner]), M(1), 200);
    /* Somebody runs under her fingers. */
    if (g_staff.sent == 1 && hand_out < HAND_TICKS - 70) hand_out = HAND_TICKS - 70;
    if (hand_out > HAND_TICKS){
      hand_out = 0;
      hand_rest = 3000;
    }
    return;
  }
  if (hand_rest || g_ticks % 8 || pl.m.x > M(-16) || pl.m.z > M(3) || pl.m.z < M(-1)) return;
  for (int i = 1; i < 3; ++i){
    int x = M(corner_x[i]);
    int y = M(corner_y[i]);
    /* Seen from the leg that leads to it, with some way still to go. */
    if (fx_abs(pl.m.y - y) < CM(120) && pl.m.x - x > M(4) && pl.m.x - x < CM(740)){
      hand_out = 1;
      hand_corner = i;
      return;
    }
  }
}

/* Draw the reaching figure eased out of the corridor corner wall during hand_tick()'s window. */
static void hand_draw(struct Frame* f){
  static int corner_x[3] = {-25, -33, -41};
  static int corner_y[3] = {52, 60, 68};
  if (!hand_out) return;
  int in = fx_min(fx_min(hand_out, HAND_TICKS - hand_out), 70);
  int x = M(corner_x[hand_corner]) - CM(420) + CM(150) * in / 70;
  int y = M(corner_y[hand_corner]) + CM(30);
  struct FigureDraw* d = draw_figure(f, FIG_MOTHER, MOTHER_FEELS_ABOUT, hand_out / 2, x, y, -CM(245), 0, pl.zone);
  if (d) d->light = draw_light_at(M(corner_x[hand_corner]), y, M(1), pl.zone);
}

/* The corridor to the study is longer on the way back: whoever goes south through its second
 * bend finds themselves in the first one again, twice, unless they look round. */
static void corridor_tick(void){
  if (pl.m.y > M(79) && pl.m.x < M(-30) && pl.m.z > M(-1)){
    studied = 1;
    rounds = 0;
  }
  if (!studied || pl.m.z < M(-1) || pl.m.z > M(4)) return;
  if (fx_abs(pl.m.x + M(25)) > CM(130)) return;
  int line = M(57) + CM(40);
  if (pl.py > line && pl.m.y <= line && fx_abs(fx_turn(pl.yaw, ANGLE_QUARTER * 3)) < 9000){
    if (rounds >= 2){
      studied = 0;
      return;
    }
    rounds += 1;
    pl.m.x -= M(8);
    pl.px -= M(8);
    pl.m.y += M(8);
    pl.py += M(8);
    int zone = region_zone(pl.m.x, pl.m.y, player_z(pl.eye), -1, 0);
    if (zone >= 0) pl.zone = zone;
  }
}

/* ---- Where one should go ---- */

/* HELLO shows the way to a goal by the net of ways, which knows nothing of doors that lead
 * elsewhere: the goals of the evening stand at the door that leads there. */
static void goals_tick(void){
  if (g_ticks % 30 != 7) return;
  for (int i = 0; i < 3; ++i){
    int g = thing_named(i == 0 ? "Supper" : i == 1 ? "Guests" : "Play");
    int there = i + 1;
    if (g < 0) continue;
    struct Thing* t = thing_at(g);
    int x = FROM_UNITS(t->x);
    int y = FROM_UNITS(t->y);
    int z = FROM_UNITS(t->z);
    if (room_now != there && room_now != NOWHERE){
      struct Turning* d = &turning[room_now];
      x = d->x + BYDIR(M(1), fx_sin(d->along));
      y = d->y - BYDIR(M(1), fx_cos(d->along));
      z = d->z;
      if (room_now == HALL && pl.m.y < M(14)) y = d->y;
    }
    items[g].x = x;
    items[g].y = y;
    items[g].z = z;
  }
}

/* As long as the door is shut there is nothing to do here: back to the gate of the shaft. */
int house_goal(int* x, int* y, int* z){
  if (red_open() || (place_done(0) && place_done(1)) || pl.m.y > M(1)) return 0;
  int t = thing_named("ToShaft");
  if (t < 0) return 0;
  *x = items[t].x;
  *y = items[t].y;
  *z = items[t].z;
  return 1;
}

/* What one treads on. */
int house_step(void){
  int x = pl.m.x;
  int y = pl.m.y;
  int z = pl.m.z;
  if (y < M(1)) return SFX_STEP_DUST;
  if (z < M(-9) && x < M(-20)) return SFX_STEP_STONE;
  if (z < M(-9) && x < M(14)) return SFX_STEP_GRAVEL;
  if (z > M(9) && x > M(23) && y < M(90)) return SFX_STEP_STONE;
  if (z > M(14) && z < M(16) && x > M(17) && x < M(36) && y > M(103) && y < M(115)) return SFX_STEP_CARPET;
  if (x > M(39) && y > M(100) && y < M(111) && z > M(10)) return SFX_STEP_CARPET;
  if (x < M(-16) && y > M(50) && z > M(-1)) return SFX_STEP_CARPET;
  if (in_lobby != NOWHERE) return SFX_STEP_CARPET;
  if (z < M(-7) && fx_abs(x) < M(2) && y > M(29) && y < M(36)) return SFX_STEP_CARPET;
  if (z < M(-7) && z > M(-9) && fx_near_hypot(x, y - M(82)) < M(9)) return SFX_STEP_CARPET;
  return SFX_STEP_WOOD;
}

/* ---- What realm.c calls ---- */

void house_begin(void){
  turning_begin();
  evening_begin();
  supper_begin();
  front_begin();
  board_begin();
  toy_begin();
  above_asked = 0;
  painted_begin();
  hush = 0;
  tread = 0;
  hand_out = 0;
  hand_rest = 0;
  studied = 0;
  rounds = 0;
  seated = 0;
  broken = 0;
  makers_wait = 0;
  for (int i = 0; i < BEASTS_MAX; ++i) if (beasts[i].kind == BEAST_GUEST && done("DiningDone")) beast_mood(&beasts[i], MOOD_CALM);
  /* Who has been at rest before is so still. */
  for (int i = 0; i < BEASTS_MAX; ++i) if ((beasts[i].kind == BEAST_HORSE || beasts[i].kind == BEAST_MOTHER) && beasts[i].thing >= 0 && items[beasts[i].thing].state == 2){
    beast_mood(&beasts[i], MOOD_CALM);
    beasts[i].timer = 2;
    beast_anim(&beasts[i], beasts[i].kind == BEAST_HORSE ? HORSE_ASLEEP : MOTHER_ASLEEP, 9);
  }
  audio_layers(done("Bedtime") ? 5 : evening() ? 3 : 1);
}

void house_tick(void){
  turning_tick();
  evening_tick();
  supper_tick();
  front_tick();
  painted_tick();
  guests_tick();
  makers_tick();
  if (g_ticks % 8 == 3 && pl.m.z > M(9)){
    shade_show("LampStairs");
    shade_show("LampMiddle");
  }
  upstairs_tick();
  hand_tick();
  corridor_tick();
  goals_tick();
  board_tick();
  toy_tick();
}

void house_draw(struct Frame* f){
  hand_draw(f);
  front_draw(f);
  above_draw(f);
  behind_draw(f);
  board_draw(f);
  toy_draw(f);
  painted_draw(f);
  sills_draw(f);
  guests_draw(f);
  makers_draw(f);
  lamps_draw(f);
  candles_draw(f);
}

/* Where the ceiling is a floor of boards and at most 9 m away, whoever makes themselves light
 * falls up to it; heavy, down again. */
#define UP_MOST (M(9) + CM(30))
int house_self(int sign){
  if (sign != SIGN_CLOSE && arms_hear(sign)) return sign == SIGN_OPEN;
  if (pl.over){
    if (sign != SIGN_FALL) return 0;
    player_over(0);
    audio_effect(SFX_SIGN_SELF, 200);
    return 1;
  }
  if (sign != SIGN_RISE) return 0;
  if (pl.zone < 0) return 0;
  int zone = g_region.zones[pl.zone].name;
  if (!named(zone, "Hall") && !named(zone, "Wardrobes") && !named(zone, "UpPassage")) return 0;
  int from[3];
  int to[3];
  struct Sweep s;
  from[0] = to[0] = pl.m.x;
  from[1] = to[1] = pl.m.y;
  from[2] = pl.m.z + EYE_HEIGHT;
  to[2] = pl.m.z + UP_MOST;
  clip_ray(&s, from, to, CLIP_BODY | CLIP_WORLD);
  if (!s.hit || s.n[2] > -15000) return 0;
  player_over(1);
  audio_effect(SFX_RISE_PILLAR, 170);
  ring_burst(pl.m.x, pl.m.y, pl.m.z, g_sign[SIGN_RISE].colour, 400);
  return 1;
}

int house_sign(int sign, int x, int y, int z){
  if (turning_sign(sign, x, y, z) || front_sign(sign, x, y, z) || above_sign(sign, x, y, z)) return 1;
  if (sign < SIGN_HELLO && board_sign(x, y, z)) return 1;
  return toy_sign(sign, x, y, z) || supper_sign(sign, x, y, z) || painted_sign(sign, x, y, z);
}

void house_signal(int name, int on){
  if (!on) return;
  /* Each of the three rooms tells it; it is eight o'clock when all of them have. */
  if (named(name, "Bedtime") && evening() == 3 && !strikes){
    strikes = 8;
    strike_wait = 240;
  } else if (named(name, "MotherStops")) hush = 900;
  else if (named(name, "KitchenDone") || named(name, "DiningDone") || named(name, "PlayDone")) audio_layers(3);
}

void house_beast(struct Beast* b, int what){
  if (b->kind == BEAST_GUEST && what == BEAST_DIED) broken += 1;
}
