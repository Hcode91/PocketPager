/* PocketPager - BlackBerry OS family: graphics natives.
 *
 * net.rim.device.api.ui.Graphics draws either to the LCD frame buffer or into
 * a Bitmap. Bitmaps keep their pixels in Java byte arrays, as on the device:
 * rows of 32-bit aligned scanlines, split into bands of at most 16 KB when
 * large. The default type (0xc5) is 16 bpp RGB565 little endian; alpha masks
 * are separate bitmaps of 1, 4 or 8 bpp.
 *
 * Graphics state fields: 19..22 clip x/y/w/h (device), 23/24 translation,
 * 25 colour, 26 global alpha, 27 background colour, 29 drawing style,
 * 32 font, 2 target bitmap (null = screen). */
#include "natives.h"
#include "bbgfx.h"
#include "gfxint.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_GIF
#define STBI_ONLY_BMP
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "stb_image.h"

/* ------------------------------------------------------------------ */
/* the LCD                                                             */

BBDevice g_bbDev = { BB_DEV_BOLD9000, 480, 320, 0x84000e07u, "5.2.0.64", 6417, 0 };
void bb_set_device(int id) {
    static const BBDevice devs[] = {
        { BB_DEV_BOLD9000, 480, 320, 0x84000e07u, "5.2.0.64", 6417, 0 }, /* 222 dpi is the real figure; games were tuned to this one */
        { BB_DEV_BOLD9900, 640, 480, 0x07001204u, "5.1.0.692", 11220, 1 },  /* 285 dpi */
    };
    for (unsigned i = 0; i < sizeof devs / sizeof devs[0]; i++) if (devs[i].id == id) g_bbDev = devs[i];
}

static uint16_t g_fb[BB_SCREEN_MAX_W * BB_SCREEN_MAX_H];
static volatile int g_frame;

const uint16_t *bbgfx_framebuffer(int *w, int *h, int *frame) {
    if (w) *w = BB_SCREEN_W;
    if (h) *h = BB_SCREEN_H;
    if (frame) *frame = g_frame;
    return g_fb;
}

/* ------------------------------------------------------------------ */
/* surfaces                                                            */

/* Fields of net.rim.device.api.system.Bitmap. On OS 5 the pixels are a
 * byte[] (or bands of them) with a separate alpha Bitmap. On OS 6 and 7 a
 * bitmap has one store, alpha lives in 32-bit pixel types, and the store is
 * the device's to allocate (ensureHasDataStore): here it is a byte[] put in
 * the field the OS keeps for stores of its own. */
enum { B_TYPE = 0, B_W = 1, B_H = 2, B_STRIDE = 3, B_DATA = 4, B_BANDS = 5, B_RPB = 6, B_ALPHA = 7 };
#define B_TRANS (g_bLater ? 6 : 9)
enum { BT7_ARGB = 0x1c00, BT7_ARGB_PRE = 0x2400, BT7_XRGB = 0x1400 };
int bmp_type_bpp(int type) {
    if ((type & 0xff00) == BT7_ARGB || (type & 0xff00) == BT7_ARGB_PRE || (type & 0xff00) == BT7_XRGB) return 32;
    int n = type & 7;
    return n ? 1 << (n - 1) : 16;
}



static int surf_bitmap(BBVM *vm, ref_t bmp, Surf *s) {
    Obj *b = vm_obj(vm, bmp);
    memset(s, 0, sizeof *s);
    s->vm = vm;
    if (!b || b->kind != OK_INST || b->len < 8) return 0;
    bbg_layout(vm);
    int type = (int)b->d[B_TYPE];
    s->w = (int)b->d[B_W]; s->h = (int)b->d[B_H];
    s->stride = (int)b->d[B_STRIDE];
    if (g_bLater) {
        Obj *d7 = vm_obj(vm, b->d[B_DATA]);
        if (!d7 || d7->et != BT_BYTE) return 0;
        s->bpp = bmp_type_bpp(type);
        s->a32 = (type & 0xff00) == BT7_ARGB || (type & 0xff00) == BT7_ARGB_PRE;
        s->one = d7; s->nbands = 1; s->rpb = s->h ? s->h : 1;
        return 1;
    }
    s->bpp = 1 << ((type & 7) - 1);
    s->nbands = (int)b->d[B_BANDS];
    s->rpb = (int)b->d[B_RPB];
    Obj *d = vm_obj(vm, b->d[B_DATA]);
    if (!d) return 0;
    if (s->nbands <= 1 || d->et == BT_BYTE) { s->one = d; s->nbands = 1; if (s->rpb <= 0) s->rpb = s->h; }
    else s->bands = d;
    if (s->rpb <= 0) s->rpb = s->h ? s->h : 1;
    return 1;
}

static uint8_t *surf_row(Surf *s, int y) {
    if (s->fb) return (uint8_t *)(s->fb + (size_t)y * s->w);
    if (s->raw) return y >= 0 && y < s->h ? s->raw + (size_t)y * s->stride : NULL;
    if (s->one) {
        size_t off = (size_t)y * s->stride;
        return off + s->stride <= s->one->len ? (uint8_t *)s->one->d + off : NULL;
    }
    int band = y / s->rpb, row = y % s->rpb;
    if (band >= (int)s->bands->len) return NULL;
    Obj *b = vm_obj(s->vm, s->bands->d[band]);
    if (!b) return NULL;
    size_t off = (size_t)row * s->stride;
    return off + s->stride <= b->len ? (uint8_t *)b->d + off : NULL;
}

static inline uint32_t rgb565_to_rgb(uint16_t c) {
    uint32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    return (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
}
static inline uint16_t rgb_to_565(uint32_t c) {
    return (uint16_t)(((c >> 8) & 0xf800) | ((c >> 5) & 0x07e0) | ((c >> 3) & 0x001f));
}

/* read a pixel as 0xRRGGBB (16 bpp) or an intensity/alpha 0..255 (1/4/8 bpp) */
static uint32_t surf_get(Surf *s, int x, int y) {
    uint8_t *r = surf_row(s, y);
    if (!r) return 0;
    switch (s->bpp) {
    case 16: return rgb565_to_rgb((uint16_t)(r[2 * x] | r[2 * x + 1] << 8));
    case 32: return (uint32_t)r[4 * x] | (uint32_t)r[4 * x + 1] << 8 | (uint32_t)r[4 * x + 2] << 16;
    case 8: return r[x];
    case 4: { int v = (r[x >> 1] >> ((x & 1) * 4)) & 15; return (uint32_t)(v * 17); }
    case 1: { int v = (r[x >> 3] >> (x & 7)) & 1; return v ? 255u : 0u; }
    default: return 0;
    }
}

static void surf_put(Surf *s, int x, int y, uint32_t v) {
    uint8_t *r = surf_row(s, y);
    if (!r) return;
    switch (s->bpp) {
    case 16: { uint16_t c = rgb_to_565(v); r[2 * x] = (uint8_t)c; r[2 * x + 1] = (uint8_t)(c >> 8); break; }
    case 32: r[4 * x] = (uint8_t)v; r[4 * x + 1] = (uint8_t)(v >> 8); r[4 * x + 2] = (uint8_t)(v >> 16); r[4 * x + 3] = 255; break;
    case 8: r[x] = (uint8_t)v; break;
    case 4: { int sh = (x & 1) * 4; r[x >> 1] = (uint8_t)((r[x >> 1] & ~(15 << sh)) | (((v >> 4) & 15) << sh)); break; }
    case 1: if (v & 0x80) r[x >> 3] |= (uint8_t)(1 << (x & 7)); else r[x >> 3] &= (uint8_t)~(1 << (x & 7)); break;
    }
}

/* the alpha byte of a 32-bit pixel (255 where pixels carry none) */
static inline int surf_geta(Surf *s, int x, int y) {
    if (!s->a32) return 255;
    uint8_t *r = surf_row(s, y);
    return r ? r[4 * x + 3] : 0;
}
static inline void surf_put_argb(Surf *s, int x, int y, uint32_t argb) {
    uint8_t *r = surf_row(s, y);
    if (!r) return;
    r[4 * x] = (uint8_t)argb; r[4 * x + 1] = (uint8_t)(argb >> 8); r[4 * x + 2] = (uint8_t)(argb >> 16); r[4 * x + 3] = (uint8_t)(argb >> 24);
}

static inline uint32_t blend(uint32_t dst, uint32_t src, int a) {
    if (a >= 255) return src;
    if (a <= 0) return dst;
    uint32_t rb = ((src & 0xff00ff) * (uint32_t)a + (dst & 0xff00ff) * (uint32_t)(255 - a)) >> 8;
    uint32_t g = ((src & 0x00ff00) * (uint32_t)a + (dst & 0x00ff00) * (uint32_t)(255 - a)) >> 8;
    return (rb & 0xff00ff) | (g & 0x00ff00);
}

/* A source bitmap's alpha: its separate plane (OS 5), or the alpha byte of
 * its own pixels (OS 6 and 7). Returns whether there is a plane. */
static int bmp_alpha_plane(BBVM *vm, ref_t bmp, Surf *al) {
    Obj *bo = vm_obj(vm, bmp);
    memset(al, 0, sizeof *al);
    if (!bo || g_bLater || bo->len <= B_ALPHA) return 0;
    return surf_bitmap(vm, bo->d[B_ALPHA], al);
}
static inline int src_alpha(Surf *src, int hasPlane, Surf *al, int x, int y) {
    if (src->a32) return surf_geta(src, x, y);
    return hasPlane && x < al->w && y < al->h ? (int)surf_get(al, x, y) : 255;
}

/* ------------------------------------------------------------------ */
/* graphics context                                                     */



int g_gOff = 0, g_gBitmap = 2, g_bLater = 0;
void bbg_layout(BBVM *vm) {
    static BBVM *forVm; static BBModule *forMods;
    if (vm == forVm && vm->mods == forMods) return;   /* looked up once per VM */
    BBClass *k = vm_find_class_anywhere(vm, "net.rim.device.api.ui.Graphics");
    if (!k) return;
    vm_link(vm, k);
    if (k->nslots <= 0) return;
    forVm = vm; forMods = vm->mods;
    int later = k && k->nslots >= 75;   /* 65 fields on OS 5, 77 on OS 7 */
    g_gOff = later ? 3 : 0;
    g_gBitmap = later ? 1 : 2;
    g_bLater = later;
}

#define G_DEPTH (g_bLater ? 6 : 12)     /* context stack depth */
#define G_SURFACE 13                    /* OS 6/7: the window surface drawn to */

/* ------------------------------------------------------------------ */
/* windows (OS 6 and 7)                                                 */

/* From OS 6 the screen is composed from windows. Each UI screen paints into
 * the surface of its own window, and the window manager, which is the
 * device's and so ours to provide, stacks the visible ones onto the LCD.
 * A window's pixels are 32-bit with alpha, kept in host memory. */
typedef struct Win {
    int used, id, x, y, w, h, visible, onDisplay, parent, alpha, srcAlpha, pid;
    unsigned z;
    uint8_t *buf; int bw, bh;      /* surface, allocated at first paint */
    int sx, sy;                    /* scroll offset */
} Win;
#define WIN_MAX 512
static Win g_win[WIN_MAX];
static unsigned g_winZ;
static int g_winSeq;
static BBVM *g_winVm; static BBModule *g_winMods;

static void win_reset_if_new_vm(BBVM *vm) {
    if (vm == g_winVm && vm->mods == g_winMods) return;
    for (int i = 0; i < WIN_MAX; i++) { free(g_win[i].buf); memset(&g_win[i], 0, sizeof g_win[i]); }
    g_winVm = vm; g_winMods = vm->mods; g_winZ = 0; g_winSeq = 0;
}
static Win *win_by_id(int id) {
    if (id <= 0) return NULL;
    for (int i = 0; i < WIN_MAX; i++) if (g_win[i].used && g_win[i].id == id) return &g_win[i];
    return NULL;
}
/* WindowImpl: field 0 is its NativeWindowWrapper, whose first field holds our id */
static Win *win_of(BBVM *vm, ref_t w) {
    Obj *o = vm_obj(vm, w);
    win_reset_if_new_vm(vm);
    if (!o || o->kind != OK_INST || o->len < 1) return NULL;
    Obj *wr = vm_obj(vm, o->d[0]);
    return wr && wr->kind == OK_INST && wr->len >= 1 ? win_by_id((int)wr->d[0]) : NULL;
}
static int win_ensure_buf(Win *w) {
    int bw = w->w > 0 ? w->w : BB_SCREEN_W, bh = w->h > 0 ? w->h : BB_SCREEN_H;
    if (bw > 2048) bw = 2048;
    if (bh > 2048) bh = 2048;
    if (w->buf && w->bw == bw && w->bh == bh) return 1;
    uint8_t *nb = calloc((size_t)bw * bh, 4);
    if (!nb) return 0;
    if (w->buf) {
        int cw = w->bw < bw ? w->bw : bw, ch = w->bh < bh ? w->bh : bh;
        for (int y = 0; y < ch; y++) memcpy(nb + (size_t)y * bw * 4, w->buf + (size_t)y * w->bw * 4, (size_t)cw * 4);
        free(w->buf);
    }
    w->buf = nb; w->bw = bw; w->bh = bh;
    return 1;
}
/* position of a window on the LCD: its own plus its ancestors' */
static int win_origin(Win *w, int *ox, int *oy) {
    int x = 0, y = 0, shown = 1, guard = 0;
    for (Win *p = w; p && guard < 32; guard++) {
        x += p->x; y += p->y;
        if (!p->visible) shown = 0;
        if (!p->parent) { if (!p->onDisplay) shown = 0; break; }
        p = win_by_id(p->parent);
        if (!p) shown = 0;
    }
    *ox = x; *oy = y;
    return shown;
}
static void win_compose(BBVM *vm) {
    (void)vm;
    /* back to front by stacking order: a child sits just above its parent */
    Win *order[WIN_MAX]; int n = 0;
    for (int i = 0; i < WIN_MAX; i++) if (g_win[i].used && g_win[i].buf) order[n++] = &g_win[i];
    for (int i = 1; i < n; i++) { Win *k = order[i]; int j = i; while (j > 0 && order[j - 1]->z > k->z) { order[j] = order[j - 1]; j--; } order[j] = k; }
    int W = BB_SCREEN_W, H = BB_SCREEN_H, drew = 0, first = 0;
    /* nothing under an opaque window that covers the screen can show */
    for (int i = n - 1; i > 0; i--) {
        Win *w = order[i]; int ox, oy;
        if (win_origin(w, &ox, &oy) && w->alpha >= 255 && !w->srcAlpha && ox <= 0 && oy <= 0 && ox + w->bw >= W && oy + w->bh >= H) { first = i; break; }
    }
    for (int i = first; i < n; i++) {
        Win *w = order[i]; int ox, oy;
        if (!win_origin(w, &ox, &oy) || w->alpha <= 0) continue;
        if (!drew) { memset(g_fb, 0, (size_t)W * H * 2); drew = 1; }
        for (int y = 0; y < w->bh; y++) {
            int dy = oy + y;
            if (dy < 0 || dy >= H) continue;
            const uint8_t *r = w->buf + (size_t)y * w->bw * 4;
            uint16_t *d = g_fb + (size_t)dy * W;
            for (int x = 0; x < w->bw; x++) {
                int dx = ox + x;
                if (dx < 0 || dx >= W) continue;
                const uint8_t *q = r + 4 * x;
                int a8 = w->srcAlpha ? q[3] : 255;
                a8 = a8 * w->alpha / 255;
                if (a8 <= 0) continue;
                uint32_t v = (uint32_t)q[0] | (uint32_t)q[1] << 8 | (uint32_t)q[2] << 16;
                d[dx] = a8 >= 255 ? rgb_to_565(v) : rgb_to_565(blend(rgb565_to_rgb(d[dx]), v, a8));
            }
        }
    }
    if (drew) g_frame++;
}

static void note_screen_bitmap(BBVM *vm, int pid, ref_t bmp);
static int gctx(BBVM *vm, ref_t gr, GCtx *c) {
    Obj *g = vm_obj(vm, gr);
    bbg_layout(vm);
    memset(c, 0, sizeof *c);
    if (!g || g->kind != OK_INST || g->len < 64) return 0;
    c->g = g;
    ref_t bmp = g->d[G_BITMAP];
    if (bmp) {
        if (!surf_bitmap(vm, bmp, &c->s)) return 0;
        Obj *bo = vm_obj(vm, bmp);
        if (bo && !g_bLater && bo->len > B_ALPHA && bo->d[B_ALPHA]) c->hasA = surf_bitmap(vm, bo->d[B_ALPHA], &c->a);
        if (c->s.w == BB_SCREEN_W && c->s.h == BB_SCREEN_H && vm->cur) note_screen_bitmap(vm, vm->cur->procId, bmp);
    }
    else if (g_bLater && g->len > G_SURFACE && g->d[G_SURFACE]) {
        /* a window surface: GraphicsSurfaceImpl field 1 is its window, and
         * field 11 the native record whose first field marks it as live */
        Obj *sf = vm_obj(vm, g->d[G_SURFACE]);
        Win *w = sf && sf->len > 11 ? win_of(vm, sf->d[1]) : NULL;
        if (!w || !win_ensure_buf(w)) return 0;
        Obj *nd = vm_obj(vm, sf->d[11]);
        if (nd && nd->len >= 1 && !nd->d[0]) nd->d[0] = (uint32_t)w->id;
        c->s.raw = w->buf; c->s.w = w->bw; c->s.h = w->bh; c->s.bpp = 32; c->s.a32 = 1; c->s.stride = w->bw * 4; c->s.vm = vm;
    }
    else { c->s.fb = g_fb; c->s.w = BB_SCREEN_W; c->s.h = BB_SCREEN_H; c->s.bpp = 16; c->s.stride = BB_SCREEN_W * 2; c->s.vm = vm; }
    c->cx0 = (int)g->d[G_CLIPX]; c->cy0 = (int)g->d[G_CLIPY];
    c->cx1 = c->cx0 + (int)g->d[G_CLIPW]; c->cy1 = c->cy0 + (int)g->d[G_CLIPH];
    if (c->cx0 < 0) c->cx0 = 0;
    if (c->cy0 < 0) c->cy0 = 0;
    if (c->cx1 > c->s.w) c->cx1 = c->s.w;
    if (c->cy1 > c->s.h) c->cy1 = c->s.h;
    c->tx = (int)g->d[G_TX]; c->ty = (int)g->d[G_TY];
    c->color = g->d[G_COLOR] & 0xffffff;
    c->alpha = (int)g->d[G_ALPHA];
    if (c->alpha < 0 || c->alpha > 255) c->alpha = 255;
    return 1;
}

/* drawing into a bitmap with an alpha plane also makes the pixels opaque */
static inline void mark_alpha(GCtx *c, int x, int y, int a) {
    if (a >= 255) surf_put(&c->a, x, y, 255);
    else { int o = (int)surf_get(&c->a, x, y); surf_put(&c->a, x, y, (uint32_t)(o + (255 - o) * a / 255)); }
}
static inline void plot(GCtx *c, int x, int y, uint32_t rgb, int a) {
    if (x < c->cx0 || y < c->cy0 || x >= c->cx1 || y >= c->cy1) return;
    if (a >= 255) surf_put(&c->s, x, y, rgb);
    else if (a > 0 && c->s.a32) {
        /* source over a pixel that has its own alpha */
        int da = surf_geta(&c->s, x, y), oa = a + da * (255 - a) / 255;
        uint32_t d = surf_get(&c->s, x, y);
        uint32_t o = da ? blend(d, rgb, oa ? a * 255 / oa : 255) : rgb;
        surf_put_argb(&c->s, x, y, (uint32_t)oa << 24 | (o & 0xffffff));
    }
    else if (a > 0) surf_put(&c->s, x, y, blend(surf_get(&c->s, x, y), rgb, a));
    if (c->hasA && a > 0) mark_alpha(c, x, y, a);
}

static void fill(GCtx *c, int x, int y, int w, int h, uint32_t rgb, int a) {
    int x0 = x, y0 = y, x1 = x + w, y1 = y + h;
    if (x0 < c->cx0) x0 = c->cx0;
    if (y0 < c->cy0) y0 = c->cy0;
    if (x1 > c->cx1) x1 = c->cx1;
    if (y1 > c->cy1) y1 = c->cy1;
    if (x0 >= x1 || y0 >= y1) return;
    if (c->s.bpp == 16 && a >= 255) {
        if (c->hasA) for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) surf_put(&c->a, xx, yy, 255);
        uint16_t px = rgb_to_565(rgb);
        for (int yy = y0; yy < y1; yy++) {
            uint8_t *r = surf_row(&c->s, yy);
            if (!r) continue;
            for (int xx = x0; xx < x1; xx++) { r[2 * xx] = (uint8_t)px; r[2 * xx + 1] = (uint8_t)(px >> 8); }
        }
        return;
    }
    for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) plot(c, xx, yy, rgb, a);
}

