#ifndef DELVE2_AUDIO_H
#define DELVE2_AUDIO_H

/* The sound of DELVE 2: sign strokes and spoken signs in the key of each place,
 * layered music built from one melody, immediate musical moments, distance-
 * scaled effects, continuous proximity hums, slow-time bending while writing,
 * and ten reverberant room acoustics.
 *
 * Sound runs in a forked user-mode process on core 0 so synthesis never stalls
 * on rendering. The game posts short orders into shared memory without waiting;
 * once a frame it calls audio_turn() to yield briefly and confirm it is alive. */

/* Allocate shared state and map /delve2/data/music.dat. Call before
 * audio_start(); returns 0 on success or -1 if sound cannot initialize. The
 * game runs safely without sound when this fails. */
int audio_init(void);

/* Fork the sound process on core 0; ask it to fade out cleanly and wait for it. */
void audio_start(void);
void audio_stop(void);

/* Call once per frame on core 0 to keep the heartbeat current and give the
 * sound process a brief slice to top up the kernel audio ring. */
void audio_turn(void);

/* Pre-fill the kernel audio ring up to AHEAD_MOST before a blocking region
 * load so SD I/O and table setup cannot starve audio playback. */
void audio_pad(void);

/* Set music and effect output levels, each 0 (mute) to 8 (loudest); 6 is the
 * default balance. */
void audio_levels(int music, int effects);

/* ---- Signs, strokes, slow-time, and calls ------------------------------ */

/* Voices that write strokes or speak signs. Each has a distinct timbre so the
 * player can recognize who is writing even with their back turned. */
#define WHO_STAFF 0                  /* player's staff: warm glass harmonica and wood */
#define WHO_ORDER 1                  /* Order figure: stone choirboy */
#define WHO_GREAT 2                  /* great creature: deep organ pipe felt in the chest */
#define WHO_DEEP 3                   /* the deep itself: resonant humming cave voice */
#define WHO_VERGER 4                 /* verger: gentle chipped stone chime */
#define WHO_COUNT 5

/* Stroke directions mapped to scale degrees of the active place's key:
 * D = 1 (ground), L = 3, R = 5, U = 8 (octave). STROKE_SIX queries degree 6
 * (used by the two-note HELLO/GOODBYE call) through audio_key(). */
#define STROKE_D 0                   /* down: degree 1 (ground note) */
#define STROKE_L 1                   /* left: degree 3 (major or minor by place) */
#define STROKE_R 2                   /* right: degree 5 */
#define STROKE_U 3                   /* up: degree 8 (octave) */
#define STROKE_SIX 4                 /* degree 6 (query only via audio_key) */
#define STROKE_COUNT 4

/* The sixteen signs in forward/reverse pairs so (sign ^ 1) is always the
 * opposite sign said back. */
#define SIGN_LIGHT 0                 /* U R: 8 5 */
#define SIGN_DARK 1                  /* L D: 3 1 */
#define SIGN_PUSH 2                  /* R U: 5 8 */
#define SIGN_PULL 3                  /* D L: 1 3 */
#define SIGN_OPEN 4                  /* U R D: 8 5 1 */
#define SIGN_CLOSE 5                 /* U L D: 8 3 1 */
#define SIGN_FIRE 6                  /* U R U: 8 5 8 */
#define SIGN_COLD 7                  /* D L D: 1 3 1 */
#define SIGN_WAKE 8                  /* D R U: 1 5 8 */
#define SIGN_SLEEP 9                 /* D L U: 1 3 8 */
#define SIGN_RISE 10                 /* R U L: 5 8 3 */
#define SIGN_FALL 11                 /* R D L: 5 1 3 */
#define SIGN_AFTER 12                /* R D L U: 5 1 3 8 */
#define SIGN_BEFORE 13               /* D R U L: 1 5 8 3 */
#define SIGN_HELLO 14                /* U: 8 6 (two-note call) */
#define SIGN_GOODBYE 15              /* D: 6 1 (two-note answer) */
#define SIGN_COUNT 16

