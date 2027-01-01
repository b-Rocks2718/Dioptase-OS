/* Trying out fights on the development machine (play.c includes this).
 *
 *   arena [BLOCK [WALLS]]   a round place high in the air, 40 across, of a block; the player in
 *                           its middle; with walls three high if that is 1
 *   land N                  to the nearest land of a kind (BIOME_*)
 *   most N                  the player has so many points of health
 *   days N                  so many days have gone by
 *   meet SECONDS            the test player walks about: whom it has met
 *   know                    everything is known of all creatures
 *   pool DEEP               it is full of water, so deep; the player in the middle of it
 *   torches                 a ring of them, eight blocks from the middle
 *   foes KIND N FAR [TURN]  that many of a kind (by name or number) so many blocks ahead, or
 *                           so many degrees beside that
 *   night ITEM COAT [DAY]   the test player spends a night in the open, or if it is dark there at
 *                           any time a while under the ground: who has come, what has hit it
 *   alone 0|1               1: nobody comes by themselves
 *   level N                 0 calm, 1 normal, 2 hard
 *   foetell                 where they are and what they do
 *   player REACT HEED ERR   how good the test player is: it sees everything so many ticks late,
 *                           heeds so many of 100 signs, and is off by up to so many ticks
 *   stay 0|1                it does not leave its place
 *   walk_on 0|1             it walks about while nobody is there
 *   say 0|1                 tell what hits it in a duel
 *   fight SECONDS           the test player fights whoever is there
 *   duel KIND N ITEM ROUNDS [COAT]   that many fights against N of a kind with a weapon
 *                           (number of an item, 0: bare hands), on the arena: how often it wins,
 *                           how much health that costs, how long it takes, what has hit it */
static char* foe_names[MOB_KINDS] = {"none", "gloomling", "clodder", "skitter", "thornback", "puffcap", "nightwing", "spindle", "gnawer", "still", "lanternjaw", "furrow", "shardback", "icehorn", "bogmaw", "hound", "slagger", "mother", "wisp", "choir", "hooksail", "echo", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
  "grazer", "strider", "mossback", "deer", "bird", "fish"};

static int foe_kind(const char* name){
  if (name[0] >= '0' && name[0] <= '9') return atoi(name);
  for (int i = 0; i < MOB_KINDS; ++i) if (foe_names[i] && !strcmp(name, foe_names[i])) return i;
  return 0;
}

#define ARENA_Y 100
static int arena_X;                  /* its middle, in the world: the window moves */
static int arena_Z;
static void to_arena(int yaw){ player_place(((arena_X - win_x) << 16) + 32768, ARENA_Y << 16, ((arena_Z - win_z) << 16) + 32768, yaw); }
static void arena(int type, int walls){
  int cx = WORLD_W / 2;
  int cz = WORLD_W / 2;
  arena_X = win_x + cx;
  arena_Z = win_z + cz;
  edit_begin();
  for (int z = -22; z <= 22; ++z) for (int x = -22; x <= 22; ++x){
    int far = x * x + z * z;
    if (far > 22 * 22) continue;
    for (int y = 0; y < 16; ++y) if (world_get(cx + x, ARENA_Y + y, cz + z) != BLOCK_AIR) set_block(cx + x, ARENA_Y + y, cz + z, BLOCK_AIR);
    set_block(cx + x, ARENA_Y - 2, cz + z, BLOCK_STONE);               /* under sand, which would trickle away */
    set_block(cx + x, ARENA_Y - 1, cz + z, type);
    if (walls && far > 20 * 20) for (int y = 0; y < 4; ++y) set_block(cx + x, ARENA_Y + y, cz + z, type);
  }
  edit_end();
  to_arena(0);
}

static int arena_deep;               /* blocks of water over its floor */
static void pool(int deep){
  int cx = arena_X - win_x;
  int cz = arena_Z - win_z;
  arena_deep = deep;
  edit_begin();
  for (int z = -20; z <= 20; ++z) for (int x = -20; x <= 20; ++x) if (x * x + z * z <= 400)
    for (int y = 0; y < deep; ++y) if (world_get(cx + x, ARENA_Y + y, cz + z) == BLOCK_AIR) set_block(cx + x, ARENA_Y + y, cz + z, BLOCK_WATER);
  edit_end();
}
static void torches(void){
  for (int i = 0; i < 8; ++i) set_block(arena_X - win_x + (fx_cos(i * 512) * 8 >> 16), ARENA_Y, arena_Z - win_z + (fx_sin(i * 512) * 8 >> 16), BLOCK_TORCH);
}

