/* What a player does on the old ring: drive beside the other one, and use at each place what is needed
 * there. `late` and `overlooks` of the bot are how well it holds its distance. */
#include "host.h"
#include "../../game.h"
#include "../../rival.h"
#include "bot.h"

void seven_bot(struct Input* in){
  static unsigned dice = 77;
  static int off;                    /* how far it is from where it should be, 16.16 m */
  struct Car* c = &me.car;
  struct Rival* r = &g_rival;
  struct Drive d;
  int back = fx_cos(c->course) < 0;
  char* road = region_name(g_region.edges[c->at.edge].name);
  int at = c->at.along >> 16;
  int most = drive_most(c, PULL(44)) * g_bot.pace / 100;
  int across = c->at.across;
  if (g_beats % 70 == 0) off = (fx_random(&dice, 200) - 100) * (g_bot.overlooks + 6) * 65;
  if (r->gap != ROAD_FAR){
    int ahead = -r->gap + off;       /* it is so far before us */
    int right = -r->aside;
    int there = c->at.across + (back ? -right : right);
    across = there + (right > 0 != back ? -CM(330) : CM(330));
    if (fx_abs(ahead) < M(30)) most = fx_min(most, r->car.v + ahead / 26);
    if (ahead > M(14) && c->bar > FIX_ONE / 5) in->held |= IN_RUSH;
  } else most = fx_min(most, SPEED(50));
  int l = c->lie.left_side - CM(130), rr = c->lie.right_side - CM(130);
  drive_follow(c, &d, rival_way(c, fx_clamp(across, -l, rr)), most);
  if (c->v < most) in->held |= IN_GAS;
  else if (c->v > most + SPEED(3)) in->held |= IN_BRAKE;
  if (c->air) in->held |= IN_DRIFT;                          /* glide */
  /* The bridge of light: from a little before it until its end. */
  int length = edge_length(c->at.edge) >> 16;
  if (road[0] == 'B' || (road[0] == 'W' && road[5] == '1' && length - at < 24)) in->held |= IN_FLASH;
  in->turn = d.steer ? d.steer : 1;
}
