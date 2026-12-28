/* Roads: opening the file of a region, and the way from a road's own coordinates into the world.
 *
 * Between two samples the middle of a road is the cubic curve that has their places and their
 * directions, so that nothing jerks at sixty metres a second although a sample stands only
 * every four metres. The axes go over in a straight line and are brought back to length. */
#include "../crt/string.h"
#include "road.h"
#include "plat.h"
#include "texture.h"

#ifdef HOST_BUILD
struct Region g_region;              /* on the machine in hot.s */
#endif

int region_take_over(void* file, int bytes){
  struct RoadHeader* h = (struct RoadHeader*)file;
  char* at = (char*)file;
  if (!h || bytes < 128 || h->magic != ROAD_MAGIC || h->version != ROAD_VERSION || h->bytes != bytes || h->ntex > TEXTURES_MAX) return -1;
  g_region.edges = (struct Edge*)(at + h->at_edges);
  g_region.samples = (struct Sample*)(at + h->at_samples);
  g_region.chunks = (struct Chunk*)(at + h->at_chunks);
  g_region.corners = (struct Corner*)(at + h->at_corners);
  g_region.faces = (struct Face*)(at + h->at_faces);
  g_region.groups = (struct Group*)(at + h->at_groups);
  g_region.see = (short*)(at + h->at_see);
  g_region.lamps = (struct Lamp*)(at + h->at_lamps);
  g_region.blocks = (struct Block*)(at + h->at_blocks);
  g_region.things = (struct Thing*)(at + h->at_things);
  g_region.names = at + h->at_names;
  textures_for(g_region.names, (int*)(at + h->at_tex), h->ntex);
  g_region.head = h;
  return 0;
}

char* region_name(int at){ return at < 0 ? "" : g_region.names + at; }

int region_edge(char* name){
  for (int i = 0; i < g_region.head->nedge; ++i) if (!strcmp(region_name(g_region.edges[i].name), name)) return i;
  return NONE;
}

int region_thing(char* name){
  for (int i = 0; i < g_region.head->nthing; ++i) if (!strcmp(region_name(g_region.things[i].name), name)) return i;
  return NONE;
}

#define SAMPLE_LONG M(SAMPLE_M)

int edge_length(int edge){ return (g_region.edges[edge].count - 1) * SAMPLE_LONG; }

/* A direction that is a little too short, brought back to 1 (one step of Newton's). */
static void lengthen(int* v){
  int square = (v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) >> 14;
  int k = (3 * DIR_ONE - square) >> 1;
  for (int i = 0; i < 3; ++i) v[i] = v[i] * k >> 14;
}

/* Use 26 fractional bits while bending the road. The high product is
 * signed and the low word is formed with unsigned arithmetic, just as
 * in FXMUL. The first argument can also be a 16.16 length. */
#define ARC_ONE 67108864
#define CURL_TO_ARC (ARC_ONE / DIR_ONE)
static int arc_product(int a, int b){
  return (int)(((unsigned)MULH(a,b) << 6) | (((unsigned)a * (unsigned)b) >> 26));
}

/* The sample on a pipe has two names for the seam. Use the same width
 * interpolation as road_lie, even when wrapping on the way into an edge. */
static int pipe_across(int edge, int along, int across){
  struct Edge* e = g_region.edges+edge;
  if (!(e->flags & EDGE_PIPE)) return across;
  along = fx_clamp(along, 0, edge_length(edge)-1);
  struct Sample* s = g_region.samples+e->first+along/SAMPLE_LONG;
  int unit = e->flags & EDGE_WIDE ? FIX_ONE / WIDE_PER_M : FIX_ONE / UNITS_PER_M;
  int t = (along % SAMPLE_LONG) / SAMPLE_M;
  int left = s->left * unit + FXMUL((s[1].left-s->left)*unit,t);
  int right = s->right * unit + FXMUL((s[1].right-s->right)*unit,t);
  if (across >= -left && across < right) return across;
  int width = left+right;
  across %= width;
  if (across < -left) across += width;
  if (across >= right) across -= width;
  return across;
}

/* Rotate the cross-section by a = distance * curvature. Use sin(a)/a
 * and (1-cos(a))/a, both continuous at zero, so even the first nonzero
 * curl code needs no reciprocal. Evaluate the two half-angle series
 * through order twelve, then use the double angle identities. */