static void hline(GCtx *c, int x0, int x1, int y, uint32_t rgb, int a) {
    if (x1 < x0) { int t = x0; x0 = x1; x1 = t; }
    fill(c, x0, y, x1 - x0 + 1, 1, rgb, a);
}

static void line(GCtx *c, int x0, int y0, int x1, int y1, uint32_t rgb, int a) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (int n = 0; n < 100000; n++) {
        plot(c, x0, y0, rgb, a);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void ellipse(GCtx *c, int cx, int cy, int rx, int ry, int filled, uint32_t rgb, int a) {
    if (rx < 0) rx = -rx;
    if (ry < 0) ry = -ry;
    if (!rx || !ry) { line(c, cx - rx, cy - ry, cx + rx, cy + ry, rgb, a); return; }
    for (int y = -ry; y <= ry; y++) {
        double f = 1.0 - (double)y * y / ((double)ry * ry);
        int w = (int)(rx * sqrt(f > 0 ? f : 0) + 0.5);
        if (filled) hline(c, cx - w, cx + w, cy + y, rgb, a);
        else { plot(c, cx - w, cy + y, rgb, a); plot(c, cx + w, cy + y, rgb, a); }
    }
    if (!filled) for (int x = -rx; x <= rx; x++) {
        double f = 1.0 - (double)x * x / ((double)rx * rx);
        int h = (int)(ry * sqrt(f > 0 ? f : 0) + 0.5);
        plot(c, cx + x, cy - h, rgb, a); plot(c, cx + x, cy + h, rgb, a);
    }
}

static void round_rect(GCtx *c, int x, int y, int w, int h, int aw, int ah, int filled, uint32_t rgb, int a) {
    int rx = aw / 2, ry = ah / 2;
    if (rx * 2 > w) rx = w / 2;
    if (ry * 2 > h) ry = h / 2;
    if (rx <= 0 || ry <= 0) {
        if (filled) fill(c, x, y, w, h, rgb, a);
        else { hline(c, x, x + w - 1, y, rgb, a); hline(c, x, x + w - 1, y + h - 1, rgb, a); fill(c, x, y, 1, h, rgb, a); fill(c, x + w - 1, y, 1, h, rgb, a); }
        return;
    }
    for (int yy = 0; yy < h; yy++) {
        int inset = 0;
        int dy = yy < ry ? ry - yy : (yy >= h - ry ? yy - (h - ry - 1) : 0);
        if (dy) { double f = 1.0 - (double)dy * dy / ((double)ry * ry); inset = rx - (int)(rx * sqrt(f > 0 ? f : 0) + 0.5); }
        if (filled) hline(c, x + inset, x + w - 1 - inset, y + yy, rgb, a);
        else if (yy == 0 || yy == h - 1) hline(c, x + inset, x + w - 1 - inset, y + yy, rgb, a);
        else { plot(c, x + inset, y + yy, rgb, a); plot(c, x + w - 1 - inset, y + yy, rgb, a); }
    }
}

int bbg_ctx(BBVM *vm, ref_t g, GCtx *c) { return gctx(vm, g, c); }
void bbg_plot(GCtx *c, int x, int y, uint32_t rgb, int a) { plot(c, x, y, rgb, a); }
void bbg_fill(GCtx *c, int x, int y, int w, int h, uint32_t rgb, int a) { fill(c, x, y, w, h, rgb, a); }

/* ------------------------------------------------------------------ */
/* context stack (kept natively per Graphics object)                   */

typedef struct GState { int cx, cy, cw, ch, tx, ty; uint32_t color, alpha, bg, style, font; } GState;
typedef struct GStack { int n, cap; GState *s; } GStack;

static void gstack_free(void *p) { GStack *s = p; if (s) { free(s->s); free(s); } }
static GStack *gstack(Obj *g) {
    if (!g->host) { g->host = calloc(1, sizeof(GStack)); g->hostFree = gstack_free; }
    return g->host;
}

static int push_ctx(BBVM *vm, ref_t gr, int x, int y, int w, int h, int dx, int dy, int region) {
    Obj *g = vm_obj(vm, gr);
    if (!g || g->len < 64) return 0;
    GStack *st = gstack(g);
    if (st->n == st->cap) {
        st->cap = st->cap ? st->cap * 2 : 16;
        st->s = realloc(st->s, (size_t)st->cap * sizeof *st->s);
    }
    GState *p = &st->s[st->n++];
    p->cx = (int)g->d[G_CLIPX]; p->cy = (int)g->d[G_CLIPY]; p->cw = (int)g->d[G_CLIPW]; p->ch = (int)g->d[G_CLIPH];
    p->tx = (int)g->d[G_TX]; p->ty = (int)g->d[G_TY];
    /* the context also keeps the colours, drawing style and font */
    p->color = g->d[G_COLOR]; p->alpha = g->d[G_ALPHA]; p->bg = g->d[G_BG]; p->style = g->d[G_STYLE]; p->font = g->d[G_FONT];
    int ax = x + p->tx, ay = y + p->ty;
    int x0 = ax > p->cx ? ax : p->cx, y0 = ay > p->cy ? ay : p->cy;
    int x1 = ax + w < p->cx + p->cw ? ax + w : p->cx + p->cw;
    int y1 = ay + h < p->cy + p->ch ? ay + h : p->cy + p->ch;
    if (x1 < x0) x1 = x0;
    if (y1 < y0) y1 = y0;
    g->d[G_CLIPX] = (uint32_t)x0; g->d[G_CLIPY] = (uint32_t)y0;
    g->d[G_CLIPW] = (uint32_t)(x1 - x0); g->d[G_CLIPH] = (uint32_t)(y1 - y0);
    if (region) { g->d[G_TX] = (uint32_t)(ax - dx); g->d[G_TY] = (uint32_t)(ay - dy); }
    else { g->d[G_TX] = (uint32_t)(p->tx + dx); g->d[G_TY] = (uint32_t)(p->ty + dy); }
    g->d[G_DEPTH] = (uint32_t)st->n;
    return x1 > x0 && y1 > y0;
}

static void pop_ctx(BBVM *vm, ref_t gr) {
    Obj *g = vm_obj(vm, gr);
    if (!g || !g->host) return;
    GStack *st = g->host;
    if (!st->n) return;
    GState *p = &st->s[--st->n];
    g->d[G_CLIPX] = (uint32_t)p->cx; g->d[G_CLIPY] = (uint32_t)p->cy; g->d[G_CLIPW] = (uint32_t)p->cw; g->d[G_CLIPH] = (uint32_t)p->ch;
    g->d[G_TX] = (uint32_t)p->tx; g->d[G_TY] = (uint32_t)p->ty;
    g->d[G_COLOR] = p->color; g->d[G_ALPHA] = p->alpha; g->d[G_BG] = p->bg; g->d[G_STYLE] = p->style; g->d[G_FONT] = p->font;
    g->d[G_DEPTH] = (uint32_t)st->n;
}

static int rect_of(BBVM *vm, ref_t r, int *x, int *y, int *w, int *h) {
    Obj *o = vm_obj(vm, r);
    if (!o || o->len < 4) return 0;
    *x = (int)o->d[0]; *y = (int)o->d[1]; *w = (int)o->d[2]; *h = (int)o->d[3];
    return 1;
}

/* ------------------------------------------------------------------ */
/* Graphics natives                                                     */

#define GC(c) GCtx c; if (!gctx(vm, a[0], &c)) return NAT_OK

/* Each application process paints into its own backbuffer bitmap; the LCD
 * shows the backbuffer of the visible process (InternalServices
 * .setVisibleProcess), refreshed whenever the UI engine finishes a paint. */
typedef struct BackBuf { int pid; ref_t bmp; } BackBuf;
static BackBuf g_bb[256]; static int g_nbb;
static int g_visiblePid = -1;

/* hardware overlays: bitmaps the display controller draws over the LCD */
typedef struct Overlay { int used, id, x, y, visible; ref_t bmp; } Overlay;
static Overlay g_ov[16];
static void draw_overlays(BBVM *vm) {
    for (int i = 0; i < 16; i++) if (g_ov[i].used && g_ov[i].visible) {
        Surf s, al;
        Obj *bo = vm_obj(vm, g_ov[i].bmp);
        if (!bo || !surf_bitmap(vm, g_ov[i].bmp, &s)) continue;
        int hasA = bmp_alpha_plane(vm, g_ov[i].bmp, &al);
        for (int y = 0; y < s.h; y++) for (int x = 0; x < s.w; x++) {
            int dx = g_ov[i].x + x, dy = g_ov[i].y + y;
            if (dx < 0 || dy < 0 || dx >= BB_SCREEN_W || dy >= BB_SCREEN_H) continue;
            uint32_t v = surf_get(&s, x, y);
            int a8 = src_alpha(&s, hasA, &al, x, y);
            uint16_t *p = &g_fb[dy * BB_SCREEN_W + dx];
            *p = rgb_to_565(blend(rgb565_to_rgb(*p), v, a8));
        }
    }
}

static void present_why(BBVM *vm, const char *why) {
    if (getenv("BBGFXLOG")) { for (int i = 0; i < g_nbb; i++) vm_log(vm, "present(%s): pid %d bmp %x%s", why, g_bb[i].pid, g_bb[i].bmp, g_bb[i].pid == g_visiblePid ? " (visible)" : ""); }
    for (int i = 0; i < g_nbb; i++) if (g_bb[i].pid == g_visiblePid) {
        Surf s;
        if (!surf_bitmap(vm, g_bb[i].bmp, &s) || s.bpp != 16) return;
        int w = s.w < BB_SCREEN_W ? s.w : BB_SCREEN_W, h = s.h < BB_SCREEN_H ? s.h : BB_SCREEN_H;
        for (int y = 0; y < h; y++) {
            uint8_t *r = surf_row(&s, y);
            if (r) memcpy(g_fb + (size_t)y * BB_SCREEN_W, r, (size_t)w * 2);
        }
        draw_overlays(vm);
        g_frame++;
        return;
    }
}

/* the screen-sized bitmap a process painted last is what it shows */
static void note_screen_bitmap(BBVM *vm, int pid, ref_t bmp) {
    int i;
    for (i = 0; i < g_nbb; i++) if (g_bb[i].pid == pid) break;
    if (i == g_nbb) { if (g_nbb == 256) return; g_nbb++; }
    if (g_bb[i].bmp != bmp) {
        Obj *b = vm_obj(vm, bmp);
        if (b) b->flags |= OF_PERM;
    }
    g_bb[i].pid = pid; g_bb[i].bmp = bmp;
}

NAT(g_createFrontbuffer) { UNUSED; return NAT_OK; }
NAT(g_createBackbuffer) {   /* (Bitmap) on a Graphics: draw into it */
    UNUSED;
    Obj *g = vm_obj(vm, a[0]);
    if (g && g->len > G_BITMAP) g->d[G_BITMAP] = a[1];
    return NAT_OK;
}
NAT(g_getDirtyRegion) {   /* (XYRect): the engine finished painting */
    UNUSED;
    Obj *r = vm_obj(vm, a[1]);
    if (r && r->len >= 4) { r->d[0] = 0; r->d[1] = 0; r->d[2] = BB_SCREEN_W; r->d[3] = BB_SCREEN_H; }
    if (t->procId == g_visiblePid) present_why(vm, "dirty");
    return NAT_OK;
}
NAT(g_updateFromBackBuffer) {   /* (x, y, w, h, ?, ?) on the backbuffer's Graphics */
    UNUSED;
    Obj *g = vm_obj(vm, a[0]);
    if (g && g->len > G_BITMAP && g->d[G_BITMAP]) note_screen_bitmap(vm, t->procId, g->d[G_BITMAP]);
    if (t->procId == g_visiblePid) present_why(vm, "backbuffer");
    return NAT_OK;
}
static Overlay *ov_find(int id, int create) {
    for (int i = 0; i < 16; i++) if (g_ov[i].used && g_ov[i].id == id) return &g_ov[i];
    if (create) for (int i = 0; i < 16; i++) if (!g_ov[i].used) { memset(&g_ov[i], 0, sizeof g_ov[i]); g_ov[i].used = 1; g_ov[i].id = id; return &g_ov[i]; }
    return NULL;
}
NAT(ov_set) {   /* static (display, id, Bitmap, x, y, visible) */
    UNUSED;
    Overlay *o = ov_find((int)a[1], 1);
    if (o) { o->bmp = a[2]; o->x = (int)a[3]; o->y = (int)a[4]; o->visible = (int)a[5]; Obj *b = vm_obj(vm, a[2]); if (b) b->flags |= OF_PERM; }
    if (getenv("BBGFXLOG")) {
        Surf s; Obj *b = vm_obj(vm, a[2]);
        int ok = surf_bitmap(vm, a[2], &s);
        vm_log(vm, "overlay %d bmp %x %dx%d bpp %d alpha %x at %d,%d vis %d", (int)a[1], a[2], ok ? s.w : -1, ok ? s.h : -1, ok ? s.bpp : -1, b && b->len > B_ALPHA ? b->d[B_ALPHA] : 0, (int)a[3], (int)a[4], (int)a[5]);
    }
    return NAT_OK;
}
NAT(ov_delete) { UNUSED; Overlay *o = ov_find((int)a[1], 0); if (o) o->used = 0; return NAT_OK; }
NAT(ov_isSet) { UNUSED; ret[0] = ov_find((int)a[1], 0) != NULL; return NAT_OK; }
NAT(ov_handle) { UNUSED; ret[0] = a[1]; return NAT_OK; }
NAT(ov_position) { UNUSED; Overlay *o = ov_find((int)a[1], 0); if (o) { o->x = (int)a[2]; o->y = (int)a[3]; } ret[0] = o != NULL; return NAT_OK; }
NAT(ov_state) { UNUSED; Overlay *o = ov_find((int)a[1], 0); if (o) o->visible = (int)a[2]; ret[0] = o != NULL; return NAT_OK; }
NAT(ov_update) { UNUSED; Overlay *o = ov_find((int)a[1], 0); if (o) o->bmp = a[2]; ret[0] = o != NULL; return NAT_OK; }
NAT(ov_disable) { UNUSED; for (int i = 0; i < 16; i++) g_ov[i].visible = 0; return NAT_OK; }

NAT(g_setVisibleProcess) { UNUSED; g_visiblePid = (int)a[1]; if (getenv("BBGFXLOG")) vm_log(vm, "visible pid %d (%d) caller pid %d, %d backbuffers", (int)a[0], (int)a[1], t->procId, g_nbb); present_why(vm, "visible"); return NAT_OK; }
NAT(g_resetStack) {
    UNUSED;
    Obj *g = vm_obj(vm, a[0]);
    if (g && g->host) ((GStack *)g->host)->n = 0;
    if (g && g->len > 12) g->d[G_DEPTH] = 0;
    return NAT_OK;
}
NAT(g_pushContext6) { UNUSED; ret[0] = (uint32_t)push_ctx(vm, a[0], (int)a[1], (int)a[2], (int)a[3], (int)a[4], (int)a[5], (int)a[6], 0); return NAT_OK; }
NAT(g_pushContextR) {
    UNUSED; int x, y, w, h;
    if (!rect_of(vm, a[1], &x, &y, &w, &h)) { ret[0] = 0; return NAT_OK; }
    ret[0] = (uint32_t)push_ctx(vm, a[0], x, y, w, h, (int)a[2], (int)a[3], 0);
    return NAT_OK;
}
NAT(g_pushRegion6) { UNUSED; ret[0] = (uint32_t)push_ctx(vm, a[0], (int)a[1], (int)a[2], (int)a[3], (int)a[4], (int)a[5], (int)a[6], 1); return NAT_OK; }
NAT(g_pushRegionR2) {
    UNUSED; int x, y, w, h;
    if (!rect_of(vm, a[1], &x, &y, &w, &h)) { ret[0] = 0; return NAT_OK; }
    ret[0] = (uint32_t)push_ctx(vm, a[0], x, y, w, h, (int)a[2], (int)a[3], 1);
    return NAT_OK;
}
NAT(g_pushRegionR) {
    UNUSED; int x, y, w, h;
    if (!rect_of(vm, a[1], &x, &y, &w, &h)) { ret[0] = 0; return NAT_OK; }
    ret[0] = (uint32_t)push_ctx(vm, a[0], x, y, w, h, 0, 0, 1);
    return NAT_OK;
}
NAT(g_popContext) { UNUSED; pop_ctx(vm, a[0]); return NAT_OK; }

NAT(g_fillRect) { UNUSED; GC(c); if (getenv("BBGFXLOG")) vm_log(vm, "fillRect %d,%d %dx%d clip %d,%d-%d,%d t %d,%d col %06x a %d bmp %d", (int)a[1], (int)a[2], (int)a[3], (int)a[4], c.cx0, c.cy0, c.cx1, c.cy1, c.tx, c.ty, c.color, c.alpha, c.s.fb == NULL); fill(&c, (int)a[1] + c.tx, (int)a[2] + c.ty, (int)a[3], (int)a[4], c.color, c.alpha); return NAT_OK; }
NAT(g_drawRect) {
    UNUSED; GC(c);
    int x = (int)a[1] + c.tx, y = (int)a[2] + c.ty, w = (int)a[3], h = (int)a[4];
    if (w <= 0 || h <= 0) return NAT_OK;
    fill(&c, x, y, w, 1, c.color, c.alpha); fill(&c, x, y + h - 1, w, 1, c.color, c.alpha);
    fill(&c, x, y + 1, 1, h - 2, c.color, c.alpha); fill(&c, x + w - 1, y + 1, 1, h - 2, c.color, c.alpha);
    return NAT_OK;
}
NAT(g_clear) { UNUSED; GC(c); uint32_t bg = c.g->d[G_BG] & 0xffffff; fill(&c, c.cx0, c.cy0, c.cx1 - c.cx0, c.cy1 - c.cy0, bg, 255); return NAT_OK; }
NAT(g_clear4) { UNUSED; GC(c); uint32_t bg = c.g->d[G_BG] & 0xffffff; fill(&c, (int)a[1] + c.tx, (int)a[2] + c.ty, (int)a[3], (int)a[4], bg, 255); return NAT_OK; }
NAT(g_clearR) {
    UNUSED; GC(c); int x, y, w, h;
    if (!rect_of(vm, a[1], &x, &y, &w, &h)) return NAT_OK;
    fill(&c, x + c.tx, y + c.ty, w, h, c.g->d[G_BG] & 0xffffff, 255);
    return NAT_OK;
}
/* Graphics.drawPath(x[], y[], types[], colors[], offsets[], filled, closed):
 * paths of end points (type 0) with quadratic (1) or cubic (2) Bezier control
 * points, split into sub-paths by offsets[]. Curves are flattened; fills use
 * an even-odd scanline fill in the current colour (shading colours ignored). */
#define PATH_MAX_PTS 4096
static int path_flatten(const int32_t *x, const int32_t *y, const uint8_t *ty, int from, int to,
                        int *ox, int *oy, int max) {
    int n = 0;
    for (int i = from; i < to && n < max; ) {
        int t = ty ? ty[i] : 0;
        if (t == 0 || i == from) { ox[n] = x[i]; oy[n] = y[i]; n++; i++; continue; }
        int px = ox[n - 1], py = oy[n - 1];
        if (t == 1 && i + 1 < to) {                      /* quadratic: control, end */
            for (int k = 1; k <= 8 && n < max; k++) {
                float u = k / 8.0f, v = 1 - u;
                ox[n] = (int)(v*v*px + 2*v*u*x[i] + u*u*x[i+1]); oy[n] = (int)(v*v*py + 2*v*u*y[i] + u*u*y[i+1]); n++;
            }
            i += 2;
        } else if (t == 2 && i + 2 < to) {               /* cubic: control, control, end */
            for (int k = 1; k <= 12 && n < max; k++) {
                float u = k / 12.0f, v = 1 - u;
                ox[n] = (int)(v*v*v*px + 3*v*v*u*x[i] + 3*v*u*u*x[i+1] + u*u*u*x[i+2]);
                oy[n] = (int)(v*v*v*py + 3*v*v*u*y[i] + 3*v*u*u*y[i+1] + u*u*u*y[i+2]); n++;
            }
            i += 3;
        } else { ox[n] = x[i]; oy[n] = y[i]; n++; i++; }
    }
    return n;
}

static int cmp_int(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

NAT(g_drawPath) {
    UNUSED; GC(c);
    Obj *xo = vm_obj(vm, a[1]), *yo = vm_obj(vm, a[2]), *to = vm_obj(vm, a[3]), *oo = vm_obj(vm, a[5]);
    int filled = (int)a[6], closed = (int)a[7];
    if (!xo || !yo) return NAT_OK;
    int npts = (int)(xo->len < yo->len ? xo->len : yo->len);
    const int32_t *X = (const int32_t *)xo->d, *Y = (const int32_t *)yo->d;
    const uint8_t *T = to && to->len >= (uint32_t)npts ? (const uint8_t *)to->d : NULL;
    int nsub = oo ? (int)oo->len : 1;
    static int fx[PATH_MAX_PTS], fy[PATH_MAX_PTS], xs[PATH_MAX_PTS];
    static int sub[64];
    int total = 0, ns = 0;
    for (int s2 = 0; s2 < nsub && ns < 63; s2++) {
        int from = oo ? (int)((const int32_t *)oo->d)[s2] : 0;
        int end = oo && s2 + 1 < nsub ? (int)((const int32_t *)oo->d)[s2 + 1] : npts;
        if (from < 0 || end > npts || from >= end) continue;
        sub[ns++] = total;
        total += path_flatten(X, Y, T, from, end, fx + total, fy + total, PATH_MAX_PTS - total);
    }
    sub[ns] = total;
    if (!filled) {
        for (int s2 = 0; s2 < ns; s2++) {
            int b0 = sub[s2], b1 = sub[s2 + 1];
            for (int i = b0; i + 1 < b1; i++) line(&c, fx[i] + c.tx, fy[i] + c.ty, fx[i+1] + c.tx, fy[i+1] + c.ty, c.color, c.alpha);
            if (closed && b1 - b0 > 2) line(&c, fx[b1-1] + c.tx, fy[b1-1] + c.ty, fx[b0] + c.tx, fy[b0] + c.ty, c.color, c.alpha);
        }
        return NAT_OK;
    }
    int ymin = 1 << 30, ymax = -(1 << 30);
    for (int i = 0; i < total; i++) { if (fy[i] < ymin) ymin = fy[i]; if (fy[i] > ymax) ymax = fy[i]; }
    for (int yy = ymin; yy <= ymax; yy++) {
        int n = 0; float sy = yy + 0.5f;
        for (int s2 = 0; s2 < ns; s2++) {
            int b0 = sub[s2], b1 = sub[s2 + 1];
            for (int i = b0; i < b1 && n < PATH_MAX_PTS; i++) {
                int j = i + 1 < b1 ? i + 1 : b0;           /* fills are always closed */
                float y0 = fy[i], y1 = fy[j];
                if ((y0 <= sy && y1 > sy) || (y1 <= sy && y0 > sy))
                    xs[n++] = (int)(fx[i] + (sy - y0) * (fx[j] - fx[i]) / (y1 - y0) + 0.5f);
            }
        }
        qsort(xs, n, sizeof *xs, cmp_int);
        for (int k = 0; k + 1 < n; k += 2)
            if (xs[k+1] > xs[k]) fill(&c, xs[k] + c.tx, yy + c.ty, xs[k+1] - xs[k], 1, c.color, c.alpha);
    }
    return NAT_OK;
}

NAT(g_drawLine) { UNUSED; GC(c); line(&c, (int)a[1] + c.tx, (int)a[2] + c.ty, (int)a[3] + c.tx, (int)a[4] + c.ty, c.color, c.alpha); return NAT_OK; }
NAT(g_drawPoint) { UNUSED; GC(c); plot(&c, (int)a[1] + c.tx, (int)a[2] + c.ty, c.color, c.alpha); return NAT_OK; }
NAT(g_fillRoundRect) { UNUSED; GC(c); round_rect(&c, (int)a[1] + c.tx, (int)a[2] + c.ty, (int)a[3], (int)a[4], (int)a[5], (int)a[6], 1, c.color, c.alpha); return NAT_OK; }
NAT(g_drawRoundRect) { UNUSED; GC(c); round_rect(&c, (int)a[1] + c.tx, (int)a[2] + c.ty, (int)a[3], (int)a[4], (int)a[5], (int)a[6], 0, c.color, c.alpha); return NAT_OK; }
NAT(g_fillArc) { /* (x, y, w, h, start, extent): full ellipses only for now */
    UNUSED; GC(c);
    int w = (int)a[3], h = (int)a[4];
    ellipse(&c, (int)a[1] + c.tx + w / 2, (int)a[2] + c.ty + h / 2, w / 2, h / 2, 1, c.color, c.alpha);
    return NAT_OK;
}
NAT(g_drawArc) {
    UNUSED; GC(c);
    int w = (int)a[3], h = (int)a[4];
    ellipse(&c, (int)a[1] + c.tx + w / 2, (int)a[2] + c.ty + h / 2, w / 2, h / 2, 0, c.color, c.alpha);
    return NAT_OK;
}
/* fillEllipse32(cx, cy, px, py, qx, qy, start, end): fixed 16.16 */
NAT(g_fillEllipse32) {
    UNUSED; GC(c);
    int cx = ((int32_t)a[1] >> 16) + c.tx, cy = ((int32_t)a[2] >> 16) + c.ty;
    int rx = abs(((int32_t)a[3] >> 16) - ((int32_t)a[1] >> 16)) + abs(((int32_t)a[5] >> 16) - ((int32_t)a[1] >> 16));
    int ry = abs(((int32_t)a[4] >> 16) - ((int32_t)a[2] >> 16)) + abs(((int32_t)a[6] >> 16) - ((int32_t)a[2] >> 16));
    ellipse(&c, cx, cy, rx, ry, 1, c.color, c.alpha);
    return NAT_OK;
}
NAT(g_drawEllipse32) {
    UNUSED; GC(c);
    int cx = ((int32_t)a[1] >> 16) + c.tx, cy = ((int32_t)a[2] >> 16) + c.ty;
    int rx = abs(((int32_t)a[3] >> 16) - ((int32_t)a[1] >> 16)) + abs(((int32_t)a[5] >> 16) - ((int32_t)a[1] >> 16));
    int ry = abs(((int32_t)a[4] >> 16) - ((int32_t)a[2] >> 16)) + abs(((int32_t)a[6] >> 16) - ((int32_t)a[2] >> 16));
    ellipse(&c, cx, cy, rx, ry, 0, c.color, c.alpha);
    return NAT_OK;
}
NAT(g_fillRect32) { /* 16.16 coordinates */
    UNUSED; GC(c);
    fill(&c, ((int32_t)a[1] >> 16) + c.tx, ((int32_t)a[2] >> 16) + c.ty, (int32_t)a[3] >> 16, (int32_t)a[4] >> 16, c.color, c.alpha);
    return NAT_OK;
}
NAT(g_invert) {
    UNUSED; GC(c);
    int x0 = (int)a[1] + c.tx, y0 = (int)a[2] + c.ty, x1 = x0 + (int)a[3], y1 = y0 + (int)a[4];
    if (x0 < c.cx0) x0 = c.cx0;
    if (y0 < c.cy0) y0 = c.cy0;
    if (x1 > c.cx1) x1 = c.cx1;
    if (y1 > c.cy1) y1 = c.cy1;
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) surf_put(&c.s, x, y, surf_get(&c.s, x, y) ^ 0xffffff);
    return NAT_OK;
}
NAT(g_invertR) {
    UNUSED; int x, y, w, h;
    if (!rect_of(vm, a[1], &x, &y, &w, &h)) return NAT_OK;
    uint32_t b[5] = { a[0], (uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h };
    return g_invert(vm, t, b, ret);
}
NAT(g_copyArea) { /* (x, y, w, h, dx, dy) */
    UNUSED; GC(c);
    int x = (int)a[1] + c.tx, y = (int)a[2] + c.ty, w = (int)a[3], h = (int)a[4], dx = (int)a[5], dy = (int)a[6];
    if (w <= 0 || h <= 0) { ret[0] = 1; return NAT_OK; }
    uint32_t *tmp = malloc((size_t)w * h * 4);
    for (int yy = 0; yy < h; yy++) for (int xx = 0; xx < w; xx++)
        tmp[yy * w + xx] = (x + xx >= 0 && y + yy >= 0 && x + xx < c.s.w && y + yy < c.s.h) ? surf_get(&c.s, x + xx, y + yy) : 0;
    for (int yy = 0; yy < h; yy++) for (int xx = 0; xx < w; xx++) plot(&c, x + xx + dx, y + yy + dy, tmp[yy * w + xx], 255);
    free(tmp);
    ret[0] = 1;
    return NAT_OK;
}
NAT(g_updateDisplay) {
    UNUSED;
    Obj *g = vm_obj(vm, a[0]);
    if (g && g->len > G_BITMAP && g->d[G_BITMAP]) { if (t->procId == g_visiblePid) present_why(vm, "update"); }
    else g_frame++;
    return NAT_OK;
}
NAT(g_isRopSupported) { UNUSED; ret[0] = 1; return NAT_OK; }
NAT(g_getNearestColor) { UNUSED; ret[0] = rgb565_to_rgb(rgb_to_565(a[1])); return NAT_OK; }
NAT(g_fitsInCache) { UNUSED; ret[0] = 1; return NAT_OK; }

/* Blit a bitmap region: (x, y, w, h, bitmap, left, top) */
static void blit(BBVM *vm, GCtx *c, int x, int y, int w, int h, ref_t bmp, int left, int top) {
    Surf src, al;
    if (!surf_bitmap(vm, bmp, &src)) return;
    Obj *bo = vm_obj(vm, bmp);
    int hasAlpha = bmp_alpha_plane(vm, bmp, &al);
    int trans = (int)bo->d[B_TRANS];
    if (getenv("BBGFXLOG")) vm_log(vm, "blit %x %dx%d bpp %d alpha %d trans %x -> [%x %dx%d] %d,%d %dx%d from %d,%d ga %d", bmp, src.w, src.h, src.bpp, hasAlpha, trans, c->g->d[G_BITMAP], c->s.w, c->s.h, x, y, w, h, left, top, c->alpha);
    for (int yy = 0; yy < h; yy++) {
        int sy = top + yy, dy = y + yy;
        if (sy < 0 || sy >= src.h || dy < c->cy0 || dy >= c->cy1) continue;
        for (int xx = 0; xx < w; xx++) {
            int sx = left + xx, dx = x + xx;
            if (sx < 0 || sx >= src.w || dx < c->cx0 || dx >= c->cx1) continue;
            uint32_t v = surf_get(&src, sx, sy);
            int a8 = c->alpha;
            if (src.bpp < 16) {
                /* monochrome source: set pixels draw in the current colour */
                if (!v) continue;
                v = c->color;
            }
            if (hasAlpha || src.a32) {
                a8 = a8 * src_alpha(&src, hasAlpha, &al, sx, sy) / 255;
            } else if (trans >= 0 && src.bpp == 16 && (v & 0xffffff) == (rgb565_to_rgb(rgb_to_565((uint32_t)trans)) & 0xffffff)) continue;
            plot(c, dx, dy, v, a8);
        }
    }
}

NAT(g_drawBitmap) { UNUSED; GC(c); blit(vm, &c, (int)a[1] + c.tx, (int)a[2] + c.ty, (int)a[3], (int)a[4], a[5], (int)a[6], (int)a[7]); return NAT_OK; }
NAT(g_drawBitmapR) {
    UNUSED; GC(c); int x, y, w, h;
    if (!rect_of(vm, a[1], &x, &y, &w, &h)) return NAT_OK;
    blit(vm, &c, x + c.tx, y + c.ty, w, h, a[2], (int)a[3], (int)a[4]);
    return NAT_OK;
}
NAT(g_rop) { /* rop(rop, x, y, w, h, bitmap, left, top) */
    UNUSED; GC(c);
    blit(vm, &c, (int)a[2] + c.tx, (int)a[3] + c.ty, (int)a[4], (int)a[5], a[6], (int)a[7], (int)a[8]);
    return NAT_OK;
}
NAT(g_tileRop) { /* tileRop(rop, x, y, w, h, bitmap, dx, dy) */
    UNUSED; GC(c);
    Surf src;
    if (!surf_bitmap(vm, a[6], &src) || src.w <= 0 || src.h <= 0) return NAT_OK;
    int x = (int)a[2] + c.tx, y = (int)a[3] + c.ty, w = (int)a[4], h = (int)a[5], ox = (int)a[7], oy = (int)a[8];
    for (int yy = 0; yy < h; yy += src.h) for (int xx = 0; xx < w; xx += src.w) {
        int bw = src.w < w - xx ? src.w : w - xx, bh = src.h < h - yy ? src.h : h - yy;
        blit(vm, &c, x + xx, y + yy, bw, bh, a[6], ((ox % src.w) + src.w) % src.w, ((oy % src.h) + src.h) % src.h);
    }
    return NAT_OK;
}
/* drawRGB/drawARGB(int[] data, offset, scanLength, x, y, w, h) */
static int draw_rgb(BBVM *vm, uint32_t *a, int useAlpha) {
    GCtx c;
    if (!gctx(vm, a[0], &c)) return NAT_OK;
    Obj *d = vm_obj(vm, a[1]);
    if (!d) return NAT_OK;
    int off = (int)a[2], scan = (int)a[3], x = (int)a[4] + c.tx, y = (int)a[5] + c.ty, w = (int)a[6], h = (int)a[7];
    for (int yy = 0; yy < h; yy++) for (int xx = 0; xx < w; xx++) {
        int64_t i = (int64_t)off + (int64_t)yy * scan + xx;
        if (i < 0 || i >= d->len) continue;
        uint32_t v = d->d[i];
        int al = useAlpha ? (int)(v >> 24) : 255;
        plot(&c, x + xx, y + yy, v & 0xffffff, al * c.alpha / 255);
    }
    return NAT_OK;
}
NAT(g_drawRGB) { UNUSED; return draw_rgb(vm, a, 0); }
NAT(g_drawARGB) { UNUSED; return draw_rgb(vm, a, 1); }

/* ------------------------------------------------------------------ */
/* Bitmap natives                                                       */

/* allocateRAMBitmap(size, byte[] init, byte fill) */
NAT(bm_allocateRAM) {
    UNUSED;
    Obj *b = vm_obj(vm, a[0]);
    if (!b) return NAT_OK;
    uint32_t size = a[1];
    ref_t arr = vm_new_array(vm, BT_BYTE, NULL, 1, size + 4);
    b = vm_obj(vm, a[0]);
    Obj *o = vm_obj(vm, arr);
    Obj *init = vm_obj(vm, a[2]);
    if (init) memcpy(o->d, init->d, init->len < size ? init->len : size);
    else memset(o->d, (int)(int8_t)a[3], size);
    b->d[B_DATA] = arr;
    b->d[B_BANDS] = 1;
    b->d[B_RPB] = b->d[B_H];
    return NAT_OK;
}
/* getARGB(int[] argb, offset, scanLength, x, y, w, h [, boolean]) */
NAT(bm_getARGB) {
    UNUSED;
    Surf s, al;
    if (!surf_bitmap(vm, a[0], &s)) return NAT_OK;
    int hasAlpha = bmp_alpha_plane(vm, a[0], &al);
    Obj *d = vm_obj(vm, a[1]);
    if (!d) { vm_throw(vm, t, "java.lang.NullPointerException", NULL); return NAT_THROWN; }
    int off = (int)a[2], scan = (int)a[3], x = (int)a[4], y = (int)a[5], w = (int)a[6], h = (int)a[7];
    for (int yy = 0; yy < h; yy++) for (int xx = 0; xx < w; xx++) {
        int64_t i = (int64_t)off + (int64_t)yy * scan + xx;
        if (i < 0 || i >= d->len) continue;
        int sx = x + xx, sy = y + yy;
        if (sx < 0 || sy < 0 || sx >= s.w || sy >= s.h) { d->d[i] = 0; continue; }
        uint32_t v = surf_get(&s, sx, sy);
        if (s.bpp < 16) v = v ? 0x000000 : 0xffffff;
        uint32_t av = (uint32_t)src_alpha(&s, hasAlpha, &al, sx, sy);
        d->d[i] = (av << 24) | (v & 0xffffff);
    }
    return NAT_OK;
}
/* copyARGB(int[] argb, colourBpp, alphaBpp, offset, scanLength, x, y, w, h) -
 * write into this bitmap (and its alpha plane) */
NAT(bm_copyARGB) {
    UNUSED;
    Surf s, al;
    if (!surf_bitmap(vm, a[0], &s)) return NAT_OK;
    int hasAlpha = bmp_alpha_plane(vm, a[0], &al);
    Obj *d = vm_obj(vm, a[1]);
    if (!d) return NAT_OK;
    int off = (int)a[4], scan = (int)a[5], x = (int)a[6], y = (int)a[7], w = (int)a[8], h = (int)a[9];
    for (int yy = 0; yy < h; yy++) for (int xx = 0; xx < w; xx++) {
        int64_t i = (int64_t)off + (int64_t)yy * scan + xx;
        int sx = x + xx, sy = y + yy;
        if (i < 0 || i >= d->len || sx < 0 || sy < 0 || sx >= s.w || sy >= s.h) continue;
        uint32_t v = d->d[i];
        if (s.bpp == 32) { if (s.a32) surf_put_argb(&s, sx, sy, v); else surf_put(&s, sx, sy, v & 0xffffff); }
        else surf_put(&s, sx, sy, s.bpp == 16 ? (v & 0xffffff) : ((v & 0xffffff) < 0x808080 ? 255u : 0u));
        if (hasAlpha) surf_put(&al, sx, sy, v >> 24);
    }
    return NAT_OK;
}
/* getBppFromARGB(int[] argb, boolean alpha): colour depth needed (16), or
 * the alpha depth: 0 all opaque, 1 only fully clear/opaque, 4 otherwise */
NAT(bm_getBppFromARGB) {
    UNUSED;
    if (!a[1]) { ret[0] = 16; return NAT_OK; }
    Obj *d = vm_obj(vm, a[0]);
    int bpp = 0;
    for (uint32_t i = 0; d && i < d->len; i++) {
        uint32_t al = d->d[i] >> 24;
        if (al == 255) continue;
        if (al == 0) { if (bpp < 1) bpp = 1; }
        else { bpp = 4; break; }
    }
    ret[0] = (uint32_t)bpp;
    return NAT_OK;
}
NAT(bm_compare) {
    UNUSED;
    Surf x, y;
    ret[0] = 0;
    if (!surf_bitmap(vm, a[0], &x) || !surf_bitmap(vm, a[1], &y) || x.w != y.w || x.h != y.h || x.bpp != y.bpp) return NAT_OK;
    for (int j = 0; j < x.h; j++) for (int i = 0; i < x.w; i++) if (surf_get(&x, i, j) != surf_get(&y, i, j)) return NAT_OK;
    ret[0] = 1;
    return NAT_OK;
}
/* getScaledBitmap(srcX, srcY, srcW, srcH, Bitmap dst, dstX, dstY, dstW, dstH, filter) on this */
NAT(bm_getScaledBitmap) {
    UNUSED;
    Surf s, d;
    if (!surf_bitmap(vm, a[0], &s) || !surf_bitmap(vm, a[5], &d)) return NAT_OK;
    int sx = (int)a[1], sy = (int)a[2], sw = (int)a[3], sh = (int)a[4], dx = (int)a[6], dy = (int)a[7], dw = (int)a[8], dh = (int)a[9];
    if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return NAT_OK;
    for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++) {
        int px = sx + x * sw / dw, py = sy + y * sh / dh;
        if (px < s.w && py < s.h && dx + x < d.w && dy + y < d.h) {
            if (d.a32) surf_put_argb(&d, dx + x, dy + y, (uint32_t)surf_geta(&s, px, py) << 24 | surf_get(&s, px, py));
            else surf_put(&d, dx + x, dy + y, surf_get(&s, px, py));
        }
    }
    return NAT_OK;
}

/* ------------------------------------------------------------------ */
/* encoded images (stb_image)                                          */

enum { IMG_GIF = 1, IMG_PNG = 2, IMG_JPEG = 3, IMG_WBMP = 4, IMG_BMP = 5 };

static int image_type(const uint8_t *p, int n) {
    if (n >= 8 && !memcmp(p, "\x89PNG", 4)) return IMG_PNG;
    if (n >= 3 && p[0] == 0xff && p[1] == 0xd8) return IMG_JPEG;
    if (n >= 6 && !memcmp(p, "GIF8", 4)) return IMG_GIF;
    if (n >= 2 && p[0] == 'B' && p[1] == 'M') return IMG_BMP;
    return 0;
}
NAT(ei_getImageType) {
    UNUSED;
    Obj *d = vm_obj(vm, a[0]);
    if (!d) { ret[0] = 0; return NAT_OK; }
    uint32_t off = a[1], len = a[2];
    if (off > d->len) off = d->len;
    if (len > d->len - off) len = d->len - off;
    ret[0] = (uint32_t)image_type((uint8_t *)d->d + off, (int)len);
    return NAT_OK;
}

/* EncodedImage fields: 5 _data, 6 _offset, 7 _length, 10 info (ImageInfo subclass) */
static int ei_bytes(BBVM *vm, ref_t ei, const uint8_t **p, int *n) {
    Obj *e = vm_obj(vm, ei);
    if (!e || e->len < 11) return 0;
    Obj *d = vm_obj(vm, e->d[5]);
    if (!d) return 0;
    uint32_t off = e->d[6], len = e->d[7];
    if (off > d->len) off = d->len;
    if (len > d->len - off) len = d->len - off;
    *p = (const uint8_t *)d->d + off; *n = (int)len;
    return 1;
}

static int ei_populate(BBVM *vm, ref_t ei, int type) {
    const uint8_t *p; int n;
    Obj *e = vm_obj(vm, ei);
    if (!e || !ei_bytes(vm, ei, &p, &n)) return NAT_OK;
    bbg_layout(vm);
    Obj *info = vm_obj(vm, e->d[g_bLater ? 0 : 10]);
    if (!info) return NAT_OK;
    int w = 0, h = 0, comp = 0;
    stbi_info_from_memory(p, n, &w, &h, &comp);
    int alpha = comp == 2 || comp == 4;
    if (type == IMG_PNG && n > 26) {
        int ct = p[25];
        if (ct == 4 || ct == 6) alpha = 1;
        /* tRNS chunk also means transparency */
        for (int i = 8; i + 8 < n; ) {
            uint32_t L = (uint32_t)p[i] << 24 | p[i + 1] << 16 | p[i + 2] << 8 | p[i + 3];
            if (!memcmp(p + i + 4, "tRNS", 4)) { alpha = 1; break; }
            if (!memcmp(p + i + 4, "IDAT", 4)) break;
            i += 12 + (int)L;
        }
    }
    if (type == IMG_GIF) alpha = 1;
    info->d[0] = (uint32_t)type; info->d[1] = (uint32_t)w; info->d[2] = (uint32_t)h; info->d[3] = 1;
    info->d[4] = 0; info->d[5] = (uint32_t)alpha;
    if (g_bLater) {
        /* OS 6/7 ImageInfo: 6 animated, 7 has a background colour, 8 that colour;
         * PNGImageInfo: 9 colour type, 10 bit depth, 11 has alpha, 12 alpha depth */
        if (type == IMG_PNG && info->len >= 13) {
            info->d[9] = n > 25 ? p[25] : 2; info->d[10] = n > 24 ? p[24] : 8;
            info->d[11] = (uint32_t)alpha; info->d[12] = alpha ? 8 : 0;
        }
        return NAT_OK;
    }
    if (type == IMG_PNG && info->len >= 10) {
        info->d[6] = n > 25 ? p[25] : 2; info->d[7] = n > 24 ? p[24] : 8;
        info->d[8] = (uint32_t)alpha; info->d[9] = alpha ? 8 : 0;
    }
    return NAT_OK;
}
NAT(ei_populatePNG) { UNUSED; return ei_populate(vm, a[0], IMG_PNG); }
NAT(ei_populateJPEG) { UNUSED; return ei_populate(vm, a[0], IMG_JPEG); }
NAT(ei_populateBMP) { UNUSED; return ei_populate(vm, a[0], IMG_BMP); }
NAT(ei_populateGIF) { UNUSED; return ei_populate(vm, a[0], IMG_GIF); }

/* decode into dst (scaled to its size) and alpha */
static int ei_decode(BBVM *vm, ref_t ei, ref_t dst, ref_t alpha) {
    const uint8_t *p; int n;
    if (!ei_bytes(vm, ei, &p, &n)) return NAT_OK;
    int w, h, comp;
    uint8_t *px = stbi_load_from_memory(p, n, &w, &h, &comp, 4);
    if (!px) { vm_log(vm, "image decode failed: %s", stbi_failure_reason()); return NAT_OK; }
    Surf d, al;
    int hasD = surf_bitmap(vm, dst, &d), hasA = surf_bitmap(vm, alpha, &al);
    if (hasD && d.w > 0 && d.h > 0) {
        for (int y = 0; y < d.h; y++) for (int x = 0; x < d.w; x++) {
            int sx = x * w / d.w, sy = y * h / d.h;
            const uint8_t *q = px + ((size_t)sy * w + sx) * 4;
            if (d.a32) surf_put_argb(&d, x, y, (uint32_t)q[3] << 24 | (uint32_t)q[0] << 16 | q[1] << 8 | q[2]);
            else surf_put(&d, x, y, (uint32_t)q[0] << 16 | q[1] << 8 | q[2]);
            if (hasA && x < al.w && y < al.h) surf_put(&al, x, y, q[3]);
        }
    }
    stbi_image_free(px);
    return NAT_OK;
}
NAT(ei_getPNGImage) { UNUSED; return ei_decode(vm, a[0], a[1], a[2]); }
NAT(ei_getGIFImage) { UNUSED; return ei_decode(vm, a[0], a[1], a[2]); }
NAT(ei_getJPEGImage) { UNUSED; return ei_decode(vm, a[0], a[1], 0); }
NAT(ei_getBMPImage) { UNUSED; return ei_decode(vm, a[0], a[1], 0); }

/* drawTexturedPath(int[] xPts, int[] yPts, byte[] types, int[] offsets,
 * xOrigin, yOrigin, dux, dvx, duy, dvy, Bitmap texture): fill the polygon
 * with the texture; texture coordinates (16.16) step by du/dv per pixel from
 * the origin and wrap. Java ME's transformed drawRegion uses this. */
NAT(g_drawTexturedPath) {
    UNUSED; GC(c);
    Obj *xs = vm_obj(vm, a[1]), *ys = vm_obj(vm, a[2]);
    if (!xs || !ys || !xs->len || xs->len != ys->len) return NAT_OK;
    Surf src, al;
    if (!surf_bitmap(vm, a[11], &src) || src.w <= 0 || src.h <= 0) return NAT_OK;
    int hasAlpha = bmp_alpha_plane(vm, a[11], &al);
    int n = (int)xs->len;
    int px[64], py[64];
    if (n > 64) n = 64;
    int x0 = 1 << 30, y0 = 1 << 30, x1 = -(1 << 30), y1 = -(1 << 30);
    for (int i = 0; i < n; i++) {
        px[i] = (int32_t)xs->d[i] + c.tx; py[i] = (int32_t)ys->d[i] + c.ty;
        if (px[i] < x0) x0 = px[i];
        if (px[i] > x1) x1 = px[i];
        if (py[i] < y0) y0 = py[i];
        if (py[i] > y1) y1 = py[i];
    }
    if (x0 < c.cx0) x0 = c.cx0;
    if (y0 < c.cy0) y0 = c.cy0;
    if (x1 > c.cx1) x1 = c.cx1;
    if (y1 > c.cy1) y1 = c.cy1;
    int ox = (int32_t)a[5] + c.tx, oy = (int32_t)a[6] + c.ty;
    int64_t dux = (int32_t)a[7], dvx = (int32_t)a[8], duy = (int32_t)a[9], dvy = (int32_t)a[10];
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            /* even-odd test at the pixel centre */
            int in = 0;
            for (int i = 0, j = n - 1; i < n; j = i++) {
                if ((py[i] * 2 > y * 2 + 1) != (py[j] * 2 > y * 2 + 1)) {
                    int64_t num = (int64_t)(px[j] - px[i]) * (2 * y + 1 - 2 * py[i]);
                    int64_t den = 2 * (int64_t)(py[j] - py[i]);
                    int64_t xi2 = 2 * (int64_t)px[i] + (num * 2) / den;   /* 2*x of the edge */
                    if (2 * x + 1 < xi2) in = !in;
                }
            }
            if (!in) continue;
            /* sample at the pixel centre, so a mirrored or rotated image
             * starts on its last column instead of wrapping one round */
            int64_t u = ((2 * (x - ox) + 1) * dux + (2 * (y - oy) + 1) * duy) >> 1;
            int64_t v = ((2 * (x - ox) + 1) * dvx + (2 * (y - oy) + 1) * dvy) >> 1;
            int sx = (int)(u >> 16) % src.w, sy = (int)(v >> 16) % src.h;
            if (sx < 0) sx += src.w;
            if (sy < 0) sy += src.h;
            uint32_t col = surf_get(&src, sx, sy);
            int a8 = c.alpha;
            if (hasAlpha || src.a32) a8 = a8 * src_alpha(&src, hasAlpha, &al, sx, sy) / 255;
            plot(&c, x, y, col, a8);
        }
    }
    return NAT_OK;
}

