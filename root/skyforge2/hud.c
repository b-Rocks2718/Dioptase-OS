/* The instruments (hud.h). hud_beat, once a beat, lets shown numbers run after the true ones, remembers when something has
 * changed and from where we have been hit; hud_draw turns that into flat commands for the frame. All of it runs in the
 * parent. Marks on targets use exactly the eye that will draw the picture. */
#include "hud.h"
#include "giant.h"
#include "gull.h"
#include "glass.h"
#include "land_load.h"
#include "menu.h"
#include "mission.h"
#include "photo.h"
#include "plat.h"
#include "race.h"

struct Hud hud;

/* The five corners. */
#define LEFT_X 4
#define LEFT_Y 188
#define LEFT_W 86
#define LEFT_H 44
#define SCOPE_X 292
#define SCOPE_Y 208
#define SCOPE_R 19                   /* how far a spot may be from its middle */
#define SCOPE_RANGE 1100             /* metres at its rim */
#define WEAPON_X 246
#define WEAPON_W 70
#define RADIO_X 94
#define RADIO_Y 192
#define RADIO_W 172
#define RADIO_H 40
#define RACE_RADIO_W 162             /* the map of the course needs more room than the radar */
#define EYE_X 160                    /* round which arrows and blows stand: a little over our plane */
#define EYE_Y 112
#define ALERT_Y 48
#define CLOCK_X 178                  /* right of the first goal, farther if that is long */
#define ROW_Y 20                     /* the second row at the upper edge, under the first goal, the clock and the points */
#define BAR_HIGH 13

static int now;                      /* beats of the display; unlike g_ticks it only runs forward */
static int expanded;                 /* holding the goals key */
static int points;                   /* as shown */
static int hull, hull_lost;          /* 0..256: as shown, and what the bar still remembers */
static int hull_at;                  /* when it was last hurt */
static int mended_at, mended_from;   /* when it was mended, and what it was before */
static int loaded_at;                /* when flares and weapons were filled up */
static int phase_seen, lives_seen;
static int swapped;                  /* when the other weapon came forward */
static int which;                    /* and which it is */
static int target, target_at;        /* whom the brackets are round, since when, */
static int locked_at;                /* and since when it is locked */
static int chain_at, chain;          /* when the chain has grown */
static int goal_at[HUD_GOALS];       /* when each goal has appeared, */
static int counted_at[HUD_GOALS];    /* and has last been counted */
static char* goal_text[HUD_GOALS];
static int goal_count_seen[HUD_GOALS];
static char* radio;                  /* what is being said, since when, by whom */
static int radio_at, radio_who, radio_end;
static int radio_high;               /* it stands above the sight and not below our plane */
static int bonus_seen, bonus_at;     /* what is known of the bonus goal, since when; */
static int dare_from;                /* since when its name is shown, NONE: not yet */
static int band_at;                  /* when a band with large words was last drawn */
static int place_at, place_was;      /* in a race: the place that is shown, since when, */
static int place_next, place_waits;  /* another one that has to hold for a while, and for how long it has, */
static int place_up;                 /* 1: the last change was a gain, -1: a loss */

/* Where blows came from, as sixteenths of a turn clockwise from the right of the picture. */
#define BLOWS 4
#define BLOW_BEATS 40
static int blow_way[BLOWS], blow_at[BLOWS], blow_next;

static int key = NONE;               /* the one that is shown */
static int key_time;

static int key_used;                 /* and since when it is done: it says so for a moment */

#define LONG_AGO -10000
#define DARE_LEAVES 210              /* beats after which the bonus goal goes once it is won or lost */
#define PLACE_HOLDS 30               /* beats that a new place has to last before it is shown */

/* Forget the last flight. */
void hud_open(void){
  fill_words((unsigned*)&hud, 0, sizeof(struct Hud) / 4);
  expanded = 0;
  key = NONE;
  me.title = 0;
  points = 0;
  hull = hull_lost = 256;
  phase_seen = lives_seen = 0;
  mended_at = loaded_at = LONG_AGO;
  hull_at = swapped = chain_at = place_at = bonus_at = band_at = LONG_AGO;
  bonus_seen = mission.bonus;
  dare_from = NONE;
  target = NONE;
  chain = which = place_was = place_next = place_up = 0;
  radio = NULL;
  radio_end = LONG_AGO;
  for (int i = 0; i < HUD_GOALS; ++i) goal_text[i] = NULL;
  for (int i = 0; i < BLOWS; ++i) blow_at[i] = LONG_AGO;
}

void hud_place(int place){
  me.place = place;
  me.title = 300;
}

/* Refused while another one is shown, or if this one has been used or shown often enough. */
void hud_key(int one){
  if (key != NONE || st.keys[one] >= 3) return;
  key = one;
  key_time = key_used = 0;
}

/* The key that is shown turns green and goes as soon as it has been pressed, also while its box waits for the radio;
 * otherwise after eight seconds. Whoever holds a key when its box appears sees it for a moment. Who has ever used a key in a
 * mission is not told about it later. */
#define KEY_THANKS 14
/* The key that is shown has been used: it is not explained again. */
static void key_done(void){
  st.keys[key] = 3;
  key_used = 1;
}

/* What a race is won with: a wing drift, charged in a bend and let go for its boost, and what one has picked up. It is told in
 * the first three races, whenever it would help, until one has done it. */
#define BEND DEGREES(20)
#define TOLD_FOR 200                 /* beats of one hint in a race */
#define TOLD_AGAIN 260               /* and between two */
static int bend_key;                 /* the side of the bend: ICON_KEY_A, ICON_KEY_D */
static void race_keys(struct Input* in){
  static int told, was_over, had_since, offered, level;
  struct RaceHud* r = &g_race_hud;
  if (r->over && !was_over) for (int k = KEY_DRIFT; k <= KEY_PICKUP; ++k) if (st.keys[k] < 3) ++st.keys[k];
  was_over = r->over;
  int let_go = level && !r->drift_level;
  level = r->drift_level;
  if (r->pickup == PICK_NONE){
    had_since = now;
    offered = 0;
  }
  if (r->countdown || r->over) return;
  if (level && st.keys[KEY_DRIFT] < 3){
    if (key == KEY_DRIFT) key_done();
    else st.keys[KEY_DRIFT] = 3;
  }
  if (key == KEY_LET_GO && !key_used && let_go) key_done();
  if (key == KEY_PICKUP && !key_used && in->pressed & IN_DROP) key_done();
  int off = fx_turn(me.bird.yaw, fx_atan2(r->next[1] - me.bird.y, r->next[0] - me.bird.x));
  if (key != NONE){
    /* The bend is behind us. */
    if (key == KEY_DRIFT && !key_used && key_time > 60 && fx_abs(off) < BEND / 3) key = NONE;
    told = now;
    return;
  }
  /* The drift is full enough: this cannot wait. */
  if (level >= 2 && in->held & IN_BRAKE) hud_key(KEY_LET_GO);
  if (key == NONE && now - had_since > 40 && !offered){
    offered = 1;
    hud_key(KEY_PICKUP);
  }
  if (key != NONE || (now - told < TOLD_AGAIN && now >= told)) return;
  bend_key = off > 0 ? ICON_KEY_A : ICON_KEY_D;
  if (fx_abs(off) > BEND && fx_abs(off) < DEGREES(110) && !(in->held & IN_BRAKE)) hud_key(KEY_DRIFT);
}

/* One beat of the key that is shown. In a mission every key counts as known once it has been held, shown or not. */
static void key_beat(struct Input* in){
  static int wants[KEYS_SHOWN] = {IN_UP | IN_DOWN | IN_LEFT | IN_RIGHT, IN_FIRE, IN_DROP, IN_PUSH, IN_BRAKE, IN_ROLL, IN_FLARE, IN_LOOP, IN_SWAP, IN_NEXT, IN_MAP, 0, 0, 0};
  if (hud.race) race_keys(in);
  if (mission.number) for (int k = 1; k < KEYS_SHOWN; ++k) if (k != key && in->held & wants[k]) st.keys[k] = 3;
  if (key == NONE) return;
  if (key_used){
    if (++key_used > KEY_THANKS) key = NONE;
    return;
  }
  if (in->pressed & wants[key] || (in->held & wants[key] && key_time > 24)){
    key_done();
    return;
  }
  if (radio && !hud.race) return;
  if (++key_time > (key >= KEY_DRIFT ? TOLD_FOR : 480)){
    if (key < KEY_DRIFT) ++st.keys[key];
    key = NONE;
  }
}

/* Remember the way to whoever has hit us, relative to where the eye looks. */
static void blows_beat(void){
  for (int i = 0; i < g_events; ++i){
    struct Event* e = &g_event[i];
    if (e->a != TARGET_ME || (e->what != EVENT_HURT && e->what != EVENT_DOWN)) continue;
    if ((unsigned)e->by >= TARGETS || e->by == TARGET_ME) continue;
    struct Target* t = &g_target[e->by];
    int way = fx_turn(me.cam_yaw, fx_atan2(t->y - me.bird.y, t->x - me.bird.x));
    blow_way[blow_next] = 12 - ((way + 2048) >> 12) & 15;
    blow_at[blow_next] = now;
    blow_next = (blow_next + 1) % BLOWS;
  }
}

