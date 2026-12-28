#ifndef OVERDRIVE2_AUDIO_H
#define OVERDRIVE2_AUDIO_H

/* Public sound and music interface for OVERDRIVE 2.
 *
 * All synthesis runs at 25 kHz, 16-bit signed mono PCM in a forked user-mode
 * process pinned to core 0, so audio never stalls on 3D rendering. The game
 * updates continuous state slots (engine, road, surface, nearby vehicles,
 * radio, music, room, ambient hums) and posts one-shot orders (effects,
 * passing whooshes, spoken radio lines, pacenotes) into shared memory without
 * blocking; once per 60 Hz frame it calls audio_turn(). */

/* ---- Lifecycle and output levels --------------------------------------- */

/* Allocate shared state and map /overdrive2/data/music.dat. Call before
 * audio_start(); returns 0 on success or -1 if sound cannot initialize. The
 * game runs safely without sound when this fails. */
int audio_init(void);

/* Fork the sound process on core 0; fade out cleanly and wait for it to exit. */
void audio_start(void);
void audio_stop(void);

/* Call once per 60 Hz frame on core 0 to refresh the heartbeat and yield
 * briefly so the sound process tops up the kernel audio ring. */
void audio_turn(void);

/* Pre-fill the kernel audio ring before a blocking region load so disk I/O
 * cannot starve playback. */
void audio_pad(void);

/* Set music and effect output levels, each 0 (mute) to 8 (loudest); 6 is the
 * default balance. */
void audio_levels(int music, int effects);

/* Playback position of the active music piece in 60 Hz ticks, or -1 if sound
 * is not running. */
int audio_music_time(void);

/* Count of hardware audio ring underruns since audio_start(). */
int audio_dry(void);

/* ---- Our car: engine, road, surface, and passing ----------------------- */

/* Engine state flags passed to audio_engine(). */
#define ENG_RUNNING 1                /* engine is on (0: off, silent except cooling ticks) */
#define ENG_OVERDRIVE 2              /* overdrive active: adds rising siren-like overtone */
#define ENG_DRIFT 4                  /* drifting: engine strains under lateral load */
#define ENG_SHIFT_POP 8              /* request an exhaust pop on shift or lift-off */
#define ENG_AIRBORNE 16              /* wheels off ground: free-revving load */
#define ENG_BRAKE 32                 /* hard braking */
#define ENG_MAGNET 64                /* magnet wheels locked onto steel */
#define ENG_SKIRT 128                /* skirt skimming across water */
#define ENG_WING 256                 /* wing gliding through air */

/* Update our car's engine. `speed` is forward speed in cm/s (6000 = cruising
 * 60 m/s, 8800 = overdrive 88 m/s, negative = reverse); `gear` is -1 reverse,
 * 0 neutral/idle, 1..5 forward (changing gear triggers a brief shift gap and
 * exhaust pop automatically); `throttle` is 0..255; `flags` is ENG_*. */
void audio_engine(int speed, int gear, int throttle, int flags);

/* Update road speed and lamp-beat phase. `speed` is cm/s (6000 = 60 m/s).
 * `phase` is 0..4095 between consecutive road lamps (0 = passing a lamp, 30 m
 * apart at cruising speed = 120 BPM); music leans up to +-6% in tempo and
 * nudges gently to meet the lamps. Pass -1 for `phase` off-road (no lamps). */
void audio_road(int speed, int phase);

/* Road surface types matching GROUND_* in road_format.h so sample->ground can
 * be passed straight into audio_surface(). */
#define SURF_NOTHING 0               /* airborne / gap */
#define SURF_ASPHALT 1               /* dry tarmac */
#define SURF_WET 2                   /* wet asphalt spray */
#define SURF_CONCRETE 3              /* concrete slabs with rhythmic expansion joints */
#define SURF_COBBLES 4               /* village cobblestones */
#define SURF_GRAVEL 5                /* loose gravel and stones */
#define SURF_SAND 6                  /* soft dry sand */
#define SURF_SALT 7                  /* crisp salt flat crust */
#define SURF_SNOW 8                  /* damped snow crunch */
#define SURF_ICE 9                   /* slick ringing ice */
#define SURF_STEEL 10                /* humming harbour steel deck or tube */
#define SURF_WATER 11                /* shallow or skimmed water rush */
#define SURF_WOOD 12                 /* hollow timber bridge or ramp */
#define SURF_GRASS 13                /* soft verge */
#define SURF_COUNT 14