/* drawImageInternal(x, y, w, h, EncodedImage, frame, left, top, decodeMode,
 * scaledWidth, scaledHeight): draw part of the image, scaled to the given size */
NAT(g_drawImage) {
    UNUSED; GC(c);
    const uint8_t *p; int n;
    if (!ei_bytes(vm, a[5], &p, &n)) return NAT_OK;
    int iw, ih, comp;
    uint8_t *px = stbi_load_from_memory(p, n, &iw, &ih, &comp, 4);
    if (!px) return NAT_OK;
    int x = (int)a[1] + c.tx, y = (int)a[2] + c.ty, w = (int)a[3], h = (int)a[4];
    int left = (int)a[7], top = (int)a[8];
    int sw = (int)a[10], sh = (int)a[11];
    if (sw <= 0 || sw > 8 * iw + 4096) sw = iw;
    if (sh <= 0 || sh > 8 * ih + 4096) sh = ih;
    for (int yy = 0; yy < h; yy++) {
        int sy = top + yy;
        if (sy < 0 || sy >= sh) continue;
        int py = sy * ih / sh;
        for (int xx = 0; xx < w; xx++) {
            int sx = left + xx;
            if (sx < 0 || sx >= sw) continue;
            const uint8_t *q = px + ((size_t)py * iw + sx * iw / sw) * 4;
            plot(&c, x + xx, y + yy, (uint32_t)q[0] << 16 | q[1] << 8 | q[2], q[3] * c.alpha / 255);
        }
    }
    stbi_image_free(px);
    return NAT_OK;
}

