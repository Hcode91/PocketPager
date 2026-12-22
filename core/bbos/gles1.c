/* PocketPager - a small software OpenGL ES 1.1 renderer. See gles1.h. */
#include "gles1.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>

/* GL names used here */
enum {
    GL_POINTS = 0, GL_LINES = 1, GL_LINE_LOOP = 2, GL_LINE_STRIP = 3, GL_TRIANGLES = 4, GL_TRIANGLE_STRIP = 5, GL_TRIANGLE_FAN = 6,
    GL_NEVER = 0x200, GL_LESS, GL_EQUAL, GL_LEQUAL, GL_GREATER, GL_NOTEQUAL, GL_GEQUAL, GL_ALWAYS,
    GL_ZERO = 0, GL_ONE = 1, GL_SRC_COLOR = 0x300, GL_ONE_MINUS_SRC_COLOR, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA,
    GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA, GL_DST_COLOR, GL_ONE_MINUS_DST_COLOR, GL_SRC_ALPHA_SATURATE,
    GL_FRONT = 0x404, GL_BACK = 0x405, GL_FRONT_AND_BACK = 0x408, GL_CW = 0x900, GL_CCW = 0x901,
    GL_INVALID_ENUM = 0x500, GL_INVALID_VALUE = 0x501, GL_INVALID_OPERATION = 0x502, GL_STACK_OVERFLOW = 0x503,
    GL_STACK_UNDERFLOW = 0x504, GL_OUT_OF_MEMORY = 0x505,
    GL_FOG = 0xB60, GL_LIGHTING = 0xB50, GL_TEXTURE_2D = 0xDE1, GL_CULL_FACE = 0xB44, GL_ALPHA_TEST = 0xBC0,
    GL_BLEND = 0xBE2, GL_COLOR_LOGIC_OP = 0xBF2, GL_DITHER = 0xBD0, GL_STENCIL_TEST = 0xB90, GL_DEPTH_TEST = 0xB71,
    GL_SCISSOR_TEST = 0xC11, GL_POLYGON_OFFSET_FILL = 0x8037, GL_NORMALIZE = 0xBA1, GL_RESCALE_NORMAL = 0x803A,
    GL_COLOR_MATERIAL = 0xB57, GL_LIGHT0 = 0x4000, GL_CLIP_PLANE0 = 0x3000, GL_POINT_SMOOTH = 0xB10,
    GL_LINE_SMOOTH = 0xB20, GL_MULTISAMPLE = 0x809D, GL_POINT_SPRITE_OES = 0x8861,
    GL_BYTE = 0x1400, GL_UNSIGNED_BYTE, GL_SHORT, GL_UNSIGNED_SHORT, GL_INT, GL_UNSIGNED_INT, GL_FLOAT, GL_FIXED = 0x140C,
    GL_MODELVIEW = 0x1700, GL_PROJECTION = 0x1701, GL_TEXTURE = 0x1702,
    GL_ALPHA = 0x1906, GL_RGB = 0x1907, GL_RGBA = 0x1908, GL_LUMINANCE = 0x1909, GL_LUMINANCE_ALPHA = 0x190A,
    GL_UNSIGNED_SHORT_4_4_4_4 = 0x8033, GL_UNSIGNED_SHORT_5_5_5_1 = 0x8034, GL_UNSIGNED_SHORT_5_6_5 = 0x8363,
    GL_BGRA = 0x80E1,
    GL_FLAT = 0x1D00, GL_SMOOTH = 0x1D01,
    GL_MODULATE = 0x2100, GL_DECAL = 0x2101, GL_ADD = 0x104, GL_REPLACE = 0x1E01, GL_BLEND_ENV = 0xBE2, GL_COMBINE = 0x8570,
    GL_TEXTURE_ENV_MODE = 0x2200, GL_TEXTURE_ENV_COLOR = 0x2201, GL_TEXTURE_ENV = 0x2300,
    GL_COMBINE_RGB = 0x8571, GL_COMBINE_ALPHA = 0x8572, GL_RGB_SCALE = 0x8573, GL_ALPHA_SCALE = 0xD1C,
    GL_ADD_SIGNED = 0x8574, GL_INTERPOLATE = 0x8575, GL_CONSTANT = 0x8576, GL_PRIMARY_COLOR = 0x8577, GL_PREVIOUS = 0x8578,
    GL_SUBTRACT = 0x84E7, GL_DOT3_RGB = 0x86AE, GL_DOT3_RGBA = 0x86AF,
    GL_SRC0_RGB = 0x8580, GL_SRC0_ALPHA = 0x8588, GL_OPERAND0_RGB = 0x8590, GL_OPERAND0_ALPHA = 0x8598,
    GL_NEAREST = 0x2600, GL_LINEAR = 0x2601, GL_TEXTURE_MAG_FILTER = 0x2800, GL_TEXTURE_MIN_FILTER = 0x2801,
    GL_TEXTURE_WRAP_S = 0x2802, GL_TEXTURE_WRAP_T = 0x2803, GL_REPEAT = 0x2901, GL_CLAMP_TO_EDGE = 0x812F,
    GL_GENERATE_MIPMAP = 0x8191, GL_TEXTURE_CROP_RECT_OES = 0x8B9D,
    GL_TEXTURE0 = 0x84C0, GL_ARRAY_BUFFER = 0x8892, GL_ELEMENT_ARRAY_BUFFER = 0x8893,
    GL_AMBIENT = 0x1200, GL_DIFFUSE, GL_SPECULAR, GL_POSITION, GL_SPOT_DIRECTION, GL_SPOT_EXPONENT, GL_SPOT_CUTOFF,
    GL_CONSTANT_ATTENUATION, GL_LINEAR_ATTENUATION, GL_QUADRATIC_ATTENUATION,
    GL_EMISSION = 0x1600, GL_SHININESS = 0x1601, GL_AMBIENT_AND_DIFFUSE = 0x1602,
    GL_LIGHT_MODEL_TWO_SIDE = 0xB52, GL_LIGHT_MODEL_AMBIENT = 0xB53,
    GL_FOG_DENSITY = 0xB62, GL_FOG_START = 0xB63, GL_FOG_END = 0xB64, GL_FOG_MODE = 0xB65, GL_FOG_COLOR = 0xB66,
    GL_EXP = 0x800, GL_EXP2 = 0x801,
    GL_DEPTH_BUFFER_BIT = 0x100, GL_STENCIL_BUFFER_BIT = 0x400, GL_COLOR_BUFFER_BIT = 0x4000,
    GL_PALETTE4_RGB8_OES = 0x8B90, GL_PALETTE8_RGB5_A1_OES = 0x8B99,
    GL_UNPACK_ALIGNMENT = 0xCF5, GL_PACK_ALIGNMENT = 0xD05,
};

#define MAX_TEX 1024
#define MAX_BUF 1024
#define MAX_LIGHTS 8
#define NUNITS 2

typedef struct Tex {
    int used, w, h;
    uint32_t *px;                 /* ARGB, row 0 = t 0 */
    unsigned fmt;                 /* base format: decides what the environment takes from it */
    unsigned minF, magF, wrapS, wrapT;
    int crop[4];
} Tex;
typedef struct Buf { int used; uint8_t *p; size_t n; } Buf;
typedef struct Arr { int on, size; unsigned type; int stride; const uint8_t *data; size_t avail, off; unsigned vbo; } Arr;
typedef struct Light { int on; float amb[4], dif[4], spec[4], pos[4], dir[3], expo, cutoff, att[3]; } Light;
typedef struct Unit {
    int on; unsigned bound, mode;
    float envColor[4];
    unsigned combRgb, combA, srcRgb[3], srcA[3], opRgb[3], opA[3];
    float scaleRgb, scaleA;
    float cur[4];
} Unit;
typedef struct MStack { float m[32][16]; int n; } MStack;

static struct {
    uint32_t *color; float *depth; int W, H;
    unsigned err;
    MStack mv, proj, texm[NUNITS];
    unsigned mmode;
    int vx, vy, vw, vh, sx, sy, sw, sh;
    float zn, zf;
    float clearC[4], clearD;
    int maskR, maskG, maskB, maskA, depthMask;
    unsigned depthFunc, alphaFunc, blendS, blendD, cullMode, frontFace, shade;
    float alphaRef, offFactor, offUnits, pointSize, lineWidth;
    int enDepth, enAlpha, enBlend, enCull, enScissor, enLighting, enFog, enColorMaterial, enNormalize, enOffset, enClip0;
    float cur[4], curN[3];
    Unit u[NUNITS];
    int active, clientActive;
    Arr arr[GLES_ARR_COUNT];
    Tex tex[MAX_TEX];
    Buf buf[MAX_BUF];
    unsigned arrayBuf, elemBuf;
    Light light[MAX_LIGHTS];
    float sceneAmb[4], matAmb[4], matDif[4], matSpec[4], matEmi[4], shininess;
    unsigned fogMode; float fogDensity, fogStart, fogEnd, fogColor[4];
    float clip0[4];
    int unpackAlign, packAlign;
} G;

static void seterr(unsigned e) { if (!G.err) G.err = e; }
unsigned gles_get_error(void) { unsigned e = G.err; G.err = 0; return e; }

