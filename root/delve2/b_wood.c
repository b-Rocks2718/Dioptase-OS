/* Creatures of the Wood (b_wood.c): hand-trees, moons, and the Sun.
 *
 * - Trees: stand still and sway; reach down slowly (1 s, knuckles crack), grab whoever stands
 *   under them (`pl.held`), lift, inspect, and toss them (aiming up toward useful ledges when
 *   nearby); struck or burnt they let go; FIRE or SLEEP shuts their fist; HELLO makes them
 *   wave and never grab again (kind way).
 * - Moons: drift between the trees; drawn to light and hidden from by `pl.unseen`; gather
 *   light in their eyes (1 s) before sweeping a scorching stroke of light; a black shell
 *   slides round them so blows only hurt while open; DARK shuts their eyes to dream (kind way).
 * - The Sun: three stages (rolls, puts out crystal spikes, burns along a line); blows bounce
 *   off its crystal shell unless its eye is open; SLEEP when weary makes it set into day
 *   (kind way), or shattering it through its open eye ends the fight.
 */
#include "minds.h"
#include "nightmare.h"
#include "body.h"

/* Add a stroke of light to the frame (glow.c clips segments against the near plane). */
static void add_beam(struct Frame* f, int x0, int y0, int z0, int x1, int y1, int z1, int size, int colour){
  if (f->strokes >= STROKES_MAX) return;
  struct Stroke* s = &f->stroke[f->strokes++];
  s->x0 = x0;
  s->y0 = y0;
  s->z0 = z0;
  s->x1 = x1;
  s->y1 = y1;
  s->z1 = z1;
  s->size = (short)size;
  s->colour = (short)colour;
  s->over = 0;
  s->spare = 0;
}

/* =========================================================================
 * 1. HAND-TREES (BEAST_TREE)
 *    b->p[0]: 1 while currently holding the player
 *    b->p[1]: ticks left with fist shut (FIRE / SLEEP / recoil)
 *    b->p[2]: hp snapshot when hold began (so any strike makes it let go)
 *    b->p[3]: stone slot + 1 when demonstrating with a loose stone (0 none)
 *    b->p[4..5]: remembered resting (x, y) of the stone
 * ========================================================================= */
#define TREE_HOLD (MOOD_OWN + 0)
#define TREE_TOSS (MOOD_OWN + 1)
#define TREE_FIST (MOOD_OWN + 2)
#define TREE_STONE_REACH (MOOD_OWN + 3)
#define TREE_STONE_GRAB (MOOD_OWN + 4)
#define TREE_STONE_LOOK (MOOD_OWN + 5)
#define TREE_STONE_PUT (MOOD_OWN + 6)
#define TREE_WIND_TICKS 60           /* 1.0 s knuckle-cracking telegraph */

/* Release a held loose stone cleanly if this tree is holding one. */
static void tree_drop_stone(struct Beast* b){
  int slot = b->p[3] - 1;
  b->p[3] = 0;
  if (slot < 0 || slot >= LOOSE_MAX) return;
  struct Loose* s = &loose[slot];
  if (s->kind && s->held == beast_number(b) + 1){
    s->held = 0;
    s->asleep = 0;
    s->vx = 0;
    s->vy = 0;
    s->vz = 0;
  }
}

/* Find an unheld LOOSE_STONE within reach under this tree, or -1. */
static int tree_find_stone(struct Beast* b){
  for (int i = 0; i < LOOSE_MAX; ++i){
    struct Loose* s = &loose[i];
    if (s->kind != LOOSE_STONE || s->held) continue;
    if (fx_near_hypot(s->x - b->m.x, s->y - b->m.y) < M(4) &&
        fx_abs(s->z - b->m.z) < M(2)) return i;
  }
  return -1;
}

/* Release the player cleanly if this tree is holding them. */
static void tree_drop(struct Beast* b){
  tree_drop_stone(b);
  if (!b->p[0]) return;
  b->p[0] = 0;
  pl.held = 0;
  pl.m.vz = 2400;
  pl.m.ground = 0;
}

/* Choose a useful throw heading: up toward the Clearing hill or higher bluff when nearby. */
static int tree_throw_yaw(struct Beast* b){
  /* Valley Edge & Hill Slope trees toss upward toward the hill/Clearing (+Y). */
  if (b->m.x > -M(17) && b->m.x < M(17) && b->m.y < M(10)) return ANGLE_QUARTER;
  /* Seed Hollow bluff tree tosses west across the hollow; Swing Glade tosses toward the high shelf. */
  if (b->m.x > M(26) && b->m.y < 0) return ANGLE_HALF;
  if (b->m.x > M(28) && b->m.y >= M(8)) return fx_atan2(M(26) - b->m.y, M(52) - b->m.x);
  return b->yaw;
}

