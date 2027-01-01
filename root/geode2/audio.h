#ifndef GEODE2_AUDIO_H
#define GEODE2_AUDIO_H

/* The sound of GEODE 2: procedural music in light-driven layers, musical
 * moments that start on the note, distance-scaled effects, continuous machine
 * and natural hums, and reverberant rooms with their own small noises.
 *
 * Sound runs in a forked user-mode process on core 0 so it never stalls on
 * rendering. The game posts short orders into shared memory without waiting;
 * once a frame the game calls audio_turn() to yield briefly and confirm it is
 * still alive. */

/* Allocate shared state and map /geode2/data/music.dat. Call before
 * audio_start(); returns 0 on success or -1 if sound cannot initialize. The
 * game runs safely without sound when this fails. */
int audio_init(void);

/* Fork the sound process; ask it to fade out and exit, then wait for it. */
void audio_start(void);
void audio_stop(void);

/* Call once per frame on core 0: records a heartbeat so the sound process knows
 * the game is alive, and sleeps briefly until the sound process has topped up
 * the device ring since the last frame. */
void audio_turn(void);

/* Output levels for music and effects, each 0 (mute) to 8 (loudest); 6 is
 * default balance. */
void audio_levels(int music, int effects);

/* ---- Effects ----------------------------------------------------------- */

/* Play a one-shot effect at loudness 0..255 (0 is ignored so callers can pass
 * distance-attenuated values directly). Material hits and footsteps vary
 * slightly in pitch each time; musical tones (bells, crystal) stay in tune. */

/* Digging hits while holding the pick, by material. */
#define SFX_DIG_SOFT 1
#define SFX_DIG_WOOD 2
#define SFX_DIG_STONE 3
#define SFX_DIG_OLD_STONE 4
#define SFX_DIG_CRYSTAL 5
#define SFX_DIG_METAL 6
#define SFX_DIG_SAND 7
#define SFX_DIG_SNOW 8

/* Block breaking, by material (SFX_BLOCK_BREAK is an alias for stone). */
#define SFX_BREAK_SOFT 9
#define SFX_BREAK_WOOD 10
#define SFX_BREAK_STONE 11
#define SFX_BREAK_OLD_STONE 12
#define SFX_BREAK_CRYSTAL 13
#define SFX_BREAK_METAL 14
#define SFX_BREAK_SAND 15
#define SFX_BREAK_SNOW 16
#define SFX_BLOCK_BREAK SFX_BREAK_STONE

/* Placing a block, by material. */
#define SFX_PLACE_SOFT 17
#define SFX_PLACE_WOOD 18
#define SFX_PLACE_STONE 19
#define SFX_PLACE_OLD_STONE 20
#define SFX_PLACE_CRYSTAL 21
#define SFX_PLACE_METAL 22
#define SFX_PLACE_SAND 23
#define SFX_PLACE_SNOW 24

/* Footsteps and player movement. */
#define SFX_STEP_GRASS 25
#define SFX_STEP_SOIL 26
#define SFX_STEP_STONE 27
#define SFX_STEP_WOOD 28
#define SFX_STEP_METAL 29
#define SFX_STEP_SAND 30
#define SFX_STEP_SNOW 31
#define SFX_STEP_LEAVES 32
#define SFX_STEP_WATER 33
#define SFX_JUMP 34
#define SFX_LAND 35
#define SFX_SWIM 36
#define SFX_DIVE_IN 37
#define SFX_SURFACE 38

/* Lamps and roots. */
#define SFX_LAMP_ON 39               /* a small lamp or lantern lights */
#define SFX_LAMP_FADE 40             /* a lamp gutters and dims */
#define SFX_ROOT_GROW 41             /* a living root climbs (8 blocks/s creak) */
#define SFX_ROOT_RETRACT 42          /* a root draws back in the dark */

