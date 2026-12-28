/* The war: what each mission is called, where and when it begins, and which file it lives in. */
#include "mission.h"

/* name, brief, bonus goal, front, hour, x, y, over the ground, yaw, bronze, silver, gold (hundreds), boss, phases, specials */
struct MissionInfo g_missions[MISSION_SLOTS] = {
  {"", "", "", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {ARM_MISSILES, ARM_MISSILES}},
  {"SCRAMBLE", "THORNLINGS OVER FIRST LIGHT.\nGET UP THERE AND CLEAR THE SKY.", "FIVE IN A ROW", 1, 0, 1250, 3420, 90, 48, 105, 245, 360, 0, 5, {ARM_MISSILES, ARM_MISSILES}},
  {"HIGH WATER", "CRAWLERS BELOW THE LAKE.\nBOMB THE RIM AND FLOOD THE VALLEY.", "FIVE IN ONE FLOOD", 1, 0, 580, 4020, 120, 0, 110, 135, 155, 0, 3, {ARM_MISSILES, ARM_BOMBS}},
  {"THE RUNNER", "IT STOLE COLONY DATA AND RUNS FAST.\nBRING IT DOWN BEFORE THE FOREST.", "NEVER LET IT GET AWAY", 1, 1, 2500, 4600, 60, 205, 80, 130, 155, 0, 4, {ARM_MISSILES, ARM_BOMBS}},
  {"RAZOR", "THEIR ACE FEEDS AT THREE CLUTCHES.\nSTRIKE BEFORE HE HEALS.", "HE NEVER HEALS", 1, 1, 1500, 4300, 150, 270, 115, 170, 195, 1, 3, {ARM_MISSILES, ARM_BOMBS}},
  {"FIVE TOWERS", "THE THORN WANT THE TOWERS.\nBOMBS FROM THREE SIDES. HOLD THEM OFF.", "ALL FIVE STAND", 2, 1, 4300, 3000, 190, 90, 95, 135, 160, 0, 4, {ARM_MISSILES, ARM_BOMBS}},
  {"DRY DOCK", "OUR FLEET IS STRANDED.\nCUT A CHANNEL WITH TORPEDOES.", "FOUR DAMS IN 12 SECONDS", 2, 2, 3100, 3950, 120, 0, 120, 155, 195, 0, 3, {ARM_MISSILES, ARM_TORPEDO}},
  {"HIVE SHIP", "A HIVE SHIP ABOVE THE SEA WALL.\nKEEP IT OUT OF THE CITY.", "DROP IT ON THEIR CAMP", 2, 2, 4300, 2500, 260, 90, 130, 205, 240, 0, 4, {ARM_MISSILES, ARM_BOMBS}},
  {"THE STRIDER", "A THORN FORTRESS ON SIX LEGS.\nWATER SHORTS ITS SHIELDS. HIT THE JOINTS.", "A NEW SHELL FOR IT", 2, 3, 3000, 1980, 130, 352, 125, 175, 220, 1, 4, {ARM_MISSILES, ARM_BOMBS}},
  {"CENTIPEDE", "IT RUNS IN A TRENCH.\nSTOP IT BEFORE IT REACHES THE MOLE.", "THE HEAD INTO THE GAP", 3, 1, 2250, 1760, 105, 137, 100, 185, 250, 0, 3, {ARM_MISSILES, ARM_BOMBS}},
  {"MANTAS", "BREAK THEIR ARMOUR WITH BOMBS\nAND TORPEDOES. PROTECT THE MOLE.", "SHOOT OFF EVERY GUN", 3, 3, 5200, 1700, 120, 210, 120, 250, 405, 0, 3, {ARM_BOMBS, ARM_TORPEDO}},
  {"STILTS", "TWO SHARDS HIDE IN THE SURF.\nTHE NATIVES STAB AT WHAT GLITTERS.", "THREE THORN STABBED", 3, 2, 4780, 1560, 120, 188, 105, 160, 185, 0, 4, {ARM_MISSILES, ARM_BOMBS}},
  {"THE SHARDS", "TWO SHIPS. ONE MIND.\nBREAK THEIR LINK WITH WREN.", "CUT THE LINK", 3, 4, 3800, 1700, 220, 90, 115, 140, 165, 1, 3, {ARM_MISSILES, ARM_SWARM}},
  {"BELOW THE RADAR", "WHO FLIES HIGH IS SEEN.\nWHO IS SEEN IS SHOT AT.", "NEVER SEEN", 4, 3, 5420, 4590, 30, 311, 65, 150, 170, 0, 4, {ARM_MISSILES, ARM_BOMBS}},
  {"THE LANTERN", "SHE CARRIES THE LIGHT.\nGUARD HER THROUGH THE CALDERA.", "SHE NEVER GROWS DIM", 4, 5, 6900, 3800, 120, 200, 95, 270, 385, 0, 3, {ARM_MISSILES, ARM_BOMBS}},
  {"GREEN HALL", "THEY DRILL FOR THE VEIN.\nFLY IN. BREAK THE DRILL. FLY OUT.", "OUT WITH 5 SECONDS LEFT", 4, 4, 5400, 6130, 110, 0, 70, 90, 105, 0, 4, {ARM_MISSILES, ARM_BOMBS}},
  {"THE MAW", "THE PIT BITES. IT DOES NOT LIKE\nLAVA ANY MORE THAN YOU DO.", "A BOMB DOWN ITS THROAT", 4, 2, 5300, 5700, 160, 90, 50, 115, 140, 1, 3, {ARM_MISSILES, ARM_BOMBS}},
  {"HIVE WEATHER", "WILD DRONES SLEEP IN THE POOL.\nMAKE THEM BITE THE THORN.", "TEN KILLS BY THE HIVE", 5, 2, 1700, 6600, 160, 90, 180, 225, 260, 0, 4, {ARM_SWARM, ARM_MISSILES}},
  {"ICE BLOCK", "THEY KEEP THEIR FUEL COLD.\nTAKE THE SUN ALONG.", "FLOOD FOUR", 5, 2, 2400, 6830, 150, 155, 165, 205, 240, 0, 3, {ARM_LANCE, ARM_BOMBS}},
  {"THE CROWN", "RIDE THE SPINE THROUGH THE CLOUDS.\nBLIND THE CROWN AND CUT IT FREE.", "ALL TEN RINGS", 5, 7, 1530, 4000, 1520, 0, 150, 215, 255, 0, 4, {ARM_SWARM, ARM_MISSILES}},
  {"THE QUEEN", "SHE IS NOT ON THEIR SIDE.\nSHE IS NOT ON OURS.", "ONE BOMB, ONE CLUTCH", 5, 2, 1500, 7100, 160, 60, 155, 195, 225, 1, 3, {ARM_SWARM, ARM_BOMBS}},
  {"NIGHT ROADS", "THEIR SUPPLIES MOVE IN THE DARK.\nKEEP OUT OF THE LIGHTS.", "OUT OF THE LIGHT", 6, 7, 6300, 6350, 95, 30, 55, 70, 115, 0, 3, {ARM_BOMBS, ARM_MISSILES}},
  {"THE FORTRESS", "OPEN THE SPRING AND FIVE DAMS.\nTHE FLOOD TAKES THE TOWERS.", "ALL TEN BY WATER", 6, 4, 6040, 7880, 133, 180, 170, 210, 245, 0, 3, {ARM_TORPEDO, ARM_BOMBS}},
  {"THE WARDEN", "THE LAST GUARD BEFORE THE SEA.\nFIND OUT WHAT DRIVES HIM.", "NOT A SCRATCH", 6, 5, 3890, 7100, 220, 90, 120, 155, 175, 1, 3, {ARM_BOMBS, ARM_MISSILES}},
  {"LANDFALL", "BREAK THE DAM. BRING THE BARGES\nTHROUGH SEVEN SWELLS.", "NO BARGE TURNS BACK", 7, 6, 4300, 3700, 120, 270, 195, 260, 300, 1, 6, {ARM_TORPEDO, ARM_MISSILES}},
  {"THE LONG DAY", "ENDLESS WAVES OVER THE CITADEL.\nHOLD THE SKY FROM MORNING TO MORNING.", "", 2, 0, 4300, 3420, 145, 90, 0, 0, 0, 0, 0, {ARM_MISSILES, ARM_BOMBS}},
};