/* ---------------- matrices ---------------- */
static void m_identity(float *m) { memset(m, 0, 16 * sizeof(float)); m[0] = m[5] = m[10] = m[15] = 1; }
static void m_mul(float *out, const float *a, const float *b) {   /* out = a * b */
    float r[16];
    for (int c = 0; c < 4; c++) for (int rw = 0; rw < 4; rw++)
        r[c * 4 + rw] = a[rw] * b[c * 4] + a[4 + rw] * b[c * 4 + 1] + a[8 + rw] * b[c * 4 + 2] + a[12 + rw] * b[c * 4 + 3];
    memcpy(out, r, sizeof r);
}
static void m_xform(const float *m, const float *v, float *o) {
    float x = v[0], y = v[1], z = v[2], w = v[3];
    o[0] = m[0] * x + m[4] * y + m[8] * z + m[12] * w;
    o[1] = m[1] * x + m[5] * y + m[9] * z + m[13] * w;
    o[2] = m[2] * x + m[6] * y + m[10] * z + m[14] * w;
    o[3] = m[3] * x + m[7] * y + m[11] * z + m[15] * w;
}
static int m_is_identity(const float *m) {
    static const float id[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    return !memcmp(m, id, sizeof id);
}
/* inverse of the upper 3x3, transposed: transforms normals */
static void m_normal(const float *m, float *n) {
    float a = m[0], b = m[4], c = m[8], d = m[1], e = m[5], f = m[9], g = m[2], h = m[6], i = m[10];
    float A = e * i - f * h, B = f * g - d * i, C = d * h - e * g;
    float det = a * A + b * B + c * C;
    if (fabsf(det) < 1e-20f) { n[0] = a; n[1] = d; n[2] = g; n[3] = b; n[4] = e; n[5] = h; n[6] = c; n[7] = f; n[8] = i; return; }
    float id = 1.0f / det;
    /* (M^-1)^T, stored row-major: out = N * v */
    n[0] = A * id; n[1] = B * id; n[2] = C * id;
    n[3] = (c * h - b * i) * id; n[4] = (a * i - c * g) * id; n[5] = (b * g - a * h) * id;
    n[6] = (b * f - c * e) * id; n[7] = (c * d - a * f) * id; n[8] = (a * e - b * d) * id;
}
static MStack *cur_stack(void) {
    return G.mmode == GL_PROJECTION ? &G.proj : G.mmode == GL_TEXTURE ? &G.texm[G.active] : &G.mv;
}
static float *cur_m(void) { MStack *s = cur_stack(); return s->m[s->n]; }
void gles_matrix_mode(unsigned mode) {
    if (mode != GL_MODELVIEW && mode != GL_PROJECTION && mode != GL_TEXTURE) { seterr(GL_INVALID_ENUM); return; }
    G.mmode = mode;
}
void gles_load_identity(void) { if (getenv("GLES1_MAT")) fprintf(stderr, "glm: identity mode %x\n", G.mmode); m_identity(cur_m()); }
void gles_load_matrix(const float *m) { if (getenv("GLES1_MAT")) fprintf(stderr, "glm: load %g %g %g %g\n", m[0], m[5], m[12], m[13]); memcpy(cur_m(), m, 16 * sizeof(float)); }
void gles_mult_matrix(const float *m) { if (getenv("GLES1_MAT")) fprintf(stderr, "glm: mult %g %g %g %g\n", m[0], m[5], m[12], m[13]); float *c = cur_m(); m_mul(c, c, m); }
void gles_push_matrix(void) { if (getenv("GLES1_MAT")) fprintf(stderr, "glm: push%s\n", "");
    MStack *s = cur_stack();
    if (s->n >= 31) { seterr(GL_STACK_OVERFLOW); return; }
    memcpy(s->m[s->n + 1], s->m[s->n], 16 * sizeof(float));
    s->n++;
}
void gles_pop_matrix(void) { if (getenv("GLES1_MAT")) fprintf(stderr, "glm: pop%s\n", "");
    MStack *s = cur_stack();
    if (s->n <= 0) { seterr(GL_STACK_UNDERFLOW); return; }
    s->n--;
}
void gles_translate(float x, float y, float z) { if (getenv("GLES1_MAT")) fprintf(stderr, "glm: translate %g %g %g\n", x, y, z);
    float m[16]; m_identity(m); m[12] = x; m[13] = y; m[14] = z; gles_mult_matrix(m);
}
void gles_scale(float x, float y, float z) { if (getenv("GLES1_MAT")) fprintf(stderr, "glm: scale %g %g %g\n", x, y, z);
    float m[16]; m_identity(m); m[0] = x; m[5] = y; m[10] = z; gles_mult_matrix(m);
}
void gles_rotate(float deg, float x, float y, float z) {
    float len = sqrtf(x * x + y * y + z * z);
    if (len < 1e-12f) return;
    x /= len; y /= len; z /= len;
    float r = deg * 3.14159265358979f / 180.0f, c = cosf(r), s = sinf(r), ic = 1 - c;
    float m[16];
    m_identity(m);
    m[0] = x * x * ic + c; m[4] = x * y * ic - z * s; m[8] = x * z * ic + y * s;
    m[1] = y * x * ic + z * s; m[5] = y * y * ic + c; m[9] = y * z * ic - x * s;
    m[2] = x * z * ic - y * s; m[6] = y * z * ic + x * s; m[10] = z * z * ic + c;
    gles_mult_matrix(m);
}
void gles_frustum(float l, float r, float b, float t, float n, float f) {
    if (n <= 0 || f <= 0 || l == r || b == t || n == f) { seterr(GL_INVALID_VALUE); return; }
    float m[16];
    memset(m, 0, sizeof m);
    m[0] = 2 * n / (r - l); m[5] = 2 * n / (t - b);
    m[8] = (r + l) / (r - l); m[9] = (t + b) / (t - b); m[10] = -(f + n) / (f - n); m[11] = -1;
    m[14] = -2 * f * n / (f - n);
    gles_mult_matrix(m);
}
void gles_ortho(float l, float r, float b, float t, float n, float f) {
    if (l == r || b == t || n == f) { seterr(GL_INVALID_VALUE); return; }
    float m[16];
    m_identity(m);
    m[0] = 2 / (r - l); m[5] = 2 / (t - b); m[10] = -2 / (f - n);
    m[12] = -(r + l) / (r - l); m[13] = -(t + b) / (t - b); m[14] = -(f + n) / (f - n);
    gles_mult_matrix(m);
}
void gles_perspective(float fovy, float aspect, float zn, float zf) {
    float t = zn * tanf(fovy * 3.14159265358979f / 360.0f);
    gles_frustum(-t * aspect, t * aspect, -t, t, zn, zf);
}
void gles_look_at(float ex, float ey, float ez, float cx, float cy, float cz, float ux, float uy, float uz) {
    float f[3] = { cx - ex, cy - ey, cz - ez }, fl = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (fl < 1e-12f) return;
    f[0] /= fl; f[1] /= fl; f[2] /= fl;
    float s[3] = { f[1] * uz - f[2] * uy, f[2] * ux - f[0] * uz, f[0] * uy - f[1] * ux };
    float sl = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
    if (sl < 1e-12f) return;
    s[0] /= sl; s[1] /= sl; s[2] /= sl;
    float u[3] = { s[1] * f[2] - s[2] * f[1], s[2] * f[0] - s[0] * f[2], s[0] * f[1] - s[1] * f[0] };
    float m[16];
    m_identity(m);
    m[0] = s[0]; m[4] = s[1]; m[8] = s[2];
    m[1] = u[0]; m[5] = u[1]; m[9] = u[2];
    m[2] = -f[0]; m[6] = -f[1]; m[10] = -f[2];
    gles_mult_matrix(m);
    gles_translate(-ex, -ey, -ez);
}

/* ---------------- state ---------------- */
static void unit_defaults(Unit *u) {
    memset(u, 0, sizeof *u);
    u->mode = GL_MODULATE;
    u->combRgb = u->combA = GL_MODULATE;
    u->srcRgb[0] = u->srcA[0] = 0x1702; u->srcRgb[1] = u->srcA[1] = GL_PREVIOUS; u->srcRgb[2] = u->srcA[2] = GL_CONSTANT;
    u->opRgb[0] = u->opRgb[1] = GL_SRC_COLOR; u->opRgb[2] = GL_SRC_ALPHA;
    u->opA[0] = u->opA[1] = u->opA[2] = GL_SRC_ALPHA;
    u->scaleRgb = u->scaleA = 1;
    u->cur[3] = 1;
}
void gles_reset(void) {
    for (int i = 0; i < MAX_TEX; i++) free(G.tex[i].px);
    for (int i = 0; i < MAX_BUF; i++) free(G.buf[i].p);
    memset(&G, 0, sizeof G);
    m_identity(G.mv.m[0]); m_identity(G.proj.m[0]);
    for (int i = 0; i < NUNITS; i++) { m_identity(G.texm[i].m[0]); unit_defaults(&G.u[i]); }
    G.mmode = GL_MODELVIEW;
    G.zn = 0; G.zf = 1; G.clearD = 1;
    G.maskR = G.maskG = G.maskB = G.maskA = G.depthMask = 1;
    G.depthFunc = GL_LESS; G.alphaFunc = GL_ALWAYS; G.blendS = GL_ONE; G.blendD = GL_ZERO;
    G.cullMode = GL_BACK; G.frontFace = GL_CCW; G.shade = GL_SMOOTH;
    G.pointSize = G.lineWidth = 1;
    G.cur[0] = G.cur[1] = G.cur[2] = G.cur[3] = 1;
    G.curN[2] = 1;
    for (int i = 0; i < MAX_LIGHTS; i++) {
        Light *l = &G.light[i];
        l->amb[3] = 1; l->pos[2] = 1; l->dir[2] = -1; l->cutoff = 180; l->att[0] = 1;
        l->dif[3] = l->spec[3] = 1;
        if (!i) l->dif[0] = l->dif[1] = l->dif[2] = l->spec[0] = l->spec[1] = l->spec[2] = 1;
    }
    G.sceneAmb[0] = G.sceneAmb[1] = G.sceneAmb[2] = 0.2f; G.sceneAmb[3] = 1;
    G.matAmb[0] = G.matAmb[1] = G.matAmb[2] = 0.2f; G.matAmb[3] = 1;
    G.matDif[0] = G.matDif[1] = G.matDif[2] = 0.8f; G.matDif[3] = 1;
    G.matSpec[3] = G.matEmi[3] = 1;
    G.fogMode = GL_EXP; G.fogDensity = 1; G.fogEnd = 1;
    G.unpackAlign = G.packAlign = 4;
    G.tex[0].used = 1;      /* texture 0: the default object */
    G.tex[0].minF = 0x2702; G.tex[0].magF = GL_LINEAR; G.tex[0].wrapS = G.tex[0].wrapT = GL_REPEAT;
}
void gles_set_target(uint32_t *color, float *depth, int w, int h) {
    int first = !G.color && !G.vw && !G.vh;
    G.color = color; G.depth = depth; G.W = w; G.H = h;
    if (first && color) { G.vx = G.vy = G.sx = G.sy = 0; G.vw = G.sw = w; G.vh = G.sh = h; }
}
void gles_enable(unsigned cap, int on) {
    on = !!on;
    switch (cap) {
    case GL_TEXTURE_2D: G.u[G.active].on = on; break;
    case GL_DEPTH_TEST: G.enDepth = on; break;
    case GL_ALPHA_TEST: G.enAlpha = on; break;
    case GL_BLEND: G.enBlend = on; break;
    case GL_CULL_FACE: G.enCull = on; break;
    case GL_SCISSOR_TEST: G.enScissor = on; break;
    case GL_LIGHTING: G.enLighting = on; break;
    case GL_FOG: G.enFog = on; break;
    case GL_COLOR_MATERIAL: G.enColorMaterial = on; break;
    case GL_NORMALIZE: case GL_RESCALE_NORMAL: G.enNormalize = on; break;
    case GL_POLYGON_OFFSET_FILL: G.enOffset = on; break;
    case GL_CLIP_PLANE0: G.enClip0 = on; break;
    case GL_DITHER: case GL_STENCIL_TEST: case GL_COLOR_LOGIC_OP: case GL_POINT_SMOOTH: case GL_LINE_SMOOTH:
    case GL_MULTISAMPLE: case GL_POINT_SPRITE_OES: case 0x809E: case 0x809F: case 0x80A0: break;
    default:
        if (cap >= GL_LIGHT0 && cap < GL_LIGHT0 + MAX_LIGHTS) G.light[cap - GL_LIGHT0].on = on;
        else if (cap > GL_CLIP_PLANE0 && cap < GL_CLIP_PLANE0 + 6) { /* only one user plane */ }
        else seterr(GL_INVALID_ENUM);
    }
}
int gles_is_enabled(unsigned cap) {
    switch (cap) {
    case GL_TEXTURE_2D: return G.u[G.active].on;
    case GL_DEPTH_TEST: return G.enDepth;
    case GL_ALPHA_TEST: return G.enAlpha;
    case GL_BLEND: return G.enBlend;
    case GL_CULL_FACE: return G.enCull;
    case GL_SCISSOR_TEST: return G.enScissor;
    case GL_LIGHTING: return G.enLighting;
    case GL_FOG: return G.enFog;
    case GL_COLOR_MATERIAL: return G.enColorMaterial;
    case GL_NORMALIZE: case GL_RESCALE_NORMAL: return G.enNormalize;
    case GL_POLYGON_OFFSET_FILL: return G.enOffset;
    case 0x8074: return G.arr[GLES_ARR_VERTEX].on;
    case 0x8075: return G.arr[GLES_ARR_NORMAL].on;
    case 0x8076: return G.arr[GLES_ARR_COLOR].on;
    case 0x8078: return G.arr[GLES_ARR_TEX0 + G.clientActive].on;
    }
    if (cap >= GL_LIGHT0 && cap < GL_LIGHT0 + MAX_LIGHTS) return G.light[cap - GL_LIGHT0].on;
    return 0;
}
void gles_client_state(unsigned arr, int on) {
    switch (arr) {
    case 0x8074: G.arr[GLES_ARR_VERTEX].on = !!on; break;
    case 0x8075: G.arr[GLES_ARR_NORMAL].on = !!on; break;
    case 0x8076: G.arr[GLES_ARR_COLOR].on = !!on; break;
    case 0x8078: G.arr[GLES_ARR_TEX0 + G.clientActive].on = !!on; break;
    case 0x8B9C: G.arr[GLES_ARR_POINTSIZE].on = !!on; break;
    case 0x8844: case 0x86AD: break;      /* matrix palette arrays: not supported */
    default: seterr(GL_INVALID_ENUM);
    }
}
void gles_active_texture(unsigned unit) { if (getenv("GLES1_MAT")) fprintf(stderr, "glm: active %x\n", unit); if (unit >= GL_TEXTURE0 && unit < GL_TEXTURE0 + NUNITS) G.active = (int)(unit - GL_TEXTURE0); else if (unit < GL_TEXTURE0 || unit >= GL_TEXTURE0 + 32) seterr(GL_INVALID_ENUM); }
void gles_client_active_texture(unsigned unit) { if (unit >= GL_TEXTURE0 && unit < GL_TEXTURE0 + NUNITS) G.clientActive = (int)(unit - GL_TEXTURE0); else if (unit < GL_TEXTURE0 || unit >= GL_TEXTURE0 + 32) seterr(GL_INVALID_ENUM); }
void gles_viewport(int x, int y, int w, int h) { if (w < 0 || h < 0) { seterr(GL_INVALID_VALUE); return; } G.vx = x; G.vy = y; G.vw = w; G.vh = h; }
void gles_scissor(int x, int y, int w, int h) { if (w < 0 || h < 0) { seterr(GL_INVALID_VALUE); return; } G.sx = x; G.sy = y; G.sw = w; G.sh = h; }
static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
void gles_depth_range(float n, float f) { G.zn = clamp01(n); G.zf = clamp01(f); }
void gles_clear_color(float r, float g, float b, float a) { G.clearC[0] = clamp01(r); G.clearC[1] = clamp01(g); G.clearC[2] = clamp01(b); G.clearC[3] = clamp01(a); }
void gles_clear_depth(float d) { G.clearD = clamp01(d); }
void gles_color_mask(int r, int g, int b, int a) { G.maskR = !!r; G.maskG = !!g; G.maskB = !!b; G.maskA = !!a; }
void gles_depth_mask(int on) { G.depthMask = !!on; }
void gles_depth_func(unsigned f) { if (f < GL_NEVER || f > GL_ALWAYS) { seterr(GL_INVALID_ENUM); return; } G.depthFunc = f; }
void gles_alpha_func(unsigned f, float ref) { if (f < GL_NEVER || f > GL_ALWAYS) { seterr(GL_INVALID_ENUM); return; } G.alphaFunc = f; G.alphaRef = clamp01(ref); }
void gles_blend_func(unsigned s, unsigned d) { G.blendS = s; G.blendD = d; }
void gles_cull_face(unsigned mode) { G.cullMode = mode; }
void gles_front_face(unsigned mode) { G.frontFace = mode; }
void gles_shade_model(unsigned mode) { G.shade = mode; }
void gles_polygon_offset(float factor, float units) { G.offFactor = factor; G.offUnits = units; }
void gles_point_size(float s) { G.pointSize = s > 0 ? s : 1; }
void gles_line_width(float w) { G.lineWidth = w > 0 ? w : 1; }
void gles_hint(unsigned target, unsigned mode) { (void)target; (void)mode; }
void gles_pixel_store(unsigned pname, int v) {
    if (v != 1 && v != 2 && v != 4 && v != 8) { seterr(GL_INVALID_VALUE); return; }
    if (pname == GL_UNPACK_ALIGNMENT) G.unpackAlign = v; else if (pname == GL_PACK_ALIGNMENT) G.packAlign = v; else seterr(GL_INVALID_ENUM);
}
void gles_color(float r, float g, float b, float a) {
    G.cur[0] = r; G.cur[1] = g; G.cur[2] = b; G.cur[3] = a;
    if (G.enColorMaterial) { memcpy(G.matAmb, G.cur, sizeof G.cur); memcpy(G.matDif, G.cur, sizeof G.cur); }
}
void gles_normal(float x, float y, float z) { G.curN[0] = x; G.curN[1] = y; G.curN[2] = z; }
void gles_multi_tex_coord(unsigned unit, float s, float t, float r, float q) {
    if (unit < GL_TEXTURE0 || unit >= GL_TEXTURE0 + NUNITS) return;
    float *c = G.u[unit - GL_TEXTURE0].cur; c[0] = s; c[1] = t; c[2] = r; c[3] = q;
}
void gles_clip_plane(unsigned plane, const float *eq) {
    if (plane != GL_CLIP_PLANE0) return;
    /* stored in eye space: eq * inverse(modelview); the inverse-transpose of M applied to the plane */
    const float *m = G.mv.m[G.mv.n];
    float n[9];
    m_normal(m, n);
    float a = n[0] * eq[0] + n[1] * eq[1] + n[2] * eq[2], b = n[3] * eq[0] + n[4] * eq[1] + n[5] * eq[2], c = n[6] * eq[0] + n[7] * eq[1] + n[8] * eq[2];
    G.clip0[0] = a; G.clip0[1] = b; G.clip0[2] = c;
    G.clip0[3] = eq[3] - (a * m[12] + b * m[13] + c * m[14]);
}

/* ---------------- lighting, fog parameters ---------------- */
static void cp(float *d, const float *s, int n, int have) { for (int i = 0; i < n && i < have; i++) d[i] = s[i]; }
void gles_light(unsigned light, unsigned pname, const float *v, int n) {
    if (light < GL_LIGHT0 || light >= GL_LIGHT0 + MAX_LIGHTS) { seterr(GL_INVALID_ENUM); return; }
    Light *l = &G.light[light - GL_LIGHT0];
    switch (pname) {
    case GL_AMBIENT: cp(l->amb, v, 4, n); break;
    case GL_DIFFUSE: cp(l->dif, v, 4, n); break;
    case GL_SPECULAR: cp(l->spec, v, 4, n); break;
    case GL_POSITION: if (n >= 4) m_xform(G.mv.m[G.mv.n], v, l->pos); break;
    case GL_SPOT_DIRECTION:
        if (n >= 3) {
            const float *m = G.mv.m[G.mv.n];
            l->dir[0] = m[0] * v[0] + m[4] * v[1] + m[8] * v[2];
            l->dir[1] = m[1] * v[0] + m[5] * v[1] + m[9] * v[2];
            l->dir[2] = m[2] * v[0] + m[6] * v[1] + m[10] * v[2];
        }
        break;
    case GL_SPOT_EXPONENT: l->expo = v[0]; break;
    case GL_SPOT_CUTOFF: l->cutoff = v[0]; break;
    case GL_CONSTANT_ATTENUATION: l->att[0] = v[0]; break;
    case GL_LINEAR_ATTENUATION: l->att[1] = v[0]; break;
    case GL_QUADRATIC_ATTENUATION: l->att[2] = v[0]; break;
    default: seterr(GL_INVALID_ENUM);
    }
}
void gles_light_model(unsigned pname, const float *v, int n) {
    if (pname == GL_LIGHT_MODEL_AMBIENT) cp(G.sceneAmb, v, 4, n);
    else if (pname != GL_LIGHT_MODEL_TWO_SIDE) seterr(GL_INVALID_ENUM);
}
void gles_material(unsigned face, unsigned pname, const float *v, int n) {
    (void)face;
    switch (pname) {
    case GL_AMBIENT: cp(G.matAmb, v, 4, n); break;
    case GL_DIFFUSE: cp(G.matDif, v, 4, n); break;
    case GL_AMBIENT_AND_DIFFUSE: cp(G.matAmb, v, 4, n); cp(G.matDif, v, 4, n); break;
    case GL_SPECULAR: cp(G.matSpec, v, 4, n); break;
    case GL_EMISSION: cp(G.matEmi, v, 4, n); break;
    case GL_SHININESS: G.shininess = v[0]; break;
    default: seterr(GL_INVALID_ENUM);
    }
}
void gles_fog(unsigned pname, const float *v, int n) {
    switch (pname) {
    case GL_FOG_MODE: G.fogMode = (unsigned)v[0]; break;
    case GL_FOG_DENSITY: G.fogDensity = v[0]; break;
    case GL_FOG_START: G.fogStart = v[0]; break;
    case GL_FOG_END: G.fogEnd = v[0]; break;
    case GL_FOG_COLOR: cp(G.fogColor, v, 4, n); break;
    default: seterr(GL_INVALID_ENUM);
    }
}

/* ---------------- buffer objects ---------------- */
void gles_gen_buffers(int n, uint32_t *out) {
    for (int i = 0, id = 1; i < n; i++) {
        while (id < MAX_BUF && G.buf[id].used) id++;
        if (id >= MAX_BUF) { out[i] = 0; seterr(GL_OUT_OF_MEMORY); continue; }
        G.buf[id].used = 1; out[i] = (uint32_t)id;
    }
}
void gles_delete_buffers(int n, const uint32_t *ids) {
    for (int i = 0; i < n; i++) {
        uint32_t id = ids[i];
        if (!id || id >= MAX_BUF || !G.buf[id].used) continue;
        free(G.buf[id].p);
        memset(&G.buf[id], 0, sizeof G.buf[id]);
        if (G.arrayBuf == id) G.arrayBuf = 0;
        if (G.elemBuf == id) G.elemBuf = 0;
        for (int k = 0; k < GLES_ARR_COUNT; k++) if (G.arr[k].vbo == id) { G.arr[k].vbo = 0; G.arr[k].data = NULL; G.arr[k].avail = 0; }
    }
}
void gles_bind_buffer(unsigned target, unsigned id) {
    if (id >= MAX_BUF) { seterr(GL_INVALID_VALUE); return; }
    if (id) G.buf[id].used = 1;
    if (target == GL_ARRAY_BUFFER) G.arrayBuf = id; else if (target == GL_ELEMENT_ARRAY_BUFFER) G.elemBuf = id; else seterr(GL_INVALID_ENUM);
}
int gles_is_buffer(unsigned id) { return id && id < MAX_BUF && G.buf[id].used; }
static Buf *target_buf(unsigned target) {
    unsigned id = target == GL_ARRAY_BUFFER ? G.arrayBuf : target == GL_ELEMENT_ARRAY_BUFFER ? G.elemBuf : 0;
    return id ? &G.buf[id] : NULL;
}
void gles_buffer_data(unsigned target, size_t size, const void *data, size_t avail) {
    Buf *b = target_buf(target);
    if (!b) { seterr(GL_INVALID_OPERATION); return; }
    if (size > (64u << 20)) { seterr(GL_OUT_OF_MEMORY); return; }
    uint8_t *p = calloc(size ? size : 1, 1);
    if (!p) { seterr(GL_OUT_OF_MEMORY); return; }
    if (data) memcpy(p, data, size < avail ? size : avail);
    free(b->p); b->p = p; b->n = size;
}
void gles_buffer_sub_data(unsigned target, size_t off, size_t size, const void *data, size_t avail) {
    Buf *b = target_buf(target);
    if (!b || !data) { seterr(GL_INVALID_OPERATION); return; }
    if (off > b->n || size > b->n - off) { seterr(GL_INVALID_VALUE); return; }
    memcpy(b->p + off, data, size < avail ? size : avail);
}
int gles_buffer_size(unsigned target) { Buf *b = target_buf(target); return b ? (int)b->n : 0; }

/* ---------------- textures ---------------- */
void gles_gen_textures(int n, uint32_t *out) { if (getenv("GLES1_MAT")) fprintf(stderr, "glm: gentex %d\n", n);
    for (int i = 0, id = 1; i < n; i++) {
        while (id < MAX_TEX && G.tex[id].used) id++;
        if (id >= MAX_TEX) { out[i] = 0; seterr(GL_OUT_OF_MEMORY); continue; }
        Tex *t = &G.tex[id];
        memset(t, 0, sizeof *t);
        t->used = 1; t->minF = 0x2702; t->magF = GL_LINEAR; t->wrapS = t->wrapT = GL_REPEAT;
        out[i] = (uint32_t)id;
    }
}
void gles_delete_textures(int n, const uint32_t *ids) { if (getenv("GLES1_MAT")) fprintf(stderr, "glm: deltex %d first %u\n", n, n > 0 ? ids[0] : 0);
    for (int i = 0; i < n; i++) {
        uint32_t id = ids[i];
        if (!id || id >= MAX_TEX || !G.tex[id].used) continue;
        free(G.tex[id].px);
        memset(&G.tex[id], 0, sizeof G.tex[id]);
        for (int u = 0; u < NUNITS; u++) if (G.u[u].bound == id) G.u[u].bound = 0;
    }
}
void gles_bind_texture(unsigned target, unsigned id) { if (getenv("GLES1_MAT")) fprintf(stderr, "glm: bind %x %u (active %d)\n", target, id, G.active);
    if (target != GL_TEXTURE_2D) { seterr(GL_INVALID_ENUM); return; }
    if (id >= MAX_TEX) { seterr(GL_INVALID_VALUE); return; }
    if (id && !G.tex[id].used) {
        Tex *t = &G.tex[id];
        memset(t, 0, sizeof *t);
        t->used = 1; t->minF = 0x2702; t->magF = GL_LINEAR; t->wrapS = t->wrapT = GL_REPEAT;
    }
    G.u[G.active].bound = id;
}
int gles_is_texture(unsigned id) { return id && id < MAX_TEX && G.tex[id].used; }
static Tex *cur_tex(void) { return &G.tex[G.u[G.active].bound]; }
static int tex_alloc(Tex *t, int w, int h) {
    if (w < 0 || h < 0 || w > 4096 || h > 4096) { seterr(GL_INVALID_VALUE); return 0; }
    uint32_t *px = calloc((size_t)(w ? w : 1) * (size_t)(h ? h : 1), 4);
    if (!px) { seterr(GL_OUT_OF_MEMORY); return 0; }
    free(t->px); t->px = px; t->w = w; t->h = h;
    t->crop[0] = t->crop[1] = 0; t->crop[2] = w; t->crop[3] = h;
    return 1;
}
static int px_bytes(unsigned format, unsigned type) {
    if (type == GL_UNSIGNED_SHORT_5_6_5 || type == GL_UNSIGNED_SHORT_4_4_4_4 || type == GL_UNSIGNED_SHORT_5_5_5_1) return 2;
    if (type != GL_UNSIGNED_BYTE) return 0;
    switch (format) {
    case GL_ALPHA: case GL_LUMINANCE: return 1;
    case GL_LUMINANCE_ALPHA: return 2;
    case GL_RGB: return 3;
    case GL_RGBA: case GL_BGRA: return 4;
    }
    return 0;
}
static uint32_t px_decode(const uint8_t *p, unsigned format, unsigned type) {
    unsigned r, g, b, a = 255;
    if (type == GL_UNSIGNED_SHORT_5_6_5) { unsigned v = p[0] | p[1] << 8; r = (v >> 11) * 255 / 31; g = ((v >> 5) & 63) * 255 / 63; b = (v & 31) * 255 / 31; }
    else if (type == GL_UNSIGNED_SHORT_4_4_4_4) { unsigned v = p[0] | p[1] << 8; r = (v >> 12) * 17; g = ((v >> 8) & 15) * 17; b = ((v >> 4) & 15) * 17; a = (v & 15) * 17; }
    else if (type == GL_UNSIGNED_SHORT_5_5_5_1) { unsigned v = p[0] | p[1] << 8; r = (v >> 11) * 255 / 31; g = ((v >> 6) & 31) * 255 / 31; b = ((v >> 1) & 31) * 255 / 31; a = (v & 1) ? 255 : 0; }
    else switch (format) {
    case GL_ALPHA: r = g = b = 0; a = p[0]; break;
    case GL_LUMINANCE: r = g = b = p[0]; break;
    case GL_LUMINANCE_ALPHA: r = g = b = p[0]; a = p[1]; break;
    case GL_RGB: r = p[0]; g = p[1]; b = p[2]; break;
    case GL_BGRA: b = p[0]; g = p[1]; r = p[2]; a = p[3]; break;
    default: r = p[0]; g = p[1]; b = p[2]; a = p[3]; break;
    }
    return (uint32_t)a << 24 | r << 16 | g << 8 | b;
}
static void tex_store(Tex *t, int x, int y, int w, int h, unsigned format, unsigned type, const uint8_t *px, size_t avail) {
    int bpp = px_bytes(format, type);
    if (!bpp) { seterr(GL_INVALID_ENUM); return; }
    size_t row = ((size_t)w * (size_t)bpp + (size_t)G.unpackAlign - 1) / (size_t)G.unpackAlign * (size_t)G.unpackAlign;
    for (int j = 0; j < h; j++) {
        if ((size_t)j * row + (size_t)w * (size_t)bpp > avail) break;
        const uint8_t *s = px + (size_t)j * row;
        uint32_t *d = t->px + (size_t)(y + j) * (size_t)t->w + x;
        for (int i = 0; i < w; i++) d[i] = px_decode(s + (size_t)i * (size_t)bpp, format, type);
    }
}
void gles_tex_image(int level, unsigned internal, int w, int h, unsigned format, unsigned type, const void *px, size_t avail) {
    (void)internal;
    if (level) return;                     /* only the base level is kept */
    Tex *t = cur_tex();
    if (!px_bytes(format, type)) { seterr(GL_INVALID_ENUM); return; }
    if (!tex_alloc(t, w, h)) return;
    t->fmt = format == GL_BGRA ? GL_RGBA : format;
    if (px) tex_store(t, 0, 0, w, h, format, type, px, avail);
}
void gles_tex_sub_image(int level, int x, int y, int w, int h, unsigned format, unsigned type, const void *px, size_t avail) {
    if (level) return;
    Tex *t = cur_tex();
    if (!t->px || x < 0 || y < 0 || w < 0 || h < 0 || x + w > t->w || y + h > t->h) { seterr(GL_INVALID_VALUE); return; }
    if (px) tex_store(t, x, y, w, h, format, type, px, avail);
}
void gles_tex_image_argb(int level, int w, int h, const uint32_t *argb, int hasAlpha) {
    if (level) return;
    Tex *t = cur_tex();
    if (!tex_alloc(t, w, h)) return;
    t->fmt = hasAlpha ? GL_RGBA : GL_RGB;
    if (hasAlpha) memcpy(t->px, argb, (size_t)w * (size_t)h * 4);
    else for (size_t i = 0, n = (size_t)w * (size_t)h; i < n; i++) t->px[i] = argb[i] | 0xff000000u;
}
void gles_tex_sub_image_argb(int level, int x, int y, int w, int h, const uint32_t *argb) {
    if (level) return;
    Tex *t = cur_tex();
    if (!t->px || x < 0 || y < 0 || w < 0 || h < 0 || x + w > t->w || y + h > t->h) { seterr(GL_INVALID_VALUE); return; }
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            uint32_t c = argb[(size_t)j * (size_t)w + i];
            t->px[(size_t)(y + j) * (size_t)t->w + x + i] = t->fmt == GL_RGB ? c | 0xff000000u : c;
        }
}
/* ATC (GL_AMD_compressed_ATC_texture), the Adreno format: 4x4 blocks with two
 * base colours (555 and 565) and four 2-bit-selected shades, optionally
 * preceded by 4-bit-per-pixel alpha or an interpolated alpha block. */
