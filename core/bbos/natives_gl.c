/* PocketPager - BlackBerry OS family: java.nio direct buffers, EGL and
 * OpenGL ES 1.1 for OS 6/7, drawn by a software renderer (gles1.c). */
#include "natives.h"
#include "bbgfx.h"
#include "gles1.h"

/* ------------------------------------------------------------------ */
/* java.nio                                                            */
/*
 * Buffer fields: 0 position, 1 limit, 2 capacity, 3 offset, 0xc the Java
 * array holding the data, 0xd the root DirectByteBuffer of a direct view
 * or slice. A direct buffer keeps its bytes in a byte[] in the root's
 * field 0xc and addresses them by absolute byte offset; a wrapped buffer
 * counts its offset in elements of its own array.
 */
enum { BF_POS = 0, BF_LIMIT = 1, BF_CAP = 2, BF_OFF = 3, BF_ARRAY = 0xc, BF_ROOT = 0xd };

/* the bytes of a direct buffer */
static uint8_t *nio_bytes(BBVM *vm, ref_t buf, uint32_t *len) {
    Obj *o = vm_obj(vm, buf);
    *len = 0;
    if (!o || o->kind != OK_INST || o->len <= BF_ROOT) return NULL;
    Obj *root = vm_obj(vm, o->d[BF_ROOT]);
    if (root && root->kind == OK_INST && root->len > BF_ROOT) o = root;
    Obj *arr = vm_obj(vm, o->d[BF_ARRAY]);
    if (!arr || arr->kind == OK_INST || vm_elem_size(arr->et) != 1) return NULL;
    *len = arr->len;
    return (uint8_t *)arr->d;
}
static int nio_oob(BBVM *vm, Thread *t) { vm_throw(vm, t, "java.lang.IndexOutOfBoundsException", NULL); return NAT_THROWN; }

/* get/put one value: a[0] buffer, a[1] byte offset, a[2] value */
#define NIO_GET(fn, sz, expr) NAT(fn) { UNUSED; uint32_t n; const uint8_t *m = nio_bytes(vm, a[0], &n); \
    if (!m || a[1] > n || (sz) > n - a[1]) { return nio_oob(vm, t); } \
    const uint8_t *p = m + a[1]; ret[0] = (uint32_t)(expr); return NAT_OK; }
NIO_GET(nio_getByte, 1, (int32_t)(int8_t)p[0])
NIO_GET(nio_getShort, 2, (int32_t)(int16_t)(p[0] | p[1] << 8))
NIO_GET(nio_getInt, 4, p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24)
#define NIO_PUT(fn, sz) NAT(fn) { UNUSED; uint32_t n; uint8_t *m = nio_bytes(vm, a[0], &n); \
    if (!m || a[1] > n || (sz) > n - a[1]) { return nio_oob(vm, t); } \
    memcpy(m + a[1], &a[2], (sz)); return NAT_OK; }
NIO_PUT(nio_putByte, 1)
NIO_PUT(nio_putShort, 2)
NIO_PUT(nio_putInt, 4)