/* Bit OR'd into `scrape` for audio_surface() when scraping a metal guard rail
 * rather than a stone or concrete wall. */
#define SCRAPE_RAIL 256

/* Update tyre ground texture, drift squeal, and wall/rail scrape. `ground` is
 * SURF_*; `drift_angle` is 0..255 (0 = straight, 255 = full 35-deg slide);
 * `drift_charge` is 0..3 (none, blue, gold, violet); `scrape` is 0..255 plus
 * optional SCRAPE_RAIL. */
void audio_surface(int ground, int drift_angle, int drift_charge, int scrape);

/* Passing object kinds for audio_pass(). */
#define PASS_POST 0                  /* roadside post or sign */
#define PASS_LAMP 1                  /* street lamp or gantry */
#define PASS_CAR 2                   /* oncoming or overtaken car */
#define PASS_TRUCK 3                 /* heavy lorry or trailer */
#define PASS_PILLAR 4                /* bridge pillar or tunnel arch */
#define PASS_COUNT 5

/* Trigger a quick passing whoosh. `kind` is PASS_*; `speed` is relative speed
 * in cm/s; `side` is -128 (left) to +127 (right). */
void audio_pass(int kind, int speed, int side);

/* ---- Other vehicles (nearby engines with Doppler) ---------------------- */

#define OTHER_COUNT 4                /* up to 4 concurrent nearby vehicles */

/* Vehicle voice kinds for audio_other() and horns. */
#define VEH_NONE 0                   /* slot silent / inactive */
#define VEH_CAR 1                    /* ordinary road car */
#define VEH_CABRIO 2                 /* Odette: crisp, airy white cabriolet */
#define VEH_PATROL 3                 /* Bram: heavy patrol car V8 */
#define VEH_HAUL 4                   /* Ines: massive deep diesel road train */
#define VEH_MOTO 5                   /* Pim and Po: high-revving motorcycles */
#define VEH_RALLY 6                  /* Veit: snappy small rally car with snow chains */
#define VEH_BOAT 7                   /* Sal: throaty amphibious marine engine */
#define VEH_COUNT 8

/* Update nearby vehicle slot 0..OTHER_COUNT-1. `kind` is VEH_*; `speed` is its
 * speed in cm/s; `dist_m` is distance in metres (0..255; >=200 is silent);
 * `closing` is relative closing speed in cm/s (positive approaching, negative
 * receding) for Doppler shift; `pan` is -128 (left) to +127 (right). */
void audio_other(int slot, int kind, int speed, int dist_m, int closing, int pan);

/* ---- Music, layers, and radio ------------------------------------------ */

/* Fourteen cassettes (1..14) and seven rival duel pieces (15..21). All pieces
 * run at 120 BPM (or an even division) so road lamps pass on the beat at 60 m/s. */