/* Sound one stroke immediately in the active place's key using `who`'s voice. */
void audio_stroke(int who, int stroke);

/* Sound a completed sign with all its notes together plus its voice colour. */
void audio_sign(int who, int sign);

/* Pull music, hums, and world effects down toward an octave lower and duller
 * while writing (amount 0 = normal, 255 = full slow-time), leaving strokes
 * and signs clear above the bed. */
void audio_slow(int amount);

/* Distant and close voices of the deep, keyed to the active place. */
#define CALL_HELLO 0                 /* far two-note call (8 6) with long cave echo */
#define CALL_HELLO_ANSWER 1          /* distant echo answering the player's HELLO */
#define CALL_WAKE_BED 2              /* soft, close WAKE (1 5 8) upon waking in a bed */
#define CALL_SLEEP_SAME 3            /* quiet echoing SLEEP (1 3 8) spoken in agreement */
#define CALL_GOODBYE_FAR 4           /* final two notes rising from very far below */
#define CALL_COUNT 5

/* Play a voice call of the deep at loudness 0..255. */
void audio_call(int kind, int loud);

/* Return the MIDI note (0..127) for stroke (STROKE_D..STROKE_SIX) in the
 * active music piece's scale. Piece keys are:
 *   Title, Small, Mother, Endings: C major (60: 60, 64, 67, 72; deg 6 = 69)
 *   Home, House:                   A minor (57: 57, 60, 64, 69; deg 6 = 65)
 *   Workings, Big Dog:             D minor (62: 62, 65, 69, 74; deg 6 = 70)
 *   Halls, Precentor:              E minor (64: 64, 67, 71, 76; deg 6 = 72)
 *   Sea, Great Fish:               C minor (60: 60, 63, 67, 72; deg 6 = 68)
 *   Wood:                          F minor (65: 65, 68, 72, 77; deg 6 = 73)
 *   Sun (boss / stood):            F major (65: 65, 69, 72, 77; deg 6 = 74) */
int audio_key(int stroke);

/* ---- Effects ----------------------------------------------------------- */

/* Play a one-shot effect at loudness 0..255 (0 is ignored so callers can pass
 * distance-attenuated values directly). Untuned impacts and steps vary slightly
 * in pitch each time; musical tones stay strictly in tune. */

/* Footsteps and player movement. */
#define SFX_STEP_STONE 1             /* boot on dressed or rough stone */
#define SFX_STEP_WOOD 2              /* boot on mine timber or floorboards */
#define SFX_STEP_GRAVEL 3            /* loose scree and rubble */
#define SFX_STEP_METAL 4             /* iron grate, rail, or lift plate */
#define SFX_STEP_WATER 5             /* shallow splash */
#define SFX_STEP_CARPET 6            /* soft muffled house rug */
#define SFX_STEP_DUST 7              /* dry chalky snow of stone dust */
#define SFX_JUMP 8                   /* short breathy push-off */
#define SFX_LAND 9                   /* weight settling on impact */
#define SFX_DASH 10                  /* quick muffled air-cut dodge */
#define SFX_CLIMB 11                 /* hands and boots hauling over a ledge */

