/* The Still Sea: suns that want running water, the Well under the tower, the eel that
 * lives in it, and the heart.
 *
 * The eel needs water. In the Well there are three galleries over one another, and in the
 * floor of each a plug of chalk: whoever digs it out lets the water run off down to that
 * gallery, and the eel has to go lower. At the last there is only a pool left round the
 * heart, and it lies down in it. It is blind; it hears whoever is in the water with it,
 * circles, lights up along its side and comes straight on. A wall of blocks stops it.
 * Deeper down it also charges one layer of water. Both attacks commit at
 * the warning. Strong light drives it off even after it has started. */
#include "game.h"
#include "models.h"
#include "icons.h"

#define FLAG_CALM 1
#define FLAG_GATE 2                  /* the door of the Well is open */

/* The Well. */
#define WELL_X 7897088               /* 120.5 */
#define WELL_Z 7897088
#define WELL_RADIUS 23
#define SEA_LEVEL 44
#define DRAINS 3
#define FIRST_PLUG 11
#define OPEN_BIT 4
static int since;
static int fighting;
static int spills;
static int pier_lit;
static int answer;                   /* the tank flashes back to the first post */
static int seen;                     /* ticks with the head in the swimmer's view */
static struct Thing* diver;
static int rising;                   /* elapsed ticks since the case opened */
static int refused;                  /* the remaining panes answer together */
static int drained;
static struct Mark* plugs[DRAINS];
static int plug_y[DRAINS] = {34, 24, 14};
static int level;                    /* the water stands up to here */
static int sinking;                  /* it is going down to here */

/* ---- suns ---- */

/* Each run is a contiguous sequence of marks, from the pier to the dome
 * and from there to the eastern headland. The sun bits are the only
 * persistent state. A reload finishes the procession before lighting. */
#define ROAD_MARK 21
#define ROADS 2
struct Street {
  struct Mark* posts;
  int count;
  int lit;
  int wait;
};
static struct Street street[ROADS];

/* Only the original cap changes. If the player dug one out the line
 * still advances, without filling the hole or replacing their work. */
static void light_post(struct Street* s, int early){
  struct Mark* m = &s->posts[s->lit++];
  int x = m->x >> FIX_SHIFT;
  int y = m->y >> FIX_SHIFT;
  int z = m->z >> FIX_SHIFT;
  if (world_get(x,y,z) != BLOCK_OLD_CARVED) return;
  if (early) VOX(x,y,z) = BLOCK_OLD_WINDOW;
  else {
    set_passing(x,y,z,BLOCK_OLD_WINDOW);
    sound_at(SFX_DROP_0 + (s->lit & 3),m->x,m->y,m->z,165);
  }
}

/* Locate the two rows afresh on every entry, including an older save. */
static void lay_street(void){
  for (int i = 0; i < ROADS; ++i){
    struct Street* s = &street[i];
    struct Mark* m = mark_find(MARK_SIGNAL,ROAD_MARK+i);
    s->posts = m;
    s->lit = 0;
    s->wait = 0;
    s->count = 0;
    if (!m) continue;
    while (m < g_marks+g_mark_count && m->kind == MARK_SIGNAL && m->p[0] == ROAD_MARK+i){
      s->count += 1;
      m += 1;
    }
    if (HERE->suns & (2 << i)) while (s->lit < s->count) light_post(s,1);
  }
}

/* One soft note and a ripple of white light as each lamp catches. */
static void street_tick(void){
  for (int i = 0; i < ROADS; ++i){
    struct Street* s = &street[i];
    if (!(HERE->suns & (2 << i)) || s->lit >= s->count) continue;
    if (s->wait) s->wait -= 1;
    else {
      light_post(s,0);
      s->wait = i ? 17 : 10;
    }
  }
}

/* A streak starts at the working spout and climbs to its socket. The
 * local burst is visible even in the dome and behind the eastern cliff. */
static void wake(int r, struct Thing* sun){
  realm_sun(r);
  for (int i = 0; i < 5; ++i)
    spark_fly(sun->x, sun->y + FIX_ONE, sun->z, WELL_X + (r-2) * 6 * FIX_ONE,
              55 * FIX_ONE + FIX_HALF, 134 * FIX_ONE, 0x7EF, 85 + 6*i);
  answer = 140;
  /* Lead out of the sealed hall even if the new falls are out of view. */
  if (r == 2 && !(HERE->suns & 8)){
    struct Thing* foot = thing_find(THING_LAMP, 7);
    if (foot) for (int i = 0; i < 4; ++i)
      spark_fly(sun->x, sun->y + FIX_ONE, sun->z, foot->x, foot->y + FIX_ONE,
                foot->z, 0x6DF, 250 + 12*i);
  }
}

/* A small crest travels with the advancing water. Only the two shallow
 * beds cut into the pier should throw spray above the boards. */
static void gutter(int x, int y, int z){
  if (y != 45 || (x != 118 && x != 122) || z < 189 || z > 195) return;
  for (int j = -2; j <= 2; ++j)
    spark(x*FIX_ONE+FIX_HALF+j*6500,46*FIX_ONE,z*FIX_ONE+FIX_HALF,
          j*400,1700+(2-fx_abs(j))*800,z < 193 ? -4300 : 3300,j & 1 ? 0xFFF : 0xFB5,12,5);
}

/* Water has run to a place: is it over a sun that sleeps? */
void sea_water(int x, int y, int z){
  if (!(HERE->suns & 2)) gutter(x,y,z);
  for (int r = 1; r < 4; ++r){
    if (HERE->suns >> r & 1) continue;
    struct Thing* sun = thing_find(THING_SUN, r);
    if (!sun) continue;
    if (fx_abs(x - (sun->x >> FIX_SHIFT)) > 6 || fx_abs(y - (sun->y >> FIX_SHIFT)) > 7 || fx_abs(z - (sun->z >> FIX_SHIFT)) > 6) continue;
    if (fx_abs(x - (sun->x >> FIX_SHIFT)) + fx_abs(y - (sun->y >> FIX_SHIFT)) +
        fx_abs(z - (sun->z >> FIX_SHIFT)) <= 1){
      wake(r, sun);
      return;
    }
    for (int i = 0; i < 6; ++i){
      int type = world_get(x + dir_x[i], y + dir_y[i], z + dir_z[i]);
      if (type != BLOCK_STAR && !(type >= BLOCK_CRYSTAL_GREEN && type <= BLOCK_CRYSTAL_BLACK)) continue;
      wake(r, sun);
      return;
    }
  }
}

/* The dam on the pier. The two jambs go a block deeper to stop the
 * gutters. The first missing block starts a crack across the face. */
#define DAM_Z 193
#define DAM_X 120
#define DAM_FLOOR 46
#define DAM_HALF 2
#define DAM_TOP 48
#define DAM_OPEN 8                   /* one past the farthest corner */
static int broken_x;
static int broken_y;
static int crack;                    /* -1 still whole, 0..7 rings, 8 open */

/* The three central boards carry feet even when both gutters run. */
static int sill(int x){
  return DAM_FLOOR - (fx_abs(x-DAM_X) == DAM_HALF);
}

/* Look for the first cut, including the one kept by a mid-break save. */
static int cut_in_dam(void){
  for (int x = DAM_X-DAM_HALF; x <= DAM_X+DAM_HALF; ++x){
    for (int y = sill(x); y <= DAM_TOP; ++y){
      if (world_get(x,y,DAM_Z) == BLOCK_CHALK) continue;
      broken_x = x;
      broken_y = y;
      return 1;
    }
  }
  return 0;
}

