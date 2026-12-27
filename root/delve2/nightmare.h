/* Rematches use a disposable copy of progress until the next waking. */
#ifndef NIGHTMARE_H
#define NIGHTMARE_H
struct Frame;
#define NIGHT_WINS 12                /* st.spare, one bit per arena in travel order */
#define NIGHT_ALL 15
extern int g_harder;                 /* also set for isolated trials in the laboratory */

/* Each unlocked row gains a last choice beyond the numbered beds. */
int nightmare_open(int region);
void nightmare_icon(struct Frame* f, int region, int x, int y, int chosen, int light);
int nightmare_framed(int mural);
void nightmare_stage(void);
void nightmare_begin(int region, int bed);
void nightmare_end(int won);
int nightmare_done(void);
void nightmare_wake(void);
#endif
