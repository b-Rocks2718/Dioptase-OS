#ifndef KING_H
#define KING_H
/* The movements visible to the test pilot, in game beats. A weapon begins
 * to move at the warning, reaches full extension at the end of the stroke. */
#define KING_WALK 1
#define KING_CHOP 2
#define KING_SWEEP 3
#define KING_THROW 4
#define KING_STILL 5
#define KING_RISE 6
#define KING_REST 7
#define KING_WARN 54
#define KING_STROKE 18
#define KING_FLIGHT 44
#define KING_COURT_X M(3890)
#define KING_COURT_Y M(7570)

/* The centre of the turning leaves, in game coordinates. */
void king_key(int* at);
/* Restart the current watch from its first stroke. */
void king_stage(int stage);
/* How many hits on the core a watch takes. */
int king_needs(int stage);
/* Fraction of the spring still wound, 0..256. */
int king_travel(void);
/* In the second watch: he stands under his tower and his rotor does not run down. */
int king_sheltered(void);
/* The air is about to shoot up through his rotor and we are in its way: beats until it does, else 0. */
int king_gusts(void);
/* A beat of his end, while the film runs. */
void king_falls(void);
#endif