/* Staff, sparks, and sign world effects. */
#define SFX_SPARK 12                 /* soft, dry spark cast (heard thousands of times) */
#define SFX_SPARK_STONE 13           /* spark tapping stone */
#define SFX_SPARK_BODY 14            /* spark striking a creature */
#define SFX_SIGN_DUST 15             /* unknown strokes falling to dry dust */
#define SFX_SIGN_SEND 16             /* sign released from staff in flight */
#define SFX_SIGN_SELF 17             /* sign turned inward onto oneself */
#define SFX_SIGN_SET 18              /* sign chalked onto floor or wall */
#define SFX_LIGHT_ON 19              /* light lands or lamp catches */
#define SFX_DARK_OUT 20              /* lamp snuffed or shadow pool spreads */
#define SFX_PUSH_HIT 21              /* kinetic shove or bolt reflected */
#define SFX_PULL_DRAG 22             /* heavy object dragged over stone */
#define SFX_OPEN_LOCK 23             /* lock, shell, or seam opening */
#define SFX_CLOSE_BIND 24            /* binding shut or wall of light locking */
#define SFX_FIRE_CATCH 25            /* flame taking hold on wood or air */
#define SFX_COLD_FREEZE 26           /* frost spreading and ice forming */
#define SFX_ICE_SHATTER 27           /* frozen creature or floe shattering */
#define SFX_RISE_PILLAR 28           /* stone pillar or ledge growing upward */
#define SFX_FALL_SHOCK 29            /* heavy slam pinning weight to the floor */
#define SFX_WAKE_RING 30             /* stone waking or wake-sign ringing out */
#define SFX_SLEEP_HUSH 31            /* machine or creature quieting into sleep */
#define SFX_AFTER_GROW 32            /* fast-forward growth, rust, or aging */
#define SFX_BEFORE_MEND 33           /* rubble climbing backwards into whole stone */

/* Great words (a sign paired with its own opposite in one breath). */
#define SFX_GREAT_FLASH 34           /* LIGHT + DARK: blinding silent-burst snap */
#define SFX_GREAT_SHATTER 35         /* PUSH + PULL: tearing stone-crystal implosion */
#define SFX_GREAT_BITE 36            /* OPEN + CLOSE: huge iron-stone jaws snapping */
#define SFX_GREAT_STEAM 37           /* FIRE + COLD: roaring boiling mist burst */
#define SFX_GREAT_DREAM 38           /* WAKE + SLEEP: hollow shimmering hush */
#define SFX_GREAT_QUAKE 39           /* RISE + FALL: deep subterranean heave */
#define SFX_GREAT_STOP 40            /* AFTER + BEFORE: clockwork freezing in mid-air */

/* Doors, lifts, and physical things. */
#define SFX_DOOR_WOOD_OPEN 41        /* timber door swinging on rusty hinges */
#define SFX_DOOR_WOOD_CLOSE 42       /* timber door shutting into its frame */
#define SFX_DOOR_IRON_OPEN 43        /* iron gate or grate grating open */
#define SFX_DOOR_IRON_CLOSE 44       /* iron gate clanging shut */
#define SFX_DOOR_STONE_OPEN 45       /* dressed stone slab grinding open */
#define SFX_DOOR_STONE_CLOSE 46      /* stone slab thudding closed */
#define SFX_DOOR_GREAT_OPEN 47       /* monumental seal or hall door moving */
#define SFX_DOOR_GREAT_CLOSE 48      /* monumental seal booming shut */
#define SFX_LID_SHUT 49              /* wooden chest or box lid falling shut */
#define SFX_BARREL 50                /* barrel rolling or breaking open */
#define SFX_CART 51                  /* ore cart jolting on iron rails */
#define SFX_WHEEL_ROLL 52            /* cart wheel rolling over stone */
#define SFX_CHAIN 53                 /* heavy iron links rattling taut */
#define SFX_BELL 54                  /* hand or stand bell rung */
#define SFX_GLASS 55                 /* lantern glass chiming or breaking */
#define SFX_BOWL 56                  /* ceramic bowl or teacup clinking */
#define SFX_LIFT_START 57            /* shaft lift brake releasing and cable winding */
#define SFX_LIFT_STOP 58             /* shaft lift catching and settling */
#define SFX_LAMPLIGHTER_POLE 59      /* old pole hook catching a lamp wick */

