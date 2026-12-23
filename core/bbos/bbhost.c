/* bbhost: runs the BlackBerry OS for a front end (the Android app).
 *
 * Clock: while the OS boots, time follows the work done (about 25 million
 * instructions a second) and skips ahead whenever every thread waits, so
 * the boot takes as long as the CPU needs and no longer. Once booted the
 * clock follows real time. */
#include "bbaudio.h"
#include "bbhost.h"
#include "vm.h"
#include "natives.h"
#include "bbgfx.h"
#include "bbsnap.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static BBVM *g_vm;
static int g_booted, g_idleRun;
static uint64_t g_epoch = 1262304000000ull;   /* 2010-01-01 */
static uint64_t g_bootMs, g_skipMs, g_realAtBoot;
static char g_status[256];

static uint64_t real_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000 + (uint64_t)ts.tv_nsec / 1000000;
}
static uint64_t now_ms(void *ctx) {
    (void)ctx;
    if (!g_booted) return g_epoch + (uint64_t)g_vm->icount / 25000 + g_skipMs;
    return g_epoch + g_bootMs + (real_ms() - g_realAtBoot);
}
int bbh_uptime(void) { return g_vm ? (int)(now_ms(NULL) - g_epoch) : 0; }

static void host_log(void *ctx, const char *msg) { (void)ctx; fprintf(stderr, "%s\n", msg); }

void bbh_set_soundfont(const char *path) { bba_set_soundfont(path); }
int bbh_audio(int16_t *out, int frames) {
    int any = bba_render(out, frames);
    if (g_vm) bba_tick(g_vm);
    return any;
}
void bbh_post(int device, int event, int sub) { if (g_vm) nat_post_message(g_vm, device, event, sub, 0, (int)bbh_uptime(), 0, 0); }
void bbh_tilt(int x, int y, int z) { g_bbAccel[0] = x; g_bbAccel[1] = y; g_bbAccel[2] = z; }
void bbh_set_device(int id) { if (!g_vm) bb_set_device(id); }

int bbh_start(const char *dir, char *err, size_t errn) {
    if (g_vm) return 0;
    BBVM *vm = vm_new();
    g_vm = vm;
    /* tracing, for tools/bbhtest (the same switches as tools/bbrun) */
    vm->traceFilter = getenv("BBTRACE");
    if (getenv("BBTRACEAFTER")) vm->traceAfter = strtoull(getenv("BBTRACEAFTER"), NULL, 10);
    vm->host.nowMs = now_ms;
    vm->host.log = host_log;
    vm_add_dir(vm, dir);
    natives_init(vm);
    vm->cObject = vm_class(vm, "net_rim_cldc", "java.lang.Object");
    vm->cString = vm_class(vm, "net_rim_cldc", "java.lang.String");
    vm->cClass = vm_class(vm, "net_rim_cldc", "java.lang.Class");
    vm->cThread = vm_class(vm, "net_rim_cldc", "java.lang.Thread");
    vm->cThrowable = vm_class(vm, "net_rim_cldc", "java.lang.Throwable");
    for (int k = 0; k < vm->nlits; k++) { Obj *o = vm_obj(vm, vm->lits[k].r); if (o) o->cls = vm->cString; }
    if (!vm->cObject || !vm->cString) { snprintf(err, errn, "the OS core module (net_rim_cldc) is missing"); return -1; }
    BBClass *k = vm_class(vm, "net_rim_app_manager", "net.rim.device.api.system.ApplicationManagerApp");
    BBRoutine *r = k ? vm_find_method(vm, k, "main", NULL) : NULL;
    if (!r) { snprintf(err, errn, "the OS application manager is missing"); return -1; }
    Thread *t = vm_new_thread(vm, 0);
    uint32_t args[4] = { 0 };
    if (r->nargs) args[0] = vm_new_array(vm, BT_CLASS, vm->cString, 1, 0);
    vm_push_call(vm, t, r, args, r->nargs);
    snprintf(g_status, sizeof g_status, "booting");
    return 0;
}