static void atc_colors(const uint8_t *s, uint8_t c[4][3]) {
    unsigned c0 = s[0] | s[1] << 8, c1 = s[2] | s[3] << 8;
    uint8_t a[3] = { (uint8_t)(((c0 >> 10) & 31) * 255 / 31), (uint8_t)(((c0 >> 5) & 31) * 255 / 31), (uint8_t)((c0 & 31) * 255 / 31) };
    uint8_t b[3] = { (uint8_t)(((c1 >> 11) & 31) * 255 / 31), (uint8_t)(((c1 >> 5) & 63) * 255 / 63), (uint8_t)((c1 & 31) * 255 / 31) };
    for (int i = 0; i < 3; i++) {
        if (!(c0 & 0x8000)) {
            c[0][i] = a[i]; c[3][i] = b[i];
            c[1][i] = (uint8_t)((5 * a[i] + 3 * b[i]) / 8); c[2][i] = (uint8_t)((3 * a[i] + 5 * b[i]) / 8);
        } else {
            int d = a[i] - b[i] / 4;
            c[0][i] = 0; c[1][i] = (uint8_t)(d < 0 ? 0 : d); c[2][i] = a[i]; c[3][i] = b[i];
        }
    }
}
static void atc_decode(Tex *t, int w, int h, const uint8_t *p, size_t size, int alpha) {
    int bs = alpha ? 16 : 8, bw = (w + 3) / 4, bh = (h + 3) / 4;
    for (int by = 0; by < bh; by++)
        for (int bx = 0; bx < bw; bx++) {
            size_t at = ((size_t)by * (size_t)bw + (size_t)bx) * (size_t)bs;
            if (at + (size_t)bs > size) return;
            const uint8_t *blk = p + at, *cb = blk + (alpha ? 8 : 0);
            uint8_t c[4][3], al[8];
            atc_colors(cb, c);
            if (alpha == 2) {            /* interpolated alpha: two endpoints and 3-bit selectors */
                al[0] = blk[0]; al[1] = blk[1];
                if (al[0] > al[1]) for (int i = 1; i < 7; i++) al[i + 1] = (uint8_t)(((7 - i) * al[0] + i * al[1]) / 7);
                else { for (int i = 1; i < 5; i++) al[i + 1] = (uint8_t)(((5 - i) * al[0] + i * al[1]) / 5); al[6] = 0; al[7] = 255; }
            }
            uint32_t sel = cb[4] | cb[5] << 8 | cb[6] << 16 | (uint32_t)cb[7] << 24;
            uint64_t asel = 0;
            if (alpha == 2) for (int i = 0; i < 6; i++) asel |= (uint64_t)blk[2 + i] << (8 * i);
            for (int i = 0; i < 16; i++) {
                int x = bx * 4 + (i & 3), y = by * 4 + (i >> 2);
                if (x >= w || y >= h) continue;
                const uint8_t *k = c[(sel >> (2 * i)) & 3];
                unsigned a8 = 255;
                if (alpha == 1) a8 = ((blk[i >> 1] >> ((i & 1) * 4)) & 15) * 17;
                else if (alpha == 2) a8 = al[(asel >> (3 * i)) & 7];
                t->px[(size_t)y * (size_t)w + x] = (uint32_t)a8 << 24 | (uint32_t)k[0] << 16 | (uint32_t)k[1] << 8 | k[2];
            }
        }
}
/* GL_OES_compressed_paletted_texture, and ATC */
void gles_compressed_tex_image(int level, unsigned internal, int w, int h, const void *data, size_t size) {
    if (internal == 0x8C92 || internal == 0x8C93 || internal == 0x87EE) {
        if (level > 0) return;
        Tex *t = cur_tex();
        if (!tex_alloc(t, w, h)) return;
        t->fmt = internal == 0x8C92 ? GL_RGB : GL_RGBA;
        atc_decode(t, w, h, data, size, internal == 0x8C92 ? 0 : internal == 0x8C93 ? 1 : 2);
        return;
    }
    if (internal < GL_PALETTE4_RGB8_OES || internal > GL_PALETTE8_RGB5_A1_OES) { seterr(GL_INVALID_ENUM); return; }
    if (level > 0) return;
    int k = (int)(internal - GL_PALETTE4_RGB8_OES), bits = k < 5 ? 4 : 8, kind = k % 5, n = 1 << bits;
    int eb = kind == 0 ? 3 : kind == 1 ? 4 : 2;
    const uint8_t *p = data;
    if (size < (size_t)n * (size_t)eb) { seterr(GL_INVALID_VALUE); return; }
    uint32_t pal[256];
    for (int i = 0; i < n; i++) {
        const uint8_t *e = p + (size_t)i * (size_t)eb;
        pal[i] = kind == 0 ? px_decode(e, GL_RGB, GL_UNSIGNED_BYTE) : kind == 1 ? px_decode(e, GL_RGBA, GL_UNSIGNED_BYTE)
               : kind == 2 ? px_decode(e, GL_RGB, GL_UNSIGNED_SHORT_5_6_5) : kind == 3 ? px_decode(e, GL_RGBA, GL_UNSIGNED_SHORT_4_4_4_4)
               : px_decode(e, GL_RGBA, GL_UNSIGNED_SHORT_5_5_5_1);
    }
    Tex *t = cur_tex();
    if (!tex_alloc(t, w, h)) return;
    t->fmt = (kind == 0 || kind == 2) ? GL_RGB : GL_RGBA;
    const uint8_t *ix = p + (size_t)n * (size_t)eb;
    size_t left = size - (size_t)n * (size_t)eb, count = (size_t)w * (size_t)h;
    for (size_t i = 0; i < count; i++) {
        size_t byte = bits == 8 ? i : i / 2;
        if (byte >= left) break;
        unsigned v = bits == 8 ? ix[byte] : (i & 1) ? (ix[byte] & 15) : (ix[byte] >> 4);
        t->px[i] = pal[v];
    }
}
static uint32_t fb_get(int x, int yGl) {
    int y = G.H - 1 - yGl;
    return G.color && x >= 0 && y >= 0 && x < G.W && y < G.H ? G.color[(size_t)y * (size_t)G.W + x] : 0;
}
void gles_copy_tex_image(int level, unsigned internal, int x, int y, int w, int h) {
    if (level) return;
    Tex *t = cur_tex();
    if (!tex_alloc(t, w, h)) return;
    t->fmt = internal == GL_RGBA ? GL_RGBA : internal == GL_ALPHA || internal == GL_LUMINANCE || internal == GL_LUMINANCE_ALPHA ? internal : GL_RGB;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) t->px[(size_t)j * (size_t)w + i] = fb_get(x + i, y + j);
}
void gles_copy_tex_sub_image(int level, int xo, int yo, int x, int y, int w, int h) {
    if (level) return;
    Tex *t = cur_tex();
    if (!t->px || xo < 0 || yo < 0 || w < 0 || h < 0 || xo + w > t->w || yo + h > t->h) { seterr(GL_INVALID_VALUE); return; }
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) t->px[(size_t)(yo + j) * (size_t)t->w + xo + i] = fb_get(x + i, y + j);
}
void gles_tex_parameter(unsigned pname, const float *v, int n) {
    Tex *t = cur_tex();
    switch (pname) {
    case GL_TEXTURE_MIN_FILTER: t->minF = (unsigned)v[0]; break;
    case GL_TEXTURE_MAG_FILTER: t->magF = (unsigned)v[0]; break;
    case GL_TEXTURE_WRAP_S: t->wrapS = (unsigned)v[0]; break;
    case GL_TEXTURE_WRAP_T: t->wrapT = (unsigned)v[0]; break;
    case GL_GENERATE_MIPMAP: break;
    case GL_TEXTURE_CROP_RECT_OES: if (n >= 4) for (int i = 0; i < 4; i++) t->crop[i] = (int)v[i]; break;
    default: seterr(GL_INVALID_ENUM);
    }
}
float gles_get_tex_parameter(unsigned pname) {
    Tex *t = cur_tex();
    switch (pname) {
    case GL_TEXTURE_MIN_FILTER: return (float)t->minF;
    case GL_TEXTURE_MAG_FILTER: return (float)t->magF;
    case GL_TEXTURE_WRAP_S: return (float)t->wrapS;
    case GL_TEXTURE_WRAP_T: return (float)t->wrapT;
    }
    return 0;
}
void gles_tex_env(unsigned target, unsigned pname, const float *v, int n) {
    if (target != GL_TEXTURE_ENV) return;   /* point sprite coord replace etc. */
    Unit *u = &G.u[G.active];
    unsigned e = (unsigned)v[0];
    if (pname == GL_TEXTURE_ENV_MODE) u->mode = e;
    else if (pname == GL_TEXTURE_ENV_COLOR) cp(u->envColor, v, 4, n);
    else if (pname == GL_COMBINE_RGB) u->combRgb = e;
    else if (pname == GL_COMBINE_ALPHA) u->combA = e;
    else if (pname == GL_RGB_SCALE) u->scaleRgb = v[0];
    else if (pname == GL_ALPHA_SCALE) u->scaleA = v[0];
    else if (pname >= GL_SRC0_RGB && pname < GL_SRC0_RGB + 3) u->srcRgb[pname - GL_SRC0_RGB] = e;
    else if (pname >= GL_SRC0_ALPHA && pname < GL_SRC0_ALPHA + 3) u->srcA[pname - GL_SRC0_ALPHA] = e;
    else if (pname >= GL_OPERAND0_RGB && pname < GL_OPERAND0_RGB + 3) u->opRgb[pname - GL_OPERAND0_RGB] = e;
    else if (pname >= GL_OPERAND0_ALPHA && pname < GL_OPERAND0_ALPHA + 3) u->opA[pname - GL_OPERAND0_ALPHA] = e;
    else seterr(GL_INVALID_ENUM);
}
int gles_get_tex_env(unsigned pname, float *out) {
    Unit *u = &G.u[G.active];
    if (pname == GL_TEXTURE_ENV_MODE) { out[0] = (float)u->mode; return 1; }
    if (pname == GL_TEXTURE_ENV_COLOR) { memcpy(out, u->envColor, 4 * sizeof(float)); return 4; }
    if (pname == GL_COMBINE_RGB) { out[0] = (float)u->combRgb; return 1; }
    if (pname == GL_COMBINE_ALPHA) { out[0] = (float)u->combA; return 1; }
    if (pname == GL_RGB_SCALE) { out[0] = u->scaleRgb; return 1; }
    if (pname == GL_ALPHA_SCALE) { out[0] = u->scaleA; return 1; }
    return 0;
}