/* Creatures: rest/move, notice, telegraph before blow, blow, hurt, calm/end. */
#define SFX_DOG_CLAW 60              /* stone dog: slate claws tapping stone */
#define SFX_DOG_BARK 61              /* stone dog: two roof tiles struck together */
#define SFX_DOG_CROUCH 62            /* stone dog: trembling telegraph before leap */
#define SFX_DOG_BITE 63              /* stone dog: snapping lunge */
#define SFX_DOG_WHINE 64             /* stone dog: small ceramic hurt whine */
#define SFX_DOG_END 65               /* stone dog: settling or falling to stones */
#define SFX_GOODDOG_HOWL 66          /* good dog: warm two-note friendly call */

#define SFX_BIGDOG_STEP 67           /* big dog: heavy slab-and-timber footfall */
#define SFX_BIGDOG_BARK 68           /* big dog: huge hollow slate-and-rail bark */
#define SFX_BIGDOG_POUNCE 69         /* big dog: crouch telegraph and sweeping pounce */
#define SFX_BIGDOG_HURT 70           /* big dog: timber-creak yelp */
#define SFX_BIGDOG_END 71            /* big dog: heavy sighing collapse to rest */

#define SFX_BIRD_FLAP 72             /* folded slate bird: hinged wingbeat */
#define SFX_BIRD_CLAP 73             /* folded slate bird: sharp dry slate clap */
#define SFX_BIRD_DIVE 74             /* folded slate bird: whistling fold-dive */
#define SFX_BIRD_HURT 75             /* folded slate bird: cracked slate rattle */
#define SFX_BIRD_FOLD 76             /* folded slate bird: shutting like a book */

#define SFX_MOON_HUM 77              /* moon: rising luminous hum before beam (1 s) */
#define SFX_MOON_BEAM 78             /* moon: scorching focused gaze */
#define SFX_MOON_SLIDE 79            /* moon: black shell waxing or waning */
#define SFX_MOON_HURT 80             /* moon: hollow porcelain strike */
#define SFX_MOON_BREAK 81            /* moon: stone disc cracking open */

#define SFX_FISH_SWIM 82             /* air-fish: stony fin swish in air */
#define SFX_FISH_TEETH 83            /* air-fish: square stone teeth grinding */
#define SFX_FISH_BITE 84             /* air-fish: quick stony snap */
#define SFX_FISH_HURT 85             /* air-fish: slate clack */
#define SFX_FISH_END 86              /* air-fish: floating limp or splashing home */

#define SFX_BIGFISH_RISE 87          /* great fish: stone floor heaving like surf */
#define SFX_BIGFISH_OPEN 88          /* great fish: vast jaw groaning open (1 s) */
#define SFX_BIGFISH_BITE 89          /* great fish: monumental stone-tooth shut */
#define SFX_BIGFISH_HURT 90          /* great fish: resonant cavern groan */

#define SFX_SOLDIER_MARCH 91         /* stone soldier: round base plate tilting */
#define SFX_SOLDIER_RAISE 92         /* stone soldier: peg arm winding up (0.8 s) */
#define SFX_SOLDIER_STRIKE 93        /* stone soldier: heavy stone sword blow */
#define SFX_SOLDIER_HURT 94          /* stone soldier: chipped pillar ring */
#define SFX_SOLDIER_SALUTE 95        /* stone soldier: crisp salute and relief */
#define SFX_VERGER_SWEEP 96          /* verger: dry broom bristles across limestone */

#define SFX_HORSE_ROCK 97            /* rocking horse: curved wood rockers on stone */
#define SFX_HORSE_WINDUP 98          /* rocking horse: deeper creaking rock-back (1 s) */
#define SFX_HORSE_CHARGE 99          /* rocking horse: galloping clatter and skid */
#define SFX_HORSE_HURT 100           /* rocking horse: splintered wood knock */
#define SFX_HORSE_END 101            /* rocking horse: slowing gently to stillness */

#define SFX_TREE_SWAY 102            /* hand-tree: tall wooden sway */
#define SFX_TREE_KNUCKLE 103         /* hand-tree: wooden knuckles cracking (1 s) */
#define SFX_TREE_GRAB 104            /* hand-tree: heavy branch palm closing */
#define SFX_TREE_HURT 105            /* hand-tree: hollow trunk thud */
#define SFX_TREE_WAVE 106            /* hand-tree: friendly rustling wave */