/* Step a hand-tree: swaying, stone demonstration, knuckle-cracking reach, lift, useful toss, or shut fist. */
void tree_think(struct Beast* b){
  if (b->mood == MOOD_DEAD){
    tree_drop(b);
    mind_dead(b, TREE_DIE_BACK, 0);
    return;
  }
  if (b->mood == MOOD_CALM){
    tree_drop(b);
    beast_stop(b);
    if (beast_far(b) < M(14)) beast_face(b, 260);
    beast_anim(b, TREE_WAVE, 12);
    return;
  }
  if (b->mood == MOOD_ALLY){
    tree_drop(b);
    beast_stop(b);
    beast_anim(b, TREE_WAVE, 16);
    return;
  }

  /* Shut-fist recovery after FIRE, SLEEP, or being struck while holding. */
  if (b->mood == TREE_FIST){
    tree_drop(b);
    beast_stop(b);
    beast_anim(b, TREE_SHUT, 12);
    if (b->p[1] > 0) b->p[1] -= 1;
    if (b->p[1] <= 0 && b->timer > 30) beast_mood(b, MOOD_REST);
    return;
  }

  beast_stop(b);

  if (b->mood == MOOD_REST || b->mood == MOOD_LOOK || b->mood == MOOD_HUNT){
    int sway = ((b->timer / 180 + b->thing) & 1) == 0;
    beast_anim(b, sway ? TREE_SWAY : TREE_STILL, 10);
    if (b->blind || b->wait) return;
    /* A tree with a loose stone at its foot (like TreeSafe at the entrance) demonstrates
     * playfully: reaches down, lifts the stone, turns it to look, and sets it down again. */
    int si = tree_find_stone(b);
    if (si >= 0){
      if (b->timer >= 90 && beast_far(b) < M(48)){
        b->p[3] = si + 1;
        b->p[4] = loose[si].x;
        b->p[5] = loose[si].y;
        beast_mood(b, TREE_STONE_REACH);
        sound_at(SFX_TREE_KNUCKLE, b->m.x, b->m.y, b->m.z + M(3), 170);
      }
      return;
    }
    if (!player_noticed()) return;
    int horiz = fx_near_hypot(pl.m.x - b->m.x, pl.m.y - b->m.y);
    int dz = pl.m.z - b->m.z;
    if (horiz < M(8) && fx_abs(dz) < M(3)) beast_face(b, 320);
    /* Reach down only when someone stands under the open hand (within 3.7 m). */
    if (horiz < CM(370) && dz > -M(1) && dz < M(3) && !pl.held){
      beast_mood(b, MOOD_WIND);
      sound_at(SFX_TREE_KNUCKLE, b->m.x, b->m.y, b->m.z + M(3), 230);
    }
  } else if (b->mood == TREE_STONE_REACH || b->mood == TREE_STONE_GRAB ||
             b->mood == TREE_STONE_LOOK || b->mood == TREE_STONE_PUT){
    int slot = b->p[3] - 1;
    if (slot < 0 || slot >= LOOSE_MAX || loose[slot].kind != LOOSE_STONE || b->burning || b->flash > 0){
      tree_drop_stone(b);
      beast_mood(b, b->burning || b->flash > 0 ? TREE_FIST : MOOD_REST);
      return;
    }
    struct Loose* s = &loose[slot];
    int base_yaw = fx_atan2(b->p[5] - b->m.y, b->p[4] - b->m.x);
    int hand[3];
    int dir[3];
    beast_spot(b, TREE_TAG_HAND_L, hand, dir);
    if (b->mood == TREE_STONE_REACH){
      if (s->held && s->held != beast_number(b) + 1){
        b->p[3] = 0;
        beast_mood(b, MOOD_REST);
        return;
      }
      beast_turn(b, fx_atan2(s->y - b->m.y, s->x - b->m.x), 420);
      beast_anim(b, TREE_REACH, 14);
      if (b->timer == 32) sound_at(SFX_TREE_KNUCKLE, b->m.x, b->m.y, b->m.z + M(3), 150);
      if (b->timer >= 58){
        beast_mood(b, TREE_STONE_GRAB);
        sound_at(SFX_TREE_GRAB, b->m.x, b->m.y, b->m.z + M(2), 160);
      }
    } else if (b->mood == TREE_STONE_GRAB){
      beast_anim(b, TREE_GRAB, 14);
      if (b->timer == 8){
        s->held = (short)(beast_number(b) + 1);
        s->asleep = 0;
        s->vx = 0;
        s->vy = 0;
        s->vz = 0;
      }
      if (s->held == beast_number(b) + 1){
        s->x += (hand[0] - s->x) / 3;
        s->y += (hand[1] - s->y) / 3;
        s->z += (hand[2] - CM(35) - s->z) / 3;
        s->zone = b->zone;
      }
      if (b->timer >= 28) beast_mood(b, TREE_STONE_LOOK);
    } else if (b->mood == TREE_STONE_LOOK){
      beast_anim(b, TREE_LIFT, 12);
      int look_yaw = (base_yaw + (fx_sin(b->timer * 560) >> 1)) & ANGLE_MASK;
      beast_turn(b, look_yaw, 280);
      s->x += (hand[0] - s->x) / 3;
      s->y += (hand[1] - s->y) / 3;
      s->z += (hand[2] - CM(35) - s->z) / 3;
      s->yaw = b->yaw;
      s->zone = b->zone;
      if (b->timer == 45) sound_at(SFX_TREE_SWAY, b->m.x, b->m.y, b->m.z + M(4), 120);
      if (b->timer >= 115) beast_mood(b, TREE_STONE_PUT);
    } else {
      beast_turn(b, base_yaw, 360);
      beast_anim(b, b->timer < 46 ? TREE_REACH : TREE_STILL, 14);
      if (b->timer < 46){
        s->x += (hand[0] - s->x) / 3;
        s->y += (hand[1] - s->y) / 3;
        s->z += (hand[2] - CM(35) - s->z) / 3;
        s->zone = b->zone;
      } else if (b->timer == 46){
        s->x = b->p[4];
        s->y = b->p[5];
        s->z = b->m.z + 512;
        s->vx = 0;
        s->vy = 0;
        s->vz = 0;
        s->held = 0;
        s->asleep = 0;
        b->p[3] = 0;
        sound_at(SFX_BARREL, s->x, s->y, s->z, 110);
      }
      if (b->timer >= 62) beast_mood(b, MOOD_REST);
    }
  } else if (b->mood == MOOD_WIND){
    beast_face(b, 420);
    beast_anim(b, TREE_REACH, 14);
    if (b->timer == 32){
      sound_at(SFX_TREE_KNUCKLE, b->m.x, b->m.y, b->m.z + M(3), 230);
      dust_burst(b->m.x, b->m.y, b->m.z + M(3), 0x456, 8, 1200);
    }
    int horiz = fx_near_hypot(pl.m.x - b->m.x, pl.m.y - b->m.y);
    if (!player_noticed() || horiz > CM(460)){
      beast_mood(b, MOOD_REST);
      return;
    }
    if (b->timer >= TREE_WIND_TICKS){
      beast_mood(b, MOOD_BLOW);
      sound_at(SFX_TREE_GRAB, b->m.x, b->m.y, b->m.z + M(2), 230);
    }
  } else if (b->mood == MOOD_BLOW){
    beast_anim(b, TREE_GRAB, 16);
    if (b->timer == 8){
      int horiz = fx_near_hypot(pl.m.x - b->m.x, pl.m.y - b->m.y);
      int dz = pl.m.z - b->m.z;
      if (horiz < CM(380) && dz > -M(1) && dz < M(3) && !pl.dead && !pl.skip && pl.dash <= 3 && !pl.held){
        if (pl.burning){
          /* Burning player scorches its palm: immediate recoil into shut fist. */
          b->burning = 180;
          b->p[1] = 300;
          sound_at(SFX_TREE_HURT, b->m.x, b->m.y, b->m.z + M(3), 230);
          beast_mood(b, TREE_FIST);
          return;
        }
        b->p[0] = 1;
        b->p[2] = b->hp;
        pl.held = 12;
        beast_mood(b, TREE_HOLD);
        return;
      }
    }
    if (b->timer >= 34){
      b->wait = 90;
      beast_mood(b, MOOD_REST);
    }
  } else if (b->mood == TREE_HOLD){
    beast_anim(b, TREE_LIFT, 14);
    /* Let go at once if struck, burning, or player died. */
    if (pl.dead || b->burning || b->flash > 0 || b->hp < b->p[2]){
      tree_drop(b);
      b->p[1] = 240;
      sound_at(SFX_TREE_HURT, b->m.x, b->m.y, b->m.z + M(3), 220);
      beast_mood(b, TREE_FIST);
      return;
    }
    pl.held = 12;
    int hand[3];
    int dir[3];
    beast_spot(b, TREE_TAG_HAND_L, hand, dir);
    pl.m.x += (hand[0] - pl.m.x) / 4;
    pl.m.y += (hand[1] - pl.m.y) / 4;
    pl.m.z += (hand[2] - CM(90) - pl.m.z) / 4;
    pl.m.vx = 0;
    pl.m.vy = 0;
    pl.m.vz = 0;
    pl.m.ground = 0;
    beast_turn(b, tree_throw_yaw(b), 420);
    if (b->timer == 40) sound_at(SFX_TREE_SWAY, b->m.x, b->m.y, b->m.z + M(4), 170);
    if (b->timer >= 84){
      beast_mood(b, TREE_TOSS);
      sound_at(SFX_TREE_GRAB, b->m.x, b->m.y, b->m.z + M(4), 220);
    }
  } else if (b->mood == TREE_TOSS){
    beast_anim(b, TREE_THROW, 16);
    if (b->timer == 10 && b->p[0]){
      int yaw = tree_throw_yaw(b);
      b->p[0] = 0;
      pl.held = 0;
      pl.m.vx = BYDIR(9200, fx_cos(yaw));
      pl.m.vy = BYDIR(9200, fx_sin(yaw));
      pl.m.vz = 11400;               /* high arc: useful lift up to terraces! */
      pl.m.ground = 0;
      pl.fell = 0;
      /* Gentle bump (1 quarter) unless feather-light; throws are also a way up. */
      if (!pl.feather) player_hurt(1, b->m.x, b->m.y, 0);
      sound_at(SFX_PUSH_HIT, b->m.x, b->m.y, b->m.z + M(4), 210);
    }
    if (b->timer >= 42){
      b->wait = 160;
      beast_mood(b, MOOD_REST);
    }
  }
}