/* Everything that is shown runs after what is. */
void hud_beat(struct Input* in){
  ++now;
  /* A tap shows the goals for some seconds, too. */
  expanded = in->held & IN_MAP ? 200 : fx_max(expanded - 1, 0);
  if (me.title) --me.title;
  key_beat(in);
  blows_beat();
  points = ui_roll(points, mission.points);
  int h = g_target[TARGET_ME].hull * 256 / 100;
  if (lives_seen == mission.lives){
    if (h > hull + 10 && hull > 0 && !me.falling){
      mended_from = hull;
      mended_at = loaded_at = now;
    }
    if (mission.phase > phase_seen) loaded_at = now;
  }
  lives_seen = mission.lives;
  phase_seen = mission.phase;
  if (h < hull) hull_at = now;
  hull = h;
  if (hull_lost < hull) hull_lost = hull;
  else if (now - hull_at > 30) hull_lost = fx_max(hull, hull_lost - 3);
  if (which != arms.which){
    which = arms.which;
    swapped = now;
  }
  if (target != arms.target){
    target = arms.target;
    target_at = now;
  }
  if (target == NONE || g_target[target].lock < 256) locked_at = now;
  if (chain != mission.chain){
    if (mission.chain > chain) chain_at = now;
    chain = mission.chain;
  }
  /* The bonus goal has just left the display: the one moment to say how one sees it again. */
  if (mission.bonus && now - bonus_at == DARE_LEAVES && !st.keys[KEY_GOALS]) hud_key(KEY_GOALS);
  if (bonus_seen != mission.bonus){
    bonus_seen = mission.bonus;
    bonus_at = now;
  }
  for (int i = 0; i < HUD_GOALS; ++i){
    struct HudGoal* g = &hud.goal[i];
    if (g->text != goal_text[i]){
      goal_text[i] = g->text;
      goal_at[i] = now;
      counted_at[i] = LONG_AGO;
      goal_count_seen[i] = g->count;
    } else if (g->count != goal_count_seen[i]){
      goal_count_seen[i] = g->count;
      counted_at[i] = now;
    }
  }
  if (!hud.race) return;
  if (hud.place != place_next){
    place_next = hud.place;
    place_waits = 0;
  } else if (place_next != place_was && ++place_waits > PLACE_HOLDS){
    place_up = !place_was ? 0 : place_next < place_was ? 1 : -1;
    place_was = place_next;
    place_at = now;
  }
}

/* ---- Marks on the land ---- */

/* Where something appears: a point of the picture, or outside of it a way in sixteenths of a turn. */
struct Bearing {
  int x;
  int y;
  int edge;                          /* 0..15 clockwise from the right, -1: it is in the picture */
};

/* Whatever is outside the picture gets a place on an ellipse round the middle, clear of the corners. An eighth of a metre as
 * the unit keeps the whole land within signed products. 1 if there is something to draw. */
#define EYE(v) ((dx * (v)[0] + dy * (v)[1] + dz * (v)[2]) >> 14)
#define ARROWS_WIDE 108
#define ARROWS_HIGH 62
static int bearing(struct Camera* c, struct Bearing* p, int x, int y, int z, int arrow){
  int dx = (x - c->x) >> 13, dy = (y - c->y) >> 13, dz = (z - c->z) >> 13;
  int d = EYE(c->ahead), u = EYE(c->right), v = -EYE(c->up);
  if (d > 8){
    p->x = VIEW_W / 2 + u * c->focal / d;
    p->y = VIEW_H / 2 + v * c->focal / d;
    if (p->x >= 8 && p->x < VIEW_W - 8 && p->y >= 8 && p->y < VIEW_H - 8){
      p->edge = -1;
      return 1;
    }
  }
  if (!arrow) return 0;
  if (!u && !v) v = 1;
  int way = fx_atan2(v, u);
  p->x = EYE_X + (fx_cos(way) * ARROWS_WIDE >> 14);
  p->y = EYE_Y + (fx_sin(way) * ARROWS_HIGH >> 14);
  p->edge = (way + 2048) >> 12 & 15;
  return 1;
}

/* Whether a mark of the mission sits on this target. */
static int marks_it(struct HudMark* m, struct Target* t){
  return m->x && m->text && fx_abs(m->x - (t->x >> 16)) < 6 && fx_abs(m->y - (t->y >> 16)) < 6;
}

/* What a target is called on the screen, NULL if it needs no name. One thing has one name: if the mission has marked it, its
 * own word goes before that of the kind. */
static char* target_name(struct Target* t){
  static char* aces[8] = {NULL, "MAGPIE", "WREN", "RAZOR", "SHARD A", "SHARD B", "NOCTURNE", "THE WARDEN"};
  static char* flyers[9] = {"THORNLING", "NEEDLE", "BLOOM", "DRONE", "RUNNER", "ACE", "HIVE SHIP", "SUPPLY", "MINE"};
  static char* ground[11] = {"CRAWLER", "CARRIER", "SPIRE", "EYE", "POD", "CENTIPEDE", "MANTA", "CLUTCH", "BRIDGE", "BUNKER", "WATCHER"};
  if (t->name && t->name < 8) return aces[t->name];
  for (int i = 0; i < HUD_MARKS; ++i) if (marks_it(&hud.mark[i], t)) return hud.mark[i].text;
  /* The Crown is built of targets of the hive ship's kind (m_crown.c). */
  if (t->kind == KIND_AIRSHIP && mission.number == 19 && t->owner >= 3) return t->owner > 13 ? "CLASP" : t->owner == 13 ? "ROOT" : t->owner >= 10 ? "EYE" : "TURRET";
  if (t->kind == KIND_MINE && mission.number == 7) return "SEED";
  if (t->kind == KIND_SHIP && mission.number == 10 && mission.phase == 1) return "SKIMMER";
  if (t->kind == KIND_BUNKER && (mission.number == 13 || mission.number == 15)) return mission.number == 13 ? "NEST" : "CORE";
  /* The place on a great one that can be hurt. */
  if (t->kind == KIND_GIANT){
    if (mission.number == 24) return gull.shields ? "PYLON" : gull.stage == GULL_QUAY ? "EYE" : gull.stage == GULL_AIR ? "JOINT" : "HEART";
    if (mission.number == 23) return t->owner ? "ROTOR" : "CORE";
    return mission.number == 8 ? "STRIDER" : mission.number == 16 ? "MAW" : mission.number == 20 ? "QUEEN" : NULL;
  }
  if (t->kind >= KIND_SPARROW && t->kind <= KIND_MINE) return flyers[t->kind - KIND_SPARROW];
  if (t->kind == KIND_FLAK && t->owner == NONE) return "CANNON";
  if (t->kind >= KIND_TANK && t->kind <= KIND_LIGHT) return ground[t->kind - KIND_TANK];
  return NULL;
}

/* Words on a small pane, kept inside the picture and off the weapons, the radar and the meters. Whoever would cover one that
 * is there already goes below it. */
#define TAGS 8
#define KEY_Y 161                    /* the box of a key: over our own instruments, where our plane never is */
static int key_right;                /* where it ends in the picture before, 0: there is none */
static int tags, tag_from[TAGS], tag_to[TAGS], tag_y[TAGS]; /* those of this picture */
static void tag(struct Frame* f, int x, int y, char* text, int colour){
  int w = hud_width(ICON_SMALL, text), left = y > LEFT_Y - 9 ? LEFT_X + LEFT_W + 5 : 4, right = y > 136 ? WEAPON_X - 4 : VIEW_W - 5;
  if (key_right && y > KEY_Y - 11 && y < LEFT_Y) left = key_right + 5;
  x = fx_clamp(x - w / 2, left, right - w);
  for (int i = 0; i < tags; ++i){
    if (x > tag_to[i] || x + w < tag_from[i] || fx_abs(y - tag_y[i]) > 11) continue;
    y = tag_y[i] + 12;
    i = -1;
  }
  if (y > VIEW_H - 11) return;
  if (tags < TAGS){
    tag_from[tags] = x - 6;
    tag_to[tags] = x + w + 5;
    tag_y[tags++] = y;
  }
  ui_pane(f, x - 3, y - 2, w + 5, 11, 0, 0);
  hud_text(f, ICON_SMALL, x, y, text, colour, 0);
}

/* A distance on a small pane, with a name before it if there is one. */
static void metres(struct Frame* f, int x, int y, char* name, int far, int colour){
  char text[48];
  char* p = text;
  if (name){
    p = words_text(p, name);
    *p++ = ' ';
  }
  p = number_text(p, far);
  *p++ = 'M';
  *p = 0;
  tag(f, x, y, text, colour);
}

/* The four corners come together as the lock grows; when it stands they turn green and four wedges strike in from outside. */
#define STRIKE_BEATS 26
static void brackets(struct Frame* f, struct Bearing* b, int lock, int ink){
  int since = now - target_at, r = 11 + ((256 - fx_clamp(lock, 0, 256)) >> 5) + fx_max(0, 8 - since) * 2;
  if (lock >= 256) ink = UI_READY;
  for (int k = 0; k < 4; ++k) hud_tinted(f, ICON_BRACKET_0 + k, b->x + (k & 1 ? r : -r), b->y + (k & 2 ? r : -r), ink, 0);
  int strike = now - locked_at;
  if (lock < 256 || strike > STRIKE_BEATS) return;
  int in = 18 + fx_max(0, 8 - strike) * 3;
  hud_tinted(f, ICON_WEDGE_0, b->x - in, b->y, ink, 0);
  hud_tinted(f, ICON_WEDGE_0 + 1, b->x, b->y - in, ink, 0);
  hud_tinted(f, ICON_WEDGE_0 + 2, b->x + in, b->y, ink, 0);
  hud_tinted(f, ICON_WEDGE_0 + 3, b->x, b->y + in, ink, 0);
}