/* Creatures. */
#define SFX_DIMLING_CHIRP 43         /* dimling: questioning rising chirp */
#define SFX_DIMLING_SUCK 44          /* dimling: drinking light from glowcap or player */
#define SFX_DIMLING_POP 45           /* dimling: soft puff-pop when banished */
#define SFX_GNAWER_FAR 46            /* gnawer: muffled subterranean digging */
#define SFX_GNAWER_NEAR 47           /* gnawer: close gritty chewing through earth */
#define SFX_GNAWER_BREAK 48          /* gnawer: bursting through a stone wall */
#define SFX_STILL_MOVE 49            /* still one: heavy stone scraping when unseen */
#define SFX_MOTH_WING 50             /* moth queen: slow velvet wingbeat */
#define SFX_MOTH_CALL 51             /* moth queen: haunting hollow ancient call */
#define SFX_MOTH_DUST 52             /* moth queen: shimmering cascade of pale dust */
#define SFX_EEL_GLIDE 53             /* eel: water whip and deep ripple */
#define SFX_EEL_ZAP 54               /* eel: sharp aquatic electric snap */
#define SFX_WHALE_CALL 55            /* great whale: immense, very distant song */
#define SFX_WHALE_BREACH 56          /* great whale: far monumental heave of water */
#define SFX_CLERK_STEP 57            /* clerk: quick brass-footed scurry */
#define SFX_CLERK_CHIRP 58           /* clerk: small escapement click-chime */
#define SFX_LISTENER_TURN 59         /* listener: low resonant shell turning to sound */
#define SFX_LISTENER_ECHO 60         /* listener: hollow harmonic answer in the dark */

/* Bells (8 consecutive pitches matching BLOCK_BELL0..BLOCK_BELL7 and the eight
 * notes of the game's chord) and brittle crystal (BLOCK_BRITTLE0..3). */
#define SFX_BELL_0 61
#define SFX_BELL_1 62
#define SFX_BELL_2 63
#define SFX_BELL_3 64
#define SFX_BELL_4 65
#define SFX_BELL_5 66
#define SFX_BELL_6 67
#define SFX_BELL_7 68
#define SFX_BRITTLE_SING_0 69        /* brittle crystal 0 resonating near its pitch */
#define SFX_BRITTLE_SING_1 70
#define SFX_BRITTLE_SING_2 71
#define SFX_BRITTLE_SING_3 72
#define SFX_BRITTLE_BREAK 73         /* brittle crystal shattering cleanly */

/* Mechanisms and circuits. */
#define SFX_GATE_OPEN 74             /* heavy gate grinding open */
#define SFX_GATE_CLOSE 75            /* gate closing and latching */
#define SFX_SWITCH 76                /* mechanical toggle switch */
#define SFX_PLATE_DOWN 77            /* pressure plate pressed */
#define SFX_PLATE_UP 78              /* pressure plate released */
#define SFX_MOVER 79                 /* mover piston pushing a block */
#define SFX_DRILL 80                 /* drill biting rock */
#define SFX_WHEEL_TURN 81            /* waterwheel spoke creak-clack */
#define SFX_WIRE_PULSE 82            /* circuit pulse along wire */
#define SFX_SPARK 83                 /* crisp electrical spark arc */

/* Elements. */
#define SFX_EMBER_HISS 84            /* hot ember hissing */
#define SFX_STEAM 85                 /* boiling steam column rushing up */
#define SFX_FIRE_IGNITE 86           /* flame catching */
#define SFX_ICE_MELT 87              /* delicate thawing hiss and drip */
#define SFX_ICE_CRACK 88             /* sharp crystalline ice fracture */
#define SFX_BLAST 89                 /* deep blast detonation and rubble */

/* Menus. */
#define SFX_MENU_MOVE 90             /* cursor move */
#define SFX_MENU_PICK 91             /* confirm selection */
#define SFX_MENU_BACK 92             /* cancel or return */
#define SFX_MENU_OPEN 93             /* pause or panel open */

/* The Hush. */
#define SFX_CLAP 94                  /* dry handclap in a vast hall */
#define SFX_CHOIR_FAIL 95            /* soft falling chord on a wrong choir bell */

/* Ways between worlds, and the hours. */
#define SFX_TRAVEL 96                /* falling through a hole into another world */
#define SFX_TIME_TURN 97             /* hours that fly by; nothing plays it any more */

