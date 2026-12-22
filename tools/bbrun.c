/* bbrun: run a static method of a RIM Java module headlessly.
 *   bbrun -d dir [-d dir...] [-t mask] family class [method] */
#include "../core/bbos/vm.h"
#include "../core/bbos/natives.h"
#include "../core/bbos/bbsnap.h"
#include "../core/bbos/bbgfx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <dirent.h>

/* Virtual clock: time advances with executed instructions (about 25 M per
 * second, near the device's speed) and jumps ahead while every thread
 * waits, so runs are reproducible and idle waits cost nothing. */
static BBVM *g_vm;
static uint64_t g_idleMs, g_epoch = 1262304000000ull;   /* 2010-01-01 */
static uint64_t virt_now(void *ctx) { (void)ctx; return g_epoch + (uint64_t)g_vm->icount / 25000 + g_idleMs; }

/* the VM, kept in a variable that save states carry */
static BBVM *g_runVm;

int bbh_launch_vm(BBVM *vm, Thread *lt, ref_t am, const char *module);

static void save_screen(const char *out) {
    int w, h, fr;
    const uint16_t *fb = bbgfx_framebuffer(&w, &h, &fr);
    FILE *f = fopen(out, "wb");
    if (f) {
        fprintf(f, "P6\n%d %d\n255\n", w, h);
        for (int k = 0; k < w * h; k++) {
            uint16_t c = fb[k];
            unsigned char px[3] = { (unsigned char)((c >> 8) & 0xf8), (unsigned char)((c >> 3) & 0xfc), (unsigned char)(c << 3) };
            fwrite(px, 1, 3, f);
        }
        fclose(f);
    }
    fprintf(stderr, "screen: %d frames, saved %s\n", fr, out);
}

/* Scripted input (BBINPUT): comma-separated "<idle ticks>:<action>" items,
 * run once the launched app is in front. Actions: k<c> types character c,
 * enter, space, esc, click, up/down/left/right (trackball), shot (screenshot
 * to /tmp/bbshot<N>.ppm). */
enum { DEV_KEYPAD = 2, DEV_NAV = 27, KEY_DOWN = 513, KEY_REPEAT = 514, KEY_UP = 515, KEY_CHAR = 32768,
       NAV_MOVE = 6913, NAV_CLICK = 6914, NAV_UNCLICK = 6915 };
static int uptime_ms(void) { return (int)(virt_now(NULL) - g_epoch); }
static void post_nav(BBVM *vm, int ev, int dx, int dy) {
    nat_post_message(vm, DEV_NAV, ev, (-(dy << 16)) | (dx & 0xffff), 0x20000000, uptime_ms(), 0, 0);
}
/* A key is held for a while, like a finger would: games that poll key state
 * once per frame miss a press released at the same instant. */