static void curl_frame(struct Lie* lie, int* p, int across, int curl){
  int angle = FXMUL(across,curl);
  int half = angle / 2;
  int x = arc_product(half,half);
  int sinc = ARC_ONE;
  int cosine = ARC_ONE;
  for (int i = 12; i >= 2; i -= 2){
    sinc = ARC_ONE - arc_product(x/(i*(i+1)),sinc);
    cosine = ARC_ONE - arc_product(x/(i*(i-1)),cosine);
  }
  int lateral = arc_product(sinc,cosine);
  int rise = arc_product(half,arc_product(sinc,sinc));
  int dx = arc_product(across,lateral);
  int dz = arc_product(across,rise);
  int s = (arc_product(angle,lateral) + CURL_TO_ARC/2) >> 12;
  int c = (ARC_ONE - arc_product(angle,rise) + CURL_TO_ARC/2) >> 12;
  for (int k = 0; k < 3; ++k){
    int right = lie->right[k];
    int up = lie->up[k];
    p[k] += BYDIR(dx,right) + BYDIR(dz,up);
    lie->right[k] = (right*c + up*s) >> 14;
    lie->up[k] = (up*c - right*s) >> 14;
  }
  int bend = lie->bend;
  lie->bend = (bend*c + lie->lift*s) >> 14;
  lie->lift = (lie->lift*c - bend*s) >> 14;
}

/* Evaluate the road frame in user mode. Widened edges change the two
 * sample half-width scales alone. Convert before interpolation so even
 * fractional travel along a wide edge keeps full 16.16 precision. */
void road_lie(struct Lie* lie, struct Spot* at){
  struct Edge* e = &g_region.edges[at->edge];
  int along = fx_clamp(at->along, 0, (e->count - 1) * SAMPLE_LONG - 1);
  int i = along / SAMPLE_LONG;
  int t = (along - i * SAMPLE_LONG) / SAMPLE_M;        /* 0..65535 */
  struct Sample* a = &g_region.samples[e->first + i];
  struct Sample* b = a + 1;
  int s = t >> 2;                    /* the same in 2.14 */
  int bow = s * (DIR_ONE - s) >> 14;
  int from[3];
  int to[3];
  int p[3];
  int beyond = at->along - along;    /* off the end one goes on straight ahead */
  from[0] = a->x;
  from[1] = a->y;
  from[2] = a->z;
  to[0] = b->x;
  to[1] = b->y;
  to[2] = b->z;
  for (int k = 0; k < 3; ++k){
    int way = (to[k] - from[k]) * 256;
    int lead = a->ahead[k] * (4 * SAMPLE_M) - way;     /* what the direction says, against the way */
    int trail = way - b->ahead[k] * (4 * SAMPLE_M);
    p[k] = from[k] * 256 + FXMUL(way, t) + BYDIR(BYDIR(lead, DIR_ONE - s) + BYDIR(trail, s), bow);
    lie->ahead[k] = a->ahead[k] + ((b->ahead[k] - a->ahead[k]) * s >> 14);
    lie->up[k] = a->up[k] + ((b->up[k] - a->up[k]) * s >> 14);
  }
  lengthen(lie->ahead);
  lengthen(lie->up);
  lie->right[0] = (lie->ahead[1] * lie->up[2] - lie->ahead[2] * lie->up[1]) >> 14;
  lie->right[1] = (lie->ahead[2] * lie->up[0] - lie->ahead[0] * lie->up[2]) >> 14;
  lie->right[2] = (lie->ahead[0] * lie->up[1] - lie->ahead[1] * lie->up[0]) >> 14;
  int side_scale = (e->flags & EDGE_WIDE) ? FIX_ONE / WIDE_PER_M : FIX_ONE / UNITS_PER_M;
  lie->left_side = a->left * side_scale + FXMUL((b->left - a->left) * side_scale, t);
  lie->right_side = a->right * side_scale + FXMUL((b->right - a->right) * side_scale, t);
  lie->bend = a->bend + ((b->bend - a->bend) * s >> 14);
  lie->lift = a->lift + ((b->lift - a->lift) * s >> 14);
  lie->sample = t < FIX_HALF ? a : b;
  int across = pipe_across(at->edge,along,at->across);
  if (a->curl || b->curl){
    int curl = a->curl*CURL_TO_ARC + FXMUL((b->curl-a->curl)*CURL_TO_ARC,t);
    if (curl && across){
      curl_frame(lie,p,across,curl);
      across = 0;
    }
  }
  lie->x = p[0] + BYDIR(across, lie->right[0]) + BYDIR(at->over, lie->up[0]) + BYDIR(beyond, lie->ahead[0]);
  lie->y = p[1] + BYDIR(across, lie->right[1]) + BYDIR(at->over, lie->up[1]) + BYDIR(beyond, lie->ahead[1]);
  lie->z = p[2] + BYDIR(across, lie->right[2]) + BYDIR(at->over, lie->up[2]) + BYDIR(beyond, lie->ahead[2]);
}