void scramble_open(void);
void scramble_beat(void);
void scramble_draw(struct Frame* f);

void mouthm_open(void);
void mouthm_beat(void);
void mouthm_draw(struct Frame* f);
void night_open(void);
void night_beat(void);
void night_draw(struct Frame* f);

void courier_open(void);
void courier_beat(void);
void courier_draw(struct Frame* f);

void tower_m_open(void);
void tower_m_beat(void);
void tower_m_draw(struct Frame* f);
void tower_m_shut(void);

void crown_open(void);
void crown_beat(void);
void crown_draw(struct Frame* f);
void crown_shut(void);

void five_open(void);
void five_beat(void);
void five_draw(struct Frame* f);

void below_open(void);
void below_beat(void);
void below_draw(struct Frame* f);

void stilts_open(void);
void stilts_beat(void);
void stilts_draw(struct Frame* f);

void cavern_open(void);
void cavern_beat(void);
void cavern_draw(struct Frame* f);

void landfall_open(void);
void landfall_beat(void);
void landfall_draw(struct Frame* f);
void landfall_shut(void);

void highwater_open(void);
void highwater_beat(void);
void highwater_draw(struct Frame* f);

void duel_open(void);
void duel_beat(void);
void duel_draw(struct Frame* f);
void duel_shut(void);