/* Handle signs on a hand-tree: HELLO calms it to wave, FIRE/SLEEP shut its fist, BEFORE breaks a hold. */
int tree_answers(struct Beast* b, int sign, int by){
  (void)by;
  if (b->mood == MOOD_DEAD) return -1;
  if (sign == SIGN_HELLO){
    tree_drop(b);
    if (b->mood != MOOD_CALM) beast_calm(b);
    sound_at(SFX_TREE_WAVE, b->m.x, b->m.y, b->m.z + M(4), 220);
    return 1;
  }
  if (sign == SIGN_GOODBYE){
    tree_drop(b);
    b->wait = 180;
    if (b->mood < MOOD_CALM) beast_mood(b, MOOD_REST);
    sound_at(SFX_TREE_WAVE, b->m.x, b->m.y, b->m.z + M(4), 160);
    return 1;
  }
  if (sign == SIGN_FIRE){
    tree_drop(b);
    beast_hurt(b, 3, b->m.x, b->m.y, b->m.z);
    b->burning = 200;
    b->p[1] = 360;
    if (b->mood < MOOD_CALM) beast_mood(b, TREE_FIST);
    sound_at(SFX_TREE_HURT, b->m.x, b->m.y, b->m.z + M(3), 220);
    return 1;
  }
  if (sign == SIGN_SLEEP){
    tree_drop(b);
    b->asleep = 420;
    b->p[1] = 420;
    if (b->mood < MOOD_CALM) beast_mood(b, TREE_FIST);
    sound_at(SFX_SLEEP_HUSH, b->m.x, b->m.y, b->m.z + M(3), 180);
    return 1;
  }
  if (sign == SIGN_BEFORE && b->p[0]){
    tree_drop(b);
    beast_mood(b, MOOD_REST);
    return 1;
  }
  return -1;
}

/* =========================================================================
 * 2. MOONS (BEAST_MOON)
 *    b->p[0]: shell state: 0 = open (vulnerable), 1 = black shell shut (armoured)
 *    b->p[1]: shell phase timer
 *    b->p[2..4]: current gaze beam target (x, y, z) in 16.16 m
 *    b->p[5]: beam active flag (0 off, 1 gathering, 2 scorching beam!)
 * ========================================================================= */
#define MOON_WIND_TICKS 60           /* 1.0 s light gathering in eyes before beam */
#define MOON_BEAM_TICKS 92           /* ~1.5 s slow-following scorching beam */

/* Find nearest player-made light patch that draws a moon's gaze, or -1. */
static int moon_drawn_light(struct Beast* b){
  for (int i = 0; i < PATCHES_MAX; ++i){
    if (patches[i].kind != PATCH_LIGHT) continue;
    if (fx_near_hypot(patches[i].x - b->m.x, patches[i].y - b->m.y) < M(22)) return i;
  }
  return -1;
}

/* Custom moon noticing: player's glow/light draws them far; pl.unseen hides completely. */
static int moon_sees_player(struct Beast* b){
  b->seen_ago += 1;
  b->sees = 0;
  if (!player_noticed() || b->blind) return 0;
  int far = beast_far(b);
  int reach = pl.glow ? M(30) : pl.crouch ? M(11) : M(18);
  if (far > reach) return 0;
  int eye[3];
  int at[3];
  eye[0] = b->m.x;
  eye[1] = b->m.y;
  eye[2] = b->m.z + CM(170);
  at[0] = pl.m.x;
  at[1] = pl.m.y;
  at[2] = player_z(pl.eye - 8000);
  if (!clip_sees(eye, at)) return 0;
  b->sees = 1;
  b->seen_ago = 0;
  b->seen_x = pl.m.x;
  b->seen_y = pl.m.y;
  b->seen_z = pl.m.z;
  return 1;
}