static void foes(int kind, int n, double far, double turn){
  for (int i = 0; i < (n > 1 ? n : 1); ++i){
    int a = ((pl.yaw >> 4) + (int)(turn * 4096 / 360) + (i - n / 2) * 170) & ANGLE_MASK;
    int x = pl.x + (int)(fx_cos(a) * far);
    int z = pl.z + (int)(fx_sin(a) * far);
    int y = pl.y;
    while (kind != MOB_LANTERNJAW && body_fits(x, y - 4096, z, 20000, 60000) && y > 4 << 16) y -= 4096;
    if (kind == MOB_BOGMAW) y = pl.y;
    int at = mob_new(kind, x, y, z);
    if (at >= 0) mobs[at].yaw = (a + 2048) & ANGLE_MASK;
  }
}

static int bot_command(const char* word, const char* arg, double* v, char* rest);
/* To the middle of the nearest land of a kind (BIOME_*). */
static void to_land(int biome){
  int realm = biome >= BIOME_EDGE ? SB_EDGE : biome >= BIOME_GLOW_FOREST ? SB_HOLLOW : SB_SURFACE;
  if (realm != win_realm){
    sand_travel(realm, win_x + (pl.x >> 16), 0, win_z + (pl.z >> 16));
    for (int i = 0; i < 60; ++i) tick(0, 0, 0);
  }
  int X = win_x + (pl.x >> 16);
  int Z = win_z + (pl.z >> 16);
  for (int r = 0; r < 12000; r += 60) for (int k = 0; k < 24; ++k){
    int x = X + (int)(fx_cos(k * 170) / 65536.0 * r);
    int z = Z + (int)(fx_sin(k * 170) / 65536.0 * r);
    if (terra_biome(x, z) != biome || terra_biome(x + 40, z) != biome || terra_biome(x - 40, z) != biome || terra_biome(x, z + 40) != biome || terra_biome(x, z - 40) != biome) continue;
    sand_travel(win_realm, x, 0, z);
    for (int i = 0; i < 60; ++i) tick(0, 0, 0);
    return;
  }
  printf("no land %d\n", biome);
}

static int fight_command(const char* word, const char* arg, double* v, double after, char* rest){
  if (!strcmp(word, "arena")){
    arena(arg[0] ? block_number(arg) : BLOCK_STONE, after > 0);
    return 1;
  }
  if (!strcmp(word, "land")){
    to_land((int)v[0]);
    return 1;
  }
  if (!strcmp(word, "know")){
    for (int i = 0; i < 24; ++i) sb.beings[i] = 127;
    for (int i = 0; i < 8; ++i) sb.beings_more[i] = 127;
    return 1;
  }
  if (!strcmp(word, "pool")){
    pool((int)v[0]);
    return 1;
  }
  if (!strcmp(word, "torches")){
    torches();
    return 1;
  }
  if (!strcmp(word, "foes")){
    double n = 1;
    double far = 6;
    double turn = 0;
    while (*rest == ' ') ++rest;
    while (*rest && *rest != ' ') ++rest;
    n = strtod(rest, &rest);
    far = strtod(rest, &rest);
    turn = strtod(rest, &rest);
    foes(foe_kind(arg), (int)n, far > 0 ? far : 6, turn);
    return 1;
  }
  if (!strcmp(word, "alone")){
    mob_alone = (int)v[0];
    return 1;
  }
  if (!strcmp(word, "level")){
    sb.level = (int)v[0];
    return 1;
  }
  if (bot_command(word, arg, v, rest)) return 1;
  if (!strcmp(word, "foetell")){
    for (int i = 0; i < MOBS; ++i){
      struct Mob* m = &mobs[i];
      if (m->kind) printf("%s %d: %.1f %.1f %.1f state %d for %d, life %d, %.1f away%s\n", foe_names[m->kind] ? foe_names[m->kind] : "?", i, m->x / 65536.0, m->y / 65536.0, m->z / 65536.0, m->state, m->time, m->life, mob_far(m) / 65536.0, m->hunts ? ", hunts" : "");
    }
    printf("health %d\n", sb.health);
    return 1;
  }
  return 0;
}

/* ---- the test player ----
 *
 * It knows only what is to be seen, and that late: a picture of all creatures is kept for every
 * tick, and it decides by the one from REACT ticks ago. It turns no faster than a hand does.
 * What it has learned about a kind is how long its sign lasts and what helps against its blow. */