#define SFX_GUEST_SAUCER 107         /* guest: cup set gently on a saucer, behind you */
#define SFX_GUEST_SCRAPE 108         /* guest: white stone sliding unseen */
#define SFX_GUEST_REACH 109          /* guest: cold close ceramic brush */

#define SFX_PORRIDGE_BLUB 110        /* porridge: thick warm bubble popping */
#define SFX_PORRIDGE_SWELL 111       /* porridge: boiling draw-up before throw */
#define SFX_PORRIDGE_SPLASH 112      /* porridge: wet heavy splat */
#define SFX_PORRIDGE_CRUST 113       /* porridge: cooling into dull dry pudding */

#define SFX_GOWN_CLOTH 114           /* gown: long empty sleeves brushing air */
#define SFX_GOWN_OPEN 115            /* gown: sleeves spreading wide (0.8 s) */
#define SFX_GOWN_GRAB 116            /* gown: heavy cloth wrapping tight */
#define SFX_GOWN_HUM 117             /* gown: rocking empty arms to sleep */
#define SFX_GOWN_FALL 118            /* gown: cloth folding to the floor */

#define SFX_ORDER_DRIFT 119          /* answerer/precentor: stiff indigo robe whisper */
#define SFX_ORDER_MUTE 120           /* answerer/precentor: muffled silenced gasp */
#define SFX_ORDER_HURT 121           /* answerer/precentor: slate crack and dust */
#define SFX_ORDER_FALL 122           /* answerer/precentor: empty robe sinking */
#define SFX_PRECENTOR_SLATE 123      /* precentor: one halo slate shattering */

#define SFX_SUN_OPEN 124             /* sun: crystal eye opening with green ring */
#define SFX_SUN_SPIKES 125           /* sun: crystal spikes extending outward */
#define SFX_SUN_ROLL 126             /* sun: heavy crystal sphere rolling */
#define SFX_SUN_HURT 127             /* sun: brilliant cracked crystal bell */
#define SFX_SUN_SET 128              /* sun: warm sinking chord as it sleeps */

#define SFX_MOTHER_STEP 129          /* Mother: soft heavy pale-stone footfall */
#define SFX_MOTHER_CLOTH 130         /* Mother: crystal hair and soft folds shifting */
#define SFX_MOTHER_REACH 131         /* Mother: both hands closing gently (1 s) */
#define SFX_MOTHER_HUM 132           /* Mother: humming the lullaby, stopping early */
#define SFX_MOTHER_KNEEL 133         /* Mother: kneeling and letting go */

/* Interface touches. */
#define SFX_MENU_MOVE 134            /* subtle wood-glass cursor step */
#define SFX_MENU_PICK 135            /* warm confirmation tap */
#define SFX_MENU_BACK 136            /* soft descending cancel */

