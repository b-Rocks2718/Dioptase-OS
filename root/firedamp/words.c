/* Names and texts; see words.h. */
#include "plat.h"
#include "num.h"
#include "words.h"

char* word_stratum[STRATA] = {
  "Firedamp", "The Cinder Galleries", "Rootwell", "The Drowned Cistern", "The Rime Vaults",
  "The Slag Foundry", "The Salt Cathedral", "The Damp", "The Crucible"
};
char* word_way[STRATA] = {
  "", "up to the Cinder Galleries", "down to Rootwell", "down to the Drowned Cistern", "down to the Rime Vaults",
  "down to the Slag Foundry", "down to the Salt Cathedral", "down to the Damp", ""
};
char* word_boss[STRATA] = {
  "", "Old Hundredweight", "The Mother of Moths", "The Weir", "Tam, Who Sat Down",
  "The Foreman", "The Choir", "Its Own Shape", ""
};
char* word_boss_end[STRATA] = {
  "", "Old Hundredweight has come to its last stop.", "The Mother of Moths has found her light.", "The Weir lets go of the water.", "Tam is asleep.",
  "The Foreman goes home.", "The Choir has sung.", "Its own shape, at last.", ""
};

char* word_lamp[32] = {
  "", "", "", "",
  "the tally hut", "the engine house", "the sump", "the hearth",
  "the glasshouse", "the rolling way", "under the roots", "the hearth",
  "the baths", "the crypt", "the foot of the hall", "the hearth",
  "the ice columns", "the belfry", "the melt lake", "the hearth",
  "the sorting line", "the press line", "the quench walk", "the hearth",
  "the rose nave", "the stalls", "the novice's hall", "the hearth",
  "the grey garden", "the hall of masks", "the great mouth", "the hearth"
};

char* word_hue[HUES] = {"Carbon", "Copper", "Strontium", "Sodium", "Potassium", "Magnesium", "Cryolite", "Sulphur"};
char* word_hue_text[HUES] = {
  "Plain fire. It lights whatever burns.",
  "Green fire. It bounces, leaps from foe to foe, and runs along metal.",
  "Crimson fire. It sticks to what it hits, and burns there.",
  "Yellow fire. A blast at close range, and an explosion in water.",
  "Violet fire. It finds its own way to a foe, and burns even in bad air.",
  "White fire. Fast as light, and iron is no obstacle to it.",
  "Pale fire. It is cold: water turns to ice, lava to stone, foes to statues.",
  "Blue fire. It falls in an arc and creeps along the ground both ways."
};
char* word_hue_use[HUES] = {
  "For whatever burns: wood, coal, oil and rope give flame back.",
  "For coils, for green crust, and for rooms full of iron.",
  "For whoever runs, and for whatever is slow to burn.",
  "For a crowd close by, and for everything that swims.",
  "For water, for bad air, and for whoever hides.",
  "For doors that wait for white light, and for foes behind iron.",
  "For crossing water and lava, and for whoever is too quick.",
  "For whatever crawls, and for what lies out of sight below."
};
char* word_hue_found[HUES] = {
  "Plain fire.",
  "Green fire. Metal carries it.",
  "Crimson fire. It clings.",
  "Yellow fire. It hates water.",
  "Violet fire. It needs no air.",
  "White fire. Iron is no obstacle to it.",
  "Pale fire. It is cold.",
  "Blue fire. It creeps."
};
char* word_form[FORMS] = {"Jet", "Bomb", "Nova", "Lance", "Brazier", "Wisps"};
char* word_form_found[FORMS] = {
  "A long breath of fire.",
  "A coal that bursts.",
  "A ring of fire.",
  "A straight line of fire.",
  "A fire that stays where it is.",
  "Three sparks that wait."
};
char* word_form_text[FORMS] = {
  "A breath of fire, for as long as you hold the key. In the air it carries you a little.",
  "A burning coal that bursts, and breaks rock.",
  "A ring of fire, out in every direction.",
  "A straight line through everything soft.",
  "A fire that stays where you set it down, and spits by itself.",
  "Three sparks that wait for a foe."
};
char* word_gift[4] = {"Dash", "Puff", "Burrow", "Sail"};
char* word_gift_found[4] = {
  "Wherever you steer.",
  "Once more, on nothing but steam.",
  "Earth gives way to it now.",
  "Warm air carries you."
};
char* word_gift_text[4] = {
  "Wherever you steer, upward too: along the ground, or once through the air.",
  "Leap again in the air, on nothing but steam.",
  "A dash goes through earth now, not only through sand and ash.",
  "Hold leap in the air to glide. Warm air lifts you."
};

