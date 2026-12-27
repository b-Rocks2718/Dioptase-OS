/* Headless combat trials on the host. Use the same loader, keys, clock, renderer and
 * input edge detection as play. Only the referee looks at hit points and private states. */
#define main script_main
#include "play.c"
#undef main
#include "../../nightmare.h"

/* List the actual cast and the available crystal budget, including caches. */
static void roster(void){
  int total = 0;
  for (int i = 0; i < g_region.head->nthing; ++i){
    struct Thing* t = thing_at(i);
    if (t->kind == THING_CRYSTAL || t->kind == THING_CHEST) total += fx_max(t->p[0], 1);
    if (t->kind == THING_BEAST || t->kind == THING_BED)
      printf("%s %s %.1f %.1f %.1f (%d)\n", t->name < 0 ? "-" : region_name(t->name),
        t->kind == THING_BEAST ? beast_names[t->p[0]] : "bed",
        items[i].x / 65536., items[i].y / 65536., items[i].z / 65536., t->p[1]);
  }
  printf("%d crystals\n", total);
}


static struct Start fights[] = {
  {"bigdog",BEAST_BIGDOG,REGION_MINE,0,10,0,270}, {"precentor",BEAST_PRECENTOR,REGION_HALLS,0,47,0,90},
  {"bigfish",BEAST_BIGFISH,REGION_SEA,14,51,0,180}, {"sun",BEAST_SUN,REGION_WOOD,0,13.5,7.5,90},
  {"mother",BEAST_MOTHER,REGION_HOUSE,32,110,15,180},
  {"bin",BEAST_DOG,REGION_MINE,52,-24,7,0}, {"gruel",BEAST_PORRIDGE,REGION_MINE,-6,-35,7,180}, {"flock",BEAST_BIRD,REGION_MINE,23,16,0,90},
  {"writers",BEAST_ANSWERER,REGION_HALLS,-30,-8,10,90}, {"soldiers",BEAST_SOLDIER,REGION_HALLS,21,-22,5,35},
  {"pier",BEAST_FISH,REGION_SEA,4.5,-1,1.5,90}, {"wreck",BEAST_MOON,REGION_SEA,-38,9,-4,90},
  {"grove",BEAST_MOON,REGION_WOOD,-29,-10,0,180}, {"maze",BEAST_DOG,REGION_WOOD,35,45,0,0},
  {"nest",BEAST_DOG,REGION_MINE,-34,-47.5,7,270}, {"sentry",BEAST_SOLDIER,REGION_MINE,0,-28,0,270},
  {"keeper",BEAST_ANSWERER,REGION_HALLS,-45,23,-12,270}, {"clock",BEAST_SOLDIER,REGION_SEA,8,24.6,7.6,0},
  {"coral",BEAST_FISH,REGION_SEA,36,-4,0,0}, {"hollow",BEAST_BIRD,REGION_WOOD,27,-8,0,0},
  {"pond",BEAST_MOON,REGION_WOOD,-38,35.5,.15,90}, {"nursery",BEAST_GOWN,REGION_HOUSE,43,30,2.6,0},
  {"table",BEAST_GUEST,REGION_HOUSE,33,30,-14,0}, {"kitchen",BEAST_PORRIDGE,REGION_HOUSE,-37,23,-14,90},
  {"horse",BEAST_HORSE,REGION_HOUSE,0,82,-8,90}, {"stairs",BEAST_GOWN,REGION_HOUSE,2,71,13.5,0},
  {0,0,0,0,0,0,0}
};
static int attack, last_hit, hits[32], hit_tick, trace_hit, wounds;
static int trace, first_frame, last_frame;
static const char* blows[] = {
  "other","dog","slap","dive","moon","bite","blade","charge","tree","guest","gown",
  "reply","pounce","song","breach","sun","mother","wheel","shot","glare","ring","reach",
  "sweep","burn","beam","spikes","roll","hold","burst","fall"
};
int __real_player_hurt(int quarters, int x, int y, int push);
int __real_beast_strikes(struct Beast* b, int reach, int half_angle, int quarters, int push);

/* The caller knows the owner of a melee hit even in a mixed group. */
int __wrap_beast_strikes(struct Beast* b, int reach, int half_angle, int quarters, int push){
  attack = b->kind;
  int hit = __real_beast_strikes(b, reach, half_angle, quarters, push);
  attack = 0;
  return hit;
}

/* Only count wounds accepted by the game. Several attacks make many attempts per hit. */
int __wrap_player_hurt(int quarters, int x, int y, int push){
  int before = pl.flames;
  int hit = __real_player_hurt(quarters, x, y, push);
  if (hit && pl.flames < before){
    last_hit = attack ? attack : push == 7000 ? 17 : push == 3200 ? 18 : push == 3600 ? 19 :
      push == 4600 ? 20 : push == 6500 ? (boss ? 21 : 28) : push == 8500 ? 22 :
      push == 1500 ? 23 : push == 4000 ? 24 : push == 6800 ? (match->region == REGION_SEA ? 14 : 25) :
      push == 7600 ? 26 : push == 0 ? 27 : push == 2600 ? match->kind :
      match->region == REGION_HALLS ? (boss ? 13 : 11) : 0;
    hits[last_hit]++;
    wounds += quarters;
    hit_tick = tick;
    trace_hit = 1;
  }
  return hit;
}

