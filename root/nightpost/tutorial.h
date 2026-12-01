#ifndef NIGHTPOST_TUTORIAL_H
#define NIGHTPOST_TUTORIAL_H

#include "dispatch.h"

/* The lesson borrows the first wave and its controls from Gloam Bridge. */
#define TUTORIAL_DISTRICT 1
#define TUTORIAL_JADE_JOB 1
#define TUTORIAL_JADE_SIGNAL 1
#define TUTORIAL_EXIT_SWITCH 1

/* Each stage brings one control into focus on the live railway. */
enum TutorialStage {
  TUTORIAL_SET_POINTS, TUTORIAL_WAIT, TUTORIAL_RELEASE, TUTORIAL_DELIVER
};

/* Stage both trains at the bridge approaches, with Jade waiting at red.
 * The caller keeps the practice timetable alive for the whole lesson. */
void tutorial_begin(struct RailState *rail, struct RailShift *practice);

/* A clear preview requires a legal route and an opening inside the forecast. */
int tutorial_release_clear(const struct SignalRelease *release);

#endif