/* Drops of light, great calls, lamp travel, Listener, Works hand, and bodies. */
#define SFX_DROP_0 98                /* gentle drop of light landing on glass (4 variants) */
#define SFX_DROP_1 99
#define SFX_DROP_2 100
#define SFX_DROP_3 101
#define SFX_DROP_RISE 102            /* Underwood: light rising back up like a question */
#define SFX_CALL_OUT 103             /* great light setting out over the world */
#define SFX_CALL_LAND 104            /* great light arriving: far, soft door of light */
#define SFX_SUN_ASK 105              /* sleeping sun touched and answering */
#define SFX_LAMP_STEP_BACK 106       /* world steps back when choosing a lamp */
#define SFX_LAMP_RUSH 107            /* light, short white rush from lamp to lamp */
#define SFX_LISTENER_HEART 108       /* Listener feeling in the dark: slow stone/breath throb */
#define SFX_LISTENER_CLOSE 109       /* Listener closing: 0.43 s indrawn breath that stops short */
#define SFX_LISTENER_GLANCE 110      /* pick glancing off Listener: hard, high, long ring */
#define SFX_PANES_FALL 111           /* Choir panes falling: brittle crystalline chord */
#define SFX_HAND_GRIP 112            /* Works iron hand closing its fingers */
#define SFX_HAND_RELEASE 113         /* Works iron hand unclenching and letting go */
#define SFX_HAND_WIND_DOWN 114       /* Works iron hand winding down across the hall */
#define SFX_BODY_FREE 115            /* piece of the world breaking free */
#define SFX_FLOAT_0 116              /* float laid against a body (4 rising tones by lift) */
#define SFX_FLOAT_1 117
#define SFX_FLOAT_2 118
#define SFX_FLOAT_3 119
#define SFX_FLOAT_CARRIES 120        /* final float: buoyant chord that says it carries */
#define SFX_QUEEN_DRINK 121          /* the queen of the moths: long, deep draughts of light */

/* Fights in the sandbox: weapons first, then who one fights: the signs last as long as the signs
 * themselves. */
