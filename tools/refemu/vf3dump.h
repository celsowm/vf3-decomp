/* vf3dump.h - the reference emulator's state dumper and hits probe.
 *
 * Ours; see vf3dump.c and docs/re/patches/reference_frame_dump.md for the
 * two one-line hooks a Flycast checkout needs.
 */
#pragma once
#include "types.h"

void vf3DumpInit();
void vf3DumpCheck(u32 pc);
void vf3DumpRamWrite(u32 address, u64 value, unsigned bytes);
void vf3DumpRamSq(u32 dest, const void *block32);

/* The AICA's signed 16-bit sample pair before host volume and resampling. */
bool vf3DumpPcmEnabled();
void vf3DumpPcm(s16 left, s16 right);
void vf3DumpKeyOn(u32 channel, u32 address, u32 format, u32 loopEnd);
void vf3DumpAicaQueueWrite(u32 offset, u32 value, unsigned bytes);
void vf3DumpGdRead(u32 fad, u32 count, u32 destination);
u32 vf3ArcadePad(u32 buttons);

/* The Tile Accelerator's input: the 32-byte blocks the hardware receives, in
 * the order it receives them.  The hook sits in the emulator's TA parse path
 * (core/hw/pvr/ta.cpp). */
void vf3DumpTaBlock(const void *block32);

/* The frame boundary: the game starts a new frame's display list by writing
 * the TA's list control register, so the hook there (core/hw/pvr/pvr_regs.cpp)
 * marks where one frame's blocks end and the next frame's begin.  The marker
 * is a 32-byte block of its own, so the capture can be split into frames. */
void vf3DumpTaFrame();

/* The PVR2's own state: the register file (the frame buffer's configuration)
 * and the VRAM (the textures).  The emulator is the only place they exist,
 * and the port starts from a state the emulator dumped. */
void vf3DumpPvrState(const char *path);
/* The same, once, when the emulator has loaded a state. */
void vf3DumpPvrStateOnce();