/* Storm, book, shaft fall, lantern heart, and morning outdoors. */
#define SFX_THUNDER_NEAR 137         /* sharp overhead crack rolling over the hill (~3 s) */
#define SFX_THUNDER_MID 138          /* mid-distance thunder breaking and rolling (~3.4 s) */
#define SFX_THUNDER_FAR 139          /* low distant thunder rolling over the town (~4 s) */
#define SFX_PAGE_TURN 140            /* crisp slate/parchment page turned in the book */
#define SFX_ROPE_STRAND 141          /* single taut rope strand whining and parting */
#define SFX_ROPE_SNAP 142            /* main rope tearing loose with rising shaft wind */
#define SFX_CRYSTAL_SETTLE 143       /* emerald crystal settling home into the lantern */
#define SFX_MORNING_BIRD 144         /* distant dawn songbird phrase */
#define SFX_MORNING_BIRD_2 145       /* second distant morning bird call */
#define SFX_BREATH_EMPTY 146         /* dry hollow exhale when breath cannot pay for a sign */
#define SFX_MAP_CHALK 147            /* short dry chalk scratch on slate when opening the map */
#define SFX_DOOR_KNOCK 148           /* knuckles rapping on thin wood behind wallpaper */
#define SFX_SIGN_ALMOST 149          /* real sign not yet met: delicate glassy gleam that falls */
#define SFX_DREAM_CHOOSE 150         /* bed-list dream mural chosen: pick chime with a small wrong note */
#define SFX_BEHIND_KITCHEN 151       /* muffled simmering porridge heard through a shut wooden door */
#define SFX_BEHIND_DINING 152        /* muffled cup and saucer heard through a shut wooden door */
#define SFX_BEHIND_PLAY 153          /* muffled rocking horse wood heard through a shut wooden door */
#define SFX_CANDLE_LIGHT 154         /* small catch of flame as a stair candle lights */
#define SFX_SKY_KNOCK 155            /* enormous hollow knuckle knock against the roof from outside */
#define SFX_EYE_LOOKS 156            /* heavy cloth, wood giving under weight, and a held breath at the window */

#define SFX_COUNT 157

void audio_effect(int sound, int loud);

/* ---- Musical moments --------------------------------------------------- */

/* Moments start immediately on the next 4 ms block over whatever music is
 * playing, gently ducking the background where appropriate. Moments keyed to
 * the active place automatically follow the current piece's scale. */
#define MOMENT_CRYSTAL_0 1           /* crystal taken: step 1 of 5 */
#define MOMENT_CRYSTAL_1 2           /* crystal taken: step 2 of 5 */
#define MOMENT_CRYSTAL_2 3           /* crystal taken: step 3 of 5 */
#define MOMENT_CRYSTAL_3 4           /* crystal taken: step 4 of 5 */
#define MOMENT_CRYSTAL_4 5           /* crystal taken: step 5 of 5 (staff grows) */
#define MOMENT_FLAME 6               /* a flame of life gained */
#define MOMENT_RING 7                /* the second ring of the staff found */
#define MOMENT_HURT 8                /* player hurt */
#define MOMENT_DIE 9                 /* player dies (soft fade before CALL_WAKE_BED) */
#define MOMENT_BREAK_SIGN 10         /* enemy sign broken by its answer */
#define MOMENT_GREAT_WORD 11         /* two opposite signs spoken in one breath (arg 0..6) */
#define MOMENT_DOOR_FIRST 12         /* a door opens for the first time */
#define MOMENT_SECRET 13             /* a hidden place or trace found */
#define MOMENT_BED 14                /* restored at a bed */
#define MOMENT_KIND 15               /* a creature calmed without harm */
#define MOMENT_SCENE 16              /* a pale scene of BEFORE shimmers into view */
#define MOMENT_COUNT 17

/* Optional arg values for MOMENT_GREAT_WORD (matching SFX_GREAT_* order). */
#define GREAT_FLASH 0
#define GREAT_SHATTER 1
#define GREAT_BITE 2
#define GREAT_STEAM 3
#define GREAT_DREAM 4
#define GREAT_QUAKE 5
#define GREAT_STOP 6

void audio_moment(int moment, int arg);

/* ---- Music ------------------------------------------------------------- */

/* Layered pieces locked to a shared clock; audio_layers(mask) fades layers
 * smoothly over ~2 seconds.
 *   Title (2):       0 dust-filled music box; 1 warm fuller bed
 *   Home (2):        0 room clock & distant staff notes; 1 rain on the hill
 *   Workings (4):    0 dark timber ground; 1 lamps lit; 2 danger; 3 good dog
 *   Halls (4):       0 low closed-mouth fifths; 1 choir & bells; 2 danger; 3 lit
 *   Sea (4):         0 glassy stone swells; 1 underwater barrel organ; 2 danger; 3 calm
 *   Wood (5):        0 night flutes; 1 wrong-time claps; 2 shadows; 3 danger; 4 sun stands (major!)
 *   House (4):       0 out-of-tune piano (stops at note 7); 1 wrong clock; 2 hum above; 3 danger
 *   Small (2):       0 breath & one string; 1 lantern lit
 *   Bosses (3 each): 0 opening; 1 rising; 2 climax
 *   End Game (5):    call-and-response waiting loops; advance bit 0 -> 1 -> 2 -> 3 -> 4 per answer
 *   End Ascent (1):  two-minute one-shot ascent as instruments go to sleep
 *   Credits (1):     three-minute one-shot full lullaby */
