# Plan: readable C and a 1:1 SDL3 port (2026-11-26)

This plan supersedes the "Immediate next steps" of `plan_sdl3_port.md` and
puts the readable track and the SDL3 port under one set of exit criteria.

## What "1:1" means here

The SDL3 build (`vf3sdl`) runs the game **from the boot to the ending** with,
for the same input script as the reference (upstream Flycast with
`TEST_AUTOMATION`, `docs/re/p1_reference_frames.md`):

1. **the same guest RAM after every frame** (the game logic is identical);
2. **the same frames**: every pixel within the frame diff's tolerance, then exact
   (`tools/pvr2_frame_diff.py`);
3. **the same audio**: the PCM sample for sample (`vf3aicanative` already proves
   the renderer half);
4. **at 60 fps** on the dev machine, with live input and the VMU saved to a file.

"Readable C" means the final build carries **no generated adapter**
(`src/fight/*adapter*.c`, 3,133 files, 7.6 M lines): every function the game runs
is a readable or native port with its differential + mutation gate, and the
1:1 criteria above still hold.

The two goals are separable: the generated translation is already a faithful
execution of all 2,398 baseline bodies (0 of 106,139 emitted blocks disagree
with the image), so **the 1:1 port does not wait for the readable track**.  The
readable track then replaces the translation one function at a time, and the
1:1 harness is its final gate.

## Where things stand (measured)

| piece | state | evidence |
|---|---|---|
| translation coverage | 434,656 B = 100 % of the baseline | `tools/decomp_stats.py` |
| readable ports | 224 entries; 208 of 698 call targets | `tools/readable_gap.py` |
| native ports (plain C) | 209 mapped rows of 226; 30 left | `tools/native_ledger.py`, `native_m1_remaining_queue.md` |
| SDL3 host, frame loop, clock, vblank | done | `src/host/sdl3_host.c` |
| boot from the disc | runs > 1,206 frames, then an unowned call | `boot_offinv_and_pad.md` |
| PVR2 model | 87.28 % (boot, frame 132) / 95.48 % (attract) within 24 levels | `boot_attract.md` |
| AICA | ARM7 interpreter + mixer; renderer bit-exact, live run exact for 80 ms (3,552 samples) then the cadence drifts | `aica_live_runtime.md` |
| pad | done (Maple wire, end to end) | `boot_offinv_and_pad.md` |
| speed | 300 frames in 52 s without the picture (~6 fps); ~10 min with it | `boot_offinv_and_pad.md` |
| body sizes | 2,368/2,398 by rule, 30 by exception table; does not affect the port | `ghidra_body_export.md` |

## Track S - the 1:1 SDL3 port (on the translated C)

### S1 - the oracle harness (first: everything else is measured with it)
One reference run produces, per frame, the guest RAM, the frame and the PCM
(`tools/refemu/vf3dump.c` + `TEST_AUTOMATION`), from a recorded input script.
`vf3sdl --replay-input SCRIPT --dump-ram DIR --dump-frames DIR --dump-wav F`
produces the same from the port.  A new `tools/lockstep_diff.py` reports the
first frame whose RAM differs (with the differing addresses mapped to
`task_vm.md` fields and to the function that wrote them), the frame diff and
the PCM diff.
*Exit*: the reference against itself gives 0 differences; the port's first
divergent frame on the attract script is known and named.

### S2 - close every dispatch hole at once
Finding holes by running the boot costs one run per hole.  The reference already
counts **every executed instruction** (`vf3dump.c`, `tools/trace_bin_sum.py`):
run the reference over a script that visits every mode (boot, attract, menus,
each character and stage, options, VMU, ending), take the set of executed PCs,
subtract what the router chain claims (`tools/gap_serve_audit.py`), translate
the remainder in one batch (`tools/oracle/translate_adapters.py`) and wire it
(`tools/check_offinv_modules.py` as the fidelity gate).  Add the static sources
too: `tools/fnptr_tables.py` and the 357 literal-pool `jmp` targets.
*Exit*: the full script runs in the port with **0 unowned calls**.

### S3 - lockstep game logic
Walk the S1 divergence frame by frame: each first-divergent frame is a fault of a
model (GD, Maple, timer, interrupt order, FPU rounding) or of a port, and each
one gets a test.
*Exit*: RAM identical for the whole script (thousands of frames), at least for
the attract and one full fight per character.

### S4 - speed (blocks "playable")
~6 fps without the picture is a tenth of real time.  Profile first
(`VF3_PC_HIST`, a sampling profiler on `vf3sdl`): the suspects are the router
(a linear chain of `_contains` lookups per call), the per-instruction budget
checks and the TA decode.  Fixes, in order: one hash table PC -> module for
the whole chain, built once; drop the budget counter outside the replay
harness; the readable/native ports on the hot path (S4 and R1 share targets).
Picture: keep the software rasteriser as the reference and add an SDL3 GPU
backend fed by the same decoded TA lists; the two must agree under the frame diff.
*Exit*: >= 60 fps at 640x480 with the picture, RAM still identical (S3).