struct Sight {
  int kind[MOBS];
  int state[MOBS];
  int time[MOBS];
  int sign[MOBS];
  int x[MOBS];
  int y[MOBS];
  int z[MOBS];
  int vx[MOBS];
  int vy[MOBS];
  int vz[MOBS];
  int turn[MOBS];                    /* which way the lines run that announce something */
  int ring;                          /* a ring of the choir, how far it is, and whether it is high */
  int high;
  int shot;                          /* something comes flying; where, and how fast */
  int at[6];
};
#define SIGHTS 64
static struct Sight sights[SIGHTS];
static int sight_count;
static int bot_react = 15;
static int bot_heed = 90;
static int bot_error = 4;
static int bot_target = -1;
static int bot_heeds[MOBS];          /* 1 it answers this sign, 0 it has missed it */
static int bot_sign_seen[MOBS];      /* the tick its sign began, as the bot has seen it */
static int bot_off[MOBS];
static int bot_down[MOBS];
static int bot_stays;                /* 1: it does not leave its place */
static int bot_walks;                /* 1: it walks about while nobody is there */
static int bot_say;                  /* 1: tell what hits it */
static int bot_waver;                /* its hand is off by so much, for a while */
static int bot_dodge_at;             /* the tick of its next dodge, or 0 */
static int bot_dodge_keys;
static int bot_press;
static unsigned bot_seed = 5;
static int bot_random(int n){ return n > 0 ? fx_random(&bot_seed, n) : 0; }

static void look_round(void){
  struct Sight* s = &sights[sight_count % SIGHTS];
  sight_count += 1;
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    s->kind[i] = m->state == MS_DIES || (mob_hidden(m) && m->state != MS_SIGN) ? 0 : m->kind;
    /* Whom one does not see one does not fight. */
    if (m->kind && !m->hunts && !mob_clear_line(pl.x, pl.y + pl.eye, pl.z, m->x, m->y + mob_kinds[m->kind].height / 2, m->z)) s->kind[i] = 0;
    s->state[i] = m->state;
    s->time[i] = m->time;
    s->sign[i] = m->sign;
    s->x[i] = m->x;
    s->y[i] = m->y + mob_kinds[m->kind].height / 2;
    s->z[i] = m->z;
    s->vx[i] = m->vx;
    s->vy[i] = m->vy;
    s->vz[i] = m->vz;
    s->turn[i] = m->kind == MOB_SHARDBACK ? m->yaw + m->b : m->kind == MOB_WISP_MOTHER ? m->b : m->goal_x;
  }
  s->ring = choir_ring(&s->high);
  s->shot = shot_coming(s->at);
}

/* How far a weapon reaches from the player's middle, in blocks. */
static double bot_reach(void){
  int kind = pack_hand()->count ? item_info(pack_hand()->item)->kind : 0;
  return kind == KIND_SPEAR ? 4.4 : kind == KIND_HAMMER ? 2.9 : kind == KIND_SWORD ? 3.0 : 2.3;
}

/* The keys that lead along an angle of the world. */
static int keys_along(int a){
  int off = (a - (pl.yaw >> 4)) & ANGLE_MASK;
  int k = 0;
  if (off < 768 || off > 4096 - 768) k |= IN_FORWARD;
  if (off > 256 && off < 1792) k |= IN_RIGHT;
  if (off > 1280 && off < 2816) k |= IN_BACK;
  if (off > 2304 && off < 3840) k |= IN_LEFT;
  return k;
}

