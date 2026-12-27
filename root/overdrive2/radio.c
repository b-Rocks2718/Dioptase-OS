/* The radio. A cassette plays in layers that come and go with how one drives; a rival has a piece of its
 * own. Whoever speaks does so over it, and the words run over the display while they are spoken: the only
 * place with words on the road. All lines stand in data/lines.txt. */
#include "../crt/string.h"
#include "radio.h"
#include "hud.h"
#include "rival.h"
#include "plat.h"
#include "icons.h"
#include "night.h"

#define LINES_MAX 512
#define LINE_LONG 48
/* One spoken line. */
struct Line {
  short who;
  short mood;
  int name;                          /* offsets into the text */
  int text;
  int long_;                         /* letters of the text */
};
static struct Line lines[LINES_MAX];
static int nline;
static char* book;                   /* the file, its words zero-ended by radio_load */

#define QUEUE 12
static short queue[QUEUE];           /* lines still to be said */
static int queued;
static int pause;                    /* beats before the next one */
static char shown[LINE_LONG];        /* what stands on the display */
static int letters;                  /* of it, how many already */
static int whole;
static int who_speaks;               /* -1: nobody, the radio itself */
static int stays;                    /* beats it stays */
static int open;                     /* how far the display has come up, 0..16 */

static int piece;                    /* that plays now */
static int rival_piece;
static int rival_layers;
static int since_rival;              /* beats since that has ended */
static int still_for;                /* beats of no music at all */
static int cruises;                  /* the drums have joined */
static int layers_now;
static int clean;                    /* beats of driving fast without touching anything */
static int tunnel;
static int turned;                   /* the knob, in this beat */
static int chosen;                   /* the cassette has been put in by hand: it stays */

/* What Lou says when nothing happens for a while: one after the other, chat_01 ..., each once. */
#define CHATS 16
#define SILENCE (60 * 75)
static int silent;                   /* beats since somebody has spoken */
static int asked;                    /* beats left in which a flash is an answer */

static char who_names[] = "lou\0odette\0bram\0ines\0pim\0po\0veit\0sal\0close\0nell\0kit\0";
static char mood_names[] = "calm\0warm\0warn\0pace\0quiet\0dry\0";

/* The number of a word in a list of zero-ended ones, or -1. */
static int number_in(char* list, char* word){
  for (int n = 0; *list; ++n){
    if (streq(list, word)) return n;
    list += strlen(list) + 1;
  }
  return -1;
}

/* Cut the next word out of a line. */
static char* word(char** at){
  char* s = *at;
  while (*s == ' ') ++s;
  char* from = s;
  while (*s && *s != ' ' && *s != '\n') ++s;
  if (*s == ' ') *s++ = 0;
  *at = s;
  return from;
}

int radio_load(void){
  int bytes = 0;
  char* file = (char*)plat_map_file("/overdrive2/data/lines.txt", &bytes);
  if (!file) return -1;
  book = (char*)plat_alloc(bytes + 4);
  if (!book) return -1;
  memcpy(book, file, bytes);
  book[bytes] = 0;
  nline = 0;
  char* at = book;
  while (*at && nline < LINES_MAX){
    char* end = at;
    while (*end && *end != '\n') ++end;
    int more = *end != 0;
    *end = 0;
    if (*at && *at != '#'){
      struct Line* l = &lines[nline];
      l->name = (int)word(&at) - (int)book;
      l->who = (short)number_in(who_names, word(&at));
      l->mood = (short)number_in(mood_names, word(&at));
      while (*at == ' ') ++at;
      l->text = (int)at - (int)book;
      l->long_ = strlen(at);
      if (l->who >= 0 && l->mood >= 0 && l->long_ && l->long_ < LINE_LONG) nline += 1;
      else {
        int args[1];
        args[0] = (int)(book + l->name);
        plat_log("overdrive2: data/lines.txt: a line cannot be used (its name is '%s')\n", args);
      }
    }
    at = end + more;
  }
  who_speaks = -1;
  return 0;
}

int radio_tell(char* name){
  int found = 0;
  for (int i = 0; i < nline; ++i){
    if (!streq(book + lines[i].name, name)) continue;
    if (!found && *name != '*'){
      if (st.said[i >> 5] >> (i & 31) & 1) return 0;
      st.said[i >> 5] |= 1 << (i & 31);
    }
    found = 1;
    if (queued < QUEUE) queue[queued++] = (short)i;
  }
  return found;
}

void radio_skip(char* name){
  for (int i = 0; i < nline; ++i) if (streq(book + lines[i].name, name)) st.said[i >> 5] |= 1 << (i & 31);
}

void radio_hush(void){
  queued = 0;
  audio_say_stop();
  if (who_speaks >= 0) stays = 0;
}

int radio_tell_about(char* what, char* which){
  char name[32];
  int n = 0;
  while (*what && n < 20) name[n++] = *what++;
  while (*which && n < 31) name[n++] = *which++;
  name[n] = 0;
  return radio_tell(name);
}