/* ------------------------------------------------------------------ */

NAT(k_true) { UNUSED; ret[0] = 1; return NAT_OK; }
NAT(g_nop) { UNUSED; return NAT_OK; }
NAT(k_false) { UNUSED; ret[0] = 0; return NAT_OK; }
NAT(disp_props) { UNUSED; ret[0] = 0; return NAT_OK; }

/* ---- the window manager of OS 6 and 7 (net.rim.device.internal.ui.framework) ---- */
#define WIN(w) Win *w = win_of(vm, a[0])
NAT(win_create) {   /* create0(int): fills in the NativeWindowWrapper */
    UNUSED;
    win_reset_if_new_vm(vm);
    Obj *o = vm_obj(vm, a[0]);
    Obj *wr = o && o->len >= 1 ? vm_obj(vm, o->d[0]) : NULL;
    if (!wr || wr->len < 1) return NAT_OK;
    for (int i = 0; i < WIN_MAX; i++) if (!g_win[i].used) {
        Win *w = &g_win[i];
        memset(w, 0, sizeof *w);
        w->used = 1; w->id = ++g_winSeq; w->alpha = 255; w->visible = 1; w->z = ++g_winZ; w->pid = t->procId;
        wr->d[0] = (uint32_t)w->id;
        if (getenv("BBWINLOG")) vm_log(vm, "win %d created (arg %d) pid %d", w->id, (int)a[1], t->procId);
        return NAT_OK;
    }
    return NAT_OK;
}
NAT(win_destroy) {
    UNUSED; WIN(w);
    if (!w) return NAT_OK;
    for (int i = 0; i < WIN_MAX; i++) if (g_win[i].used && g_win[i].parent == w->id) g_win[i].parent = 0, g_win[i].onDisplay = 0;
    free(w->buf); memset(w, 0, sizeof *w);
    win_compose(vm);
    return NAT_OK;
}
NAT(win_addToDisplay) { UNUSED; WIN(w); if (w) { w->onDisplay = 1; w->parent = 0; w->z = ++g_winZ; if (getenv("BBWINLOG")) vm_log(vm, "win %d on display", w->id); } return NAT_OK; }
NAT(win_isMapped) { UNUSED; WIN(w); int ox, oy; ret[0] = w ? (uint32_t)(w->onDisplay || (w->parent && win_origin(w, &ox, &oy))) : 0; return NAT_OK; }
NAT(win_addChild) {   /* (child, transaction) */
    UNUSED; WIN(w); Win *c = win_of(vm, a[1]);
    if (w && c && c != w) { c->parent = w->id; c->onDisplay = 0; c->z = ++g_winZ; if (getenv("BBWINLOG")) vm_log(vm, "win %d child of %d", c->id, w->id); }
    return NAT_OK;
}
NAT(win_orphan) { UNUSED; WIN(w); if (w) { w->parent = 0; w->onDisplay = 0; win_compose(vm); } return NAT_OK; }
NAT(win_raise) { UNUSED; WIN(w); if (w) w->z = ++g_winZ; return NAT_OK; }
NAT(win_lower) {
    UNUSED; WIN(w);
    if (!w) return NAT_OK;
    unsigned lo = w->z;
    for (int i = 0; i < WIN_MAX; i++) if (g_win[i].used && g_win[i].z < lo) lo = g_win[i].z;
    for (int i = 0; i < WIN_MAX; i++) if (g_win[i].used) g_win[i].z += 1;
    w->z = lo; g_winZ++;
    return NAT_OK;
}
/* raiseAbove / lowerBelow(other, transaction): renumber so this sits next to other */
static void win_place(Win *w, Win *o, int above) {
    if (!w || !o || w == o) return;
    for (int i = 0; i < WIN_MAX; i++) if (g_win[i].used && &g_win[i] != w) {
        if (above ? g_win[i].z > o->z : g_win[i].z >= o->z) g_win[i].z += 1;
    }
    w->z = above ? o->z + 1 : o->z - 0;
    if (!above) { w->z = o->z - 1; }
    g_winZ += 2;
}
NAT(win_raiseAbove) { UNUSED; win_place(win_of(vm, a[0]), win_of(vm, a[1]), 1); return NAT_OK; }
NAT(win_lowerBelow) { UNUSED; win_place(win_of(vm, a[0]), win_of(vm, a[1]), 0); return NAT_OK; }
NAT(win_getWidth) { UNUSED; WIN(w); ret[0] = w ? (uint32_t)w->w : 0; return NAT_OK; }
NAT(win_getHeight) { UNUSED; WIN(w); ret[0] = w ? (uint32_t)w->h : 0; return NAT_OK; }
NAT(win_setSize) { UNUSED; WIN(w); if (w) { w->w = (int)a[1]; w->h = (int)a[2]; if (getenv("BBWINLOG")) vm_log(vm, "win %d size %dx%d", w->id, w->w, w->h); } return NAT_OK; }
NAT(win_setPosition) { UNUSED; WIN(w); if (w) { w->x = (int)a[1]; w->y = (int)a[2]; if (getenv("BBWINLOG")) vm_log(vm, "win %d at %d,%d", w->id, w->x, w->y); } return NAT_OK; }
NAT(win_getPosition) { UNUSED; WIN(w); Obj *p = vm_obj(vm, a[1]); if (w && p && p->len >= 2) { p->d[0] = (uint32_t)w->x; p->d[1] = (uint32_t)w->y; } return NAT_OK; }
NAT(win_getPoint0) { UNUSED; Obj *p = vm_obj(vm, a[1]); if (p && p->len >= 2) { p->d[0] = 0; p->d[1] = 0; } return NAT_OK; }
NAT(win_getScroll) { UNUSED; WIN(w); Obj *p = vm_obj(vm, a[1]); if (w && p && p->len >= 2) { p->d[0] = (uint32_t)w->sx; p->d[1] = (uint32_t)w->sy; } return NAT_OK; }
NAT(win_setScroll) { UNUSED; WIN(w); if (w) { w->sx = (int)a[1]; w->sy = (int)a[2]; } return NAT_OK; }
NAT(win_getRect) { UNUSED; WIN(w); Obj *r = vm_obj(vm, a[1]); if (w && r && r->len >= 4) { r->d[0] = 0; r->d[1] = 0; r->d[2] = (uint32_t)w->w; r->d[3] = (uint32_t)w->h; } return NAT_OK; }
NAT(win_setVisible) { UNUSED; WIN(w); if (w) { w->visible = a[1] != 0; if (getenv("BBWINLOG")) vm_log(vm, "win %d visible %d", w->id, w->visible); } return NAT_OK; }
NAT(win_isVisible) { UNUSED; WIN(w); ret[0] = w ? (uint32_t)w->visible : 0; return NAT_OK; }
NAT(win_setAlpha) { UNUSED; WIN(w); if (w) w->alpha = (int)a[1] & 255; return NAT_OK; }
NAT(win_getAlpha) { UNUSED; WIN(w); ret[0] = w ? (uint32_t)w->alpha : 255; return NAT_OK; }
NAT(win_setSrcAlpha) { UNUSED; WIN(w); if (w) w->srcAlpha = a[1] != 0; return NAT_OK; }
NAT(win_isSrcAlpha) { UNUSED; WIN(w); ret[0] = w ? (uint32_t)w->srcAlpha : 0; return NAT_OK; }
NAT(win_getDisplayId) { UNUSED; ret[0] = 0; return NAT_OK; }
NAT(win_commit) { UNUSED; if (getenv("BBWINLOG")) vm_log(vm, "commit at %lld", (long long)vm->icount); win_compose(vm); return NAT_OK; }
/* WindowTransaction.create0(): field 0 is its native record, whose first
 * field must be set for the transaction to count as open. Changes here
 * apply at once, so a transaction is only a mark. */
