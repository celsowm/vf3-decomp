# Reference emulator capture hooks

The reference frames and the machine state come from a Flycast build.  Flycast
is GPL and this repository is not, so the diff against it is **not** kept
here: what follows is the description of the hooks, and the instrument
itself is ours (`tools/refemu/vf3dump.c`, `tools/refemu/vf3dump.h`).

A Flycast checkout (upstream `e88b0ced`) needs three edits to carry the
instrument.  In `core/hw/sh4/`:

1. Copy `tools/refemu/vf3dump.c` and `tools/refemu/vf3dump.h` next to
   `sh4_mem.h` (the sources use the emulator's own include paths).

2. In `core/hw/sh4/CMakeLists.txt`, add the two file names to the
   `target_sources` list.

3. In `core/hw/sh4/interpr/sh4_interpreter.cpp`, include the header and call
   `vf3DumpCheck(ctx->pc)` once per instruction, between the opcode fetch and
   its execution.  The check is a single comparison against a masked address
   plus an optional table increment, so the interpreter stays usable.

The build itself needs `-DTEST_AUTOMATION=ON` (upstream's own switch) for the
raw frame dump and the input replay.

## AICA sample capture for opening comparisons

Add `#include "hw/sh4/vf3dump.h"` to `core/hw/aica/sgc_if.cpp`. In
`AICA_Sample`, save the existing mute condition as `outputMuted` and skip
the final mix only when `outputMuted && !vf3DumpPcmEnabled()`. Call
`vf3DumpPcm(mixl, mixr)` after both channels are clamped to 16 bits, and
guard the original `WriteSample(mixr, mixl)` with `!outputMuted`. This
records the AICA output before Flycast applies host volume or resampling,
including on reference builds with their host playback muted. The TA marker
records the sample cursor along with the SH-4 cycle timestamp. A cold capture
with `tools/flycast_capture.py --reference-frame <index> --reference-pcm`
exports the stereo PCM up to the marker as a 44.1 kHz WAV.

In `ChannelEx::KEY_ON` in the same file, call
`vf3DumpKeyOn(ChannelNumber, SA, ccd->PCMS, ccd->LEA)` after the AEG release
guard. This associates the actual channel start with the PCM sample cursor
when `--reference-pcm` is enabled.

`--reference-keyon-aram` also exports the full sound RAM at the first
channel key-on. For the SH-4 side of the command ring, add the same header
to `core/hw/holly/sb_mem.cpp`. In the Area 0 write handler, call
`vf3DumpAicaQueueWrite(addr & ARAM_MASK, data, sizeof(T))` when the AICA RAM
offset is below `0x500`, immediately before `WriteMemArr`. The hook logs the
ring cursors, mailbox and command slots during `--reference-pcm` capture.

## Opening scene and disc clocks

Add `#include "hw/sh4/vf3dump.h"` to `core/reios/gdrom_hle.cpp`. In
`GDROM_HLE_ReadDMA`, call `vf3DumpGdRead(fad, nsect, buffer)` after reading
the request parameters. `--reference-gd` enables the resulting DMA log, which
reports the request's SH-4 cycle, FAD, sector count and guest destination.
`tools/boot_reads.py --reference-format reios` reads those lines.

`--reference-title` logs the scene context at each TA marker. The state,
next state, sub-state and signed countdown come from RAM at `0x0c29b864`,
the context used by the retail dispatcher at `0x0c0968d0`.

## Arcade pad and physics capture

In `core/hw/maple/maple_devs.cpp`, include `hw/sh4/vf3dump.h`. In
`maple_sega_controller::dma`, compute `const u16 buttons = getButtonState(pjs)`
and pass `bus_id == 0 ? vf3ArcadePad(buttons) : buttons` to `w16` in
`MDCF_GetCondition`. This records the actor origins before the guest receives
the port-A condition packet. An optional poll script supplies the active-low
wire value from a list of pressed masks. The hook has no effect without its
environment options. The capture command and the verified Arcade sequence are
in [the physics audit](../native_physics_audit.md).

## Drawing and state snapshots

`--reference-ta-sprites` logs the SH-4 PC and PR when a sprite header
reaches `vf3DumpTaBlock`. The first opening logo uses the DMA path seen
at PC `0x0c06315a`, with PR `0x0c059ab2`.

`--reference-ta-word WORD` selects the interpreter and logs the TA marker,
PC and PR when a 32-byte TA block starts with that word. It can locate the
producer of a vertex or control block that differs in an SDL capture.

Install the ARM bus observer with `tools/oracle/install_arm_trace.py`.
`--reference-arm-window START END` limits its memory capture to the
half-open SH-4 cycle window. The observer closes the trace at the end of
the window, so a later time limit can stop Flycast without truncating
the last event. `--reference-arm-read-pc PC` retains nonzero reads at a
selected ARM instruction in addition to the standard protocol reads.

`--reference-state-pc` captures registers and RAM on the first execution of
the requested instruction. It selects the interpreter and converts the
instruction address to the post-fetch PC expected by the hook. The snapshot's
registers and RAM are still pre-execution: replay the opcode at `marker_pc - 2`
without undoing its stack or register effects. For multiple
PCs, the dump filename contains that post-fetch PC. A path that never
executes produces no dump. Delay-slot execution bypasses this hook.
Each captured state also logs the absolute SH-4 scheduler cycle, so two PCs in
one callback can be paired with both register state and elapsed machine time.
`--reference-state-ta INDEX` starts observing those PCs after the
specified TA marker, so repeated code can be sampled in a known frame.
`--reference-aica-state-pc PC` serializes the AICA state at the same
post-fetch SH-4 PC to `reference_aica_state.bin`. It is captured independently
of the SH-4 RAM dump because sound RAM, AICA registers, channels and ARM7 state
are not present in that dump.

In `core/hw/mem/addrspace.cpp`, include `hw/sh4/vf3dump.h` and call
`vf3DumpRamWrite(addr, data, sizeof(T))` at the start of `writet`.
`--reference-write-range ADDRESS BYTES` selects the interpreter and logs
writes that overlap a main RAM range, with the current TA marker, PC and PR.
In `core/hw/sh4/storeq.cpp`, include `vf3dump.h` and call
`vf3DumpRamSq(dest, &ctx->sq_buffer[(dest >> 5) & 1])` in both
`sqWrite_nommu_area_3` handlers to capture store-queue bursts to RAM.

## One upstream bug has to be fixed to build at all

`TEST_AUTOMATION` pulls in upstream's input-replay code, which computes a
"swirl time" offset with `std::max` over two arguments of different types: a
64-bit signed value and a `long`.  On Windows `long` is 32 bits, so the
overload does not resolve and the build fails.  Give the call an explicit
64-bit template argument and use a 64-bit zero.

## Configuration traps

Both were found the hard way; see `docs/re/p1_reference_frames.md`.

* Flycast's `Option<>` values live in the **`[config]` section**, keyed by the
  option's full name: `[config] Dynarec.Enabled=0` switches the dynamic
  recompiler off, `[config] Dreamcast.AutoLoadState=1` loads the savestate at
  start-up.  Writing `[Dynarec] Enabled=0` parses and is silently ignored.
  Values read with `config::loadStr("record", "rawvid")` do use the section
  they name - the two kinds coexist in the same file.
* The ini file is read from the **exe directory** when the user config
  directory has none (no `$XDG_CONFIG_HOME` and no `$HOME`), and the data
  directory sits next to it.  So the build directory holds both `emu.cfg` and
  `data/` (with `dc_flash.bin`, `dc_boot.bin` and the savestate named after
  the rom, `vf3.state`).
