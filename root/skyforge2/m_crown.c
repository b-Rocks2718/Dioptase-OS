/* Mission 19. Follow the moving spine up out of the cloud deck.
 * Flight through an aperture overloads its gun and replenishes boost.
 * After the three safe gates, shooting the guns works too. The eyes
 * protect the one bright root that holds the Crown over the ice.
 * Once that is cut it does not fly away: it falls, there are people
 * under it, and the six organs that hold its ring together have to go
 * before it is through the clouds. */
#include "mission.h"
#include "spark.h"
#include "figures.h"

#define BOWS 10
#define PRACTICE 3
#define EYES 3
#define CROWN_X 5210
#define CROWN_Y 4000
#define CROWN_Z 2360
#define ANCHOR 10                    /* the point just behind the hull */
#define GAP 83                       /* metres from the axis to a gun */
#define CLEARANCE 76
#define BOW_HEALTH 19
#define EYE_HEALTH 108
#define ROOT_HEALTH 190
#define GUARDS 10
#define GUN_PERIOD 138
#define EYE_PERIOD 83
#define CLASPS 6                     /* what holds the ring together */
#define CLASP_HEALTH 56
#define SINKS PER_BEAT(2350)
#define DRIFTS PER_BEAT(900)
#define TOO_LOW 660                  /* metres over the datum: nothing may arrive there in one piece */

/* The centre of each gate also drives the flight mark and its trigger.
 * Positions, including the gun and the eyes, are fixed-point metres. */
struct Arch {
  int centre[3];
  int slot;
  int through;
  int broken;
};
static struct Arch tail[11];         /* ten openings and the root */
static int eyes[EYES];
static int gone;                   /* eyes destroyed, independent of free target slots */
static int heart;
static int disabled, crossed, guards, blinded;
static int released;
static int wave;
static int hull[3];
static int clasp[CLASPS];            /* target slots, NONE */
static int loose;                    /* bits: which are gone, also after a fall of ours */
static int sinking;                  /* beats that it has been falling */
static int burst;                    /* beats since it has come apart, 0: it is whole */

/* A clasp sits on the ring, which turns slowly as it goes down. */
static void clasp_at(int i, int* p){
  int a = i*ANGLE_TURN/CLASPS+sinking*22, b = i*ANGLE_TURN/CLASPS;
  int x = BYDIR(M(425),fx_cos(b)), y = BYDIR(M(352),fx_sin(b));
  int c = fx_cos(sinking*22), s = fx_sin(sinking*22);
  p[0] = hull[0]+BYDIR(x,c)-BYDIR(y,s);
  p[1] = hull[1]+BYDIR(x,s)+BYDIR(y,c);
  p[2] = hull[2]+M(16)+fx_sin(a*2)*200;
}

/* The last bow stays attached as the rest of the tail travels through
 * a lazy wave. The upper curve lags the lower one by several seconds. */
static void spine(void){
  int time = mission.beats;
  hull[0] = M(CROWN_X);
  hull[1] = M(CROWN_Y)+fx_sin(time*21)*180;
  hull[2] = M(CROWN_Z)+fx_sin(time*49)*70;
  if (mission.phase == 3){
    hull[0] = M(CROWN_X)-sinking*DRIFTS;
    hull[1] = M(CROWN_Y);
    hull[2] = M(CROWN_Z)-sinking*(g_skill < 110 ? SINKS*2/3 : SINKS);
  }
  for (int i = 0; i <= ANCHOR; ++i){
    int* p = tail[i].centre;
    int bend = i*5900;
    p[0] = M(2150+285*i);
    p[1] = M(CROWN_Y)+fx_sin(bend)*445+fx_sin(time*58-bend)*100;
    p[2] = M(1640+58*i)+fx_sin(time*77-i*4830)*65;
    if (i == ANCHOR){
      p[0] = hull[0]-M(210);
      p[1] = hull[1];
      p[2] = hull[2]-M(140);
    }
  }
}

/* Swing the gun round the flight line. The same point is the muzzle,
 * damage centre and visible pod, including on the dark side of a bank. */
