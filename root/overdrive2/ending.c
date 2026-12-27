/* The end. In the yard the car stands, and nothing is said about it. The lamps go out from the edges inward,
 * as they always have, and this time it is only quiet. Then a morning, a seat that is moved forward, and the
 * names. The very last thing is a key, the one with which it all began. */
#include "ending.h"
#include "night.h"
#include "radio.h"
#include "hud.h"
#include "icons.h"
#include "figures.h"
#include "figure_format.h"
#include "traffic.h"
#include "thing.h"

#define QUIET 1                      /* the lamps go out */
#define DARK 2                       /* steps, a hand, three words */
#define MORNING 3                    /* somebody else sits down */
#define NAMES 4                      /* they drive, the names go by */
#define LAST 5                       /* black, and a key */
static int part;
static int beats;                    /* since this part has begun */
static int stalls;                   /* how the new driver drives */

int ending_runs(void){ return part; }
int ending_driven(void){ return part >= MORNING; }

static void next(int p){
  part = p;
  beats = 0;
}

/* Nothing of the car is heard any more: the game's own sounds have stopped with its last beat. */
static void engine_off(void){
  audio_engine(0, 1, 0, 0);
  audio_road(0, 0);
  audio_surface(0, 0, 0, 0);
}

void ending_begin(void){
  if (part) return;
  me.scene = 1;
  radio_hush();
  engine_off();
  next(QUIET);
}

/* Words in the dark or over the picture, in handwriting. */
static void words(struct Frame* f, char* text, int y, int since, int until){
  if (beats < since || beats > until) return;
  int fade = fx_max(fx_max(16 - (beats - since) / 2, 16 - (until - beats) / 2), 0);
  int x = (VIEW_W - hud_width(ICON_HAND, text)) / 2;
  hud_text(f, ICON_HAND, x + 1, y + 1, text, 0x111 | FLAT_FULL, fade);
  hud_text(f, ICON_HAND, x, y, text, 0xEFF | FLAT_FULL, fade);
}

static void quiet_beat(void){
  struct Car* c = &me.car;
  c->v = 0;
  if (beats == 70) radio_piece(MUSIC_HOME, 1);
  if (beats == 160) radio_piece(MUSIC_HOME, 0);
  /* From the edges inward, every second and a half. */
  if (beats >= 200 && (beats - 200) % 90 == 0 && me_lamps()){
    int lo = 0;
    int hi = LAMPS_MOST - 1;
    while (!(me.burning >> lo & 1)) ++lo;
    while (!(me.burning >> hi & 1)) --hi;
    me.burning &= ~(1 << lo | 1 << hi);
    audio_effect(SFX_LAMP_BACK, 60);
  }
  if (beats % 8 == 0) audio_hum(HUM_COOLING, fx_clamp(beats / 2 - 60, 0, 170));
  if (!me_lamps() && beats > 640) next(DARK);
}

static void dark_beat(void){
  static short steps[6] = {60, 98, 134, 172, 208, 240};
  for (int i = 0; i < 6; ++i) if (beats == steps[i]) audio_effect(SFX_GRAVEL_STEP, 90 + i * 22);
  if (beats == 300) audio_effect(SFX_BONNET_PAT, 200);
  if (beats == 420) audio_say(WHO_NELL, "There you are.", MOOD_QUIET);
  if (beats == 560) audio_hum(HUM_COOLING, 0);
  if (beats > 760) next(MORNING);
}

static void morning_beat(void){
  if (beats == 1){
    me.scene = 3;                    /* the eye goes round the car */
    night_force(HOUR_DAY, 1);
    night_beat();
    me.burning = (1 << st.lamps) - 1;
    audio_room(ROOM_GARAGE);
  }
  if (beats == 30) audio_effect(SFX_SEAT_SLIDE, 230);
  if (beats == 110) audio_say(WHO_KIT, "I can't reach the pedals.", MOOD_WARM);
  if (beats == 250) audio_effect(SFX_SEAT_SLIDE, 230);
  if (beats == 330) audio_say(WHO_NELL, "Belt.", MOOD_DRY);
  if (beats == 430) audio_effect(SFX_KEY_TURN, 230);
  if (beats == 470) audio_effect(SFX_STARTER, 230);
  if (beats == 600){
    /* The nose to the road. */
    car_place(&me.car, region_edge("Lane.0"), M(22), 0, 0);
    radio_piece(MUSIC_CREDITS, 31);
    audio_room(ROOM_OPEN);
    me.scene = 1;
    next(NAMES);
  }
}

/* They drive down the lane in jerks, and it gets better. */
static void names_beat(void){
  struct Car* c = &me.car;
  struct Drive d;
  int speed = SPEED(5) + fx_min(beats, 2400) * 14;
  if (beats < 900 && beats % 150 < 40) speed = 0;
  if (beats < 700 && beats % 150 == 8){
    stalls += 1;
    audio_effect(SFX_EXHAUST_POP, 170);
  }
  drive_follow(c, &d, fx_sin(beats * 190) * fx_max(3600 - beats, 0) >> 13, speed);
  if (!speed) d.brake = 180;
  c->did = 0;
  car_tick(c, &d);
  static int foot;                   /* it does not flutter as the driver's rule does */
  foot = fx_toward(foot, d.gas, 6);
  audio_engine(c->v / 656 * 60, c->v > SPEED(20) ? 3 : c->v > SPEED(9) ? 2 : 1, foot, ENG_RUNNING);
  if (beats == 200) audio_say(WHO_NELL, "Slowly. Let it do the work.", MOOD_WARM);
  if (beats == 1000) audio_say(WHO_KIT, "It pulls to the left.", MOOD_WARM);
  if (beats == 1200) audio_say(WHO_NELL, "It always has.", MOOD_QUIET);
  if (met(MET_KIT)){
    if (beats == 2100) audio_say(WHO_KIT, "It waited for me. In the tunnel.", MOOD_QUIET);
    if (beats == 2400) audio_say(WHO_NELL, "I know. She would have.", MOOD_QUIET);
  }
  if (beats > 60 * 92) next(LAST);
}

