#ifndef GFX_DEFS_H
#define GFX_DEFS_H

/* Per worker, only between render_item and models_item of the same job.
 * Set bits identify the right columns of pairs with identical terrain.
 * Those columns may also share the left ray's figures. */
extern int render_twins;
/* True only when this worker will follow each terrain job with its
 * figures. In that case the paired output need only be copied once. */
extern int defer_twins;

/* Private interface between the two renderers. The assembler has its own
 * .define syntax, so gfx.s exports its actual byte offsets for a check in
 * render_init before the first worker can use them. */
#ifndef GEO_HOST
struct Col;
extern int gfx_layout[80];
/* First band row below a height, for positive distances. */
int gfx_row(struct Col* c, int height, int distance);
/* Blend or cover a nonempty strip starting from the bottom pixel. */
void gfx_lay(unsigned short* out, unsigned short* depth, unsigned short* layer,
             unsigned short* front, unsigned short* sky, int n, int cut);
/* Directly composite a textured strip using the pointers and thresholds in Hot.scratch. */
void gfx_water(struct Col* c, unsigned* reach, int count, int light, int step,
               unsigned short* shade, signed char* wave, int time);
/* Use the column's cached material for its primary floor or ceiling. */
void gfx_own(struct Col* c, int row, int count, int plane, int top);
/* Pack the four corners of an interior plane and draw it. */
void gfx_other(struct Col* c, int row, int count, int plane, int top);
void gfx_flat(struct Col* c, int row, int count, int plane, int top, unsigned corners, int tile, int hue);
void gfx_wall(struct Col* c, int row, int count, int lo, int hi);
/* Copy a non-empty interval from the preceding column of this item. */
void gfx_borrow(struct Col* c, int first, int end);
void gfx_march(struct Col* c, unsigned* ray);
/* Transpose a level fan without resampling the horizontal coordinate. */
void gfx_level(unsigned short* dst, unsigned short* fan, unsigned short* sky, int rows);
void gfx_present(unsigned short* dst, unsigned short* fan, unsigned* start,
                 unsigned short* sky, int rows);
#endif

#endif
