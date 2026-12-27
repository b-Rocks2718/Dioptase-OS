/* The Workings. A shunt releases the pump road, the boiler drains it,
 * and the last counterweight uncovers the stair under the turning floor.
 * Saved switches belong to their things. Only irreversible milestones and
 * the keeper's words use the mine's own save slots. */
#include "realm.h"
#include "minds.h"
#include "plat.h"

#define DRAINED 0
#define GATE_LOST 1
#define FINISHED 2
#define PUMP_TICKS 120
static int* mine;
static int pumping;
static int pool;
static int ram;
static int rail_run;
static int mask;
static int hearth;
static int face;
static int wheel;
static struct Node* dry;
static int reserved;

/* The region file is mapped read-only in every process. Only the game
 * asks about immersion. Give it a private copy of the same tree with
 * the water leaves opened. The next region_load replaces the pointer.
 * This mine has exactly one connected system of flooded cuts. */
static void dry_floor(void){
  int count = g_region.head->nnode;
  if (count > reserved){
    dry = plat_alloc(sizeof(struct Node) * count);
    if (!dry){
      /* Keep the underwater passage usable even on allocation failure. */
      plat_log("Workings cannot drain %d nodes, leaving the sluice open.\n", &count);
      piece_shift(pool, 0, 0, 0);
      tell_named("Spillway", 1);
      return;
    }
    reserved = count;
  }
  for (int i = 0; i < count; ++i){
    int* from = (int*)&g_region.nodes[i];
    int* to = (int*)&dry[i];
    for (int j = 0; j < (int)(sizeof(struct Node) / 4); ++j) to[j] = from[j];
    for (int j = 0; j < 2; ++j)
      if (dry[i].child[j] == -1 - LEAF_WATER) dry[i].child[j] = -1 - LEAF_OPEN;
  }
  g_region.nodes = dry;
  piece_show(pool, 0);
  tell_named("Spillway", 1);
}

/* Each newly exposed stretch of track lights the way to the next one. */
static void pressure(int k){
  char hot[10] = "pressure0";
  char cold[5] = "dry0";
  hot[8] += k;
  cold[3] += k;
  tell_named(hot, 1);
  tell_named(cold, 1);
  if (pumping) sound_at(SFX_LIFT_START, M(-28), M(-44), M(9), 185);
}

/* Loose bodies have their own slots, unrelated to their order among things. */
static int body_of(char* name){
  int t = thing_named(name);
  for (int i = 0; i < LOOSE_MAX; ++i) if (loose[i].kind && loose[i].thing == t) return i;
  return -1;
}

/* The thrown cart stays on the rails until the heavy switch, then
 * goes down with the wreck. Keep the passage clear on later visits. */
static void derail(void){
  if (ram < 0) return;
  struct Loose* l = &loose[ram];
  dust_burst(l->x, l->y, l->z + FIX_ONE, 0x268, 35, 5200);
  sound_at(SFX_CART, l->x, l->y, l->z, 255);
  thing_state(l->thing, 2);
  l->kind = 0;
  ram = -1;
  g_quake = 18;
}

/* Talk marks carry the line and listening radius, and remember whether
 * it was spoken. A greeting or a return visit gives the other two. */
#define LINES 3
#define SPEAK 265
static int words[3];
static int speaking;
static int left;
static int siding;
static struct Beast* friend_dog;
static struct Beast* keeper;

/* Each line fits below the crosshair at the HUD font's own width. */
static char* saying(int line){
  if (line == 1) return "You have his walk.";
  if (line == 2) return "It calls. We never answered.";
  return "I think that was wrong.";
}

/* Wait for a reply before the second line. Let the last one come
 * after the second has had time to be read. */
static void listen(void){
  if (left){
    --left;
    return;
  }
  if (!keeper || pl.zone != keeper->zone || (g_ticks & 7)) return;
  for (int i = 0; i < LINES; ++i){
    int number = words[i];
    if (number < 0 || items[number].state) continue;
    if (i == 1 && !keeper->p[0] && !mine[DRAINED]) return;
    struct Thing* t = thing_at(number);
    if (beast_far(keeper) > CM(t->p[1])) return;
    speaking = t->p[0];
    left = SPEAK;
    keeper->p[1] = 108;
    thing_state(number, 1);
    return;
  }
}