/* arrays: a[0] buffer, a[1] byte offset, a[2] Java array, a[3] array index, a[4] count */
static int nio_array(BBVM *vm, Thread *t, uint32_t *a, int sz, int put) {
    Obj *arr = vm_obj(vm, a[2]);
    if (!arr) { vm_throw(vm, t, "java.lang.NullPointerException", NULL); return NAT_THROWN; }
    uint32_t n = a[4], off = a[1], idx = a[3], len;
    uint8_t *m = nio_bytes(vm, a[0], &len);
    if (arr->kind == OK_INST || (int32_t)n < 0 || idx > arr->len || n > arr->len - idx) return nio_oob(vm, t);
    if (!m || off > len || (uint64_t)n * (uint64_t)sz > len - off) return nio_oob(vm, t);
    int es = vm_elem_size(arr->et);
    uint8_t *ap = (uint8_t *)arr->d + (size_t)idx * (size_t)es;
    if (es == sz) {
        if (put) memmove(m + off, ap, (size_t)n * (size_t)sz); else memmove(ap, m + off, (size_t)n * (size_t)sz);
        return NAT_OK;
    }
    for (uint32_t i = 0; i < n; i++) {          /* element size differs from the buffer's */
        uint32_t v = 0;
        if (put) { memcpy(&v, ap + (size_t)i * (size_t)es, (size_t)(es < 4 ? es : 4)); memcpy(m + off + i * (uint32_t)sz, &v, (size_t)sz); }
        else { memcpy(&v, m + off + i * (uint32_t)sz, (size_t)sz); memcpy(ap + (size_t)i * (size_t)es, &v, (size_t)(es < 4 ? es : 4)); }
    }
    return NAT_OK;
}
NAT(nio_putBytes) { UNUSED; return nio_array(vm, t, a, 1, 1); }
NAT(nio_putShorts) { UNUSED; return nio_array(vm, t, a, 2, 1); }
NAT(nio_putInts) { UNUSED; return nio_array(vm, t, a, 4, 1); }
NAT(nio_getBytes) { UNUSED; return nio_array(vm, t, a, 1, 0); }
NAT(nio_getShorts) { UNUSED; return nio_array(vm, t, a, 2, 0); }
NAT(nio_getInts) { UNUSED; return nio_array(vm, t, a, 4, 0); }
NAT(nio_zero) { UNUSED; ret[0] = 0; return NAT_OK; }
NAT(nio_one) { UNUSED; ret[0] = 1; return NAT_OK; }
NAT(nio_nop) { UNUSED; return NAT_OK; }

static int cls_named(const Obj *o, const char *full) {
    for (const BBClass *k = o->cls; k; k = k->super) if (k->full && !strcmp(k->full, full)) return 1;
    return 0;
}
/* The bytes a Buffer object (or a plain array) refers to from its current
 * position: pointer, how many bytes are available, and the element size.
 * NULL when it is not usable. */
const uint8_t *nio_data(BBVM *vm, ref_t buf, uint32_t *avail, int *esize) {
    Obj *o = vm_obj(vm, buf);
    *avail = 0;
    if (esize) *esize = 1;
    if (!o) return NULL;
    if (o->kind != OK_INST) {                    /* a plain Java array */
        int es = vm_elem_size(o->et);
        if (esize) *esize = es;
        *avail = o->len * (uint32_t)es;
        return (const uint8_t *)o->d;
    }
    if (o->len <= BF_ROOT) return NULL;
    int es = cls_named(o, "java.nio.ShortBuffer") ? 2 : cls_named(o, "java.nio.IntBuffer") || cls_named(o, "java.nio.FloatBuffer") ? 4 : 1;
    if (esize) *esize = es;
    uint32_t pos = o->d[BF_POS], off = o->d[BF_OFF];
    int direct = cls_named(o, "java.nio.DirectByteBuffer") || cls_named(o, "java.nio.DirectShortBuffer")
              || cls_named(o, "java.nio.DirectIntBuffer") || cls_named(o, "java.nio.DirectFloatBuffer");
    if (direct) {                                /* offset counts bytes of the root's array */
        uint32_t len; const uint8_t *m = nio_bytes(vm, buf, &len);
        uint64_t start = (uint64_t)off + (uint64_t)pos * (uint64_t)es;
        if (!m || start > len) return NULL;
        *avail = (uint32_t)(len - start);
        return m + start;
    }
    Obj *arr = vm_obj(vm, o->d[BF_ARRAY]);       /* wrapped: offset and position count elements */
    if (!arr || arr->kind == OK_INST) return NULL;
    int as = vm_elem_size(arr->et);
    uint64_t start = ((uint64_t)off + pos) * (uint64_t)as, total = (uint64_t)arr->len * (uint64_t)as;
    if (start > total) return NULL;
    *avail = (uint32_t)(total - start);
    return (const uint8_t *)arr->d + start;
}