void lie_axes(struct Lie* lie, int yaw, int* ahead, int* right){
  int c = fx_cos(yaw);
  int s = fx_sin(yaw);
  for (int k = 0; k < 3; ++k){
    ahead[k] = (lie->ahead[k] * c + lie->right[k] * s) >> 14;
    right[k] = (lie->right[k] * c - lie->ahead[k] * s) >> 14;
  }
}

int g_old_ways = 1;

/* The link that leads on from a place over one end of an edge, or NULL. */
static struct EdgeLink* link_from(int edge, int end, int across){
  struct EdgeLink* l = g_region.edges[edge].link[end];
  int at = TO_UNITS(across);
  struct EdgeLink* near = NULL;
  int gap = 0x7FFFFFFF;
  int others = 0;
  if (!g_old_ways) for (int i = 0; i < LINKS; ++i) others += l[i].edge >= 0 && !(g_region.edges[l[i].edge].flags & EDGE_OLD);
  for (int i = 0; i < LINKS; ++i){
    if (l[i].edge < 0 || (others && g_region.edges[l[i].edge].flags & EDGE_OLD)) continue;
    int off = at < l[i].from ? l[i].from - at : at > l[i].to ? at - l[i].to : 0;
    if (off < gap){
      gap = off;
      near = &l[i];
    }
  }
  return near;
}

/* Normalise the lateral coordinate even on ticks with no junction.
 * The link shift is in the departing frame, before any yaw reversal. */
int road_cross(struct Spot* at){
  at->across = pipe_across(at->edge,at->along,at->across);
  int length = edge_length(at->edge);
  if (at->along >= 0 && at->along <= length) return 0;
  int end = at->along > 0;
  int past = end ? at->along - length : -at->along;
  struct EdgeLink* l = link_from(at->edge, end, at->across);
  if (!l){
    at->along = end ? length : 0;
    return -1;
  }
  int across = at->across + FROM_UNITS(l->shift);
  at->edge = l->edge;
  at->along = l->into ? edge_length(l->edge) - past : past;
  at->across = pipe_across(at->edge,at->along,l->turned ? -across : across);
  if (l->turned) at->yaw = (at->yaw + ANGLE_HALF) & ANGLE_MASK;
  return 1;
}

int road_gap(struct Spot* from, struct Spot* to, int* across){
  int back = fx_cos(from->yaw) < 0;
  *across = 0;
  if (from->edge == to->edge){
    *across = back ? from->across - to->across : to->across - from->across;
    *across = pipe_across(from->edge,from->along,*across);
    return back ? from->along - to->along : to->along - from->along;
  }
  /* First over the end that lies ahead, then over the one behind; from each of them once more. */
  for (int side = 0; side < 2; ++side){
    struct Spot s = *from;
    int behind = back ^ side;        /* walking towards the beginning */
    int way = 0;
    for (int hop = 0; hop < 2; ++hop){
      int length = edge_length(s.edge);
      way += behind ? s.along : length - s.along;
      s.along = behind ? -1 : length + 1;
      int old = s.yaw;
      if (road_cross(&s) < 1) break;
      if (s.yaw != old) behind = !behind;
      if (s.edge != to->edge) continue;
      int ahead = way + (behind ? s.along - to->along : to->along - s.along);
      *across = fx_cos(s.yaw) < 0 ? s.across - to->across : to->across - s.across;
      *across = pipe_across(s.edge,s.along,*across);
      return side ? -ahead : ahead;
    }
  }
  return ROAD_FAR;
}