/* Step a Moon: drifting toward lights, cycling its black shell, gathering gaze light, and sweeping a beam. */
void moon_think(struct Beast* b){
  int speed = g_beast[b->kind].speed;
  b->p[5] = 0;
  if (b->mood == MOOD_DEAD){
    mind_dead(b, MOON_BREAK, 1);
    return;
  }
  if (b->mood == MOOD_CALM){
    /* Kind way (DARK): shuts eyes and drifts dreaming. */
    beast_stop(b);
    b->p[0] = 1;
    b->m.vz = (b->home_z + (fx_sin(g_ticks * 280 + b->thing * 5000) >> 2) - b->m.z) / 16;
    beast_anim(b, MOON_DREAM, 10);
    return;
  }
  if (b->mood == MOOD_ALLY){
    b->p[0] = 0;
    mind_ally(b, MOON_LOOK, MOON_BEAM, 3);
    return;
  }

  int sees = moon_sees_player(b);
  int hover_z = b->home_z + (fx_sin(g_ticks * 360 + b->thing * 7000) >> 2);

  /* Cycle black shell open/closed while patrolling or resting (paused during HELLO truce). */
  if (b->mood <= MOOD_HUNT){
    if (b->wait <= 0) b->p[1] += 1;
    if (b->opened){
      b->p[0] = 0;
    } else if (b->p[0] == 1 && b->p[1] > 180){
      b->p[0] = 0;
      b->p[1] = 0;
      sound_at(SFX_MOON_SLIDE, b->m.x, b->m.y, b->m.z, 140);
    }
  }

  if (b->mood == MOOD_REST){
    int lp = moon_drawn_light(b);
    if (lp >= 0){
      /* Drawn to a nearby placed light patch. */
      beast_go(b, patches[lp].x, patches[lp].y, hover_z, speed);
      beast_turn(b, fx_atan2(patches[lp].y - b->m.y, patches[lp].x - b->m.x), 500);
    } else if (!mind_walk(b, speed * 2 / 3)){
      int a = g_ticks * 110 + b->thing * 13000;
      int tx = b->home_x + BYDIR(M(2), fx_cos(a));
      int ty = b->home_y + BYDIR(M(2), fx_sin(a));
      beast_go(b, tx, ty, hover_z, speed / 2);
      beast_turn(b, (a + ANGLE_QUARTER) & ANGLE_MASK, 260);
    }
    beast_anim(b, b->p[0] ? MOON_CRESCENT : ((b->timer / 150) % 4 == 0 ? MOON_BLINK : MOON_OPEN), 12);
    /* After a friendly HELLO truce (`b->wait > 0`), stay peaceful unless startled by bright light or struck! */
    if (sees && (b->wait <= 0 || pl.glow || b->flash > 0)){
      if (b->p[0]){
        b->p[0] = 0;
        b->p[1] = 0;
        sound_at(SFX_MOON_SLIDE, b->m.x, b->m.y, b->m.z, 175);
      }
      beast_mood(b, MOOD_LOOK);
      realm_beast(b, BEAST_NOTICED);
    }
  } else if (b->mood == MOOD_LOOK){
    beast_stop(b);
    b->m.vz = (hover_z - b->m.z) / 14;
    if (sees) beast_face(b, 480);
    else beast_turn(b, (b->yaw + 420) & ANGLE_MASK, 420);
    beast_anim(b, b->p[0] ? MOON_CRESCENT : MOON_LOOK, 12);
    /* Clearly pause to inspect (audible shell open + steady gaze) before turning hostile. */
    if (sees && b->timer > 72 && b->wait <= 0) beast_mood(b, MOOD_HUNT);
    else if (!sees && b->timer > 220) beast_mood(b, MOOD_REST);
  } else if (b->mood == MOOD_HUNT){
    if (!player_noticed() || b->seen_ago > 300){
      beast_mood(b, MOOD_LOOK);
      return;
    }
    int far = beast_far(b);
    if (far > M(10)){
      beast_go(b, b->seen_x, b->seen_y, hover_z, speed);
    } else {
      beast_stop(b);
      b->m.vz = (hover_z - b->m.z) / 12;
    }
    beast_face(b, 620);
    beast_anim(b, b->p[0] ? MOON_CRESCENT : MOON_LOOK, 14);
    /* Open shell and begin gathering gaze beam when in range and line of sight. */
    if (sees && !b->wait && far < M(16) && fx_abs(beast_angle(b)) < 5000){
      if (b->p[0]){
        b->p[0] = 0;
        b->p[1] = 0;
        sound_at(SFX_MOON_SLIDE, b->m.x, b->m.y, b->m.z, 170);
      }
      b->p[2] = pl.m.x;
      b->p[3] = pl.m.y;
      b->p[4] = player_z(CM(75));
      beast_mood(b, MOOD_WIND);
      sound_at(SFX_MOON_HUM, b->m.x, b->m.y, b->m.z, 230);
    }
  } else if (b->mood == MOOD_WIND){
    /* 1 second light-gathering telegraph in open eyes. */
    beast_stop(b);
    b->m.vz = (hover_z - b->m.z) / 12;
    b->p[0] = 0;
    b->p[5] = 1;
    beast_face(b, 550);
    beast_anim(b, b->timer < 12 ? MOON_WAX : MOON_LOOK, 16);
    if (player_noticed()){
      if (b->timer < 34){
        b->p[2] += (pl.m.x - b->p[2]) / 8;
        b->p[3] += (pl.m.y - b->p[3]) / 8;
        b->p[4] += (player_z(CM(70)) - b->p[4]) / 8;
      }
    } else {
      /* Player vanished with DARK mid-gather: abort! */
      beast_mood(b, MOOD_LOOK);
      return;
    }
    if (b->timer >= MOON_WIND_TICKS){
      beast_mood(b, MOOD_BLOW);
      sound_at(SFX_MOON_BEAM, b->m.x, b->m.y, b->m.z, 240);
    }
  } else if (b->mood == MOOD_BLOW){
    /* Scorching stroke of light that follows slowly and burns where it rests. */
    beast_stop(b);
    b->m.vz = (hover_z - b->m.z) / 14;
    b->p[0] = 0;
    b->p[5] = 2;
    beast_anim(b, MOON_BEAM, 16);
    if (player_noticed()){
      int dx = pl.m.x - b->p[2];
      int dy = pl.m.y - b->p[3];
      int dz = player_z(CM(65)) - b->p[4];
      int d = fx_max(fx_hypot(dx, dy), 1);
      int cap = 1100;                /* One dash clears a full sweep. */
      if (d > cap){
        b->p[2] += fx_mul(fx_div(dx, d), cap);
        b->p[3] += fx_mul(fx_div(dy, d), cap);
      } else {
        b->p[2] = pl.m.x;
        b->p[3] = pl.m.y;
      }
      b->p[4] += fx_clamp(dz, -1200, 1200);
      beast_turn(b, fx_atan2(b->p[3] - b->m.y, b->p[2] - b->m.x), 420);
    }
    /* Clip beam against walls and trees so cover blocks it cleanly. */
    int from[3];
    int to[3];
    int dir[3];
    struct Sweep s;
    beast_spot(b, MOON_TAG_EYES, from, dir);
    to[0] = b->p[2];
    to[1] = b->p[3];
    to[2] = b->p[4];
    clip_ray(&s, from, to, CLIP_WORLD);
    int hx = s.hit ? s.x : to[0];
    int hy = s.hit ? s.y : to[1];
    int hz = s.hit ? s.z : to[2];
    if (b->timer % 4 == 0){
      spark_new(hx, hy, hz, 0, 0, 1200, 18, 12, 0x7FF, SPARK_FLOAT);
    }
    if (b->timer % 24 == 6){
      patch_new(PATCH_FIRE, hx, hy, hz, b->zone, CM(80), 75, BY_BEAST);
    }
    if (!pl.dead && fx_near_hypot(pl.m.x - hx, pl.m.y - hy) < CM(125) && fx_abs(player_z(CM(70)) - hz) < CM(130)){
      player_hurt(2, b->m.x, b->m.y, 2600);
    }
    if (b->timer >= MOON_BEAM_TICKS || !player_noticed()){
      /* Slide black shell shut after attack. */
      b->p[0] = 1;
      b->p[1] = 0;
      b->wait = 140;
      sound_at(SFX_MOON_SLIDE, b->m.x, b->m.y, b->m.z, 180);
      beast_mood(b, MOOD_AFTER);
    }
  } else if (b->mood == MOOD_AFTER){
    beast_stop(b);
    b->m.vz = (hover_z - b->m.z) / 14;
    beast_anim(b, b->timer < 24 ? MOON_WANE : MOON_CRESCENT, 14);
    if (b->timer >= 60) beast_mood(b, MOOD_HUNT);
  }
}

