#ifndef NIGHTPOST_SOUND_H
#define NIGHTPOST_SOUND_H

/* Dispatch events ordered from a local control action to a route outcome. */
enum SoundCue {
  SOUND_SWITCH,
  SOUND_SIGNAL,
  SOUND_DELIVERY,
  SOUND_FAULT,
  SOUND_CLEAR
};

/* Claim the optional PCM device and start the score from its first bar. */
void sound_start(void);

/* Feed a bounded amount of PCM from the foreground loop without blocking. */
void sound_update(void);

/* Stop playback immediately and release the process's device claim. */
void sound_stop(void);

/* Release the device to mute or attempt to reclaim it to resume. */
void sound_toggle(void);

/* Report silence when muted or when the device could not be claimed. */
int sound_muted(void);

/* Play a dispatch cue unless a more important one is still sounding. */
void sound_cue(int cue);

#endif
