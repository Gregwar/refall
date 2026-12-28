#pragma once
// The Xbox's driver (Mesa over Direct3D 12) puts away the textures and the buffers left unused for about a second, and takes
// some 100 ms to have them back, in the middle of the frame that wants them again: the next stage of a world, a drop's own
// buffers. So each is touched there now and then: a pixel read from a texture, four bytes from a buffer, a few a frame.
// REFALL_RESIDENT=0 leaves it out; 1 has it on a desktop (to check it).
namespace resident {
void install(); // after the GL functions are loaded: knows from then on what is made and when it was last bound
void frame();   // once a frame, when it is drawn (the state it leaves: the window bound, no program)
} // namespace resident