/* Save the rescue independently of the cart's temporary velocity. */
static void siding_tick(void){
  if (siding < 0 || !friend_dog || (st.flags & SAVED_DOG)) return;
  struct Loose* l = &loose[siding];
  if (fx_abs(l->y - items[l->thing].y) < CM(93)) return;
  st.flags |= SAVED_DOG;
  st.kind |= 1 << BEAST_GOODDOG;
  thing_state(l->thing, 2);
  thing_state(friend_dog->thing, 1);
  beast_mood(friend_dog, MOOD_LOOK);
  friend_dog->wait = 80;
  sound_at(SFX_GOODDOG_HOWL, l->x, l->y, l->z, 225);
  audio_moment(MOMENT_KIND, 0);
  save_write();
}

/* Copper junctions carry @, their two-digit sequence and the name
 * of the thing at the end of the run. Resolve once, including on load. */
static short socket[PIECES_MAX];
static short contact[PIECES_MAX];
static int sockets;
static int wash[3];
static int pendant[2];
static int grille;
static int echo;

/* Index each visible socket and both hanging lamps on region entry. */
static void trace_lines(void){
  sockets = 0;
  int count = fx_min(g_region.head->npiece, PIECES_MAX);
  for (int i = 0; i < count; ++i){
    char* name = region_name(g_region.pieces[i].name);
    if (name[0] != '@' || !name[1] || !name[2]) continue;
    int t = thing_named(name + 3);
    if (t < 0 || t >= THINGS_MAX) continue;
    socket[sockets] = i;
    contact[sockets++] = t;
  }
  char tap[6] = "wash0";
  for (int i = 0; i < 3; ++i){
    int k = region_light(tap);
    wash[i] = k < 0 ? -1 : g_region.lights[k].style;
    ++tap[4];
  }
  pendant[0] = region_piece("shuttle0");
  pendant[1] = region_piece("shuttle1");
  grille = thing_named("grille");
  echo = 0;
}

/* The real gate can be over sixty metres away. Carry the rattle down
 * the line, keeping its bearing but within the sound falloff distance. */
static void ring_chain(void){
  int dx = items[grille].x - pl.m.x;
  int dy = items[grille].y - pl.m.y;
  int d = fx_hypot(dx, dy);
  if (d > M(10)){
    int scale = fx_div(M(10), d);
    dx = FXMUL(dx, scale);
    dy = FXMUL(dy, scale);
  }
  sound_at(SFX_CHAIN, pl.m.x + dx, pl.m.y + dy, pl.m.z + M(1), 255);
}

/* Light ripples along the gallery while the sump is full. After
 * pumping, the pendants alone mark the open road on a return visit. */
static void signal_lamps(void){
  int up = grille >= 0 && items[grille].state == 1;
  if (echo && --echo == 0 && up) ring_chain();
  /* Leave the last teeth of the grate shivering against the stops.
   * Use the door's own travel distance so closing can take over again. */
  if (up && items[grille].level == 256){
    int rise = thing_at(grille)->p[4] * 256 / 100;
    if (rise){
      if (!mine[DRAINED]) rise += (fx_sin(g_ticks * 2683) >> 10);
      piece_shift(items[grille].piece, 0, 0, rise);
    }
  }
  for (int i = 0; i < 3; ++i){
    int k = 13 + (fx_sin(g_ticks * 610 - i * 15500) >> 13);
    if (wash[i] >= 0) g_style[wash[i]] = up && !mine[DRAINED] ? k : 0;
  }
  for (int i = 0; i < 2; ++i){
    int p = pendant[i];
    if (p < 0 || p >= PIECES_MAX) continue;
    g_piece[p].how = up ? PIECE_TIPPED : PIECE_AWAY;
    g_piece[p].yaw = 0;
    g_piece[p].tip = fx_sin(g_ticks * (435 + i * 54)) >> 2;
  }
}

/* Depth-tested rings let the rock occlude each run. A pulse travels
 * from the release toward the opened leaf, even after a reload. */
static void line_draw(struct Frame* f){
  for (int i = 0; i < sockets; ++i){
    struct Piece* p = &g_region.pieces[socket[i]];
    int x = FROM_UNITS(p->org[0]);
    int y = FROM_UNITS(p->org[1]);
    int z = FROM_UNITS(p->org[2]);
    if (fx_abs(x - pl.m.x) > M(26) || fx_abs(y - pl.m.y) > M(26)) continue;
    char* n = region_name(p->name);
    int order = (n[1] - '0') * 10 + n[2] - '0';
    int state = items[contact[i]].state;
    int on = state == 1 || state == 2;
    int pulse = on && ((g_ticks - order * 8) & 255) < 21;
    int colour = on ? 0x6F3 : 0x24F;
    glow_add(f, x, y, z, pulse ? 89 : 64, colour, GLOW_RING, 0);
    glow_add(f, x, y, z, pulse ? 57 : 32, colour, GLOW_ROUND, 0);
  }
  for (int i = 0; i < 2; ++i){
    int k = pendant[i];
    if (k < 0 || k >= PIECES_MAX || g_piece[k].how == PIECE_AWAY) continue;
    struct Piece* p = &g_region.pieces[k];
    int tip = g_piece[k].tip;
    int y = FROM_UNITS(p->org[1]) + BYDIR(CM(128), fx_sin(tip));
    int z = FROM_UNITS(p->org[2]) - BYDIR(CM(128), fx_cos(tip));
    glow_add(f, FROM_UNITS(p->org[0]), y, z, 244, 0x6F4, GLOW_ROUND, 0);
  }
}