#define MUSIC_NONE 0
#define MUSIC_TITLE 1
#define MUSIC_HOME 2
#define MUSIC_WORKINGS 3
#define MUSIC_HALLS 4
#define MUSIC_SEA 5
#define MUSIC_WOOD 6
#define MUSIC_HOUSE 7
#define MUSIC_SMALL 8
#define MUSIC_BOSS_DOG 9
#define MUSIC_BOSS_PRECENTOR 10
#define MUSIC_BOSS_FISH 11
#define MUSIC_BOSS_SUN 12
#define MUSIC_BOSS_MOTHER 13
#define MUSIC_END_GAME 14
#define MUSIC_END_ASCENT 15
#define MUSIC_CREDITS 16
#define MUSIC_COUNT 17

void audio_music(int piece);

/* Bitmask of active layers for the current piece (bit k = layer k). Call after
 * audio_music() to override a piece's default layer mask. */
void audio_layers(int mask);

/* Playback position of the current piece in 60 Hz ticks, or -1 if sound is not
 * running. */
int audio_music_time(void);

/* Count of device buffer underruns since audio_start(). */
int audio_dry(void);

/* ---- Continuous hums --------------------------------------------------- */

/* Looping proximity sounds updated by distance: near is 0 (silent) to 255. */
#define HUM_WATER 0                  /* running water or stone surf */
#define HUM_SHAFT_WIND 1             /* deep hollow wind in the shaft */
#define HUM_RAIN 2                   /* steady rain outside */
#define HUM_FIRE 3                   /* burning fire or hearth */
#define HUM_WHEEL 4                  /* turning wheel or lift mechanism */
#define HUM_CLOCK 5                  /* big ticking clock */
#define HUM_CRYSTAL 6                /* glowing green crystal seam or lantern */
#define HUM_PORRIDGE 7               /* simmering porridge in a pot */
#define HUM_WRITING 8                /* a creature writing a sign nearby */
#define HUM_LULLABY_FAR 9            /* the lullaby humming faintly from far away */
#define HUM_COUNT 10

void audio_hum(int which, int near);

/* ---- Rooms ------------------------------------------------------------- */

/* Acoustic space: reverb tail, steady ambient bed, and occasional room noises. */
#define ROOM_RAIN 0                  /* rain outside: wet slate and open night air */
#define ROOM_SMALL 1                 /* small room: intimate wood and plaster */
#define ROOM_MINE 2                  /* mine: rock, creaking timber, dust */
#define ROOM_SHAFT 3                 /* shaft: very deep, drops fall for seconds */
#define ROOM_HALL 4                  /* hall of stone: wide limestone reflection */
#define ROOM_CHOIR 5                 /* choir: vast pure cathedral tail */
#define ROOM_SEA_CAVE 6              /* cave with water: wet cavern echo and swells */
#define ROOM_WOOD 7                  /* forest under rock: wide damped canopy */
#define ROOM_HOUSE 8                 /* house: dull carpeted rooms */
#define ROOM_SMALL_PLACE 9           /* small place: close rock, one's own breath */
#define ROOM_MORNING 10              /* morning outdoors: light wind, distant birds, no rain */
#define ROOM_SILENT 11               /* true stillness: no ambient bed, no drops, no wind */
#define ROOM_DREAM 12                /* dream rematch: long dark echo, muffled lowered music */
#define ROOM_COUNT 13

void audio_room(int kind);

#endif