/* Restore an open dam before light and water settle, even from a save
 * made between the first stroke and the arrival of water at the star. */
static void prepare_dam(void){
  crack = -1;
  if (!(HERE->suns & 2) && !cut_in_dam()) return;
  for (int x = DAM_X-DAM_HALF; x <= DAM_X+DAM_HALF; ++x){
    for (int y = sill(x); y <= DAM_TOP; ++y){
      if (world_get(x,y,DAM_Z) == BLOCK_CHALK) VOX(x,y,DAM_Z) = BLOCK_AIR;
    }
  }
  crack = DAM_OPEN;
}

/* The two streams fan out from the high cracks towards the gutters. Vary
 * the origin along the arc so even a low frame rate shows a solid jet. */
static void spray(void){
  if (g_ticks % 48 == 0) sound_at(SFX_EMBER_HISS,WELL_X,47*FIX_ONE,(DAM_Z+1)*FIX_ONE,105);
  for (int side = -1; side <= 1; side += 2){
    for (int j = 0; j < 5; ++j){
      int t = (g_ticks*7+j*5)%24;
      int x = WELL_X+side*(66000+t*2550)+fx_sin(g_ticks*317+j*330)/16;
      int h = 47*FIX_ONE+(side > 0 ? 14000 : 57000)+t*(1800-t*238);
      int z = (DAM_Z+1)*FIX_ONE+t*5400;
      spark(x,h,z,side*2550,1800-t*476,5400,j & 1 ? 0xFFF : 0xFB5,6,5);
    }
  }
}

/* One ring every four ticks. The farthest corner is seven cells away.
 * A single light update covers each ring; sim_changed starts the flow. */
static void dam_tick(void){
  if (crack < 0){
    if (fx_abs(pl.x-WELL_X) > 20*FIX_ONE || fx_abs(pl.z-DAM_Z*FIX_ONE) > 20*FIX_ONE ||
        fx_abs(pl.y-DAM_FLOOR*FIX_ONE) > 20*FIX_ONE) return;
    if (!cut_in_dam()){
      spray();
      return;
    }
    crack = 0;
  }
  if (crack >= DAM_OPEN || g_ticks % 4) return;
  crack += 1;
  edit_begin();
  for (int x = DAM_X-DAM_HALF; x <= DAM_X+DAM_HALF; ++x){
    for (int y = sill(x); y <= DAM_TOP; ++y){
      if (fx_abs(x-broken_x)+fx_abs(y-broken_y) != crack || world_get(x,y,DAM_Z) != BLOCK_CHALK) continue;
      set_passing(x,y,DAM_Z,BLOCK_AIR);
      spark_burst(x*FIX_ONE+FIX_HALF,y*FIX_ONE+FIX_HALF,(DAM_Z+1)*FIX_ONE,0xFEC,8,4600,0);
    }
  }
  edit_end();
  if (crack == 2 || crack == 4)
    sound_at(SFX_BREAK_STONE,WELL_X,47*FIX_ONE,DAM_Z*FIX_ONE,145);
}

/* ---- the eel ---- */

#define EEL_SEGMENTS 14
#define EEL_GAP 8                    /* ticks of its way between two segments */
#define TRAIL 128                    /* a power of two, more than EEL_SEGMENTS * EEL_GAP */
#define E_ROAM 0
#define E_WARN 1                     /* lights up */
#define E_RUSH 2
#define E_STUNNED 3
#define E_REST 4
#define E_FIELD 5                    /* charge the layer a swimmer was in */
#define E_TURN 6                     /* driven back by a light */
#define EEL_WARNING 84               /* 1.4 seconds to leave the marked water */
#define POST_REACH 16                /* lit posts in things_from_marks */
#define CASE_REACH 8
#define RUSH_TICKS 90
#define RUSH_SPEED 13500             /* about twelve blocks a second */
#define FIELD_RADIUS (2 * FIX_ONE)
static int field_y;
static int hiss_x;
static int hiss_y;
static int hiss_z;
static int respite;                  /* independent of a change of gallery */
static int next_field;
static int stranded;
static struct Thing* eel;
static int trail_x[TRAIL];
static int trail_y[TRAIL];
static int trail_z[TRAIL];
static int trail_at;
static int eel_vx;
static int eel_vy;
static int eel_vz;
static int patience;                 /* ticks until it comes again */

/* Restart the pose and the warning clock together. */
static void eel_goes(int state){
  eel->state = (short)state;
  eel->timer = 0;
}

/* Can the eel be in this cell? */
static int is_wet(int x, int y, int z){
  int type = world_get(x >> FIX_SHIFT, y >> FIX_SHIFT, z >> FIX_SHIFT);
  return type == BLOCK_WATER || type == BLOCK_FALL;
}

/* Only a swimmer inside the lining hears the fight. In particular, the
 * closed southwest arch and the approach to the quay are outside. */
static int in_well(void){
  if ((HERE->suns & 14) != 14 || pl.y >= SEA_LEVEL * FIX_ONE) return 0;
  int y = pl.y >> FIX_SHIFT;
  int r = y < 21 ? WELL_RADIUS : y < 31 ? 20 : y < 39 ? 17 : 13;
  int x = (pl.x >> FIX_SHIFT) - 120;
  int z = (pl.z >> FIX_SHIFT) - 120;
  return x*x + z*z < r*r;
}

/* Swim towards a point, turning no faster than it can. */
static void eel_swims(int x, int y, int z, int most, int ease){
  int dx = x - eel->x;
  int dy = y - eel->y;
  int dz = z - eel->z;
  int far = fx_max(fx_near_hypot(fx_near_hypot(dx, dz), dy), 1);
  eel_vx += (fx_mul(fx_div(dx, far), most) - eel_vx) >> ease;
  eel_vy += (fx_mul(fx_div(dy, far), most) - eel_vy) >> ease;
  eel_vz += (fx_mul(fx_div(dz, far), most) - eel_vz) >> ease;
  if (is_wet(eel->x + eel_vx * 2, eel->y, eel->z)) eel->x += eel_vx;
  if (is_wet(eel->x, eel->y, eel->z + eel_vz * 2)) eel->z += eel_vz;
  if (is_wet(eel->x, eel->y + eel_vy * 2 + (eel_vy > 0 ? 50000 : 0), eel->z)) eel->y += eel_vy;
}

/* Only strong sources count. A lit post has a broader reach than a
 * placed lantern. Test near the swimmer's chest, including a dive past
 * the burning post above the inlet. The case has its own cold light. */
static int sheltered(void){
  int x = pl.x >> FIX_SHIFT;
  int y = (pl.y + FIX_ONE) >> FIX_SHIFT;
  int z = pl.z >> FIX_SHIFT;
  int near[3];
  if ((x-120)*(x-120) + (y-9)*(y-9) + (z-120)*(z-120) <= CASE_REACH*CASE_REACH) return 1;
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (t->kind != THING_LAMP || !t->state) continue;
    int dx = x - (t->x >> FIX_SHIFT);
    int dy = y - (t->y >> FIX_SHIFT) - 2;
    int dz = z - (t->z >> FIX_SHIFT);
    if (dx*dx + dy*dy + dz*dz <= POST_REACH*POST_REACH) return 1;
  }
  return light_nearest(BLOCK_LANTERN,x,y,z,g_blocks[BLOCK_LANTERN].light,near);
}

