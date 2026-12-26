#ifndef CLEAVE_REGIONS_H
#define CLEAVE_REGIONS_H

/* Written by tools/regions.py: the regions of the game and their numbers. */

/* What the game knows about a region without reading its file. */
struct Region {
  char* name;                        /* of its file in data/ */
  char* title;                       /* or an empty string */
  int realm;
  int music;                         /* MUSIC_*, or 0 for that of its realm */
  int layers;                        /* the parts of it that play, bits */
  int finds;                         /* what there is to find: MEMORY_READ, MEMORY_KEPT */
};
extern struct Region region_list[82];
extern int region_count;

/* All of their numbers, in the order in which somebody meets them. */
extern int region_order[82];

/* Append a region's file name in data/ to an empty string. */
void region_path(char* to, int region, char* ending);

#define REALM_IDLE 0
#define REALM_HOTEL 1
#define REALM_WHEEL 2
#define REALM_STATION 3
#define REALM_KERNEL 4
#define REALM_HUB 5
#define REALM_BRIDGE 6
#define REALMS 7

#define REGION_P2_ONE_HALF 0
#define REGION_P3_TWO_HALVES 1
#define REGION_P4_YOU_FIRST 2
#define REGION_IDLE_LOOP 3
#define REGION_IDLE_GARDEN 4
#define REGION_IDLE_LANDING 5
#define REGION_H1_DO_DROP_IN 6
#define REGION_H2_AFTER_YOU 7
#define REGION_H3_EXCESS_BAGGAGE 8
#define REGION_H4_LONG_HALL 9
#define REGION_HOTEL_LOBBY 10
#define REGION_HOTEL_CORRIDOR 11
#define REGION_HOTEL_LOUNGE 12
#define REGION_H_LAST 13
#define REGION_W1_WATCH_YOUR_STEP 14
#define REGION_W2_OTHER_PEOPLES_DOORS 15
#define REGION_W3_UPSTAIRS_NEIGHBOURS 16
#define REGION_W4_MIND_YOUR_HEAD 17
#define REGION_WHEEL_GARDEN 18
#define REGION_WHEEL_SPOKE 19
#define REGION_WHEEL_PORCH 20
#define REGION_S1_ONE_MOMENT 21
#define REGION_S2_SNOWDRIFT 22
#define REGION_S3_LEISURE 23
#define REGION_S4_BETWEEN_FLOORS 24
#define REGION_S5_TICKET_GATE 25
#define REGION_S6_GHOST_WEIGHT 26
#define REGION_S7_DEAD_RECKONING 27
#define REGION_S8_SKYHOOK 28
#define REGION_S9_RETURN_TICKET 29
#define REGION_S_CALL 30
#define REGION_S10_SKIPPING_STONE 31
#define REGION_S11_BOOTSTRAP 32
#define REGION_S12_FLOORLESS 33
#define REGION_STATION_HALL 34
#define REGION_STATION_PLATFORM 35
#define REGION_STATION_WAITING 36
#define REGION_K1_SECOND_PERSON 37
#define REGION_K2_PILLAR 38
#define REGION_K10_THE_ONE_WHO_WAITS 39
#define REGION_K3_COUNTER 40
#define REGION_K4_BLIND_SIDE 41
#define REGION_K5_QUARTER_TURN 42
#define REGION_K6_AGAIN 43
#define REGION_K7_WHAT_HE_TAKES 44
#define REGION_KERNEL_LANDING 45
#define REGION_KERNEL_OFFICE 46
#define REGION_KERNEL_DESK 47
#define REGION_HUB_HALL 48
#define REGION_H5_STAIRWELL 49
#define REGION_H6_WINTER_GARDEN 50
#define REGION_H7_UNDER_GLASS 51
#define REGION_H8_HIGH_GALLERY 52
#define REGION_H9_LONG_WAY_ROUND 53
#define REGION_W5_CLIMBING_BEAN 54
#define REGION_W6_LAUNDRY_DAY 55
#define REGION_B_ROSE 56
#define REGION_B_GREEN 57
#define REGION_B_ICE 58
#define REGION_K8_SHOULDERS 59
#define REGION_W7_STEPPING_STONE 60
#define REGION_B1_BOTH 61
#define REGION_B2_LETTERBOX 62
#define REGION_K9_HALF_SCALE 63
#define REGION_W8_PICTURE_HOOK 64
#define REGION_B3_LEVEL 65
#define REGION_K11_HOLD_STILL 66
#define REGION_H10_I_INSIST 67
#define REGION_H11_WITHOUT_A_STAIR 68
#define REGION_K12_REFLECTION 69
#define REGION_H12_LUGGAGE_FIRST 70
#define REGION_B4_KEPT 71
#define REGION_W9_HOLD_YOUR_BREATH 72
#define REGION_W10_NOTE_TO_SELF 73
#define REGION_B5_UNDER 74
#define REGION_B6_ROUND 75
#define REGION_W11_SUNNY_SIDE_UP 76
#define REGION_W12_PRESERVES 77
#define REGION_W13_HEAD_OVER_HEELS 78
#define REGION_W_LOCK 79
#define REGION_HUB_HERE 80
#define REGION_K_RELAY 81

/* Where a new game begins, and the place behind the title (tools/links.py). */
#define REGION_START 3
#define REGION_TITLE 48

/* The last rooms of the realms, or the number of no region. */
#define REGION_HOTEL_END 13
#define REGION_WHEEL_END 79
#define REGION_STATION_END 30

#define LOG_LINES 39

#endif