/* What helps against those of one land each, when it has seen the sign. */
static int answers(struct Sight* s, int near, int keys){
  int kind = s->kind[near];
  int state = s->state[near];
  int walk = ~(IN_FORWARD | IN_BACK | IN_LEFT | IN_RIGHT | IN_RUN);
  int back = fx_atan2((pl.z - s->z[near]) >> 4, (pl.x - s->x[near]) >> 4) & ANGLE_MASK;       /* away from it */
  double far = fx_near_hypot(s->x[near] - pl.x, s->z[near] - pl.z) / 65536.0;
  if (!bot_heeds[near]) return keys;
  int left = s->sign[near] - s->time[near] - bot_react;
  if (kind == MOB_LANTERNJAW && (state == MS_SIGN || state == MS_BLOW)) return (keys & walk & ~IN_DIG) | (state == MS_BLOW && far < 2.6 ? IN_DIG : 0) | bot_dodge_keys;
  if (kind == MOB_FURROW && state == MS_SIGN) return (keys & walk & ~IN_DIG) | keys_along(far < 0.3 ? 0 : back) | (far > 2.4 ? 0 : IN_RUN);
  if (kind == MOB_SLAGGER && state == 8 && far < 5.2) return (keys & walk) | keys_along(back) | IN_RUN;
  if (kind == MOB_SLAGGER && state == MS_SIGN && left < 26) return (keys & walk) | keys_along(back + 900) | IN_RUN;
  if (kind == MOB_ECHO){
    /* Out of the wedge before it, to the side; and never where one has stood for long. */
    int off = ((back - (mobs[near].yaw & ANGLE_MASK) + 2048) & ANGLE_MASK) - 2048;
    if (state == MS_SIGN && far < 3.6 && fx_abs(off) < 800) return (keys & walk) | keys_along(back + (off > 0 ? 1024 : -1024)) | (left < 14 && left > 8 ? IN_DOWN : 0);
    if (state == MS_HUNT && far < 0.8) return (keys & walk) | keys_along(back + 700);
  }
  if (kind == MOB_BOGMAW){
    if (state == MS_SIGN && far < 3) return (keys & walk) | keys_along(back);
    if (state == 9 && left < 16) return (keys & walk) | keys_along(back + 1024);
  }
  /* Eight lines, or three: into the gap that is nearest. */
  int lines = kind == MOB_SHARDBACK && (state == MS_SIGN || state == MS_BLOW) ? 512 : kind == MOB_ICEHORN && state == 9 ? 330 : 0;
  if (lines){
    int rel = (((back - s->turn[near] + lines * 8) % lines) + lines) % lines;
    if (lines == 330 && fx_abs(((back - s->turn[near] + 2048) & ANGLE_MASK) - 2048) > 640) return keys;
    int off = rel - lines / 2;
    keys &= walk;
    if (fx_abs(off) * far > lines * 0.35) keys |= keys_along(off > 0 ? back - 1024 : back + 1024);
  }
  return keys;
}