static void socket(int i, int* p){
  int* a = tail[i].centre;
  int angle = i*23113+mission.beats*46;
  p[0] = a[0];
  p[1] = a[1]+fx_cos(angle)*GAP*4;
  p[2] = a[2]+fx_sin(angle)*GAP*4;
}

/* A fresh slot has no velocity until it has a previous position. */
static void follow(int id, int* p){
  if (id == NONE) return;
  struct Target* t = g_target+id;
  if (t->x){
    t->vx = p[0]-t->x; t->vy = p[1]-t->y; t->vz = p[2]-t->z;
  }
  t->x = p[0]; t->y = p[1]; t->z = p[2];
}

/* The eyes are satellites, with the last one under the main shell. */
static void eye_at(int i, int* p){
  int a = mission.beats*29+i*ANGLE_TURN/EYES;
  p[0] = hull[0]+fx_cos(a)*2100;
  p[1] = hull[1]+fx_sin(a)*2100;
  p[2] = hull[2]-M(115)+fx_sin(a*2)*337;
}

/* The steep climb uses absolute altitude. Checkpoints take height
 * over the actual surface and therefore also work after a restoration. */
static void checkpoint(void){
  int x = mission.phase == 0 ? 1530 : mission.phase == 1 ? 2800 : 4200;
  int z = mission.phase == 0 ? 1520 : mission.phase == 1 ? 1790 : 2130;
  if (mission.phase == 3){ x = 4420; z = 2430; }
  mission_start(x,CROWN_Y,z-mission_over(x,CROWN_Y,0),mission.phase == 0 ? 0 : 8);
}

/* Mission resets remove the live targets. Reconstruct the checkpoint
 * without replaying awards or leaking a previous run's bonus. */
void crown_open(void){
  mission.middle[0] = 3700; mission.middle[1] = CROWN_Y;
  mission.far = 2800;
  checkpoint();
  mission_bar(NULL,0);
  audio_hum(HUM_THREAD,0);
  crossed = disabled = guards = blinded = released = wave = 0;
  gone = 0;
  heart = NONE;
  for (int i = 0; i < EYES; ++i) eyes[i] = NONE;
  int past = mission.phase == 0 ? 0 : mission.phase == 1 ? PRACTICE : BOWS;
  for (int i = 0; i < BOWS; ++i){
    struct Arch* a = tail+i;
    a->slot = NONE;
    a->broken = a->through = i < past;
  }
  /* Reopening at the eyes must never create the all-rings bonus. */
  if (past == BOWS && !mission.bonus) mission.bonus = -1;
  crossed = past;
  if (mission.phase < 3) loose = 0;
  sinking = burst = 0;
  for (int i = 0; i < CLASPS; ++i) clasp[i] = NONE;
  spine();
}

/* A new pair launches from the two outer leaves of the Crown. */
static void launch(void){
  for (int i = 0; i < 2; ++i){
    int wing = flyer_new(wave == 1 || wave == 3 || (wave == 5 && i) ? KIND_DART : KIND_SPARROW,SIDE_FOE,
                         hull[0]>>16,(hull[1]>>16)+(i ? 248 : -248),
                         (hull[2]>>16)+65,ANGLE_HALF);
    if (wing != NONE) flyer_order(wing,ORDER_ATTACK,TARGET_ME,0);
  }
  ++wave;
}

/* Only allocate live weapons in the current phase. No invulnerable
 * targets compete with the player's lock while learning the gates. */