/* ------------------------------------------------------------------ */
/* EGL                                                                 */
#define EGL_SUCCESS 0x3000
#define EGL_BAD_ATTRIBUTE 0x3004
#define EGL_BAD_SURFACE 0x300D

typedef struct EglSurf {
    int used, w, h, pbuffer;
    ref_t target;              /* what the surface presents to (a Java object) */
    uint32_t *color;           /* ARGB8888, top row first */
    float *depth;
} EglSurf;
#define EGL_SURF_MAX 16
static EglSurf g_esurf[EGL_SURF_MAX];
static int g_eglError = EGL_SUCCESS;
static int g_eglCurDraw;       /* 1-based index into g_esurf, 0 = none */
static BBVM *g_eglVm; static BBModule *g_eglMods;

static void egl_reset_if_new_vm(BBVM *vm) {
    if (g_eglVm == vm && g_eglMods == vm->mods) return;
    if (g_eglVm != vm) {
        for (int i = 0; i < EGL_SURF_MAX; i++) { free(g_esurf[i].color); free(g_esurf[i].depth); }
        memset(g_esurf, 0, sizeof g_esurf);
        g_eglCurDraw = 0;
        gles_reset();
    }
    g_eglVm = vm; g_eglMods = vm->mods;
}

static ref_t egl_new(BBVM *vm, const char *cls, uint32_t handle) {
    BBClass *k = vm_find_class_anywhere(vm, cls);
    if (!k) return 0;
    vm_link(vm, k);
    ref_t r = vm_new_obj(vm, k);
    Obj *o = vm_obj(vm, r);
    if (o && o->len) o->d[0] = handle;
    return r;
}
static uint32_t egl_handle(BBVM *vm, ref_t r) {
    Obj *o = vm_obj(vm, r);
    return o && o->kind == OK_INST && o->len ? o->d[0] : 0;
}
static EglSurf *egl_surf(BBVM *vm, ref_t r) {
    uint32_t h = egl_handle(vm, r);
    return h >= 1 && h <= EGL_SURF_MAX && g_esurf[h - 1].used ? &g_esurf[h - 1] : NULL;
}
static void egl_set_int(BBVM *vm, ref_t arr, uint32_t i, uint32_t v) {
    Obj *o = vm_obj(vm, arr);
    if (o && o->kind != OK_INST && i < o->len) o->d[i] = v;
}

