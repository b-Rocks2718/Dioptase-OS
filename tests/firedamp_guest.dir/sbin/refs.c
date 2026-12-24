/* The loops in C as the development machine runs them, under other names, to be
 * compared with the assembly of the same names. */
#define copy_picture ref_copy_picture
#define clear_words ref_clear_words
#define copy_words ref_copy_words
#define land_paint ref_land_paint
#define shade_run ref_shade_run
#define light_beam_right ref_light_beam_right
#define light_beam_left ref_light_beam_left
#define light_spread_right ref_light_spread_right
#define light_spread_left ref_light_spread_left
#define light_develop ref_light_develop
#define light_slants ref_light_slants
#define light_clear ref_light_clear
#define light_move_up ref_light_move_up
#define light_move_down ref_light_move_down
#define light_row ref_light_row
#define skin_ball_row ref_skin_ball_row
#define skin_part_row ref_skin_part_row
#define skin_disc_rows ref_skin_disc_rows
#define skin_pool_row ref_skin_pool_row
#define skin_row_span ref_skin_row_span
#define skin_lay_row ref_skin_lay_row
#include "../../../root/firedamp/tools/host/loops_host.c"