static void enter_phase(void){
  checkpoint();
  if (!mission.phase){
    goal_set(0,"RINGS",PRACTICE);
    say(HUD_HERON,"FLY THROUGH THE BLUE RINGS.\nBONUS FOR ALL TEN.");
  } else if (mission.phase == 1){
    goal_set(0,"BREAK TURRETS",BOWS-PRACTICE);
    goal_set(1,"INTERCEPTORS",GUARDS);
    for (int i = PRACTICE; i < BOWS; ++i){
      int id = target_new(KIND_AIRSHIP,SIDE_FOE,i,BOW_HEALTH,M(14),310);
      tail[i].slot = id;
      if (id != NONE) g_target[id].bits |= TARGET_GOAL | TARGET_PART;
    }
    launch();
    say_now(HUD_MAGPIE,"LIVE GUNS. SHOOT\nOR FLY THROUGH.");
  } else if (mission.phase == 3){
    goal_set(0,"BREAK THE RING",CLASPS);
    for (int i = 0; i < CLASPS; ++i){
      if (loose & (1 << i)) continue;
      int id = target_new(KIND_AIRSHIP,SIDE_FOE,ANCHOR+EYES+1+i,CLASP_HEALTH,M(30),500);
      clasp[i] = id;
      if (id != NONE) g_target[id].bits |= TARGET_GOAL | TARGET_FOCUS;
    }
    mission_shout("IT FALLS");
    say_now(HUD_HERON,"IT IS FALLING, AND THERE ARE PEOPLE\nUNDER IT. BREAK IT UP, MARTIN!");
  } else {
    goal_set(0,"BLIND THE CROWN",EYES);
    say_now(HUD_HERON,"THREE EYES.\nBLIND THEM.");
  }
}

/* A blue flash at the ring and violet fragments at the broken socket. */
static void break_bow(int i){
  struct Arch* a = tail+i;
  int p[3];
  socket(i,p);
  fx_burst(BLAST_LARGE|BLAST_THORN,p[0],p[1],p[2],0,0,0);
  audio_shot(SFX_BLAST_MED,fx_near_hypot(p[0]-me.bird.x,p[1]-me.bird.y)>>16,0);
  a->broken = 1;
  if (i >= PRACTICE) ++disabled;
  if (a->slot != NONE) target_gone(a->slot);
  a->slot = NONE;
}

/* A gun charges visibly before sending a single arcade plasma bolt.
 * Live guns only fire from ahead of the player at short range. */
static void fire_at(int id, int cadence){
  struct Target* t = g_target+id;
  int x = t->x-me.bird.x, y = t->y-me.bird.y, z = t->z-me.bird.z;
  int distance = fx_hypot3(x,y,z);
  if (distance > M(620) || distance < M(125)) return;
  if (BYDIR(x,me.bird.nose_x)+BYDIR(y,me.bird.nose_y)+BYDIR(z,me.bird.nose_z) < 0) return;
  if ((mission.beats+id*53)%cadence) return;
  /* The orbiting guns lead straight flight. A turn during the warning
   * leaves the shot behind. Gate guns merely aim at the present nose. */
  if (mission.phase == 2){
    int from[3], at[3];
    from[0] = t->x; from[1] = t->y; from[2] = t->z;
    int beats = shot_lead(from,NULL,M(5),TARGET_ME,at);
    if (beats) shot_new(SHOT_GUN,id,t->x,t->y,t->z,(at[0]-t->x)/beats,
                        (at[1]-t->y)/beats,(at[2]-t->z)/beats,NONE);
    return;
  }
  int steps = distance/M(4);
  shot_new(SHOT_GUN,id,t->x,t->y,t->z,-x/steps,-y/steps,-z/steps,NONE);
}

/* Cross the actual gate plane within a narrow slab. Turning back to
 * recover a missed opening is allowed. Repeated crossings award nothing. */