static int g_heldKey = -1, g_heldLeft;
static void release_key(BBVM *vm) {
    if (g_heldKey < 0) return;
    if (g_heldKey == 0x10000) post_nav(vm, NAV_UNCLICK, 0, 0);
    else nat_post_message(vm, DEV_KEYPAD, KEY_UP, g_heldKey, g_heldKey << 16, uptime_ms(), 0, 0);
    g_heldKey = -1;
}
static void post_key(BBVM *vm, int ch) {
    release_key(vm);
    int kc = ch << 16;
    nat_post_message(vm, DEV_KEYPAD, KEY_DOWN, ch, kc, uptime_ms(), 0, 0);
    nat_post_message(vm, DEV_KEYPAD, KEY_CHAR, ch, 0, uptime_ms(), 0, 0);
    g_heldKey = ch; g_heldLeft = 15;
}
/* touchscreen: device 61, events TouchEvent.DOWN/UP/MOVE; point packed y<<12|x */
enum { DEV_TOUCH = 61, TOUCH_DOWN = 0x3501, TOUCH_UP = 0x3502, TOUCH_MOVE = 0x3503, TOUCH_NONE = (int)0x80000000 };
static int g_touchUpLeft, g_touchX, g_touchY;
static void post_touch(BBVM *vm, int ev, int x, int y) {
    g_bbTouchUsed = 1;
    nat_post_message(vm, DEV_TOUCH, ev, (y << 12) | (x & 0xfff), TOUCH_NONE, uptime_ms(), 0, 0);
}
static void run_input(BBVM *vm, const char *act) {
    static int nshot;
    if (!strcmp(act, "enter")) post_key(vm, '\n');
    else if (!strcmp(act, "space")) post_key(vm, ' ');
    else if (!strcmp(act, "esc")) post_key(vm, 27);
    else if (!strcmp(act, "menu")) post_key(vm, 0x1002);
    else if (!strcmp(act, "click")) { release_key(vm); post_nav(vm, NAV_CLICK, 0, 0); g_heldKey = 0x10000; g_heldLeft = 15; }
    else if (!strncmp(act, "tap:", 4)) {
        /* tap:X:Y - finger down, held a moment, then lifted */
        int x = 0, y = 0; sscanf(act + 4, "%d:%d", &x, &y);
        release_key(vm);
        post_touch(vm, TOUCH_DOWN, x, y);
        post_touch(vm, 0x3504, x, y);
        g_touchX = x; g_touchY = y; g_touchUpLeft = 15;
    }
    else if (!strcmp(act, "up")) post_nav(vm, NAV_MOVE, 0, -1);
    else if (!strcmp(act, "down")) post_nav(vm, NAV_MOVE, 0, 1);
    else if (!strcmp(act, "left")) post_nav(vm, NAV_MOVE, -8, 0);
    else if (!strcmp(act, "right")) post_nav(vm, NAV_MOVE, 8, 0);
    else if (!strcmp(act, "shot")) {
        /* numbered by the files already there: a loaded state must not reuse names */
        char p[512];
        const char *dir = getenv("BBSHOTDIR") ? getenv("BBSHOTDIR") : "/tmp";
        for (nshot = 0;; nshot++) { snprintf(p, sizeof p, "%s/bbshot%d.ppm", dir, nshot); FILE *e = fopen(p, "rb"); if (!e) break; fclose(e); }
        save_screen(p);
    }
    else if (!strcmp(act, "save") || !strcmp(act, "load")) {
        char err[200] = "";
        int rc = act[0] == 's' ? bbsnap_save("/tmp/bbstate.gz", "/tmp/bbbase.gz", (const void *)run_input, "bbrun", NULL, 0, err, sizeof err)
                               : bbsnap_load("/tmp/bbstate.gz", "/tmp/bbbase.gz", (const void *)run_input, "bbrun", NULL, 0, err, sizeof err);
        fprintf(stderr, "%s: %s\n", act, rc ? err : "ok");
        size_t raw = 0; int nm = 0;
        for (BBModule *m = vm->mods; m; m = m->next) { raw += m->rawSize + 70000; nm++; }
        long objs = 0; for (uint32_t k = 0; k < vm->nobjs; k++) if (vm->objs[k]) objs++;
        { extern size_t bb_arena_free_bytes(void); fprintf(stderr, "free in arena %zu MB heap %zu MB\n", bb_arena_free_bytes() >> 20, (size_t)vm->heapBytes >> 20); }
        fprintf(stderr, "arena %zu MB, %d modules %zu MB, %ld objects\n", bb_arena_used() >> 20, nm, raw >> 20, objs);
    }
    else if (act[0] == 'k' && act[1]) post_key(vm, (unsigned char)act[1]);
    fprintf(stderr, "input: %s\n", act);
}