/* The fan of white spray stays at the turn while the head pulls away. */
static void recoil(void){
  eel_goes(E_TURN);
  hiss_x = eel->x;
  hiss_y = eel->y;
  hiss_z = eel->z;
  audio_effect(SFX_EMBER_HISS,215);
  eel_vx = 0;
  eel_vy = 0;
  eel_vz = 0;
  for (int i = 0; i < 32; ++i){
    int a = i*128;
    spark(eel->x,eel->y+FIX_HALF,eel->z,fx_cos(a)/15,900+i%5*900,
          fx_sin(a)/15,i%3 ? 0xCFF : 0xFFF,30+i%15,8);
  }
}

/* Lock the charge to the swimmer's position at the flash. The warning
 * and the rush use the same velocity, including its vertical component. */
static void charge(void){
  if (sheltered()){
    recoil();
    return;
  }
  if (next_field && drained){
    next_field = 0;
    field_y = pl.y + FIX_ONE;
    eel_goes(E_FIELD);
  } else {
    next_field = 1;
    int dx = pl.x - eel->x;
    int dy = pl.y + 40000 - eel->y;
    int dz = pl.z - eel->z;
    int far = fx_max(fx_hypot(fx_hypot(dx,dz),dy),1);
    eel_vx = fx_mul(fx_div(dx,far),RUSH_SPEED);
    eel_vy = fx_mul(fx_div(dy,far),RUSH_SPEED);
    eel_vz = fx_mul(fx_div(dz,far),RUSH_SPEED);
    eel_goes(E_WARN);
  }
  audio_effect(SFX_EEL_ZAP,205);
}

/* Every hit buys six full seconds of circling, even when retreat or a
 * newly opened drain restarts the ordinary patience clock. */
static void struck(int force){
  player_hurt(3*FIX_ONE,eel->x-eel_vx*6,eel->z-eel_vz*6,force);
  respite = 6*TICKS;
  eel_goes(E_ROAM);
}

/* As the water drops a pier can leave the head stranded above a dry
 * ledge. Slip towards the open throat until there is water under it.
 * Never break a wall or carry an old charge through it. */
static void retreat(void){
  int top = (level - 1) * FIX_ONE;
  if (eel->y <= top && is_wet(eel->x, eel->y, eel->z)){
    stranded = 0;
    return;
  }
  if (eel->state != E_REST) eel_goes(E_ROAM);
  if (eel->y > top) eel->y = fx_max(top, eel->y - 8000);
  if (!is_wet(eel->x, eel->y, eel->z)){
    int a = stranded * 71;
    int x = WELL_X + fx_cos(a) * 7;
    int z = WELL_Z + fx_sin(a) * 7;
    /* If construction buried the head, emerge in open water near its
     * old depth. The top layer may be the dry roof at the entrance. */
    int y = fx_min(top, eel->y);
    if (is_wet(x, y, z)){
      eel->x = x;
      eel->z = z;
      eel->y = y;
    }
    stranded += 1;
  }
  patience = 75;
}

/* Require a clear, close view before every charge. Sample the short
 * segment in half-block steps without changing the player's aiming ray. */
static int head_in_view(void){
  int x = eel->x - pl.x;
  int y = eel->y - pl.y - pl.eye;
  int z = eel->z - pl.z;
  int far = fx_hypot(fx_hypot(x, z), y);
  int along = fx_mul(look_x, x) + fx_mul(look_y, y) + fx_mul(look_z, z);
  if (far > 14*FIX_ONE || along < far - far/8) return 0;
  /* The tail sometimes crosses right in front of the swimmer. Wait
   * for a clear silhouette before stopping to flash the eyes. */
  int dx = fx_div(x,far);
  int dy = fx_div(y,far);
  int dz = fx_div(z,far);
  for (int j = 2; seen >= TICKS/3 && j <= EEL_SEGMENTS; ++j){
    int at = (trail_at-j*EEL_GAP) & (TRAIL-1);
    int u = trail_x[at]-pl.x;
    int v = trail_y[at]-pl.y-pl.eye;
    int w = trail_z[at]-pl.z;
    int d = fx_mul(u,dx)+fx_mul(v,dy)+fx_mul(w,dz);
    if (d < 0 || d > far-FIX_ONE) continue;
    if (fx_abs(u-fx_mul(d,dx)) < FIX_ONE && fx_abs(v-fx_mul(d,dy)) < FIX_ONE &&
        fx_abs(w-fx_mul(d,dz)) < FIX_ONE) return 0;
  }
  int n = (far >> (FIX_SHIFT-1)) + 1;
  for (int i = 1; i < n; ++i){
    if (!is_wet(pl.x + x*i/n, pl.y + pl.eye + y*i/n, pl.z + z*i/n)) return 0;
  }
  return 1;
}

/* The lower galleries alternate the rush and a single layer pulse.
 * Never attack from off camera. Once warned, the swimmer can turn away. */