/* Track the original members of a group even after they have moved apart. */
static int group[BEASTS_MAX], members;

/* Ordinary encounters have half the crystals so far. All rematches
 * share half the complete supply, keeping the same local vocabulary. */
static void prepare(void){
  static int half[] = {0,5,21,36,57,70,88};
  static int known[] = {0,0,31,31,63,127,127};
  st.flags |= SAVED_STAFF | (match->region >= REGION_SEA ? SAVED_RING : 0);
  st.crystals = g_harder ? 76 : half[match->region];
  st.known = known[match->region];
  pl.flames = flames_most();
  pl.breath = breath_most();
  if (g_harder) nightmare_stage();
  else player_place((int)(match->x*65536),(int)(match->y*65536),(int)(match->z*65536),match->degrees*65536/360);
  if (!strcmp(match->name, "nest")){
    tell_named("nest0",1);
    tell_named("nest3",1);
  }
  if (!g_harder && match->kind == BEAST_BIGDOG) tell_all(thing_at(thing_named("Mouth"))->target,1);
  if (!g_harder && match->kind == BEAST_PRECENTOR) tell_named("Cantor",1);
  if (!g_harder && match->kind == BEAST_SUN) tell_named("TheSun",1);
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->kind > BEAST_MOTHER) continue;
    if (boss ? b->kind == match->kind : (b->kind == match->kind || (!strcmp(match->name,"wreck") && (b->kind == BEAST_FISH || b->kind == BEAST_SOLDIER))) &&
        beast_far(b) < M(10) && fx_abs(pl.m.z - b->m.z) < M(11)){
      if (!boss){
        int eye[3], at[3] = {b->m.x,b->m.y,b->m.z + FROM_UNITS(b->m.height) / 2};
        player_eye(eye);
        if (!clip_sees(eye,at)) continue;
      }
      group[i] = b->kind;
      ++members;
    }
  }
}

/* The referee scores only the requested route. No fight may outlive five real minutes. */
static int trial(int seed){
  g_seed = seed*2654435761u;
  start_hand(seed);
  prepare();
  if (!members){ printf("No actors at %s\n",match->name); return 1; }
  int outcome = 0, previous = -1;
  struct Beast* b = beast_find(match->kind);
  if (!boss) for (int i = 0; i < BEASTS_MAX; ++i) if (group[i] == match->kind){ b = &beasts[i]; break; }
  for (tick = 1; tick <= 18000; ++tick){
    move_hand();
    if (trace && b && (previous != b->mood || trace_hit || tick % 120 == 0 || tick == sent_at)){
      printf("%d w%d m%d a%d hp%d s%d/%d (%d) at %.1f %.1f %.1f player %.1f %.1f %.1f seen%d hp%d br%d sent%d %s\n",
        tick,g_ticks,b->mood,b->anim,b->hp,b->sign,b->sign2,b->written,b->m.x/65536.,b->m.y/65536.,b->m.z/65536.,
        pl.m.x/65536.,pl.m.y/65536.,pl.m.z/65536.,history[tick%32].seen,pl.flames,pl.breath,last_sent,trace_hit ? blows[last_hit] : "-");
      trace_hit = 0;
      previous = b->mood;
    }
    if (first_frame && tick >= first_frame && tick <= last_frame && (tick-first_frame)%6 == 0){
      char path[512];
      sprintf(path,"%s/%s-%05d.png",host_saves,match->name,tick);
      shoot(path,1);
    }
    if (pl.dead || !pl.flames){ outcome = -1; break; }
    if (boss && (b->mood == MOOD_CALM || b->mood == MOOD_DEAD || !b->kind)){
      outcome = (b->mood == MOOD_CALM) == peaceful ? 1 : -2;
      break;
    }
    /* Score a departure on the beat it occurs. The bedside game
     * would unload the arena before the next input. */
    if (g_harder && nightmare_done()){ outcome = -3; break; }
    if (!boss){
      int alive = 0;
      for (int i = 0; i < BEASTS_MAX; ++i)
        if (group[i] && beasts[i].kind == group[i] && beasts[i].mood != MOOD_DEAD && beasts[i].mood != MOOD_CALM) ++alive;
      if (!alive){ outcome = 1; break; }
    }
  }
  printf("%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s,",match->name,peaceful,control ? 4 : care,seed,members,outcome,
    fx_min(tick,18000),pl.flames,wounds,hit_tick,outcome == -1 ? blows[last_hit] : "-");
  for (int i = 0; i < 30; ++i) if (hits[i]) printf("%s=%d ",blows[i],hits[i]);
  printf("\n");
  return 0;
}

/* Revisit the bends used by the region tours. For opened shortcuts
 * restore just the door reached during the first visit. */