/* Handle signs on a Moon: DARK calms it to dream, OPEN/LIGHT expose its shell, HELLO grants a 6 s truce. */
int moon_answers(struct Beast* b, int sign, int by){
  (void)by;
  if (b->mood == MOOD_DEAD) return -1;
  if (sign == SIGN_DARK){
    /* Kind way: DARK shuts its eyes and it dreams forever. */
    b->p[5] = 0;
    b->p[0] = 1;
    beast_calm(b);
    sound_at(SFX_SLEEP_HUSH, b->m.x, b->m.y, b->m.z, 220);
    return 1;
  }
  if (sign == SIGN_OPEN){
    b->p[0] = 0;
    b->p[1] = 0;
    b->opened = 360;
    sound_at(SFX_OPEN_LOCK, b->m.x, b->m.y, b->m.z, 210);
    return 1;
  }
  if (sign == SIGN_LIGHT){
    /* Light draws it and opens its gaze wide. */
    if (b->mood == MOOD_CALM) return 0;
    b->p[0] = 0;
    b->p[1] = 0;
    b->blind = 0;
    if (b->mood == MOOD_REST) beast_mood(b, MOOD_LOOK);
    return 1;
  }
  if (sign == SIGN_HELLO){
    if (b->mood == MOOD_CALM) return 0;
    /* Genuine peaceful truce: blinks gently, slides shell quiet, drifts calmly in MOOD_REST for 6 s;
     * will only wake again after a visible/audible MOOD_LOOK shift (or if startled by LIGHT/blow). */
    b->wait = 360;
    b->p[5] = 0;
    b->p[0] = 1;
    b->p[1] = 0;
    beast_anim(b, MOON_BLINK, 16);
    sound_at(SFX_MOON_SLIDE, b->m.x, b->m.y, b->m.z, 150);
    beast_mood(b, MOOD_REST);
    return 1;
  }
  if (sign == SIGN_GOODBYE){
    if (b->mood == MOOD_CALM) return 0;
    b->p[5] = 0;
    b->p[0] = 1;
    beast_mood(b, MOOD_REST);
    sound_at(SFX_MOON_SLIDE, b->m.x, b->m.y, b->m.z, 160);
    return 1;
  }
  return -1;
}

/* Deflect blows while the Moon's black shell is closed unless opened by OPEN. */
int moon_armour(struct Beast* b, int blows, int x, int y, int z){
  (void)x;
  (void)y;
  (void)z;
  /* Black shell turns blows away unless the moon is open (or opened by OPEN). */
  if (b->p[0] && !b->opened) return 0;
  sound_at(SFX_MOON_HURT, b->m.x, b->m.y, b->m.z, 200);
  return blows;
}

/* Draw a Moon's gathering eye glow, clipped scorching light beam, or quiet dreaming aura. */
void moon_adorn(struct Frame* f, struct Beast* b, int x, int y, int z){
  if (b->mood == MOOD_DEAD || b->burst) return;
  int eye[3];
  int dir[3];
  beast_spot(b, MOON_TAG_EYES, eye, dir);
  if (b->p[5] == 1){
    /* Gathering bright moon-light in the eyes during the 1 s telegraph. */
    int sz = 35 + b->timer * 2;
    glow_add(f, eye[0], eye[1], eye[2], sz, 0xDF9, GLOW_ROUND, 0);
    glim_add(f, eye[0], eye[1], eye[2], M(7), 160 + b->timer * 3, 240 + b->timer * 3, 300 + b->timer * 2, b->zone);
  } else if (b->p[5] == 2){
    /* Active scorching stroke of light from eyes to clipped target point. */
    struct Sweep s;
    int to[3];
    to[0] = b->p[2];
    to[1] = b->p[3];
    to[2] = b->p[4];
    clip_ray(&s, eye, to, CLIP_WORLD);
    int hx = s.hit ? s.x : to[0];
    int hy = s.hit ? s.y : to[1];
    int hz = s.hit ? s.z : to[2];
    add_beam(f, eye[0], eye[1], eye[2], hx, hy, hz, 38, 0x9FF);
    add_beam(f, eye[0], eye[1], eye[2], hx, hy, hz, 16, 0xFFF);
    glow_add(f, eye[0], eye[1], eye[2], 95, 0xDFF, GLOW_ROUND, 0);
    glow_add(f, hx, hy, hz, 85, 0x8EF, GLOW_ROUND, 0);
    glim_add(f, hx, hy, hz, M(6), 280, 340, 380, b->zone);
  } else if (b->mood == MOOD_CALM){
    glow_add(f, x, y, z + CM(180), 65, 0x742, GLOW_ROUND, 0);
  }
}

/* =========================================================================
 * 3. THE SUN (BEAST_SUN) — GREAT CREATURE OF THE WOOD
 *    b->p[0]: eye state: 1 = open (weak point!), 0 = crystal closed (armoured)
 *    b->p[1]: attack sequence counter (cycles beam -> spikes -> roll)
 *    b->p[2..4]: burning-line target (x, y, z)
 *    b->p[5]: attacks completed since the last amber eye
 *    b->p[6]: visual state (0 idle, 1 gathering beam, 2 burning line, 3 spikes out, 4 weary glow)
 *    b->p[7]: roll velocity heading / hit-once flag
 * ========================================================================= */
#define SUN_INTRO      (MOOD_OWN + 0)
#define SUN_WIND_BEAM  (MOOD_OWN + 1)
#define SUN_BEAM_GO    (MOOD_OWN + 2)
#define SUN_WIND_SPIKE (MOOD_OWN + 3)
#define SUN_SPIKE_GO   (MOOD_OWN + 4)
#define SUN_WIND_ROLL  (MOOD_OWN + 5)
#define SUN_ROLL_GO    (MOOD_OWN + 6)
#define SUN_WEARY      (MOOD_OWN + 7)
#define SUN_SETTING    (MOOD_OWN + 8)

/* Clearing arena bounds (16.16 m). */
#define ARENA_X 0
#define ARENA_Y M(22)
#define ARENA_Z (M(7) + CM(50))

/* Keep the two routes on the same rhythm. One Sun occupies the Clearing. */
static int sun_rests;
static int sun_damage;