int ending_beat(struct Input* in){
  beats += 1;
  if (part == QUIET) quiet_beat();
  else if (part == DARK) dark_beat();
  else if (part == MORNING) morning_beat();
  else if (part == NAMES) names_beat();
  else if (part == LAST){
    if (beats == 1){
      radio_piece(0, 0);
      engine_off();
    }
    radio_still(60);
    if (beats > 120 && in->pressed & IN_GAS){
      part = 0;
      me.scene = 0;
      st.stage = 9;
      night_force(-1, 1);
      g_keep = 1;
      return 1;
    }
  }
  return 0;
}

/* What the photographer has seen of this night, one after the other, as large as on paper: they come in from
 * the right and go again. */
static void prints_draw(struct Frame* f){
  int k = (beats - 700) / 520;
  int t = (beats - 700) % 520;
  if (beats < 700) return;
  for (int i = 0; i < PHOTOS; ++i){
    if (!(st.photos >> i & 1) || k--) continue;
    int in = fx_max(fx_max(40 - t, t - 440), 0);
    int x = 136 + in * in / 8;
    if (x >= VIEW_W) return;
    hud_photo(f, i, x + 8, 14, 2, 0);
    hud_icon(f, ICON_PHOTO_LARGE, x, 6, 0);
    return;
  }
}

/* The names, one group after the other, at the left: who did what. */
#define GROUPS 11
#define NAME_BEATS 456
static void names_draw(struct Frame* f){
  static char* who[GROUPS];
  static char* what[GROUPS];
  if (!who[0]){
    who[0] = "OVERDRIVE 2";             what[0] = "a demo for the Dioptase computer";
    who[1] = "Claude Opus 5.6";         what[1] = "design, story, game, coast, ring";
    who[2] = "GPT-6.3 Astra";           what[2] = "renderer";
    who[3] = "GPT-6.3 Astra";           what[3] = "roads, the drowned road";
    who[4] = "GPT-6.3 Astra";           what[4] = "pictures, light, harbour, the day";
    who[5] = "Gemini 4 Neon";           what[5] = "cars, people, films, the flats";
    who[6] = "Gemini 4 Neon";           what[6] = "sound, music, voices, the pass";
    who[7] = "Gemini 4 Neon";           what[7] = "the city";
    who[8] = "first on the road";       what[8] = "Sonnet 5.6, GPT-6.2 Sol, Neon";
    who[9] = "after OVERDRIVE";         what[9] = "by Gemini 4 Neon";
    who[10] = "and thank you";          what[10] = "for driving with us";
  }
  int k = (beats - 420) / NAME_BEATS;
  int t = (beats - 420) % NAME_BEATS;
  if (beats < 420 || k >= GROUPS) return;
  int fade = fx_max(fx_max(16 - t / 3, 16 - (NAME_BEATS - 30 - t) / 3), 0);
  if (fade > 15) return;
  hud_text(f, ICON_MENU, 21, 181, who[k], 0x211, fade);
  hud_text(f, ICON_MENU, 20, 180, who[k], 0x7DF, fade);
  hud_text(f, ICON_LED, 21, 197, what[k], 0x211, fade);
  hud_text(f, ICON_LED, 20, 196, what[k], 0xFFF, fade);
}

/* The picture under the words goes dark, 0..16. */
static void veil(struct Frame* f, int k){
  f->tint = 0;
  f->tint_by = fx_clamp(k, 0, 16);
}

void ending_draw(struct Frame* f){
  if (part == QUIET){
    f->edges = fx_clamp(beats / 3, 0, 256);
    if (beats > 420) veil(f, (beats - 420) / 14);
  } else if (part == DARK){
    veil(f, 16);
    words(f, "There you are.", 112, 420, 640);
  } else if (part == MORNING){
    veil(f, beats < 20 ? 16 : 16 - (beats - 20) / 8);
    words(f, "I can't reach the pedals.", 206, 110, 230);
    words(f, "Belt.", 206, 330, 420);
  } else if (part == NAMES){
    words(f, "Slowly. Let it do the work.", 214, 200, 380);
    words(f, "It pulls to the left.", 214, 1000, 1160);
    words(f, "It always has.", 214, 1200, 1380);
    if (met(MET_KIT)){
      words(f, "It waited for me. In the tunnel.", 214, 2100, 2330);
      words(f, "I know. She would have.", 214, 2400, 2620);
    }
    prints_draw(f);
    names_draw(f);
    if (beats > 60 * 90) veil(f, (beats - 60 * 90) / 7);
  } else if (part == LAST){
    veil(f, 16);
    if (beats > 60){
      hud_icon(f, beats % 60 > 34 ? ICON_KEY_W_DOWN : ICON_KEY_W, VIEW_W / 2 - 6, 106, fx_max(16 - (beats - 60) / 4, 0));
      hud_icon(f, ICON_WORDS_END, VIEW_W / 2 - 45, 130, fx_max(16 - (beats - 120) / 4, 0));
    }
  }
}