static void shortcut(void){
  if (match->kind == BEAST_BIGFISH){
    go(20,46.8,6);
    go(20,53,6);
    go(14.5,53,6);
  } else if (match->kind == BEAST_PRECENTOR){
    tell_named("Screen",1);
    go(10,24,5);
    go(0,24,5);
  } else if (!strcmp(match->name,"gruel")){
    tell_named("Hut_gate",1);
    go(0,-41,6);
    go(0,-35,6);
  } else if (!strcmp(match->name,"grove")){
    walk(-M(15)-CM(50),-M(6),0,CM(160));
    walk(-M(22),-M(8)-CM(50),0,CM(160));
  } else if (!strcmp(match->name,"pier")){
    go(-33.5,-16.5,6);
    go(-22,-16.5,8);
    go(4.5,-15,10);
    go(4.5,-4,6);
    go(4.5,2,6);
  } else if (!strcmp(match->name,"hollow")){
    go(40,10,7);
    go(40,-2,7);
    go(33,-2,6);
  }
}

/* Run from each actual bed along the navigation graph. A closed gate, an
 * unreachable floor, or a death counts as no route, never zero seconds. */
static int return_trip(void){
  int best = -1, shortest = -1;
  for (int i = 0; i < g_region.head->nthing; ++i){
    if (thing_at(i)->kind != THING_BED) continue;
    int x = items[i].x, y = items[i].y, z = items[i].z;
    int tx = (int)(match->x*65536), ty = (int)(match->y*65536), tz = (int)(match->z*65536);
    int steps = way_find(way_node(x,y,z),way_node(tx,ty,tz));
    int length = 0;
    for (int k = 1; k <= steps; ++k){
      int u, v, h;
      if (!way_step(k,&u,&v,&h)) break;
      length += fx_hypot3(x-u,y-v,z-h);
      x = u; y = v; z = h;
    }
    /* way_find may stop at a one-way drop. Never count an incomplete route. */
    int tail = fx_hypot3(x-tx,y-ty,z-tz);
    if (steps >= 0 && tail < M(3) && (shortest < 0 || length+tail < shortest)) shortest = length+tail;
    /* Also try walking directly or turning a corner at the bed's
     * latitude or longitude. The way graph omits several ledges. */
    for (int route = 0; route < 4; ++route){
      int pid = fork(), status = 0;
      if (!pid){
        prepare();
        player_place(items[i].x,items[i].y,items[i].z,0);
        int began = g_beats;
        if (!route) walk(tx,ty,tz,M(2));
        else {
          if (route == 2) go(match->x,items[i].y/65536.,20);
          if (route == 3) go(items[i].x/65536.,match->y,20);
          if (route == 1) shortcut();
          go(match->x,match->y,24);
        }
        int seconds = (g_beats - began + 59) / 60;
        int missed = fx_hypot3(pl.m.x-tx,pl.m.y-ty,pl.m.z-tz) > M(3);
        _exit(missed || pl.dead ? 255 : fx_min(seconds,254));
      }
      if (pid < 0 || waitpid(pid,&status,0) != pid || (status & 255)) return 1;
      int seconds = status >> 8;
      if (seconds != 255 && (best < 0 || seconds < best)) best = seconds;
    }
  }
  printf("%s,%d,%.1f\n",match->name,best,shortest < 0 ? -1. : shortest/65536.);
  return 0;
}

/* Load once and fork serially. Copy-on-write resets every private timer, even
 * file-local state in region scripts, without reloading maps for every trial. */
int main(int argc, char** argv){
  if (argc > 1 && !strcmp(argv[1], "--nightmare")){
    g_harder = 1;
    --argc;
    ++argv;
  }
  if (argc < 7){
    printf("fight [--nightmare] ENCOUNTER SAVE_DIR CARE KIND SEED COUNT [TRACE [FIRST_FRAME LAST_FRAME]]\n");
    return 2;
  }
  for (match = fights; match->name && strcmp(argv[1], match->name); ++match);
  if (!match->name){ printf("unknown encounter %s\n",argv[1]); return 2; }
  boss = match->kind >= BEAST_BIGDOG;
  if (g_harder && (!boss || match->kind == BEAST_MOTHER)){
    printf("No bedside rematch for %s. Choose bigdog, precentor, bigfish or sun.\n", match->name);
    return 2;
  }
  char* args[] = {"play", "-root", ".", "-region", (char*)region_names[match->region], "-save", argv[2], "/dev/null"};
  if (script_main(8, args)) return 1;
  care = atoi(argv[3]);
  peaceful = atoi(argv[4]);
  int seed = atoi(argv[5]), count = atoi(argv[6]);
  if (!count){ roster(); return 0; }
  if (count == -1) return return_trip();
  if (care < 0 || care > 4 || count < 1) return 2;
  control = care == 4;
  if (control) care = 2;
  if (argc > 7) trace = atoi(argv[7]);
  if (argc > 9){ first_frame = atoi(argv[8]); last_frame = atoi(argv[9]); }
  fflush(0);
  for (int i = 0; i < count; ++i){
    int pid = fork(), status = 0;
    if (!pid){
      int rc = trial(seed + i);
      fflush(0);
      _exit(rc);
    }
    if (pid < 0 || waitpid(pid,&status,0) != pid || status) return 1;
  }
  return 0;
}
