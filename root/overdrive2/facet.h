#ifndef FACET_H
#define FACET_H
/* The painter of whole faces (facet.c, facet.s). */
#define FACET_EVEN 1024              /* an evenly stepped face is at most 64 pixels wide */
#define FACET_SMALL 128              /* and one of at most 8 pixels has a single light */
#define FACET_RUN 64                 /* and so is what is shaded with one step of light */
/* Before the first face of a band: what the painter keeps at hand of the
 * rows, the haze and the dither. */
#ifdef HOST_BUILD
#define facet_begin()
#else
void facet_begin(void);
#endif
/* Paint both halves of an ordinary face in the rows top_row to end_row.
 * Returns which halves, 1 and 2, reach behind the near plane and are left
 * to paint_face. */
int facet_face(struct Vertex* pts, struct Face* f, struct Picture* tex);
/* The faces of a chunk that are numbered in a list of n. From JOB_FACES
 * on the numbers are those of pieces, which bring their own corners. What
 * is not for this painter goes to paint_face. */
#define JOB_FACES 512
void facet_list(struct Vertex* pts, struct Face* faces, short* list, int n, struct Piece* pieces);
/* One triangle, whatever corners the face names. Returns 0 or, as above, 1. */
int facet_three(struct Vertex* a, struct Vertex* b, struct Vertex* c, struct Face* f, struct Picture* tex);
/* A face of a figure turned towards the eye, ready for the painter. */
struct Pane {
  struct Face face;                  /* its corners are those below */
  short corner[3];
  unsigned char normal[3];           /* of the corners, for the shine */
  unsigned char shiny;               /* its corners are those that gleam */
  short spare;
};
/* Those of them that are numbered in a list of n. */
void facet_panes(struct Pane* pane, short* list, int n, struct Vertex* corner, struct Vertex* gleaming, struct Picture* tex);
#endif