static void eel_tick(void){
  retreat();
  int t = eel->timer;
  int in_water = pl.wet == 2 && in_well() && !pl.lost && pl.y < level * FIX_ONE;
  if (patience > 0) patience -= 1;
  if (respite > 0) respite -= 1;
  if (eel->state == E_FIELD || eel->state == E_WARN || eel->state == E_RUSH){
    if (!in_water){
      t = 0;
      patience = TICKS;
      eel_goes(E_ROAM);
    } else if (sheltered()){
      recoil();
      t = 0;
    }
  }
  if (pl.lost) seen = 0;
  if (eel->state == E_REST){
    /* Round the heart, as if it had always been there. */
    int a = g_ticks * 3 & ANGLE_MASK;
    /* Leave the space inside the lamp ring clear for the swimmer. */
    eel_swims(WELL_X + fx_cos(a)*10,12*FIX_ONE,WELL_Z + fx_sin(a)*10,2200,3);
  } else if (eel->state == E_ROAM){
    int a = g_ticks * 7 & ANGLE_MASK;
    int y = in_water ? fx_clamp(pl.y + FIX_ONE, 9 * FIX_ONE, (level - 2) * FIX_ONE) :
            ((level / 2 + 5) * FIX_ONE) + fx_sin(g_ticks * 5) * 6;
    if (seen < TICKS/3){
      /* Circle the open water on the far side of the glass until someone
       * comes through. On a dive stay near the swimmer's eye level. */
      int sweep = g_ticks * 13 & ANGLE_MASK;
      int z = WELL_Z + (drained ? 0 : 5 * FIX_ONE);
      eel_swims(WELL_X + fx_cos(sweep) * 4, in_water ? y : (level - 4) * FIX_ONE,
                z + fx_sin(sweep) * 3, 7100, 3);
      if (in_water && head_in_view()){
        seen += 1;
        if (seen == TICKS/3) patience = 2*TICKS;
      }
    } else {
      eel_swims(WELL_X + fx_cos(a) * 13, y, WELL_Z + fx_sin(a) * 13, 6500, 3);
    }
    if (drained < DRAINS && in_water && !respite && !patience && t > TICKS &&
        seen >= TICKS/3 && head_in_view()) charge();
  } else if (eel->state == E_TURN){
    eel_swims(eel->x + (eel->x-pl.x),eel->y + FIX_HALF,eel->z + (eel->z-pl.z),9400,2);
    if (t > 40){
      patience = 3*TICKS;
      eel_goes(E_ROAM);
    }
  } else if (eel->state == E_FIELD){
    eel_swims(WELL_X,fx_min(field_y,(level-2)*FIX_ONE),WELL_Z,3000,3);
    if (t >= EEL_WARNING){
      audio_effect(SFX_EEL_GLIDE,245);
      if (!pl.hurt && fx_abs(pl.y+FIX_ONE-field_y) < FIELD_RADIUS) struck(8000);
      else {
        patience = 120;
        eel_goes(E_ROAM);
      }
    }
  } else if (eel->state == E_WARN){
    if (t >= EEL_WARNING){
      sound_at(SFX_EEL_GLIDE,eel->x,eel->y,eel->z,255);
      eel_goes(E_RUSH);
    }
  } else if (eel->state == E_RUSH){
    int nx = eel->x + eel_vx * 4;
    int ny = eel->y + eel_vy * 4;
    int nz = eel->z + eel_vz * 4;
    if (!is_wet(nx, ny, nz)){
      int type = world_get(nx >> FIX_SHIFT, ny >> FIX_SHIFT, nz >> FIX_SHIFT);
      /* What is soft gives way. */
      if (!(g_blocks[type].flags & BF_CLIMB) && (g_blocks[type].dig == DIG_SOFT || g_blocks[type].dig == DIG_WOOD))
        set_block(nx >> FIX_SHIFT, ny >> FIX_SHIFT, nz >> FIX_SHIFT, BLOCK_AIR);
      eel_goes(E_STUNNED);
      if (in_water && fx_near_hypot(fx_near_hypot(eel->x - pl.x, eel->z - pl.z), eel->y - pl.y) < 20 << FIX_SHIFT) g_quake = 24;
      return;
    }
    eel->x += eel_vx;
    eel->y += eel_vy;
    eel->z += eel_vz;
    if (in_water && fx_near_hypot(fx_near_hypot(eel->x - pl.x, eel->z - pl.z), eel->y - pl.y - FIX_HALF) < 105000 && !pl.hurt){
      struck(13000);
      audio_effect(SFX_EEL_ZAP, 230);
    } else if (t >= RUSH_TICKS){
      patience = 200;
      eel_goes(E_ROAM);
    }
  } else if (t > 130){
    patience = 120;
    eel_goes(E_ROAM);
  }
  if (fx_abs(eel_vx) + fx_abs(eel_vz) > 200) eel->yaw = (short)fx_atan2(eel_vz, eel_vx);
  /* A stopped head must not reel the entire body into one block. */
  if (eel->state == E_WARN && eel->timer > 0) return;
  trail_at = (trail_at + 1) & (TRAIL - 1);
  trail_x[trail_at] = eel->x;
  trail_y[trail_at] = eel->y;
  trail_z[trail_at] = eel->z;
}

/* ---- the Well ---- */

/* The north fall runs at arrival. The dome releases the south. A player can
 * remove a source and take it to the spout. Empty sockets refill slowly. */
static void spillways(int early){
  spills = HERE->suns & 4;
  for (int x = 179; x <= 180; ++x) for (int z = 121; z <= 139; ++z){
    if (z > 122 && (z < 138 || !spills)) continue;
    int type = world_get(x, 101, z);
    if (type != BLOCK_AIR && type != BLOCK_WATER && type != BLOCK_FALL) continue;
    if (early) VOX(x, 101, z) = BLOCK_SPRING;
    else if (fx_abs(pl.y - 101 * FIX_ONE) > 2 * FIX_ONE) set_passing(x, 101, z, BLOCK_SPRING);
  }
}

/* The three panes above the glass go dark from left to right. Never
 * replace a pane the player has taken out. */
static void panels(int early){
  for (int i = 0; i < drained; ++i){
    if (world_get(119+i,10,122) != BLOCK_OLD_WINDOW) continue;
    if (early) VOX(119+i,10,122) = BLOCK_OLD_CARVED;
    else set_passing(119+i,10,122,BLOCK_OLD_CARVED);
  }
}

/* Lids below the current gallery withstand the second pick. Uncover
 * each only after the water has fallen, preserving player construction. */
static void covers(int early){
  for (int i = 0; i < DRAINS; ++i){
    struct Mark* m = plugs[i];
    if (!m) continue;
    for (int a = -1; a <= 1; ++a) for (int b = -1; b <= 1; ++b){
      int x = (m->x >> FIX_SHIFT) + a;
      int z = (m->z >> FIX_SHIFT) + b;
      int y = plug_y[i];
      /* Rig a cable net under the chalk before computing the light. A
       * swimmer crossing a hole as the water falls can step back out
       * onto the rim instead of falling to the foot of the dry flue. */
      if (early && world_get(x, y - 1, z) == BLOCK_AIR) VOX(x, y - 1, z) = BLOCK_CABLE;
      if (i < drained) continue;
      int type = world_get(x, y, z);
      if (type != BLOCK_CHALK && type != BLOCK_OLD_SEAL) continue;
      int want = i == drained ? BLOCK_CHALK : BLOCK_OLD_SEAL;
      if (early) VOX(x, y, z) = (unsigned char)want;
      else set_passing(x, y, z, want);
    }
  }
}

/* Is the plug of a gallery open: is one of the nine blocks under its mark gone? */
static int plug_open(int i){
  struct Mark* m = plugs[i];
  if (!m) return 0;
  int x = m->x >> FIX_SHIFT;
  int z = m->z >> FIX_SHIFT;
  for (int dz = -1; dz <= 1; ++dz) for (int dx = -1; dx <= 1; ++dx) if (!(g_blocks[world_get(x + dx, plug_y[i], z + dz)].flags & BF_SOLID)) return 1;
  return 0;
}

/* Drain exactly one horizontal slice. Use the radii carved in well.py.
 * A flood fill from the middle would miss water behind the piers or
 * stop entirely if a player built a column down the axis. */
static void take_layer(int y, int early){
  int r = y < 21 ? 22 : y < 31 ? 19 : y < 39 ? 16 : 12;
  for (int x = 120 - r; x <= 120 + r; ++x){
    for (int z = 120 - r; z <= 120 + r; ++z){
      if ((x-120)*(x-120) + (z-120)*(z-120) > r*r + r) continue;
      /* The horizontal inlet stops at the sill above the net. */
      if (y == 38 && z >= 133 && x >= 118 && x <= 122) continue;
      int type = world_get(x, y, z);
      if (type != BLOCK_WATER && type != BLOCK_FALL) continue;
      if (early) VOX(x, y, z) = BLOCK_AIR;
      else world_put(x, y, z, BLOCK_AIR);
    }
  }
  if (!early) light_box(120-r, y, 120-r, 120+r, y, 120+r);
}

/* Lift the bronze sluice and the two glazed leaves at its sides. The
 * low arch is screened separately and always stays closed. */
static void open_gate(int quietly){
  struct Mark* s = mark_find(MARK_SIGNAL, 1);
  if (!s) return;
  int cx = s->x >> FIX_SHIFT;
  int cy = s->y >> FIX_SHIFT;
  int cz = s->z >> FIX_SHIFT;
  if (!quietly) edit_begin();
  for (int y = cy; y <= cy + 4; ++y){
    for (int x = cx - 2; x <= cx + 2; ++x){
      int type = world_get(x, y, cz);
      if (type != BLOCK_OLD_SEAL && type != BLOCK_WIRED_GLASS) continue;
      if (quietly) VOX(x,y,cz) = BLOCK_WATER;
      else set_passing(x,y,cz,BLOCK_WATER);
    }
  }
  if (!quietly){
    edit_end();
    g_quake = 70;
    sound_at(SFX_GATE_OPEN, s->x, s->y, s->z, 255);
  }
}