char* word_tally[TALLIES_ALL] = {
  "Tam", "Ansa", "Corrie", "Ilse", "Bram", "Odd", "Jorun", "Petra", "Nils", "Wenna", "Hob", "Maud",
  "Siv", "Garth", "Lotte", "Per", "Una", "Fitch", "Dagny", "Quern", "Rook", "Tilda", "Ash", "Marl"
};
char* word_tally_trade[TALLIES_ALL] = {
  "Carter. He carried what nobody else could lift.",
  "Sweeper. Nothing she swept up was ever lost.",
  "Runner. She was there before the bell was.",
  "Baker. She had the second best fire in the world.",
  "Driller. He never stopped at the first wall.",
  "Striker. Three taps, and then a blow.",
  "Dyer. One colour was never enough for her.",
  "Mason. The walls leaned on her.",
  "Diver. He said that water is only slow air.",
  "Paymistress. She counted twice, and it was always more.",
  "Gambler. He was at his best with nothing left.",
  "Midwife. She did not give up on anybody.",
  "Lamplighter. She left every lamp a little brighter.",
  "Clerk of fuel. A bucket of coal lasted him a week.",
  "Auctioneer. She had said it before you thought it.",
  "Watchman. He sat so still that the birds forgot him.",
  "Chimney sweep. She went up where others looked up.",
  "Fuse maker. With him, one thing led to another.",
  "Smith. She made shields, in a place without wars.",
  "Surveyor. There was no room that he had not paced.",
  "Hoistman. He saw it all from above, and said so.",
  "Rigger. She knew no up and no down.",
  "Shot firer. The small one with the big bangs.",
  "The last stoker. On watch."
};
char* word_tally_does[TALLIES_ALL] = {
  "A quarter more room for your flame",
  "Warmth and embers fly to you from far away",
  "A dash burns what is in its way",
  "Fires warm you twice as fast",
  "Your spits go through the first foe",
  "Every fourth spit is a great one",
  "A second hue on a burning foe bursts",
  "Every blow takes a third less from you",
  "Water drains you half as fast",
  "Half as many embers again",
  "With little flame left, you do double harm",
  "Your last ember glows twice as long",
  "Your light reaches further, the Damp drinks less",
  "Specials cost a third less",
  "You spit faster",
  "Sitting still kindles your flame",
  "Higher leaps, and one more in the air",
  "A burning foe sets fire to the next one",
  "A blow in every fight or so is caught",
  "The map shows what is hidden",
  "From above, you do half as much harm again",
  "Faster on walls and ceilings",
  "Foes burst when they die",
  "Once after each rest, your fire returns"
};

int word_sentence(char* s){
  int n = 0;
  while (s[n] && !((s[n] == '.' || s[n] == '?' || s[n] == '!') && s[n + 1] == ' ')) n++;
  return s[n] ? n + 1 : n;
}