/* ---------------- clear, read ---------------- */
static void scissor_box(int *x0, int *y0, int *x1, int *y1) {
    /* in buffer rows (top first); x1/y1 exclusive */
    *x0 = 0; *y0 = 0; *x1 = G.W; *y1 = G.H;
    if (G.enScissor) {
        int a = G.sx, b = G.sx + G.sw, c = G.H - (G.sy + G.sh), d = G.H - G.sy;
        if (a > *x0) *x0 = a;
        if (b < *x1) *x1 = b;
        if (c > *y0) *y0 = c;
        if (d < *y1) *y1 = d;
    }
}
void gles_clear(unsigned mask) {
    if (!G.color) return;
    int x0, y0, x1, y1;
    scissor_box(&x0, &y0, &x1, &y1);
    if (x0 >= x1 || y0 >= y1) return;
    if ((mask & GL_COLOR_BUFFER_BIT) && (G.maskR || G.maskG || G.maskB || G.maskA)) {
        uint32_t c = (uint32_t)(G.clearC[3] * 255 + 0.5f) << 24 | (uint32_t)(G.clearC[0] * 255 + 0.5f) << 16
                   | (uint32_t)(G.clearC[1] * 255 + 0.5f) << 8 | (uint32_t)(G.clearC[2] * 255 + 0.5f);
        uint32_t keep = (G.maskA ? 0 : 0xff000000u) | (G.maskR ? 0 : 0xff0000u) | (G.maskG ? 0 : 0xff00u) | (G.maskB ? 0 : 0xffu);
        for (int y = y0; y < y1; y++) {
            uint32_t *row = G.color + (size_t)y * (size_t)G.W;
            if (!keep) for (int x = x0; x < x1; x++) row[x] = c;
            else for (int x = x0; x < x1; x++) row[x] = (row[x] & keep) | (c & ~keep);
        }
    }
    if ((mask & GL_DEPTH_BUFFER_BIT) && G.depthMask && G.depth)
        for (int y = y0; y < y1; y++) {
            float *row = G.depth + (size_t)y * (size_t)G.W;
            for (int x = x0; x < x1; x++) row[x] = G.clearD;
        }
}
void gles_read_pixels(int x, int y, int w, int h, unsigned format, unsigned type, void *out, size_t avail) {
    int bpp = type == GL_UNSIGNED_SHORT_5_6_5 ? 2 : format == GL_RGB ? 3 : 4;
    if (!out || w < 0 || h < 0) return;
    size_t row = ((size_t)w * (size_t)bpp + (size_t)G.packAlign - 1) / (size_t)G.packAlign * (size_t)G.packAlign;
    uint8_t *o = out;
    for (int j = 0; j < h; j++) {
        if ((size_t)j * row + (size_t)w * (size_t)bpp > avail) break;
        uint8_t *d = o + (size_t)j * row;
        for (int i = 0; i < w; i++) {
            uint32_t c = fb_get(x + i, y + j);
            unsigned r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255, a = c >> 24;
            if (bpp == 2) { unsigned v = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3; d[i * 2] = (uint8_t)v; d[i * 2 + 1] = (uint8_t)(v >> 8); }
            else { d[i * bpp] = (uint8_t)r; d[i * bpp + 1] = (uint8_t)g; d[i * bpp + 2] = (uint8_t)b; if (bpp == 4) d[i * 4 + 3] = (uint8_t)a; }
        }
    }
}