/* A spot on the radar. What matters stays at its rim, anybody else is left out beyond its range. */
static void spot(struct Frame* f, int dx, int dy, int icon, int ink, int stays){
  int cy = fx_cos(me.cam_yaw), sy = fx_sin(me.cam_yaw);
  int x = (dx * sy - dy * cy) >> 14, y = -(dx * cy + dy * sy) >> 14;
  int far = fx_near_hypot(x, y);
  if (far > SCOPE_RANGE){
    if (!stays) return;
    x = x * SCOPE_RANGE / far;
    y = y * SCOPE_RANGE / far;
  }
  hud_tinted(f, icon, SCOPE_X + x * SCOPE_R / SCOPE_RANGE, SCOPE_Y + y * SCOPE_R / SCOPE_RANGE, ink, 0);
}

/* The one that is chosen: brackets, how far, for a moment its name, what it still stands. While a hill or his own shield is in
 * the way everything is grey, and a sign says which of them it is. */
#define HIDDEN_INK 0xBBB
static void chosen_draw(struct Frame* f, struct Target* t, struct Bearing* b, int far, int ink){
  int low = b->y < 160, y = low ? b->y + 22 : b->y - 32, behind = arms.hidden;
  if (behind) ink = HIDDEN_INK;
  brackets(f, b, behind ? 0 : t->lock, ink);
  if (behind) hud_tinted(f, behind == 2 ? ICON_SIGN_SHIELD : ICON_SIGN_HILL, b->x - 5, low ? b->y - 30 : b->y + 22, UI_WHITE, 0);
  /* Our guns do nothing to it: armour, and what goes through it. */
  if (arms.pinged && !behind){
    int up = low ? b->y - 32 : b->y + 22, ink = arms.pinged & 8 ? UI_WHITE : UI_GOAL;
    hud_tinted(f, ICON_SIGN_SHIELD, b->x - 20, up + 1, HIDDEN_INK, 0);
    hud_tinted(f, ICON_ARM_BOMBS, b->x - 6, up, ink, 0);
  }
  metres(f, b->x, y, t->name || now - target_at < 100 ? target_name(t) : NULL, far, behind ? HIDDEN_INK : t->lock >= 256 ? UI_READY : UI_WHITE);
  if (t->hull_most > 2 && t->hull < t->hull_most) ui_gauge(f, b->x - 14, low ? y + 11 : y - 6, 26, 3, t->hull * 256 / t->hull_most, 0, ink, 0);
}

/* Everybody on the radar, and marks in the picture: carets over those who are near, a diamond on goals, brackets and an arrow
 * for the one that is chosen. While no goal is to be seen another arrow shows the way to the nearest. Two marks never share a
 * field of 16 by 32 pixels, except brackets while something is being locked. */
static void contacts(struct Frame* f){
  struct Bird* us = &me.bird;
  unsigned seen[8];
  static int crowd;                  /* goals in the picture before: a whole column gets no diamonds from afar */
  static int hit_at[TARGETS];        /* when each was hit last */
  int carets = 0, spots = 0, goals_seen = 0, led = 0;
  int away = 0, away_x = 0, away_y = 0, away_edge = 0, away_ink = 0; /* the nearest goal outside, square metres plus one, */
  struct Target* away_who = NULL;                                    /* and who it is */
  fill_words(seen, 0, 8);
  hud_icon(f, ICON_SCOPE, SCOPE_X, SCOPE_Y, 0);
  for (int pass = 0; pass < 2; ++pass) for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (t->hull <= 0 || t->bits & TARGET_HIDDEN) continue;
    int goal = t->bits & TARGET_GOAL, picked = arms.target == i, matters = picked || goal || t->lock > 0;
    if (matters != pass) continue;
    if (t->flash) hit_at[i] = now;
    int dx = (t->x - us->x) >> 16, dy = (t->y - us->y) >> 16, dz = (t->z - us->z) >> 16;
    int flat = dx * dx + dy * dy;
    if (!matters && (flat > SCOPE_RANGE * SCOPE_RANGE || (t->bits & TARGET_PART && flat > 90000))) continue;
    int ink = t->side == SIDE_US ? UI_CYAN : goal ? UI_GOAL : UI_FOE;
    int icon = (t->kind == KIND_AIRSHIP && !(t->bits & TARGET_PART) && mission.number != 19) || t->kind == KIND_GIANT || t->kind == KIND_SHIP ? ICON_BLIP_BIG : dz > 90 ? ICON_BLIP_UP : dz < -90 ? ICON_BLIP_DOWN : ICON_BLIP;
    if (++spots < 44 || matters) spot(f, dx, dy, picked && g_beats & 8 ? ICON_BLIP_GOAL : icon, picked && t->side != SIDE_US ? UI_WHITE : ink, matters);
    if (!matters && (carets > 20 || flat > 850 * 850)) continue;
    struct Bearing b;
    if (!bearing(&f->cam, &b, t->x, t->y, t->z, matters)) continue;
    if (b.edge >= 0){
      if (picked){
        hud_tinted(f, ICON_EDGE_0 + b.edge, b.x, b.y, ink, 0);
        metres(f, b.x, b.y + 13, now - target_at < 100 ? target_name(t) : NULL, fx_isqrt(flat + dz * dz), ink);
        led |= goal;
      } else if (goal && (!away || flat < away)){
        away = flat + 1;
        away_x = b.x;
        away_y = b.y;
        away_edge = b.edge;
        away_ink = ink;
        away_who = t;
      }
      continue;
    }
    if (picked){
      chosen_draw(f, t, &b, fx_isqrt(flat + dz * dz), ink);
      led |= goal;
      continue;
    }
    /* What has just been hit shows for a while how much it still stands, chosen or not: whoever has dropped a bomb wants to know. */
    if (now - hit_at[i] < 110 && t->side != SIDE_US && t->hull_most > 2 && t->hull < t->hull_most) ui_gauge(f, b.x - 11, b.y + 11, 22, 3, t->hull * 256 / t->hull_most, 0, ink, 0);
    unsigned bit = 1u << (b.x >> 4);
    if (seen[b.y >> 5] & bit && !t->lock) continue;
    seen[b.y >> 5] |= bit;
    if (t->lock) brackets(f, &b, t->lock, ink);
    else if (goal && (++goals_seen, crowd < 6 || flat < 400 * 400)) hud_tinted(f, ICON_BEACON, b.x, b.y, ink, 0);
    else {
      hud_tinted(f, ICON_CARET, b.x, b.y - 9, ink, 0);
      ++carets;
    }
  }
  crowd = goals_seen;
  if (!away || goals_seen || led) return;
  hud_tinted(f, ICON_EDGE_0 + away_edge, away_x, away_y, away_ink, 0);
  metres(f, away_x, away_y + 13, target_name(away_who), fx_isqrt(away), away_ink);
}

/* Places that the mission wants seen. Of several with the same word only one says it and how far it is: the nearest in the
 * picture, or if there is none the nearest of all, and then only that one has an arrow. On the target that we have chosen
 * the brackets are enough. */
#define OUTSIDE 1000000              /* metres that a place outside the picture counts as farther away */
static void marks(struct Frame* f){
  struct Bird* us = &me.bird;
  struct Bearing b[HUD_MARKS];
  int far[HUD_MARKS];                /* metres plus one, 0: nothing there */
  for (int i = 0; i < HUD_MARKS; ++i){
    struct HudMark* m = &hud.mark[i];
    far[i] = 0;
    if (!m->x || (arms.target > 0 && g_target[arms.target].hull && marks_it(m, &g_target[arms.target]))) continue;
    int dx = m->x - (us->x >> 16), dy = m->y - (us->y >> 16);
    spot(f, dx, dy, ICON_BLIP_GOAL, UI_GOAL, 1);
    if (bearing(&f->cam, &b[i], M(m->x), M(m->y), M(m->z), 1)) far[i] = fx_hypot(dx, dy) + 1 + (b[i].edge < 0 ? 0 : OUTSIDE);
  }
  for (int i = 0; i < HUD_MARKS; ++i){
    if (!far[i]) continue;
    int first = 1, in = b[i].edge < 0;
    for (int k = 0; k < HUD_MARKS; ++k) if (far[k] && hud.mark[k].text == hud.mark[i].text && (far[k] < far[i] || (far[k] == far[i] && k < i))) first = 0;
    if (!in && !first) continue;
    int ink = hud.mark[i].how == MARK_LATER ? UI_SOFT : hud.mark[i].how == MARK_OPEN || arms.cuts >> i & 1 ? UI_READY : UI_GOAL;
    hud_tinted(f, in ? ICON_BEACON : ICON_EDGE_0 + b[i].edge, b[i].x, b[i].y - (in ? fx_sin(g_beats * 900) >> 13 : 0), ink, 0);
    if (first) metres(f, b[i].x, b[i].y + 13, hud.mark[i].text, far[i] - 1 - (in ? 0 : OUTSIDE), ink);
  }
}