NAT(egl_getDisplay) { UNUSED; egl_reset_if_new_vm(vm); ret[0] = egl_new(vm, "javax.microedition.khronos.egl.EGLDisplayImpl", 1); return NAT_OK; }
NAT(egl_initialize) { UNUSED; egl_set_int(vm, a[2], 0, 1); egl_set_int(vm, a[2], 1, 3); ret[0] = 1; g_eglError = EGL_SUCCESS; return NAT_OK; }
NAT(egl_true) { UNUSED; ret[0] = 1; g_eglError = EGL_SUCCESS; return NAT_OK; }
NAT(egl_getError) { UNUSED; ret[0] = (uint32_t)g_eglError; g_eglError = EGL_SUCCESS; return NAT_OK; }
/* eglGetConfigsImpl(display, int[] configs, size, int[] num): one config, id 1 */
NAT(egl_getConfigs) {
    UNUSED;
    if (vm_obj(vm, a[1]) && (int32_t)a[2] > 0) egl_set_int(vm, a[1], 0, 1);
    egl_set_int(vm, a[3], 0, 1);
    ret[0] = 1;
    return NAT_OK;
}
/* eglChooseConfigImpl(display, int[] attribs, int[] configs, size, int[] num) */
NAT(egl_chooseConfig) {
    UNUSED;
    if (vm_obj(vm, a[2]) && (int32_t)a[3] > 0) egl_set_int(vm, a[2], 0, 1);
    egl_set_int(vm, a[4], 0, 1);
    ret[0] = 1;
    return NAT_OK;
}
/* eglGetConfigAttrib(this, display, config, attribute, int[] value) */
NAT(egl_getConfigAttrib) {
    UNUSED;
    int v;
    switch (a[3]) {
    case 0x3020: v = 32; break;      /* BUFFER_SIZE */
    case 0x3021: v = 8; break;       /* ALPHA_SIZE */
    case 0x3022: case 0x3023: case 0x3024: v = 8; break;   /* BLUE, GREEN, RED */
    case 0x3025: v = 24; break;      /* DEPTH_SIZE */
    case 0x3026: v = 8; break;       /* STENCIL_SIZE */
    case 0x3027: v = 0x3038; break;  /* CONFIG_CAVEAT: NONE */
    case 0x3028: v = 1; break;       /* CONFIG_ID */
    case 0x3029: v = 0; break;       /* LEVEL */
    case 0x302A: v = 2048; break;    /* MAX_PBUFFER_HEIGHT */
    case 0x302B: v = 2048 * 2048; break;
    case 0x302C: v = 2048; break;    /* MAX_PBUFFER_WIDTH */
    case 0x302D: v = 1; break;       /* NATIVE_RENDERABLE */
    case 0x302E: v = 0; break;       /* NATIVE_VISUAL_ID */
    case 0x302F: v = 0x3038; break;  /* NATIVE_VISUAL_TYPE */
    case 0x3031: case 0x3032: v = 0; break;   /* SAMPLES, SAMPLE_BUFFERS */
    case 0x3033: v = 7; break;       /* SURFACE_TYPE: window | pixmap | pbuffer */
    case 0x3034: v = 0x3038; break;  /* TRANSPARENT_TYPE */
    case 0x3039: case 0x303A: v = 1; break;   /* BIND_TO_TEXTURE_RGB/RGBA */
    case 0x303B: v = 0; break;       /* MIN_SWAP_INTERVAL */
    case 0x303C: v = 1; break;       /* MAX_SWAP_INTERVAL */
    case 0x303D: v = 0; break;       /* LUMINANCE_SIZE */
    case 0x303E: v = 0; break;       /* ALPHA_MASK_SIZE */
    case 0x303F: v = 0x308E; break;  /* COLOR_BUFFER_TYPE: RGB */
    case 0x3040: v = 1; break;       /* RENDERABLE_TYPE: OpenGL ES 1 */
    case 0x3042: v = 1; break;       /* CONFORMANT */
    default: g_eglError = EGL_BAD_ATTRIBUTE; ret[0] = 0; return NAT_OK;
    }
    egl_set_int(vm, a[4], 0, (uint32_t)v);
    ret[0] = 1;
    return NAT_OK;
}
/* eglCreateContextImpl(this, display, config, share, int[] attribs): an EGLContextImpl
 * whose field 0 is the handle and field 3 the client API (1 = OpenGL ES 1.x) */
NAT(egl_createContext) {
    UNUSED;
    egl_reset_if_new_vm(vm);
    ret[0] = egl_new(vm, "javax.microedition.khronos.egl.EGLContextImpl", 1);
    Obj *o = vm_obj(vm, ret[0]);
    if (o && o->len > 3) o->d[3] = 1;
    return NAT_OK;
}