/* Let the sea take the crystal shell, leaving the ring of eight lamps.
 * Clear only the original materials and the pocket within. Reconstruct
 * from the heart bit before the light pass on subsequent visits. */
static void open_case(int early){
  if (!early) edit_begin();
  for (int x = 118; x <= 122; ++x) for (int z = 118; z <= 122; ++z){
    for (int y = 6; y <= 12; ++y){
      int type = world_get(x,y,z);
      int pane = z == 122 && x >= 119 && x <= 121 && y == 10;
      int glass = z == 122 && x == 120 && y < 10;
      if (type != BLOCK_AIR && type != BLOCK_CRYSTAL_BLUE &&
          !(pane && type == BLOCK_OLD_CARVED) && !(glass && type == BLOCK_GLASS)) continue;
      if (early) VOX(x,y,z) = BLOCK_WATER;
      else set_passing(x,y,z,BLOCK_WATER);
    }
  }
  if (!early) edit_end();
}

/* Rebuild the waterline and the open plug from the last committed
 * drain. A save during a fall resumes at the newly exposed gallery. */
void sea_prepare(void){
  prepare_dam();
  lay_street();
  level = SEA_LEVEL;
  drained = 0;
  spillways(1);
  if ((HERE->suns & 14) == 14 && world_get(125,77,135) == BLOCK_AIR)
    VOX(125,77,135) = BLOCK_SPRING;
  for (int i = 0; i < DRAINS; ++i){
    plugs[i] = mark_find(MARK_SIGNAL, FIRST_PLUG + i);
    if (HERE->flags & (OPEN_BIT << i)){
      drained = i + 1;
      level = plug_y[i] + 1;
    }
  }
  /* Restore standing water before sim_find. Opening a live gate on
   * reload starts a flow that floods the climb beside the drained sill. */
  if ((HERE->suns & 14) == 14){
    HERE->flags |= FLAG_GATE;
    open_gate(1);
  }
  panels(1);
  if (HERE->suns & 1) open_case(1);
  covers(1);
  for (int y = level; y < SEA_LEVEL; ++y) take_layer(y, 1);
  if (drained == DRAINS) HERE->flags |= FLAG_CALM;
}

/* Save the end of the last fall before returning control to the swimmer. */
static void sea_calm(void){
  HERE->flags |= FLAG_CALM;
  if (eel) eel_goes(E_REST);
  audio_music(MUSIC_STILL_SEA);
  audio_layers(31);
  save_write();
}

/* Rebuild the pose and attack order from the saved waterline. */
void sea_begin(void){
  since = 0;
  fighting = 0;
  seen = 0;
  answer = 0;
  refused = 0;
  if (HERE->flags & FLAG_GATE) light_add(121,45,137,12,HUE_ICE);
  pier_lit = HERE->lamps & 2;
  next_field = drained > 0;
  stranded = 0;
  respite = 0;
  light_add(120,9,120,CASE_REACH,HUE_ICE);
  trail_at = 0;
  eel_vx = 0;
  eel_vy = 0;
  eel_vz = 0;
  sinking = level;
  eel = NULL;
  patience = 200;
  for (int i = 0; i < g_mark_count; ++i){
    struct Mark* m = &g_marks[i];
    if (m->kind != MARK_CREATURE || m->p[0] != 4) continue;
    eel = thing_new(THING_EEL, WELL_X, (level > 16 ? 14 : 9) << FIX_SHIFT, WELL_Z + (6 << FIX_SHIFT));
    if (!eel) break;
    eel->state = HERE->flags & FLAG_CALM ? E_REST : E_ROAM;
  }
  if (eel) for (int i = 0; i < TRAIL; ++i){
    trail_x[i] = eel->x;
    trail_y[i] = eel->y;
    trail_z[i] = eel->z;
  }
  rising = 0;
  diver = NULL;
  for (int i = 0; i < thing_count; ++i){
    if (things[i].kind != THING_PROP || things[i].model != MODEL_DIVER) continue;
    diver = &things[i];
    diver->pose = POSE_DIVER_SIT;
    if (HERE->suns & 1){
      diver->pose = POSE_DIVER_STAND;
      diver->z -= 4*FIX_ONE;
      diver->y += FIX_ONE;
    }
  }
}

/* A fine jet clears the upper edge. A second finds a lower crack in the
 * dry face. Start each drop slightly farther along its parabola so the
 * ordinary short-lived sparks can follow the curve without gravity. */
static void leak(int x, int y, int z, int down){
  if (fx_abs(pl.x-x*FIX_ONE) > 20*FIX_ONE || fx_abs(pl.z-z*FIX_ONE) > 20*FIX_ONE ||
      fx_abs(pl.y-y*FIX_ONE) > 20*FIX_ONE || world_get(x,y,z) != BLOCK_CHALK) return;
  int type = down ? world_get(x,y+1,z) : world_get(x-1,y,z);
  if (type != BLOCK_WATER && type != BLOCK_FALL && type != BLOCK_SPRING) return;
  if (g_ticks % 48 == 0) sound_at(SFX_EMBER_HISS,x*FIX_ONE,y*FIX_ONE,z*FIX_ONE,82);
  for (int j = 0; j < 3; ++j){
    int t = (g_ticks*7+j*5)%16;
    int u = x*FIX_ONE + FIX_HALF;
    int h = y*FIX_ONE;
    int v = z*FIX_ONE + 20000 + j*13000 + fx_sin(g_ticks*310)/16;
    int colour = j == 1 ? 0xEFF : 0xFB5;
    if (down){
      spark(u + j*12000 - 12000,h-t*7000,v,0,-5200,0,colour,9,7);
    } else {
      int speed = j ? 6400 : 4800;
      int rise = j ? 3900 : 1400;
      h += (j ? FIX_ONE : 36000) + t*(rise-210*t);
      spark(u+(j ? 16000 : 34000)+speed*t,h,v,speed,rise-420*t,0,colour,6,8);
    }
  }
}

/* The missing spring is the first joint of the western channel. */
static void sluices(void){
  dam_tick();
  leak(120,35,45,1);
  leak(194,99,130,0);
  if (fx_abs(pl.x-86*FIX_ONE) < 34*FIX_ONE && fx_abs(pl.z-120*FIX_ONE) < 34*FIX_ONE &&
      world_get(86,58,120) != BLOCK_SPRING)
    light_drips(86*FIX_ONE,69*FIX_ONE,120*FIX_ONE,58*FIX_ONE,0);
}

/* Stand, float back into the open water five and a half blocks ahead and raise
 * the lamp. Keep the floor under the feet and the head under the tide.
 * The tool and the heart bit must go into the same completion save. */