/* The sight lies where the guns shoot at the distance of the target; the ring is where that target will be. When they meet
 * both turn green: now. */
static void sights(struct Frame* f){
  struct Bird* us = &me.bird;
  struct Bearing b, lead;
  int d = M(400), leads = 0;
  if (arms.aims){
    d = fx_hypot3(arms.aim[0] - us->x, arms.aim[1] - us->y, arms.aim[2] - us->z);
    leads = bearing(&f->cam, &lead, arms.aim[0], arms.aim[1], arms.aim[2], 0);
  }
  int shows = bearing(&f->cam, &b, us->x + BYDIR(d, us->nose_x), us->y + BYDIR(d, us->nose_y), us->z + BYDIR(d, us->nose_z), 0);
  int hot = shows && leads && fx_near_hypot(lead.x - b.x, lead.y - b.y) < 13;
  if (leads) hud_tinted(f, ICON_LEAD, lead.x, lead.y, hot ? UI_READY : UI_GOAL, 0);
  if (!shows) return;
  hud_tinted(f, hot ? ICON_SIGHT_HOT : ICON_SIGHT, b.x, b.y, hot ? UI_READY : UI_WHITE, 0);
  if (arms.kick) hud_tinted(f, ICON_HIT, b.x, b.y, UI_GOAL, 0);
}

/* A piece of a ring on the side a blow came from: white, then red, then blinking away. */
static void blows(struct Frame* f){
  for (int i = 0; i < BLOWS; ++i){
    int since = now - blow_at[i];
    if (since >= BLOW_BEATS || (since > 28 && since & 2)) continue;
    int way = blow_way[i] * 4096, out = 52 + (since < 6 ? 6 - since : 0) * 2;
    hud_tinted(f, ICON_BLOW_0 + blow_way[i], EYE_X + (fx_cos(way) * out >> 14), EYE_Y + (fx_sin(way) * out >> 14), since < 5 ? UI_WHITE : UI_FOE, 0);
  }
}

/* An alarm goes before everything: while somebody speaks at the upper left it stands below his box. */
static int alert_y(void){ return radio && radio_high ? 80 : ALERT_Y; }

/* A word on red glass. */
static void alarm(struct Frame* f, char* words, int fast){
  int w = fx_max(hud_width(ICON_HEAD, words) + 24, 116);
  ui_pane(f, 160 - w / 2, alert_y(), w, 19, GLASS_TL | GLASS_BR | GLASS_CUT(6) | GLASS_RED, fast ? UI_WHITE : UI_FOE);
  ui_middle(f, ICON_HEAD, 160, alert_y() + 4, words, fast ? UI_WHITE : UI_GOAL, 0);
}

/* Something follows us and will be here in so many beats: two bars close, and at the end the key that helps is pressed. */
static void seeker_alarm(struct Frame* f, int left, char* name){
  int near = left < ROLL_NOW, fast = g_beats & (near ? 4 : 8);
  alarm(f, near ? "ROLL!" : name, fast);
  if (near) hud_icon(f, ICON_KEY_Q + (fast ? 1 : 0), 109, alert_y() + 1, 0);
  else hud_tinted(f, ICON_SIGN_ALERT, 110, alert_y() + 4, UI_FOE, 0);
  hud_tinted(f, ICON_SIGN_ALERT, 197, alert_y() + 4, UI_FOE, 0);
  left = fx_min(left, 180) * 56 / 180;
  hud_box(f, 104, alert_y() + 21, left, 2, UI_FOE, 0);
  hud_box(f, 216 - left, alert_y() + 21, left, 2, UI_FOE, 0);
}

static char cause[32];
char* hud_cause(void){ return cause; }

void hud_fallen(void){
  static char* with[9] = {"GUNS", "MISSILE", "BOMB", "", "FLOOD", "COLLISION", "COLLISION", "BEAM", ""};
  char* name = g_slayer.kind == KIND_NONE ? NULL : target_name(&g_slayer);
  /* A great one hurts us with all that he is, and his name stands over his bar. */
  if (!name && g_giant.who != NONE && hud.bar) name = hud.bar;
  char* p = words_text(cause, name ? name : with[g_slain_how & 7]);
  if (name && g_slayer.kind != KIND_MINE && g_slain_how != HOW_WALL && g_slain_how != HOW_RAM){
    *p++ = ' ';
    words_text(p, with[g_slain_how & 7]);
  }
}

/* One alarm at a time over the sight: a seeker, the edge of the field, a wall, the hull, what the mission has to say. */
static void alarms(struct Frame* f){
  if (arms.warned > 0){
    seeker_alarm(f, arms.warned, "SEEKER");
    return;
  }
  if (!mission.number || mission.over) return;
  int far = fx_near_hypot((me.bird.x >> 16) - mission.middle[0], (me.bird.y >> 16) - mission.middle[1]);
  static int wall_at = LONG_AGO;
  if (me.wall && me.wall <= 60) wall_at = now;
  int wall = far <= mission.far && now - wall_at < 24;
  char* words = far > mission.far ? "TURN BACK" : wall ? "PULL UP" : hull < 77 && now - hull_at < 110 ? "HULL LOW" : hud.alarm;
  if (words) alarm(f, words, g_beats & 8);
  if (wall) hud_icon(f, (g_invert ? ICON_KEY_S : ICON_KEY_W) + (g_beats >> 3 & 1), 104, alert_y() + 1, 0);
}

/* ---- The corners ---- */

#define MENDS 60                     /* beats in which the hull is seen to be mended, and flares and weapons to be full again */
/* Flares and weapons blink green for a moment when they are full again. */
static int fresh_ink(int ink){ return now - loaded_at < MENDS ? now & 8 ? UI_WHITE : UI_READY : ink; }

/* Lower left: hull, boost, the heat of the guns, flares, and the aircraft that are left. */
static void meters(struct Frame* f){
  int low = hull < 77, ink = low ? g_beats & 8 ? UI_FOE : UI_WHITE : hull < 154 ? UI_GOAL : UI_CYAN, shown = hull, mends = now - mended_at;
  if (mends < MENDS) shown = mended_from + ((hull - mended_from) * ui_ease(mends, MENDS - 10) >> 8);
  if (mends < MENDS * 2 && hull > mended_from){
    /* It fills green, and a word over it says by how much. */
    char text[16];
    char* p = words_text(text, hull > 250 ? "REPAIRED" : "HULL +");
    if (hull <= 250) words_text(number_text(p, (hull - mended_from) * 100 / 256), "%");
    int wide = hud_width(ICON_SMALL, text) + 26, over = key_right ? KEY_Y - 16 : LEFT_Y - 16;
    if (mends < MENDS) ink = mends & 8 ? UI_WHITE : UI_READY;
    ui_pane(f, LEFT_X, over, wide, 14, GLASS_TR | GLASS_BL | GLASS_CUT(5) | GLASS_LIT, UI_READY);
    hud_tinted(f, ICON_SIGN_HULL, LEFT_X + 6, over + 3, UI_READY, 0);
    hud_text(f, ICON_SMALL, LEFT_X + 18, over + 4, text, UI_WHITE, 0);
    low = 0;
  }
  int x = LEFT_X, y = LEFT_Y, shaken = now - hull_at < 10 ? (now & 2) - 1 : 0;
  ui_pane(f, x, y, LEFT_W, LEFT_H, GLASS_TR | GLASS_BL | GLASS_CUT(7) | (low ? GLASS_RED : 0), low ? UI_FOE : UI_RIM);
  hud_tinted(f, ICON_SIGN_HULL, x + 5, y + 3, ink, 0);
  ui_gauge(f, x + 17 + shaken, y + 4, 60, 8, shown, hull_lost, ink, 6);
  ink = me.bird.pushing ? UI_WHITE : me.bird.boost < 40 ? UI_DULL : UI_CYAN;
  hud_tinted(f, ICON_SIGN_BOOST, x + 5, y + 14, ink, 0);
  ui_gauge(f, x + 17, y + 16, 62, 5, me.bird.boost * 256 / BOOST_MOST, 0, ink, 0);
  ink = arms.hot ? g_beats & 4 ? UI_FOE : UI_WHITE : arms.heat > 190 ? UI_FOE : arms.heat > 120 ? UI_GOAL : UI_WHITE;
  hud_tinted(f, ICON_SIGN_HEAT, x + 5, y + 23, ink, 0);
  if (arms.hot) hud_text(f, ICON_SMALL, x + 20, y + 24, "COOLING", ink, 0);
  else ui_gauge(f, x + 17, y + 25, 62, 5, arms.heat, 0, ink, 0);
  for (int i = 0; i < 3; ++i) hud_tinted(f, ICON_SIGN_FLARE, x + 11 + i * 11, y + 33, i < arms.flares ? fresh_ink(UI_GOAL) : UI_FAINT, 0);
  if (mission.number) for (int i = 0; i < 3; ++i) hud_tinted(f, ICON_SIGN_JET, x + 49 + i * 11, y + 33, i < mission.lives ? UI_PALE : UI_FAINT, 0);
}

