// gt5_rec_key.h - [rec] the recording's start and stop, for whichever renderer takes its pictures (gt5_menu_dx12.cpp,
// gt5_menu_vk.cpp): taken up where the pictures are taken, before anything is recorded. The start makes the folder, the stop
// leaves the last pictures to the recorder's thread. Returns whether one runs now.
#pragma once
#include "gt5_menu_internal.h"
#include "gt5_rec_dx12.h"
#include "../gt5_highlights.h"

namespace gt5m {

inline bool rec_key()
{
    // [highlights] The last seconds of a race are kept while no video is recorded (gt5_highlights.cpp); the key's wish goes first.
    const int clips = gt5_highlights_ring();
    const bool ring = gt5rec::running() && gt5rec::ring();
    if (!core_rec_wanted() && !gt5rec::running() && !clips) return false;
    const bool held = core_rec_held();       // the menu is open: nothing starts, and what runs stands still
    if (ring && (!clips || gt5rec::ring_failed() || (core_rec_wanted() && !held))) { gt5_highlights_flush(); gt5rec::stop(); return false; }
    gt5rec::hold(held);
    if (core_rec_wanted() && gt5rec::ring() && (ring || gt5rec::saving())) return ring;     // a moment: the ring ends first
    if (!gt5rec::running() && !core_rec_wanted()) return clips && !held && gt5_highlights_ring_start();
    if (core_rec_wanted() && (!held || gt5rec::running())) {
        core_rec_taken();
        if (!gt5rec::running()) {
            wchar_t root[520];
            core_rec_folder(root, 520);
            const unsigned fps = (unsigned)core_rec_fps();
            if (gt5rec::start(root, fps)) {
                core_rec_set_on(true);
                core_rec_started(gt5rec::folder(), fps, gt5rec::stats().video);
            } else if (gt5rec::saving()) {
                gt5_menu_notice(GT5_NOTICE_HUD, "The last video is still being saved", "上一段视频仍在保存", 4000);
            } else {
                core_rec_failed_folder();
            }
        } else {
            gt5_highlights_flush();
            gt5rec::stop();
            const gt5rec::Stats st = gt5rec::stats();
            core_rec_set_on(false);
            core_rec_stopped(gt5rec::folder(), st.frames, st.dropped, st.failed, st.seconds, st.video);
        }
    }
    static bool full;                      // said once each time it fills up
    if (gt5rec::disk_full() != full) {
        full = !full;
        if (full) gt5_menu_notice(GT5_NOTICE_HUD, "Disk almost full: recording paused", "磁盘将满：录像已暂停", 8000);
    }
    return gt5rec::running();
}

}  // namespace gt5m