static void rise(void){
  if (!rising) return;
  int t = rising++;
  if (diver){
    int a = pl.yaw >> 4;
    int x = pl.x + fx_cos(a)*5 + fx_cos(a)/2;
    int z = pl.z + fx_sin(a)*5 + fx_sin(a)/2;
    int y = fx_clamp(pl.y + FIX_HALF + look_y*5,6*FIX_ONE+26000,12*FIX_ONE);
    /* Inside the lamp ring, a gaze down at the old glass may point
     * straight into the floor. Only level the view as far as needed. */
    int pitch = fx_atan2(y+FIX_ONE-pl.y-pl.eye,5*FIX_ONE+FIX_HALF);
    if (pitch > 2048) pitch -= 4096;
    int tilt = pitch*16 - pl.pitch;
    if (fx_abs(tilt) > 2400) pl.pitch += fx_clamp(tilt,-320,320);
    int u = fx_min(t,72)*FIX_ONE/72;
    int ease = fx_mul(fx_mul(u,u),3*FIX_ONE-2*u);
    diver->x = WELL_X + fx_mul(x-WELL_X,ease);
    diver->z = WELL_Z + fx_mul(z-WELL_Z,ease);
    diver->y = 6*FIX_ONE + fx_mul(y-6*FIX_ONE,ease);
    diver->yaw = (short)((a+2048) & ANGLE_MASK);
    if (t < 30) diver->pose = (short)(POSE_DIVER_SIT_DOWN+2-t/10);
    else if (t < 65) diver->pose = POSE_DIVER_BUOY;
    else diver->pose = (short)(POSE_DIVER_LIFT_LAMP + (t >= 90));
    if (t%4 == 0){
      spark(diver->x+fx_cos(t*93),diver->y+FIX_HALF,diver->z+fx_sin(t*93),
            0,3200,0,0xBFF,32,6);
    }
  }
  if (t < 2*TICKS) return;
  if (diver) spark_burst(diver->x,diver->y+FIX_ONE,diver->z,0xFB5,20,3000,5);
  rising = 0;
  st.gifts |= GIFT_BREATH;
  game_gift(ICON_BREATH,420);
  realm_sun(0);
}

/* Keep the springs renewable and advance at most one drain at a time. */
void sea_tick(void){
  sluices();
  rise();
  street_tick();
  if (answer) answer -= 1;
  if (refused) refused -= 1;
  if (!pier_lit && (HERE->lamps & 2)){
    pier_lit = 1;
    answer = 180;
  }
  if (answer == 60) audio_effect(SFX_WHEEL_TURN, 175);
  if (((HERE->suns & 4) && !spills) || g_ticks % 1200 == 0) spillways(0);
  if (g_ticks % (8*TICKS) == 0 && !(HERE->suns & 2)){
    for (int x = 117; x <= 123; x += 6){
      if (world_get(x,45,DAM_Z) == BLOCK_AIR && fx_abs(pl.x-x*FIX_ONE) > 2*FIX_ONE)
        set_passing(x,45,DAM_Z,BLOCK_SPRING);
    }
  }
  if (g_ticks % 900 == 0 && world_get(66, 49, 164) == BLOCK_AIR &&
      fx_abs(pl.x - 66*FIX_ONE) > 2*FIX_ONE) set_passing(66, 49, 164, BLOCK_SPRING);
  if (fighting && pl.lost) HERE->lamp = 10;
  if (eel) eel_tick();
  if ((HERE->suns & 14) == 14 && !(HERE->flags & FLAG_GATE)){
    since += 1;
    if (since == 1 && world_get(125,77,135) == BLOCK_AIR)
      set_passing(125,77,135,BLOCK_SPRING);
    /* Water usually starts the wheel. A player's roof over it must not
     * strand a completed world, so the latch releases after six seconds. */
    if (water_runs(125,46,135) || since > 6*TICKS){
      since = 0;
      HERE->flags |= FLAG_GATE;
      open_gate(0);
      light_add(121,45,137,12,HUE_ICE);
    }
  }
  if (drained < DRAINS && level == sinking && (HERE->suns & 14) == 14 && plug_open(drained)){
    HERE->flags |= OPEN_BIT << drained;
    sinking = plug_y[drained] + 1;
    drained += 1;
    panels(0);
    next_field = 1;
    if (drained == DRAINS && !pl.lost) pl.lamp = lamp_full();
    if (eel){
      eel_goes(E_ROAM);
      patience = 120;
    }
    save_write();
    g_quake = 60;
    audio_effect(SFX_WHALE_BREACH, 200);
  }
  if (level > sinking && g_ticks % 36 == 0){
    level -= 1;
    take_layer(level, 0);
    if (level == sinking){
      covers(0);
      if (drained == DRAINS && !(HERE->flags & FLAG_CALM)) sea_calm();
    }
  }
  audio_hum(HUM_FALL, level > sinking && in_well() ? 200 : 0);
  int now = eel && eel->state != E_REST && in_well();
  if (now != fighting && !(HERE->flags & FLAG_CALM)){
    fighting = now;
    audio_music(now ? MUSIC_GREAT_STILL_SEA : MUSIC_STILL_SEA);
    audio_layers(now ? 3 : 31);
  }
}

/* A repeated use during the rise must not restart the animation. */
void sea_heart(void){
  if ((HERE->suns & 1) || rising) return;
  if ((HERE->suns & 14) != 14 || !(HERE->flags & FLAG_CALM)){
    refused = 2*TICKS;
    audio_effect(SFX_LAMP_FADE, 160);
    return;
  }
  open_case(0);
  rising = 1;
  spark_burst(WELL_X,9*FIX_ONE,WELL_Z,0xBFF,48,4200,5);
}

/* Bright points ride the conducting surface and pick out the next plug
 * in the gloom. Depth testing keeps them behind walls. */
static void glint(struct Frame* f, int x, int y, int z, int size, int colour){
  if (f->spots == SPOTS_MAX) return;
  struct Spot* s = &f->spot[f->spots++];
  s->x = x;
  s->y = y;
  s->z = z;
  s->size = (short)size;
  s->colour = (short)colour;
  s->glow = 6;
  s->over = 0;
}

/* The same double beat as breath in thing.c, even when the sleeping
 * star itself is behind the tower or deep under the sea. */
static int beat(int r){
  int t = (g_ticks + r*67)%190;
  return fx_max(0,fx_max(256-fx_abs(t-16)*16,170-fx_abs(t-46)*8));
}

/* A bloom at the waterline leaves the lamp itself two blocks down.
 * The advancing end is taller, so the turn reads even from the pier. */
static void reflections(struct Frame* f){
  if (pl.y < 32*FIX_ONE || pl.y > 70*FIX_ONE || in_well()) return;
  for (int i = 0; i < ROADS; ++i){
    struct Street* s = &street[i];
    for (int j = 0; j < s->lit; ++j){
      struct Mark* m = &s->posts[j];
      int x = m->x+FIX_HALF;
      int z = m->z+FIX_HALF;
      if (fx_abs(pl.x-x) > 62*FIX_ONE || fx_abs(pl.z-z) > 62*FIX_ONE ||
          world_get(x>>FIX_SHIFT,41,z>>FIX_SHIFT) != BLOCK_OLD_WINDOW) continue;
      int at = (s->lit < s->count) ? fx_max(0,4+j-s->lit) : 0;
      int y = (pl.y < 42*FIX_ONE ? 42 : SEA_LEVEL)*FIX_ONE + 8000;
      glint(f,x,y,z,32+at*13,0xADF);
      if (at) glint(f,x,y+at*FIX_HALF,z,13+at*5,0xFFF);
    }
  }
}

/* A plume visible over the headland, or above the glass dome. Thin
 * it at close quarters to leave a clear sight of the chalk itself. */