/* A special weapon on its plate; the one in use is larger. A line at its foot grows until there is one more. */
static void weapon(struct Frame* f, int slot, int y, int front){
  static short icons[ARMS] = {ICON_ARM_MISSILES, ICON_ARM_BOMBS, ICON_ARM_SWARM, ICON_ARM_LANCE, ICON_ARM_TORPEDO};
  int arm = arms.special[slot], x = front ? WEAPON_X : WEAPON_X + 12, w = front ? WEAPON_W : WEAPON_W - 12;
  if ((unsigned)arm >= ARMS) return;
  int none = arm == ARM_LANCE ? arms.hot > 0 : !arms.left[slot];
  int ink = none ? UI_FOE : fresh_ink(front ? UI_WHITE : UI_SOFT);
  ui_pane(f, x, y, w, front ? 19 : 16, GLASS_TL | GLASS_BR | GLASS_CUT(front ? 6 : 4), front ? UI_CYAN : 0);
  hud_text(f, ICON_SMALL, x + (front ? 6 : 5), y + (front ? 9 : 6), front ? "F" : "R", front ? UI_GOAL : UI_SOFT, 0);
  hud_tinted(f, icons[arm], x + 14, y + (front ? 2 : 1), ink, 0);
  if (arm == ARM_LANCE){
    /* It burns with the light of the sun: in the shade it has none. */
    if (front && !glass_in_sun(me.bird.x, me.bird.y, me.bird.z)) ui_right(f, ICON_SMALL, x + w - 4, y + 6, "SHADE", g_beats & 16 ? UI_WHITE : UI_FOE, 0);
    else ui_gauge(f, x + 45, y + 7, w - 52, 5, 256 - arms.heat, 0, ink, 0);
    return;
  }
  ui_number(f, front ? ICON_HEAD : ICON_SMALL, x + w - 6, y + 4, arms.left[slot], ink, 0);
  /* Pressed without a lock: nothing has left, and one sees why. */
  if (front && arms.refused){
    int flash = arms.refused & 8;
    ui_pane(f, x + 12, y - 14, w - 12, 12, GLASS_TL | GLASS_BR | GLASS_CUT(4) | GLASS_RED, flash ? UI_FOE : 0);
    ui_middle(f, ICON_SMALL, x + 6 + w / 2, y - 11, "NO LOCK", flash ? UI_WHITE : UI_FOE, 0);
  }
  int whole = arms_reload(arm);
  if (whole && arms.back[slot]) hud_box(f, x + 8, y + (front ? 16 : 14), (w - 16) * fx_min(arms.back[slot], whole) / whole, 1, front ? UI_CYAN : UI_SOFT, 0);
}

/* Lower right over the radar. When they change places both slide past each other; two arrows beside the R say that this is
 * what it does. */
static void weapons(struct Frame* f){
  int slide = fx_max(0, 6 - (now - swapped)) * 3;
  weapon(f, which ^ 1, 167 - slide, 0);
  hud_tinted(f, ICON_SIGN_SWAP, WEAPON_X, 171, slide ? UI_WHITE : UI_SOFT, 0);
  weapon(f, which, 146 + slide, 1);
}

/* The upper edge is shared: how far to the right the uppermost goal reaches, and where bars lie below the first row (from
 * the picture before). What would run into one goes below it. */
static int first_goal;
static int bars_left = VIEW_W, bars_foot;
static int clear_of_bars(int y, int right){ return y >= ROW_Y && y < bars_foot && right > bars_left - 2 ? bars_foot + 2 : y; }

/* A band with large words covers everything below the first row while it is there. */
static int banded(int y){ return y >= ROW_Y && now - band_at < 3; }

/* The radio at the upper left takes the place of all goals but the first while somebody speaks. */
#define RADIO_HIGH_Y 34
static int spoken_over(int y){ return y >= ROW_Y && radio && radio_high; }

/* The bonus goal has a star and is quiet: on glass for its first seconds, then only words. Won it flashes green, lost it is
 * struck out, and both leave; the goals key shows it again. */
#define DARE_NEW 300
static void dare(struct Frame* f, int y){
  char* text = g_missions[mission.number].dare;
  int since = now - bonus_at, how = mission.bonus;
  if (!text || !*text || (how && since > DARE_LEAVES && !expanded) || banded(y) || spoken_over(y)) return;
  if (dare_from == NONE) dare_from = now;
  char count[16];
  count[0] = 0;
  if (!how && hud.dared > 0 && hud.dares){
    char* p = number_text(count, hud.dared);
    *p++ = '/';
    number_text(p, hud.dares);
  }
  int words = hud_width(ICON_SMALL, text), age = now - dare_from, wide = 22 + words + (how > 0 ? 32 : count[0] ? 6 + hud_width(ICON_SMALL, count) : 0);
  if (y == 4) first_goal = wide + 10;
  y = clear_of_bars(y, wide + 8);
  int flash = how && since < 60 && since & 4, ink = how > 0 ? UI_READY : how < 0 ? UI_PALE : age < DARE_NEW ? UI_WHITE : UI_PALE;
  if (age < DARE_NEW || how || expanded) ui_pane(f, 4, y, (wide + 4) * ui_ease(age, 12) >> 8, 13, GLASS_BR | GLASS_CUT(5) | (how < 0 ? GLASS_RED : 0), 0);
  if (age < 9) return;
  if (flash) ink = UI_WHITE;
  hud_tinted(f, ICON_SIGN_STAR, 8, y + 3, how < 0 ? UI_FOE : how ? ink : UI_GOAL, 0);
  int end = hud_text(f, ICON_SMALL, 20, y + 3, text, ink, 0);
  if (how > 0) hud_text(f, ICON_SMALL, end + 5, y + 3, "+2000", UI_WHITE, 0);
  if (count[0]) hud_text(f, ICON_SMALL, end + 5, y + 3, count, UI_GOAL, 0);
  if (how < 0) hud_box(f, 7, y + 6, fx_min(since * 8, words + 15), 1, UI_FOE, 0);
}

/* Upper left. A goal unfolds, flashes whenever it is counted, and leaves once it is full; the goals key shows them all. */
static void goals(struct Frame* f){
  int y = 4;
  first_goal = 0;
  for (int i = 0; i < HUD_GOALS; ++i){
    struct HudGoal* g = &hud.goal[i];
    if (!g->text) continue;
    int full = g->need && g->count >= g->need, since = now - goal_at[i], hit = now - counted_at[i];
    if (full && hit > 70 && !expanded) continue;
    int ink = full ? UI_READY : hit < 24 && hit & 4 ? UI_WHITE : UI_GOAL;
    char count[24];
    count[0] = 0;
    if (g->need){
      char* p = number_text(count, g->count);
      *p++ = '/';
      number_text(p, g->need);
    }
    int words = hud_width(ICON_SMALL, g->text), w = 20 + words + (count[0] ? 5 + hud_width(ICON_HEAD, count) : 0);
    if (y == 4) first_goal = w + 10;
    y = clear_of_bars(y, w + 8);
    if (banded(y) || spoken_over(y)) continue;
    w = w * ui_ease(since, 12) >> 8;
    ui_pane(f, 4, y, w + 4, 15, GLASS_BR | GLASS_CUT(5), 0);
    hud_box(f, 4, y, 2, 15, ink, 0);
    if (since >= 9){
      hud_tinted(f, full ? ICON_SIGN_DONE : ICON_SIGN_GOAL, 8, y + 4, ink, 0);
      hud_text(f, ICON_SMALL, 18, y + 4, g->text, full ? UI_READY : UI_WHITE, 0);
      if (count[0]) hud_text(f, ICON_HEAD, 21 + words, y + 1, count, ink, 0);
    }
    y += y == 4 ? 17 : 16;
  }
  dare(f, y);
}

/* Upper right: points that roll, and the chain with the time it still holds. */
static void score(struct Frame* f){
  ui_number(f, ICON_HEAD, VIEW_W - 5, 4, points, UI_WHITE, 0);
  if (mission.chain < 2) return;
  char text[8];
  text[0] = 'X';
  number_text(text + 1, mission.chain);
  int since = now - chain_at;
  ui_right(f, ICON_HEAD, VIEW_W - 5, 18 + fx_max(0, 5 - since), text, since < 8 ? UI_WHITE : UI_GOAL, 0);
  ui_gauge(f, VIEW_W - 70, 23, 42, 4, mission.chain_rest * 256 / CHAIN_BEATS, 0, UI_GOAL, 0);
}

/* What a bar shows, and where it is. */
struct Bar {
  char* name;                        /* NULL: gone */
  int at;                            /* since when, */
  int seen;                          /* and when it was last drawn */
  int part;
  int shown;                         /* runs after the part, */
  int lost;                          /* and this after that */
  int hurt_at;
  int row;                           /* 0 beside the first goal .. */
  int wide;                          /* the most it has needed: goals beside it do not hop when its name changes */
};

/* One row: a sign, a name, and the bar right of it. Theirs is red with a horned head, ours cyan with a shield; ours says for
 * its first seconds that it is to be kept safe, and flashes on red glass when it is hit. What nothing harms now (`shut`) is
 * grey. A bar stands as high as there is room and never goes up again, for goals come and go. Returns the row below it. */
