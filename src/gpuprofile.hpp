#pragma once
// REFALL_GPU_PROFILE=N (desktop): what each program costs on the GPU, printed every N frames (see gpuprofile.cpp)
#ifndef REFALL_WEB
namespace gpuprofile {
void install(); // after the GL functions are loaded (nothing without REFALL_GPU_PROFILE)
void frame();   // once a frame, when it is done
} // namespace gpuprofile
#endif