static void bot_tick(void){
  look_round();
  int keys = 0;
  if (sight_count <= bot_react + 1){
    tick(0, 0, 0);
    return;
  }
  struct Sight* s = &sights[(sight_count - 1 - bot_react) % SIGHTS];
  /* Whom: the nearest, but it does not change its mind all the time. */
  double best = 1e9;
  int near = -1;
  for (int i = 0; i < MOBS; ++i){
    if (!s->kind[i] || (mob_kinds[s->kind[i]].flags & MF_PEACE)) continue;
    double far = fx_near_hypot(s->x[i] - pl.x, s->z[i] - pl.z) / 65536.0 - (i == bot_target ? 1.0 : 0);
    if (s->state[i] == MS_SIGN || s->state[i] == MS_BLOW) far -= 1.5;
    if (s->kind[i] == MOB_CHOIR && s->state[i] == MS_OPEN) far -= 14;                  /* the one that shines */
    if (s->kind[i] == MOB_WISP_MOTHER && s->state[i] != MS_OPEN) far += 2;
    if (far < best){
      best = far;
      near = i;
    }
    /* A sign begins. */
    int own = ((s->kind[i] == MOB_ICEHORN || s->kind[i] == MOB_BOGMAW) && s->state[i] == 9) || (s->kind[i] == MOB_SLAGGER && s->state[i] == 8);      /* the rows of ice, the tongue */
    if ((s->state[i] == MS_SIGN || own) && s->time[i] <= 2 && sight_count - bot_sign_seen[i] > 20){
      bot_sign_seen[i] = sight_count;
      bot_heeds[i] = bot_random(100) < bot_heed;
      bot_off[i] = bot_random(bot_error * 2 + 1) - bot_error;
      bot_down[i] = s->sign[i] - s->time[i] - bot_react + 6 + bot_off[i];
      if (bot_heeds[i] && !own && s->kind[i] != MOB_NIGHTWING && s->kind[i] != MOB_SPINDLE && s->kind[i] != MOB_CLODDER && s->kind[i] != MOB_SHARDBACK && s->kind[i] != MOB_FURROW && s->kind[i] != MOB_BOGMAW && s->kind[i] != MOB_LANTERNJAW && s->kind[i] != MOB_HOOKSAIL && s->kind[i] != MOB_ECHO){
        /* It dodges to the side at about the time the blow comes. */
        int wait = s->sign[i] - s->time[i] - bot_react + 2 + bot_off[i];
        /* One after the other: the first that comes counts. */
        if (!bot_dodge_at || bot_dodge_at > sight_count + wait) bot_dodge_at = sight_count + (wait > 1 ? wait : 1);
        bot_dodge_keys = bot_random(2) ? IN_LEFT : IN_RIGHT;
      }
    }
  }
  bot_target = near;
  if (near < 0 || best > 18){
    /* Nobody there: it walks about, and turns where it can not go on. */
    static int was_x;
    static int was_z;
    static int turning;
    if (bot_walks && sight_count % 30 == 0){
      if (fx_near_hypot(pl.x - was_x, pl.z - was_z) < 40000) turning = 20 + bot_random(30);
      was_x = pl.x;
      was_z = pl.z;
    }
    if (turning > 0) turning -= 1;
    tick(!bot_walks ? 0 : IN_FORWARD | (sight_count % 40 < 4 || pl.wet ? IN_JUMP : 0), turning ? 900 : bot_walks ? bot_random(161) - 80 : 0, fx_clamp(-pl.pitch / 8, -300, 300));
    return;
  }
  /* What is fast it follows with its eyes, ahead of what it sees. */
  int fast = fx_near_hypot(s->vx[near], s->vz[near]) > 9000;
  double ahead = fast ? bot_react + 6 : bot_react / 2.0;
  double dx = s->x[near] + s->vx[near] * ahead - pl.x;
  double dz = s->z[near] + s->vz[near] * ahead - pl.z;
  double dy = s->y[near] + (fast ? s->vy[near] * ahead : 0) - pl.y - pl.eye;
  double far = fx_near_hypot((int)dx, (int)dz) / 65536.0;
  int yaw = fx_atan2((int)dz >> 4, (int)dx >> 4) << 4;
  int up = fx_atan2((int)dy >> 4, (int)(far * 4096));
  /* The hand of somebody less skilled is not where it should be. */
  if (sight_count % 24 == 0) bot_waver = bot_random(bot_error * 1000 + 1) - bot_error * 500;
  int off = wrap(yaw + bot_waver - pl.yaw);
  int off_up = ((up > 2048 ? up - 4096 : up) << 4) - pl.pitch;
  double reach = bot_reach() + mob_kinds[s->kind[near]].half / 65536.0;
  int signs = s->state[near] == MS_SIGN;
  int soon = signs && s->sign[near] - s->time[near] - bot_react < 14;
  if (bot_dodge_at && sight_count >= bot_dodge_at){
    keys |= bot_dodge_keys | IN_DOWN;
    if (sight_count > bot_dodge_at + 1) bot_dodge_at = 0;
  } else if (bot_dodge_at && sight_count >= bot_dodge_at - 2) keys |= bot_dodge_keys;
  else if (far > reach - 0.4) keys |= IN_FORWARD | (far > 7 ? IN_RUN : 0);
  else if (far < 1.3) keys |= IN_BACK;
  /* It strikes when somebody is within reach, and not into a blow that it has seen coming. */
  if (bot_press > 0) bot_press -= 1;
  if (far < reach && !(s->kind[near] == MOB_GNAWER && signs) && fx_abs(off) < 5000 && !(soon && bot_heeds[near]) && !bot_press){
    keys |= IN_DIG;
    bot_press = 9 + bot_random(4 + bot_error * 3);
  }
  /* Up in the air it is waited for. */
  if ((s->kind[near] == MOB_NIGHTWING || (s->kind[near] == MOB_HOOKSAIL && s->state[near] != 8)) && s->state[near] != MS_OPEN && s->state[near] != MS_REEL) keys &= ~(IN_FORWARD | IN_RUN | IN_BACK);
  /* Something comes flying: look there and strike it back in time. */
  if (s->shot >= 0 && bot_heed > 50){
    double sx = s->at[0] + s->at[3] * (bot_react + 6.0) - pl.x;
    double sz = s->at[2] + s->at[5] * (bot_react + 6.0) - pl.z;
    double sfar = fx_near_hypot((int)sx, (int)sz) / 65536.0;
    if (sfar < 3.4 && !bot_press){
      keys |= IN_DIG;
      bot_press = 14;
    }
  }
  if (s->kind[near] == MOB_THORNBACK && s->state[near] != MS_OPEN && s->state[near] != MS_REEL && item_info(pack_hand()->item)->kind != KIND_HAMMER){
    /* It leads it to the wall: stands before that, looks at the beast, and goes aside late. */
    keys = 0;
    double mx = pl.x / 65536.0 - (arena_X - win_x);
    double mz = pl.z / 65536.0 - (arena_Z - win_z);
    double from = fx_near_hypot((int)(mx * 65536), (int)(mz * 65536)) / 65536.0;
    double c = fx_cos(pl.yaw >> 4) / 65536.0;
    double sn = fx_sin(pl.yaw >> 4) / 65536.0;
    if (from < 16 && s->state[near] != MS_BLOW){
      /* Outwards, as the keys can say it. */
      double ox = from > 1 ? mx : 1;
      double oz = from > 1 ? mz : 0;
      double front = ox * c + oz * sn;
      double right = oz * c - ox * sn;
      double least = (fx_abs((int)(front * 65536)) + fx_abs((int)(right * 65536))) / 65536.0 * 0.3;
      if (front > least) keys |= IN_FORWARD;
      if (front < -least) keys |= IN_BACK;
      if (right > least) keys |= IN_RIGHT;
      if (right < -least) keys |= IN_LEFT;
    }
    if (s->state[near] == MS_BLOW && bot_heeds[near] && far < 5.5){
      keys |= bot_dodge_keys;
      if (sight_count % 3 == 0) keys |= IN_DOWN;
    }
    bot_dodge_at = 0;
  }
  /* While somebody leaps or darts it also walks sideways, for a dodge does not come as often. */
  for (int i = 0; i < MOBS; ++i) if ((s->kind[i] == MOB_SKITTER || s->kind[i] == MOB_GLOOMLING || s->kind[i] == MOB_PUFFCAP) && bot_heeds[i] &&
      ((s->state[i] == MS_SIGN && s->sign[i] - s->time[i] < bot_react + 14) || s->state[i] == MS_BLOW)){
    if (!(keys & (IN_LEFT | IN_RIGHT))) keys |= bot_dodge_keys;
    keys &= ~IN_FORWARD;
  }
  /* From a clodder's arms it steps back, and over the ring it jumps: when that will come it
   * knows from the sign. */
  if (s->kind[near] == MOB_CLODDER && bot_heeds[near]){
    double to = fx_near_hypot(s->x[near] - pl.x, s->z[near] - pl.z) / 65536.0;
    int down = bot_sign_seen[near] + bot_down[near];                   /* when the arms are down */
    double ring = (sight_count - down) * 9600 / 65536.0;
    if (s->state[near] == MS_SIGN && sight_count < down) keys = (keys & ~IN_FORWARD) | (to < 4.5 ? IN_BACK : 0);
    if (sight_count >= down - 2 && ring < to + 0.5){
      keys &= ~IN_FORWARD;
      if (to - ring < 1.3 && pl.ground) keys |= IN_JUMP;
    }
  }
  keys = answers(s, near, keys);
  /* Rings: that of the mother, and those of the choir, wherever they come from. How well one hears
   * them is a matter of heeding, too. */
  static int ring_heeds;
  static int ring_was;
  for (int i = 0; i < MOBS; ++i){
    int ring = s->kind[i] == MOB_WISP_MOTHER ? s->turn[i] : s->kind[i] == MOB_CHOIR && s->state[i] == MS_OPEN ? s->ring : 0;
    if (!ring) continue;
    if (ring < ring_was || !ring_was) ring_heeds = bot_random(100) < bot_heed;
    ring_was = ring;
    if (!ring_heeds) continue;
    double to = (fx_near_hypot(s->x[i] - pl.x, s->z[i] - pl.z) - ring) / 65536.0 - bot_react * 0.135;
    int high = s->kind[i] == MOB_CHOIR && s->high;
    if (high && to < 2.4 && to > -1.0) keys = (keys & ~IN_JUMP) | IN_DOWN;
    if (!high && to < 1.4 && to > -0.4 && pl.ground) keys |= IN_JUMP;
  }
  if (pl.wet && s->kind[near] == MOB_LANTERNJAW){
    int up = s->y[near] - pl.y - 60000;
    keys &= ~(IN_JUMP | IN_DOWN);
    if (up > 30000) keys |= IN_JUMP;
    if (up < -30000) keys |= IN_DOWN;
  } else if (pl.wet) keys |= IN_JUMP;
  if (bot_stays) keys &= ~(IN_FORWARD | IN_BACK | IN_LEFT | IN_RIGHT | IN_DOWN);
  tick(keys, fx_clamp(off / 3, -1100, 1100), fx_clamp(off_up / 4, -700, 700));
}