static void gates(void){
  int next = NONE, best = 1000000;
  int end = mission.phase ? BOWS : PRACTICE;
  for (int i = 0; i < end; ++i){
    struct Arch* a = tail+i;
    int* p = a->centre;
    int dx = (p[0]-me.bird.x)>>16, dy = (p[1]-me.bird.y)>>16, dz = (p[2]-me.bird.z)>>16;
    if (!a->through && fx_abs(dx) < 9 && dy*dy+dz*dz < CLEARANCE*CLEARANCE){
      a->through = 1; ++crossed;
      me.bird.boost = BOOST_MOST;
      mission_points(360,"RING");
      audio_effect(SFX_FLAG_BELL,190);
      dare_count(crossed,BOWS);
      if (crossed == BOWS) mission.bonus = 1;
    }
    if (a->slot != NONE){
      int q[3];
      socket(i,q); follow(a->slot,q);
      if (g_target[a->slot].hull > 0) fire_at(a->slot,GUN_PERIOD);
    }
    if (!a->broken && (a->through || (a->slot != NONE && !g_target[a->slot].hull))) break_bow(i);
    /* A ring whose gun is gone still counts for the bonus. */
    if (a->through || (a->broken && mission.bonus)) continue;
    int cost = fx_abs(dx)+fx_abs(dy)+fx_abs(dz)+(a->broken ? 4000 : 0);
    if (cost < best){ best = cost; next = i; }
  }
  if (next != NONE){
    int* p = tail[next].centre;
    mission_mark(0,p[0]>>16,p[1]>>16,p[2]>>16,"RING");
  } else mission_mark(0,0,0,0,NULL);
  if (!mission.phase){
    goal_count(0,crossed);
    if (goal_full(0)) mission_next();
    return;
  }
  guards += fell(KIND_SPARROW)+fell(KIND_DART);
  /* The second wing joins during the climb. Later pairs replace
   * casualties, avoiding a single overwhelming volley on the way up. */
  int left = flyers_left(SIDE_FOE);
  if (guards+left < GUARDS && (left < 2 || (wave == 1 && (disabled >= 4 || AT(28))))) launch();
  goal_count(0,disabled);
  goal_mark(KIND_SPARROW,1);
  goal_mark(KIND_DART,1);
  goal_count(1,fx_min(guards,GUARDS));
  if (goal_full(0) && goal_full(1)){
    if (!mission.bonus) mission.bonus = -1;
    mission_next();
  }
}

/* The root is invisible to locks until the last orbiting eye dies.
 * Every destroyed component has its own short-lived burst. */
static void core(void){
  for (int i = 0; i < EYES; ++i){
    if (gone & (1 << i)) continue;
    int id = eyes[i];
    if (id == NONE){
      id = target_new(KIND_AIRSHIP,SIDE_FOE,BOWS+i,EYE_HEALTH,M(25),580);
      if (id == NONE) continue;
      g_target[id].bits |= TARGET_GOAL;
      eyes[i] = id;
    }
    int p[3];
    eye_at(i,p);
    follow(id,p);
    if (g_target[id].hull > 0) fire_at(id,EYE_PERIOD);
    else {
      fx_burst(BLAST_LARGE|BLAST_THORN,p[0],p[1],p[2],0,0,0);
      audio_effect(SFX_BLAST_MED,200);
      target_gone(id);
      eyes[i] = NONE;
      gone |= 1 << i;
      ++blinded;
      goal_count(0,blinded);
    }
  }
  if (blinded < EYES) return;
  if (!released){
    heart = target_new(KIND_AIRSHIP,SIDE_FOE,ANCHOR+EYES,ROOT_HEALTH,M(34),1500);
    if (heart == NONE) return;
    g_target[heart].bits |= TARGET_GOAL;
    released = 1;
    goal_set(0,"CUT THE ROOT",1);
    say_now(HUD_WREN,"THE ROOT SINGS.\nCUT IT LOOSE.");
  }
  int* p = tail[ANCHOR].centre;
  follow(heart,p);
  struct Target* t = g_target+heart;
  mission_bar("ROOT",t->hull*256/ROOT_HEALTH);
  int far = fx_hypot3(p[0]-me.bird.x,p[1]-me.bird.y,p[2]-me.bird.z);
  audio_hum(HUM_THREAD,fx_clamp(245-(far>>18),0,245));
  if (t->hull){
    fire_at(heart,76);
    return;
  }
  for (int i = 0; i < 9; ++i){
    int a = i*ANGLE_TURN/9;
    fx_burst(BLAST_LARGE|BLAST_THORN,p[0]+fx_cos(a)*152,p[1]+fx_sin(a)*152,p[2],0,0,M(1));
  }
  audio_hum(HUM_THREAD,0);
  audio_effect(SFX_BLAST_MED,255);
  mission_bar(NULL,0);
  mission_next();
}

