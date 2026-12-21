#ifndef NIGHTPOST_SOUND_H
#define NIGHTPOST_SOUND_H

/* Dispatch events ordered from a local control action to a route outcome. */
enum SoundCue {
  SOUND_SWITCH,
  SOUND_SIGNAL,
  SOUND_DEPARTURE,
  SOUND_DELIVERY,
  SOUND_FAULT,
  SOUND_RECALL,
  SOUND_CLEAR
};

/* Claim the optional PCM device and start the score from its first bar. */
void sound_start(void);

/* Feed a bounded amount of PCM from the foreground loop without blocking. */
void sound_update(void);

/* Fill a deeper buffer just before a new scene takes over the foreground. */
void sound_prime(void);

/* Choose the district theme and wheel rhythm. A zero pace idles the engine. */
void sound_context(int district, int pace);

/* Stop playback immediately and release the process's device claim. */
void sound_stop(void);

/* Release the device to mute or attempt to reclaim it to resume. */
void sound_toggle(void);

/* Report silence when muted or when the device could not be claimed. */
int sound_muted(void);

/* Play a dispatch cue unless a more important one is still sounding. */
void sound_cue(int cue);

#endif
