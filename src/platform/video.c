// Video playback. The game plays its .h4m videos through a separate module, vid_dll.rel,
// which it loads from the disc for each call, runs, and unloads. Two functions do this:
//   PlayVideo(name)               plays GAMEDATABIN/videos/<name> to the end or until skipped;
//   fn_vCallVidDll(command, ...)  the general form, with a command number 0-7 (the name is
//                                 the game's own, from its error messages).
//
// Videos are not played yet (outside M1, docs/M1-TASKS.md): both return at once, as if the
// video had finished. The module is never loaded; it is not part of main.dol, so it is
// not recompiled either.
#include "guest/guest.h"
#include "platform.h"
#include "runtime/runtime.h"

static void play_video(void) { r3_log("video \"%s\" skipped (no video player yet)", g_cstr(G_ARG(0))); }

static void call_video_module(void) {
    r3_log("video module call, command %u, skipped (no video player yet)", G_ARG(0));
}

void r3_video_install(void) {
    if (!g_replace("PlayVideo", play_video) || !g_replace("fn_vCallVidDll", call_video_module))
        r3_log("warning: video functions not found; videos will stop the game");
}
