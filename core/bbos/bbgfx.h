/* PocketPager - BlackBerry OS family: screen access for the host. */
#ifndef BBOS_BBGFX_H
#define BBOS_BBGFX_H
#include <stdint.h>

/* The emulated handheld. The screen size and identity come from it; the
 * default is the Bold 9000. Choose before the VM starts. */
enum { BB_DEV_BOLD9000 = 0, BB_DEV_BOLD9900 = 1 };
typedef struct BBDevice {
    int id, screenW, screenH;
    uint32_t hwId;
    const char *platform;   /* platform version string */
    int ppm;                /* pixels per metre */
    int touch;              /* has a touchscreen */
} BBDevice;
extern BBDevice g_bbDev;
void bb_set_device(int id);

#define BB_SCREEN_MAX_W 640
#define BB_SCREEN_MAX_H 480
#define BB_SCREEN_W (g_bbDev.screenW)
#define BB_SCREEN_H (g_bbDev.screenH)

/* RGB565 frame buffer of the LCD; frame counts updateDisplay calls. */
const uint16_t *bbgfx_framebuffer(int *w, int *h, int *frame);

#endif