#define SFX_SWISH 122                /* a blade through the air */
#define SFX_SWISH_HEAVY 123          /* a hammer, a great turn */
#define SFX_HIT 124                  /* a blow lands on something soft */
#define SFX_HIT_HARD 125             /* on something that is stone or shell */
#define SFX_GLANCE 126               /* it does nothing: a hard, high ring */
#define SFX_COUNTER 127              /* in the last moment of a sign: a bell of steel */
#define SFX_DODGE 128                /* a dash aside */
#define SFX_GATHERED 129             /* a heavy blow is ready */
#define SFX_BOW_DRAW 130             /* the string goes back */
#define SFX_BOW_LOOSE 131            /* and lets go */
#define SFX_ARROW_HIT 132            /* an arrow sticks */
#define SFX_THUMP 133                /* a hammer on the ground */
#define SFX_SKITTER_SIGN 134         /* dry clicks, faster and higher */
#define SFX_SKITTER_LEAP 135         /* a hiss and a click */
#define SFX_GLOOM_SIGN 136           /* a hum that is drawn long */
#define SFX_GLOOM_DART 137           /* a gust */
#define SFX_PUFF_CROSS 138           /* a small angry huff */
#define SFX_PUFF_AIR 139             /* it fills with a squeak */
#define SFX_PUFF_BURST 140           /* and bursts */
#define SFX_WING_CRY 141             /* a cry that climbs */
#define SFX_WING_DIVE 142            /* wind in the skin of its wings */
#define SFX_SPINDLE_EYE 143          /* glass that is rubbed, higher and higher */
#define SFX_SPINDLE_BOLT 144         /* a bolt of light leaves it */
#define SFX_CLOD_RISE 145            /* blocks grind out of the ground */
#define SFX_CLOD_ARMS 146            /* a groan of stone, upwards */
#define SFX_CLOD_SLAM 147            /* both arms on the ground */
#define SFX_THORN_SNORT 148          /* a deep snort */
#define SFX_THORN_CRASH 149          /* shell against a wall */
#define SFX_GNAW_LAUGH 150           /* a thief is pleased with itself */
#define SFX_MOB_BURSTS 151           /* somebody small is gone */
#define SFX_NEST 152                 /* a nest throbs: somebody is about to come out */
#define SFX_WHISTLE 153              /* two notes on two fingers */
#define SFX_STILL_RAISE 154          /* a stone arm goes up, right behind one */
#define SFX_FURROW_RUNS 155          /* something runs under the sand */
#define SFX_FURROW_TURNS 156         /* the sand turns */
#define SFX_FURROW_BREAKS 157        /* it breaks out */
#define SFX_SHARD_CURLS 158          /* crystal grinds on crystal, upwards */
#define SFX_SHARD_SHOTS 159          /* eight spines at once */
#define SFX_ICE_SNORT 160            /* breath through glass */
#define SFX_ICE_RUN 161              /* hooves on ice */
#define SFX_ICE_STAMP 162            /* both hooves, and the ground breaks */
#define SFX_BOG_CURLS 163            /* a wet leaf curls */
#define SFX_BOG_SNAP 164             /* and shuts */
#define SFX_HOUND_BARK 165           /* coal that barks */
#define SFX_HOUND_SIGN 166           /* a growl that climbs */
#define SFX_HOUND_BITE 167           /* it leaps */
#define SFX_SLAG_LADLE 168           /* iron is filled */
#define SFX_SLAG_THROWS 169          /* and emptied */
#define SFX_SLAG_LIFTS 170           /* a foot of iron goes up */
#define SFX_WISP_TOLL 171            /* the mother draws breath */
#define SFX_WISP_BORN 172            /* new lights */
#define SFX_WISP_DIMS 173            /* she goes dark */
#define SFX_WISP_SIGN 174            /* a small light makes up its mind */
#define SFX_CHOIR_LOW 175            /* a low note: over it */
#define SFX_CHOIR_HIGH 176           /* a high one: under it */
#define SFX_SAIL_CREAKS 177          /* cloth and hooks overhead */
#define SFX_ECHO_FORMS 178           /* somebody has your steps */
#define SFX_ECHO_LIFTS 179           /* and your blade */
/* Additional sandbox combat, body, and creature voices. */
#define SFX_SPEAR_THRUST 180         /* a spear lunging straight through the air */
#define SFX_HIT_STONE 181            /* a weapon striking solid stone or crystal armour */
#define SFX_PLAYER_HURT 182          /* one's own body taking a blow */
#define SFX_HEARTBEAT 183            /* low-health double pulse (below two crystals) */
#define SFX_LANTERN_SIGN 184         /* lanternjaw: flickering underwater lure and intake */
/* Sandbox fixtures, crafting, food, and weather. */
#define SFX_DOOR_OPEN 185            /* wooden door creaking open and unlatching */
#define SFX_DOOR_CLOSE 186           /* wooden door swinging shut with a solid latch */
#define SFX_CHEST_OPEN 187           /* strongbox lid lifting with an iron clasp */
#define SFX_CHEST_CLOSE 188          /* strongbox lid shutting */
#define SFX_KILN_USE 189             /* kiln draft whooshing over hot coals */
#define SFX_CRAFT 190                /* working wood or stone at a bench or by hand */
#define SFX_CRAFT_FORGE 191          /* ringing metal strike at an anvil or kiln */
#define SFX_EAT 192                  /* biting and chewing food */
#define SFX_DRINK 193                /* drinking dew or a draught */
#define SFX_THUNDER 194              /* distant rolling thunderclap */
/* Dedicated sandbox creature and Dynamo voices (distinct from story effects). */
#define SFX_WING_VOICE 195           /* nightwing: soft low nocturnal bird call overhead */
#define SFX_SKITTER_VOICE 196        /* skitter: dry plated clicks and carapace rasp */
#define SFX_DYNAMO_DOWN 197          /* Dynamo running down: hum sinking in steps, settling metal */
#define SFX_DYNAMO_SHIFT 198         /* Dynamo changing phase: heavy stepped gear and brass lock */
#define SFX_DYNAMO_CHARGE 199        /* Dynamo charging coils: stepped brass buzz and arc */

#define SFX_COUNT 200

void audio_effect(int sound, int loud);

/* ---- Musical moments --------------------------------------------------- */

/* Moments begin at once on the next block, over whatever music is playing.
 * Longer swells (sun, heart) gently step the background music down and let the
 * newly lit layers bloom back in as they finish. For moments keyed to a world
 * (MOMENT_LAMP, MOMENT_SUN, MOMENT_HEART), `world` is 0..8: 0 island, 1..5
 * WORLD_UNDERWOOD..WORLD_HUSH, 6 Ember, 7 Nursery, 8 Obsidian/Rind. */
