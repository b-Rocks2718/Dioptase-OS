#ifndef SKYFORGE2_AUDIO_H
#define SKYFORGE2_AUDIO_H

/* Public sound and music interface for SKYFORGE 2.
 *
 * All synthesis runs at 25 kHz, 16-bit signed mono PCM in a forked user-mode
 * process pinned to core 0, so sound never stalls on world rendering or water
 * simulation. The game updates continuous state slots (air, land slide/cover,
 * water, music, layers, village singing, room, ambient hums, mechanical spring,
 * engines, Doppler craft, missile lock/warning) and posts one-shot orders
 * (effects, drops, shots, radio lines) into shared memory without blocking;
 * once per 60 Hz frame it calls audio_turn(). */

/* ---- Lifecycle and output levels --------------------------------------- */

/* Allocate shared state and map /skyforge2/data/music.dat and voice.dat. Call
 * before audio_start(); returns 0 on success or -1 if sound cannot start. The
 * game runs safely without sound when this fails. */
int audio_init(void);

/* Fork the sound process on core 0; fade out cleanly and wait for it to exit. */
void audio_start(void);
void audio_stop(void);

/* Call once per 60 Hz frame on core 0 to refresh the heartbeat and yield
 * briefly so the sound process tops up the kernel audio ring. */
void audio_turn(void);

/* Pre-fill the kernel audio ring before a blocking load or world build so disk
 * I/O cannot starve playback. */
void audio_pad(void);

/* Set music and effect output levels, each 0 (mute) to 8 (loudest); 6 is the
 * default balance. */
void audio_levels(int music, int effects);

/* Guest test hook (tests/skyforge2_sound; not called by the game): playback
 * position of the active music piece in 60 Hz ticks, or -1 if not running. */
int audio_music_time(void);

/* Guest test hook (tests/skyforge2_sound; not called by the game): count of
 * hardware audio ring underruns since audio_start(). */
int audio_dry(void);

/* ---- The air (continuous flight slipstream) ---------------------------- */

/* Flight state flags passed to audio_air(). */
#define AIR_DIVE 1                   /* steep dive: buffeting airflow over wings */
#define AIR_BREATH 2                 /* boost held: rushing slipstream swell */
#define AIR_ROLL 4                   /* dodging barrel roll in progress */
#define AIR_UNDERWATER 8             /* submerged: dark muffled flow */

/* Update continuous flight slipstream. `speed` is airspeed in cm/s (4500 = 45
 * m/s cruise, 11000 = 110 m/s dive); `height_m` is height above ground or water
 * in metres (0..4000; < 18 adds ground-skim hiss, > 1400 thins into high sky
 * with a far chime); `updraft` is vertical air (-255 sink .. +255 thermal lift);
 * `bank` is turn intensity 0..255 (wingtip air whistle in a turn); `flags` is
 * AIR_*. */
void audio_air(int speed, int height_m, int updraft, int bank, int flags);

/* ---- The land (surface cover, slope slides, and drops) ----------------- */

/* Update ground cover (COVER_* from cover.h, 0..31, used to colour low-altitude
 * skim hiss) and nearby slope-avalanche strength `slide` (0..255). */
void audio_land(int cover, int slide);

/* Drop kinds for audio_drop(). */
#define DROP_FALL 0                  /* released mass: falling air rush */
#define DROP_SAND 1                  /* impact on sand/earth: thud and rain of grit */
#define DROP_WATER 2                 /* impact into water: heavy plunge and splash */
#define DROP_SHELL 3                 /* impact onto rock, crust, or alien hull */
#define DROP_CLAW 4                  /* heavy seismic impact: deep fracture crack */
#define DROP_COUNT 5

/* Trigger a mass- and speed-scaled drop rush or impact. `kind` is DROP_*;
 * `mass` is carried load 0..255; `speed` is release or impact speed in cm/s. */
void audio_drop(int kind, int mass, int speed);

/* ---- Water (continuous proximity, flow, surf, and underwater) ---------- */

/* Nearby water kinds passed to audio_water(). */
#define WATER_NONE 0                 /* dry land, no nearby water */
#define WATER_DROPS 1                /* sparse drops or dripping rock */
#define WATER_TRICKLE 2              /* narrow trickle finding its way down a channel */
#define WATER_RUSH 3                 /* fast torrent rushing down a cut channel */
#define WATER_LAKE 4                 /* lake or harbour basin lapping */
#define WATER_OVERFLOW 5             /* water brimming and spilling over a dam */
#define WATER_FALL 6                 /* waterfall pouring over a terrace */
#define WATER_SURF 7                 /* sea surf (distant when low, crashing near) */
#define WATER_UNDER 8                /* under water: quiet, close, dark */
#define WATER_COUNT 9