static void chat(void){
  if (asked && asked-- && me.flash == 24){
    asked = 0;
    radio_tell("chat_flash");
  }
  if (radio_busy() || rival_duel() || me.scene || me.car.v < SPEED(20)){
    silent = radio_busy() || rival_duel() ? 0 : silent;
    return;
  }
  if (++silent < SILENCE) return;
  silent = 0;
  if (st.stage >= 9) return;
  for (int i = 1; i <= CHATS; ++i){
    char number[3];
    number[0] = (char)('0' + i / 10);
    number[1] = (char)('0' + i % 10);
    number[2] = 0;
    if (!radio_tell_about("chat_", number)) continue;
    if (i == 5) asked = 60 * 9;
    return;
  }
}

/* For whoever has beaten somebody and does not find the next road: after three minutes in places where
 * nobody waits any more the station says where it goes on, and after five more once again. */
static void nudge(void){
  static int since;                  /* beats of driving about */
  static int by;                     /* what had been done then, and where that was */
  static char where[7] = {REGION_COAST, REGION_CITY, REGION_HARBOUR, REGION_FLATS, REGION_PASS, REGION_TIDE, REGION_RING};
  /* From where the new way leads there. */
  static char from[7] = {REGION_COAST, REGION_COAST, REGION_CITY, REGION_HARBOUR, REGION_FLATS, REGION_COAST, REGION_TIDE};
  int n = 0;
  while (n < 6 && st.rivals >> (n + 1) & 1) ++n;
  int there = st.region == where[n];
  int now = n * 2 + there;
  if (by != now) since = 0;
  by = now;
  if (rival_duel() || st.stage >= 9 || me.scene) return;
  since += 1;
  if ((since != 60 * 180 && since != 60 * 480) || radio_busy()) return;
  char which[3];
  which[0] = (char)('0' + n);
  which[1] = !there && st.region != from[n] ? 'x' : 0;
  which[2] = 0;
  /* Who waits here, or how one gets there from where one is; and much later what opens the way. */
  if (!there && n && since > 60 * 200){
    which[1] = 0;
    radio_tell_about("*more_", which);
  } else radio_tell_about(there ? "*here_" : "*lost_", which);
}

int radio_busy(void){ return queued || (who_speaks >= 0 && stays); }

void radio_note(char* text, int beats){
  if (radio_busy()) return;
  strncpy(shown, text, LINE_LONG - 1);
  whole = letters = strlen(shown);
  who_speaks = -1;
  stays = beats;
}

/* The next line out of the queue. */
static void speak(void){
  struct Line* l = &lines[queue[0]];
  queued -= 1;
  for (int i = 0; i < queued; ++i) queue[i] = queue[i + 1];
  strncpy(shown, book + l->text, LINE_LONG - 1);
  whole = l->long_;
  letters = 0;
  who_speaks = l->who;
  stays = 1;
  audio_say(l->who, shown, l->mood);
}

/* What Lou plays where one has just got to, as long as no cassette is in. */
static int programme(void){
  int late = night_hour();
  if (late == HOUR_DAY) return MUSIC_SUNRISE;
  switch (st.region){
  case REGION_COAST: return late <= HOUR_AFTERGLOW ? MUSIC_CORNICHE : late < HOUR_LATE ? MUSIC_PORT : MUSIC_COAST;
  case REGION_CITY: return late < HOUR_RAIN ? MUSIC_CITY_NEON : MUSIC_UNDERPASS;
  case REGION_HARBOUR: return MUSIC_STEEL;
  case REGION_FLATS: return late < HOUR_RAIN ? MUSIC_FLATS : MUSIC_RAIN_GLASS;
  case REGION_PASS: return MUSIC_PASS;
  case REGION_TIDE: return MUSIC_DROWNED;
  case REGION_RING: return MUSIC_RING;
  default: return MUSIC_COAST;
  }
}

/* Which layers of a cassette sound, by how one drives. */
static int layers_of_drive(void){
  struct Car* c = &me.car;
  int mask = LAYER_STAND;
  clean = c->v > SPEED(50) && !me.hurt && !(c->did & (DID_SCRAPE | DID_HIT)) ? clean + 1 : 0;
  if (c->v > SPEED(6)) mask |= LAYER_ROLL;
  cruises = c->v > SPEED(cruises ? 28 : 33);
  if (cruises) mask |= LAYER_CRUISE;
  if (clean > 200 || c->rushing) mask |= LAYER_FAST;
  if (c->rushing) mask |= LAYER_OVERDRIVE;
  return mask;
}