#define MOMENT_LAMP 1                /* lamp post catches (0.8 s, on the world's note) */
#define MOMENT_SUN 2                 /* a sun wakes (12 s swell as region dawns) */
#define MOMENT_HEART 3               /* a world's heart wakes (25 s) */
#define MOMENT_SHARD_START 4         /* shard begins: glass, a finger on the rim */
#define MOMENT_SHARD_END 5           /* shard ends: glass settles into stillness */
#define MOMENT_MOTE 6                /* a mote is gathered */
#define MOMENT_FOUND 7               /* keepsake or hidden discovery */
#define MOMENT_PICK 8                /* a new pick is gained */
#define MOMENT_HURT 9                /* player hurt: lamp shrinks */
#define MOMENT_LAMP_OUT 10           /* player's lamp goes out */
/* Sandbox milestone figures. */
#define MOMENT_SAND_HEART 11         /* a guardian's heart is won (5.2 s) */
#define MOMENT_SAND_GATE 12          /* a world gate opens (4.6 s) */
#define MOMENT_SAND_STAR 13          /* the first star metal is found (3.8 s) */
#define MOMENT_SAND_RECIPE 14        /* something new can be made (1.3 s) */
#define MOMENT_SAND_SLEEP 15         /* falling asleep in a bed (2.5 s) */
#define MOMENT_SAND_WAKE 16          /* waking to morning (2.6 s) */
#define MOMENT_COUNT 17

void audio_moment(int moment, int world);

/* ---- Music ------------------------------------------------------------- */

/* Pieces of music. Each world piece has 6 synced layers:
 *   bit 0: dark ground (sparse, long, safe to hear alone for half an hour)
 *   bit 1: first lamps lit
 *   bits 2..4: the three suns (may be turned on in any order)
 *   bit 5: the heart (complete statement of the world)
 * The three hidden geodes have 3 layers (bits 0..2).
 * MUSIC_ISLAND has 9 layers: bit 0 alone at dusk/night, bits 1..7 one voice for
 * each lit world, bit 8 the final voice.
 * Great-creature pieces have 2 layers: bit 0 calm, bit 1 wild.
 * Switching pieces waits briefly for the old piece to release unless the new
 * piece begins immediately (endings, title). */
#define MUSIC_NONE 0
#define MUSIC_TITLE 1                /* title theme; default layer 0, layer 1 fuller */
#define MUSIC_ISLAND 2               /* 9 layers: 0 alone, 1..7 lit worlds, 8 final voice */
#define MUSIC_UNDERWOOD 3            /* 6 layers: dark garden to lit canopy */
#define MUSIC_STILL_SEA 4            /* 6 layers: dark water to sunlit depths */
#define MUSIC_DRIFT 5                /* 6 layers: open air to soaring wind */
#define MUSIC_WORKS 6                /* 6 layers: dormant brass to living clockwork */
#define MUSIC_HUSH 7                 /* 6 layers: nearly silent; player bells make it */
#define MUSIC_RIND 8                 /* 6 layers: cold, high, wide */
#define MUSIC_EMBER 9                /* 3 layers: short hidden geode */
#define MUSIC_NURSERY 10             /* 3 layers: short hidden geode */
#define MUSIC_OBSIDIAN 11            /* 3 layers: short hidden geode */
#define MUSIC_GREAT_UNDERWOOD 12     /* 2 layers: 0 calm, 1 wild (moth queen) */
#define MUSIC_GREAT_STILL_SEA 13     /* 2 layers: 0 calm, 1 wild (great whale) */
#define MUSIC_GREAT_DRIFT 14         /* 2 layers: 0 calm, 1 wild (sky glider) */
#define MUSIC_GREAT_WORKS 15         /* 2 layers: 0 calm, 1 wild (great loom) */
#define MUSIC_GREAT_HUSH 16          /* 2 layers: 0 calm, 1 wild (great listener) */
#define MUSIC_MEETING 17             /* 2 layers: final meeting */
#define MUSIC_END_ONE 18             /* 1 layer: solo ending, plays once (60 s) */
#define MUSIC_END_ALL 19             /* 1 layer: eight-voice ending, plays once (90 s) */
/* Sandbox world music (one-shot pieces separated by long silences). */
#define MUSIC_SAND_MORNING 20        /* surface sunrise and early morning */
#define MUSIC_SAND_DAY 21            /* surface open day */
#define MUSIC_SAND_EVENING 22        /* surface golden dusk */
#define MUSIC_SAND_NIGHT 23          /* surface starlit night */
#define MUSIC_SAND_CAVE 24           /* upper caves and halls */
#define MUSIC_SAND_DEEP 25           /* deep rock below y 24 */
#define MUSIC_SAND_WATER 26          /* sea and underwater drift */
#define MUSIC_SAND_HIGH 27           /* high rocks, drifts, white crown */
#define MUSIC_SAND_HOLLOW_GLOW 28    /* Hollow: glow forest and frost grotto */
#define MUSIC_SAND_HOLLOW_EMBER 29   /* Hollow: ember coast and bone plain */
#define MUSIC_SAND_HOLLOW_BELL 30    /* Hollow: bell canyon and old city */
#define MUSIC_SAND_EDGE 31           /* the Edge: floating fragments around the dark star */
/* Sandbox combat and guardian music (layered, loops cleanly during fights). */
#define MUSIC_SAND_FIGHT 32          /* 2 layers: 0 danger near, 1 active fight */
#define MUSIC_SAND_GUARD_SURFACE 33  /* 3 layers: Surface guardians, phases 1..3 */
#define MUSIC_SAND_GUARD_HOLLOW 34   /* 3 layers: Hollow guardians, phases 1..3 */
#define MUSIC_SAND_ECLIPSE 35        /* 3 layers: the Edge final fight, phases 1..3 */
#define MUSIC_COUNT 36

