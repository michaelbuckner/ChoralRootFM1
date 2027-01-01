// SPDX-License-Identifier: GPL-3.0-only
// Compile the upstream single-threaded emulator ahead of time. Its RAM,
// function table and flash all belong to one AudioProcessor.
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#define printf(...) ((void)0)
#define fprintf(...) ((void)0)
#define getenv(x) ((char*)0)
#define atexit(x) ((void)0)
#define FELUCCA_VERSION "ChoralRoot 0.47"
#define CR_LIVE_OCTAVES 1
#include "../tools/emu/wasm/emu_web.c"

#include "Controls.h"

// Tap the original events before the USB channel mapping. The output port
// remains independent of the hardware MIDI settings, even with USB off.
static uint32_t events[1024], count;
static void emit(cr_stream_t s, uint8_t note, uint8_t vel)
{
    if (count < 1024) events[count++] = (s << 16) | (note << 8) | vel;
}
static void on_note(void *ud, cr_stream_t s, uint8_t note, uint8_t vel)
{
    cr_cb_note_on(ud, s, note, vel);
    emit(s, note, vel);
}
static void off_note(void *ud, cr_stream_t s, uint8_t note)
{
    cr_cb_note_off(ud, s, note);
    emit(s, note, 0);
}
WEB_EXPORT uint32_t *vst_buffer(void) { return events; }
WEB_EXPORT uint32_t vst_drain(void)
{
    uint32_t n = count;
    count = 0;
    while (web_midi_out_take()) {}
    return n;
}

// Apply UI operations immediately at host MIDI offsets. The original timer
// still drives the looper, performances and the synth's 128-frame blocks.
static void flush_panel(void)
{
    while (cr_evq_r != cr_evq_w) {
        cr_apply(&cr_evq[cr_evq_r % CR_EVQ]);
        cr_evq_r++;
    }
    cr_set_stream(&cr, CR_STREAM_RAW, 1);
}
WEB_EXPORT void vst_start(void)
{
    web_boot();
    cr.out.note_on = on_note;
    cr.out.note_off = off_note;
    flush_panel();
    web_render(128);
    vst_drain();
}
WEB_EXPORT void vst_key(uint32_t note, uint32_t vel)
{
    cu.last_input = cu_now();
    if (cs.prog_on && note >= 60 && note < 60 + CRPG_KEYS)
        cu_ptrig(note - 60, 1, vel, vel != 0);
    else
        cu_mroot(note, vel, vel != 0);
    flush_panel();
}
WEB_EXPORT void vst_stop(void)
{
    cu_mroot_allup();
    cu_prog_allup(1);
    flush_panel();
    cr_panic(&cr);
    cr_loop_panic(&crl);
}
WEB_EXPORT void vst_panic(void)
{
    vst_stop();
    cu_panic();
    flush_panel();
}
WEB_EXPORT void vst_tempo(int bpm)
{
    if (bpm != cs.bpm) { cu_set_tempo(bpm); flush_panel(); }
}
WEB_EXPORT void vst_shape(uint32_t old, uint32_t mask)
{
    // Batch removals before additions, so a re-voicing has one strike.
    unsigned changed = old ^ mask;
    for (int down = 0; down <= 1; ++down)
        for (unsigned i = 0; i < CR_NMOD; ++i) {
            unsigned bit = 1u << i;
            if ((changed & bit) && !!(mask & bit) == down) {
                changed &= ~bit;
                cr_mod_ex(&cr, (cr_mod_t)i, down, changed != 0);
            }
        }
}
static void param(int mode, int key, int v)
{
    cs.par[mode][key] = (int16_t)v;
    cr_set_param(&cr, (cr_pmode_t)mode, (cr_eparam_t)key, v);
}
WEB_EXPORT void vst_set(int id, int v)
{
    cu.last_input = cu_now();
    switch (id) {
        case KeyMode: cs.key_on = v; cu_post_key(); break;
        case Tonic: cs.tonic = v; cu_post_key(); break;
        case Scale: cs.scale = v; cu_post_key(); break;
        case Transpose: cs.transpose = v; cr_set_transpose(&cr, v); break;
        case Voicing: cr_voicing_step(&cr, v - cr.voicing); break;
        case PlayStyle: cs.playstyle = v; cr_set_playstyle(&cr, (cr_playstyle_t)v); break;
        case Latch: cs.sticky = v; cr_set_sticky(&cr, v); break;
        case Bass:
            if (v && !cs.bass_sound) cs.bass_sound = cu_part_pos(1) + 1;
            cs.bass_on = v;
            cr_set_bass(&cr, v);
            break;
        case BassStyle: cs.bass_mode = v; cr_set_bass_mode(&cr, (cr_bassmode_t)v); break;
        case Perform:
            if (v) cu_perf_pick(v - 1);
            if (!!v != cs.perform_on) cu_perf_toggle();
            break;
        case Division: param(CR_PM_ARP, CR_P_DIV, v); param(CR_PM_PATTERN, CR_P_DIV, v); break;
        case Pattern: param(CR_PM_PATTERN, CR_P_PATTERN, v); break;
        case StrumTime:
            param(CR_PM_STRUM, CR_P_RATE, v); param(CR_PM_SLOP, CR_P_RATE, v); param(CR_PM_HARP, CR_P_RATE, v);
            break;
        case Engine:
            if (v != cu_engine_rank(trk[CR_PART_CHORD].eng_req)) {
                uint32_t e = cu_engine_at(v, 0);
                cu_engine_switch(0, e);
                cu_sound_go(pool_count(e) > 1 ? 1 : 0);
            }
            break;
    }
    flush_panel();
}
WEB_EXPORT int vst_get(int id)
{
    switch (id) {
        case KeyMode: return cs.key_on;
        case Tonic: return cs.tonic;
        case Scale: return cs.scale;
        case Transpose: return cs.transpose;
        case Voicing: return cr.voicing;
        case PlayStyle: return cs.playstyle;
        case Latch: return cs.sticky;
        case Bass: return cs.bass_on;
        case BassStyle: return cs.bass_mode;
        case Perform: return cs.perform_on ? cs.perf_sel + 1 : 0;
        case Division: return cs.par[cr.perform_mode == CR_PM_PATTERN ? CR_PM_PATTERN : CR_PM_ARP][CR_P_DIV];
        case Pattern: return cs.par[CR_PM_PATTERN][CR_P_PATTERN];
        case StrumTime: return cs.par[cr.perform_mode == CR_PM_HARP || cr.perform_mode == CR_PM_SLOP
                                      ? cr.perform_mode : CR_PM_STRUM][CR_P_RATE];
        case Engine: return cu_engine_rank(trk[CR_PART_CHORD].eng_req);
    }
    return 0;
}
WEB_EXPORT const char *vst_preset(int delta)
{
    int n = pool_count(trk[CR_PART_CHORD].eng_req);
    if (delta) cu.last_input = cu_now();
    if (n && delta) cu_sound_go((cu_part_pos(0) + n + delta) % n);
    return psnd[0].name;
}
WEB_EXPORT uint32_t vst_save(void)
{
    flush_panel();
    cr_settings_commit();
    if (crl.cap == CRL_CAP_NONE && crl.dirty) cu_loop_write();
    return emu_hal.master;
}
