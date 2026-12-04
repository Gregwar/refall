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
} // namespace gpuprofile
#endif