#define MUSIC_NONE 0
#define MUSIC_COAST 1                /* cassette 1: slow warm waltz over the twilight sea */
#define MUSIC_CORNICHE 2             /* cassette 2: warm analogue night-road synthwave */
#define MUSIC_PORT 3                 /* cassette 3: harbour bossa nova */
#define MUSIC_CITY_NEON 4            /* cassette 4: indigo neon ring synth drive */
#define MUSIC_UNDERPASS 5            /* cassette 5: midnight sodium motorik pulse */
#define MUSIC_STEEL 6                /* cassette 6: harbour cranes and iron polyrhythm */
#define MUSIC_FLATS 7                /* cassette 7: drum machine and one bass on the salt */
#define MUSIC_RAIN_GLASS 8           /* cassette 8: warm keys under rain */
#define MUSIC_PASS 9                 /* cassette 9: crisp alpine night melody */
#define MUSIC_GALLERY 10             /* cassette 10: narrow hairpins rally pulse */
#define MUSIC_DROWNED 11             /* cassette 11: hollow low-tide chords */
#define MUSIC_OLD_ROAD 12            /* cassette 12: warm faded tape road theme */
#define MUSIC_RING 13                /* cassette 13: classic circuit night sprint */
#define MUSIC_SUNRISE 14             /* cassette 14: choir of warm oscillators at first light */
#define MUSIC_RIVAL_ODETTE 15        /* rival 1: Odette on the coast hairpins */
#define MUSIC_RIVAL_BRAM 16          /* rival 2: Sergeant Bram's city pursuit */
#define MUSIC_RIVAL_INES 17          /* rival 3: Ines and the Haul */
#define MUSIC_RIVAL_TWINS 18         /* rival 4: Pim and Po across the flats */
#define MUSIC_RIVAL_VEIT 19          /* rival 5: Veit through the snow pass */
#define MUSIC_RIVAL_SAL 20           /* rival 6: Sal on the drowned road */
#define MUSIC_RIVAL_SEVEN 21         /* rival 7: the other Seven on the old ring */
#define MUSIC_TITLE 22               /* title: engine off, evening, 24 bars standalone */
#define MUSIC_HOME 23                /* last road: bare title piece shedding voices by layer */
#define MUSIC_CREDITS 24             /* end: morning, everybody together */
/* Grand Prix music (25..30). */
#define MUSIC_GP_LAMP 25             /* Lamp Cup: sunny, bright coastal sprint (148 BPM) */
#define MUSIC_GP_NEON 26             /* Neon Cup: electric wet night synth drive (154 BPM) */
#define MUSIC_GP_SNOW 27             /* Snow Cup: crisp alpine rush with bells (150 BPM) */
#define MUSIC_GP_MIDNIGHT 28         /* Midnight Cup: dark driving choir-pad sprint (160 BPM) */
#define MUSIC_GP_MENU 29             /* Grand Prix title and menu paddock groove (138 BPM) */
#define MUSIC_GP_RESULTS 30          /* Grand Prix race results cooldown groove (128 BPM) */
#define MUSIC_COUNT 31

#define MUSIC_CASSETTE_FIRST 1
#define MUSIC_CASSETTE_COUNT 14

/* Driving layers for cassette pieces (combine as a bitmask in audio_layers). */
#define LAYER_STAND 1                /* bit 0: standing still (quiet minimal bed) */
#define LAYER_ROLL 2                 /* bit 1: rolling (bass and pad) */
#define LAYER_CRUISE 4               /* bit 2: cruising (drums join) */
#define LAYER_FAST 8                 /* bit 3: clean and fast (main melody enters) */
#define LAYER_OVERDRIVE 16           /* bit 4: overdrive (filter opens, octave & counter voice) */

/* Duel stage layers for rival pieces (combine with optional LAYER_OVERDRIVE). */
#define LAYER_STAGE_1 1              /* bit 0: opening stage */
#define LAYER_STAGE_2 2              /* bit 1: rising stage */
#define LAYER_STAGE_3 4              /* bit 2: final stage */

/* Select the active music piece directly (no radio tuning sweep). */
void audio_music(int piece);

/* Switch radio station to `piece` with a ~0.45 s analogue dial search (static,
 * tuner whistle, and a brief scrap of another station before locking in). */
void audio_tune(int piece);

/* Set active layer bitmask for the current piece; fades softly both up and down. */
void audio_layers(int mask);

/* Toggle Grand Prix last-lap mode: on=1 plays a 1-bar fanfare then pitches the
 * active piece up one whole tone (+2 semitones) and speeds it up by ~8%.
 * Resets automatically on audio_music() or audio_last_lap(0). */
void audio_last_lap(int on);

/* Shape the radio signal: `reception` 0..255 (255 clean, lower adds static),
 * `tunnel` 0..255 (thins radio bandwidth and adds tunnel crackle), `stall`
 * 0..255 (tears and breaks up the radio when standing still too long). */
void audio_radio(int reception, int tunnel, int stall);

/* ---- Voices over the radio and road reading ---------------------------- */

/* Speakers for audio_say(). Radio voices pass through narrow-band radio
 * shaping; WHO_CLOSE, WHO_NELL, and WHO_KIT speak directly without radio band. */
#define WHO_LOU 0                    /* Lou: old, dry, warm radio host and navigator */
#define WHO_ODETTE 1                 /* Odette: poised, warm, wry cabriolet driver */
#define WHO_BRAM 2                   /* Bram: deep, gruff, steady patrol veteran */
#define WHO_INES 3                   /* Ines: low, unhurried alto from the Haul */
#define WHO_PIM 4                    /* Pim: quick, bright twin on a motorcycle */
#define WHO_PO 5                     /* Po: slightly higher twin on a motorcycle */
#define WHO_VEIT 6                   /* Veit: brisk, cheerful rally postman */
#define WHO_SAL 7                    /* Sal: quiet, weathered diver */
#define WHO_CLOSE 8                  /* close, soft woman's voice, hardly there */
#define WHO_NELL 9                   /* Nell: warm clear voice in open air */
#define WHO_KIT 10                   /* Kit: bright young voice in open air */
#define WHO_COUNT 11