int bbh_run(int maxMs) {
    if (!g_vm) return -1;
    if (g_vm->fatal) return -1;
    uint64_t end = real_ms() + (uint64_t)maxMs;
    int idle = 0;
    do {
        int rc = g_vm->fatal ? -1 : vm_run(g_vm, 200000);
        if (rc == -1 || g_vm->fatal) { snprintf(g_status, sizeof g_status, "stopped: %s", g_vm->fatalMsg); return -1; }
        if (rc == 0 || rc == -3) {
            idle = 1;
            if (!g_booted) {
                g_skipMs += 10;
                /* settled: nothing left to do for a while */
                if (++g_idleRun > 50 || g_vm->icount > 160000000ll) {
                    g_bootMs = (uint64_t)g_vm->icount / 25000 + g_skipMs;
                    g_realAtBoot = real_ms();
                    g_booted = 1;
                    snprintf(g_status, sizeof g_status, "ready");
                }
            } else break;   /* let the caller sleep */
        } else if (!g_booted) g_idleRun = 0;
    } while (real_ms() < end);
    return idle ? 1 : 0;
}

int bbh_booted(void) { return g_booted; }
long long bbh_instructions(void) { return g_vm ? g_vm->icount : 0; }
const char *bbh_status(void) { return g_status; }

const uint16_t *bbh_screen(int *w, int *h, int *frame) { return bbgfx_framebuffer(w, h, frame); }

/* ------------------------------------------------------------------ */
/* applications                                                         */

/* the process the last launch started */
static char lastMod[128]; static int lastPid = -1;

static ref_t app_manager(Thread **lt) {
    BBClass *am = vm_find_class_anywhere(g_vm, "net.rim.device.api.system.ApplicationManager");
    BBRoutine *get = am ? vm_find_method(g_vm, am, "getApplicationManager", "") : NULL;
    *lt = vm_new_thread(g_vm, 0);
    (*lt)->procId = 1;
    uint32_t r[2] = { 0, 0 };
    if (!get || vm_call(g_vm, *lt, get, NULL, 0, r) < 0) return 0;
    return r[0];
}

/* Launch a module as its home screen icon would. A module can carry several
 * entry points (application descriptors): ApplicationManager.launch(name)
 * takes the first, which may be a start-up one with arguments (Aces Traffic
 * Pack's "icons" only sets home screen icons). With more than one, run the
 * descriptor that has no arguments; otherwise launch by name as before. */
int bbh_launch_vm(BBVM *vm, Thread *lt, ref_t am, const char *module) {
    BBClass *cmm = vm_find_class_anywhere(vm, "net.rim.device.api.system.CodeModuleManager");
    BBRoutine *getHandle = cmm ? vm_find_method(vm, cmm, "getModuleHandle", "Ljava.lang.String;") : NULL;
    BBRoutine *getDescs = cmm ? vm_find_method(vm, cmm, "getApplicationDescriptors", "I") : NULL;
    BBClass *adc = vm_find_class_anywhere(vm, "net.rim.device.api.system.ApplicationDescriptor");
    BBRoutine *getArgs = adc ? vm_find_method(vm, adc, "getArgs", "") : NULL;
    BBRoutine *run = vm_find_method(vm, vm_obj(vm, am)->cls, "runApplication", "Lnet.rim.device.api.system.ApplicationDescriptor;");
    if (getHandle && getDescs && getArgs && run) {
        uint32_t r[2] = { 0, 0 }, a1[1] = { vm_new_string(vm, module) };
        if (vm_call(vm, lt, getHandle, a1, 1, r) >= 0 && (int)r[0] > 0) {
            uint32_t a2[1] = { r[0] };
            r[0] = 0;
            Obj *arr = vm_call(vm, lt, getDescs, a2, 1, r) >= 0 ? vm_obj(vm, r[0]) : NULL;
            if (arr && arr->len > 1) {
                for (uint32_t i = 0; i < arr->len; i++) {
                    ref_t d = arr->d[i];
                    if (!d) continue;
                    uint32_t a3[1] = { d }, ra[2] = { 0, 0 };
                    if (vm_call(vm, lt, getArgs, a3, 1, ra) < 0) { lt->pendingEx = 0; lt->nfr = 0; continue; }
                    Obj *as = vm_obj(vm, ra[0]);
                    if (as && as->len > 0) continue;
                    uint32_t a4[2] = { am, d };
                    int rc = vm_call(vm, lt, run, a4, 2, NULL);
                    if (rc >= 0) return rc;
                    lt->pendingEx = 0; lt->nfr = 0;
                    break;
                }
            }
        } else { lt->pendingEx = 0; lt->nfr = 0; }
    }
    BBRoutine *launch = vm_find_method(vm, vm_obj(vm, am)->cls, "launch", "Ljava.lang.String;");
    uint32_t args[2] = { am, vm_new_string(vm, module) };
    return launch ? vm_call(vm, lt, launch, args, 2, NULL) : -1;
}