/* ---------------- queries ---------------- */
int gles_get(unsigned pname, float *out, int *isInt) {
    *isInt = 1;
    switch (pname) {
    case 0x0D33: out[0] = 2048; return 1;                 /* MAX_TEXTURE_SIZE */
    case 0x84E2: out[0] = NUNITS; return 1;               /* MAX_TEXTURE_UNITS */
    case 0x0D31: out[0] = MAX_LIGHTS; return 1;
    case 0x0D32: out[0] = 1; return 1;                    /* MAX_CLIP_PLANES */
    case 0x0D36: out[0] = 32; return 1;                   /* MAX_MODELVIEW_STACK_DEPTH */
    case 0x0D38: case 0x0D39: out[0] = 32; return 1;
    case 0x0D3A: out[0] = 2048; out[1] = 2048; return 2;  /* MAX_VIEWPORT_DIMS */
    case 0x0D50: out[0] = 4; return 1;                    /* SUBPIXEL_BITS */
    case 0x0D52: case 0x0D53: case 0x0D54: case 0x0D55: out[0] = 8; return 1;
    case 0x0D56: out[0] = 24; return 1;
    case 0x0D57: out[0] = 8; return 1;
    case 0x80A8: case 0x80A9: out[0] = 0; return 1;       /* SAMPLE_BUFFERS, SAMPLES */
    case 0x86A2: out[0] = 13; return 1;                   /* NUM_COMPRESSED_TEXTURE_FORMATS */
    case 0x86A3: for (int i = 0; i < 10; i++) out[i] = (float)(GL_PALETTE4_RGB8_OES + i);
                 out[10] = 0x8C92; out[11] = 0x8C93; out[12] = 0x87EE; return 13;
    case 0x0BA0: out[0] = (float)G.mmode; return 1;
    case 0x0BA2: out[0] = (float)G.vx; out[1] = (float)G.vy; out[2] = (float)G.vw; out[3] = (float)G.vh; return 4;
    case 0x0C10: out[0] = (float)G.sx; out[1] = (float)G.sy; out[2] = (float)G.sw; out[3] = (float)G.sh; return 4;
    case 0x0BA3: out[0] = (float)(G.mv.n + 1); return 1;
    case 0x0BA4: out[0] = (float)(G.proj.n + 1); return 1;
    case 0x0BA5: out[0] = (float)(G.texm[G.active].n + 1); return 1;
    case 0x0BA6: *isInt = 0; memcpy(out, G.mv.m[G.mv.n], 16 * sizeof(float)); return 16;
    case 0x0BA7: *isInt = 0; memcpy(out, G.proj.m[G.proj.n], 16 * sizeof(float)); return 16;
    case 0x0BA8: *isInt = 0; memcpy(out, G.texm[G.active].m[G.texm[G.active].n], 16 * sizeof(float)); return 16;
    case 0x8069: out[0] = (float)G.u[G.active].bound; return 1;
    case 0x84E0: out[0] = (float)(GL_TEXTURE0 + G.active); return 1;
    case 0x84E1: out[0] = (float)(GL_TEXTURE0 + G.clientActive); return 1;
    case 0x8894: out[0] = (float)G.arrayBuf; return 1;
    case 0x8895: out[0] = (float)G.elemBuf; return 1;
    case 0x0B00: *isInt = 0; memcpy(out, G.cur, 4 * sizeof(float)); return 4;
    case 0x0B02: *isInt = 0; memcpy(out, G.curN, 3 * sizeof(float)); return 3;
    case 0x0C22: *isInt = 0; memcpy(out, G.clearC, 4 * sizeof(float)); return 4;
    case 0x0B73: *isInt = 0; out[0] = G.clearD; return 1;
    case 0x0B70: *isInt = 0; out[0] = G.zn; out[1] = G.zf; return 2;
    case 0x0B74: out[0] = (float)G.depthFunc; return 1;
    case 0x0B72: out[0] = (float)G.depthMask; return 1;
    case 0x0BE0: out[0] = (float)G.blendD; return 1;
    case 0x0BE1: out[0] = (float)G.blendS; return 1;
    case 0x0BC1: out[0] = (float)G.alphaFunc; return 1;
    case 0x0BC2: *isInt = 0; out[0] = G.alphaRef; return 1;
    case 0x0B45: out[0] = (float)G.cullMode; return 1;
    case 0x0B46: out[0] = (float)G.frontFace; return 1;
    case 0x0B54: out[0] = (float)G.shade; return 1;
    case 0x0B11: *isInt = 0; out[0] = G.pointSize; return 1;
    case 0x0B21: *isInt = 0; out[0] = G.lineWidth; return 1;
    case 0x0CF5: out[0] = (float)G.unpackAlign; return 1;
    case 0x0D05: out[0] = (float)G.packAlign; return 1;
    case 0x0C23: out[0] = (float)G.maskR; out[1] = (float)G.maskG; out[2] = (float)G.maskB; out[3] = (float)G.maskA; return 4;
    case 0x846D: case 0x846E: *isInt = 0; out[0] = 1; out[1] = 64; return 2;   /* point/line size ranges */
    case 0x0B12: case 0x0B22: *isInt = 0; out[0] = 1; out[1] = 1; return 2;
    case 0x8B9A: out[0] = 0x1401; return 1;               /* IMPLEMENTATION_COLOR_READ_TYPE */
    case 0x8B9B: out[0] = GL_RGBA; return 1;
    }
    int e = gles_is_enabled(pname);
    switch (pname) {
    case GL_TEXTURE_2D: case GL_DEPTH_TEST: case GL_ALPHA_TEST: case GL_BLEND: case GL_CULL_FACE: case GL_SCISSOR_TEST:
    case GL_LIGHTING: case GL_FOG: case GL_COLOR_MATERIAL: case GL_NORMALIZE: case 0x8074: case 0x8075: case 0x8076: case 0x8078:
        out[0] = (float)e; return 1;
    }
    return 0;
}
const char *gles_get_string(unsigned name) {
    switch (name) {
    case 0x1F00: return "PocketPager";
    case 0x1F01: return "PocketPager software renderer";
    case 0x1F02: return "OpenGL ES-CM 1.1";
    case 0x1F03: return "GL_OES_draw_texture GL_OES_compressed_paletted_texture GL_AMD_compressed_ATC_texture GL_OES_byte_coordinates GL_OES_fixed_point "
                        "GL_OES_single_precision GL_OES_read_format GL_OES_matrix_get GL_OES_point_size_array";
    }
    return NULL;
}

/* ---------------- vertices ---------------- */
typedef struct V { float p[4], c[4], t[NUNITS][2], fog, cd; } V;
#define V_FLOATS ((int)(sizeof(V) / sizeof(float)))

void gles_pointer(int arr, int size, unsigned type, int stride, const void *data, size_t avail, size_t offset) {
    if (arr == GLES_ARR_TEX0) arr += G.clientActive;
    if (arr < 0 || arr >= GLES_ARR_COUNT) return;
    if (stride < 0) { seterr(GL_INVALID_VALUE); return; }
    Arr *a = &G.arr[arr];
    a->size = size; a->type = type; a->stride = stride;
    a->vbo = data ? 0 : G.arrayBuf;
    a->data = data; a->avail = data ? avail : 0; a->off = offset;
}
static int type_size(unsigned type) {
    switch (type) {
    case GL_BYTE: case GL_UNSIGNED_BYTE: return 1;
    case GL_SHORT: case GL_UNSIGNED_SHORT: return 2;
    case GL_FLOAT: case GL_FIXED: case GL_INT: case GL_UNSIGNED_INT: return 4;
    }
    return 0;
}
/* read element idx of an array into out[0..size-1]; 0 when it is out of range */
static int fetch(const Arr *a, int idx, float *out, int norm) {
    const uint8_t *base = a->data; size_t avail = a->avail;
    if (a->vbo) {
        const Buf *b = &G.buf[a->vbo];
        if (!b->p || a->off > b->n) return 0;
        base = b->p + a->off; avail = b->n - a->off;
    }
    int ts = type_size(a->type), n = a->size;
    if (!base || !ts || n < 1 || n > 4 || idx < 0) return 0;
    size_t st = a->stride ? (size_t)a->stride : (size_t)(ts * n), at = (size_t)idx * st;
    if (at + (size_t)(ts * n) > avail) return 0;
    const uint8_t *p = base + at;
    for (int i = 0; i < n; i++, p += ts) {
        switch (a->type) {
        case GL_BYTE: out[i] = norm ? (2.0f * (int8_t)p[0] + 1) / 255.0f : (float)(int8_t)p[0]; break;
        case GL_UNSIGNED_BYTE: out[i] = norm ? p[0] / 255.0f : (float)p[0]; break;
        case GL_SHORT: { int16_t v; memcpy(&v, p, 2); out[i] = norm ? (2.0f * v + 1) / 65535.0f : (float)v; break; }
        case GL_UNSIGNED_SHORT: { uint16_t v; memcpy(&v, p, 2); out[i] = norm ? v / 65535.0f : (float)v; break; }
        case GL_FIXED: { int32_t v; memcpy(&v, p, 4); out[i] = (float)v / 65536.0f; break; }
        default: memcpy(&out[i], p, 4); break;
        }
    }
    return n;
}

typedef struct Draw {
    const float *mv, *proj;
    float nm[9];
    int texOn[NUNITS], texId[NUNITS];     /* texture matrix not identity */
    const Tex *tex[NUNITS];
    int nlights;
} Draw;
static Draw D;