/* Delivery moods for audio_say(). */
#define MOOD_CALM 0                  /* conversational, steady */
#define MOOD_WARM 1                  /* gentle, fond intonation */
#define MOOD_WARN 2                  /* alert, crisp, higher emphasis */
#define MOOD_PACE 3                  /* navigator road-reading prosody */
#define MOOD_QUIET 4                 /* soft, slow, intimate */
#define MOOD_DRY 5                   /* wry, deadpan cadence */
#define MOOD_COUNT 6

#define SAY_MAX 45                   /* maximum characters per radio line */

/* Speak a short line (up to SAY_MAX characters) synthesized directly from
 * `text` using `who`'s voice and `mood`. Gently ducks the radio music while
 * speaking. */
void audio_say(int who, char* text, int mood);

/* Fade out any currently speaking voice cleanly. */
void audio_say_stop(void);

/* Non-zero while a voice line or pacenote is still speaking. */
int audio_say_busy(void);

/* Direction and modifier flags for audio_pace() (Lou reading the road). */
#define PACE_LEFT -1                 /* low pitch: left bend */
#define PACE_CREST 0                 /* middle pitch: crest or straight caution */
#define PACE_RIGHT 1                 /* high pitch: right bend */

#define PACE_TIGHTENS 1              /* rising pitch contour at the end */
#define PACE_OPENS 2                 /* easing/opening falling contour */
#define PACE_DONT_CUT 4              /* two clipped warning syllables */
#define PACE_OVER_CREST 8            /* arched pitch contour */
#define PACE_JUMP 16                 /* brief upward lift */

/* Speak an ear-readable road pacenote in Lou's voice: `dir` is PACE_LEFT (low),
 * PACE_CREST (mid), or PACE_RIGHT (high); `grade` is 1 (hairpin, longest) to
 * 6 (slight kink, shortest); `flags` is a bitmask of PACE_*. */
void audio_pace(int dir, int grade, int flags);

/* Grand Prix driver indices matching g_drivers[0..11] in gp_driver.c. */
#define SHOUT_KIT 0
#define SHOUT_ODETTE 1
#define SHOUT_BRAM 2
#define SHOUT_INES 3
#define SHOUT_TWINS 4
#define SHOUT_VEIT 5
#define SHOUT_SAL 6
#define SHOUT_SEVEN 7
#define SHOUT_OLE 8
#define SHOUT_BELL 9
#define SHOUT_REX 10
#define SHOUT_LOU 11
#define SHOUT_COUNT 12

/* Speak a brief character shout (< 0.4 s) for a Grand Prix driver (0..11):
 * `hit` is 0 when passing us and 1 when hit or spun. Zero idle CPU cost. */
void audio_shout(int driver, int hit);

/* ---- Acoustic spaces and continuous ambient beds ----------------------- */

/* Acoustic spaces: 0..4 match ROOM_* in road_format.h so sample->room can be
 * passed directly to audio_room(). */
#ifndef ROOM_OPEN
#define ROOM_OPEN 0                  /* open night air: minimal reflection */
#define ROOM_STREET 1                /* city canyon / walls on both sides */
#define ROOM_TUNNEL 2                /* enclosed tunnel: strong slap and return */
#define ROOM_HALL 3                  /* hotel hall, covered station, or gasholder */
#define ROOM_SEA 4                   /* coast cliffs and open water reflections */
#endif
#define ROOM_GARAGE 5                /* tight resonant concrete garage */
#define ROOM_PIPE 6                  /* 14 m steel harbour pipe: metallic ring */
#define ROOM_UNDERWATER 7            /* drowned road: muffled deep echo */
#define ROOM_SILENT 8                /* complete acoustic stillness */
#define ROOM_COUNT 9

/* Select the active acoustic space for reverb and reflections. */
void audio_room(int kind);