/* Update nearby water sound. `kind` is WATER_*; `amount` is proximity/volume
 * 0..255; `speed` is flow or wave speed 0..255; `pan` is -128 (left) to +127
 * (right). Smoothly crossfades across kinds as water grows or recedes. */
void audio_water(int kind, int amount, int speed, int pan);

/* ---- Music, layers, and colony settlement songs ------------------------ */

/* Music pieces for audio_music(). */
#define MUSIC_NONE 0                 /* silence */
#define MUSIC_TITLE 1                /* title: bright main theme over open sky */
#define MUSIC_DOWNS 2                /* Morning Downs: modal melody over light patterns */
#define MUSIC_HARBOUR 3              /* Citadel Harbour: calm coastal motif */
#define MUSIC_FLATS 4                /* the Flats: mirror horizon, glassy ripples */
#define MUSIC_ROCKS 5                /* the Rocks: dark tidal shelves and pools */
#define MUSIC_LAST_SEA 6             /* the Last Sea: black forest and salt breeze */
#define MUSIC_FUNNELS 7              /* the Funnels: dry shifting dunes and hollow wood */
#define MUSIC_STRIPES 8              /* Striped Country: bright noon folds */
#define MUSIC_OLD_LAND 9             /* the Old Land: grass dunes, distant wind */
#define MUSIC_HIGH_SKY 10            /* high altitude: thin air, glass harmonics */
#define MUSIC_MOUTH 11               /* boss: the Maw (shifting sand pit and deep horn) */
#define MUSIC_TOWER 12               /* boss: the Strider (heavy marching tread) */
#define MUSIC_BELL 13                /* escort: the Lantern (river journey at dusk) */
#define MUSIC_QUEEN 14               /* boss: the Brood Queen (darting polyrhythms) */
#define MUSIC_TIN_KING 15            /* boss: the Watcher (3/4 mechanical waltz) */
#define MUSIC_MORNING 16             /* ending / Morning: calm bright renewal */
/* War, race cup, endless battle, menu, and Leviathan music. */
#define MUSIC_BATTLE_1 17            /* Front 1-2 war: driving synth brass & snare (144 bpm) */
#define MUSIC_BATTLE_2 18            /* Front 3 war: wide arcade synth brass (152 bpm) */
#define MUSIC_BATTLE_3 19            /* Caldera war: dark pulsing synth urgency (148 bpm) */
#define MUSIC_BATTLE_4 20            /* Taken Land war: dark grand battle theme (160 bpm) */
#define MUSIC_RACE_1 21              /* Race Cup 1: joyful breezy sprint (156 bpm) */
#define MUSIC_RACE_2 22              /* Race Cup 2: bright coastal bounce (162 bpm) */
#define MUSIC_RACE_3 23              /* Race Cup 3: canyon drift rush (168 bpm) */
#define MUSIC_RACE_4 24              /* Race Cup 4: sky grand prix (172 bpm) */
#define MUSIC_LONG_DAY 25            /* Endless battle: grows across waves via audio_wave() */
#define MUSIC_WAR_MAP 26             /* War map: relaxed tactical groove */
#define MUSIC_HANGAR 27              /* Hangar: warm workshop groove */
#define MUSIC_BRIEFING 28            /* Briefing: calm loop under radio voices */
#define MUSIC_LEVIATHAN 29           /* The Leviathan: slow, enormous dreadnought monolith */
#define MUSIC_COUNT 30

/* Activity layers combined as a bitmask in audio_layers(); all fade softly.
 * Bits 4 and 5 (16, 32) remain populated inside music.dat tracks and are
 * enabled by combat/menu masks (62, 127) alongside the named bits below. */
#define LAYER_GLIDE 1                /* bit 0: steady cruise bed */
#define LAYER_FAST 2                 /* bit 1: high speed: rhythmic patterns */
#define LAYER_LOW 4                  /* bit 2: low altitude: close rhythmic drive */
#define LAYER_CLIMB 8                /* bit 3: climbing in rising air: opens upwards */
#define LAYER_DANGER 64              /* bit 6: danger or boss strike: urgent brass/horn */