static ref_t egl_make_surface(BBVM *vm, int w, int h, ref_t target, int pbuffer) {
    egl_reset_if_new_vm(vm);
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (w > 2048) w = 2048;
    if (h > 2048) h = 2048;
    for (int i = 0; i < EGL_SURF_MAX; i++) if (!g_esurf[i].used) {
        EglSurf *s = &g_esurf[i];
        s->color = calloc((size_t)w * h, 4);
        s->depth = malloc((size_t)w * h * sizeof(float));
        if (!s->color || !s->depth) { free(s->color); free(s->depth); s->color = NULL; s->depth = NULL; return 0; }
        s->used = 1; s->w = w; s->h = h; s->target = target; s->pbuffer = pbuffer;
        return egl_new(vm, "javax.microedition.khronos.egl.EGLSurfaceImpl", (uint32_t)(i + 1));
    }
    return 0;
}
static void egl_log_obj(BBVM *vm, const char *what, ref_t r) {
    Obj *o = vm_obj(vm, r);
    if (getenv("BBGLLOG")) fprintf(stderr, "egl: %s %s\n", what, o && o->cls && o->cls->full ? o->cls->full : o ? "(array)" : "null");
}
/* eglCreateWindowSurfaceImpl / createWindowSurfaceImpl(this, display, config, window, int[] attribs) */
NAT(egl_createWindowSurface) {
    UNUSED;
    egl_log_obj(vm, "window surface on", a[3]);
    ret[0] = egl_make_surface(vm, BB_SCREEN_W, BB_SCREEN_H, a[3], 0);
    return NAT_OK;
}
/* eglCreatePbufferSurfaceImpl(this, display, config, int[] attribs) */
NAT(egl_createPbuffer) {
    UNUSED;
    int w = BB_SCREEN_W, h = BB_SCREEN_H;
    Obj *at = vm_obj(vm, a[3]);
    if (at && at->kind != OK_INST)
        for (uint32_t i = 0; i + 1 < at->len && at->d[i] != 0x3038; i += 2) {
            if (at->d[i] == 0x3057) w = (int)at->d[i + 1];
            if (at->d[i] == 0x3056) h = (int)at->d[i + 1];
        }
    ret[0] = egl_make_surface(vm, w, h, 0, 1);
    return NAT_OK;
}
NAT(egl_createPixmap) {
    UNUSED;
    egl_log_obj(vm, "pixmap surface on", a[3]);
    ret[0] = egl_make_surface(vm, BB_SCREEN_W, BB_SCREEN_H, a[3], 0);
    return NAT_OK;
}
/* eglMakeCurrent(this, display, draw, read, context) */
NAT(egl_makeCurrent) {
    UNUSED;
    EglSurf *s = egl_surf(vm, a[2]);
    g_eglCurDraw = s ? (int)(s - g_esurf) + 1 : 0;
    if (s) gles_set_target(s->color, s->depth, s->w, s->h);
    else gles_set_target(NULL, NULL, 0, 0);
    ret[0] = 1;
    return NAT_OK;
}
/* eglQuerySurface(this, display, surface, attribute, int[] value) */
NAT(egl_querySurface) {
    UNUSED;
    EglSurf *s = egl_surf(vm, a[2]);
    if (!s) { g_eglError = EGL_BAD_SURFACE; ret[0] = 0; return NAT_OK; }
    int v = 0;
    switch (a[3]) {
    case 0x3057: v = s->w; break;
    case 0x3056: v = s->h; break;
    case 0x3028: v = 1; break;
    case 0x3093: v = 0x3094; break;   /* SWAP_BEHAVIOR: BUFFER_PRESERVED */
    case 0x3086: v = 0x3084; break;   /* RENDER_BUFFER: BACK_BUFFER */
    default: v = 0; break;
    }
    egl_set_int(vm, a[4], 0, (uint32_t)v);
    ret[0] = 1;
    return NAT_OK;
}
NAT(egl_queryContext) { UNUSED; egl_set_int(vm, a[4], 0, 1); ret[0] = 1; return NAT_OK; }
NAT(egl_queryApi) { UNUSED; ret[0] = 0x30A0; return NAT_OK; }   /* EGL_OPENGL_ES_API */
NAT(egl_queryString) {
    UNUSED;
    const char *s = a[2] == 0x3053 ? "PocketPager" : a[2] == 0x3054 ? "1.3" : a[2] == 0x308D ? "OpenGL_ES" : "";
    ret[0] = vm_new_string(vm, s);
    return NAT_OK;
}