/* Continuous environment and set-piece beds updated by proximity (0..255). */
#define HUM_RAIN 0                   /* rain drumming on the roof and glass */
#define HUM_WIPERS 1                 /* rhythmic windscreen wipers */
#define HUM_AVALANCHE 2              /* roaring snow avalanche behind us */
#define HUM_TRAIN 3                  /* viaduct train rushing beside us */
#define HUM_CRANE 4                  /* harbour container crane machinery */
#define HUM_BELLS_DEEP 5             /* slow muffled bells under water */
#define HUM_SIREN 6                  /* patrol pursuit siren */
#define HUM_HELI 7                   /* helicopter rotor overhead */
#define HUM_GULLS 8                  /* coastal wind and distant gulls */
#define HUM_COOLING 9                /* ticking of hot engine metal cooling down */
#define HUM_MOPED 10                 /* Kit's moped engine (pitch rises with level 1..255) */
#define HUM_CLOCKWORK 11             /* lighthouse beam sweep (low levels) and clockwork gears (close) */
#define HUM_WALL_RADIO 12            /* hut record heard muffled through a wall, slightly behind */
#define HUM_BIRDS 13                 /* daytime: sunlit morning songbirds and coastal warbles */
#define HUM_CICADAS 14               /* daytime: warm summer cicada chorus pulsing in waves */
#define HUM_WIND_DAY 15              /* daytime: light warm breeze in grass and pines */
#define HUM_TRACTOR 16               /* daytime: distant lazy two-cylinder farm tractor chugging */
#define HUM_CHILDREN 17              /* daytime: distant village voices and playful laughter */
#define HUM_CROWD 18                 /* old ring stands: warm distant 40-year-old crowd cheer */
#define HUM_GP_GHOST 19              /* GP ghost lamp: airy light-body shimmer while active */
#define HUM_GP_BUS 20                /* GP night bus: heavy diesel bus engine while riding */
#define HUM_COUNT 21

/* Update a continuous ambient or set-piece hum (near: 0 silent .. 255 close). */
void audio_hum(int which, int near);

/* ---- One-shot sound effects -------------------------------------------- */