/* Nobody should be able to come at the countersign from behind.
 * Once it has been answered, either return tunnel may be used. */
static void open_roads(void){
  piece_show(region_piece("northbar"), 0);
  piece_show(region_piece("westbar"), 0);
}

/* Restore each terminal state even if the save was made during its animation. */
void mine_begin(void){
  mine = region_own();
  trace_lines();
  keeper = beast_find(BEAST_LAMPLIGHTER);
  left = 0;
  for (int k = 0; k < LINES; ++k) words[k] = thing_of(THING_TALK, k + 1);
  siding = body_of("tip");
  friend_dog = beast_find(BEAST_GOODDOG);
  if (friend_dog && (st.flags & SAVED_DOG)){
    /* Let realm_enter put the returning friend beside the new bed. */
    friend_dog->kind = BEAST_NONE;
    friend_dog = NULL;
  }
  pool = region_piece("pool");
  mask = thing_named("Mouth");
  hearth = thing_at(thing_named("firebox"))->zone;
  face = thing_named("breath");
  tell_named("eyes", 0);
  ram = body_of("ram");
  wheel = body_of("toywheel");
  rail_run = pumping = 0;
  if (mine[DRAINED]){
    for (int k = 0; k < 4; ++k) pressure(k);
    dry_floor();
  }
  if (items[thing_named("Wreck")].state == 1) derail();
  if (mine[GATE_LOST]){
    piece_show(items[mask].piece, 0);
    open_roads();
  }
  signal_lamps();
  if (mine[FINISHED]) tell_named("table", 1);
  /* Partial logic inputs are not saved by THING_LOGIC. */
  int thaw = thing_named("thaw");
  if (!items[thaw].state)
    items[thaw].p[0] = (items[thing_named("frost")].state == 1) + (items[thing_named("steam")].state == 1);
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    if (b->thing >= 0 && items[b->thing].state == 2 &&
        (b->kind == BEAST_BIRD || b->kind == BEAST_DOG || b->kind == BEAST_PORRIDGE)){
      b->asleep = 0;
      beast_mood(b, MOOD_CALM);
    }
    if (!b->asleep) continue;
    if (b->kind == BEAST_BIGDOG){
      beast_anim(b, BIGDOG_ASLEEP, 12);
      if (mine[FINISHED]){
        b->m.x = b->px = M(-7);
        b->m.y = b->py = M(-6);
        beast_mood(b, MOOD_CALM);
      } else if (mine[GATE_LOST]){
        b->asleep = 0;
        b->p[5] = 1;
      }
    } else if (b->kind == BEAST_DOG) beast_anim(b, DOG_ASLEEP, 12);
    else if (b->kind == BEAST_SOLDIER) beast_anim(b, SOLDIER_OFF, 16);
  }
}

/* At the upper lip of the incline, an old position can already be
 * below the grade. A sweep beginning inside rock misses both faces of
 * the floor. There is no other storey under this end of the track.
 * Fit the feet to its 7-in-15 rise without losing horizontal motion. */
static void incline_footing(void){
  if (pl.m.x < CM(2950) || pl.m.x > CM(3250) ||
      pl.m.y < M(-21) || pl.m.y > M(-18)) return;
  int grade = (M(-6) - pl.m.y) * 7 / 15;
  if (pl.m.z >= grade - CM(8)) return;
  pl.m.z = grade;
  player_fit();
  pl.pz = pl.m.z;
  pl.m.vz = 0;
}

/* The westbound line runs downhill. Rolling friction alone would stop
 * the cart short. Keep a small grade until it reaches the switch. */