static void plume(struct Frame* f, int r, int x, int y, int z){
  int far = fx_near_hypot(pl.x-x,pl.z-z)>>FIX_SHIFT;
  if (far <= 9 || pl.y < 38*FIX_ONE) return;
  int pulse = beat(r);
  for (int j = 0; j < 16 && f->spots < SPOTS_MAX; ++j){
    int h = y + j*(r == 3 ? 63000 : 135000) + (fx_sin(g_ticks*8+j*380)>>1);
    glint(f,x,h,z,147-j*6+pulse/6,0xFC6);
    struct Spot* p = &f->spot[f->spots-1];
    p->glow = (short)fx_min(1+(far-9)/6,4-j/6+pulse/94);
    /* At sea level the overhanging lip hides the entire crest. Let the
     * upper haze show the way through the last course of rock from afar. */
    if (r == 3 && far > 32 && pl.y < 80*FIX_ONE && j >= 4) p->over = 1;
  }
}

/* Lift beads from the crack itself, then break the surface in a
 * widening ring. The bubbles remain visible to a diver below. */
static void bubbles(struct Frame* f, int boiling){
  int z = 45*FIX_ONE+FIX_HALF;
  if (fx_abs(pl.z-z) > 50*FIX_ONE || fx_abs(pl.x-WELL_X) > 50*FIX_ONE ||
      world_get(120,35,45) != BLOCK_CHALK) return;
  for (int i = 0; i < 14; ++i){
    int t = (g_ticks+i*13)%180;
    int a = i*733 + t*11;
    glint(f,WELL_X+fx_cos(a)/4,36*FIX_ONE+t*2900,z+fx_sin(a)/4,5+i%5, i&1 ? 0xFFF : 0xFD8);
  }
  if (!boiling) return;
  for (int i = 0; i < 32; ++i){
    int a = i*128 + g_ticks*2;
    int t = (g_ticks+i*37)%60;
    int radius = 2*FIX_ONE + t*1100;
    glint(f,WELL_X+fx_mul(fx_cos(a),radius),SEA_LEVEL*FIX_ONE+6000+t*(60-t)*32,
          z+fx_mul(fx_sin(a),radius),8+t/8,i&1 ? 0xFFF : 0xFC8);
  }
}

/* Carry the three high lights into the same patch of water. The
 * short trails repeat quietly, so someone arriving late sees the dive. */
static void downlight(struct Frame* f){
  if ((HERE->suns & 14) != 14 || (HERE->suns & 1) || pl.y < 35*FIX_ONE) return;
  int far = fx_abs(pl.x-WELL_X) + fx_abs(pl.z-137*FIX_ONE) > 50*FIX_ONE;
  for (int r = -1; r <= 1; ++r){
    for (int i = 0; i < 16; ++i){
      int t = (g_ticks + 144 - i*3)%144;
      if (t > 120) continue;
      int x = WELL_X + r*3277*fx_max(0,120-t*3/2) + t*270;
      int y = 55*FIX_ONE + FIX_HALF - t*7900;
      int z = 134*FIX_ONE + 12000 + fx_min(3*FIX_ONE,t*2850);
      int size = (far ? 62 : 15) - i*(far ? 3 : 1);
      if (size > 1) glint(f,x,y,z,size,i < 4 ? 0xFFF : 0x6EF);
    }
  }
  for (int i = 0; i < 18; ++i){
    int a = g_ticks*8 + i*228;
    glint(f,121*FIX_ONE+fx_cos(a),44*FIX_ONE+FIX_HALF+fx_sin(a*3)/9,
          137*FIX_ONE+fx_sin(a),far ? 36 : 6,i%3 ? 0x7EF : 0xFFF);
  }
}

/* A broken line of foam travels down the twelve gauges. Only mark a
 * real surface, so the ring disappears behind masonry and on dry land. */
static void tide(struct Frame* f){
  if (level <= sinking || !in_well()) return;
  int radius = sinking == 35 ? 11 : sinking == 25 ? 14 : 17;
  for (int i = 0; i < 72; ++i){
    int a = i*(ANGLE_MASK+1)/72 + g_ticks*2;
    int x = WELL_X+fx_cos(a)*radius;
    int z = WELL_Z+fx_sin(a)*radius;
    if (is_wet(x,level*FIX_ONE-FIX_HALF,z))
      glint(f,x,level*FIX_ONE+fx_sin(a*6)/8,z,i%3 ? 12 : 22,0xBFF);
  }
}

/* A refusal pulses only the lit panes, with one answering ring per
 * unopened drain. Let it show through the glass from either side. */
static void blink(struct Frame* f){
  if (pl.y > 22*FIX_ONE || !in_well()) return;
  for (int i = drained; i < DRAINS; ++i){
    int x = WELL_X + (i-1)*FIX_ONE;
    int y = 10*FIX_ONE+FIX_HALF;
    int z = 123*FIX_ONE+4000;
    int t = (2*TICKS-refused)%40;
    if (world_get(119+i,10,122) == BLOCK_OLD_WINDOW)
      glint(f,x,y,z,refused ? 30-t/2 : 9,0xFB4);
    if (!refused) continue;
    /* From directly under the lintel, the panes are above the field
     * of view. Repeat their pattern at the height of the seated head. */
    if (f->spots < SPOTS_MAX){
      glint(f,WELL_X+(i-1)*29000,8*FIX_ONE-t*900,121*FIX_ONE,11-t/5,0xFB4);
      f->spot[f->spots-1].over = 1;
    }
    for (int j = 0; j < 10 && f->spots < SPOTS_MAX; ++j){
      int a = j*410;
      glint(f,x+fx_mul(fx_cos(a),9000+t*600),y+fx_mul(fx_sin(a),9000+t*600),
            z,6,0xFFF);
      f->spot[f->spots-1].over = 1;
    }
  }
}

/* The dark crosses keep time with their sources. A live one holds
 * steady even after the wheel and its returning flash have stopped. */
static void signals(struct Frame* f){
  if (pl.z >= 132*FIX_ONE){
    for (int r = 1; r <= 3 && f->spots < SPOTS_MAX; ++r){
      int live = HERE->suns & (1<<r);
      int pulse = beat(r);
      int x = WELL_X+(r-2)*6*FIX_ONE;
      glint(f,x,55*FIX_ONE+FIX_HALF,134*FIX_ONE+9000,live ? 76 : 36+pulse/8,0xFEA);
      f->spot[f->spots-1].glow = (short)(live ? 8 : 1+pulse/90);
    }
  }
  reflections(f);
  if (!(HERE->suns & 4)){
    bubbles(f,HERE->suns & 2);
    if (HERE->suns & 2) plume(f,2,WELL_X,SEA_LEVEL*FIX_ONE,45*FIX_ONE+FIX_HALF);
  } else if (!(HERE->suns & 8)){
    plume(f,3,194*FIX_ONE+FIX_HALF,100*FIX_ONE,130*FIX_ONE+FIX_HALF);
  }
}

/* Give the moving column a foot visible from the quay and to swimmers.
 * A ring of foam rises and breaks around the landing, then falls back. */
static void foam(struct Frame* f, int z){
  if (pl.y > 59*FIX_ONE || fx_abs(pl.x-180*FIX_ONE) > 28*FIX_ONE ||
      fx_abs(pl.z-z*FIX_ONE) > 28*FIX_ONE || !water_runs(180,45,z)) return;
  for (int j = 0; j < 24; ++j){
    int a = j*171 + g_ticks*3;
    int t = (g_ticks+j*17)%48;
    int radius = FIX_ONE + t*1100;
    int x = 180*FIX_ONE + fx_mul(fx_cos(a),radius);
    int h = 45*FIX_ONE + t*(48-t)*180;
    int v = (z+1)*FIX_ONE + fx_mul(fx_sin(a),radius);
    glint(f,x,h,v,6+(t>>2),j & 1 ? 0xFFF : 0xFB5);
  }
}