/* Both learning the pattern and breaking the shell advance the tempo. */
static int sun_stage(struct Beast* b){
  if (b->hp <= 33 || sun_rests >= 4) return 3;
  if (b->hp <= 66 || sun_rests >= 2) return 2;
  return 1;
}

/* Keep the Sun cleanly inside the Clearing hilltop arena. */
static void sun_clamp_arena(struct Beast* b){
  if (b->m.x < -M(12)){ b->m.x = -M(12); if (b->m.vx < 0) b->m.vx = -b->m.vx; }
  if (b->m.x >  M(12)){ b->m.x =  M(12); if (b->m.vx > 0) b->m.vx = -b->m.vx; }
  if (b->m.y <  M(14)){ b->m.y =  M(14); if (b->m.vy < 0) b->m.vy = -b->m.vy; }
  if (b->m.y >  M(30)){ b->m.y =  M(30); if (b->m.vy > 0) b->m.vy = -b->m.vy; }
  if (b->m.z < ARENA_Z + CM(10)) b->m.z = ARENA_Z + CM(10);
  if (b->m.z > ARENA_Z + M(10)) b->m.z = ARENA_Z + M(10);
}

/* Fire a horizontal ring of crystal bolts during Spikes Out. */
static void sun_fire_ring(struct Beast* b, int count, int base_yaw){
  int at[3];
  int dir[3];
  at[0] = b->m.x;
  at[1] = b->m.y;
  at[2] = b->m.z + CM(180);
  for (int i = 0; i < count; ++i){
    int a = (base_yaw + i * (65536 / count)) & ANGLE_MASK;
    dir[0] = fx_cos(a);
    dir[1] = fx_sin(a);
    dir[2] = -1400;
    struct Shot* s = shot_new(SHOT_BOLT, SIGN_FIRE, BY_BEAST, at, dir, 10200);
    if (s){
      s->power = 3;
      s->life = 130;
      s->owner = (short)beast_number(b);
    }
  }
}

