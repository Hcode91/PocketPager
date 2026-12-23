/* The core's sound mixer (natives_audio.c). */
#ifndef BBAUDIO_H
#define BBAUDIO_H
#include "vm.h"

#define BBA_RATE 44100

/* A SoundFont (.sf2) to play MIDI tunes with; without one they are silent. */
void bba_set_soundfont(const char *path);
/* Fills `frames` stereo frames; returns 0 when it was all silence. */
int bba_render(int16_t *out, int frames);
/* Lets the OS know about tunes that ended; call between runs of the VM. */
void bba_tick(BBVM *vm);
#endif