/* Present a surface: copy it into whatever it was created on. */
extern int bbg_present_argb(BBVM *vm, ref_t target, const uint32_t *argb, int w, int h);
static int egl_present(BBVM *vm, EglSurf *s) {
    if (!s || s->pbuffer) return 1;
    return bbg_present_argb(vm, s->target, s->color, s->w, s->h);
}
/* eglSwapBuffersImpl(this, display, surface) */
static uint64_t g_eglLastSwap;
NAT(egl_swapBuffers) {
    UNUSED;
    EglSurf *s = egl_surf(vm, a[2]);
    if (!s) { g_eglError = EGL_BAD_SURFACE; ret[0] = 0; return NAT_OK; }
    /* a swap waits for the display's next refresh (60 Hz), as on the device:
     * without that a game's render loop spins and starves its other threads */
    if (t->waitCount < 0) t->waitCount = 0;
    else {
        uint64_t now = nat_now(vm);
        if (g_eglLastSwap && now >= g_eglLastSwap && now < g_eglLastSwap + 16) {
            t->state = TS_SLEEP; t->wakeAt = g_eglLastSwap + 16; t->waitCount = 0;
            return NAT_BLOCK;
        }
    }
    g_eglLastSwap = nat_now(vm);
    egl_present(vm, s);
    ret[0] = 1;
    return NAT_OK;
}
/* eglWaitGL(this): GL drawing is finished, 2D drawing may follow on the same
 * target, so what GL drew has to be there already. */
NAT(egl_waitGL) {
    UNUSED;
    if (g_eglCurDraw) egl_present(vm, &g_esurf[g_eglCurDraw - 1]);
    ret[0] = 1;
    return NAT_OK;
}
/* eglCopyBuffersImpl(this, display, surface, pixmap) */
NAT(egl_copyBuffers) {
    UNUSED;
    EglSurf *s = egl_surf(vm, a[2]);
    if (!s) { g_eglError = EGL_BAD_SURFACE; ret[0] = 0; return NAT_OK; }
    egl_log_obj(vm, "copy buffers to", a[3]);
    bbg_present_argb(vm, a[3], s->color, s->w, s->h);
    ret[0] = 1;
    return NAT_OK;
}
/* EGLSurfaceImpl.destroyImpl(this) */
NAT(egl_destroySurface) {
    UNUSED;
    EglSurf *s = egl_surf(vm, a[0]);
    if (s) {
        if (g_eglCurDraw == (int)(s - g_esurf) + 1) { g_eglCurDraw = 0; gles_set_target(NULL, NULL, 0, 0); }
        free(s->color); free(s->depth);
        memset(s, 0, sizeof *s);
    }
    ret[0] = 1;
    return NAT_OK;
}

#include "natives_gl_calls.inc"