/* The eight colony settlements, each with its own four-bar vocal phrase. */
#define VILLAGE_FIRST_LIGHT 0        /* Morning Downs: first settlement */
#define VILLAGE_WHORLS 1             /* Morning Downs: terraced hills */
#define VILLAGE_FLATS 2              /* the Flats: mirror plain settlement */
#define VILLAGE_ROCKS 3              /* the Rocks: below the high rock pools */
#define VILLAGE_LAST_SEA 4           /* the Last Sea: beside the black forest */
#define VILLAGE_FUNNELS 5            /* the Funnels: rim of the dry sand pits */
#define VILLAGE_STRIPES 6            /* Striped Country: beside the woven folds */
#define VILLAGE_OLD_LAND 7           /* the Old Land: near the old spring */
#define VILLAGE_COUNT 8

/* Select the active music piece with a gentle crossfade. */
void audio_music(int piece);

/* Set active layer bitmask (LAYER_*) for the current piece. */
void audio_layers(int mask);

/* Set proximity (0 silent .. 255 close) to one of the eight settlements
 * (VILLAGE_*) so its voices sing its four-bar song when nearby. */
void audio_village(int village, int near);

/* Race final-lap music shift: 0 normal, 1 final lap (+1 semitone & faster). */
void audio_race_lap(int last_lap);

/* Endless battle (MUSIC_LONG_DAY) wave intensity: 0..20 (adds layers & drive). */
void audio_wave(int wave);

/* ---- Acoustic spaces, ambient hums, and mechanical spring -------------- */

/* Acoustic spaces for audio_room(). */
#define ROOM_OPEN 0                  /* open breezy land and sky */
#define ROOM_CANYON 1                /* cliffs, rocks, walls, or deep canyons */
#define ROOM_HALL 2                  /* Green Hall: bright crystalline resonance */
#define ROOM_COUNT 3

/* Select the active acoustic room preset. */
void audio_room(int kind);

/* Continuous ambient and boss beds updated by proximity (0..255). */
#define HUM_QUEEN_SWARM 0            /* alien swarm humming around the Brood Queen */
#define HUM_MOUTH_SAND 1             /* dry sand streaming into the Maw's funnel */
#define HUM_TOWER_CREAK 2            /* heavy carapace scraping on the Strider */
#define HUM_STEAM 3                  /* geothermal vent tower's steady hiss */
#define HUM_RUNNERS 4                /* striders stepping along the surf edge */
#define HUM_THREAD 5                 /* wind singing along the tall tether */
#define HUM_COUNT 6

/* Update a continuous ambient or boss bed (near: 0 silent .. 255 close). */
void audio_hum(int which, int near);

/* Update a mechanical tension spring (the Warden's rotor): `tension` is 0 (spent) to
 * 255 (fully wound; tick speed and pitch drop as tension falls); `winding` is
 * 0 (running down) or 1..255 (winding up); `near` is 0 (silent) to 255 (close). */
void audio_spring(int tension, int winding, int near);

/* ---- One-shot sound effects -------------------------------------------- */