static void bot_fresh(void){
  sight_count = 0;
  bot_target = -1;
  bot_dodge_at = 0;
  bot_press = 0;
  for (int i = 0; i < MOBS; ++i) bot_sign_seen[i] = -1000;
}

static int foes_left(void){
  int n = 0;
  for (int i = 0; i < MOBS; ++i) n += mobs[i].kind && !(mob_kinds[mobs[i].kind].flags & MF_PEACE);
  return n;
}

static void duel(int kind, int n, int item, int rounds, int coat){
  int won = 0;
  int cost = 0;
  int time = 0;
  int struck = 0;
  int left_health = sb.most;
  sb.mode = SB_SURVIVAL;
  int walked = bot_walks;
  for (int r = 0; r < rounds; ++r){
    mob_clear();
    for (int i = 0; i < PACK; ++i) sb.pack[i].count = 0;
    if (item) pack_add(item, 1);
    sb.slot = 0;
    sb.worn[WORN_COAT].item = (short)coat;
    sb.worn[WORN_COAT].count = coat > 0;
    sb.health = left_health;
    pl.lost = 0;
    pl.safe = 0;
    to_arena(bot_random(65536));
    if (kind == MOB_LANTERNJAW) pl.y += arena_deep << 15;
    sb.hearts = kind == MOB_LANTERNJAW ? 1 << HEART_BLUE : 0;
    bot_walks = kind == MOB_FURROW;
    foes(kind, n, 8, bot_random(120) - 60);
    bot_fresh();
    int t = 0;
    int before = sb.health;
    while (t < 60 * 90 && !pl.lost && foes_left()){
      bot_tick();
      t += 1;
      if (sb.health < before) struck += 1;
      if (bot_say && (pl.y < (ARENA_Y - 1) << 16 || pl.y > (ARENA_Y + 14) << 16)){
        printf("  round %d tick %d: out of the arena at %.1f %.1f %.1f (middle %d %d)\n", r, t, pl.x / 65536.0, pl.y / 65536.0, pl.z / 65536.0, arena_X - win_x, arena_Z - win_z);
        break;
      }
      if (sb.health < before && bot_say) for (int i = 0; i < MOBS; ++i)
        if (mobs[i].kind && mob_far(&mobs[i]) < 9 << 16 && !(mobs[i].kind == MOB_CHOIR && mobs[i].state != MS_OPEN)) printf("  round %d tick %d: -%d; %s state %d for %d, %.1f away, ring %.1f, dodge %d, ground %d\n", r, t, before - sb.health, foe_names[mobs[i].kind], mobs[i].state, mobs[i].time, mob_far(&mobs[i]) / 65536.0, mobs[i].kind == MOB_CHOIR ? choir_ring(&(int){0}) / 65536.0 : mobs[i].b / 65536.0, fight_dodges(), pl.ground);
      before = sb.health;
    }
    if (!pl.lost && !foes_left()){
      won += 1;
      cost += left_health - sb.health;
      time += t;
    }
    pl.lost = 0;
    sb.health = left_health;
  }
  bot_walks = walked;
  printf("%d %s, item %d coat %d, react %d heed %d err %d: won %d of %d, cost %.1f of %d, %.1f s, struck %.1f times a fight\n", n, foe_names[kind], item, coat, bot_react, bot_heed, bot_error,
    won, rounds, won ? cost / (double)won : 0, left_health, won ? time / 60.0 / won : 0, struck / (double)rounds);
  mob_clear();
}