#define BAR_LONG 64
#define BAR_RIGHT 258
#define BAR_RIGHT_LOW 244            /* the chain is there */
static int bar_draw(struct Frame* f, struct Bar* b, char* name, int part, int ours, int shut, int row){
  if (!name){
    b->name = NULL;
    return row;
  }
  if (!b->name || now < b->seen){
    b->at = b->seen = now;
    b->shown = b->lost = b->row = b->wide = 0;
    b->hurt_at = LONG_AGO;
  } else if (part < b->part) b->hurt_at = now;
  b->name = name;
  b->part = part;
  /* It fills up when it appears; later the lost part follows more slowly. */
  for (int n = fx_min(now - b->seen, 60); n > 0; --n){
    b->shown = part > b->shown ? fx_min(part, b->shown + 7) : part;
    b->lost = b->shown > b->lost ? b->shown : fx_max(b->shown, b->lost - 1);
  }
  b->seen = now;
  int words = hud_width(ICON_SMALL, name), w = words + BAR_LONG + 31;
  if (row < b->row) row = b->row;
  if (!row && (hud.clock > 0 || BAR_RIGHT - w < first_goal)) row = 1;
  b->row = row;
  b->wide = fx_max(b->wide, w);
  int x = (row ? BAR_RIGHT_LOW : BAR_RIGHT) - w, y = row ? ROW_Y + (row - 1) * (BAR_HIGH + 2) : 3;
  if (row){
    bars_left = fx_min(bars_left, BAR_RIGHT_LOW - b->wide);
    bars_foot = y + BAR_HIGH;
  }
  if (banded(y)) return row + 1;
  int age = now - b->at, hurt = now - b->hurt_at, struck = ours && hurt < 40, low = ours && part < 86, blinks = g_beats & (struck ? 4 : 8);
  int ink = shut ? HIDDEN_INK : !ours ? UI_FOE : struck && blinks ? UI_WHITE : UI_CYAN;
  if (!ui_unfold(f, x, y, w, BAR_HIGH, GLASS_TL | GLASS_BR | GLASS_CUT(5) | (struck || low ? GLASS_RED : 0), struck ? blinks ? UI_WHITE : UI_FOE : ours ? UI_CYAN : 0, age)) return row + 1;
  hud_tinted(f, ours || shut ? ICON_SIGN_SHIELD : ICON_SIGN_BOSS, x + 6, y + 2, low && blinks ? UI_FOE : ink, 0);
  hud_text(f, ICON_SMALL, x + 19, y + 3, name, UI_WHITE, 0);
  ui_gauge(f, x + words + 23, y + 4, BAR_LONG, 6, b->shown, b->lost, ink, 0);
  if (!ours || age > 200 || (mission.number > 5 && mission.number <= MISSIONS)) return row + 1;
  char* asks = "KEEP IT SAFE";
  int wide = hud_width(ICON_SMALL, asks);
  ui_pane(f, x + w - wide - 12, y + BAR_HIGH, wide + 9, 11, GLASS_BL | GLASS_CUT(5), 0);
  hud_text(f, ICON_SMALL, x + w - wide - 6, y + BAR_HIGH + 2, asks, UI_CYAN, 0);
  return row + 2;
}

/* Upper middle: a clock, and what something large, and something of ours, still stands. */
static void large(struct Frame* f){
  static struct Bar theirs, ours;
  if (hud.clock > 0){
    char text[16];
    int s = (hud.clock + 59) / 60, soon = hud.clock < 600;
    char* p = number_text(text, s / 60);
    *p++ = ':';
    *p++ = (char)('0' + s % 60 / 10);
    *p++ = (char)('0' + s % 10);
    *p = 0;
    int label = hud.label ? hud_width(ICON_SMALL, hud.label) + 5 : 0, w = label + hud_width(ICON_HEAD, text) + 18, x = fx_max(CLOCK_X - w / 2, first_goal);
    ui_pane(f, x, 3, w, 16, GLASS_BL | GLASS_BR | GLASS_CUT(6) | (soon ? GLASS_RED : 0), 0);
    if (hud.label) hud_text(f, ICON_SMALL, x + 9, 7, hud.label, UI_SOFT, 0);
    hud_text(f, ICON_HEAD, x + 9 + label, 5, text, soon ? g_beats & 16 ? UI_FOE : UI_WHITE : UI_GOAL, 0);
  }
  bars_left = VIEW_W;
  bars_foot = 0;
  bar_draw(f, &ours, hud.guard, hud.guarded, 1, 0, bar_draw(f, &theirs, hud.bar, hud.part, 0, hud.shut, 0));
}

/* Between the instruments: a face that speaks and blinks, its name on a tab, words that are typed. It unfolds when somebody
 * begins and falls shut when nobody has more to say. From RIVAL on it is one of the league: a jet in his colour. */
#define RIVAL 8
static void radio_box(struct Frame* f, char* text, int who, int wide){
  static char* call[8] = {"HERON", "MAGPIE", "WREN", "RAZOR", "SHARD A", "SHARD B", "NOCTURNE", "WARDEN"};
  if (text && !*text) text = NULL;
  if (text != radio || (text && who != radio_who)){
    /* Whoever has a bomb ready looks at the ground before him: then it stands at the upper left, over the sight. */
    if (text) radio_high = !hud.race && arms.special[arms.which] == ARM_BOMBS && mission.number;
    if (!text) radio_end = g_beats;
    else radio_at = radio && g_beats - radio_at > 0 ? g_beats - 2 : g_beats;
    if (text) radio_who = who;
    radio = text;
  }
  /* Where a band with large words is, too, there is no room for both: it goes down and stays there. */
  if (banded(RADIO_HIGH_Y)) radio_high = 0;
  int x0 = radio_high ? 4 : RADIO_X, y0 = radio_high ? RADIO_HIGH_Y : RADIO_Y;
  int cut = GLASS_TR | GLASS_BL | GLASS_CUT(7);
  if (!text){
    int since = g_beats - radio_end;
    if (since >= 0 && since < 3) hud_box(f, x0 + since * 24, y0 + RADIO_H / 2, wide - since * 48, 2, UI_CYAN, 0);
    return;
  }
  int rival = who >= RIVAL, foe = who > HUD_WREN && !rival, ink = rival ? g_rivals[who - RIVAL].colour : foe ? UI_FOE : UI_CYAN, since = g_beats - radio_at;
  char* name = rival ? g_rivals[who - RIVAL].name : call[who];
  int rim = foe ? UI_FOE : UI_RIM, glass = foe ? GLASS_RED : 0;
  if (since < UNFOLD_BEATS){
    ui_unfold(f, x0, y0, wide, RADIO_H, cut | glass, rim, since);
    return;
  }
  /* The face hides what is behind it: no glass there, only a frame. */
  ui_pane(f, x0 + 37, y0, wide - 37, RADIO_H, GLASS_TR | GLASS_CUT(7) | glass, rim);
  hud_box(f, x0, y0, 38, 2, rim, 0);
  hud_box(f, x0, y0 + RADIO_H - 2, 38, 2, rim, 0);
  int most = (since - UNFOLD_BEATS) * 2 + 1, long_ = 0;
  while (text[long_]) ++long_;
  int speaks = most < long_ + 60 ? g_beats / 5 & 1 : 0, blinks = (g_beats + who * 31) % 153 < 6 ? 2 : 0;
  if (rival) hud_tinted(f, ICON_RACER, x0 + 1, y0 + 2, ink, 0);
  else hud_icon(f, ICON_RADIO_HERON_0 + who * 4 + speaks + blinks, x0 + 1, y0 + 2, 0);
  /* A picture that has to find itself first. */
  if (since < 14) for (int i = 0; i < 6; ++i) hud_box(f, x0 + 1, y0 + 2 + (i * 7 + since * 5) % 35, 36, 1, i & 1 ? ink : UI_DARK, 0);
  ui_pane(f, x0, y0 - 11, hud_width(ICON_SMALL, name) + 13, 11, GLASS_TR | GLASS_CUT(6) | (foe ? GLASS_RED : 0), 0);
  hud_text(f, ICON_SMALL, x0 + 4, y0 - 9, name, ink, 0);
  int lines = ui_lines(wide - 48, text, 0), high = lines > 3 ? 9 : 11;
  ui_words(f, x0 + 43, y0 + (RADIO_H - lines * high + high - 7) / 2, wide - 48, high, text, most, 0, UI_WHITE, 0);
}

/* ---- Large words ---- */

void hud_shout(struct Frame* f, char* text, char* under, int left, int how){
  static char* last;
  static int left_then, began;
  /* In a flight that goes on it is slim and high, and the name of the mission is gone when the stick is ours. */
  int slim = mission.number && !mission.over && !hud.race;
  if (slim && text == g_missions[mission.number].name) left -= 50;
  if (menu_page() || left <= 0) return;
  if (slim) band_at = now;
  if (text != last || left > left_then || g_beats < began) began = g_beats;
  last = text;
  left_then = left;
  int since = g_beats - began, face = hud_width(ICON_NAME, text) > 300 ? ICON_HEAD : ICON_NAME;
  int ink = how > 0 ? UI_READY : how < 0 ? UI_FOE : UI_WHITE;
  /* A line shoots across and opens to a band of glass, the words come in from the right and brake. */
  int y = slim ? 21 : 48, high = under ? 40 : slim ? 25 : 28, wide = fx_min(VIEW_W, since * 80 + 80);
  if (left < 8){
    y += high * (8 - left) / 16;
    high = high * left / 8;
    if (high < 2) return;
  }
  if (since < 4){
    hud_box(f, 160 - wide / 2, y + high / 2, wide, 2, how ? ink : UI_CYAN, 0);
    return;
  }
  ui_pane(f, 160 - wide / 2, y, wide, high, how < 0 ? GLASS_RED : 0, 0);
  hud_box(f, 160 - wide / 2, y, wide, 1, how ? ink : UI_CYAN, 0);
  hud_box(f, 160 - wide / 2, y + high - 1, wide, 1, how ? ink : UI_CYAN, 0);
  if (left < 8) return;
  int x = 160 + ((256 - ui_ease(since - 3, 16)) >> 1);
  ui_middle(f, face, x, y + (face == ICON_NAME ? 4 : 9) - slim, text, since < 8 ? UI_CYAN : ink, 0);
  if (under && since > 12) ui_middle(f, ICON_SMALL, 160, y + 29, under, UI_WHITE, 0);
}