/* The last one lets go: the ring flies apart, and what comes down on the ice is light. */
static void comes_apart(void){
  burst = 1;
  mission_clock(0,NULL);
  mission_mark(0,0,0,0,NULL);
  for (int i = 0; i < 14; ++i){
    int a = i*ANGLE_TURN/14;
    fx_burst(BLAST_LARGE|BLAST_THORN,hull[0]+BYDIR(M(400),fx_cos(a)),hull[1]+BYDIR(M(340),fx_sin(a)),hull[2],0,0,0);
  }
  audio_effect(SFX_BLAST_LARGE,255);
  static struct Shot view;
  shot_round(&view,hull[0],hull[1],hull[2],DEGREES(203),DEGREES(24),900,-330,240);
  scene_play(&view,1,NULL);
  me.bird.climb = DEGREES(8);
  me.bird.bank = me.bird.turning = 0;
  say_now(HUD_MAGPIE,"SHOOTING STARS. MAKE A WISH.\nI WISH FOR NO MORE CROWNS.");
}

/* It goes down through the clouds with six fires on it. */
static void falls(void){
  if (burst){
    ++burst;
    for (int i = 0; i < 5; ++i){
      int a = spark_random(65536), far = M(60+spark_random(380));
      spark_new(hull[0]+BYDIR(far,fx_cos(a)),hull[1]+BYDIR(far,fx_sin(a)),hull[2]+spark_about(M(40)),spark_about(CM(60)),spark_about(CM(60)),-CM(30+spark_random(60)),140,1500,i & 1 ? 0xF8F : 0xFEF,SPARK_LIGHT);
    }
    if (burst%16 == 0 && burst < 170) fx_burst(BLAST_LARGE|BLAST_THORN,hull[0]+spark_about(M(380)),hull[1]+spark_about(M(320)),hull[2]+spark_about(M(60)),0,0,-CM(40));
    if (burst > 225) mission_won();
    return;
  }
  /* It waits for us while we look at it. */
  if (sinking == 3) mission_deed(hull[0]>>16,hull[1]>>16,hull[2]>>16);
  if (me.leads != LEADS_WATCH || sinking < 3) ++sinking;
  int left = 0;
  for (int i = 0; i < CLASPS; ++i){
    if (clasp[i] == NONE) continue;
    struct Target* t = g_target+clasp[i];
    int p[3];
    clasp_at(i,p);
    follow(clasp[i],p);
    if (t->hull){
      ++left;
      /* Its fire streams upwards from the fall. */
      if ((sinking+i)%3 == 0) spark_new(p[0]+spark_about(M(9)),p[1]+spark_about(M(9)),p[2],0,0,CM(25),70,2300,i & 1 ? 0x37F : 0xF6D,SPARK_PUFF);
      if (sinking%130 == i*20) fire_at(clasp[i],1);
      continue;
    }
    for (int k = 0; k < 4; ++k) fx_burst(BLAST_LARGE|(k & 1 ? BLAST_THORN : 0),p[0]+spark_about(M(40)),p[1]+spark_about(M(40)),p[2]+spark_about(M(30)),0,0,0);
    audio_effect(SFX_BLAST_LARGE,220);
    me.shake = fx_max(me.shake,120);
    target_gone(clasp[i]);
    clasp[i] = NONE;
    loose |= 1 << i;
  }
  int done = CLASPS-left;
  goal_count(0,done);
  int high = (hull[2]>>16)-TOO_LOW;
  mission_clock(fx_max(1,M(high)/(g_skill < 110 ? SINKS*2/3 : SINKS)),"GROUND");
  mission_mark(0,hull[0]>>16,hull[1]>>16,hull[2]>>16,"CROWN");
  if (sinking == 60*7) launch();
  if (sinking == 60*20 && left > 2) say(HUD_WREN,"IT IS IN THE CLOUDS!\nSTAY WITH IT!");
  if (!left) comes_apart();
  else if (high <= 0) mission_lost("THE CROWN CAME DOWN");
}

/* It is as hard as it looks: whoever touches the ring or what burns in its middle is thrown back. The ring is an ellipse round a
 * place 80 m behind the middle, about 40 m thick (tools/figures/_kite.py). */