### S5 - the picture, 1:1
Per lane (`render_lanes.md`): opaque, punch-through, translucent (sort order),
modifier volumes, fog, texture formats (VQ, palettes, twiddle, mipmaps),
bilinear filtering, the framebuffer's dither and the video output's scaling.
The frame diff names the first differing pixel; each fix is one lane.
*Exit*: every frame of the script within +/-1 per channel; then exact where the
reference's own output is deterministic.

### S6 - the sound, 1:1
The live run drifts at sample 3,552: the ARM7 and the SH-4 are not interleaved
on the reference's schedule.  Run the ARM7 in the reference's slice
(`aica.cpp timeStep`: one sample, then the timers, then the interrupt update)
against the SH-4's cycle count, not the frame.  Then the fresh-boot path
(the driver loads the song region itself) and the SDL3 audio stream.
*Exit*: the eight recorded checkpoints match byte for byte over their whole
window, live audio has no underruns.

### S7 - the rest of the machine
VMU saves to a host file (the Maple model's flash), two players, the options
(stereo/mono, the timer), the "Press Start" / soft reset, window and fullscreen.
The disc is read from the user's own GD-ROM dump (`tools/make_native_assets.py`
builds the bundle); nothing from the disc goes in the repo.
*Exit*: save -> quit -> load round trip; 2P fight on two pads.

## Track R - readable C (replaces the translation)

### R0 - make one port cheap
Today each port is hand-written with its own differential test, mutation list
and doc.  At 224 of ~2,700 entries that rate does not finish.  Build the
multiplier first:
- a **generic differential harness**: given an entry, run the generated module
  and the port on the same seeded state (corpus cases where they exist,
  generated fixtures otherwise) and compare the register file, the windows and
  the out-of-window counter - one binary for all entries, no per-port test file;
- `tools/mutation_list.py` generates the mutation list from the port's source;
- `tools/adapter_dump.py` / `adapter_body.py` give the draft; the reviewer
  writes the C.
*Exit*: a new small port costs a source file and a registry line.

### R1 - the hot path, by executed time
Order the remaining call targets by the reference's executed-instruction
histogram (S2's trace), not by address: the fight tick (state 7 is already
~99.9 % readable by steps), then the render submission (Group D of the M1 queue:
`display_list`, `tri_strip`, `submit_object`, `poly_clip_walk`, `glyph_quad`),
motion and collision (Group C), the loader (Group E).  These are also S4's
speed targets.
*Exit*: the 13 captured fight ticks and one attract minute run with no generated
module on their call trees.

### R2 - the cold code
The remaining baseline bodies (menus, options, VMU, ending, the 208 gap bodies
with no oracle replay).  Each one gets the generic differential against the
translation; those reached by the S1 script also get the lockstep.
*Exit*: every ledger row is `ported-readable` or `ported-native`.

### R3 - from guest-shaped to native C
Readable ports still talk in guest registers and guest addresses.  Native ports
(`src/native/`) take C structs (the r14 field map, `task_vm.md`; the MT/POL/TEX
formats).  Promote module by module, keeping the guest RAM layout as the
storage so the lockstep (S3) still compares it.
*Exit*: the game's state lives in named C structs; the FPU's rounding rules
(RM toward zero, `fsrra`, fused `fmac`) are explicit helpers.

### R4 - drop the translation
Build `vf3sdl` without `src/fight/*adapter*.c` and without the router chain.
*Exit*: the 1:1 criteria (S3, S5, S6 at 60 fps) hold on that build.  This is
the definition of done for both tracks.

## Order

1. S1 (the harness) - everything after it is measured.
2. S2 + S4 together - holes and speed decide whether the game is playable.
3. R0 - before more ports by hand.
4. S3, S5, S6 in parallel; R1 feeds S4.
5. S7, R2, R3, R4.

## Risks

* **Exactness of the FPU**: the reference's rounding (FPSCR RM=1, `fsrra`'s
  approximation) has to be reproduced by the native code, or the lockstep drifts
  within a few frames of a fight.  The helpers exist (`vf3_fpu_*`); the native
  ports must keep using them (see `native_pose_blend.md`).
* **The reference is an emulator**: Flycast's PVR2 and AICA are the oracle, not
  the hardware.  A difference that Flycast itself gets wrong is recorded, not
  copied silently.
* **The body-size exceptions** (30 baseline entries in
  `tools/readable_reach_exceptions.txt`) only affect the coverage figures; no
  port or model depends on them.