void day_open(void);
void day_beat(void);
void day_draw(struct Frame* f);
void day_shut(void);

void queen_m_open(void);
void queen_m_beat(void);
void queen_m_draw(struct Frame* f);

void razor_open(void);
void razor_beat(void);
void razor_draw(struct Frame* f);

void timetable_open(void);
void timetable_beat(void);
void timetable_draw(struct Frame* f);

void lowtide_open(void);
void lowtide_beat(void);
void lowtide_draw(struct Frame* f);

void wasp_m_open(void);
void wasp_m_beat(void);
void wasp_m_draw(struct Frame* f);

void hive_open(void);
void hive_beat(void);
void hive_draw(struct Frame* f);

void shards_open(void);
void shards_beat(void);
void shards_draw(struct Frame* f);

void fortress_open(void);
void fortress_beat(void);
void fortress_draw(struct Frame* f);

void drydock_open(void);
void drydock_beat(void);
void drydock_draw(struct Frame* f);

void longway_open(void);
void longway_beat(void);
void longway_draw(struct Frame* f);

void ice_m_open(void);
void ice_m_beat(void);
void ice_m_draw(struct Frame* f);

int mission_takes(int m){
  static char digs[6] = {2, 6, 13, 14, 16, 24};
  if (m == 18) return 1 << ARM_LANCE;
  for (int i = 0; i < 6; ++i) if (digs[i] == m) return 1 << ARM_BOMBS | 1 << ARM_TORPEDO;
  return 0;
}

void missions_introduce(void){
  mission_is(18, ice_m_open, ice_m_beat, ice_m_draw);
  mission_is(14, longway_open, longway_beat, longway_draw);
  mission_is(6, drydock_open, drydock_beat, drydock_draw);
  mission_is(22, fortress_open, fortress_beat, fortress_draw);
  mission_is(7, hive_open, hive_beat, hive_draw);
  mission_is(12, shards_open, shards_beat, shards_draw);
  mission_is(17, wasp_m_open, wasp_m_beat, wasp_m_draw);
  mission_is(10, lowtide_open, lowtide_beat, lowtide_draw);
  mission_is(9, timetable_open, timetable_beat, timetable_draw);
  mission_is(4, razor_open, razor_beat, razor_draw);
  mission_is(20, queen_m_open, queen_m_beat, queen_m_draw);
  mission_is(25, day_open, day_beat, day_draw);
  mission_ends(25, day_shut);
  mission_is(23, duel_open, duel_beat, duel_draw);
  mission_ends(23, duel_shut);
  mission_is(2, highwater_open, highwater_beat, highwater_draw);
  mission_is(24, landfall_open, landfall_beat, landfall_draw);
  mission_ends(24, landfall_shut);
  mission_is(1, scramble_open, scramble_beat, scramble_draw);
  mission_is(19, crown_open, crown_beat, crown_draw);
  mission_ends(19, crown_shut);
  mission_is(5, five_open, five_beat, five_draw);
  mission_is(11, stilts_open, stilts_beat, stilts_draw);
  mission_is(13, below_open, below_beat, below_draw);
  mission_is(15, cavern_open, cavern_beat, cavern_draw);
  mission_is(3, courier_open, courier_beat, courier_draw);
  mission_is(8, tower_m_open, tower_m_beat, tower_m_draw);
  mission_ends(8, tower_m_shut);
  mission_is(16, mouthm_open, mouthm_beat, mouthm_draw);
  mission_is(21, night_open, night_beat, night_draw);
}