int bbh_launch(const char *module) {
    if (!g_vm) return -1;
    Thread *lt;
    ref_t m = app_manager(&lt);
    if (!m) return -1;
    /* The process this starts is the first new one. A MIDlet runs under the
     * OS's MIDP runtime, so none of its threads begins in the game's module. */
    int before = 0, pid = -1;
    for (Thread *x = g_vm->threads; x; x = x->next) if (x->procId > before) before = x->procId;
    int rc = bbh_launch_vm(g_vm, lt, m, module);
    for (Thread *x = g_vm->threads; x; x = x->next)
        if (x->state != TS_DEAD && x->procId > before && (pid < 0 || x->procId < pid)) pid = x->procId;
    if (rc >= 0 && pid >= 0) { snprintf(lastMod, sizeof lastMod, "%s", module); lastPid = pid; }
    return rc;
}

int bbh_pid_of(const char *module) {
    if (!g_vm) return -1;
    /* the newest process of the module: a module can also have a start-up
     * entry point that has been running in the background since boot */
    int best = -1;
    /* A process found before is still that module's while any of its threads
     * live: a MIDlet's first thread ends once the game runs on its own. */
    if (lastPid >= 0 && !strcmp(lastMod, module))
        for (Thread *x = g_vm->threads; x; x = x->next)
            if (x->state != TS_DEAD && x->procId == lastPid) best = lastPid;
    for (Thread *x = g_vm->threads; x; x = x->next)
        if (x->state != TS_DEAD && x->nfr) {
            /* the process's first frame is in the module or one of its siblings (name-N) */
            const char *n = x->fr[0].r->mod->name;
            size_t l = strlen(module);
            if (!strncmp(n, module, l) && (n[l] == 0 || (n[l] == '-' && n[l + 1] >= '0' && n[l + 1] <= '9')) && x->procId > best) best = x->procId;
        }
    if (best >= 0) { snprintf(lastMod, sizeof lastMod, "%s", module); lastPid = best; }
    return best;
}

int bbh_foreground(const char *module) {
    int pid = bbh_pid_of(module);
    if (pid < 0) return -1;
    Thread *lt;
    ref_t m = app_manager(&lt);
    if (!m) return -1;
    /* Already in front: asking again would activate it a second time, and some
     * games (EA's) push their screen on every activation, which throws. */
    BBRoutine *gf = vm_find_method(g_vm, vm_obj(g_vm, m)->cls, "getForegroundProcessId", "");
    uint32_t cur[2] = { 0, 0 }, self[1] = { m };
    if (gf && vm_call(g_vm, lt, gf, self, 1, cur) >= 0 && (int)cur[0] == pid) return pid;
    BBRoutine *rf = vm_find_method(g_vm, vm_obj(g_vm, m)->cls, "requestForeground", "I");
    uint32_t args[2] = { m, (uint32_t)pid };
    if (!rf || vm_call(g_vm, lt, rf, args, 2, NULL) < 0) return -1;
    return pid;
}

/* ------------------------------------------------------------------ */
/* input: keypad (device 2) and trackball (device 27) messages          */

enum { DEV_KEYPAD = 2, DEV_NAV = 27, KEY_DOWN = 513, KEY_REPEAT = 514, KEY_UP = 515, KEY_CHAR = 32768,
       NAV_MOVE = 6913, NAV_CLICK = 6914, NAV_UNCLICK = 6915 };

void bbh_key(int ch, int action, int status) {
    if (!g_vm) return;
    int kc = (ch << 16) | (status & 0xffff), t = bbh_uptime();
    if (action == BBH_PRESS || action == BBH_DOWN) {
        nat_post_message(g_vm, DEV_KEYPAD, KEY_DOWN, ch, kc, t, 0, 0);
        if (ch < 0x1000) nat_post_message(g_vm, DEV_KEYPAD, KEY_CHAR, ch, status, t, 0, 0);
    }
    if (action == BBH_REPEAT) {
        nat_post_message(g_vm, DEV_KEYPAD, KEY_REPEAT, ch, kc, t, 0, 0);
        if (ch < 0x1000) nat_post_message(g_vm, DEV_KEYPAD, KEY_CHAR, ch, status | 0x10, t, 0, 0);
    }
    if (action == BBH_PRESS || action == BBH_UP) nat_post_message(g_vm, DEV_KEYPAD, KEY_UP, ch, kc, t, 0, 0);
}