/* Step the three-stage Sun fight: burning line, radial spikes, arena roll, and weary amber windows. */
void sun_think(struct Beast* b){
  int stage = sun_stage(b);
  int speed = g_beast[b->kind].speed + (stage - 1) * 900;
  b->m.mind = MOVES_FREE;
  b->p[6] = 0;

  if (b->mood == MOOD_DEAD){
    beast_stop(b);
    b->p[0] = 0;
    b->m.vz = -1800;
    if (b->m.z < ARENA_Z) b->m.z = ARENA_Z;
    beast_anim(b, SUN_SINKS, 14);
    if (b->timer == 1){
      sound_at(SFX_SUN_SET, b->m.x, b->m.y, b->m.z + M(2), 255);
      spark_burst(b->m.x, b->m.y, b->m.z + M(2), 0x4FE, 48, 6000, 6);
    }
    if (b->timer > 90) b->burst = 1;
    return;
  }

  if (b->mood == MOOD_CALM){
    /* Setting gently: sinks softly then hands off to r_wood.c's rising ceiling sun. */
    beast_stop(b);
    b->p[0] = 0;
    beast_anim(b, SUN_ASLEEP, 10);
    if (b->timer > 40) b->kind = BEAST_NONE;
    return;
  }

  /* Initial wake from the mended shell. */
  if (b->mood == MOOD_REST || b->mood == MOOD_LOOK){
    sun_rests = sun_damage = 0;
    beast_mood(b, SUN_INTRO);
    b->m.x = b->px = ARENA_X;
    b->m.y = b->py = ARENA_Y;
    b->m.z = b->pz = ARENA_Z + CM(60);
    sound_at(SFX_SUN_OPEN, b->m.x, b->m.y, b->m.z + M(2), 255);
    return;
  }

  if (b->mood == SUN_INTRO){
    beast_stop(b);
    b->p[0] = 0;
    b->m.vz = (ARENA_Z + M(3) - b->m.z) / 16;
    beast_face(b, 600);
    beast_anim(b, b->timer < 50 ? SUN_COMES_TOGETHER : SUN_EYE_OPENS, 14);
    if (b->timer >= 85){
      b->p[0] = 1;
      beast_mood(b, MOOD_HUNT);
    }
    sun_clamp_arena(b);
    return;
  }

  if (b->mood == SUN_SETTING){
    /* Kind ending in progress: sinks softly with warm amber light, then sets into day. */
    beast_stop(b);
    b->p[0] = 0;
    b->p[6] = 4;
    b->m.vz = (ARENA_Z + M(1) - b->m.z) / 20;
    beast_anim(b, SUN_SINKS, 12);
    if (b->timer % 6 == 0){
      spark_new(b->m.x + fx_sin(b->timer * 5000) * 8, b->m.y + fx_cos(b->timer * 4000) * 8,
                b->m.z + M(2), 0, 0, 1400, 32, 14, 0x3BF, SPARK_FLOAT);
    }
    if (b->timer >= 85){
      beast_calm(b);
    }
    sun_clamp_arena(b);
    return;
  }

  /* Orbiting between attacks; picks next move or pauses weary when worn down. */
  if (b->mood == MOOD_HUNT){
    b->p[0] = 0;
    int ang = g_ticks * (140 + stage * 45);
    int tx = ARENA_X + BYDIR(M(6), fx_cos(ang));
    int ty = ARENA_Y + BYDIR(M(4), fx_sin(ang));
    int tz = ARENA_Z + M(3) + (fx_sin(g_ticks * 400) >> 2);
    beast_go(b, tx, ty, tz, speed);
    beast_face(b, 550);
    beast_anim(b, SUN_TURN, 14);
    sun_clamp_arena(b);

    int pause = stage == 3 ? 65 : stage == 2 ? 85 : 105;
    if (b->timer >= pause){
      /* Consume three attacks. Low health must never lock the eye in a loop. */
      if (b->p[5] >= 3){
        b->p[0] = 1;
        b->p[5] = 0;
        beast_mood(b, SUN_WEARY);
        sound_at(SFX_SLEEP_HUSH, b->m.x, b->m.y, b->m.z + M(2), 210);
        return;
      }
      sun_damage = 0;
      int pick = b->p[1] % 3;
      b->p[1] += 1;
      /* Stage 1 sticks to Burning Line + Spikes; Stages 2 & 3 unleash the heavy Roll! */
      if (pick == 2 && stage == 1) pick = 0;
      if (pick == 0){
        b->p[0] = 1;
        b->p[2] = pl.m.x;
        b->p[3] = pl.m.y;
        b->p[4] = ARENA_Z + CM(40);
        beast_mood(b, SUN_WIND_BEAM);
        sound_at(SFX_SUN_OPEN, b->m.x, b->m.y, b->m.z + M(2), 240);
      } else if (pick == 1){
        b->p[0] = 0;
        beast_mood(b, SUN_WIND_SPIKE);
        sound_at(SFX_SUN_SPIKES, b->m.x, b->m.y, b->m.z + M(2), 240);
      } else {
        b->p[0] = 0;
        b->p[7] = fx_atan2(pl.m.y - b->m.y, pl.m.x - b->m.x);
        beast_mood(b, SUN_WIND_ROLL);
        sound_at(SFX_SUN_ROLL, b->m.x, b->m.y, b->m.z + M(1), 240);
      }
    }
  } else if (b->mood == SUN_WIND_BEAM){
    /* Give the second line of the first sequence a slightly longer
     * warning. After five whole sequences, the eye tires. */
    int wind = 62 - 2 * stage;
    if (g_harder) wind = b->p[1] > 15 ? 72 : b->p[1] == 3 ? 45 : 40;
    beast_stop(b);
    b->p[0] = 1;
    b->p[6] = 1;
    b->m.vz = (ARENA_Z + M(3) - b->m.z) / 12;
    beast_face(b, 550);
    beast_anim(b, b->timer < 24 ? SUN_EYE_OPENS : SUN_LOOK, 14);
    /* Mark a fixed spot before release so even the first hit can be dodged. */
    if (b->timer < 34){
      b->p[2] += (pl.m.x - b->p[2]) / 10;
      b->p[3] += (pl.m.y - b->p[3]) / 10;
    }
    b->p[4] = ARENA_Z + CM(35);
    if (b->timer >= wind){
      beast_mood(b, SUN_BEAM_GO);
      sound_at(SFX_MOON_BEAM, b->m.x, b->m.y, b->m.z + M(2), 255);
    }
    sun_clamp_arena(b);
  } else if (b->mood == SUN_BEAM_GO){
    /* Burns along a sweeping line across the Clearing floor; eye stays open! */
    beast_stop(b);
    b->p[0] = 1;
    b->p[6] = 2;
    beast_anim(b, SUN_LOOK, 14);
    int dx = pl.m.x - b->p[2];
    int dy = pl.m.y - b->p[3];
    int d = fx_max(fx_hypot(dx, dy), 1);
    int track = 380 + stage * 110;
    if (d > track){
      b->p[2] += fx_mul(fx_div(dx, d), track);
      b->p[3] += fx_mul(fx_div(dy, d), track);
    }
    b->p[4] = ARENA_Z + CM(30);
    beast_turn(b, fx_atan2(b->p[3] - b->m.y, b->p[2] - b->m.x), 450);
    if (b->timer % 18 == 4){
      patch_new(PATCH_FIRE, b->p[2], b->p[3], ARENA_Z + CM(15), b->zone, CM(110), 46, BY_BEAST);
    }
    if (!pl.dead && fx_near_hypot(pl.m.x - b->p[2], pl.m.y - b->p[3]) < CM(150) && fx_abs(pl.m.z - ARENA_Z) < M(2)){
      player_hurt(5, b->m.x, b->m.y, 4000);
    }
    if (b->timer >= 96){
      b->p[5] += 1;
      beast_mood(b, MOOD_AFTER);
    }
    sun_clamp_arena(b);
  } else if (b->mood == SUN_WIND_SPIKE){
    /* 1.0 s telegraph before extending crystal spikes & firing radial ring. */
    beast_stop(b);
    b->p[0] = 0;
    b->p[6] = 3;
    b->m.vz = (ARENA_Z + M(2) - b->m.z) / 10;
    beast_anim(b, SUN_EYE_SHUTS, 14);
    if (b->timer >= 60){
      beast_mood(b, SUN_SPIKE_GO);
      sound_at(SFX_SUN_SPIKES, b->m.x, b->m.y, b->m.z + M(2), 255);
      sun_fire_ring(b, 5 + stage, b->yaw);
      ring_burst(b->m.x, b->m.y, b->m.z + M(2), 0x4FE, 750);
    }
    sun_clamp_arena(b);
  } else if (b->mood == SUN_SPIKE_GO){
    beast_stop(b);
    b->p[0] = 0;
    b->p[6] = 3;
    beast_anim(b, b->timer < 52 ? SUN_SPIKES_OUT : SUN_SPIKES_IN, 16);
    if (b->timer == 14 && beast_far(b) < CM(440)){
      player_hurt(4, b->m.x, b->m.y, 6800);
    }
    /* In a rematch the eye comes open just ten beats after the
     * second volley, while the player is still avoiding its points. */
    if ((g_harder || stage == 3) && b->timer == 38){
      sun_fire_ring(b, 6, b->yaw + 5461);
    }
    if (b->timer >= (g_harder ? 48 : 74)){
      b->p[5] += 1;
      b->p[0] = 1;
      beast_mood(b, MOOD_AFTER);
    }
    sun_clamp_arena(b);
  } else if (b->mood == SUN_WIND_ROLL){
    /* 1.0 s telegraph: sinks to floor, locks heading, revs up crystal roll. */
    beast_stop(b);
    b->p[0] = 0;
    b->m.vz = (ARENA_Z + CM(15) - b->m.z) / 8;
    if (b->timer < 37) b->p[7] = fx_atan2(pl.m.y - b->m.y, pl.m.x - b->m.x);
    beast_turn(b, b->p[7], 900);
    beast_anim(b, SUN_EYE_SHUTS, 16);
    if (b->timer % 6 == 0) dust_burst(b->m.x, b->m.y, ARENA_Z + CM(20), 0x5FB, 6, 2200);
    if (b->timer >= (g_harder ? 62 : 60) - 3 * stage){
      beast_mood(b, SUN_ROLL_GO);
      int roll_v = 8600 + stage * 900;
      b->m.vx = BYDIR(roll_v, fx_cos(b->p[7]));
      b->m.vy = BYDIR(roll_v, fx_sin(b->p[7]));
      b->m.vz = 0;
      sound_at(SFX_SUN_ROLL, b->m.x, b->m.y, b->m.z + M(1), 255);
      g_quake = fx_max(g_quake, 14);
    }
    sun_clamp_arena(b);
  } else if (b->mood == SUN_ROLL_GO){
    b->p[0] = 0;
    b->m.z = ARENA_Z + CM(15);
    beast_anim(b, SUN_ROLL, 20);
    if (b->timer % 12 == 0){
      patch_new(PATCH_FIRE, b->m.x, b->m.y, ARENA_Z + CM(15), b->zone, CM(95), 46, BY_BEAST);
    }
    if (!pl.dead && fx_near_hypot(pl.m.x - b->m.x, pl.m.y - b->m.y) < CM(245) && fx_abs(pl.m.z - ARENA_Z) < M(3)){
      player_hurt(5, b->m.x, b->m.y, 7600);
    }
    sun_clamp_arena(b);
    /* The low rim stops the charge. A rebound behind the player has no wind-up. */
    if (b->timer >= 78 || b->m.y <= M(14) || b->m.y >= M(30) || fx_abs(b->m.x) >= M(12)){
      b->p[5] += 1;
      b->p[0] = 1;
      beast_mood(b, MOOD_AFTER);
    }
  } else if (b->mood == MOOD_AFTER){
    /* Open-eye recovery window after each move. */
    beast_stop(b);
    b->p[0] = 1;
    b->m.vz = (ARENA_Z + M(2) - b->m.z) / 14;
    beast_face(b, 350);
    beast_anim(b, b->timer < 20 ? SUN_EYE_OPENS : SUN_LOOK, 12);
    if (b->timer >= (g_harder ? 98 : 72)) beast_mood(b, MOOD_HUNT);
    sun_clamp_arena(b);
  } else if (b->mood == SUN_WEARY){
    /* Weary window: hangs low, warm golden eye open. SLEEP now makes it set! */
    beast_stop(b);
    b->p[0] = 1;
    b->p[6] = 4;
    b->m.vz = (ARENA_Z + M(1) + CM(30) - b->m.z) / 14;
    beast_face(b, 220);
    beast_anim(b, SUN_LOOK, 8);
    if (b->timer % 18 == 0){
      spark_new(b->m.x, b->m.y, b->m.z + M(3), 0, 0, 1000, 34, 12, 0x3BF, SPARK_FLOAT);
    }
    if (b->timer >= 240){
      beast_mood(b, MOOD_HUNT);
    }
    sun_clamp_arena(b);
  }
}

