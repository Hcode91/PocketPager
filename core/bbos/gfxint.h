/* PocketPager - BlackBerry OS family: drawing internals shared by the
 * graphics and text natives. */
#ifndef BBOS_GFXINT_H
#define BBOS_GFXINT_H
#include "natives.h"

typedef struct Surf {
    int w, h, bpp, stride, rpb, nbands;
    int a32;                /* 32 bpp with an alpha byte in each pixel (OS 6 and 7) */
    uint16_t *fb;           /* screen */
    uint8_t *raw;           /* host memory (a window's surface) */
    Obj *one;               /* single band */
    Obj *bands;             /* byte[][] */
    BBVM *vm;
} Surf;

typedef struct GCtx {
    Obj *g;
    Surf s;
    int cx0, cy0, cx1, cy1;     /* clip, exclusive max */
    int tx, ty;
    uint32_t color;
    int alpha;
    int hasA;                   /* the target bitmap has an alpha plane */
    Surf a;
} GCtx;

/* Field positions inside net.rim.device.api.ui.Graphics. OS 6 and 7 put
 * three more fields in front of the drawing state. */
extern int g_gOff, g_gBitmap, g_bLater;
void bbg_layout(BBVM *vm);
#define G_CLIPX (19 + g_gOff)
#define G_CLIPY (20 + g_gOff)
#define G_CLIPW (21 + g_gOff)
#define G_CLIPH (22 + g_gOff)
#define G_TX (23 + g_gOff)
#define G_TY (24 + g_gOff)
#define G_COLOR (25 + g_gOff)
#define G_ALPHA (26 + g_gOff)
#define G_BG (27 + g_gOff)
#define G_STYLE (29 + g_gOff)
#define G_FONT (32 + g_gOff)
#define G_BITMAP (g_gBitmap)

int bbg_ctx(BBVM *vm, ref_t g, GCtx *c);
void bbg_plot(GCtx *c, int x, int y, uint32_t rgb, int a);
void bbg_fill(GCtx *c, int x, int y, int w, int h, uint32_t rgb, int a);
#endif