/* Six for each stratum. */
static char* tablets[48] = {
  "TALLY HUT. Take your brass going down. Hang it up coming home. A tag on the hook is a Stoker at supper.",
  "To the shot firer: the wall behind the pumps is thin. Do NOT lean on it. Do NOT store powder there. Who stored powder there?",
  "Found today: one glove, one spoon, one salamander. The salamander has been returned to the fire.",
  "RULES OF THE GALLERIES. One: feed the hearth. Two: feed each other. Three: no whistling near the firedamp.",
  "Day 211 of the Damp. We no longer hear the seventh hearth. Marl says it is only the wind. There is no wind.",
  "Old Hundredweight ran today without a driver. It was on time. It has never once been on time before.",

  "NURSERY. Orange, lemon, fig. Please do not talk to the fig.",
  "The roots found the lamp oil. They like it. I would not have thought so.",
  "Moth, silk, eleven yards. Moth, silk, forty yards. It is a VERY large moth.",
  "Whoever planted the red ones: they bite.",
  "Day 260. The moths have eaten the lamps on the lower stair. Not the glass. The light.",
  "She only wants a flame to lay her eggs around. We gave her one, once. It was warm that winter.",

  "PUMP HOUSE. One wheel for each mark on the glass. Ask before you turn. There may be somebody downstairs.",
  "The faces were my idea. The ears were his. We do not speak of the noses.",
  "Water at the fourth step. Water at the ninth step. I have stopped counting steps.",
  "SODIUM STORE. KEEP DRY. I mean it. KEEP DRY.",
  "There is something in the sluice. It opened the sluice by itself, from the inside.",
  "Day 300. The pumps are quiet. I had forgotten what quiet is.",

  "ICE for the hospitals. ICE for the harbour. ICE for the king, who puts it in his wine.",
  "The bell rope is frozen. If you need the bell, make a fire. If you make a fire, you will not need the bell.",
  "Tam carried nine people up the long stair. Then he went down again, to see whether there was a tenth.",
  "Do not lick the walls. This is the third notice.",
  "Day 340. We burn the furniture on even days.",
  "There was a tenth.",

  "CASTING FLOOR. Lamps, gates, nails, spoons. In that order, whatever the foreman says.",
  "The big one is finished. Nobody has told it yet what to do. I vote for tea.",
  "ORDER: it shall keep the fire inside, and let no fire out. ORDER ENDS.",
  "It has carried me back to my bench four times. It is very polite.",
  "Day 371. We left at night, one by one, so that it would not notice.",
  "It noticed. It waved.",

  "Verse one is for the salt. Verse two is for those who carried it. There is no verse three.",
  "I dug here for thirty years. What you hold a light to opens, and what you sing to answers. Nobody told me, either.",
  "Blue in the third nave. It runs east, to the pit. Do not follow it. It is only looking for something.",
  "Whoever sings here is answered. It is an echo. It is an echo. It is not an echo.",
  "Day 400. The choir practises without us.",
  "It is very white here, and I am not afraid. The one below me is.",

  "Watch: Marl. Watch: Marl. Watch: Marl. There is nobody else to write down.",
  "If the hearth goes out: do not run. It has never been in a hurry.",
  "It asked me what warm is. I did not know how to say it.",
  "Egg, one. Weight: nothing. Colour: every colour, if you hold it near a flame.",
  "Day 412. The chair is comfortable. I shall only sit down for a minute.",
  "Good morning, whoever you are.",

  NULL, NULL, NULL, NULL, NULL, NULL
};

char* word_tablet(int stratum, int n){
  return stratum >= 1 && stratum <= 8 && n >= 0 && n < 6 ? tablets[(stratum - 1) * 6 + n] : NULL;
}

#define MANY_LEAST 6                 /* letters, with the space before it, of a word whose last s says that there are many */
#define WITH_LAST 8                  /* so many texts with a number last at a time, a power of two: a page of a menu shows five */
char* word_with(char* s, int n){
  static char buffers[WITH_LAST][160];
  static int next;
  char digits[12];
  char* out = buffers[next];
  int at = 0;
  next = (next + 1) & (WITH_LAST - 1);
  while (*s && at < 140){
    if (*s != '#'){
      out[at++] = *s++;
      continue;
    }
    s++;
    int k = 0;
    unsigned v = n < 0 ? 0 - n : n;
    if (n < 0) out[at++] = '-';
    do {
      digits[k++] = '0' + v % 10;
      v /= 10;
    } while (v);
    while (k) out[at++] = digits[--k];
    /* One of a thing is not many: "1 ember". */
    int word = 1;
    if (n != 1 || *s != ' ') continue;
    while (s[word] >= 'a' && s[word] <= 'z') word++;
    if (word < MANY_LEAST || s[word - 1] != 's') continue;
    while (--word) out[at++] = *s++;
    s++;
  }
  out[at] = 0;
  return out;
}

char* word_clock(int ticks){
  static char buffers[160];          /* 10 times 16 */
  static int next;
  char* s = buffers + next * 16;
  int seconds = ticks / 60;
  int minutes = num_min(seconds / 60, 999);
  int n = 0;
  next = (next + 1) % 10;
  if (minutes > 99) s[n++] = '0' + minutes / 100;
  if (minutes > 9) s[n++] = '0' + minutes / 10 % 10;
  s[n++] = '0' + minutes % 10;
  s[n++] = ':';
  s[n++] = '0' + seconds % 60 / 10;
  s[n++] = '0' + seconds % 10;
  s[n] = 0;
  return s;
}
