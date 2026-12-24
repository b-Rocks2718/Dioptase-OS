#ifndef FIREDAMP_SCRIPT_H
#define FIREDAMP_SCRIPT_H

/* What Marl says: generated from tools/script.py by tools/sound/voice.py; do not
 * edit. sound_say takes the numbers. script_text is what the subtitle shows,
 * script_name the name of the line in tools/script.py, and say_ticks how long
 * the line sounds in 1/60 s, counting the crackle of the tube before the
 * first word.
 *
 * What is sung at dawn is part of MUSIC_DAWN, not of sound_say: sung_text
 * is each line of the tune, sung_at when it begins and sung_ticks how long
 * it lasts, in 1/60 s from the moment MUSIC_DAWN begins. */

#define SAY_PROLOGUE_1      0
#define SAY_PROLOGUE_2      1
#define SAY_PROLOGUE_3      2
#define SAY_PROLOGUE_4      3
#define SAY_PROLOGUE_5      4
#define SAY_CINDER_WAKE     5
#define SAY_CINDER_NAME     6
#define SAY_CINDER_FIRE     7
#define SAY_CINDER_LAMPS    8
#define SAY_CINDER_COPPER   9
#define SAY_CINDER_LAMP_1   10
#define SAY_CINDER_LAMP_2   11
#define SAY_CINDER_LAMP_3   12
#define SAY_CINDER_BOSS     13
#define SAY_CINDER_HEARTH   14
#define SAY_ROOT_ARRIVE     15
#define SAY_ROOT_TUBE_1     16
#define SAY_ROOT_TUBE_2     17
#define SAY_ROOT_SALT       18
#define SAY_ROOT_LAMP_1     19
#define SAY_ROOT_LAMP_2     20
#define SAY_ROOT_LAMP_3     21
#define SAY_ROOT_HEARTH     22
#define SAY_CISTERN_ARRIVE  23
#define SAY_CISTERN_TUBE_1  24
#define SAY_CISTERN_TUBE_2  25
#define SAY_CISTERN_LAMP_1  26
#define SAY_CISTERN_LAMP_2  27
#define SAY_CISTERN_LAMP_3  28
#define SAY_CISTERN_HEARTH  29
#define SAY_RIME_ARRIVE     30
#define SAY_RIME_TUBE_1     31
#define SAY_RIME_TUBE_2     32
#define SAY_RIME_LAMP_1     33
#define SAY_RIME_LAMP_2     34
#define SAY_RIME_LAMP_3     35
#define SAY_RIME_HEARTH     36
#define SAY_SLAG_ARRIVE     37
#define SAY_SLAG_TUBE_1     38
#define SAY_SLAG_TUBE_2     39
#define SAY_SLAG_LAMP_1     40
#define SAY_SLAG_LAMP_2     41
#define SAY_SLAG_LAMP_3     42
#define SAY_SLAG_HEARTH     43
#define SAY_SALT_ARRIVE     44
#define SAY_SALT_TUBE_1     45
#define SAY_SALT_TUBE_2     46
#define SAY_SALT_LAMP_1     47
#define SAY_SALT_LAMP_2     48
#define SAY_SALT_LAMP_3     49
#define SAY_SALT_HEARTH     50
#define SAY_DAMP_ARRIVE     51
#define SAY_DAMP_TUBE_1     52
#define SAY_DAMP_TUBE_2     53
#define SAY_DAMP_LAMP_1     54
#define SAY_DAMP_LAMP_2     55
#define SAY_DAMP_LAMP_3     56
#define SAY_DAMP_BOSS       57
#define SAY_DAMP_HEARTH     58
#define SAY_DAMP_END        59
#define SAY_AGAIN_1         60
#define SAY_AGAIN_2         61
#define SAY_AGAIN_3         62
#define SAY_AGAIN_4         63
#define SAY_AGAIN_5         64
#define SAYS                65

extern char* script_text[65];
extern char* script_name[65];
extern int say_ticks[65];

#define SUNG_LINES 8
extern char* sung_text[8];
extern int sung_at[8];
extern int sung_ticks[8];

#endif