#define SFX_BREATH 1                 /* jet boost air impulse */
#define SFX_ROLL 2                   /* barrel roll through the air */
#define SFX_DROP_FALL 3              /* drop falling rush */
#define SFX_DROP_SAND 4              /* drop impact on sand or earth */
#define SFX_DROP_WATER 5             /* drop plunging into water */
#define SFX_DROP_SHELL 6             /* drop striking rock or alien carapace */
#define SFX_WALL_BREAK 7             /* earthen barrier or dam giving way */
#define SFX_LAND_SLIDE 8             /* slope breaking loose and sliding */
#define SFX_WATER_ARRIVE 9           /* water reaching a settlement or basin */
#define SFX_SPLASH_IN 10             /* plunging beneath the water surface */
#define SFX_SPLASH_OUT 11            /* breaching back up into the air */
#define SFX_RIBBON_TEAR 12           /* hull/shield strip torn away by a hit */
#define SFX_RIBBON_TIE 13            /* repair / shield charge restored */
#define SFX_FLAG_BELL 14             /* beacon chime when flying past a marker */
#define SFX_CHEER 15                 /* colony crowd cheering below */
#define SFX_STONE_TICK 16            /* tactical counter / marker tick */
#define SFX_GLYPH_DONE 17            /* objective or formation completed */
#define SFX_BOAT_FLOAT 18            /* colony barge lifting onto water */
#define SFX_RATCHET 19               /* mechanical launch-rail catch clicking */
#define SFX_FALL_DARK 20             /* power-down rumble after losing a jet */
#define SFX_FOUND_RELIC 21           /* major tech/upgrade discovery */
#define SFX_FOUND_SMALL 22           /* small pickup or bonus chime */
#define SFX_FOUND_SONG 23            /* colony signal/song remembered */
#define SFX_RACE_GATE 24             /* flying cleanly through a race gate */
#define SFX_RACE_START 25            /* race start horn and drum */
#define SFX_RACE_WIN 26              /* race finished */
#define SFX_MENU_MOVE 27             /* menu cursor tick */
#define SFX_MENU_PICK 28             /* menu confirm */
#define SFX_MENU_BACK 29             /* menu cancel */
#define SFX_GIANT_STEP 30            /* heavy boss footstep on sand or rock */
#define SFX_GIANT_BREATH 31          /* vast slow exhalation of a boss */
#define SFX_GIANT_JAWS 32            /* snapping mandibles (the Maw) */
#define SFX_GIANT_SCRAPE 33          /* heavy carapace scraping across ground */
#define SFX_GIANT_WINGS 34           /* large wings beating or unfurling */
#define SFX_GIANT_GLASS_NOTE 35      /* clear singing crystal note (the Lantern) */
#define SFX_GIANT_HURT 36            /* boss struck while exposed */
#define SFX_GIANT_CALM 37            /* boss defeated or pacified */
#define SFX_SPRING_SNAP 38           /* mechanical catch locking or slipping */
#define SFX_WARN_MOUTH 39            /* ~0.8 s warning before the Maw strikes */
#define SFX_WARN_TOWER 40            /* ~0.8 s warning before the Strider strikes */
#define SFX_WARN_QUEEN 41            /* ~0.8 s warning before the Queen strikes */
#define SFX_WARN_TIN_KING 42         /* ~0.8 s warning before the Watcher strikes */
#define SFX_WARN_WAVE 43             /* deep rising roar before a great wave */
#define SFX_RUNNER_STEP 44           /* strider step in shallow surf */
#define SFX_TOWER_FALL 45            /* tall structure collapsing into the sea */
/* War weapons, hits, kills, explosions, missiles, and jingles. */
#define SFX_GUN_OURS 46              /* our autocannon (12/s tight, slight pitch wander) */
#define SFX_GUN_THEIRS 47            /* alien plasma shot: hard 'tsch' with falling tone */
#define SFX_HIT_TIN 48               /* hit on alien carapace: glassy crystal crack & ring */
#define SFX_HIT_SHELL 48             /* alias for SFX_HIT_TIN */
#define SFX_HIT_ARMOUR 49            /* shot pinging off shields or heavy armour */
#define SFX_KILL 50                  /* shatter + low implosion (+ chain bell in audio_shot) */
#define SFX_BLAST_SMALL 51           /* small explosion (fighter, crawler, mine) */
#define SFX_BLAST_MED 52             /* medium explosion (Bloom, heavy crawler, depot) */
#define SFX_BLAST_LARGE 53           /* large explosion (Hive Ship, cruiser, fortress) */
#define SFX_FLAK 54                  /* sharp spire flak airburst crack & boom */
#define SFX_BULLET_PASS 55           /* enemy plasma bolt whipping closely past our canopy */
#define SFX_HULL_HIT 56              /* dull close thud when our own hull is struck */
#define SFX_MISSILE_LAUNCH 57        /* missile ignition whoosh off our rail */
#define SFX_MISSILE_PASS 58          /* enemy missile screeching closely past */
#define SFX_RELOAD 59                /* soft crisp special-weapon reload click */
#define SFX_EMPTY 60                 /* dry click when weapon empty or overheated */
#define SFX_WALL_CRASH 61            /* alien flyer slamming into a raised barrier */
#define SFX_JINGLE_BRONZE 62         /* mission won: bronze medal fanfare */
#define SFX_JINGLE_SILVER 63         /* mission won: silver medal fanfare */
#define SFX_JINGLE_GOLD 64           /* mission won: gold medal fanfare */
#define SFX_JINGLE_LOST 65           /* mission lost sting */
#define SFX_JINGLE_UNLOCK 66         /* new jet or mission unlocked chime */
#define SFX_JINGLE_CHECKPOINT 67     /* mission phase checkpoint chime */
#define SFX_COUNT_321 68             /* race countdown beep (3, 2, 1) */
#define SFX_COUNT_GO 69              /* race countdown GO fanfare */
#define SFX_LAST_LAP 70              /* race final-lap chime */
#define SFX_FIRST_PLACE 71           /* race first-place victory fanfare */
#define SFX_COUNT 72

