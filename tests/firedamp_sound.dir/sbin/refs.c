/* The loops of the sound in C, as the development machine runs them, under
 * other names, to be compared with the assembly of the same names (mix.s). */
#define mix_smooth ref_mix_smooth
#define mix_rough ref_mix_rough
#define mix_pole ref_mix_pole
#define mix_pole_add ref_mix_pole_add
#define mix_pair ref_mix_pair
#define mix_noise ref_mix_noise
#define mix_wave ref_mix_wave
#define mix_glottis ref_mix_glottis
#define mix_add ref_mix_add
#define mix_comb ref_mix_comb
#define mix_room ref_mix_room
#define mix_up ref_mix_up
#define mix_out ref_mix_out
#define mix_clear ref_mix_clear
#include "../../../root/firedamp/tools/host/mix_host.c"