int main(int argc, char **argv) {
    BBVM *vm = vm_new();
    g_runVm = vm;
    g_vm = vm;
    if (!getenv("BBREALTIME")) vm->host.nowMs = virt_now;
    vm->traceFilter = getenv("BBTRACE");
    if (getenv("BBDEVICE") && !strcmp(getenv("BBDEVICE"), "9900")) bb_set_device(BB_DEV_BOLD9900);
    if (getenv("BBTRACEAFTER")) vm->traceAfter = strtoull(getenv("BBTRACEAFTER"), NULL, 10);
    if (getenv("BBEXLOG")) vm->exLog = 1;
    if (getenv("BBTRACEPC")) { unsigned lo = 0, hi = 0; if (sscanf(getenv("BBTRACEPC"), "%u-%u", &lo, &hi) == 2) { vm->tracePcLo = lo; vm->tracePcHi = hi; } }
    if (getenv("BBSIGS")) {   /* BBSIGS=class[,class]: list a class's methods with their signatures, then exit */
        for (int ai = 1; ai < argc; ai++) if (!strcmp(argv[ai], "-d") && ai + 1 < argc) vm_add_dir(vm, argv[++ai]);
        char list[1024]; snprintf(list, sizeof list, "%s", getenv("BBSIGS"));
        for (char *sv = NULL, *cn = strtok_r(list, ",", &sv); cn; cn = strtok_r(NULL, ",", &sv)) {
            BBClass *k = vm_find_class_installed(vm, cn);
            if (!k) { printf("no class %s\n", cn); continue; }
            BBRoutine **sets[3] = { k->v, k->nv_, k->s }; int ns[3] = { k->nv, k->nnv, k->ns };
            for (int si = 0; si < 3; si++) for (int ri = 0; ri < ns[si]; ri++) {
                BBRoutine *r = sets[si][ri]; char sig[384];
                vm_sig(vm, r->mod, r->proto, !r->isStatic, sig, sizeof sig);
                printf("%s.%s(%s) size %d args %d ret %d\n", cn, r->name, sig, r->size, r->nargs, r->ret);
            }
        }
        return 0;
    }
    int i = 1;
    long long budget = 50000000;
    const char *inp = NULL; int sinceInput = 0;   /* locals: a loaded state must not rewind the script */
    int idleIters = 0, idleMax = 200000;
    while (i < argc && argv[i][0] == '-') {
        if (!strcmp(argv[i], "-d") && i + 1 < argc) vm_add_dir(vm, argv[++i]);
        else if (!strcmp(argv[i], "-t") && i + 1 < argc) vm->trace = (int)strtol(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "-n") && i + 1 < argc) budget = atoll(argv[++i]);
        i++;
    }
    if (argc - i < 2) { fprintf(stderr, "usage: bbrun -d dir family class [method]\n"); return 1; }
    const char *fam = argv[i], *cls = argv[i + 1], *meth = argc - i > 2 ? argv[i + 2] : "main";
    if (!strcmp(cls, "-dis")) meth = "-dis";
    if (!strcmp(cls, "-natives")) meth = "-natives";
    if (!strcmp(cls, "-xref")) meth = "-xref";
    natives_init(vm);
    vm->cObject = vm_class(vm, "net_rim_cldc", "java.lang.Object");
    vm->cString = vm_class(vm, "net_rim_cldc", "java.lang.String");
    vm->cClass = vm_class(vm, "net_rim_cldc", "java.lang.Class");
    vm->cThread = vm_class(vm, "net_rim_cldc", "java.lang.Thread");
    vm->cThrowable = vm_class(vm, "net_rim_cldc", "java.lang.Throwable");
    for (int k = 0; k < vm->nlits; k++) { Obj *o = vm_obj(vm, vm->lits[k].r); if (o) o->cls = vm->cString; }
    if (!vm->cObject || !vm->cString) { fprintf(stderr, "core classes missing\n"); return 1; }
    if (!strcmp(cls, "-xref")) {
        /* bbrun -d dir any -xref Class.method : find callers in every module */
        const char *want = argc - i > 2 ? argv[i + 2] : "";
        DIR *dir = opendir(vm->dirs[0]);
        struct dirent *e;
        while (dir && (e = readdir(dir))) {
            size_t l = strlen(e->d_name);
            if (l < 5 || strcmp(e->d_name + l - 4, ".cod")) continue;
            char nm[256]; snprintf(nm, sizeof nm, "%.*s", (int)(l - 4), e->d_name);
            BBModule *m = vm_module(vm, nm);
            if (!m) continue;
            for (int fi = 0; fi < m->nfix; fi++) {
                BBFixup *f = &m->fix[fi];
                if (f->kind != FX_ROUTINE && f->kind != FX_SROUTINE && f->kind != FX_VROUTINE) continue;
                BBMemberRef *mr = &m->mrefs[f->idx];
                char full[512];
                if (mr->cref < 0) {
                    BBClass *lc = mr->lcls < m->ncls ? &m->cls[mr->lcls] : NULL;
                    snprintf(full, sizeof full, "%s.%s", lc ? lc->full : "?", mr->name);
                } else snprintf(full, sizeof full, "%s.%s.%s", m->crefs[mr->cref].pkg, m->crefs[mr->cref].cls, mr->name);
                if (getenv("XREFDBG") && strstr(full, getenv("XREFDBG"))) printf("dbg %s: %s\n", m->name, full);
                if (strcmp(full, want)) continue;
                BBRoutine *best = NULL;
                for (int ri = 0; ri < m->nroutines; ri++) if (m->routines[ri].off <= f->off) best = &m->routines[ri];
                printf("%s @%u in %s.%s\n", m->name, f->off, best && best->cls ? best->cls->full : "?", best ? best->name : "?");
            }
        }
        return 0;
    }
    if (!strcmp(cls, "-natives")) {
        Family *f = vm_family(vm, fam);
        for (int mi = 0; mi < f->n; mi++) {
            BBModule *m = f->mods[mi];
            for (int ri = 0; ri < m->nroutines; ri++) {
                BBRoutine *r = &m->routines[ri];
                uint8_t op = r->size ? m->code[r->off] : 0;
                if (op < 9 || op > 11) continue;
                char sig[400], rs[100];
                vm_sig(vm, m, r->proto, !r->isStatic, sig, sizeof sig);
                vm_sig(vm, m, r->type, 0, rs, sizeof rs);
                printf("%s%s.%s(%s)%s\n", r->isStatic ? "static " : "", r->cls ? r->cls->full : "?", r->name, sig, *rs ? rs : "V");
            }
        }
        return 0;
    }
    if (!strcmp(cls, "-classes")) {
        for (int j = 0; j < 64; j++) {
            char nm[128];
            if (j) snprintf(nm, sizeof nm, "%s-%d", fam, j); else snprintf(nm, sizeof nm, "%s", fam);
            BBModule *m = vm_module(vm, nm);
            if (!m) { if (j) break; continue; }
            for (int c = 0; c < m->ncls; c++) printf("%s %s\n", nm, m->cls[c].full ? m->cls[c].full : m->cls[c].name);
        }
        return 0;
    }
    if (!strcmp(meth, "-dis")) {
        for (int j = i + 1; j < argc; j++) {
            if (!strcmp(argv[j], "-dis")) continue;
            BBClass *c = vm_class(vm, fam, argv[j]);
            if (!c) c = vm_find_class_anywhere(vm, argv[j]);
            if (!c) { printf("no class %s\n", argv[j]); continue; }
            vm_disasm_class(vm, c, stdout);
        }
        return 0;
    }
    BBClass *k = vm_class(vm, fam, cls);
    if (!k) { fprintf(stderr, "class %s not found in %s\n", cls, fam); return 1; }
    BBRoutine *r = vm_find_method(vm, k, meth, NULL);
    if (!r) { fprintf(stderr, "no method %s\n", meth); return 1; }
    Thread *t = vm_new_thread(vm, 0);
    uint32_t args[4] = { 0 };
    if (r->nargs) args[0] = vm_new_array(vm, BT_CLASS, vm->cString, 1, 0);
    vm_push_call(vm, t, r, args, r->nargs);
    int rc = 0;
    long long done = 0;
    for (int iter = 0; iter < 100000 && done < budget && !vm->fatal; iter++) {
        long long before = vm->icount;
        rc = vm_run(vm, 200000);
        done += vm->icount - before;
        {
            /* BBLAUNCH=module: once the boot has settled (BBLAUNCHAT
             * instructions, default 120M), ask the application manager to
             * launch that module, as tapping its icon would. */
            static int launched;
            const char *lm = getenv("BBLAUNCH");
            long long at = getenv("BBLAUNCHAT") ? atoll(getenv("BBLAUNCHAT")) : 120000000;
            if (lm && !launched && (vm->icount >= at || idleIters > 50)) {
                idleIters = 0;
                launched = 1;
                BBClass *am = vm_find_class_anywhere(vm, "net.rim.device.api.system.ApplicationManager");
                BBRoutine *get = am ? vm_find_method(vm, am, "getApplicationManager", "") : NULL;
                Thread *lt = vm_new_thread(vm, 0);
                lt->procId = 1;
                uint32_t r[2] = { 0, 0 };
                if (get && vm_call(vm, lt, get, NULL, 0, r) >= 0 && r[0]) {
                    Obj *o = vm_obj(vm, r[0]);
                    BBRoutine *launch = vm_find_method(vm, o->cls, "launch", "Ljava.lang.String;");
                    /* BBLAUNCH may list several modules ("a|b|c"): the first one that launches wins */
                    static char chosen[256];
                    char list[1024]; snprintf(list, sizeof list, "%s", lm);
                    int rc2 = -9;
                    for (char *sv = NULL, *nm = strtok_r(list, "|", &sv); nm; nm = strtok_r(NULL, "|", &sv)) {
                        uint32_t args[2] = { r[0], vm_new_string(vm, nm) };
                        (void)args;
                        rc2 = launch ? bbh_launch_vm(vm, lt, r[0], nm) : -9;
                        fprintf(stderr, "launch %s -> %d\n", nm, rc2);
                        if (rc2 >= 0) { snprintf(chosen, sizeof chosen, "%s", nm); lm = chosen; setenv("BBLAUNCH", chosen, 1); break; }
                        /* a failed launch leaves its exception and frames on the
                         * calling thread: clear them before trying the next one */
                        lt->pendingEx = 0; lt->nfr = 0; lt->state = TS_READY;
                    }
                } else fprintf(stderr, "launch %s: no application manager\n", lm);
            }
            /* then bring it to the front, as the home screen would */
            static int fronted, sinceLaunch;
            if (launched) sinceLaunch++;
            /* games that never go idle (busy loading loops) still get brought forward */
            if (lm && launched && !fronted && (idleIters > 50 || sinceLaunch > 300)) {
                idleIters = 0;
                fronted = 1;
                int pid = -1;
                for (Thread *x = vm->threads; x; x = x->next)
                    if (x->state != TS_DEAD && x->nfr && !strncmp(x->fr[0].r->mod->name, lm, strlen(lm)) && x->procId > pid) pid = x->procId;  /* newest */
                BBClass *am = vm_find_class_anywhere(vm, "net.rim.device.api.system.ApplicationManager");
                BBRoutine *get = am ? vm_find_method(vm, am, "getApplicationManager", "") : NULL;
                Thread *lt = vm_new_thread(vm, 0);
                lt->procId = 1;
                uint32_t r[2] = { 0, 0 };
                if (pid >= 0 && get && vm_call(vm, lt, get, NULL, 0, r) >= 0 && r[0]) {
                    BBRoutine *gf = vm_find_method(vm, vm_obj(vm, r[0])->cls, "getForegroundProcessId", "");
                    uint32_t cur[2] = { 0, 0 }, self[1] = { r[0] };
                    int already = gf && vm_call(vm, lt, gf, self, 1, cur) >= 0 && (int)cur[0] == pid;
                    BBRoutine *rf = vm_find_method(vm, vm_obj(vm, r[0])->cls, "requestForeground", "I");
                    uint32_t args[2] = { r[0], (uint32_t)pid };
                    int rc2 = already ? 1 : rf ? vm_call(vm, lt, rf, args, 2, NULL) : -9;
                    fprintf(stderr, "foreground pid %d -> %d\n", pid, rc2);
                } else fprintf(stderr, "foreground: %s not running\n", lm);
            }
            if (!inp) inp = getenv("BBINPUT");
            sinceInput++;
            if (g_heldKey >= 0 && --g_heldLeft <= 0) release_key(vm);
            if (g_touchUpLeft > 0 && --g_touchUpLeft == 0) { post_touch(vm, 0x3505, g_touchX, g_touchY); post_touch(vm, TOUCH_UP, g_touchX, g_touchY); }
            if (inp && *inp && (!lm || fronted)) {
                /* delays count loop passes: about 10 ms of device time each */
                int delay = atoi(inp);
                const char *c = strchr(inp, ':');
                if (c && sinceInput >= delay) {
                    sinceInput = 0;
                    char act[32]; int k = 0;
                    for (c++; *c && *c != ',' && k < 31; c++) act[k++] = *c;
                    act[k] = 0;
                    run_input(vm, act);
                    vm = g_runVm;   /* a loaded state brings its own VM */
                    idleIters = 0;
                    inp = *c == ',' ? c + 1 : c;
                }
            }
        }
        {
            static long long dumpAt = -2;
            if (dumpAt == -2) dumpAt = getenv("BBDUMPAT") ? atoll(getenv("BBDUMPAT")) : -1;
            if (dumpAt >= 0 && vm->icount >= dumpAt) {
                dumpAt = -1;
                fflush(stderr);
                for (Thread *x = vm->threads; x; x = x->next) if (x->state != TS_DEAD) {
                    printf("dump: thread %d pid %d state %d\n", x->id, x->procId, x->state); fflush(stdout);
                    vm_backtrace(vm, x);
                }
            }
        }
        if (rc == -3 || rc == -1) break;
        if (rc == 0) {   /* idle: everyone waiting */
            if (vm->host.nowMs) g_idleMs += 10;
            else { struct timespec ts = { 0, 2 * 1000 * 1000 }; nanosleep(&ts, NULL); }
            idleIters++;
            if (idleIters > idleMax) break;
        }
    }
    save_screen(getenv("BBSHOT") ? getenv("BBSHOT") : "/tmp/bbscreen.ppm");
    fflush(stderr); printf("vm_run -> %d, %lld instructions%s%s\n", rc, vm->icount, vm->fatal ? ", fatal: " : "", vm->fatal ? vm->fatalMsg : "");
    for (Thread *x = vm->threads; x; x = x->next) {
        printf("thread %d state %d frames %d\n", x->id, x->state, x->nfr); fflush(stdout);
        if (x->nfr) vm_backtrace(vm, x);
    }
    return 0;
}