static void light_vertex(const float *eye, const float *nrm, const float *vc, float *out) {
    const float *ma = G.enColorMaterial ? vc : G.matAmb, *md = G.enColorMaterial ? vc : G.matDif;
    float n[3] = { D.nm[0] * nrm[0] + D.nm[1] * nrm[1] + D.nm[2] * nrm[2], D.nm[3] * nrm[0] + D.nm[4] * nrm[1] + D.nm[5] * nrm[2],
                   D.nm[6] * nrm[0] + D.nm[7] * nrm[1] + D.nm[8] * nrm[2] };
    if (G.enNormalize) {
        float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (l > 1e-12f) { n[0] /= l; n[1] /= l; n[2] /= l; }
    }
    float c[3];
    for (int i = 0; i < 3; i++) c[i] = G.matEmi[i] + G.sceneAmb[i] * ma[i];
    for (int k = 0; k < MAX_LIGHTS; k++) {
        const Light *l = &G.light[k];
        if (!l->on) continue;
        float L[3], att = 1;
        if (l->pos[3] == 0) { L[0] = l->pos[0]; L[1] = l->pos[1]; L[2] = l->pos[2]; }
        else {
            float iw = 1.0f / l->pos[3], ew = eye[3] != 0 ? 1.0f / eye[3] : 1;
            L[0] = l->pos[0] * iw - eye[0] * ew; L[1] = l->pos[1] * iw - eye[1] * ew; L[2] = l->pos[2] * iw - eye[2] * ew;
            float d = sqrtf(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
            float den = l->att[0] + l->att[1] * d + l->att[2] * d * d;
            att = den > 1e-12f ? 1.0f / den : 1;
        }
        float ll = sqrtf(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
        if (ll > 1e-12f) { L[0] /= ll; L[1] /= ll; L[2] /= ll; }
        if (l->cutoff < 180 && l->pos[3] != 0) {
            float dl = sqrtf(l->dir[0] * l->dir[0] + l->dir[1] * l->dir[1] + l->dir[2] * l->dir[2]);
            float sd = dl > 1e-12f ? -(L[0] * l->dir[0] + L[1] * l->dir[1] + L[2] * l->dir[2]) / dl : 0;
            if (sd < cosf(l->cutoff * 3.14159265358979f / 180.0f)) att = 0;
            else if (l->expo > 0) att *= powf(sd, l->expo);
        }
        if (att == 0) continue;
        float nl = n[0] * L[0] + n[1] * L[1] + n[2] * L[2];
        float dif = nl > 0 ? nl : 0, sp = 0;
        if (nl > 0 && G.shininess > 0 && (G.matSpec[0] > 0 || G.matSpec[1] > 0 || G.matSpec[2] > 0)) {
            float h[3] = { L[0], L[1], L[2] + 1 }, hl = sqrtf(h[0] * h[0] + h[1] * h[1] + h[2] * h[2]);
            float nh = hl > 1e-12f ? (n[0] * h[0] + n[1] * h[1] + n[2] * h[2]) / hl : 0;
            if (nh > 0) sp = powf(nh, G.shininess);
        }
        for (int i = 0; i < 3; i++) c[i] += att * (l->amb[i] * ma[i] + dif * l->dif[i] * md[i] + sp * l->spec[i] * G.matSpec[i]);
    }
    out[0] = clamp01(c[0]); out[1] = clamp01(c[1]); out[2] = clamp01(c[2]); out[3] = clamp01(md[3]);
}

static void make_vertex(int idx, V *v) {
    float pos[4] = { 0, 0, 0, 1 }, eye[4];
    fetch(&G.arr[GLES_ARR_VERTEX], idx, pos, 0);
    m_xform(D.mv, pos, eye);
    m_xform(D.proj, eye, v->p);
    float col[4] = { G.cur[0], G.cur[1], G.cur[2], G.cur[3] };
    if (G.arr[GLES_ARR_COLOR].on) { col[3] = 1; fetch(&G.arr[GLES_ARR_COLOR], idx, col, 1); }
    if (G.enLighting) {
        float n[3] = { G.curN[0], G.curN[1], G.curN[2] };
        if (G.arr[GLES_ARR_NORMAL].on) fetch(&G.arr[GLES_ARR_NORMAL], idx, n, 0);
        light_vertex(eye, n, col, v->c);
    } else { v->c[0] = clamp01(col[0]); v->c[1] = clamp01(col[1]); v->c[2] = clamp01(col[2]); v->c[3] = clamp01(col[3]); }
    for (int u = 0; u < NUNITS; u++) {
        if (!D.tex[u]) { v->t[u][0] = v->t[u][1] = 0; continue; }
        float tc[4] = { G.u[u].cur[0], G.u[u].cur[1], G.u[u].cur[2], G.u[u].cur[3] };
        if (G.arr[GLES_ARR_TEX0 + u].on) { tc[0] = tc[1] = tc[2] = 0; tc[3] = 1; fetch(&G.arr[GLES_ARR_TEX0 + u], idx, tc, 0); }
        if (D.texOn[u]) {
            float o[4];
            m_xform(G.texm[u].m[G.texm[u].n], tc, o);
            if (o[3] != 1 && o[3] != 0) { o[0] /= o[3]; o[1] /= o[3]; }
            tc[0] = o[0]; tc[1] = o[1];
        }
        v->t[u][0] = tc[0]; v->t[u][1] = tc[1];
    }
    v->fog = 1;
    if (G.enFog) {
        float z = fabsf(eye[2]), f;
        if (G.fogMode == GL_LINEAR) f = G.fogEnd != G.fogStart ? (G.fogEnd - z) / (G.fogEnd - G.fogStart) : 1;
        else if (G.fogMode == GL_EXP2) f = expf(-(G.fogDensity * z) * (G.fogDensity * z));
        else f = expf(-G.fogDensity * z);
        v->fog = clamp01(f);
    }
    v->cd = G.enClip0 ? G.clip0[0] * eye[0] + G.clip0[1] * eye[1] + G.clip0[2] * eye[2] + G.clip0[3] * eye[3] : 1;
}

/* ---------------- fragments ---------------- */
static inline int ifloor(float x) { int i = (int)x; return x < (float)i ? i - 1 : i; }
static inline int wrap(int x, int n, unsigned mode) {
    if (mode == GL_REPEAT) { if (!(n & (n - 1))) return x & (n - 1); x %= n; return x < 0 ? x + n : x; }
    return x < 0 ? 0 : x >= n ? n - 1 : x;
}
static void sample(const Tex *t, float s, float tt, float *o) {
    if (t->magF == GL_LINEAR) {
        float u = s * (float)t->w - 0.5f, v = tt * (float)t->h - 0.5f;
        int x0 = ifloor(u), y0 = ifloor(v);
        float fx = u - (float)x0, fy = v - (float)y0;
        int xa = wrap(x0, t->w, t->wrapS), xb = wrap(x0 + 1, t->w, t->wrapS), ya = wrap(y0, t->h, t->wrapT), yb = wrap(y0 + 1, t->h, t->wrapT);
        uint32_t c00 = t->px[(size_t)ya * (size_t)t->w + xa], c10 = t->px[(size_t)ya * (size_t)t->w + xb];
        uint32_t c01 = t->px[(size_t)yb * (size_t)t->w + xa], c11 = t->px[(size_t)yb * (size_t)t->w + xb];
        float w00 = (1 - fx) * (1 - fy), w10 = fx * (1 - fy), w01 = (1 - fx) * fy, w11 = fx * fy;
        o[0] = (float)((c00 >> 16) & 255) * w00 + (float)((c10 >> 16) & 255) * w10 + (float)((c01 >> 16) & 255) * w01 + (float)((c11 >> 16) & 255) * w11;
        o[1] = (float)((c00 >> 8) & 255) * w00 + (float)((c10 >> 8) & 255) * w10 + (float)((c01 >> 8) & 255) * w01 + (float)((c11 >> 8) & 255) * w11;
        o[2] = (float)(c00 & 255) * w00 + (float)(c10 & 255) * w10 + (float)(c01 & 255) * w01 + (float)(c11 & 255) * w11;
        o[3] = (float)(c00 >> 24) * w00 + (float)(c10 >> 24) * w10 + (float)(c01 >> 24) * w01 + (float)(c11 >> 24) * w11;
        return;
    }
    int x = wrap(ifloor(s * (float)t->w), t->w, t->wrapS), y = wrap(ifloor(tt * (float)t->h), t->h, t->wrapT);
    uint32_t c = t->px[(size_t)y * (size_t)t->w + x];
    o[0] = (float)((c >> 16) & 255); o[1] = (float)((c >> 8) & 255); o[2] = (float)(c & 255); o[3] = (float)(c >> 24);
}
/* the same sample as packed ARGB, for the fast path */
static inline uint32_t sample_u32(const Tex *t, float s, float tt) {
    if (t->magF == GL_LINEAR) {
        float u = s * (float)t->w - 0.5f, v = tt * (float)t->h - 0.5f;
        int x0 = ifloor(u), y0 = ifloor(v);
        unsigned fx = (unsigned)((u - (float)x0) * 256.0f), fy = (unsigned)((v - (float)y0) * 256.0f);
        int xa = wrap(x0, t->w, t->wrapS), xb = wrap(x0 + 1, t->w, t->wrapS), ya = wrap(y0, t->h, t->wrapT), yb = wrap(y0 + 1, t->h, t->wrapT);
        uint32_t c00 = t->px[(size_t)ya * (size_t)t->w + xa], c10 = t->px[(size_t)ya * (size_t)t->w + xb];
        uint32_t c01 = t->px[(size_t)yb * (size_t)t->w + xa], c11 = t->px[(size_t)yb * (size_t)t->w + xb];
        if (c00 == c10 && c00 == c01 && c00 == c11) return c00;
        unsigned w11 = fx * fy >> 8, w10 = fx - w11, w01 = fy - w11, w00 = 256 - fx - fy + w11;
        uint32_t rb = ((c00 & 0xff00ff) * w00 + (c10 & 0xff00ff) * w10 + (c01 & 0xff00ff) * w01 + (c11 & 0xff00ff) * w11) >> 8;
        uint32_t ag = ((c00 >> 8) & 0xff00ff) * w00 + ((c10 >> 8) & 0xff00ff) * w10 + ((c01 >> 8) & 0xff00ff) * w01 + ((c11 >> 8) & 0xff00ff) * w11;
        return (rb & 0xff00ff) | (ag & 0xff00ff00u);
    }
    int x = wrap(ifloor(s * (float)t->w), t->w, t->wrapS), y = wrap(ifloor(tt * (float)t->h), t->h, t->wrapT);
    return t->px[(size_t)y * (size_t)t->w + x];
}
/* one combiner argument, 0..255 */
static void comb_arg(const Unit *u, unsigned src, unsigned op, const float *tex, const float *prev, const float *prim, float *o, int alphaOnly) {
    float k[4] = { u->envColor[0] * 255, u->envColor[1] * 255, u->envColor[2] * 255, u->envColor[3] * 255 };
    const float *s = src == GL_CONSTANT ? k : src == GL_PRIMARY_COLOR ? prim : src == GL_PREVIOUS ? prev : tex;
    if (alphaOnly) { o[3] = op == GL_ONE_MINUS_SRC_ALPHA ? 255 - s[3] : s[3]; return; }
    switch (op) {
    case GL_ONE_MINUS_SRC_COLOR: o[0] = 255 - s[0]; o[1] = 255 - s[1]; o[2] = 255 - s[2]; break;
    case GL_SRC_ALPHA: o[0] = o[1] = o[2] = s[3]; break;
    case GL_ONE_MINUS_SRC_ALPHA: o[0] = o[1] = o[2] = 255 - s[3]; break;
    default: o[0] = s[0]; o[1] = s[1]; o[2] = s[2]; break;
    }
}
static float comb_fn(unsigned fn, float a, float b, float c) {
    switch (fn) {
    case GL_REPLACE: return a;
    case GL_ADD: return a + b;
    case GL_ADD_SIGNED: return a + b - 127.5f;
    case GL_SUBTRACT: return a - b;
    case GL_INTERPOLATE: return (a * c + b * (255 - c)) / 255.0f;
    default: return a * b / 255.0f;          /* MODULATE */
    }
}
/* texture environment: c is the incoming colour and receives the result */
static void tex_env(const Unit *u, const Tex *t, const float *tx, const float *prim, float *c) {
    int hasRgb = t->fmt != GL_ALPHA, hasA = t->fmt != GL_RGB && t->fmt != GL_LUMINANCE;
    const float I = 1.0f / 255.0f;
    switch (u->mode) {
    case GL_REPLACE:
        if (hasRgb) { c[0] = tx[0]; c[1] = tx[1]; c[2] = tx[2]; }
        if (hasA) c[3] = tx[3];
        break;
    case GL_DECAL:
        if (t->fmt == GL_RGBA) { float a = tx[3] * I; c[0] += (tx[0] - c[0]) * a; c[1] += (tx[1] - c[1]) * a; c[2] += (tx[2] - c[2]) * a; }
        else if (hasRgb) { c[0] = tx[0]; c[1] = tx[1]; c[2] = tx[2]; }
        break;
    case GL_BLEND_ENV:
        if (hasRgb) for (int i = 0; i < 3; i++) c[i] = c[i] * (255 - tx[i]) * I + u->envColor[i] * tx[i];
        if (hasA) c[3] = c[3] * tx[3] * I;
        break;
    case GL_ADD:
        if (hasRgb) { c[0] += tx[0]; c[1] += tx[1]; c[2] += tx[2]; }
        if (hasA) c[3] = c[3] * tx[3] * I;
        break;
    case GL_COMBINE: {
        float tex[4] = { hasRgb ? tx[0] : 0, hasRgb ? tx[1] : 0, hasRgb ? tx[2] : 0, hasA ? tx[3] : 255 };
        float a[3][4], r[4];
        for (int i = 0; i < 3; i++) { comb_arg(u, u->srcRgb[i], u->opRgb[i], tex, c, prim, a[i], 0); comb_arg(u, u->srcA[i], u->opA[i], tex, c, prim, a[i], 1); }
        if (u->combRgb == GL_DOT3_RGB || u->combRgb == GL_DOT3_RGBA) {
            float d = 4 * ((a[0][0] * I - 0.5f) * (a[1][0] * I - 0.5f) + (a[0][1] * I - 0.5f) * (a[1][1] * I - 0.5f) + (a[0][2] * I - 0.5f) * (a[1][2] * I - 0.5f)) * 255;
            r[0] = r[1] = r[2] = d;
        } else for (int i = 0; i < 3; i++) r[i] = comb_fn(u->combRgb, a[0][i], a[1][i], a[2][i]);
        r[3] = u->combRgb == GL_DOT3_RGBA ? r[0] : comb_fn(u->combA, a[0][3], a[1][3], a[2][3]) * u->scaleA;
        c[0] = r[0] * u->scaleRgb; c[1] = r[1] * u->scaleRgb; c[2] = r[2] * u->scaleRgb; c[3] = r[3];
        break;
    }
    default:                                 /* MODULATE */
        if (hasRgb) { c[0] *= tx[0] * I; c[1] *= tx[1] * I; c[2] *= tx[2] * I; }
        if (hasA) c[3] *= tx[3] * I;
        break;
    }
}
static inline int cmp(unsigned f, float a, float b) {
    switch (f) {
    case GL_LESS: return a < b;
    case GL_LEQUAL: return a <= b;
    case GL_EQUAL: return a == b;
    case GL_GREATER: return a > b;
    case GL_GEQUAL: return a >= b;
    case GL_NOTEQUAL: return a != b;
    case GL_ALWAYS: return 1;
    }
    return 0;
}
static void blend_factor(unsigned f, const float *s, const float *d, float *o) {
    const float I = 1.0f / 255.0f;
    switch (f) {
    case GL_ZERO: o[0] = o[1] = o[2] = o[3] = 0; break;
    case GL_SRC_COLOR: for (int i = 0; i < 4; i++) o[i] = s[i] * I; break;
    case GL_ONE_MINUS_SRC_COLOR: for (int i = 0; i < 4; i++) o[i] = 1 - s[i] * I; break;
    case GL_DST_COLOR: for (int i = 0; i < 4; i++) o[i] = d[i] * I; break;
    case GL_ONE_MINUS_DST_COLOR: for (int i = 0; i < 4; i++) o[i] = 1 - d[i] * I; break;
    case GL_SRC_ALPHA: o[0] = o[1] = o[2] = o[3] = s[3] * I; break;
    case GL_ONE_MINUS_SRC_ALPHA: o[0] = o[1] = o[2] = o[3] = 1 - s[3] * I; break;
    case GL_DST_ALPHA: o[0] = o[1] = o[2] = o[3] = d[3] * I; break;
    case GL_ONE_MINUS_DST_ALPHA: o[0] = o[1] = o[2] = o[3] = 1 - d[3] * I; break;
    case GL_SRC_ALPHA_SATURATE: { float m = s[3] * I, n = 1 - d[3] * I; o[0] = o[1] = o[2] = m < n ? m : n; o[3] = 1; break; }
    default: o[0] = o[1] = o[2] = o[3] = 1; break;
    }
}
static inline uint32_t pack(const float *c) {
    int r = (int)(c[0] + 0.5f), g = (int)(c[1] + 0.5f), b = (int)(c[2] + 0.5f), a = (int)(c[3] + 0.5f);
    r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b; a = a < 0 ? 0 : a > 255 ? 255 : a;
    return (uint32_t)a << 24 | (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b;
}

/* interpolated quantities: depth, 1/w, then colour, texture coordinates and fog, each divided by w */
enum { A_Z, A_IW, A_R, A_G, A_B, A_A, A_S0, A_T0, A_S1, A_T1, A_FOG, NA };

static void raster(const V *v0, const V *v1, const V *v2, int cullable) {
    float sx[3], sy[3], at[3][NA];
    const V *vs[3] = { v0, v1, v2 };
    for (int i = 0; i < 3; i++) {
        const V *v = vs[i];
        float iw = 1.0f / v->p[3];
        sx[i] = (float)G.vx + (v->p[0] * iw * 0.5f + 0.5f) * (float)G.vw;
        sy[i] = (float)G.H - ((float)G.vy + (v->p[1] * iw * 0.5f + 0.5f) * (float)G.vh);
        at[i][A_Z] = G.zn + (v->p[2] * iw * 0.5f + 0.5f) * (G.zf - G.zn);
        at[i][A_IW] = iw;
        for (int k = 0; k < 4; k++) at[i][A_R + k] = v->c[k] * 255.0f * iw;
        at[i][A_S0] = v->t[0][0] * iw; at[i][A_T0] = v->t[0][1] * iw;
        at[i][A_S1] = v->t[1][0] * iw; at[i][A_T1] = v->t[1][1] * iw;
        at[i][A_FOG] = v->fog * iw;
    }
    float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sy[1] - sy[0]) * (sx[2] - sx[0]);
    if (area == 0 || area != area) return;
    if (cullable && G.enCull) {
        int front = (area < 0) == (G.frontFace == GL_CCW);     /* rows run downwards, so the sign is flipped */
        if (G.cullMode == GL_FRONT_AND_BACK || (G.cullMode == GL_FRONT && front) || (G.cullMode == GL_BACK && !front)) return;
    }
    int a = 0, b = 1, c = 2;
    if (area < 0) { b = 2; c = 1; area = -area; }
    float fx0 = sx[a] < sx[b] ? sx[a] : sx[b], fx1 = sx[a] > sx[b] ? sx[a] : sx[b];
    float fy0 = sy[a] < sy[b] ? sy[a] : sy[b], fy1 = sy[a] > sy[b] ? sy[a] : sy[b];
    if (sx[c] < fx0) fx0 = sx[c];
    if (sx[c] > fx1) fx1 = sx[c];
    if (sy[c] < fy0) fy0 = sy[c];
    if (sy[c] > fy1) fy1 = sy[c];
    int bx0, by0, bx1, by1;
    scissor_box(&bx0, &by0, &bx1, &by1);
    if (fx0 > (float)bx1 || fy0 > (float)by1 || fx1 < (float)bx0 || fy1 < (float)by0) return;
    int x0 = ifloor(fx0), x1 = ifloor(fx1) + 1, y0 = ifloor(fy0), y1 = ifloor(fy1) + 1;
    if (x0 < bx0) x0 = bx0;
    if (y0 < by0) y0 = by0;
    if (x1 > bx1) x1 = bx1;
    if (y1 > by1) y1 = by1;
    if (x0 >= x1 || y0 >= y1) return;

    float ia = 1.0f / area, dx[NA], dy[NA];
    for (int k = 0; k < NA; k++) {
        float f0 = at[a][k], d1 = at[b][k] - f0, d2 = at[c][k] - f0;
        dx[k] = (d1 * (sy[c] - sy[a]) - d2 * (sy[b] - sy[a])) * ia;
        dy[k] = (d2 * (sx[b] - sx[a]) - d1 * (sx[c] - sx[a])) * ia;
    }
    /* edge functions, positive inside; an edge owns the pixels exactly on it if it is a top or left edge */
    const int ea[3] = { b, c, a }, eb[3] = { c, a, b };
    float ex[3], ey[3], e0[3]; int tl[3];
    float px = (float)x0 + 0.5f, py = (float)y0 + 0.5f;
    for (int i = 0; i < 3; i++) {
        float ddx = sx[eb[i]] - sx[ea[i]], ddy = sy[eb[i]] - sy[ea[i]];
        ex[i] = -ddy; ey[i] = ddx;
        e0[i] = ddx * (py - sy[ea[i]]) - ddy * (px - sx[ea[i]]);
        tl[i] = ddy < 0 || (ddy == 0 && ddx > 0);
    }
    int persp = !(at[0][A_IW] == at[1][A_IW] && at[1][A_IW] == at[2][A_IW]);
    float wconst = 1.0f / at[0][A_IW];
    float zoff = 0;
    if (G.enOffset) {
        float m = fabsf(dx[A_Z]) > fabsf(dy[A_Z]) ? fabsf(dx[A_Z]) : fabsf(dy[A_Z]);
        zoff = G.offFactor * m + G.offUnits * (1.0f / 16777216.0f);
    }
    const Tex *t0 = D.tex[0], *t1 = D.tex[1];
    int depthTest = G.enDepth && G.depth, depthWrite = depthTest && G.depthMask;
    int colorWrite = G.maskR || G.maskG || G.maskB || G.maskA;
    uint32_t keep = (G.maskA ? 0 : 0xff000000u) | (G.maskR ? 0 : 0xff0000u) | (G.maskG ? 0 : 0xff00u) | (G.maskB ? 0 : 0xffu);
    float fogc[3] = { G.fogColor[0] * 255, G.fogColor[1] * 255, G.fogColor[2] * 255 };
    float aref = G.alphaRef * 255.0f;
    /* the common case gets an integer path: at most one texture that modulates
     * or replaces, no fog, and either no blending or one of the two usual
     * "over" blends */
    int blendOver = G.enBlend && G.blendS == GL_SRC_ALPHA && G.blendD == GL_ONE_MINUS_SRC_ALPHA;
    int blendPre = G.enBlend && G.blendS == GL_ONE && G.blendD == GL_ONE_MINUS_SRC_ALPHA;
    int fast = !G.enFog && !t1 && !keep && colorWrite && (!t0 || G.u[0].mode == GL_MODULATE || G.u[0].mode == GL_REPLACE)
            && (!G.enBlend || blendOver || blendPre);
    int texRgb = t0 && t0->fmt != GL_ALPHA, texA = t0 && t0->fmt != GL_RGB && t0->fmt != GL_LUMINANCE;
    int replace = t0 && G.u[0].mode == GL_REPLACE;
    int flatCol = dx[A_R] == 0 && dy[A_R] == 0 && dx[A_G] == 0 && dy[A_G] == 0 && dx[A_B] == 0 && dy[A_B] == 0 && dx[A_A] == 0 && dy[A_A] == 0 && !persp;
    unsigned fc[4] = { 255, 255, 255, 255 };
    if (flatCol) for (int k = 0; k < 4; k++) { float c = at[a][A_R + k] * wconst; fc[k] = c <= 0 ? 0 : c >= 255 ? 255 : (unsigned)(c + 0.5f); }
    int white = flatCol && fc[0] == 255 && fc[1] == 255 && fc[2] == 255 && fc[3] == 255;
    unsigned iaref = (unsigned)(aref + 0.5f);

    for (int y = y0; y < y1; y++) {
        float e[3] = { e0[0] + ey[0] * (float)(y - y0), e0[1] + ey[1] * (float)(y - y0), e0[2] + ey[2] * (float)(y - y0) };
        int x = x0;
        for (; x < x1; x++, e[0] += ex[0], e[1] += ex[1], e[2] += ex[2])
            if ((e[0] > 0 || (e[0] == 0 && tl[0])) && (e[1] > 0 || (e[1] == 0 && tl[1])) && (e[2] > 0 || (e[2] == 0 && tl[2]))) break;
        if (x >= x1) continue;
        float fxp = (float)x + 0.5f - sx[a], fyp = (float)y + 0.5f - sy[a], v[NA];
        for (int k = 0; k < NA; k++) v[k] = at[a][k] + dx[k] * fxp + dy[k] * fyp;
        uint32_t *crow = G.color + (size_t)y * (size_t)G.W;
        float *drow = G.depth ? G.depth + (size_t)y * (size_t)G.W : NULL;
        for (; x < x1; x++, e[0] += ex[0], e[1] += ex[1], e[2] += ex[2]) {
            if (!((e[0] > 0 || (e[0] == 0 && tl[0])) && (e[1] > 0 || (e[1] == 0 && tl[1])) && (e[2] > 0 || (e[2] == 0 && tl[2])))) break;
            float z = v[A_Z] + zoff;
            if (fast) {
                if (!depthTest || cmp(G.depthFunc, z, drow[x])) {
                    float w = persp ? 1.0f / v[A_IW] : wconst;
                    unsigned cr = fc[0], cg = fc[1], cb = fc[2], ca = fc[3];
                    if (!flatCol) {
                        float f;
                        f = v[A_R] * w; cr = f <= 0 ? 0 : f >= 255 ? 255 : (unsigned)f;
                        f = v[A_G] * w; cg = f <= 0 ? 0 : f >= 255 ? 255 : (unsigned)f;
                        f = v[A_B] * w; cb = f <= 0 ? 0 : f >= 255 ? 255 : (unsigned)f;
                        f = v[A_A] * w; ca = f <= 0 ? 0 : f >= 255 ? 255 : (unsigned)f;
                    }
                    if (t0) {
                        uint32_t tc = sample_u32(t0, v[A_S0] * w, v[A_T0] * w);
                        unsigned tr = (tc >> 16) & 255, tg = (tc >> 8) & 255, tb = tc & 255, ta = tc >> 24;
                        if (replace || white) { if (texRgb) { cr = tr; cg = tg; cb = tb; } if (texA) ca = ta; }
                        else {
                            if (texRgb) { cr = (cr * tr + 127) / 255; cg = (cg * tg + 127) / 255; cb = (cb * tb + 127) / 255; }
                            if (texA) ca = (ca * ta + 127) / 255;
                        }
                    }
                    if (!G.enAlpha || cmp(G.alphaFunc, (float)ca, (float)iaref)) {
                        if (!G.enBlend || (ca == 255 && blendOver)) crow[x] = (uint32_t)ca << 24 | cr << 16 | cg << 8 | cb;
                        else if (ca || blendPre) {
                            uint32_t dc = crow[x];
                            unsigned ia = 255 - ca, dr = (dc >> 16) & 255, dg = (dc >> 8) & 255, db = dc & 255, da = dc >> 24;
                            if (blendOver) { cr = (cr * ca + dr * ia + 127) / 255; cg = (cg * ca + dg * ia + 127) / 255; cb = (cb * ca + db * ia + 127) / 255; ca = (ca * ca + da * ia + 127) / 255; }
                            else {
                                cr += (dr * ia + 127) / 255; cg += (dg * ia + 127) / 255; cb += (db * ia + 127) / 255; ca += (da * ia + 127) / 255;
                                if (cr > 255) cr = 255;
                                if (cg > 255) cg = 255;
                                if (cb > 255) cb = 255;
                                if (ca > 255) ca = 255;
                            }
                            crow[x] = (uint32_t)ca << 24 | cr << 16 | cg << 8 | cb;
                        }
                        if (depthWrite) drow[x] = z;
                    }
                }
            } else
            if (!depthTest || cmp(G.depthFunc, z, drow[x])) {
                float w = persp ? 1.0f / v[A_IW] : wconst;
                float col[4] = { v[A_R] * w, v[A_G] * w, v[A_B] * w, v[A_A] * w }, prim[4], tx[4];
                if (t0 || t1) memcpy(prim, col, sizeof col);
                if (t0) { sample(t0, v[A_S0] * w, v[A_T0] * w, tx); tex_env(&G.u[0], t0, tx, prim, col); }
                if (t1) { sample(t1, v[A_S1] * w, v[A_T1] * w, tx); tex_env(&G.u[1], t1, tx, prim, col); }
                if (G.enFog) { float f = v[A_FOG] * w; col[0] = fogc[0] + (col[0] - fogc[0]) * f; col[1] = fogc[1] + (col[1] - fogc[1]) * f; col[2] = fogc[2] + (col[2] - fogc[2]) * f; }
                if (col[3] > 255) col[3] = 255; else if (col[3] < 0) col[3] = 0;
                if (!G.enAlpha || cmp(G.alphaFunc, col[3], aref)) {
                    if (colorWrite) {
                        if (G.enBlend) {
                            uint32_t dc = crow[x];
                            float d[4] = { (float)((dc >> 16) & 255), (float)((dc >> 8) & 255), (float)(dc & 255), (float)(dc >> 24) };
                            if (G.blendS == GL_SRC_ALPHA && G.blendD == GL_ONE_MINUS_SRC_ALPHA) {
                                float al = col[3] * (1.0f / 255.0f);
                                for (int k = 0; k < 4; k++) col[k] = d[k] + (col[k] - d[k]) * al;
                            } else {
                                float sf[4], df[4];
                                for (int k = 0; k < 3; k++) col[k] = col[k] < 0 ? 0 : col[k] > 255 ? 255 : col[k];
                                blend_factor(G.blendS, col, d, sf); blend_factor(G.blendD, col, d, df);
                                for (int k = 0; k < 4; k++) col[k] = col[k] * sf[k] + d[k] * df[k];
                            }
                        }
                        uint32_t out = pack(col);
                        crow[x] = keep ? (crow[x] & keep) | (out & ~keep) : out;
                    }
                    if (depthWrite) drow[x] = z;
                }
            }
            for (int k = 0; k < NA; k++) v[k] += dx[k];
        }
    }
}

/* clip a polygon against one plane; d[] holds each vertex's signed distance */
static int clip_plane(V *in, int n, V *out, int plane) {
    int m = 0;
    float dist[16];
    for (int i = 0; i < n; i++) {
        const float *p = in[i].p;
        dist[i] = plane == 0 ? p[3] + p[0] : plane == 1 ? p[3] - p[0] : plane == 2 ? p[3] + p[1] : plane == 3 ? p[3] - p[1]
                : plane == 4 ? p[3] + p[2] : plane == 5 ? p[3] - p[2] : in[i].cd;
    }
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        float da = dist[i], db = dist[j];
        if (da >= 0) out[m++] = in[i];
        if ((da >= 0) != (db >= 0)) {
            float tt = da / (da - db);
            const float *fa = (const float *)&in[i], *fb = (const float *)&in[j];
            float *fo = (float *)&out[m++];
            for (int k = 0; k < V_FLOATS; k++) fo[k] = fa[k] + (fb[k] - fa[k]) * tt;
        }
        if (m > 14) break;
    }
    return m;
}
static void triangle(const V *a, const V *b, const V *c, int cullable) {
    if (!G.color || G.vw <= 0 || G.vh <= 0) return;
    V poly[16], tmp[16];
    poly[0] = *a; poly[1] = *b; poly[2] = *c;
    if (G.shade == GL_FLAT) { memcpy(poly[0].c, c->c, sizeof c->c); memcpy(poly[1].c, c->c, sizeof c->c); }
    int n = 3, inside = 1;
    for (int i = 0; i < 3; i++) {
        const float *p = poly[i].p; float w = p[3];
        if (!(w > 0 && p[0] >= -w && p[0] <= w && p[1] >= -w && p[1] <= w && p[2] >= -w && p[2] <= w && poly[i].cd >= 0)) inside = 0;
    }
    if (!inside) {
        V *src = poly, *dst = tmp;
        for (int pl = 0; pl < 7 && n >= 3; pl++) {
            if (pl == 6 && !G.enClip0) break;
            n = clip_plane(src, n, dst, pl);
            V *sw = src; src = dst; dst = sw;
        }
        if (n < 3) return;
        if (src != poly) memcpy(poly, src, (size_t)n * sizeof(V));
        for (int i = 0; i < n; i++) if (!(poly[i].p[3] > 1e-12f)) return;
    }
    for (int i = 1; i + 1 < n; i++) raster(&poly[0], &poly[i], &poly[i + 1], cullable);
}
/* a line or a point becomes a small quad around it, built in clip space */
static void thick(const V *a, const V *b, float size) {
    if (!(a->p[3] > 1e-6f) || !(b->p[3] > 1e-6f) || G.vw <= 0 || G.vh <= 0) return;
    float ax = a->p[0] / a->p[3] * (float)G.vw, ay = a->p[1] / a->p[3] * (float)G.vh;
    float bx = b->p[0] / b->p[3] * (float)G.vw, by = b->p[1] / b->p[3] * (float)G.vh;
    float dx = bx - ax, dy = by - ay, l = sqrtf(dx * dx + dy * dy), nx, ny, tx = 0, ty = 0;
    if (l < 1e-6f) { nx = 0; ny = size; tx = size; }                   /* a point: a square */
    else { nx = -dy / l * size; ny = dx / l * size; }
    V q[4] = { *a, *a, *b, *b };
    float ox = nx / (float)G.vw, oy = ny / (float)G.vh, px = tx / (float)G.vw, py = ty / (float)G.vh;
    q[0].p[0] += (ox - px) * a->p[3]; q[0].p[1] += (oy - py) * a->p[3];
    q[1].p[0] -= (ox + px) * a->p[3]; q[1].p[1] -= (oy + py) * a->p[3];
    q[2].p[0] -= (ox - px) * b->p[3]; q[2].p[1] -= (oy - py) * b->p[3];
    q[3].p[0] += (ox + px) * b->p[3]; q[3].p[1] += (oy + py) * b->p[3];
    triangle(&q[0], &q[1], &q[2], 0);
    triangle(&q[0], &q[2], &q[3], 0);
}

/* ---------------- drawing ---------------- */
static V *g_vbuf; static int g_vcap;
static int draw_begin(void) {
    if (!G.color || !G.arr[GLES_ARR_VERTEX].on) return 0;
    D.mv = G.mv.m[G.mv.n]; D.proj = G.proj.m[G.proj.n];
    m_normal(D.mv, D.nm);
    for (int u = 0; u < NUNITS; u++) {
        const Tex *t = &G.tex[G.u[u].bound];
        D.tex[u] = G.u[u].on && t->px && t->w > 0 && t->h > 0 ? t : NULL;
        D.texOn[u] = !m_is_identity(G.texm[u].m[G.texm[u].n]);
    }
    return 1;
}
static V *vbuf(int n) {
    if (n > g_vcap) {
        V *nb = realloc(g_vbuf, (size_t)n * sizeof(V));
        if (!nb) return NULL;
        g_vbuf = nb; g_vcap = n;
    }
    return g_vbuf;
}
static void assemble(unsigned mode, int count, const V *v, const uint8_t *idx, int isz, int base) {
#define VX(i) (&v[(idx ? (isz == 1 ? idx[i] : isz == 2 ? (int)(idx[(i) * 2] | idx[(i) * 2 + 1] << 8) : (int)(idx[(i) * 4] | idx[(i) * 4 + 1] << 8 | idx[(i) * 4 + 2] << 16 | (unsigned)idx[(i) * 4 + 3] << 24)) : (i)) - base])
    switch (mode) {
    case GL_TRIANGLES: for (int i = 0; i + 2 < count; i += 3) triangle(VX(i), VX(i + 1), VX(i + 2), 1); break;
    case GL_TRIANGLE_STRIP:
        for (int i = 0; i + 2 < count; i++) { if (i & 1) triangle(VX(i + 1), VX(i), VX(i + 2), 1); else triangle(VX(i), VX(i + 1), VX(i + 2), 1); }
        break;
    case GL_TRIANGLE_FAN: for (int i = 1; i + 1 < count; i++) triangle(VX(0), VX(i), VX(i + 1), 1); break;
    case GL_LINES: for (int i = 0; i + 1 < count; i += 2) thick(VX(i), VX(i + 1), G.lineWidth); break;
    case GL_LINE_STRIP: for (int i = 0; i + 1 < count; i++) thick(VX(i), VX(i + 1), G.lineWidth); break;
    case GL_LINE_LOOP:
        for (int i = 0; i + 1 < count; i++) thick(VX(i), VX(i + 1), G.lineWidth);
        if (count > 2) thick(VX(count - 1), VX(0), G.lineWidth);
        break;
    case GL_POINTS: for (int i = 0; i < count; i++) thick(VX(i), VX(i), G.pointSize); break;
    default: seterr(GL_INVALID_ENUM);
    }
#undef VX
}
/* debugging: GLES1_LOG=n logs the first n draw calls, GLES1_DUMP=dir saves each texture once */
static void draw_log(const char *what, unsigned mode, int count) {
    static int left = -1;
    if (left < 0) { const char *e = getenv("GLES1_LOG"); left = e ? atoi(e) : 0; }
    if (left <= 0) return;
    left--;
    const Arr *va = &G.arr[GLES_ARR_VERTEX], *ta = &G.arr[GLES_ARR_TEX0];
    fprintf(stderr, "gles: %s mode %u count %d | vtx on %d size %d type %x stride %d vbo %u | tex0 on %d bound %u (%dx%d fmt %x) env %x arr %d type %x | col %.2f %.2f %.2f %.2f arr %d | blend %d %x/%x depth %d alpha %d light %d | vp %d,%d %dx%d\n",
            what, mode, count, va->on, va->size, va->type, va->stride, va->vbo, G.u[0].on, G.u[0].bound, G.tex[G.u[0].bound].w, G.tex[G.u[0].bound].h,
            G.tex[G.u[0].bound].fmt, G.u[0].mode, ta->on, ta->type, G.cur[0], G.cur[1], G.cur[2], G.cur[3], G.arr[GLES_ARR_COLOR].on,
            G.enBlend, G.blendS, G.blendD, G.enDepth, G.enAlpha, G.enLighting, G.vx, G.vy, G.vw, G.vh);
    if (getenv("GLES1_VERT")) {
        const float *tm = G.texm[0].m[G.texm[0].n], *mv = G.mv.m[G.mv.n];
        fprintf(stderr, "   texm %g %g %g %g | mv %g %g %g %g |", tm[0], tm[5], tm[12], tm[13], mv[0], mv[5], mv[12], mv[13]);
        for (int i = 0; i < (count > 6 ? 16 : 4); i++) { float p[4] = { 0 }, tc[4] = { 0 }; fetch(va, i, p, 0); fetch(ta, i, tc, 0); fprintf(stderr, " v(%g,%g) t(%g,%g)", p[0], p[1], tc[0], tc[1]); }
        const float *pm = G.proj.m[G.proj.n];
        fprintf(stderr, " MV[");
        for (int i = 0; i < 16; i++) fprintf(stderr, "%g ", mv[i]);
        fprintf(stderr, "] P[");
        for (int i = 0; i < 16; i++) fprintf(stderr, "%g ", pm[i]);
        fprintf(stderr, "] sc %d %d,%d %dx%d", G.enScissor, G.sx, G.sy, G.sw, G.sh);
        fprintf(stderr, " wrap %x/%x filt %x\n", G.tex[G.u[0].bound].wrapS, G.tex[G.u[0].bound].wrapT, G.tex[G.u[0].bound].magF);
    }
    const char *dir = getenv("GLES1_DUMP");
    static uint32_t seen[MAX_TEX];
    unsigned id = G.u[0].bound;
    uint32_t sum = 1;
    if (dir && id < MAX_TEX && G.tex[id].px) for (size_t i = 0, n = (size_t)G.tex[id].w * (size_t)G.tex[id].h; i < n; i += 7) sum = sum * 31 + G.tex[id].px[i];
    if (dir && id < MAX_TEX && seen[id] != sum && G.tex[id].px) {
        char fn[512]; snprintf(fn, sizeof fn, "%s/tex%u_%08x.ppm", dir, id, sum);
        FILE *f = fopen(fn, "wb");
        if (f) {
            const Tex *t = &G.tex[id];
            fprintf(f, "P6 %d %d 255\n", t->w * 2, t->h);
            for (int y = 0; y < t->h; y++) {
                for (int x = 0; x < t->w; x++) { uint32_t c = t->px[(size_t)y * (size_t)t->w + x]; fputc((int)(c >> 16) & 255, f); fputc((int)(c >> 8) & 255, f); fputc((int)c & 255, f); }
                for (int x = 0; x < t->w; x++) { int al = (int)(t->px[(size_t)y * (size_t)t->w + x] >> 24); fputc(al, f); fputc(al, f); fputc(al, f); }
            }
            fclose(f);
        }
        seen[id] = sum;
    }
}
void gles_draw_arrays(unsigned mode, int first, int count) {
    draw_log("arrays", mode, count);
    if (count < 0 || first < 0) { seterr(GL_INVALID_VALUE); return; }
    if (count > (1 << 20)) count = 1 << 20;
    if (!count || !draw_begin()) return;
    V *v = vbuf(count);
    if (!v) return;
    for (int i = 0; i < count; i++) make_vertex(first + i, &v[i]);
    assemble(mode, count, v, NULL, 0, 0);
}
void gles_draw_elements(unsigned mode, int count, unsigned type, const void *idx, size_t avail, size_t offset) {
    draw_log("elements", mode, count);
    if (count < 0) { seterr(GL_INVALID_VALUE); return; }
    int isz = type == GL_UNSIGNED_BYTE ? 1 : type == GL_UNSIGNED_SHORT ? 2 : type == GL_UNSIGNED_INT ? 4 : 0;
    if (!isz) { seterr(GL_INVALID_ENUM); return; }
    const uint8_t *ix = idx;
    if (!ix) {
        const Buf *b = G.elemBuf ? &G.buf[G.elemBuf] : NULL;
        if (!b || !b->p || offset > b->n) return;
        ix = b->p + offset; avail = b->n - offset;
    }
    if ((size_t)count * (size_t)isz > avail) count = (int)(avail / (size_t)isz);
    if (getenv("GLES1_VERT") && count > 6) { fprintf(stderr, "   idx(%d bytes, vbo %u):", isz, G.elemBuf); for (int i = 0; i < 24 && i < count; i++) fprintf(stderr, " %d", isz == 1 ? ix[i] : ix[i * 2] | ix[i * 2 + 1] << 8); fprintf(stderr, "\n"); }
    if (!count || !draw_begin()) return;
    int lo = 0x7fffffff, hi = 0;
    for (int i = 0; i < count; i++) {
        int k = isz == 1 ? ix[i] : isz == 2 ? (int)(ix[i * 2] | ix[i * 2 + 1] << 8) : (int)(ix[i * 4] | ix[i * 4 + 1] << 8 | ix[i * 4 + 2] << 16 | (unsigned)(ix[i * 4 + 3] & 0x7f) << 24);
        if (k < lo) lo = k;
        if (k > hi) hi = k;
    }
    if (hi - lo >= (1 << 20)) return;
    V *v = vbuf(hi - lo + 1);
    if (!v) return;
    for (int i = lo; i <= hi; i++) make_vertex(i, &v[i - lo]);
    assemble(mode, count, v, ix, isz, lo);
}
/* GL_OES_draw_texture: a screen-aligned rectangle showing each unit's crop rectangle */
void gles_draw_tex(float x, float y, float z, float w, float h) {
    draw_log("tex", (unsigned)x, (int)w);
    if (!G.color || w <= 0 || h <= 0) { if (w <= 0 || h <= 0) seterr(GL_INVALID_VALUE); return; }
    for (int u = 0; u < NUNITS; u++) {
        const Tex *t = &G.tex[G.u[u].bound];
        D.tex[u] = G.u[u].on && t->px && t->w > 0 && t->h > 0 ? t : NULL;
    }
    int svx = G.vx, svy = G.vy, svw = G.vw, svh = G.vh, cull = G.enCull, fog = G.enFog;
    G.vx = G.vy = 0; G.vw = G.W; G.vh = G.H; G.enCull = 0; G.enFog = 0;
    V q[4];
    float zc = (z < 0 ? 0 : z > 1 ? 1 : z) * 2 - 1;
    for (int i = 0; i < 4; i++) {
        float fx = (i == 1 || i == 2) ? 1.0f : 0.0f, fy = i >= 2 ? 1.0f : 0.0f;
        q[i].p[0] = (x + fx * w) / (float)G.W * 2 - 1; q[i].p[1] = (y + fy * h) / (float)G.H * 2 - 1; q[i].p[2] = zc; q[i].p[3] = 1;
        for (int k = 0; k < 4; k++) q[i].c[k] = clamp01(G.cur[k]);
        for (int u = 0; u < NUNITS; u++) {
            const Tex *t = D.tex[u];
            q[i].t[u][0] = t ? ((float)t->crop[0] + fx * (float)t->crop[2]) / (float)t->w : 0;
            q[i].t[u][1] = t ? ((float)t->crop[1] + fy * (float)t->crop[3]) / (float)t->h : 0;
        }
        q[i].fog = 1; q[i].cd = 1;
    }
    int clip0 = G.enClip0;
    G.enClip0 = 0;
    triangle(&q[0], &q[1], &q[2], 0);
    triangle(&q[0], &q[2], &q[3], 0);
    G.enClip0 = clip0;
    G.vx = svx; G.vy = svy; G.vw = svw; G.vh = svh; G.enCull = cull; G.enFog = fog;
}