#define SFX_STARTER 1                /* starter motor coughs twice and catches */
#define SFX_EXHAUST_POP 2            /* exhaust pop on gear shift or lift-off */
#define SFX_SHUNT 3                  /* shunt: sharp rush of air, then metal snap */
#define SFX_SHUNT_HIT 4              /* shunt throwing another car aside */
#define SFX_HIT 5                    /* heavy collision impact */
#define SFX_HIT_LIGHT 6              /* light bump or cone/box knock */
#define SFX_LAMP_BREAK 7             /* headlamp shattering and going out */
#define SFX_LAMP_BACK 8              /* headlamp switching back on warmly */
#define SFX_DRIFT_CHARGE_1 9         /* drift charge tier 1 (blue) */
#define SFX_DRIFT_CHARGE_2 10        /* drift charge tier 2 (gold) */
#define SFX_DRIFT_CHARGE_3 11        /* drift charge tier 3 (violet) */
#define SFX_DRIFT_BOOST 12           /* drift release surge */
#define SFX_OVERDRIVE_ON 13          /* overdrive engaging */
#define SFX_OVERDRIVE_OFF 14         /* overdrive disengaging */
#define SFX_BRAKE_HARD 15            /* hard braking bite */
#define SFX_FLASH 16                 /* headlight flash relay click */
#define SFX_FLASH_ANSWER 17          /* distant answering light/gate/house chime */
#define SFX_STATION_BELL 18          /* petrol station driveway bell */
#define SFX_STATION_WAKE 19          /* dark petrol station canopy waking up */
#define SFX_BLINKER_OURS 20          /* our car's relay blinker tick */
#define SFX_BLINKER_THEIRS 21        /* rival's audible blinker warning tick */
#define SFX_HAZARD_THEIRS 22         /* rival's hazard warning double-tick */
#define SFX_WOOD_BREAK 23            /* wooden barrier flying apart */
#define SFX_MESH_GIVE 24             /* rusted mesh gate tearing open */
#define SFX_MAGNET_LOCK 25           /* magnet wheels locking onto steel */
#define SFX_MAGNET_RELEASE 26        /* magnet wheels releasing */
#define SFX_WATER_SPLASH 27          /* heavy splash into water */
#define SFX_JUMP 28                  /* ramp launch */
#define SFX_LAND 29                  /* landing thump and suspension settle */
#define SFX_WING_OPEN 30             /* glide wing snapping open */
#define SFX_WING_FOLD 31             /* glide wing folding shut */
#define SFX_HORN_CAR 32              /* ordinary dual-tone car horn */
#define SFX_HORN_CABRIO 33           /* Odette's bright European cabriolet horn */
#define SFX_HORN_PATROL 34           /* Bram's patrol air-horn / chirp */
#define SFX_HORN_HAUL 35             /* Ines's deep diesel road-train air horn */
#define SFX_HORN_MOTO 36             /* Pim and Po's high motorcycle beep */
#define SFX_HORN_RALLY 37            /* Veit's crisp rally horn */
#define SFX_HORN_BOAT 38             /* Sal's marine deck horn */
#define SFX_SHIP_HORN 39             /* distant ferry / ship horn across the port */
#define SFX_THUNDER 40               /* night thunderclap rolling across the sky */
#define SFX_GULL 41                  /* single sea gull call */
#define SFX_CRANE_CLANK 42           /* steel container crane latch and thud */
#define SFX_BELL_UNDERWATER 43       /* single deep muffled underwater bell */
#define SFX_AVALANCHE_CRACK 44       /* sharp snow-shelf crack */
#define SFX_GARAGE_DOOR 45           /* garage door rolling up */
#define SFX_GRAVEL_STEP 46           /* quiet footstep on gravel */
#define SFX_SEAT_SLIDE 47            /* car seat sliding forward on its rails */
#define SFX_KEY_TURN 48              /* key turning in the ignition */
#define SFX_BONNET_PAT 49            /* soft hand on warm metal bonnet */
#define SFX_MAP_OPEN 50              /* folded road map unfolding */
#define SFX_MAP_CLOSE 51             /* road map folding shut */
#define SFX_CASSETTE_IN 52           /* cassette clicking into the radio deck */
#define SFX_PART_GET 53              /* part earned from a rival */
#define SFX_POSTCARD 54              /* postcard or paint tin found */
#define SFX_MENU_MOVE 55             /* menu cursor tick */
#define SFX_MENU_PICK 56             /* menu confirm */
#define SFX_MENU_BACK 57             /* menu cancel */
#define SFX_DUEL_WIN 58              /* rival beaten: short triumphant cadence */
#define SFX_CASSETTE_FOUND 59        /* cassette found: warm tape-discovery cadence */
#define SFX_STATION_ARRIVE 60        /* arriving at a petrol station: welcoming cadence */
#define SFX_SHUTTER 61               /* old large camera shutter, flash bulb pop, and faint ring */
#define SFX_MAGNET_GRAB 62           /* big crane disc magnet clamping onto steel */
#define SFX_MAGNET_DROP 63           /* crane disc magnet releasing with metallic recoil */
#define SFX_SHIP_HELLO 64            /* big ship's long low double horn across the water */
#define SFX_SHIP_ANSWER 65           /* warm deep answering ship horn over water */
#define SFX_CHAPEL 66                /* alpine chapel bell ringing clearly in cold snow */
#define SFX_BELL_UNDER 67            /* same bell heard deep and muffled under water */
#define SFX_BUS_COLD 68              /* cold diesel bus cranking, coughing, then catching */
#define SFX_BUS_HORN 69              /* cheerful warm two-tone alpine bus horn */
#define SFX_BUS_DOOR 70              /* pneumatic folding bus doors hissing and closing */
#define SFX_SWITCH 71                /* heavy electrical breaker switch clunking on */
#define SFX_TUBES 72                 /* fluorescent tubes flickering and humming on in sequence */
#define SFX_STAG 73                  /* startled alpine stag snort in cold air */
#define SFX_HOOVES 74                /* bounding hooves striking snow crust and ice */
#define SFX_BARK 75                  /* friendly village dog double bark */
#define SFX_MOPED_HORN 76            /* cheeky little high-pitched moped horn */
#define SFX_LAUGH_FAR 77             /* three people laughing warmly far away in the night */
/* Grand Prix race effects (78..96). */
#define SFX_GP_COUNT 78              /* start gantry lamp beat (3, 2, 1; one a second) */
#define SFX_GP_GO 79                 /* green gantry go signal surge */
#define SFX_GP_BULB 80               /* bulb picked up (use audio_bulb(count) for rising pitch) */
#define SFX_GP_TAPE_TAKE 81          /* cassette snatched from road into radio deck */
#define SFX_GP_TAPE_RATTLE 82        /* ~1 s cassette-deck reel rattle while picking item */
#define SFX_GP_TAPE_LOCK 83          /* crisp deck latch click when item locks in */
#define SFX_GP_PAD 84                /* speed pad electric floor boost whoosh */
#define SFX_GP_HOP 85                /* short springy suspension hop */
#define SFX_GP_TRICK 86              /* bright mid-air ramp trick flourish */
#define SFX_GP_TRICK_LAND 87         /* trick landing thump with crisp boost snap */
#define SFX_GP_SLINGSHOT 88          /* slipstream air-pocket break and forward surge */
#define SFX_GP_SPIN 89               /* blow impact and spinning tumble */
#define SFX_GP_WINCH 90              /* breakdown lorry hook clank and electric winch hoist */
#define SFX_GP_PLACE_UP 91           /* very short rising glint on gaining a place */
#define SFX_GP_PLACE_DOWN 92         /* very short falling sigh on losing a place */
#define SFX_GP_LAP 93                /* crossing the lap line chime */
#define SFX_GP_LAST_LAP_BELL 94      /* bright double trackside bell for the last lap */
#define SFX_GP_FINISH 95             /* checkered finish line celebratory chord */
#define SFX_GP_FLARE_WARN 96         /* short crisp incoming-flare warning chirp */
/* Grand Prix pickup effects (97..115). */
#define SFX_GP_NITRO 97              /* nitro flame burst and turbine surge */
#define SFX_GP_FLARE_LAUNCH 98       /* flare striker pop and whistling launch */
#define SFX_GP_FLARE_PASS 99         /* flare zipping past our car with Doppler hiss */
#define SFX_GP_FLARE_HIT 100         /* flare crack-pop detonation and sizzle */
#define SFX_GP_OIL_GLUG 101          /* oil can glugging onto the asphalt */
#define SFX_GP_OIL_SLIP 102          /* tyres hydroplaning and skidding through oil */
#define SFX_GP_WORKS_DROP 103        /* roadworks cones and barrier clattering down */
#define SFX_GP_WORKS_CRASH 104       /* smashing through cones and wooden barrier */
#define SFX_GP_ROPE_THROW 105        /* tow rope whip-zing and hook clamping on */
#define SFX_GP_ROPE_TAUT 106         /* steel tow cable pulling taut under tension */
#define SFX_GP_ROPE_RELEASE 107      /* tow rope snapping free into slingshot pass */
#define SFX_GP_MEGA_HORN 108         /* massive shockwave horn throwing nearby cars aside */
#define SFX_GP_BLACKOUT_ON 109       /* blackout breaker cut and lamps dying out */
#define SFX_GP_BLACKOUT_SPUTTER 110  /* ~3 s misfiring engine sputter during blackout */
#define SFX_GP_BLACKOUT_BACK 111     /* blackout ending: relay click and power restoring */
#define SFX_GP_GHOST_ON 112          /* ghost lamp turning light and ethereal */
#define SFX_GP_GHOST_OFF 113         /* ghost lamp settling back into solid car */
#define SFX_GP_BUS_DOOR 114          /* night bus pneumatic doors hissing shut */
#define SFX_GP_BUS_HORN 115          /* night bus huge cheerful double blast horn */
/* Grand Prix jingles (116..122). */
#define SFX_GP_WIN 116               /* 1st place race win triumphant fanfare (~2.6 s) */
#define SFX_GP_PODIUM 117            /* 2nd/3rd place warm celebratory cadence (~2.1 s) */
#define SFX_GP_BACK 118              /* 4th..12th place kind, jaunty, warm cadence (~1.9 s) */
#define SFX_GP_CUP_WIN 119           /* cup won grand drive-of-honour fanfare (~5.4 s) */
#define SFX_GP_RECORD 120            /* new track record sparkling ascending chime (~1.5 s) */
#define SFX_GP_POINT_TICK 121        /* crisp short tick as race points count up */
#define SFX_GP_POINTS_DONE 122       /* warm confirming chime when point count finishes */
#define SFX_COUNT 123

/* Play a one-shot sound effect at loudness 0..255 (0 is ignored). */
void audio_effect(int sound, int loud);

/* Play a bulb-pickup chime rising cleanly with `count` (1..10 in hand). */
void audio_bulb(int count);

/* Sound a blinker tick: `side` is -1 (left), 0 (hazard), or 1 (right); `rival`
 * is 0 for our car and 1 for a rival's warning blinker. */
void audio_blinker(int side, int rival);

#endif