/* What has just been won rises under the points until it is counted there. While a band lies across that place it waits below. */
void hud_gain(struct Frame* f, int gain, int by, char* why, int left){
  char text[32];
  if (menu_page() || (left < 10 && left & 2)) return;
  text[0] = '+';
  number_text(text + 1, gain);
  int y = now - band_at < 3 ? 50 : 34 + (by < 2 ? -14 : 0) + left / 8, x = VIEW_W - 5;
  ui_right(f, ICON_HEAD, x, y, text, left > 70 ? UI_WHITE : UI_READY, 0);
  if (why && *why) ui_right(f, ICON_SMALL, x - hud_width(ICON_HEAD, text) - 5, y + 4, why, UI_WHITE, 0);
}

/* The key goes down and up as one would press it; the one of a drift stays down with the side of the bend, and to let go is a
 * key that comes up. */
static void key_draw(struct Frame* f){
  static short caps[KEYS_SHOWN] = {ICON_KEY_W, ICON_KEY_SPACE, ICON_KEY_F, ICON_KEY_SHIFT, ICON_KEY_C, ICON_KEY_Q, ICON_KEY_E, ICON_KEY_X, ICON_KEY_R, ICON_KEY_T, ICON_KEY_TAB, ICON_KEY_C, ICON_KEY_C, ICON_KEY_F};
  static char* what[KEYS_SHOWN] = {"STEER", "GUNS", "SPECIAL", "BOOST", "TIGHT TURN", "ROLL", "FLARES", "TURN OVER", "SWAP", "NEXT TARGET", "GOALS", "DRIFT", "LET GO!", "USE IT"};
  key_right = 0;
  if (key == NONE || (radio && !key_used && !hud.race)) return;
  int done = key_used > 0, holds = key == KEY_FIRE || key == KEY_BOOST || key == KEY_BRAKE, down = holds ? key_time % 80 > 24 : key_time % 50 > 34;
  if (key == KEY_DRIFT) down = key_time % 80 > 12;
  if (key == KEY_LET_GO) down = key_time % 24 < 8;
  int wide = key == KEY_STEER ? 68 : key == KEY_DRIFT ? 36 : icon_width(caps[key]), w = wide + hud_width(ICON_HEAD, what[key]) + 20, x = LEFT_X;
  if (!ui_unfold(f, x, KEY_Y, w, 24, GLASS_TL | GLASS_BR | GLASS_CUT(7) | (done ? GLASS_LIT : 0), done ? UI_READY : UI_RIM, done ? 99 : key_time)) return;
  if (key == KEY_STEER){
    static short four[4] = {ICON_KEY_W, ICON_KEY_A, ICON_KEY_S, ICON_KEY_D};
    for (int i = 0; i < 4; ++i) hud_icon(f, four[i] + (key_time / 20 % 4 == i), x + 6 + i * 17, KEY_Y + 3, 0);
  } else hud_icon(f, caps[key] + (down || (done && key != KEY_LET_GO)), x + 7, KEY_Y + 3, 0);
  if (key == KEY_DRIFT) hud_icon(f, bend_key + (down || done), x + 25, KEY_Y + 3, 0);
  key_right = x + w;
  hud_text(f, ICON_HEAD, x + wide + 13, KEY_Y + 5, what[key], done ? UI_READY : UI_WHITE, 0);
}

/* ---- Races ---- */

#define MAP_SIDE 56
#define MAP_X (VIEW_W - MAP_SIDE - 4)
#define MAP_Y (VIEW_H - MAP_SIDE - 4)
#define MAP_PHOTO (PHOTO_SLOTS - 1)

/* How the course that was painted last lies in its picture. */
static int map_left, map_top, map_span, map_u, map_v, map_size;

void course_spot(int x, int y, int* u, int* v){
  *u = map_u + (x - map_left) * map_size / map_span;
  *v = map_v + (map_top - y) * map_size / map_span;
}

/* The pixels are shared memory and must stay as they are until the photograph is replaced. */
void course_paint(int photo, unsigned short* pixels, int side, int (*route)[2], int n, int ink){
  int l = route[0][0], r = l, b = route[0][1], t = b;
  for (int i = 1; i < n; ++i){
    l = fx_min(l, route[i][0]);
    r = fx_max(r, route[i][0]);
    b = fx_min(b, route[i][1]);
    t = fx_max(t, route[i][1]);
  }
  map_left = l;
  map_top = t;
  map_span = fx_max(fx_max(r - l, t - b), 1);
  map_size = side - 11;
  map_u = (side - (r - l) * map_size / map_span) / 2;
  map_v = (side - (t - b) * map_size / map_span) / 2;
  fill_words((unsigned*)pixels, 0xf000f000u, side * side / 2);
  /* A dark road, then its bright line, both two pixels wide and more. */
  for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < n; ++i){
    int u0, v0, u1, v1, j = i + 1 < n ? i + 1 : 0;
    course_spot(route[i][0], route[i][1], &u0, &v0);
    course_spot(route[j][0], route[j][1], &u1, &v1);
    int m = fx_max(fx_max(fx_abs(u1 - u0), fx_abs(v1 - v0)), 1);
    for (int k = 0; k < m; ++k){
      unsigned short* p = pixels + (v0 + (v1 - v0) * k / m) * side + u0 + (u1 - u0) * k / m;
      if (pass) p[0] = p[1] = p[side] = p[side + 1] = (unsigned short)ink;
      else for (int e = -1; e <= 2; ++e) p[e - side] = p[e] = p[e + side] = p[e + 2 * side] = UI_DARK;
    }
  }
  photo_set(photo, pixels, side, side);
}

/* The course once a race, everybody on it with every picture, ourselves last. */
static void course_map(struct Frame* f){
  static int drawn_x, drawn_y, drawn_n;
  int n = fx_min(hud.gates, HUD_ROUTE);
  if (n < 2 || !g_sheet) return;
  if (hud.route[0][0] != drawn_x || hud.route[1][1] != drawn_y || n != drawn_n || !map_span){
    drawn_x = hud.route[0][0];
    drawn_y = hud.route[1][1];
    drawn_n = n;
    course_paint(MAP_PHOTO, g_sheet, MAP_SIDE, hud.route, n, UI_SOFT);
  }
  ui_pane(f, MAP_X, MAP_Y, MAP_SIDE, MAP_SIDE, GLASS_TL | GLASS_BR | GLASS_CUT(7), UI_RIM);
  hud_photo(f, MAP_PHOTO, MAP_X, MAP_Y, 1, 0);
  for (int i = fx_min(hud.racers, HUD_RACERS) - 1; i >= 0; --i){
    int u, v;
    course_spot(hud.pilot[i][0], hud.pilot[i][1], &u, &v);
    u = MAP_X + fx_clamp(u, 3, MAP_SIDE - 4);
    v = MAP_Y + fx_clamp(v, 3, MAP_SIDE - 4);
    if (i) hud_tinted(f, ICON_BLIP, u, v, g_rivals[i - 1].colour, 0);
    else hud_tinted(f, ICON_BLIP_BIG, u, v, g_beats & 8 ? UI_WHITE : UI_GOAL, 0);
  }
}

/* A difference of time with its sign, tenths and hundredths of a second. */
static void difference(struct Frame* f, int face, int x, int y, int beats, int ink){
  char text[16];
  int n = fx_abs(beats) * 5 / 3;
  text[0] = beats < 0 ? '-' : '+';
  char* p = number_text(text + 1, n / 100);
  *p++ = '.';
  *p++ = (char)('0' + n / 10 % 10);
  *p++ = (char)('0' + n % 10);
  *p = 0;
  ui_middle(f, face, x, y, text, ink, 0);
}

/* Who is next to us in the field, in the colour of his plane, and how many seconds there are between us. */
static void neighbour(struct Frame* f, int y, int who, int beats, int sign, int ink){
  if (beats <= 0 || beats >= 1200 || who < 1 || who > RACE_RIVALS) return;
  char text[8];
  char* p = number_text(text, beats / 60);
  *p++ = '.';
  *p++ = (char)('0' + beats % 60 / 6);
  *p = 0;
  hud_tinted(f, sign, 9, y + 4, ink, 0);
  int x = hud_text(f, ICON_SMALL, 15, y, g_rivals[who - 1].name, g_rivals[who - 1].colour, 0);
  hud_text(f, ICON_SMALL, x + 5, y, text, UI_WHITE, 0);
}

/* Gold, silver, bronze, and cyan for all other places. */
static int place_ink(int place){ return place == 1 ? UI_GOAL : place == 2 ? 0xFED : place == 3 ? 0x5AF : UI_CYAN; }