/* A night on the land as it is. It sleeps nowhere and lights nothing. */
static void night(int item, int coat, int day){
  int met[MOB_KINDS] = {0};
  int known[MOBS] = {0};
  int struck = 0;
  int lost = 0;
  int most = 0;
  int deaths = 0;
  for (int i = 0; i < PACK; ++i) sb.pack[i].count = 0;
  pack_add(item, 1);
  pack_add(BLOCK_DIRT, 40);
  sb.slot = 0;
  sb.worn[WORN_COAT].item = (short)coat;
  sb.worn[WORN_COAT].count = coat > 0;
  sb.day = day;
  sky_hour(30500);
  bot_fresh();
  bot_walks = 1;
  int beaten = sb.count[COUNT_BEATEN];
  int t = 0;
  int by[MOB_KINDS] = {0};
  int after[MOBS] = {0};             /* how long each has hunted without a pause */
  int longest = 0;
  int longest_kind = 0;
  while (sb.time > 30000 && sb.time < 42400){
    int before = sb.health;
    bot_tick();
    t += 1;
    int n = 0;
    int near = 0;
    double least = 1e9;
    for (int i = 0; i < MOBS; ++i){
      if (mobs[i].kind && !known[i]) met[mobs[i].kind] += 1;
      known[i] = mobs[i].kind;
      if (!mobs[i].kind) continue;
      n += mobs[i].hunts;
      after[i] = mobs[i].hunts ? after[i] + 1 : 0;
      if (after[i] > longest) longest = after[i], longest_kind = mobs[i].kind;
      if (mob_far(&mobs[i]) < least) least = mob_far(&mobs[i]), near = mobs[i].kind;
    }
    if (n > most) most = n;
    if (sb.health < before && !pl.lost){
      struck += 1;
      lost += before - sb.health;
      by[near] += before - sb.health;
    }
    if (pl.lost){
      deaths += 1;
      pl.lost = 0;
      sb.health = sb.most;
      mob_clear();
    }
  }
  bot_walks = 0;
  printf("night of day %d, item %d coat %d, react %d heed %d: met", day, item, coat, bot_react, bot_heed);
  for (int i = 1; i < MOB_KINDS; ++i) if (met[i]) printf(" %d %s", met[i], foe_names[i]);
  printf("; beaten %d, struck %d for %d, %d deaths, up to %d at once; longest hunt %d s (%s), near when hit:", sb.count[COUNT_BEATEN] - beaten, struck, lost, deaths, most, longest / 60, foe_names[longest_kind]);
  for (int i = 1; i < MOB_KINDS; ++i) if (by[i]) printf(" %s %d", foe_names[i], by[i]);
  printf("\n");
}