NAT(win_txnCreate) {
    UNUSED;
    Obj *o = vm_obj(vm, a[0]);
    Obj *wr = o && o->kind == OK_INST && o->len >= 1 ? vm_obj(vm, o->d[0]) : NULL;
    if (wr && wr->kind == OK_INST && wr->len >= 1) wr->d[0] = 1;
    return NAT_OK;
}
/* GraphicsSurfaceImpl: field 1 is the window */
static Win *surf_win(BBVM *vm, ref_t sf) { Obj *o = vm_obj(vm, sf); return o && o->len > 11 ? win_of(vm, o->d[1]) : NULL; }
NAT(gs_swapBuffers) { UNUSED; if (getenv("BBWINLOG")) { Win *w = surf_win(vm, a[0]); vm_log(vm, "swap win %d", w ? w->id : -1); } win_compose(vm); return NAT_OK; }
NAT(gs_getWidth) { UNUSED; Win *w = surf_win(vm, a[0]); ret[0] = w ? (uint32_t)(w->buf ? w->bw : w->w) : 0; return NAT_OK; }
NAT(gs_getHeight) { UNUSED; Win *w = surf_win(vm, a[0]); ret[0] = w ? (uint32_t)(w->buf ? w->bh : w->h) : 0; return NAT_OK; }
NAT(gs_resize) { UNUSED; Win *w = surf_win(vm, a[0]); if (w) { w->w = (int)a[1]; w->h = (int)a[2]; if (w->buf) win_ensure_buf(w); } return NAT_OK; }
NAT(gs_destroy) { UNUSED; Win *w = surf_win(vm, a[0]); if (w) { free(w->buf); w->buf = NULL; w->bw = w->bh = 0; } Obj *o = vm_obj(vm, a[0]); Obj *nd = o && o->len > 11 ? vm_obj(vm, o->d[11]) : NULL; if (nd && nd->len >= 1) nd->d[0] = 0; return NAT_OK; }