/* Two bright threads climb the glass side of each shaft. Near the
 * swimmer, smaller bubbles halfway between them keep the current visible
 * even when looking straight into the rock. Flow can look like WATER
 * once a column has filled, so check the running cells themselves. */
static void upstream(struct Frame* f, int z){
  foam(f,z);
  int near = fx_abs(pl.x-180*FIX_ONE) < 6*FIX_ONE && fx_abs(pl.z-(z+1)*FIX_ONE) < 6*FIX_ONE;
  for (int i = 0; i < (near ? 4 : 2); ++i){
    for (int j = 0; j < 27; ++j){
      int y = 45*FIX_ONE + ((g_ticks%540 + j*20 + i*7)%540)*FIX_ONE/10;
      if (near && fx_abs(y-pl.y) > 15*FIX_ONE) continue;
      int a = g_ticks*15 + j*750 + i*950;
      int x = 180*FIX_ONE + (i < 2 ? 54000 : -49000) + fx_sin(a)/8;
      int v = (z+(i & 1))*FIX_ONE + FIX_HALF + fx_cos(a)/6;
      if (!water_runs(x >> FIX_SHIFT,y >> FIX_SHIFT,v >> FIX_SHIFT)) continue;
      for (int k = 0; k < 3; ++k)
        glint(f,x,y-k*22700,v,near ? 4-k : 18-k*3,k ? 0x7EF : 0xFFF);
    }
  }
}

/* Put flares just outside the two eyes of the open jaw. The bubbles
 * move along the locked line and stop at its first dry cell. */
static void warning(struct Frame* f){
  int c = fx_cos(eel->yaw);
  int s = fx_sin(eel->yaw);
  for (int side = -1; side <= 1; side += 2){
    int x = eel->x + c - side*s*5/8;
    int z = eel->z + s + side*c*5/8;
    int y = eel->y + 56000;
    glint(f,x,y,z,44 + (fx_sin(g_ticks*110)>>12),0xF82);
    glint(f,x,y,z,12,0xFFF);
  }
  if (eel->state != E_WARN) return;
  for (int i = 2; i <= RUSH_TICKS; ++i){
    int x = eel->x + eel_vx*i;
    int y = eel->y + eel_vy*i;
    int z = eel->z + eel_vz*i;
    if (!is_wet(x,y,z)) break;
    if ((g_ticks/2+i)%3) continue;
    int a = g_ticks*47 + i*340;
    glint(f,x-fx_mul(s,fx_cos(a))/6,y+fx_sin(a)/6,z+fx_mul(c,fx_cos(a))/6,6,0xFFF);
    glint(f,x,y,z,6,0xFA4);
  }
}

/* Model segments follow the actual path rather than aiming through a pier. */
void sea_draw(struct Frame* f){
  if (rising >= 66 && diver){
    int c = fx_cos(diver->yaw);
    int s = fx_sin(diver->yaw);
    int y = diver->y + (rising < 91 ? 56000 : 98500);
    glint(f,diver->x+c/2-s/3,y,diver->z+s/2+c/3,16,0xFC6);
  }
  signals(f);
  downlight(f);
  tide(f);
  blink(f);
  if (answer){
    for (int r = -1; r <= 1; ++r){
      if ((HERE->suns & 14) && !(HERE->suns & (1 << (r + 2)))) continue;
      int x = WELL_X + r * 6 * FIX_ONE;
      int a = 36 * answer;
      glint(f, x + fx_cos(a)*2, 55*FIX_ONE + FIX_HALF + fx_sin(a)*2,
            134 * FIX_ONE, 80, 0xBFF);
    }
  }
  if (pl.x > 150*FIX_ONE){
    upstream(f,121);
    upstream(f,138);
  }
  if (!eel) return;
  if (drained < DRAINS && plugs[drained]){
    struct Mark* p = plugs[drained];
    for (int i = 0; i < 6; ++i){
      int a = g_ticks * 9 + i * 683;
      glint(f, p->x + FIX_HALF + fx_cos(a), p->y + FIX_ONE + 14000, p->z + FIX_HALF + fx_sin(a), 11, 0x6DF);
    }
  }
  if (eel->state == E_WARN || eel->state == E_FIELD) warning(f);
  if (eel->state == E_TURN){
    int t = eel->timer;
    for (int i = 0; i < 32; ++i){
      int a = i*128;
      int r = 17000+t*3900;
      int x = hiss_x+fx_mul(fx_cos(a),r);
      int z = hiss_z+fx_mul(fx_sin(a),r);
      int y = hiss_y+5000+(i%4)*13000+t*700;
      glint(f,x,y,z,18-t/3,i%3 ? 0xFFF : 0x6EF);
    }
  }
  if (eel->state == E_FIELD){
    for (int i = 0; i < 48; ++i){
      int a = i * 85 + g_ticks * 6;
      int r = 3 + i % 4 * 3;
      int x = pl.x + fx_cos(a) * r;
      int z = pl.z + fx_sin(a) * r;
      if (is_wet(x, field_y, z)) glint(f, x, field_y, z, 6 + eel->timer / 3, 0xFF6);
    }
  }
  int warn = eel->state == E_FIELD ? EEL_SEGMENTS : eel->state == E_WARN ? eel->timer / 4 : eel->state == E_RUSH ? EEL_SEGMENTS : -1;
  for (int i = EEL_SEGMENTS; i >= 0; --i){
    if (f->models == DRAWN_MODELS) return;
    int at = (trail_at - i * EEL_GAP) & (TRAIL - 1);
    int next = (trail_at - (i > 0 ? i - 1 : 0) * EEL_GAP) & (TRAIL - 1);
    struct ModelDraw* m = &f->model[f->models];
    f->models += 1;
    m->model = i == 0 ? MODEL_EEL_HEAD : i == EEL_SEGMENTS ? MODEL_EEL_TAIL : MODEL_EEL_BODY;
    m->pose = (short)(i == 0 ? (eel->state == E_RUSH ? POSE_EEL_HEAD_BITE : warn >= 0 ? POSE_EEL_HEAD_OPEN : POSE_EEL_HEAD_SHUT) : (i <= warn || (seen < TICKS/3 && (i + g_ticks/7) % 5 < 2)));
    m->x = trail_x[at];
    m->y = trail_y[at] - FIX_HALF;
    m->z = trail_z[at];
    m->yaw = i == 0 ? eel->yaw : (short)fx_atan2(trail_z[next] - trail_z[at], trail_x[next] - trail_x[at]);
    m->hue = HUE_OWN;
    m->bright = (short)(warn >= 0 ? 210 : seen < TICKS/3 ? 180 : 105);
    if (f->spots < SPOTS_MAX && (i == 0 || (i & 1))){
      struct Spot* s = &f->spot[f->spots];
      f->spots += 1;
      s->x = trail_x[at];
      s->y = trail_y[at] + FIX_HALF;
      s->z = trail_z[at];
      s->size = (short)(i <= warn ? 26 : seen < TICKS/3 ? 18 : 10);
      s->colour = (short)(warn >= 0 ? 0xFB4 : 0x6EF);
      s->glow = (short)(i <= warn ? 7 : 3);
      s->over = 0;
    }
  }
}