void audio_music(int piece);

/* Bitmask of active layers for the current piece (bit k = layer k). Layers
 * fade smoothly over about two seconds while staying locked to the piece's
 * clock. Call after audio_music() to override a piece's default layer mask. */
void audio_layers(int mask);

/* Playback position of the current piece in 60 Hz ticks, or -1 if sound is not
 * running. */
int audio_music_time(void);

/* Count of device buffer underruns since audio_start() (for diagnostics and
 * guest tests). */
int audio_dry(void);

/* ---- Continuous hums --------------------------------------------------- */

/* Looping proximity sounds updated by distance: near is 0 (silent) to 255. */
#define HUM_WATER 0                  /* running water or spring */
#define HUM_FALL 1                   /* waterfall cascade */
#define HUM_WIND 2                   /* steady wind */
#define HUM_FIRE 3                   /* fire or ember bed */
#define HUM_FAN 4                    /* spinning fan */
#define HUM_WHEEL 5                  /* turning waterwheel */
#define HUM_ENGINE 6                 /* running clockwork engine */
#define HUM_SUN 7                    /* sleeping crystal sun overhead */
#define HUM_BELL_0 8                 /* pitched hums of the eight notes (A4..D3) */
#define HUM_BELL_1 9
#define HUM_BELL_2 10
#define HUM_BELL_3 11
#define HUM_BELL_4 12
#define HUM_BELL_5 13
#define HUM_BELL_6 14
#define HUM_BELL_7 15
#define HUM_MOTE 16                  /* faint crystalline hum of a nearby mote */
#define HUM_RAIN 17                  /* steady falling rain pattering overhead */
#define HUM_EMBER_SEA 18             /* deep molten rumble of lava and ember seas */
#define HUM_GLOW_VINE 19             /* soft luminous shimmer of Hollow glow vines */
#define HUMS 20

void audio_hum(int which, int near);

/* ---- Rooms ------------------------------------------------------------- */

/* Acoustic space (reverb tail, steady ambient bed, and occasional room noises). */
#define ROOM_ISLAND 0                /* island at night: sea wash and crickets */
#define ROOM_UNDERWOOD 1             /* wood underground: drops and creaking timber */
#define ROOM_SEA_CAVE 2              /* sea cave: long wet cavern echo and drips */
#define ROOM_DRIFT 3                 /* wind over nothing: vast air and gusts */
#define ROOM_WORKS 4                 /* machine hall: brick-and-brass echo and ticks */
#define ROOM_HUSH 5                  /* the Hush: silent bed, pure cathedral echo */
#define ROOM_RIND 6                  /* the Rind: cold, wide crystalline dome */
#define ROOM_SMALL 7                 /* small room: intimate wood/stone interior */
#define ROOMS 8

void audio_room(int kind);

#endif
