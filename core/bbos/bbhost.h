#ifndef BBHOST_H
#define BBHOST_H
#include <stddef.h>
#include <stdint.h>

/* Sound: 44.1 kHz stereo. bbh_audio fills `frames` frames (two samples
 * each) with whatever the handheld is playing; call it as time passes,
 * between calls to bbh_run. bbh_set_soundfont names the SoundFont (.sf2)
 * MIDI tunes are played with; without one they are silent. */
#define BBH_AUDIO_RATE 44100
void bbh_set_soundfont(const char *path);
int bbh_audio(int16_t *out, int frames);
/* Posts a raw OS message, for experiments from tools/bbhtest. */
void bbh_post(int device, int event, int sub);
/* The accelerometer reading, in RIM's units: 1000 is 1 g, and at rest it is
 * gravity (lying face up is 0, 0, -1000; left edge down is positive x, top
 * edge up is negative y). */
void bbh_tilt(int x, int y, int z);
/* Which handheld to be, chosen before bbh_start: 0 the Bold 9000 (OS 5,
 * 480x320), 1 the Bold 9900 (OS 7.1, 640x480, touchscreen). */
void bbh_set_device(int id);
/* Boot the OS from a folder of .cod modules. */
int bbh_start(const char *dir, char *err, size_t errn);
/* Run for up to maxMs of real time: 1 when everything is waiting (the
 * caller may sleep a little), 0 when busy, -1 when the VM stopped. */
int bbh_run(int maxMs);
int bbh_booted(void);
long long bbh_instructions(void);
const char *bbh_status(void);
int bbh_uptime(void);
const uint16_t *bbh_screen(int *w, int *h, int *frame);

int bbh_launch(const char *module);
int bbh_pid_of(const char *module);
int bbh_foreground(const char *module);

enum { BBH_PRESS = 0, BBH_DOWN = 1, BBH_UP = 2, BBH_REPEAT = 3 };
/* keypad: ch is the character or a key code such as BBH_KEY_MENU */
enum { BBH_KEY_ESCAPE = 27, BBH_KEY_ENTER = 10, BBH_KEY_BACKSPACE = 8, BBH_KEY_DELETE = 127,
       BBH_KEY_SEND = 0x1011, BBH_KEY_END = 0x1012, BBH_KEY_MENU = 0x1002,
       BBH_STATUS_SHIFT = 1, BBH_STATUS_ALT = 2 };
void bbh_key(int ch, int action, int status);
void bbh_trackball(int dx, int dy);
void bbh_click(int down);
/* touchscreen, in screen pixels of the device chosen */
enum { BBH_TOUCH_DOWN = 0, BBH_TOUCH_MOVE = 1, BBH_TOUCH_UP = 2 };
void bbh_touch(int action, int x, int y);

/* Save states: the whole OS (memory, threads, screen). Loading works in a
 * fresh process or a running one; the file must come from the same build. */
int bbh_save(const char *path, char *err, size_t errn);
int bbh_load(const char *path, char *err, size_t errn);
#endif