/* ---- Graphics natives whose arguments changed on OS 6 and 7 ---- */
/* drawRoundRectNative(x, y, w, h, corners, arcW, arcH) */
NAT(g7_drawRoundRect) {
    uint32_t b[8] = { a[0], a[1], a[2], a[3], a[4], a[6], a[7], 0 };
    return g_drawRoundRect(vm, t, b, ret);
}
/* ropInternalNative(rop, x, y, w, h, bitmap, left, top, tile) */
NAT(g7_rop) { return a[9] ? g_tileRop(vm, t, a, ret) : g_rop(vm, t, a, ret); }
/* drawBitmapInternalNative(x, y, w, h, bitmap, left, top, srcW, srcH, flag):
 * the source rectangle drawn into the destination one, scaled if they differ */
NAT(g7_drawBitmap) {
    UNUSED; GC(c);
    int x = (int)a[1] + c.tx, y = (int)a[2] + c.ty, w = (int)a[3], h = (int)a[4], left = (int)a[6], top = (int)a[7], sw = (int)a[8], sh = (int)a[9];
    if (sw <= 0 || sh <= 0 || (sw == w && sh == h)) { blit(vm, &c, x, y, w, h, a[5], left, top); return NAT_OK; }
    Surf src, al;
    if (!surf_bitmap(vm, a[5], &src)) return NAT_OK;
    int hasAlpha = bmp_alpha_plane(vm, a[5], &al);
    for (int yy = 0; yy < h; yy++) for (int xx = 0; xx < w; xx++) {
        int sx = left + xx * sw / w, sy = top + yy * sh / h;
        if (sx < 0 || sy < 0 || sx >= src.w || sy >= src.h) continue;
        uint32_t v = surf_get(&src, sx, sy);
        if (src.bpp < 16) { if (!v) continue; v = c.color; }
        plot(&c, x + xx, y + yy, v, c.alpha * src_alpha(&src, hasAlpha, &al, sx, sy) / 255);
    }
    return NAT_OK;
}

/* ---- images on OS 6 and 7 ---- */
/* populate...FrameInfo(): EncodedImage field 1 is its FrameInfo[]: left,
 * top, width, height, monochrome, transparency. One frame is decoded. */
NAT(ei7_frameInfo) {
    UNUSED;
    Obj *e = vm_obj(vm, a[0]);
    Obj *info = e && e->len >= 11 ? vm_obj(vm, e->d[0]) : NULL;
    Obj *fr = e && e->len >= 11 ? vm_obj(vm, e->d[1]) : NULL;
    if (!info || !fr || fr->kind != OK_ARRAY) return NAT_OK;
    for (uint32_t i = 0; i < fr->len; i++) {
        Obj *f = vm_obj(vm, fr->d[i]);
        if (!f || f->len < 6) continue;
        f->d[0] = 0; f->d[1] = 0; f->d[2] = info->d[1]; f->d[3] = info->d[2]; f->d[4] = 0; f->d[5] = info->d[5];
    }
    return NAT_OK;
}
/* decodeImage(Bitmap dst, ...): the whole image, scaled to the bitmap */
NAT(ei7_decodeImage) { UNUSED; ei_decode(vm, a[0], a[1], 0); ret[0] = 1; return NAT_OK; }