const NatEnt kNativesGl[] = {
    { "java.nio.DirectByteBuffer.getNativeByte", nio_getByte },
    { "java.nio.DirectByteBuffer.getNativeShort", nio_getShort },
    { "java.nio.DirectByteBuffer.getNativeInt", nio_getInt },
    { "java.nio.DirectByteBuffer.getNativeFloat", nio_getInt },
    { "java.nio.DirectByteBuffer.putNativeByte", nio_putByte },
    { "java.nio.DirectByteBuffer.putNativeShort", nio_putShort },
    { "java.nio.DirectByteBuffer.putNativeInt", nio_putInt },
    { "java.nio.DirectByteBuffer.putNativeFloat", nio_putInt },
    { "java.nio.DirectByteBuffer.putNativeByteArray", nio_putBytes },
    { "java.nio.DirectByteBuffer.putNativeShortArray", nio_putShorts },
    { "java.nio.DirectByteBuffer.putNativeIntArray", nio_putInts },
    { "java.nio.DirectByteBuffer.putNativeFloatArray", nio_putInts },
    { "java.nio.DirectByteBuffer.getNativeByteArray", nio_getBytes },
    { "java.nio.DirectByteBuffer.getNativeShortArray", nio_getShorts },
    { "java.nio.DirectByteBuffer.getNativeIntArray", nio_getInts },
    { "java.nio.DirectByteBuffer.getNativeFloatArray", nio_getInts },
    { "java.nio.DirectByteBuffer.isNativeBacked", nio_zero },
    { "java.nio.DirectByteBuffer.registerFinalizer", nio_nop },
    { "java.nio.DirectByteBuffer.free", nio_one },

    { "javax.microedition.khronos.egl.EGLImpl.eglGetDisplayImpl", egl_getDisplay },
    { "javax.microedition.khronos.egl.EGLImpl.eglInitialize", egl_initialize },
    { "javax.microedition.khronos.egl.EGLImpl.eglTerminate", egl_true },
    { "javax.microedition.khronos.egl.EGLImpl.eglGetError", egl_getError },
    { "javax.microedition.khronos.egl.EGLImpl.eglGetConfigsImpl", egl_getConfigs },
    { "javax.microedition.khronos.egl.EGLImpl.eglChooseConfigImpl", egl_chooseConfig },
    { "javax.microedition.khronos.egl.EGLImpl.eglGetConfigAttrib", egl_getConfigAttrib },
    { "javax.microedition.khronos.egl.EGLImpl.eglCreateContextImpl", egl_createContext },
    { "javax.microedition.khronos.egl.EGLImpl.eglDestroyContextImpl", egl_true },
    { "javax.microedition.khronos.egl.EGLContextImpl.unloadImpl", nio_nop },
    { "javax.microedition.khronos.egl.EGLImpl.eglCreateWindowSurfaceImpl", egl_createWindowSurface },
    { "javax.microedition.khronos.egl.EGLImpl.createWindowSurfaceImpl", egl_createWindowSurface },
    { "javax.microedition.khronos.egl.EGLImpl.eglCreatePbufferSurfaceImpl", egl_createPbuffer },
    { "javax.microedition.khronos.egl.EGLImpl.eglCreatePixmapSurfaceImpl", egl_createPixmap },
    { "javax.microedition.khronos.egl.EGLSurfaceImpl.destroyImpl", egl_destroySurface },
    { "javax.microedition.khronos.egl.EGLImpl.eglMakeCurrent", egl_makeCurrent },
    { "javax.microedition.khronos.egl.EGLImpl.eglQuerySurface", egl_querySurface },
    { "javax.microedition.khronos.egl.EGLImpl.eglQueryContext", egl_queryContext },
    { "javax.microedition.khronos.egl.EGLImpl.eglQueryAPI", egl_queryApi },
    { "javax.microedition.khronos.egl.EGLImpl.eglQueryString", egl_queryString },
    { "javax.microedition.khronos.egl.EGLImpl.eglBindAPI", egl_true },
    { "javax.microedition.khronos.egl.EGLImpl.eglSurfaceAttrib", egl_true },
    { "javax.microedition.khronos.egl.EGLImpl.eglSwapInterval", egl_true },
    { "javax.microedition.khronos.egl.EGLImpl.eglWaitClient", egl_waitGL },
    { "javax.microedition.khronos.egl.EGLImpl.eglWaitGL", egl_waitGL },
    { "javax.microedition.khronos.egl.EGLImpl.eglWaitNativeImpl", egl_true },
    { "javax.microedition.khronos.egl.EGLImpl.eglSwapBuffersImpl", egl_swapBuffers },
    { "javax.microedition.khronos.egl.EGLImpl.eglCopyBuffersImpl", egl_copyBuffers },
    { "javax.microedition.khronos.egl.EGLImpl.resizeSurface", egl_true },
    { "javax.microedition.khronos.egl.EGLImpl.flushImpl", egl_true },
    { "javax.microedition.khronos.egl.EGLImpl.setSurfaceSyncEnabledImpl", nio_nop },
    { "javax.microedition.khronos.egl.EGLImpl.clearTextEngineOpenVGGlyphCache", nio_nop },
    GL_CALL_ENTRIES
    { NULL, NULL }
};