/* Handle signs on the Sun: SLEEP on a weary amber eye advances the five-step setting route, OPEN exposes it. */
int sun_answers(struct Beast* b, int sign, int by){
  (void)by;
  if (b->mood == MOOD_DEAD || b->mood == MOOD_CALM || b->mood == SUN_SETTING) return 0;
  if (sign == SIGN_SLEEP){
    /* The low amber eye accepts one answer. A second word in flight
     * cannot skip the next turn, even late in the fight. */
    if (b->mood == SUN_WEARY){
      ++sun_rests;
      beast_mood(b, sun_rests >= 5 ? SUN_SETTING : MOOD_HUNT);
      sound_at(SFX_SUN_SET, b->m.x, b->m.y, b->m.z + M(2), 255);
      ring_burst(b->m.x, b->m.y, b->m.z + M(2), 0x3BF, 800);
    } else sound_at(SFX_SLEEP_HUSH, b->m.x, b->m.y, b->m.z + M(2), 200);
    return 1;
  }
  if (sign == SIGN_OPEN){
    b->p[0] = 1;
    b->opened = 200;
    sound_at(SFX_SUN_OPEN, b->m.x, b->m.y, b->m.z + M(2), 220);
    return 1;
  }
  if (sign == SIGN_HELLO || sign == SIGN_GOODBYE){
    /* Never pretend to accept a friendly greeting while winding up or striking! */
    if (b->mood != MOOD_HUNT) return 0;
    b->slowed = 90;
    b->p[0] = 1;
    beast_mood(b, MOOD_AFTER);
    sound_at(SFX_SUN_OPEN, b->m.x, b->m.y, b->m.z + M(2), 180);
    return 1;
  }
  return -1;
}

/* Gate Sun damage to open recovery, weary, or OPEN-exposed windows with a per-turn damage cap. */
int sun_armour(struct Beast* b, int blows, int x, int y, int z){
  (void)x;
  (void)y;
  (void)z;
  /* The crystal closes over the wound each turn. OPEN lets a volley
   * penetrate it. Without the word, just the tired eye is vulnerable. */
  if (b->mood != MOOD_AFTER && b->mood != SUN_WEARY && !b->opened) return 0;
  int limit = b->opened ? 5 : b->mood == SUN_WEARY ? 4 : 1;
  if (sun_damage >= limit) return 0;
  blows = fx_min(blows, limit - sun_damage);
  sun_damage += blows;
  sound_at(SFX_SUN_HURT, b->m.x, b->m.y, b->m.z + M(2), 230);
  if (blows >= 3 && b->mood != SUN_SETTING && b->mood != MOOD_DEAD){
    beast_anim(b, SUN_HIT, 16);
  }
  return blows;
}

/* Draw the Sun's gathering glare, sweeping burning beam, weary amber corona, or closed crystal aura. */
void sun_adorn(struct Frame* f, struct Beast* b, int x, int y, int z){
  if (b->mood == MOOD_DEAD || b->mood == MOOD_CALM || b->burst) return;
  int eye[3];
  int dir[3];
  beast_spot(b, SUN_TAG_EYES, eye, dir);
  if (b->p[6] == 1){
    /* Gathering beam in open eye. */
    glow_add(f, b->p[2], b->p[3], b->p[4], 95, 0x4FE, GLOW_ROUND, 0);
    int sz = 75 + b->timer * 3;
    glow_add(f, eye[0], eye[1], eye[2], sz, 0x4FE, GLOW_ROUND, 0);
    glim_add(f, eye[0], eye[1], eye[2], M(14), 220, 420, 180, b->zone);
  } else if (b->p[6] == 2){
    /* Active burning line across the Clearing floor. */
    add_beam(f, eye[0], eye[1], eye[2], b->p[2], b->p[3], b->p[4], 60, 0x4FE);
    add_beam(f, eye[0], eye[1], eye[2], b->p[2], b->p[3], b->p[4], 24, 0xFFF);
    glow_add(f, eye[0], eye[1], eye[2], 140, 0x6FF, GLOW_ROUND, 0);
    glow_add(f, b->p[2], b->p[3], b->p[4], 120, 0x3BF, GLOW_ROUND, 0);
    glim_add(f, b->p[2], b->p[3], b->p[4], M(10), 420, 320, 110, b->zone);
  } else if (b->p[6] == 3 || b->mood == SUN_WIND_ROLL){
    glow_add(f, eye[0], eye[1], eye[2], 165, 0x5FB, GLOW_ROUND, 0);
    glim_add(f, x, y, z + M(2), M(10), 140, 370, 300, b->zone);
  } else if (b->p[6] == 4){
    /* Warm amber weary / setting corona inviting SLEEP. */
    glow_add(f, x, y, z + M(2), 200, 0x3BF, GLOW_ROUND, 0);
    glim_add(f, x, y, z + M(2), M(16), 420, 290, 90, b->zone);
  } else if (b->p[0]){
    /* Open eye clearly glowing bright emerald-gold so player spots the weak point. */
    glow_add(f, eye[0], eye[1], eye[2], 90, 0x5FE, GLOW_ROUND, 0);
    glim_add(f, x, y, z + M(2), M(12), 140, 360, 150, b->zone);
  } else {
    /* Closed green crystal aura. */
    glow_add(f, x, y, z + M(2), 130, 0x3B5, GLOW_ROUND, 0);
  }
}