void radio_beat(void){
  open = fx_clamp(open + (stays || queued ? 2 : -1), 0, 16);
  chat();
  nudge();
  /* Music. When a duel is over its piece goes on, thin, until everybody has said what there is to say, and
   * until it is sure that no other try begins. */
  int want = rival_piece ? rival_piece : still_for ? MUSIC_NONE : st.radio ? st.radio : programme();
  since_rival = rival_piece ? 0 : since_rival + 1;
  int thin = want != piece && !rival_piece && piece > MUSIC_CASSETTE_COUNT && (since_rival < 200 || radio_busy()) && since_rival < 1500 && !me.scene;
  if (still_for) still_for -= 1;
  if (want != piece && !thin){
    if (turned && want && piece) audio_tune(want);     /* somebody turns the knob */
    else audio_music(want);
    piece = want;
    layers_now = -1;
  }
  turned = 0;
  int mask = thin ? LAYER_STAGE_1 : rival_piece ? rival_layers | (me.car.rushing ? LAYER_OVERDRIVE : 0) : layers_of_drive();
  if (mask != layers_now) audio_layers(layers_now = mask);
  tunnel = fx_toward(tunnel, me.car.lie.sample->room == ROOM_TUNNEL ? 200 : 0, 4);
  if (g_beats % 4 == 0) audio_radio(tunnel ? 255 - tunnel / 4 : 255, tunnel, me.still > 150 ? fx_min(me.still - 150, 255) : 0);
  /* Words. */
  if (who_speaks >= 0 && letters < whole){
    /* They appear as they are spoken: some twenty letters a second. */
    if (g_beats % 3 == 0) letters += 1;
    stays = 70;
  } else if (who_speaks >= 0 && audio_say_busy()) stays = 70;
  else if (stays) stays -= 1;
  else who_speaks = -1;
  if (queued && (!stays || (who_speaks >= 0 && stays < 40)) && !audio_say_busy()){
    if (pause) pause -= 1;
    else {
      speak();
      /* Whoever goes on takes a breath; somebody else waits a little; Pim and Po never do. */
      int then = queued ? lines[queue[0]].who : -1;
      int twins = (who_speaks == WHO_PIM || who_speaks == WHO_PO) && (then == WHO_PIM || then == WHO_PO);
      pause = then == who_speaks || twins ? 14 : 44;
    }
  }
}

void radio_tape(int number){
  st.radio = number == st.radio ? 0 : number;
  chosen = 1;
  turned = 1;
}

void radio_found(int number){
  st.radio = number;
  chosen = 0;
}

void radio_arrive(void){
  rival_piece = 0;                   /* whatever a place has played, the next one plays its own */
  if (!chosen) st.radio = 0;
}

void radio_still(int beats){ still_for = fx_max(still_for, beats); }

/* The next cassette of those that have been found; behind the last one the station again. */
void radio_next(void){
  int n = st.radio;
  do n = (n + 1) % (MUSIC_CASSETTE_COUNT + 1);
  while (n && !(st.cassettes >> n & 1));
  st.radio = n;
  chosen = n != 0;
  turned = 1;
  if (!n) radio_note("Night Road  104.5", 130);
}

void radio_piece(int p, int layers){
  rival_piece = p;
  rival_layers = layers;
}

/* The display: a strip of dark glass at the lower edge that is there only while it has something to show. */
void radio_draw(struct Frame* f){
  if (!open || me.scene > 1) return;
  int fade = 16 - open;
  hud_icon(f, ICON_RADIO, 10, 219, fade);
  static short marks[WHO_COUNT] = {ICON_VOICE_LOU, ICON_VOICE_ODETTE, ICON_VOICE_BRAM, ICON_VOICE_INES, ICON_VOICE_TWINS, ICON_VOICE_TWINS, ICON_VOICE_VEIT, ICON_VOICE_SAL,
                                   ICON_VOICE_RADIO, ICON_VOICE_NELL, ICON_VOICE_KIT};
  if (!stays) return;
  hud_icon(f, who_speaks < 0 ? ICON_VOICE_RADIO : marks[who_speaks], 18, 222, fade);
  char text[LINE_LONG];
  for (int i = 0; i < letters; ++i) text[i] = shown[i];
  text[letters] = 0;
  hud_text(f, ICON_LED, 30, 221, text, 0, stays < 12 ? 16 - stays : fade);
}

/* The lines of the name card_N, broken where the half of a card ends. */
void radio_card(struct Frame* f, int card, int x, int y){
  char name[8];
  strncpy(name, "card_0", 7);
  name[5] = (char)('0' + card);
  for (int i = 0; i < nline; ++i){
    if (!streq(book + lines[i].name, name)) continue;
    char* s = book + lines[i].text;
    char row[LINE_LONG];
    int n = 0;
    while (*s){
      /* The next word, if it still fits. */
      int k = 0;
      int from = n;
      if (n) row[n++] = ' ';
      while (s[k] && s[k] != ' ') row[n++] = s[k++];
      row[n] = 0;
      if (from && hud_width(ICON_HAND, row) > 58){
        row[from] = 0;
        hud_text(f, ICON_HAND, x, y, row, 0, 0);
        y += 9;
        n = 0;
        continue;
      }
      s += k;
      while (*s == ' ') ++s;
    }
    if (n) hud_text(f, ICON_HAND, x, y, row, 0, 0);
    y += 9;
  }
}
