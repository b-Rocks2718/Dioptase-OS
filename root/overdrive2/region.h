#ifndef REGION_H
#define REGION_H
#include "game.h"
#include "thing.h"
#include "traffic.h"
#include "rival.h"
#include "radio.h"
#include "hud.h"
#include "film.h"

/* Each region has a file of its own, r_NAME.c, for what happens only there: things that move, chases,
 * weather that turns. `open` is called when one has come in, after things and rival stand; `beat` once a
 * beat after everybody has moved; `draw` when a picture is put together, before the sparks. */
void coast_open(void);
void coast_beat(void);
void coast_draw(struct Frame* f);
void city_open(void);
void city_beat(void);
void city_draw(struct Frame* f);
void harbour_open(void);
void harbour_beat(void);
void harbour_draw(struct Frame* f);
void salt_open(void);
void salt_beat(void);
void salt_draw(struct Frame* f);
void pass_open(void);
void pass_beat(void);
void pass_draw(struct Frame* f);
void tide_open(void);
void tide_beat(void);
void tide_draw(struct Frame* f);
void ring_open(void);
void ring_beat(void);
void ring_draw(struct Frame* f);
void home_open(void);
void home_beat(void);
void home_draw(struct Frame* f);

/* The one of the region that is open (region.c). */
void region_opened(void);
void region_beat(void);
void region_draw(struct Frame* f);
#endif