void mine_tick(void){
  incline_footing();
  signal_lamps();
  hum_at(HUM_WHEEL, M(-11), M(-29), M(9), 145);
  if (!mine[GATE_LOST] && fx_abs(pl.m.x) < M(16) && fx_abs(pl.m.y) < M(16)){
    int breath = 117 + (fx_sin(g_ticks * 330) >> 8);
    hum_at(HUM_SHAFT_WIND, 0, 0, M(2), breath);
    if (breath > 162 && !(g_ticks & 7))
      spark_new(-M(1), 0, CM(125), -540, 0, 1250, 50, 17, 0xBA7, SPARK_FLOAT);
  }
  listen();
  siding_tick();
  /* Match the onset to the last stroke even if the inscription changes. */
  if (!items[face].state && items[face].timer){
    struct Thing* t = thing_at(face);
    int age = items[face].timer - g_sign[t->p[0]].strokes * t->p[2];
    if (age >= 0 && age < 75)
      hum_at(HUM_SHAFT_WIND, items[face].x, pl.m.y + M(2), items[face].z, 235 - age * 2);
  }
  if (ram >= 0){
    struct Loose* l = &loose[ram];
    if (l->thrown && l->vx < -3000) rail_run = 1;
    if (l->vx >= 0 || l->frozen) rail_run = 0;
    if (rail_run && l->x > M(11)) l->vx = fx_max(l->vx - 380, -16500);
  }
  if (!mine[DRAINED]){
    hum_at(HUM_WATER, M(-32), M(-25), M(8), 142);
  } else if (pumping){
    if (pumping % 30 == 0) pressure(4 - pumping / 30);
    --pumping;
    piece_shift(pool, 0, 0, -420 * (PUMP_TICKS - pumping) / PUMP_TICKS);
    hum_at(HUM_WHEEL, M(-28), M(-39), M(9), 220);
    if (!pumping) dry_floor();
  }
  if (mine[GATE_LOST] && items[mask].level == 256) piece_show(items[mask].piece, 0);
}

/* The sockets reflect switch state immediately, even while the physical
 * leaf travels, the coals catch or the water recedes. */
void mine_draw(struct Frame* f){
  line_draw(f);
  if (left && keeper && pl.zone == keeper->zone){
    char* text = saying(speaking);
    int fade = fx_max(0, 16 - fx_min(left, SPEAK - left) / 2);
    /* The hint icons start on row 186. Keep a full line above them. */
    hud_text(f, (VIEW_W - hud_width(text)) / 2, 167, text, fade);
  }
  if (mine[DRAINED] && pl.zone == hearth)
    glow_add(f, CM(-2750), M(-44), CM(1040), 95, 0x16F, GLOW_ROUND, 0);
}

/* Catch a PUSH aimed at the carried rim from the side. A held body has
 * no collision of its own, so the impact can be just behind it. */
int mine_sign(int sign, int x, int y, int z){
  if (sign == SIGN_PUSH && wheel >= 0 && loose[wheel].held){
    struct Loose* l = &loose[wheel];
    struct Beast* b = &beasts[l->held - 1];
    if (b->kind == BEAST_BIGDOG && fx_hypot3(x - l->x, y - l->y, z - l->z - CM(64)) < M(2))
      return bigdog_answers(b, sign, BY_PLAYER);
  }
  return 0;
}

/* Latch the result, not the temporary light or the lever position. */
void mine_signal(int name, int on){
  if (named(name, "gust")) tell_named("eyes", on && !items[face].state);
  if (!on) return;
  if (named(name, "grille")){
    derail();
    echo = 52;
  }
  if (named(name, "drain") && !mine[DRAINED]){
    mine[DRAINED] = 1;
    pumping = PUMP_TICKS;
    g_quake = 26;
    audio_layers(3);
  }
  if (named(name, "play")){
    mine[GATE_LOST] = 1;
    open_roads();
    tell_named("eyes", 0);
    struct Beast* b = beast_find(BEAST_BIGDOG);
    if (b) b->p[5] = 1;
    tell_named("great", 1);
    sound_at(SFX_BIGDOG_BARK, M(-40), M(32), 0, 240);
  }
  if (named(name, "below") && !mine[FINISHED]){
    mine[FINISHED] = 1;
    tell_named("table", 1);
    tell_named("crown", 0);
    if (wheel >= 0) loose[wheel].held = 0;
    audio_music(MUSIC_WORKINGS);
    audio_layers(3);
  }
}

/* Wait for the gate and table latches before saving the outcome. */
void mine_beast(struct Beast* b, int what){
  if (what == BEAST_CALMED && b->thing >= 0 &&
      (b->kind == BEAST_BIRD || b->kind == BEAST_DOG || b->kind == BEAST_PORRIDGE))
    thing_state(b->thing, 2);
  if (b->kind == BEAST_BIGDOG && (what == BEAST_CALMED || what == BEAST_DIED)){
    sound_at(SFX_BIGDOG_END, b->m.x, b->m.y, b->m.z, 255);
    g_quake = 22;
    save_write();
  }
}