#define RING_X 402
#define RING_Y 345
#define SCRAPE 5                     /* of a hundred: so much hull does it cost */
static void solid(void){
  int turn = mission.phase == 3 ? sinking*22 : 0, c = fx_cos(turn), s = fx_sin(turn);
  int dx = (me.bird.x-hull[0])>>8, dy = (me.bird.y-hull[1])>>8, dz = (me.bird.z-hull[2])>>16;
  if (fx_abs(dz) > 70 || fx_abs(dx) > 600*256 || fx_abs(dy) > 600*256) return;
  int x = ((BYDIR(dx,c)+BYDIR(dy,s))>>8)+80, y = (BYDIR(dy,c)-BYDIR(dx,s))>>8;
  int far = fx_isqrt(x*x+(y*RING_X/RING_Y)*(y*RING_X/RING_Y));
  int ring = fx_abs(far-RING_X) < 44 && dz > -48 && dz < 40;
  int core = x > -105 && x < 100 && fx_isqrt(y*y+dz*dz) < 62;
  if (!ring && !core) return;
  if (me.hurt || me.leads || me.falling) return;
  /* Back, and up over it or down under it, whichever is nearer. */
  target_hurt(TARGET_ME,SCRAPE,NONE,HOW_RAM);
  me.hurt = HURT_BEATS;
  me.shake = fx_max(me.shake,150);
  me_push(-BYDIR(PER_BEAT(2800),me.bird.nose_x),-BYDIR(PER_BEAT(2800),me.bird.nose_y),dz < 0 ? -PER_BEAT(2600) : PER_BEAT(2600));
  spark_burst(me.bird.x,me.bird.y,me.bird.z,PER_BEAT(1600),12,40,90,0xF8F,SPARK_LIGHT);
  audio_shot(SFX_WALL_CRASH,0,0);
}

/* A continuous voice must also stop on an abort or return to menu. */
void crown_shut(void){
  if (mission.over > 0) scene_stop();
  audio_hum(HUM_THREAD,0);
}

/* The phase changes on the next beat, including after a checkpoint. */
void crown_beat(void){
  spine();
  if (!mission.since) enter_phase();
  if (mission.phase < 2) gates();
  else if (mission.phase == 2) core();
  else falls();
  if (!burst) solid();
}

/* The lower tips of successive bows are sewn together. The blue pulse
 * travels towards the carrier, even when the nearest ring is behind us. */
static void cable(struct Frame* f, int i){
  int* a = tail[i].centre;
  int* b = tail[i+1].centre;
  int u[3], v[3];
  for (int k = 0; k < 3; ++k){ u[k] = a[k]; v[k] = b[k]; }
  u[2] -= M(GAP);
  if (i+1 < ANCHOR) v[2] -= M(GAP);
  int hot = (mission.beats/15)%BOWS == i;
  stroke_add(f,u,v,hot ? 600 : 300,300,hot ? 0xed8 : 0x726,STROKE_LIGHT);
}

/* Project the arch in the plane the pilot must cross. The closest
 * opening has more segments so its curve holds up during a fly-through. */
static void opening(struct Frame* f, int i, int far){
  int* p = tail[i].centre;
  int n = far < M(540) ? 24 : 12;
  int u[3], v[3];
  u[0] = v[0] = p[0];
  u[1] = p[1]+M(GAP);
  u[2] = p[2];
  for (int j = 1; j <= n; ++j){
    int a = j*ANGLE_TURN/n;
    v[1] = p[1]+fx_cos(a)*GAP*4;
    v[2] = p[2]+fx_sin(a)*GAP*4;
    int hot = (j+mission.beats/6)%6 == 0;
    stroke_add(f,u,v,hot ? 990 : 520,520,hot ? 0xffc : 0xfa3,STROKE_LIGHT);
    u[1] = v[1]; u[2] = v[2];
  }
}

/* Mount each pod at the actual shot origin. Its core warns of the
 * approaching shot for half a second before the bolt leaves. */
static void pod(struct Frame* f, int* p, int id, int cadence, int scale){
  int far;
  if (!in_sight(f,p[0],p[1],p[2],M(64),&far)) return;
  int step = figure_wave(FIG_KITE_BOW,KITE_BOW_FLUTTER,mission.beats/5);
  struct FigureDraw* d = figure_add(f,FIG_KITE_BOW,step,p[0],p[1],p[2]);
  d->casts = 0;
  d->scale = scale;
  d->shine = 196;
  figure_turn(d,fx_atan2(me.bird.y-p[1],me.bird.x-p[0]),0,0);
  int hot = id != NONE && (mission.beats+id*53)%cadence >= cadence-30;
  if (id != NONE && g_target[id].flash){
    d->look = LOOK_TINTED;
    d->tint = 0xfff;
    d->much = 185;
  }
  if (far > M(40)){
    int radius = fx_min(scale*(hot ? 27 : 16),far>>11);
    int front = scale*22;
    glow_add(f,p[0]+((front*d->ahead[0])>>6),p[1]+((front*d->ahead[1])>>6),p[2],
             radius,hot ? 0xfff : 0xf4d,GLOW_ROUND);
  }
}