/* Play a one-shot sound effect at loudness 0..255 (0 is ignored). */
void audio_effect(int sound, int loud);

/* ---- War combat: weapons, missile lock/warning, engines, Doppler ------- */

/* Trigger a combat shot, hit, kill, or blast with distance and chain support.
 * `kind` is SFX_GUN_OURS..SFX_WALL_CRASH (or any SFX_*); `dist_m` is distance
 * in metres (0 = ours/point-blank; > 0 attenuates and softens blasts/guns,
 * >= 600 silent); `extra` is chain count 1..8 for SFX_KILL (rings an 8-step
 * ascending bell) or combo hint 0..8 for SFX_HIT_SHELL, else 0. */
void audio_shot(int kind, int dist_m, int extra);

/* Missile lock progress: 0 silent, 1..255 ticks accelerating as lock closes,
 * >= 256 steady clear locked-on tone. */
void audio_lock(int lock);

/* Incoming enemy missile warning behind us: 0 silent, 1..256 warning beep
 * accelerating urgently with nearness. */
void audio_warn(int warn);

/* Our jet engine flags for audio_engine(). */
#define ENG_RUNNING 1                /* engine running (0 = off / menu) */
#define ENG_BOOST 2                  /* afterburner: supersonic crack + roar */
#define ENG_BRAKE 4                  /* airbrake held: pneumatic drag hiss */
#define ENG_DIVE 8                   /* steep dive: high-rev turbine strain */
#define ENG_ROLL 16                  /* barrel roll in progress (triggers roll whoosh) */
#define ENG_LOW_HULL 32              /* last third of hull: slow cockpit alarm */
#define ENG_LANCE 64                 /* solar lance beam firing */
#define ENG_DRIFT 128                /* wing drift sparks in a race */

/* Eight player jet and racer engine profiles (0..7). */
#define PLANE_MARTIN 0               /* turbine interceptor */
#define PLANE_PEG 1                  /* pulse jet */
#define PLANE_PAPER 2                /* ion drive */
#define PLANE_NEEDLE 3               /* ramjet */
#define PLANE_HORNET 4               /* plasma twin */
#define PLANE_KESTREL 5              /* sky-league racer */
#define PLANE_ANVIL 6                /* heavy fusion */
#define PLANE_SOVEREIGN 7            /* crystal core flagship */
#define PLANE_COUNT 8

/* Update our jet's engine. `plane` is 0..7 (PLANE_*); `speed` is cm/s
 * (5500 brake, 9000 cruise, 15500 boost); `throttle` is 0..255; `flags` is
 * ENG_*. Passing flags == 0 turns the engine off cleanly. */
void audio_engine(int plane, int speed, int throttle, int flags);

/* Other aircraft engine characters for audio_other() (4 nearest slots). */
#define OTHER_NONE 0                 /* slot inactive */
#define OTHER_BIPLANE 1              /* Thornling fighter or ace */
#define OTHER_DART 2                 /* fast Needle interceptor */
#define OTHER_BOMBER 3               /* heavy Bloom bomber */
#define OTHER_WASP 4                 /* wild Swarm Drone */
#define OTHER_AIRSHIP 5              /* deep slow Hive Ship */
#define OTHER_RACER 6                /* bright race rival turbine */
#define OTHER_COUNT 7
#define OTHER_SLOTS 4                /* track up to 4 nearest aircraft */

/* Update one of the 4 nearest other aircraft (`slot` 0..3) with distance and
 * Doppler pitch shift. `kind` is OTHER_*; `speed` is cm/s; `dist_m` is
 * distance in metres (0..600); `approach` is closing speed in cm/s (> 0
 * approaching shifts pitch up, < 0 receding shifts pitch down); `pan` is
 * -128..+127. */
void audio_other(int slot, int kind, int speed, int dist_m, int approach, int pan);

/* ---- Radio voices (9 characters from data/voice.dat, tools/lines.py) --- */

#define AUDIO_LINES 1
#define VOICE_ANNOUNCER 8            /* ninth voice: race course announcer */

/* Look up (who, text) in /skyforge2/data/voice.dat by FNV-1a hash (\n as
 * space), play it through the radio filter with clicks at both ends, and
 * return how many 60 Hz beats it lasts (0 if no voice is packed for it yet,
 * so the caller shows text only). Interrupts any active radio line. */
int audio_line(int who, char* text);

#endif