/* Lower left in a race: speed, the charge of the drift in the colour of its sparks, boost. */
static void dash(struct Frame* f){
  static short sparks[4] = {UI_CYAN, 0xFB4, 0x3AF, 0xF6E};
  struct RaceHud* r = &g_race_hud;
  int x = LEFT_X, y = LEFT_Y, level = r->drift_level & 3, ink = level ? sparks[level] : UI_CYAN;
  if (level == 3 && g_beats & 4) ink = UI_WHITE;
  ui_pane(f, x, y, LEFT_W, LEFT_H, GLASS_TR | GLASS_BL | GLASS_CUT(7), level ? ink : UI_RIM);
  ui_number(f, ICON_NAME, x + 58, y + 1, r->countdown ? 0 : r->speed_kmh, UI_WHITE, 0);
  hud_text(f, ICON_SMALL, x + 58, y + 13, "KM/H", UI_SOFT, 0);
  hud_text(f, ICON_SMALL, x + 5, y + 25, "DRIFT", level ? ink : UI_SOFT, 0);
  ui_gauge(f, x + 37, y + 26, 42, 6, r->drift_charge, 0, ink, 14);
  hud_tinted(f, ICON_SIGN_BOOST, x + 5, y + 33, me.bird.pushing ? UI_WHITE : UI_CYAN, 0);
  ui_gauge(f, x + 17, y + 35, 62, 5, me.bird.boost * 256 / BOOST_MOST, 0, me.bird.pushing ? UI_WHITE : UI_CYAN, 0);
}

/* Over the map: what we have picked up, and the key that lets it go. */
static void pickup(struct Frame* f){
  static int had, had_at;
  int one = g_race_hud.pickup;
  if (one != had){
    had = one;
    had_at = g_beats;
  }
  int x = VIEW_W - 42, y = MAP_Y - 34, since = g_beats - had_at;
  if (one <= PICK_NONE || one >= PICK_COUNT) return;
  if (!ui_unfold(f, x, y, 38, 31, GLASS_TL | GLASS_BR | GLASS_CUT(7), since < 20 && since & 4 ? UI_WHITE : UI_GOAL, since)) return;
  hud_tinted(f, ICON_PICK_AFTERBURNER + one - 1, x + 7, y + 3 - (since < 6 ? 6 - since : 0), UI_WHITE, 0);
  hud_text(f, ICON_SMALL, x + 30, y + 21, "F", UI_GOAL, 0);
  char* name = race_pickup_name(one);
  if (since < 90) ui_right(f, ICON_SMALL, x - 4, y + 12, name, UI_GOAL, 0);
}

/* Words of the race in the upper middle, one at a time: the countdown, wrong way, a seeker behind us, what has hit us, the
 * last lap, a lap's time against the best, the speaker. */
static void race_words(struct Frame* f){
  struct RaceHud* r = &g_race_hud;
  if (r->countdown > 0 || r->go_flash > 0){
    int step = r->countdown > 80 ? 0 : r->countdown > 40 ? 1 : r->countdown > 0 ? 2 : 3;
    int into = step == 3 ? 40 - fx_min(r->go_flash, 40) : 39 - (r->countdown - 1) % 40;
    int icon = ICON_COUNT_3 + step, y = 52 - fx_max(0, 6 - into) * 4;
    if (step == 3 && into > 30 && into & 2) return;
    hud_tinted(f, icon, 160 - icon_width(icon) / 2, y, into < 4 ? UI_WHITE : step == 3 ? UI_READY : UI_GOAL, 0);
    return;
  }
  if (r->wrong_way){
    alarm(f, "WRONG WAY", g_beats & 8);
    return;
  }
  if (r->seeker > 0){
    seeker_alarm(f, r->seeker, "SEEKER");
    return;
  }
  /* What has hit us is said in red: it is an alarm, too. */
  if (r->shout && r->shout_beats > 0 && (r->shout_colour & 15) == 15 && (r->shout_colour >> 4 & 15) < 8 && r->shout_colour >> 8 < 8){
    alarm(f, r->shout, g_beats & 4);
    return;
  }
  if (r->final_lap > 0){
    hud_shout(f, "FINAL LAP", NULL, r->final_lap, 0);
    if (r->split_beats > 0) difference(f, ICON_HEAD, 160, 92, r->split, r->split > 0 ? UI_FOE : UI_READY);
    return;
  }
  if (r->split_beats > 0){
    ui_pane(f, 116, 30, 88, 19, GLASS_TL | GLASS_BR | GLASS_CUT(6), r->split > 0 ? UI_FOE : UI_READY);
    difference(f, ICON_HEAD, 160, 34, r->split, r->split > 0 ? UI_FOE : UI_READY);
    return;
  }
  if (r->shout && r->shout_beats > 0 && (r->shout_beats > 12 || r->shout_beats & 2)) ui_middle(f, ICON_HEAD, 160, 34, r->shout, r->shout_colour, 0);
}

/* The instruments of a race; once it is over only the words that say how it has ended. */
static void racing(struct Frame* f){
  struct RaceHud* r = &g_race_hud;
  char text[32];
  if (r->over){
    /* Over the line: how it has ended, until the page with the table opens. */
    static char* ends[9] = {"FINISH", "WINNER!", "SECOND", "THIRD", "FOURTH", "FIFTH", "SIXTH", "SEVENTH", "EIGHTH"};
    time_text(text, hud.time);
    hud_shout(f, ends[hud.racers > 1 ? fx_clamp(hud.place, 0, 8) : 0], text, 60, hud.racers < 2 ? 0 : hud.place <= 3 ? 1 : -1);
    return;
  }
  dash(f);
  course_map(f);
  pickup(f);
  /* Upper left: the place, as large as it matters, and how far the next ones are. */
  if (hud.racers > 1 && place_was > 0 && place_was <= 8){
    /* A gain climbs in from below in green, a loss drops from above in red. */
    int icon = ICON_PLACE_1 + place_was - 1, since = now - place_at, ink = place_ink(place_was);
    if (since < 36 && place_up) ink = since & 4 ? UI_WHITE : place_up > 0 ? UI_READY : UI_FOE;
    hud_tinted(f, icon, 5, 3 + place_up * fx_max(0, 7 - since) * 2, ink, 0);
    /* The band of the last lap lies where their names are. */
    if (place_was > 1 && r->final_lap <= 0) neighbour(f, 38, r->ahead, r->gap_ahead, ICON_BLIP_UP, UI_FOE);
    if (place_was < hud.racers && r->final_lap <= 0) neighbour(f, 49, r->behind, r->gap_behind, ICON_BLIP_DOWN, UI_READY);
  }
  /* Upper right: lap, time, best lap. */
  int x = VIEW_W - 5;
  time_text(text, hud.time);
  ui_right(f, ICON_HEAD, x, 4, text, UI_WHITE, 0);
  char* p = number_text(text, hud.lap);
  *p++ = '/';
  number_text(p, hud.laps);
  ui_right(f, ICON_HEAD, x, 18, text, UI_GOAL, 0);
  ui_right(f, ICON_SMALL, x - hud_width(ICON_HEAD, text) - 4, 22, "LAP", UI_SOFT, 0);
  if (hud.best > 0){
    time_text(text, hud.best);
    ui_right(f, ICON_SMALL, x, 34, text, UI_READY, 0);
    ui_right(f, ICON_SMALL, x - hud_width(ICON_SMALL, text) - 4, 34, "BEST", UI_SOFT, 0);
  }
  if (r->slip > 30 && !r->countdown && !r->taunt){
    ui_pane(f, 118, 204, 84, 20, GLASS_TL | GLASS_BR | GLASS_CUT(5), 0);
    ui_middle(f, ICON_SMALL, 160, 206, r->slip >= 250 ? "PULL OUT!" : "SLIPSTREAM", r->slip >= 250 ? UI_READY : UI_WHITE, 0);
    ui_gauge(f, 124, 216, 70, 5, r->slip, 0, r->slip >= 250 ? UI_READY : UI_CYAN, 0);
    if (r->slip >= 250){
      /* To either side. */
      hud_icon(f, ICON_KEY_A + (g_beats >> 3 & 1), 99, 206, 0);
      hud_icon(f, ICON_KEY_D + (g_beats >> 3 & 1), 204, 206, 0);
    }
  }
  race_words(f);
  key_draw(f);
  radio_box(f, r->taunt, RIVAL - 1 + fx_clamp(r->taunt_who, 1, RACE_RIVALS), RACE_RADIO_W);
}

/* While the eye goes round us or somebody else holds the stick only the radio and the large words are there. */
void hud_draw(struct Frame* f){
  tags = 0;
  if (menu_page()) return;
  if (hud.race){
    racing(f);
    return;
  }
  if (me.leads == LEADS_BACK) alarm(f, "AUTOPILOT", g_beats & 16);
  if (!scene_runs() && !me.falling && !mission.over && !me.leads){
    contacts(f);
    marks(f);
    blows(f);
    sights(f);
    alarms(f);
    meters(f);
    weapons(f);
    if (mission.number){
      goals(f);
      score(f);
      large(f);
    }
    key_draw(f);
  }
  if (!mission.over && g_target[TARGET_ME].hull <= 0 && *cause) alarm(f, cause, 0);
  if (!mission.number && !scene_runs()){
    if (me.title && g_places) hud_shout(f, land_name(g_places[me.place].name), NULL, me.title, 0);
  }
  radio_box(f, hud.radio, (unsigned)hud.face < 8 ? hud.face : 0, RADIO_W);
}