/* Whole and hanging, whole and falling, or gone. */
void crown_draw(struct Frame* f){
  if (burst){
    /* Each shard draws a line of light behind it on its way down. */
    for (int k = 0; k < 34; ++k){
      int a = k*7919*13, far = 60+k*4871%400, age = burst-k%9*7;
      if (age <= 0 || age > 190) continue;
      int head[3], tail_end[3], pace = 60+k*31%70;
      head[0] = hull[0]+BYDIR(M(far+age/2),fx_cos(a));
      head[1] = hull[1]+BYDIR(M(far+age/2),fx_sin(a));
      head[2] = hull[2]-age*CM(pace)-age*age*200;
      tail_end[0] = head[0]-BYDIR(M(9),fx_cos(a));
      tail_end[1] = head[1]-BYDIR(M(9),fx_sin(a));
      tail_end[2] = head[2]+M(12+age*pace/160);
      stroke_add(f,head,tail_end,760,60,k%3 ? 0xF6D : 0xDFF,STROKE_LIGHT);
      glow_add(f,head[0],head[1],head[2],2100,k%3 ? 0xFAF : 0xFFF,GLOW_ROUND);
    }
    return;
  }
  int pose = figure_wave(FIG_GREAT_KITE,GREAT_KITE_PULL,mission.beats/5);
  struct FigureDraw* d = figure_add(f,FIG_GREAT_KITE,pose,hull[0],hull[1],hull[2]);
  d->casts = 0;
  d->shine = 180;
  if (mission.phase == 3){
    figure_turn(d,sinking*22,fx_sin(sinking*90)>>3,fx_min(sinking*5,DEGREES(9)));
    for (int i = 0; i < CLASPS; ++i){
      if (clasp[i] == NONE) continue;
      struct Target* t = g_target+clasp[i];
      int away;
      if (!in_sight(f,t->x,t->y,t->z,M(70),&away)) continue;
      int size = fx_min(8200+(fx_sin(g_beats*900+i*9000)>>4),away>>10);
      glow_add(f,t->x,t->y,t->z,size,t->flash ? 0xFFF : 0x3AF,GLOW_ROUND);
      glow_add(f,t->x,t->y,t->z,size>>1,0xDFF,GLOW_ROUND);
      glow_add(f,t->x,t->y,t->z,size+900,0x5CF,GLOW_RING);
    }
    return;
  }
  for (int i = 0; i < BOWS; ++i){
    int* p = tail[i].centre;
    int far;
    if (!in_sight(f,p[0],p[1],p[2],M(385),&far)) continue;
    cable(f,i);
    if (tail[i].through || !in_sight(f,p[0],p[1],p[2],M(130),&far)) continue;
    opening(f,i,far);
    if (tail[i].broken) continue;
    int q[3];
    socket(i,q);
    pod(f,q,tail[i].slot,GUN_PERIOD,256);
  }
  for (int i = 0; i < EYES; ++i){
    if (gone & (1 << i)) continue;
    int q[3];
    eye_at(i,q);
    pod(f,q,eyes[i],EYE_PERIOD,460);
  }
  int* p = tail[ANCHOR].centre;
  stroke_add(f,p,hull,890,320,released ? 0x5ef : 0xe47,STROKE_LIGHT);
  int far;
  if (in_sight(f,p[0],p[1],p[2],M(70),&far) && far > M(70)){
    int radius = fx_min(far>>10,14336);
    glow_add(f,p[0],p[1],p[2],radius,released ? 0x6ef : 0xd37,GLOW_ROUND);
    glow_add(f,p[0],p[1],p[2],fx_min(radius,10100+fx_sin(mission.beats*520)/8),0xecd,GLOW_RING);
  }
}
