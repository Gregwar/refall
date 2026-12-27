#pragma once
// REFALL_GPU_PROFILE=N (desktop): what each program costs on the GPU, printed every N frames (see gpuprofile.cpp)
#ifndef REFALL_WEB
namespace gpuprofile {
void install(); // after the GL functions are loaded (nothing without REFALL_GPU_PROFILE)
void frame();   // once a frame, when it is done
// REFALL_FRAME_LOG=FILE (with REFALL_GPU_PROFILE): each frame's GPU time written to FILE, a line "seconds ms" (the time
// given by setTime), and "# text" lines from mark(): the frames' spread (min, max, median), not only their mean
void setTime(double seconds);
void mark(const char* text);
// REFALL_DRAW_KEYS=1: every program with each set of states it draws in (what a driver may finish it again for), told the
// first time it comes up in play, "[keys]"; those seen while rehearsing (Renderer::rehearse) only counted: none should be
// left for the play. hitch(): on the Xbox, after a late frame, with REFALL_HITCH: what was new in it, its slow calls.
void rehearsing(bool on);
void hitch();
#ifdef REFALL_XBOX
// The frame's first drawing into the window: before() just before it, after() just after (once a frame, from
// windowFrame() on). There the GPU may wait for the screen to be done with that image: a time taken over it says nothing.
void onWindow(void (*before)(), void (*after)());
void windowFrame();
#endif
} // namespace gpuprofile
#endif
