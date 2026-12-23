/* Sound: one mixer the host pulls 44.1 kHz stereo from, and the natives that
 * feed it. So far: MIDI tunes (Alert.startMIDI, which is how the OS's own
 * MIDI player plays a file), rendered with TinySoundFont from a SoundFont
 * the host names.
 *
 * Everything here lives in the core's arena like the rest of the OS state,
 * so a save state holds a tune mid-play and carries on from the same note. */
#include "natives.h"
#include "bbaudio.h"
#include <math.h>

#define TSF_IMPLEMENTATION
#define TSF_STATIC
#include "tsf.h"
#define TML_IMPLEMENTATION
#define TML_STATIC
#include "tml.h"

static char g_sfPath[512];
static tsf *g_sf;
static int g_sfTried;

static tml_message *g_tune, *g_at;   /* the parsed file and the next event */
static double g_tuneMs;              /* play position */
static int g_tunePlaying, g_tunePaused, g_tuneTail;
static int g_tuneDone = -1;          /* reason to report to the OS, or -1 */
static int g_volume = 100;           /* Alert volume, 0..100 */

static int alog(void) { static int v = -1; if (v < 0) v = getenv("BBAUDIOLOG") != NULL; return v; }

void bba_set_soundfont(const char *path) {
    snprintf(g_sfPath, sizeof g_sfPath, "%s", path ? path : "");
    g_sfTried = 0;
}

static tsf *synth(void) {
    if (!g_sf && !g_sfTried) {
        g_sfTried = 1;
        if (g_sfPath[0]) g_sf = tsf_load_filename(g_sfPath);
        if (g_sf) tsf_set_output(g_sf, TSF_STEREO_INTERLEAVED, BBA_RATE, -6.0f);
    }
    return g_sf;
}

static void tune_free(void) {
    if (g_tune) tml_free(g_tune);
    g_tune = g_at = NULL; g_tunePlaying = g_tunePaused = g_tuneTail = 0;
    if (g_sf) { tsf_reset(g_sf); tsf_set_output(g_sf, TSF_STEREO_INTERLEAVED, BBA_RATE, -6.0f); }
}

static void tune_event(tsf *f, const tml_message *m) {
    switch (m->type) {
    case TML_PROGRAM_CHANGE: tsf_channel_set_presetnumber(f, m->channel, m->program, m->channel == 9); break;
    case TML_NOTE_ON: tsf_channel_note_on(f, m->channel, m->key, (float)m->velocity / 127.0f); break;
    case TML_NOTE_OFF: tsf_channel_note_off(f, m->channel, m->key); break;
    case TML_PITCH_BEND: tsf_channel_set_pitchwheel(f, m->channel, m->pitch_bend); break;
    case TML_CONTROL_CHANGE: tsf_channel_midi_control(f, m->channel, m->control, m->control_value); break;
    default: break;
    }
}

int bba_render(int16_t *out, int frames) {
    memset(out, 0, (size_t)frames * 2 * sizeof *out);
    tsf *f = g_sf;
    if (!f || !g_tunePlaying || g_tunePaused) return 0;
    int16_t *p = out;
    for (int left = frames; left > 0; ) {
        int n = left < 64 ? left : 64;
        g_tuneMs += n * 1000.0 / BBA_RATE;
        while (g_at && g_at->time <= g_tuneMs) { tune_event(f, g_at); g_at = g_at->next; }
        tsf_render_short(f, p, n, 0);
        p += n * 2; left -= n;
        if (!g_at) {
            /* the notes are over: let them ring out (two seconds at most), then tell the OS */
            g_tuneTail += n;
            if (!tsf_active_voice_count(f) || g_tuneTail > BBA_RATE * 2) {
                g_tunePlaying = 0; g_tuneDone = 2;   /* 2: played to the end (the OS loops on it); 1: stopped */
                tsf_reset(f); tsf_set_output(f, TSF_STEREO_INTERLEAVED, BBA_RATE, -6.0f);
                break;
            }
        }
    }
    if (g_volume < 100) for (int i = 0; i < frames * 2; i++) out[i] = (int16_t)(out[i] * g_volume / 100);
    return 1;
}

void bba_tick(BBVM *vm) {
    if (g_tuneDone < 0) return;
    if (alog()) vm_log(vm, "midi: done, reason %d", g_tuneDone);
    /* AlertListener2.midiDone(reason): device 10, event 0xA14 */
    nat_post_message(vm, 10, 0xA14, g_tuneDone, 0, (int)(nat_now(vm) - nat_state(vm)->bootMs), 0, 0);
    g_tuneDone = -1;
}

/* Alert.startMIDIImpl(byte[] file, int): 0 when it starts */
NAT(al_startMIDI) {
    UNUSED;
    Obj *o = vm_obj(vm, a[0]);
    ret[0] = 1;
    if (!o || o->len < 14) return NAT_OK;
    if (getenv("BBAUDIODUMP")) { FILE *d = fopen(getenv("BBAUDIODUMP"), "wb"); if (d) { fwrite(o->d, 1, o->len, d); fclose(d); } }
    tune_free();
    g_tune = tml_load_memory(o->d, (int)o->len);
    if (!g_tune) { vm_log(vm, "midi: not a MIDI file (%u bytes)", (unsigned)o->len); return NAT_OK; }
    synth();
    g_at = g_tune; g_tuneMs = 0; g_tunePlaying = 1; g_tuneDone = -1;
    if (alog()) {
        unsigned ms = 0; int notes = 0;
        for (tml_message *m = g_tune; m; m = m->next) { ms = m->time; notes += m->type == TML_NOTE_ON; }
        vm_log(vm, "midi: start, %u bytes, %d notes, %.1f s, arg %d%s", (unsigned)o->len, notes, ms / 1000.0, (int)a[1], g_sf ? "" : " (no SoundFont: silent)");
    }
    ret[0] = 0;
    return NAT_OK;
}
NAT(al_stopMIDI) {
    UNUSED;
    if (alog()) vm_log(vm, "midi: stop at %.1f s%s", g_tuneMs / 1000.0, g_tunePlaying ? "" : " (not playing)");
    if (g_tunePlaying) g_tuneDone = 1;   /* REASON_STOP_CALLED: the player waits to hear it */
    tune_free();
    return NAT_OK;
}
NAT(al_pauseMIDI) { UNUSED; ret[0] = g_tunePlaying; if (g_tunePlaying) { g_tunePaused = 1; if (g_sf) tsf_note_off_all(g_sf); } return NAT_OK; }
NAT(al_resumeMIDI) { UNUSED; ret[0] = g_tunePlaying && g_tunePaused; g_tunePaused = 0; return NAT_OK; }
NAT(al_setVolume) { UNUSED; int v = (int)a[0]; if (alog()) vm_log(vm, "alert volume %d", v); g_volume = v < 0 ? 0 : v > 100 ? 100 : v; return NAT_OK; }
NAT(al_getVolume) { UNUSED; ret[0] = (uint32_t)g_volume; return NAT_OK; }

const NatEnt kNativesAudio[] = {
    { "net.rim.device.api.system.Alert.startMIDIImpl", al_startMIDI },
    { "net.rim.device.api.system.Alert.stopMIDIImpl", al_stopMIDI },
    { "net.rim.device.api.system.Alert.pauseMIDIImpl", al_pauseMIDI },
    { "net.rim.device.api.system.Alert.resumeMIDIImpl", al_resumeMIDI },
    { "net.rim.device.api.system.Alert.setVolumeImpl", al_setVolume },
    { "net.rim.device.api.system.Alert.getVolume", al_getVolume },
    { NULL, NULL }
};
