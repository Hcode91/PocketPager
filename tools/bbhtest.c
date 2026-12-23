/* bbhtest: drives the OS through the same API the Android app uses (bbhost.h),
 * in real time, to check a device and a game the way the app would run them.
 *   bbhtest DEVICE OSDIR MODULE SECONDS "SEC:tap:X:Y,SEC:shot,..." OUTDIR
 * Times are seconds after the game was brought to the front. */
#include "../core/bbos/bbhost.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static double now(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9; }
static void shot(const char *dir, int n) {
    int w, h, f; const uint16_t *fb = bbh_screen(&w, &h, &f);
    char fn[512]; snprintf(fn, sizeof fn, "%s/h%02d.ppm", dir, n);
    FILE *o = fopen(fn, "wb"); if (!o) return;
    fprintf(o, "P6 %d %d 255\n", w, h);
    for (int i = 0; i < w * h; i++) { unsigned v = fb[i]; fputc((int)((v >> 11) & 31) * 255 / 31, o); fputc((int)((v >> 5) & 63) * 255 / 63, o); fputc((int)(v & 31) * 255 / 31, o); }
    fclose(o);
    fprintf(stderr, "shot %d: frame %d, %lld M instructions, %s\n", n, f, bbh_instructions() / 1000000, bbh_status());
}
int main(int argc, char **argv) {
    if (argc < 7) { fprintf(stderr, "usage: bbhtest device osdir module seconds script outdir\n"); return 2; }
    char err[300] = "";
    bbh_set_device(atoi(argv[1]));
    if (getenv("BBSF2")) bbh_set_soundfont(getenv("BBSF2"));
    /* everything the handheld plays goes to OUTDIR/audio.wav (header filled in at the end) */
    char wavName[512]; snprintf(wavName, sizeof wavName, "%s/audio.wav", argv[6]);
    FILE *wav = fopen(wavName, "wb"); long wavFrames = 0; double wavT0 = 0;
    if (wav) { char hdr[44] = { 0 }; fwrite(hdr, 1, 44, wav); }
    if (bbh_start(argv[2], err, sizeof err) < 0) { fprintf(stderr, "start: %s\n", err); return 1; }
    const char *module = argv[3]; double secs = atof(argv[4]);
    char script[2048]; snprintf(script, sizeof script, "%s", argv[5]);
    char *next = script; int nshot = 0, step = 0;
    double t0 = now(), launchAt = 0, launchStart = 0, front = 0, up = -1; int ux = 0, uy = 0;
    while (1) {
        int rc = bbh_run(12);
        double t = now();
        if (rc < 0) { fprintf(stderr, "stopped: %s\n", bbh_status()); break; }
        if (step == 0 && bbh_booted()) { fprintf(stderr, "booted after %.1f s\n", t - t0); bbh_launch(module); step = 1; launchAt = launchStart = t; }
        else if (step == 1 && t - launchAt > 0.6) {
            if (bbh_pid_of(module) >= 0 && bbh_foreground(module) >= 0) { step = 2; front = t; fprintf(stderr, "in front after %.1f s\n", t - t0); }
            else if (t - launchStart > 15) { fprintf(stderr, "%s did not start\n", module); break; }
            else launchAt = t - 0.3;
        }
        if (up >= 0 && t >= up) { bbh_touch(BBH_TOUCH_UP, ux, uy); up = -1; }
        if (step == 2 && next && *next) {
            double at = atof(next);
            if (t - front >= at) {
                char *act = strchr(next, ':'); char *end = strchr(next, ',');
                if (end) *end = 0;
                if (act && !strncmp(act + 1, "tap:", 4)) { sscanf(act + 5, "%d:%d", &ux, &uy); bbh_touch(BBH_TOUCH_DOWN, ux, uy); up = t + 0.12; fprintf(stderr, "tap %d,%d\n", ux, uy); }
                else if (act && !strcmp(act + 1, "shot")) shot(argv[6], nshot++);
                else if (act && !strcmp(act + 1, "click")) { bbh_click(1); bbh_click(0); fprintf(stderr, "click\n"); }
                else if (act && !strncmp(act + 1, "key:", 4)) { int k = (int)strtol(act + 5, NULL, 0); bbh_key(k, BBH_PRESS, 0); fprintf(stderr, "key %d\n", k); }
                else if (act && !strncmp(act + 1, "post:", 5)) { int d = 0, e = 0, s = 0; sscanf(act + 6, "%i:%i:%i", &d, &e, &s); bbh_post(d, e, s); fprintf(stderr, "post %d,0x%x,%d\n", d, e, s); }
                else if (act && !strncmp(act + 1, "tilt:", 5)) { int x = 0, y = 0, z = 0; sscanf(act + 6, "%d:%d:%d", &x, &y, &z); bbh_tilt(x, y, z); fprintf(stderr, "tilt %d,%d,%d\n", x, y, z); }
                next = end ? end + 1 : NULL;
            }
        }
        if (step == 2 && t - front > secs) break;
        if (wav && step == 2) {
            if (wavT0 == 0) wavT0 = front;
            long due = (long)((now() - wavT0) * BBH_AUDIO_RATE) - wavFrames;
            static int16_t buf[4096 * 2];
            while (due > 0) { int n = due > 4096 ? 4096 : (int)due; bbh_audio(buf, n); fwrite(buf, 4, (size_t)n, wav); wavFrames += n; due -= n; }
        }
        if (rc == 1) usleep(4000);
    }
    shot(argv[6], nshot);
    if (wav) {
        uint32_t bytes = (uint32_t)wavFrames * 4, v;
        fseek(wav, 0, SEEK_SET);
        fwrite("RIFF", 1, 4, wav); v = bytes + 36; fwrite(&v, 4, 1, wav); fwrite("WAVEfmt ", 1, 8, wav);
        v = 16; fwrite(&v, 4, 1, wav); v = 0x00020001; fwrite(&v, 4, 1, wav); v = BBH_AUDIO_RATE; fwrite(&v, 4, 1, wav);
        v = BBH_AUDIO_RATE * 4; fwrite(&v, 4, 1, wav); v = 0x00100004; fwrite(&v, 4, 1, wav);
        fwrite("data", 1, 4, wav); fwrite(&bytes, 4, 1, wav); fclose(wav);
        fprintf(stderr, "audio: %.1f s in %s\n", (double)wavFrames / BBH_AUDIO_RATE, wavName);
    }
    return 0;
}