void bbh_trackball(int dx, int dy) {
    if (!g_vm || (!dx && !dy)) return;
    /* sub: the movement (x low, -y high); data0: status; data1: time */
    nat_post_message(g_vm, DEV_NAV, NAV_MOVE, (-(dy << 16)) | (dx & 0xffff), 0x20000000, bbh_uptime(), 0, 0);
}

void bbh_click(int down) {
    if (!g_vm) return;
    nat_post_message(g_vm, DEV_NAV, down ? NAV_CLICK : NAV_UNCLICK, 0, 0x20000000, bbh_uptime(), 0, 0);
}

void bbh_touch(int action, int x, int y) {
    if (!g_vm) return;
    /* device 61; TouchEvent.DOWN 0x3501, UP 0x3502, MOVE 0x3503, CLICK 0x3504,
     * UNCLICK 0x3505. sub: first point packed y<<12|x; data0: second point
     * (none); data1: time. Touch BlackBerrys without a press-down screen
     * (Torch, Bold 9900) also click with every tap: down, click ... unclick,
     * up - buttons act on the unclick. */
    if (action < 0 || action > 2) return;
    g_bbTouchUsed = 1;
    x = x < 0 ? 0 : x >= BB_SCREEN_W ? BB_SCREEN_W - 1 : x;
    y = y < 0 ? 0 : y >= BB_SCREEN_H ? BB_SCREEN_H - 1 : y;
    int p = (y << 12) | x, t = bbh_uptime();
    switch (action) {
    case BBH_TOUCH_DOWN:
        nat_post_message(g_vm, 61, 0x3501, p, (int)0x80000000, t, 0, 0);
        nat_post_message(g_vm, 61, 0x3504, p, (int)0x80000000, t, 0, 0);
        break;
    case BBH_TOUCH_MOVE:
        nat_post_message(g_vm, 61, 0x3503, p, (int)0x80000000, t, 0, 0);
        break;
    case BBH_TOUCH_UP:
        nat_post_message(g_vm, 61, 0x3505, p, (int)0x80000000, t, 0, 0);
        nat_post_message(g_vm, 61, 0x3502, p, (int)0x80000000, t, 0, 0);
        break;
    }
}

/* ------------------------------------------------------------------ */
/* save states                                                          */

static const char kBuild[] = "bbos " __DATE__ " " __TIME__;

typedef struct SnapExtra { int64_t uptime; } SnapExtra;

/* slots share one base file in their folder */
static void base_path(const char *slot, char *out, size_t n) {
    const char *sl = strrchr(slot, '/');
    if (sl) snprintf(out, n, "%.*s/base.bbsnap", (int)(sl - slot), slot);
    else snprintf(out, n, "base.bbsnap");
}

int bbh_save(const char *path, char *err, size_t errn) {
    if (!g_vm) { snprintf(err, errn, "the OS is not running"); return -1; }
    if (!g_booted) { snprintf(err, errn, "wait until the OS has started"); return -1; }
    SnapExtra x = { bbh_uptime() };
    char base[1100];
    base_path(path, base, sizeof base);
    return bbsnap_save(path, base, (const void *)bbh_start, kBuild, &x, sizeof x, err, errn);
}

int bbh_load(const char *path, char *err, size_t errn) {
    SnapExtra x = { 0 };
    char base[1100];
    base_path(path, base, sizeof base);
    int rc = bbsnap_load(path, base, (const void *)bbh_start, kBuild, &x, sizeof x, err, errn);
    if (rc < 0) return rc;
    /* the saved clock anchor belongs to the old process: carry on from the
     * uptime the state was saved at */
    if (g_booted) g_realAtBoot = real_ms() - ((uint64_t)x.uptime - g_bootMs);
    snprintf(g_status, sizeof g_status, "ready");
    return 0;
}