/* ---- Bitmap natives of OS 6 and 7 ---- */
/* ensureHasDataStore(): give the bitmap its pixels */
NAT(bm7_ensureStore) {
    UNUSED;
    Obj *b = vm_obj(vm, a[0]);
    if (!b || b->len < 8 || b->d[B_DATA]) return NAT_OK;
    int h = (int)b->d[B_H], w = (int)b->d[B_W], bpp = bmp_type_bpp((int)b->d[B_TYPE]);
    uint32_t stride = b->d[B_STRIDE];
    uint32_t need = (uint32_t)((w * bpp + 7) / 8);
    if (stride < need) { stride = (need + 3) & ~3u; b->d[B_STRIDE] = stride; }
    ref_t arr = vm_new_array(vm, BT_BYTE, NULL, 1, stride * (uint32_t)(h > 0 ? h : 0) + 4);
    b = vm_obj(vm, a[0]);
    b->d[B_DATA] = arr;
    /* a fresh 16-bit bitmap is white, as on OS 5; ones with alpha start clear */
    if (bpp == 16) memset(vm_obj(vm, arr)->d, 0xff, stride * (uint32_t)(h > 0 ? h : 0));
    /* a bitmap made from an image decodes it now: field 5 is its native
     * store record, whose field 5 is the DecodeInfo (field 0: the image) */
    Obj *st = b->len > 5 ? vm_obj(vm, b->d[5]) : NULL;
    Obj *di = st && st->kind == OK_INST && st->len > 5 ? vm_obj(vm, st->d[5]) : NULL;
    if (di && di->kind == OK_INST && di->len >= 1 && di->d[0]) ei_decode(vm, di->d[0], a[0], 0);
    return NAT_OK;
}
NAT(bm7_typeBpp) { UNUSED; ret[0] = (uint32_t)bmp_type_bpp((int)a[0]); return NAT_OK; }
NAT(bm7_typeShift) { UNUSED; int b = bmp_type_bpp((int)a[0]), n = 0; while ((1 << n) < b) n++; ret[0] = (uint32_t)n; return NAT_OK; }
NAT(bm7_typeColour) { UNUSED; ret[0] = bmp_type_bpp((int)a[0]) >= 16; return NAT_OK; }
NAT(bm7_typeGrey) { UNUSED; int b = bmp_type_bpp((int)a[0]); ret[0] = b > 1 && b < 16; return NAT_OK; }
/* setARGBNative / setXRGBNative(int[] data, offset, scanLength, x, y, w, h) */
static int bm7_set(BBVM *vm, uint32_t *a, int keepAlpha) {
    Surf s;
    if (!surf_bitmap(vm, a[0], &s)) return NAT_OK;
    Obj *d = vm_obj(vm, a[1]);
    if (!d) return NAT_OK;
    int off = (int)a[2], scan = (int)a[3], x = (int)a[4], y = (int)a[5], w = (int)a[6], h = (int)a[7];
    for (int yy = 0; yy < h; yy++) for (int xx = 0; xx < w; xx++) {
        int64_t i = (int64_t)off + (int64_t)yy * scan + xx;
        int sx = x + xx, sy = y + yy;
        if (i < 0 || i >= d->len || sx < 0 || sy < 0 || sx >= s.w || sy >= s.h) continue;
        uint32_t v = d->d[i];
        if (s.a32) surf_put_argb(&s, sx, sy, keepAlpha ? v : (v | 0xff000000u));
        else if (s.bpp >= 16) surf_put(&s, sx, sy, v & 0xffffff);
        else surf_put(&s, sx, sy, (v & 0xffffff) < 0x808080 ? 255u : 0u);
    }
    return NAT_OK;
}
NAT(bm7_setARGB) { UNUSED; return bm7_set(vm, a, 1); }
NAT(bm7_setXRGB) { UNUSED; return bm7_set(vm, a, 0); }
/* getRGB565Native / setRGB565Native(byte[] data, offset, scanLength, x, y, w, h [, ?]) */
static int bm7_565(BBVM *vm, uint32_t *a, int set) {
    Surf s;
    if (!surf_bitmap(vm, a[0], &s)) return NAT_OK;
    Obj *d = vm_obj(vm, a[1]);
    if (!d) return NAT_OK;
    int off = (int)a[2], scan = (int)a[3], x = (int)a[4], y = (int)a[5], w = (int)a[6], h = (int)a[7];
    uint8_t *p = (uint8_t *)d->d;
    for (int yy = 0; yy < h; yy++) for (int xx = 0; xx < w; xx++) {
        int64_t i = (int64_t)off + (int64_t)yy * scan + 2 * xx;
        int sx = x + xx, sy = y + yy;
        if (i < 0 || i + 1 >= d->len || sx < 0 || sy < 0 || sx >= s.w || sy >= s.h) continue;
        if (set) surf_put(&s, sx, sy, rgb565_to_rgb((uint16_t)(p[i] | p[i + 1] << 8)));
        else { uint16_t c = rgb_to_565(surf_get(&s, sx, sy)); p[i] = (uint8_t)c; p[i + 1] = (uint8_t)(c >> 8); }
    }
    return NAT_OK;
}
NAT(bm7_get565) { UNUSED; return bm7_565(vm, a, 0); }
NAT(bm7_set565) { UNUSED; return bm7_565(vm, a, 1); }
/* convertToTypeNative(Bitmap other): this takes other's type and store,
 * with its own pixels copied across */
NAT(bm7_convert) {
    UNUSED;
    Surf s, d;
    Obj *b = vm_obj(vm, a[0]), *o = vm_obj(vm, a[1]);
    if (!b || !o) return NAT_OK;
    if (surf_bitmap(vm, a[0], &s) && surf_bitmap(vm, a[1], &d)) {
        int trans = (int)b->d[B_TRANS];
        for (int y = 0; y < s.h && y < d.h; y++) for (int x = 0; x < s.w && x < d.w; x++) {
            uint32_t v = surf_get(&s, x, y);
            if (s.bpp < 16) v = v ? 0x000000 : 0xffffff;
            int al = surf_geta(&s, x, y);
            if (trans != -1 && !s.a32 && (rgb565_to_rgb(rgb_to_565(v)) == rgb565_to_rgb(rgb_to_565((uint32_t)trans & 0xffffff)))) al = 0;
            if (d.a32) surf_put_argb(&d, x, y, (uint32_t)al << 24 | v); else surf_put(&d, x, y, v);
        }
    }
    b->d[B_TYPE] = o->d[B_TYPE]; b->d[B_STRIDE] = o->d[B_STRIDE]; b->d[B_DATA] = o->d[B_DATA];
    return NAT_OK;
}

/* ------------------------------------------------------------------ */
/* for the 3D layer (natives_gl.c)                                      */

static int obj_is(BBVM *vm, ref_t r, const char *full) {
    Obj *o = vm_obj(vm, r);
    if (!o || o->kind != OK_INST) return 0;
    for (const BBClass *k = o->cls; k; k = k->super) if (k->full && !strcmp(k->full, full)) return 1;
    return 0;
}
/* Show a finished 3D frame (ARGB, top row first) on whatever its surface
 * was created for: a Graphics, a Bitmap, a window, or the screen. */
int bbg_present_argb(BBVM *vm, ref_t target, const uint32_t *argb, int w, int h) {
    bbg_layout(vm);
    if (obj_is(vm, target, "net.rim.device.api.ui.Graphics")) {
        GCtx c;
        if (!gctx(vm, target, &c)) return 0;
        for (int y = 0; y < h; y++) {
            int dy = y + c.ty;
            if (dy < c.cy0 || dy >= c.cy1) continue;
            for (int x = 0; x < w; x++) {
                int dx = x + c.tx;
                if (dx < c.cx0 || dx >= c.cx1) continue;
                uint32_t v = argb[(size_t)y * (size_t)w + x];
                if (c.s.bpp == 32) surf_put_argb(&c.s, dx, dy, v | 0xff000000u); else surf_put(&c.s, dx, dy, v & 0xffffff);
            }
        }
        if (c.s.fb) g_frame++;
        else if (c.s.raw) win_compose(vm);
        return 1;
    }
    if (obj_is(vm, target, "net.rim.device.api.system.Bitmap")) {
        Surf s;
        if (!surf_bitmap(vm, target, &s)) return 0;
        for (int y = 0; y < h && y < s.h; y++)
            for (int x = 0; x < w && x < s.w; x++) {
                uint32_t v = argb[(size_t)y * (size_t)w + x];
                if (s.bpp == 32) surf_put_argb(&s, x, y, v | 0xff000000u); else surf_put(&s, x, y, v & 0xffffff);
            }
        return 1;
    }
    Obj *o = vm_obj(vm, target);
    Win *win = NULL;
    if (o && o->kind == OK_INST && g_bLater) {
        /* a window, or a graphics surface whose field 1 is its window */
        win = win_of(vm, target);
        if (!win && o->len > 11) win = win_of(vm, o->d[1]);
    }
    if (getenv("BBGLLOG")) {
        static int n;
        if (n++ < 5) fprintf(stderr, "present: win %d size %dx%d at %d,%d visible %d on display %d parent %d alpha %d\n", win ? win->id : -1,
                             win ? win->w : 0, win ? win->h : 0, win ? win->x : 0, win ? win->y : 0, win ? win->visible : 0, win ? win->onDisplay : 0, win ? win->parent : 0, win ? win->alpha : 0);
    }
    if (win && win_ensure_buf(win)) {
        for (int y = 0; y < h && y < win->bh; y++) {
            uint8_t *r = win->buf + (size_t)y * (size_t)win->bw * 4;
            for (int x = 0; x < w && x < win->bw; x++) {
                uint32_t v = argb[(size_t)y * (size_t)w + x];
                r[4 * x] = (uint8_t)v; r[4 * x + 1] = (uint8_t)(v >> 8); r[4 * x + 2] = (uint8_t)(v >> 16); r[4 * x + 3] = 255;
            }
        }
        win_compose(vm);
        return 1;
    }
    for (int y = 0; y < h && y < BB_SCREEN_H; y++)
        for (int x = 0; x < w && x < BB_SCREEN_W; x++) g_fb[(size_t)y * BB_SCREEN_W + x] = rgb_to_565(argb[(size_t)y * (size_t)w + x]);
    g_frame++;
    return 1;
}
/* A bitmap (or the part of it an XYRect names) as ARGB pixels, top row
 * first; the caller frees the result. */
uint32_t *bbg_bitmap_argb(BBVM *vm, ref_t bmp, ref_t rect, int *w, int *h, int *hasAlpha) {
    Surf s, al;
    if (!surf_bitmap(vm, bmp, &s)) return NULL;
    int plane = bmp_alpha_plane(vm, bmp, &al);
    int x0 = 0, y0 = 0, rw = s.w, rh = s.h;
    Obj *r = vm_obj(vm, rect);
    if (r && r->kind == OK_INST && r->len >= 4) { x0 = (int)r->d[0]; y0 = (int)r->d[1]; rw = (int)r->d[2]; rh = (int)r->d[3]; }
    if (x0 < 0 || y0 < 0 || rw <= 0 || rh <= 0 || x0 + rw > s.w || y0 + rh > s.h || rw > 4096 || rh > 4096) return NULL;
    uint32_t *px = malloc((size_t)rw * (size_t)rh * 4);
    if (!px) return NULL;
    for (int y = 0; y < rh; y++)
        for (int x = 0; x < rw; x++) {
            uint32_t v = surf_get(&s, x0 + x, y0 + y);
            if (s.bpp < 16) v = v << 16 | v << 8 | v;
            px[(size_t)y * (size_t)rw + x] = (uint32_t)src_alpha(&s, plane, &al, x0 + x, y0 + y) << 24 | (v & 0xffffff);
        }
    *w = rw; *h = rh; *hasAlpha = s.a32 || plane;
    return px;
}