#include "guards.h"
static int bot_command(const char* word, const char* arg, double* v, char* rest){
  if (guard_command(word, arg, v, rest)) return 1;
  if (!strcmp(word, "most")){
    sb.most = (int)v[0];
    sb.health = sb.most;
    return 1;
  }
  if (!strcmp(word, "days")){
    sb.day = (int)v[0];
    return 1;
  }
  /* The test player walks about for so many seconds: whom it has met. */
  if (!strcmp(word, "meet")){
    int met[MOB_KINDS] = {0};
    int known_as[MOBS] = {0};
    bot_walks = 1;
    bot_fresh();
    for (int t = 0; t < (int)(v[0] * 60); ++t){
      if (pl.lost) pl.lost = 0, sb.health = sb.most;
      bot_tick();
      for (int i = 0; i < MOBS; ++i){
        if (mobs[i].kind && !known_as[i] && mob_far(&mobs[i]) < 40 << 16) met[mobs[i].kind] += 1, known_as[i] = 1;
        if (!mobs[i].kind) known_as[i] = 0;
      }
    }
    printf("met in land %d:", terra_biome(win_x + (pl.x >> 16), win_z + (pl.z >> 16)));
    for (int i = 1; i < MOB_KINDS; ++i) if (met[i]) printf(" %d %s", met[i], foe_names[i]);
    printf("\n");
    return 1;
  }
  if (!strcmp(word, "night")){
    night((int)v[0], (int)v[1], (int)v[2]);
    return 1;
  }
  if (!strcmp(word, "player")){
    bot_react = (int)v[0];
    bot_heed = (int)v[1];
    bot_error = (int)v[2];
    return 1;
  }
  if (!strcmp(word, "stay")){
    bot_stays = (int)v[0];
    return 1;
  }
  if (!strcmp(word, "walk_on")){
    bot_walks = (int)v[0];
    return 1;
  }
  if (!strcmp(word, "say")){
    bot_say = (int)v[0];
    return 1;
  }
  if (!strcmp(word, "fight")){
    bot_fresh();
    for (int i = 0; i < (int)(v[0] * 60) && !pl.lost; ++i) bot_tick();
    return 1;
  }
  if (!strcmp(word, "duel")){
    while (*rest == ' ') ++rest;
    while (*rest && *rest != ' ') ++rest;
    int n = (int)strtod(rest, &rest);
    int item = (int)strtod(rest, &rest);
    int rounds = (int)strtod(rest, &rest);
    int coat = (int)strtod(rest, &rest);
    duel(foe_kind(arg), n, item, rounds, coat);
    return 1;
  }
  return 0;
}