const NatEnt kNativesGfx[] = {
    { "net.rim.device.internal.ui.framework.WindowImpl.create0", win_create },
    { "net.rim.device.internal.ui.framework.WindowImpl.destroy0", win_destroy },
    { "net.rim.device.internal.ui.framework.WindowImpl.getDisplayId0", win_getDisplayId },
    { "net.rim.device.internal.ui.framework.WindowImpl.isMappedToDisplay0", win_isMapped },
    { "net.rim.device.internal.ui.framework.WindowImpl.addToDisplay0", win_addToDisplay },
    { "net.rim.device.internal.ui.framework.WindowImpl.addChild0", win_addChild },
    { "net.rim.device.internal.ui.framework.WindowImpl.orphan0", win_orphan },
    { "net.rim.device.internal.ui.framework.WindowImpl.raise0", win_raise },
    { "net.rim.device.internal.ui.framework.WindowImpl.raiseAbove0", win_raiseAbove },
    { "net.rim.device.internal.ui.framework.WindowImpl.lower0", win_lower },
    { "net.rim.device.internal.ui.framework.WindowImpl.lowerBelow0", win_lowerBelow },
    { "net.rim.device.internal.ui.framework.WindowImpl.getWidth0", win_getWidth },
    { "net.rim.device.internal.ui.framework.WindowImpl.getHeight0", win_getHeight },
    { "net.rim.device.internal.ui.framework.WindowImpl.setSize0", win_setSize },
    { "net.rim.device.internal.ui.framework.WindowImpl.getPosition0", win_getPosition },
    { "net.rim.device.internal.ui.framework.WindowImpl.setPosition0", win_setPosition },
    { "net.rim.device.internal.ui.framework.WindowImpl.getAnchor0", win_getPoint0 },
    { "net.rim.device.internal.ui.framework.WindowImpl.getBounds0", win_getRect },
    { "net.rim.device.internal.ui.framework.WindowImpl.getGlobalAlpha0", win_getAlpha },
    { "net.rim.device.internal.ui.framework.WindowImpl.setGlobalAlpha0", win_setAlpha },
    { "net.rim.device.internal.ui.framework.WindowImpl.isSourceAlphaEnabled0", win_isSrcAlpha },
    { "net.rim.device.internal.ui.framework.WindowImpl.setSourceAlphaEnabled0", win_setSrcAlpha },
    { "net.rim.device.internal.ui.framework.WindowImpl.getScrollOffset0", win_getScroll },
    { "net.rim.device.internal.ui.framework.WindowImpl.setScrollOffset0", win_setScroll },
    { "net.rim.device.internal.ui.framework.WindowImpl.getDirtyRegion0", win_getRect },
    { "net.rim.device.internal.ui.framework.WindowImpl.setVisible0", win_setVisible },
    { "net.rim.device.internal.ui.framework.WindowImpl.isVisible0", win_isVisible },
    { "net.rim.device.internal.ui.framework.WindowTransaction.commit0", win_commit },
    { "net.rim.device.internal.ui.framework.WindowTransaction.create0", win_txnCreate },
    { "net.rim.device.internal.ui.framework.WindowTransaction.cancel0", g_nop },
    { "net.rim.device.internal.ui.framework.WindowImpl.setDirtyRegion0", g_nop },
    { "net.rim.device.internal.ui.framework.WindowImpl.setTouchDelegate0", g_nop },
    { "net.rim.device.internal.ui.framework.WindowImpl.getTouchDelegate0", g_nop },
    { "net.rim.device.internal.ui.framework.WindowImpl.setClipToBounds0", g_nop },
    { "net.rim.device.internal.ui.framework.WindowImpl.setBounds0", g_nop },
    { "net.rim.device.internal.ui.framework.WindowImpl.setBoundsEnabled0", g_nop },
    { "net.rim.device.internal.ui.framework.WindowImpl.setAnchor0", g_nop },
    { "net.rim.device.internal.ui.framework.WindowImpl.setScale0", g_nop },
    { "net.rim.device.internal.ui.framework.WindowImpl.setPermissions0", g_nop },
    { "net.rim.device.internal.ui.framework.WindowImpl.setAutoScaleContent0", g_nop },
    { "net.rim.device.internal.ui.framework.SwapGroup.commit0", win_commit },
    { "net.rim.device.internal.ui.framework.GraphicsSurfaceImpl.swapBuffers0", gs_swapBuffers },
    { "net.rim.device.internal.ui.framework.GraphicsSurfaceImpl.getWidth0", gs_getWidth },
    { "net.rim.device.internal.ui.framework.GraphicsSurfaceImpl.getHeight0", gs_getHeight },
    { "net.rim.device.internal.ui.framework.GraphicsSurfaceImpl.resizeSurface0", gs_resize },
    { "net.rim.device.internal.ui.framework.GraphicsSurfaceImpl.destroySurface0", gs_destroy },
    { "net.rim.device.internal.ui.framework.WindowSync.waitWindow0", k_true },
    { "net.rim.device.internal.ui.framework.WindowSync.signalWindow0", k_true },
    { "net.rim.device.internal.ui.framework.WindowSync.authorizeUser0", k_true },
    { "net.rim.device.internal.ui.framework.WindowSync.cancel0", k_true },
    { "net.rim.device.api.ui.Graphics.resetStackNative", g_resetStack },
    { "net.rim.device.api.ui.Graphics.pushContextNative(IIIIII)", g_pushContext6 },
    { "net.rim.device.api.ui.Graphics.pushContextNative(Lnet.rim.device.api.ui.XYRect;II)", g_pushContextR },
    { "net.rim.device.api.ui.Graphics.pushRegionNative", g_pushRegion6 },
    { "net.rim.device.api.ui.Graphics.popContextNative", g_popContext },
    { "net.rim.device.api.ui.Graphics.drawTexturedPathNative", g_drawTexturedPath },
    { "net.rim.device.api.ui.Graphics.fillRectNative", g_fillRect },
    { "net.rim.device.api.ui.Graphics.fillRect32Native", g_fillRect32 },
    { "net.rim.device.api.ui.Graphics.drawRectNative", g_drawRect },
    { "net.rim.device.api.ui.Graphics.drawRect32Native", g_drawRect },
    { "net.rim.device.api.ui.Graphics.clearNative()", g_clear },
    { "net.rim.device.api.ui.Graphics.clearNative(IIII)", g_clear4 },
    { "net.rim.device.api.ui.Graphics.drawLineNative", g_drawLine },
    { "net.rim.device.api.ui.Graphics.drawPathNative", g_drawPath },
    { "net.rim.device.api.ui.Graphics.drawPointNative", g_drawPoint },
    { "net.rim.device.api.ui.Graphics.fillRoundRectNative", g_fillRoundRect },
    { "net.rim.device.api.ui.Graphics.drawRoundRectNative", g7_drawRoundRect },
    { "net.rim.device.api.ui.Graphics.fillArcNative", g_fillArc },
    { "net.rim.device.api.ui.Graphics.drawArcNative", g_drawArc },
    { "net.rim.device.api.ui.Graphics.fillEllipse32Native", g_fillEllipse32 },
    { "net.rim.device.api.ui.Graphics.drawEllipse32Native", g_drawEllipse32 },
    { "net.rim.device.api.ui.Graphics.invertNative", g_invert },
    { "net.rim.device.api.ui.Graphics.copyAreaNative", g_copyArea },
    { "net.rim.device.api.ui.Graphics.isRopSupportedNative", g_isRopSupported },
    { "net.rim.device.api.ui.Graphics.ropInternalNative", g7_rop },
    { "net.rim.device.api.ui.Graphics.drawBitmapInternalNative", g7_drawBitmap },
    { "net.rim.device.api.ui.Graphics.drawRGBNative", g_drawRGB },
    { "net.rim.device.api.ui.Graphics.drawARGBNative", g_drawARGB },
    { "net.rim.device.api.system.EncodedImage.decodeImage", ei7_decodeImage },
    { "net.rim.device.api.system.PNGEncodedImage.populatePNGFrameInfo", ei7_frameInfo },
    { "net.rim.device.api.system.GIFEncodedImage.populateGIFFrameInfo", ei7_frameInfo },
    { "net.rim.device.api.system.TIFFEncodedImage.populateTIFFFrameInfo", ei7_frameInfo },
    { "net.rim.device.api.system.ICOEncodedImage.populateICOFrameInfo", ei7_frameInfo },
    { "net.rim.device.api.system.Bitmap.ensureHasDataStore", bm7_ensureStore },
    { "net.rim.device.api.system.Bitmap.disposeNative", g_nop },
    { "net.rim.device.api.system.Bitmap.discardReclaimDataStore", k_false },
    { "net.rim.device.api.system.Bitmap.swapReclaimDataStore", k_false },
    { "net.rim.device.api.system.Bitmap.isBitmapRowwise", k_true },
    { "net.rim.device.api.system.Bitmap.getBitmapBitsPerPixel", bm7_typeBpp },
    { "net.rim.device.api.system.Bitmap.getBitmapBitDepthShift", bm7_typeShift },
    { "net.rim.device.api.system.Bitmap.isBitmapColour", bm7_typeColour },
    { "net.rim.device.api.system.Bitmap.isBitmapGreyscale", bm7_typeGrey },
    { "net.rim.device.api.system.Bitmap.setARGBNative", bm7_setARGB },
    { "net.rim.device.api.system.Bitmap.setXRGBNative", bm7_setXRGB },
    { "net.rim.device.api.system.Bitmap.getRGB565Native", bm7_get565 },
    { "net.rim.device.api.system.Bitmap.setRGB565Native", bm7_set565 },
    { "net.rim.device.api.system.Bitmap.convertToTypeNative", bm7_convert },
    { "net.rim.device.api.ui.Graphics.createFrontbufferSurface", g_createFrontbuffer },
    { "net.rim.device.api.ui.Graphics.createBackbufferSurface", g_createBackbuffer },
    { "net.rim.device.api.ui.GraphicsInternal.getDirtyRegion0", g_getDirtyRegion },
    { "net.rim.device.api.ui.GraphicsInternal.updateDisplayFromBackBuffer0", g_updateFromBackBuffer },
    { "net.rim.device.api.ui.GraphicsInternal.resetDirtyRegion0", g_nop },
    { "net.rim.device.api.ui.GraphicsInternal.setOverlay0Impl", ov_set },
    { "net.rim.device.api.ui.GraphicsInternal.deleteOverlay0Impl", ov_delete },
    { "net.rim.device.api.ui.GraphicsInternal.isOverlaySet0Impl", ov_isSet },
    { "net.rim.device.api.ui.GraphicsInternal.getOverlayHandle0Impl", ov_handle },
    { "net.rim.device.api.ui.GraphicsInternal.setOverlayPosition0Impl", ov_position },
    { "net.rim.device.api.ui.GraphicsInternal.setOverlayState0Impl", ov_state },
    { "net.rim.device.api.ui.GraphicsInternal.updateOverlay0Impl", ov_update },
    { "net.rim.device.api.ui.GraphicsInternal.disableOverlays0", ov_disable },
    { "net.rim.device.internal.system.InternalServices.setVisibleProcessImpl", g_setVisibleProcess },
    { "net.rim.device.api.ui.Graphics.resetStack", g_resetStack },
    { "net.rim.device.api.ui.Graphics.pushContext(IIIIII)", g_pushContext6 },
    { "net.rim.device.api.ui.Graphics.pushContext(Lnet.rim.device.api.ui.XYRect;II)", g_pushContextR },
    { "net.rim.device.api.ui.Graphics.pushRegion(IIIIII)", g_pushRegion6 },
    { "net.rim.device.api.ui.Graphics.pushRegion(Lnet.rim.device.api.ui.XYRect;II)", g_pushRegionR2 },
    { "net.rim.device.api.ui.Graphics.pushRegion(Lnet.rim.device.api.ui.XYRect;)", g_pushRegionR },
    { "net.rim.device.api.ui.Graphics.popContext", g_popContext },
    { "net.rim.device.api.ui.Graphics.drawImageInternal", g_drawImage },
    { "net.rim.device.api.ui.Graphics.drawTexturedPath", g_drawTexturedPath },
    { "net.rim.device.api.ui.Graphics.fillRect(IIII)", g_fillRect },
    { "net.rim.device.api.ui.Graphics.fillRect32", g_fillRect32 },
    { "net.rim.device.api.ui.Graphics.drawRect(IIII)", g_drawRect },
    { "net.rim.device.api.ui.Graphics.drawRect32", g_drawRect },
    { "net.rim.device.api.ui.Graphics.clear()", g_clear },
    { "net.rim.device.api.ui.Graphics.clear(IIII)", g_clear4 },
    { "net.rim.device.api.ui.Graphics.clear(Lnet.rim.device.api.ui.XYRect;)", g_clearR },
    { "net.rim.device.api.ui.Graphics.drawLine", g_drawLine },
    { "net.rim.device.api.ui.Graphics.drawPath", g_drawPath },
    { "net.rim.device.api.ui.Graphics.drawPoint", g_drawPoint },
    { "net.rim.device.api.ui.Graphics.fillRoundRect", g_fillRoundRect },
    { "net.rim.device.api.ui.Graphics.drawRoundRect", g_drawRoundRect },
    { "net.rim.device.api.ui.Graphics.fillArc", g_fillArc },
    { "net.rim.device.api.ui.Graphics.drawArc", g_drawArc },
    { "net.rim.device.api.ui.Graphics.fillEllipse32", g_fillEllipse32 },
    { "net.rim.device.api.ui.Graphics.drawEllipse32", g_drawEllipse32 },
    { "net.rim.device.api.ui.Graphics.invert(IIII)", g_invert },
    { "net.rim.device.api.ui.Graphics.invert(Lnet.rim.device.api.ui.XYRect;)", g_invertR },
    { "net.rim.device.api.ui.Graphics.copyArea(IIIIII)", g_copyArea },
    { "net.rim.device.api.ui.Graphics.updateDisplay0", g_updateDisplay },
    { "net.rim.device.api.ui.Graphics.isRopSupported", g_isRopSupported },
    { "net.rim.device.api.ui.Graphics.getNearestColorImpl", g_getNearestColor },
    { "net.rim.device.api.ui.Graphics.fitsInCache", g_fitsInCache },
    { "net.rim.device.api.ui.Graphics.drawBitmap(IIIILnet.rim.device.api.system.Bitmap;II)", g_drawBitmap },
    { "net.rim.device.api.ui.Graphics.drawBitmap(Lnet.rim.device.api.ui.XYRect;Lnet.rim.device.api.system.Bitmap;II)", g_drawBitmapR },
    { "net.rim.device.api.ui.Graphics.rop", g_rop },
    { "net.rim.device.api.ui.Graphics.tileRop", g_tileRop },
    { "net.rim.device.api.ui.Graphics.drawRGB", g_drawRGB },
    { "net.rim.device.api.ui.Graphics.drawARGB", g_drawARGB },
    { "net.rim.device.api.system.Bitmap.allocateRAMBitmap", bm_allocateRAM },
    { "net.rim.device.api.system.Bitmap.getARGB", bm_getARGB },
    { "net.rim.device.api.system.Bitmap.copyARGB", bm_copyARGB },
    { "net.rim.device.api.system.Bitmap.getBppFromARGB", bm_getBppFromARGB },
    { "net.rim.device.api.system.Bitmap.compareBitmapData", bm_compare },
    { "net.rim.device.api.system.Bitmap.getScaledBitmap", bm_getScaledBitmap },
    { "net.rim.device.api.system.EncodedImage.getImageType", ei_getImageType },
    { "net.rim.device.api.system.EncodedImage.isCFISupported", k_false },
    { "net.rim.device.api.system.PNGEncodedImage.populatePNGInfo", ei_populatePNG },
    { "net.rim.device.api.system.PNGEncodedImage.getPNGImage", ei_getPNGImage },
    { "net.rim.device.api.system.JPEGEncodedImage.populateJPEGInfo", ei_populateJPEG },
    { "net.rim.device.api.system.JPEGEncodedImage.getJPEGImage", ei_getJPEGImage },
    { "net.rim.device.api.system.BMPEncodedImage.populateBMPInfo", ei_populateBMP },
    { "net.rim.device.api.system.BMPEncodedImage.getBMPImage", ei_getBMPImage },
    { "net.rim.device.api.system.BMPEncodedImage.isBMPSupported", k_true },
    { "net.rim.device.api.system.GIFEncodedImage.populateGIFInfo", ei_populateGIF },
    { "net.rim.device.api.system.GIFEncodedImage.getGIFImage", ei_getGIFImage },
    { "net.rim.device.api.ui.DisplayInstance.getPropertiesImpl", disp_props },
    { NULL, NULL }
};
