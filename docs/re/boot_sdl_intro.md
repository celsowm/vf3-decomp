# VF3tb opening on the SDL boot path

The `vf3sdl` host runs the retail SH-4 opening from a local MK-51001
disc or asset bundle. This investigation starts at the game's entry
`0x8c004000` with neutral input. The comparison covers the game's own
opening through the title and attract sequence.

The cold SDL boot reaches the title and plays the opening music. At logo
countdown 126, all 352 bytes in the SDL and Flycast TA streams match.
The scanout pixels, absolute start timing, and full audio output still
differ. Earlier checkpoints below describe the progression of fixes.

## Cold boot and presentation

### Repeat Flycast capture through the first attract fight

A cold MK-51001 boot with REIOS and neutral input reached scene 3,
sub-state 5 at TA 150. The TA 220 scanout shows Akira and the Press Start
overlay at 640×476. The AICA capture contains 619,084 stereo frames (44.1 kHz)
through TA 220. Local captures are under `extract/analysis/intro_e2e_flycast/`.

With the existing `vf3_intro_default_full.log` SDL baseline, the first
measured timing difference in the aligned title states is already visible
before the logo. From the last TA marker in sub-state 2 to the first marker
in sub-state 3 (countdown 128), Flycast takes 520,474,304 SH-4 cycles (TA 20
to 21). The SDL baseline takes 563,705,344 model cycles (fields 96 to 265),
about 216 ms more at 200 MHz. This measures the whole interval between the
two markers; it does not attribute the difference to one device or function.

The fresh SDL run (`extract/analysis/intro_e2e_sdl.log`) reproduced the
same 563,705,344-cycle interval, from field 97 to 266, and reached scene 3,
sub-state 5 at field 426. Its verbose GD log shows the request for
`MTAKIWOL.BIN` between fields 216 and 217. For per-request cycle stamps,
the clocked SDL baseline and the REIOS GD capture agree on the first 45
requests (FAD, sector count and RAM destination). Relative to the
`CP_LOGO.BIN` request, the SDL baseline has already accumulated
45,307,360 extra cycles by the time it requests `MTAKIWOL.BIN`. From that
request to the logo marker the SDL baseline instead takes 1,867,552 fewer
cycles. These request timestamps are from the clocked baseline, not the
fresh verbose run, and do not measure DMA completion directly.

| Successive DMA requests | Extra cycles in the SDL baseline |
|---|---:|
| `ST0C_E.TEX` → `ST0C.POL` | 7,892,208 |
| `ST0C.TEX` → `ST_ETC.BIN` | 12,925,096 |
| `ROB_AKI.TEX` → `MKAO_AKI.POL` | 8,461,056 |
| `ROB_WO2.TEX` → `MKAO_WO2.POL` | 10,252,032 |

The largest individual gap is `ST0C.TEX` → `ST_ETC.BIN`. In the fresh SDL
trace, the poll for request `0x1f` returns COMPLETE before field 144 and the
drive then reports idle. The guest does not request `ST_ETC.BIN` until after
field 147. A second cold REIOS capture logs the matching 75-sector DMA at
cycle 1,041,046,272, completion at 1,055,066,880 and the `ST_ETC.BIN` DMA
at 1,056,076,672. The transfer takes just over 70 ms and the wait from
completion to the next request is 1,009,792 cycles (5.05 ms at 200 MHz).
The follow-up REIOS capture logs `GET_CMD_STAT` returning `COMPLETE` for
request `0x1f` in the same scheduler cycle as the DMA completion. It
reports 153,600 bytes to return address `0x0c0432ec`, the same request
and return address seen in the SDL log. The observations around that
request are:

| Event | Flycast (SH-4 cycle) | SDL (fresh boot, field bounds) |
|---|---:|---|
| `ST0C.TEX` DMA armed | 1,041,046,272 | between 139 and 140 |
| `ST0C.TEX` DMA complete | 1,055,066,880 | complete by the status poll below |
| Game receives `COMPLETE` | 1,055,066,880 | between 143 and 144 |
| `ST_ETC.BIN` DMA armed | 1,056,076,672 | between 147 and 148 |

On SDL the drive is already idle at the four field boundaries 144–147.
The first confirmed long wait is after the game has received `COMPLETE`.
The short SDL run with `VF3_HOST_TRACE=1` sampled PC `0x0c063372` at 36
consecutive slice boundaries, from 248,800,000 to 255,800,000 guest
instructions. The SH-4 code at that PC repeats the check at `0x0c0632d2`
until it returns 1. That check scans the channel 2 DMA queue in RAM at
`0x0c197f6c`; see [the queue and interrupt path](reios_exec_server.md#the-render-loop-after-the-wait-state-21).
The changing texture-buffer addresses in the trace show the queue doing
work. In SDL, `vf3_frame_events_slice` delivers the ASIC interrupt handler
at a slice boundary. Flycast raises the ASIC interrupt in the DMA transfer
itself. The follow-up SDL control halves `--slice` from 200,000 to 100,000
instructions. The first 31 DMA requests match the 31 from the default
run by FAD, sector count and destination. The control gets two requests
farther within the same 150-field limit. The
`ST0C.TEX` → `ST_ETC.BIN` interval falls from 27,955,496 to 21,062,360
cycles; Flycast takes 15,030,400. The decrease of 6,893,136 cycles
(34.47 ms at 200 MHz) is exactly 36 times the 191,476-cycle reduction
per slice. This quantifies the slice-dependent part and leaves 6,031,960
cycles (30.16 ms) above the Flycast interval in the control. The smaller
slice is a diagnostic control; the default and event delivery are unchanged.

The Flycast IRQ trace records 36 channel 2 DMA signals and 36 IRQ entries
between the `ST0C.TEX` completion and the `ST_ETC.BIN` DMA start. At every
signal SR is `0x600000e0` (`IMASK=14`), and the DMA bit is enabled in
`SB_IML6NRM=0x002807ec`. All 36 entries are event `0x320` at guest PC
`0x0c063180`, with SR `0x60000000` (`IMASK=0`). The retail instruction at
`0x0c06317e` is `ldc r0,sr`: delivery follows the unmask instruction.
Dispatch from inside the DMA write would run the handler while the guest
still masks its interrupt. Early delivery therefore needs the SH-4
instruction boundary after the mask changes, with the normal ASIC mask
registers and the usual interrupt entry state. The SDL event pump still
uses its slice boundary.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --rom rom/vf3.gdi --hle-bios --reference-frame 220 `
    --pvr-checkpoint 40 --pvr-checkpoint 151 --pvr-checkpoint 220 `
    --reference-rgb --reference-pcm --reference-title --timeout 75 `
    --out extract/analysis/intro_e2e_flycast
python tools/ta_split.py extract/analysis/intro_e2e_flycast/reference_ta.bin 20 21 150 220 --list
python tools/pvr2_scanout.py extract/analysis/intro_e2e_flycast/reference_pvr.bin.220 `
    extract/analysis/intro_e2e_flycast/scanout220.ppm --png
python tools/boot_reads.py extract/analysis/vf3_intro_gd_ref/run.log `
    extract/analysis/vf3_intro_default_full.log --reference-format reios `
    --port-format clocked --limit 0 --intervals

# Apply once to the instrumented Flycast source tree, then rebuild.
git -C tools/emu/flycast apply ../../../docs/re/patches/refemu_gd_dma_complete.patch
git -C tools/emu/flycast apply ../../../docs/re/patches/refemu_gd_dma_status.patch
git -C tools/emu/flycast apply ../../../docs/re/patches/refemu_dma2_irq_trace.patch
cmake --build tools/emu/flycast-ref-build --target flycast --parallel 4
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --rom rom/vf3.gdi --hle-bios --reference-frame 22 --reference-gd --reference-title `
    --timeout 22 --out extract/analysis/intro_gd_status_flycast
rg 'fad 0*(81adb|8533a)' extract/analysis/intro_gd_status_flycast/run.log
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --rom rom/vf3.gdi --hle-bios --reference-frame 22 --reference-gd --reference-title `
    --reference-dma2-irq --timeout 22 --out extract/analysis/intro_dma2_irq_ref
rg '\[vf3dma2\].*1055' extract/analysis/intro_dma2_irq_ref/run.log
python tools/sh4_linear.py 0x0c06316e 0x0c063184

$env:VF3_GDTRACE = 'dma'
$env:VF3_HOST_TRACE = '1'
$env:VF3_TALOG = '1'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 150 --headless --fps 0 `
    *> extract/analysis/intro_gd_status_sdl.log
rg 'pc 0c063372|fad 08(1adb|533a)' extract/analysis/intro_gd_status_sdl.log
python tools/sh4_linear.py 0x0c063368 0x0c06337c
.\build\vf3sdl.exe --assets build/vf3_assets --frames 150 --headless --fps 0 --slice 100000 `
    *> extract/analysis/intro_gd_status_sdl_slice100k.log
python tools/boot_reads.py extract/analysis/intro_gd_status_sdl.log `
    extract/analysis/intro_gd_status_sdl_slice100k.log --reference-format reios `
    --port-format clocked --limit 0 --intervals
Remove-Item Env:VF3_GDTRACE,Env:VF3_HOST_TRACE,Env:VF3_TALOG
```

The SDL event pump and presentation now run inside the guest's slice
and field callbacks. A boot can enter the scheduler and stay inside a
single call to `vf3_native_tick_run` while many VBlanks pass. Presenting
only after that call returned discarded the intermediate pictures.
The window stays open by default. A bounded four-field window run with
SDL's dummy video and audio drivers produced four field callbacks and
2,940 stereo sample frames at 44.1 kHz.

The readable GDFS layer had drifted from the retail instructions.

| Entry | Retail behavior restored |
|---|---|
| `0x0c034a20` | Increment the counter via the literal at `0x0c034a5c`, load the object separately via `0x0c034a48`, and preserve PR across `bra 0x0c035238`. |
| `0x0c0357bc` | `bf 0x0c0357dc` continues when the halfword at record `+0x48` is nonzero. A zero halfword returns `-10`. |
| `0x0c0355a0` | `bt 0x0c0355c4` returns when the halfword at `+0x48` is zero. The nonzero path clears the halfword and calls `0x0c035a4e` first if the state is 2. |

`tools/sh4_linear.py` disassembles these ranges from the game's identity
image. The stalled build issued command 24 repeatedly with no DMA reads
through field 160. The corrected build issued the first DMA read by field
23 (FAD `0xb06e`, one sector, destination `0x0c2a6300`), followed by the
root directory, `/SNDDRV.BIN`, and the opening's early resource set through
`/ROB_ALP.TEX` at FAD `0x6c1d3`.
`tools/boot_reads.py --reference-format sdl` matches the first 22 reads
against `build/gdtrace260.log` on FAD, sector count, byte count and RAM
destination. This checks the restored disc-read sequence against an earlier
SDL run. The 480-field neutral boot still has a black framebuffer at that
checkpoint and emits 352,800 stereo sample frames.

A separate neutral boot using `--assets build/vf3_assets` ended normally at
field 1,450. It requested `CP_LOGO.BIN` at FAD `0x68ec9` and reached the
attract render stream by field 991. The bounded run wrote 1,065,750 stereo
sample frames, all zero. The Flycast AICA capture through TA index 220 holds
619,084 stereo sample frames and peaks at 25,719. Over the same number of
samples at the start of each WAV, 167,962 frames differ. The port remains
silent even after reaching the attract scene.

The cold boot ARM7 trace publishes `INIT` and reports zero keyed channels
at field 120. The `VF3_REAL_IO=1` control loads the first `COIN.BIN` request
after the same firmware startup but follows a different disc-read sequence.
It is a diagnostic control. See `docs/re/arm7_audio_conclusion.md` for the
earlier firmware, voice FIFO and mixer investigation.

## Reproduction

```powershell
cmake --build build --target vf3sdl vf3loadercheckdispatch vf3nativemotionstate vf3nativestatechecker

$env:VF3_GDTRACE = '1'
$env:VF3_TALOG = '1'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 480 --headless --fps 0 `
    --dump-frame extract/analysis/intro_sdl480.ppm --wav-out extract/analysis/intro_sdl480.wav `
    2> extract/analysis/intro_sdl480.log

python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 480 --pvr-checkpoint 130 --pvr-checkpoint 220 `
    --reference-rgb --reference-pcm --timeout 35 `
    --out extract/analysis/intro_flycast480
```

REIOS skips the real BIOS swirl in the reference executable. TA capture
index 480 from this cold boot contains 10,362 blocks and 342 primitives. Replaying
those commands with the captured PVR state identifies the attract shot with
Akira and the Press Start overlay. `--reference-rgb` records actual OpenGL
output independently of the port's rasterizer. Raw OpenGL images are
bottom-up. The raw video advances on swaps and the instrument marks the
TA stream on `TA_LIST_INIT`. The SDL field count advances on VBlank.
Matching images with `tools/port_frame_match.py --flip-ref`
does not establish timing parity. An exact comparison needs matching scene
state, field indices, scanout pixels, and PCM for the opening.

The reference hook in `tools/refemu/vf3dump.c` now records SH-4 cycles in
the marker's unused words. Inspect them with `python tools/ta_split.py
<reference_ta.bin> 0 20 100 300 480 --list`. For example, reference index
100 is at cycle 1,693,196,736, so index 100 cannot stand in for the 100th
VBlank. Index 480 is at cycle 5,433,273,216. Decode the actual scanout from
that checkpoint with `python tools/pvr2_scanout.py <reference_pvr.bin.480>
<scanout.ppm> --png`. The read registers select a 640x476 scanout showing
Akira and the Press Start overlay. The port's TA rasterizer uses a 640x480
target. The reference scanout selected by the read registers has 476 lines.

In the logo, pixel `(320, 80)` is RGB `(248, 252, 248)` in the actual Flycast
scanout and `(255, 255, 255)` in the original SDL export. The port now uses
the RGB565 `FB_R_CTRL` concatenation bits to expand 16-bit colors for both
SDL and PPM. Replaying the reference's index 85 TA stream through this
conversion yields `(248, 252, 248)` at that point. The SDL neutral boot
shows the logo at field 880 with a list-init cycle of 2,933,495,949. The
Flycast logo is visible at index 85 with cycle 1,643,150,656. Neither picture
alone identifies the first frame of the matching logo phase.

`VF3_TALOG=1` logs each SDL `TA_LIST_INIT` with the latest modeled slice
clock and SDL field index. The SDL samples have slice resolution.

The cold REIOS scanouts give these visual checkpoints for matching scene
state. Indices refer to `TA_LIST_INIT`, and cycles come from the SH-4 scheduler.

| Index | SH-4 cycles | Captured scanout |
|---|---:|---|
| 40 | 1,493,014,208 | SEGA Presents fading in |
| 85 | 1,643,150,656 | SEGA Presents fully visible |
| 130 | 1,793,288,000 | SEGA Presents, identical to index 85 |
| 175 | 2,327,108,224 | Wide shot of the wall arena with Press Start |
| 220 | 2,807,546,112 | Akira close-up with Press Start |

`tools/pcm_wave_diff.py` compares windows from the SDL and Flycast WAVs.
Its separate sample offsets allow matching an established common event
when the two output clocks have different origins.

## Opening timer and GD-ROM clock

The SDL poll-clock baseline and the cold Flycast REIOS run issue the same
first 46 DMA requests by FAD, sector count, byte count and RAM destination.
Between `ROB_ALP.TEX` (`0x6c1d3`) and `CP_LOGO.BIN` (`0x68ec9`), Flycast
advances from cycle 878,638,656 to 909,357,568 (about nine NTSC fields).
The SDL poll-clock baseline advances by about 786 fields. Both scene traces
show the title dispatcher starting with a countdown of 3. SDL then writes
`0x300` at the retail instruction `0x0c07c3b2`. The VMU status gate
`0x0c07c334` returns `0x80` because `0x0c0a1f50` reports `4` on the first
check, when the VMU read chain is still in flight. After the VMU probe,
later polls of the same gate return zero. Flycast keeps the countdown on
the 3, 2, 1, 0 path and has `1, 1` in the status halfwords at `0x0c19c6a0`
at the first check. Its captured `r0` is zero at `0x0c07c3aa`, just after
the status gate returns.

Flycast REIOS schedules the DMA in batches of at most five sectors. It
uses 1,000,000 SH-4 cycles while more than five sectors remain and two
cycles per byte for the final batch. The SDL host now advances this schedule
from its frame-event clock. Repeated BIOS status polls observe the current
state. `vf3gdrom` checks deadlines and bytes for both transfer batches. The
SDL clock is still quantized to the host's instruction slices, whose cycle
cost uses `VF3_CYCLES_PER_INSN_Q16`.

The run with the cycle clock returns zero at the first VMU gate and
reaches `CP_LOGO.BIN` at field 89. The write of `0x300` disappears. The
first 23 DMA requests through `CP_LOGO.BIN` still match the reference.
`ROB_ALP.TEX` to `CP_LOGO.BIN` takes 29,104,352 modeled cycles versus
30,718,912 reference cycles, a difference of about half an NTSC field.
The completed 260-field run matches all 42 DMA requests through
`/MTAKIWOL.BIN` and reaches scene 3, sub-state 3, countdown 128 at field
258. Flycast reaches that state at TA index 21.

For the earlier SDL color capture at field 880, `pvr2_frame_diff.py
--overlap` reports 18,753 differing pixels (6.1558%) on the 640×476 region
shared with Flycast index 85. This spatial comparison still shows a
difference after RGB565 concatenation was corrected. Flycast indices 85
and 130 have identical scanouts.

At the start of the fade, SDL field 260 and Flycast TA index 23 capture
the result around countdown 126. The SDL baseline is darker. To isolate
the PVR2 renderer, replay the recorded Flycast index 22 command stream
and register/VRAM snapshot directly. The ISP background tag `0x01000000`
names an untextured surface at VRAM parameters `0x000000`. Its three
packed vertex colors are each `0x00ffffff`; the prior marker selects
black vertices. The renderer now draws a constant-color opaque ISP
background plane before the TA primitives. On the shared 640×476 region,
the replay of index 22 against scanout 23 changes from 304,640 to 5,833
differing pixels. The remaining maximum channel difference drops from
252 to 8. This check holds the inputs constant and leaves the scanout
dimensions and the live SDL presentation to verify separately.

```powershell
python tools/pvr2_scanout.py `
    extract/analysis/vf3_intro_keyon_aram_ref/reference_pvr.bin.22 `
    extract/analysis/vf3_intro_keyon_aram_ref/scanout22.ppm --background
python tools/pvr2_render_frame.py `
    extract/analysis/vf3_intro_keyon_aram_ref/reference_ta.bin 22 `
    extract/analysis/vf3_intro_keyon_aram_ref/reference_pvr.bin.22 `
    --out extract/analysis/vf3_intro_keyon_aram_ref/bg22
python tools/pvr2_frame_diff.py extract/analysis/vf3_intro_keyon_aram_ref/bg22.ppm `
    extract/analysis/vf3_intro_keyon_aram_ref/scanout23.ppm --overlap
```

```powershell
$env:VF3_GDTRACE = 'dma'
$env:VF3_TALOG = '1'
$env:VF3_WATCHW = '0c29b870'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 260 --headless --fps 0 `
    --wav-out extract/analysis/vf3_intro_timed_sdl.wav `
    2> extract/analysis/vf3_intro_timed_sdl.log

python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 40 --reference-gd --reference-title `
    --reference-state-pc 0x0c07c3a2 --reference-state-pc 0x0c07c3aa --timeout 16 `
    --out extract/analysis/vf3_intro_vmu_timing_ref

python tools/state_ram.py `
    extract/analysis/vf3_intro_vmu_timing_ref/reference_state.bin.0c07c3ac --registers

python tools/boot_reads.py --reference-format reios --port-format clocked `
    extract/analysis/vf3_intro_vmu_timing_ref/run.log extract/analysis/vf3_intro_timed_sdl.log
```

The cold Flycast PCM capture reports the first channel key-on at sample
451,122, channel 0, AICA address `0x16d95e`, format 2 and loop end 13,774.
This is also the first nonzero PCM frame. The SDL poll-clock trace reaches
field 1,080 with 1,152 total channel-register writes (the same count as at
field 120) and zero active channels. The missing event is upstream of the
mixer in this run. `tools/aica_queue_compare.py --before-key-on` matches all
24 nonzero ring writes before the reference key-on by offset, value and
size. The last is `0x000000a8` at offset `0x45c`, reference sample 444,961.
This establishes identical SH-4 command payloads for this window. It
leaves the driver's inputs and the timing of command handling open.

The first-key-on ARAM capture contains seven complete retail DTPK banks.
The key-on address `0x16d95e` lies within `BGM_VAN.BIN`, which starts at
`0x86e50`. The reference context records at `0xc300` contain pointers,
flags and per-bank metadata. The first three reference mailbox pulses at
`0xb0` last 49, 34 and 29 audio sample periods. In the SDL trace the same
three set/clear pairs each occur within a single host field. The ARM7
currently advances when the host mixes audio at the field boundary while
SH-4 polls can complete the modeled mailbox within a slice.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 220 --pvr-checkpoint 22 --pvr-checkpoint 23 `
    --reference-pcm --reference-keyon-aram --reference-title --reference-gd --timeout 22 `
    --out extract/analysis/vf3_intro_keyon_aram_ref
python tools/aica_queue_compare.py --before-key-on `
    extract/analysis/vf3_intro_keyon_aram_ref/run.log extract/analysis/vf3_intro_aica_trace/boot.log
python tools/oracle/audio_bank_map.py --raw-aram `
    extract/analysis/vf3_intro_keyon_aram_ref/reference_keyon.aram `
    --out extract/analysis/vf3_intro_keyon_aram_ref/banks.json
python tools/aica_state.py extract/analysis/vf3_intro_keyon_aram_ref/reference_keyon.aram `
    --raw --range 0xc300:0xc400
```

## Live host and sound-bus follow-up

The earlier SDL run with field-boundary audio loads the same seven complete retail
DTPK banks at the same offsets as the cold Flycast first-key-on snapshot.
It posts the same 24 command words up to `0xa8` and its 367,500 output
sample frames are silent. The sound RAM data exists, but the driver
context tables differ. The reference registers `0x10000`, `0x1a5b8`, and
`0x4534c` through ARM instructions `0x1118` and `0x112c`, which write both
the bank pointer and its per-slot pointer. The native fallback places some
incorrect bases into the table and leaves the corresponding second
pointers zero.

The clocked path advances the chip every 4535
modeled SH-4 cycles and synchronizes it at sound-bus accesses. ARM reset,
the upload length and mailbox acknowledgments use the live firmware. The
four-field smoke case writes 2943 PCM frames, as derived from the device
clock. Before the ARM bus fix below, this mode diverged after `COIN.BIN`, before
`ANAUNCE.BIN`, and parked during a later render at field 209. In that run
the first mailbox request never reaches the SH-4's `0xb0 = 1` write. The
reference reads `0x18a0` from slot `0x400` at ARM instructions `0x668`
and `0x674`, clears the slot, raises `0xb4` at `0x7f8`, and registers the
bank.

In the 78-field synchronized run, the SH-4 posts the first command at
ARM sample 3,462. The ARM7 first reads it at sample 31,024, after the
SH-4 has already timed out and posted a second command. The dump has two
copies of `COIN.BIN` and leaves the first bank location empty. The isolated
`vf3aicaarm --mailbox` probe reproduces that slow acknowledgment with no
SH-4 host, at sample 30,991. When the probe waits and supplies the bank,
the firmware writes both correct context pointers (`0x10000` and
`0xc000`). The equivalent reference acknowledgment happens about 3,490
sample periods after the firmware publishes `INIT`.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 40 --reference-arm --reference-pcm --timeout 15 `
    --out extract/analysis/vf3_intro_arm_bus_ref
python tools/oracle/arm_trace.py extract/analysis/vf3_intro_arm_bus_ref/reference_arm.bin `
    --address 0xb4 --address 0xc300 --address 0xc320 --address 0xc340 --stores-only

$env:VF3_AICA_CLOCK = '1'
$env:VF3_AICALOG = '1'
$env:VF3_ARMRING = '1'
$env:VF3_GDTRACE = 'dma'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 78 --headless --fps 0 `
    --dump-aram extract/analysis/vf3_intro_arm_first_sdl.aram `
    2> extract/analysis/vf3_intro_arm_first_sdl.log
.\build\vf3aicaarm.exe extract/gamedata/SNDDRV.BIN --mailbox
```

The live field-260 SDL capture with the background-plane port shows
16,902 differing pixels on the 640×476 overlap with Flycast scanout 23
(5.5482%, maximum channel error 32). Its field has 176 TA words, twice the
88-word span for Flycast marker 22. The native run accumulates nested
handler TA writes in the outer run's buffer. The SDL host now reads that
buffer once after the event handlers finish, and copies a standalone
slice's output before an interrupt can reuse it. The new cold capture
delivers 88 words and renders one sprite. Eight of its eleven TA blocks
are byte-for-byte equal to the corresponding Flycast index-23 command
stream, including the fade alpha in the sprite header. Differences remain
in three sprite blocks, including texture address and bottom-edge Y. The
same live SDL capture at field 260 differs in 16,859 pixels (5.5341%),
and the maximum channel error drops from 32 to 16.

```powershell
python tools/ta_split.py extract/analysis/vf3_intro_ta_once_sdl.ta 260 `
    --sdl-field-log extract/analysis/vf3_intro_ta_once_sdl.log `
    --out-dir extract/analysis/vf3_intro_ta_once_diff
python tools/ta_split.py extract/analysis/vf3_intro_keyon_aram_ref/reference_ta.bin 23 `
    --out-dir extract/analysis/vf3_intro_ta_diff
python tools/ta_block_diff.py extract/analysis/vf3_intro_ta_diff/ta_fr23.bin `
    extract/analysis/vf3_intro_ta_once_diff/ta_field260.bin --words
```

## ARM RAM mirrors and the first attract sequence

Flycast's ARM bus masks the address to 24 bits and maps accesses below
`0x800000` into the 2 MiB sound RAM. At firmware PC `0x0988`, the boot
scan reads `0x42`, `0x00`, and `0x80` from `0x200000`, `0x200040`, and
`0x200080`. The port had decoded those mirrored addresses as MMIO. It now
uses the same RAM aperture, aligned halfword access and rotated word
loads as the reference bus.

| Event relative to firmware `INIT` | Flycast audio samples | Native audio samples |
| --- | ---: | ---: |
| First ring cursor advance, PC `0x0698` | 3471.09 | 3471 |
| First mailbox readiness, PC `0x07f8` | 3490.05 | 3490 |

Both traces contain 3,154 ARM stores from `INIT` through readiness. The
previous native interval was 28,465 sample periods. In the corrected SDL
boot, the firmware fills the context table itself, and all seven DTPK
banks match the reference first-key-on ARAM capture in content and address.
The first 45 GD requests also agree in FAD, count and destination. The
elapsed clocks from the first through the last matching request still
differ (2,432,200,064 in Flycast and 1,725,058,390 in SDL).

`tools/title_timing_compare.py` uses the first occurrence of each common
sub-state with a matching entry countdown. Measured between those scene
transitions, the logo fade itself is within 139,633 SH-4 cycles of Flycast.
The surrounding resource-loading phases account for larger offsets.

| Title sub-state transition | Flycast cycles | SDL cycles |
| --- | ---: | ---: |
| 2 → 3, first logo fade frame | 523,811,008 | 567,151,912 |
| 3 → 4, fade countdown ends | 427,055,552 | 427,195,185 |
| 4 → 5, attract scene begins | 170,157,120 | 157,010,320 |

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 40 --reference-arm --reference-arm-read-pc 0x988 `
    --timeout 15 --out extract/analysis/vf3_intro_arm_mirrors_ref
python tools/oracle/arm_trace.py extract/analysis/vf3_intro_arm_mirrors_ref/reference_arm.bin `
    --pc 0x988 --limit 7
.\build\vf3aicaarm.exe extract/gamedata/SNDDRV.BIN --mailbox `
    extract/analysis/vf3_intro_arm_probe_mirrors.bin
python tools/oracle/arm_boot_mailbox.py `
    extract/analysis/vf3_intro_arm_bus_ref/reference_arm.bin `
    extract/analysis/vf3_intro_arm_probe_mirrors.bin --pc 0x698 --pc 0x7f8
```

The 540-field clocked SDL run reached title sub-state 5 and emitted
397,310 PCM frames. Flycast consumes command `0x000000a8` and later
starts channel 0 at bank address `0x16d95e` on PCM frame 451,122.
SDL consumes the same command and clears the voices. Its first nonzero
PCM is at frame 395,956 after a later command. Each PCM index measures
onset from that recording's own starting point on the SH-4 clock.
The reference reply to `0xa8` stores `0x885dc` at `0xcc60` (ARM PC
`0x69c8`). At `0x6004` it loads the duration `0x008a0000` into `0xcc64`
and `0x5dec` decrements that word. The first channel is configured by
`0x3304` and started by byte writes from `0x1ee0` and `0x1f04`. These
stores provide checkpoints for the native sequencer before it reaches
the mixer.
The clocked path is the SDL default for a cold boot, with
`VF3_AICA_CLOCK=0` available to reproduce the earlier output. Booting from
a RAM snapshot defaults to the earlier behavior because the snapshot
format carries SH-4 registers and main RAM.

```powershell
$env:VF3_AICA_CLOCK = '1'
$env:VF3_GDTRACE = 'dma'
$env:VF3_TALOG = '1'
$env:VF3_AICALOG = '1'
$env:VF3_ARMRING = '1'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 540 --headless --fps 0 `
    --wav-out extract/analysis/vf3_intro_mirrors_sdl.wav `
    --dump-aram extract/analysis/vf3_intro_mirrors_sdl.aram `
    2> extract/analysis/vf3_intro_mirrors_sdl.log
python tools/pcm_wave_diff.py --first-active `
    extract/analysis/vf3_intro_keyon_aram_ref/reference_aica.wav `
    extract/analysis/vf3_intro_mirrors_sdl.wav
python tools/title_timing_compare.py extract/analysis/vf3_intro_keyon_aram_ref/run.log `
    extract/analysis/vf3_intro_mirrors_sdl.log
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 155 --reference-title --reference-arm `
    --reference-arm-window 2017700000 2054000000 --timeout 18 `
    --out extract/analysis/vf3_intro_arm_bgm_window_ref
```

## First logo sprite inputs

At the common title countdown of 126, Flycast TA index 23 and clocked
SDL field 268 both contain eleven 32-byte blocks. Eight are identical.
The overlap against Flycast scanout 23 is 640×476, with 16,859 differing
pixels and a maximum channel difference of 16. The SDL field uses texture
control word `0x000aa810`, top Y `0.0`, and bottom Y `494.07`. The Flycast
field uses `0x000be010`, top Y `8.0`, and bottom Y `486.75`.

The Flycast snapshot at DMA start (`0x0c063158`) contains the retail
sprite in RAM at `0x0cc5e800`. A store-queue trace attributes its three
32-byte bursts to `0x0c03fa86`, `0x0c03fad4`, and `0x0c03fad8` inside
`0x0c03f830`. The observer logs the post-fetch PCs. When the port runs
`0x0c03f830` from the reference entry registers and RAM, it produces the
same texture word and Y coordinates as the reference. The three unused
trailing header words reflect earlier store-queue contents.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 27 --reference-title --reference-state-ta 23 `
    --reference-state-pc 0x0c03f830 --reference-state-pc 0x0c03fad8 `
    --timeout 20 --out extract/analysis/vf3_intro_sprite_inputs_ref
$env:VF3_WATCHW = '0cc5e800,60'
.\build\vf3.exe extract/analysis/vf3_intro_sprite_inputs_ref/reference_state.bin.0c03f832 `
    --entry 0x0c03f830 --gbr 0x0c16b880 `
    --peek 0x0cc5e80c --peek 0x0cc5e828 --peek 0x0cc5e840
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 26 --reference-title --reference-write-range 0x0cc5e800 0x60 `
    --timeout 20 --out extract/analysis/vf3_intro_sprite_sq_ref
```

## Composite video input

The SDL RAM dump at field 268 and the Flycast state at the corresponding
logo both use sprite header table entry `0x0c2e2320`. Their logo object at
`0x0c22b864` differs at `+0x18` (zero in SDL, 8.0 in Flycast) and at
`+0x24` (the vertical extent). The writer is the retail helper
`0x0c07b35c`, which reads the display scale and offset.

In the Flycast boot, the game writes a vertical scale of 1.25 and an
offset of 8.0 at `0x0c09589e` and `0x0c0958a4`. Its initialization at
`0x0c09576c` calls `0x0c0a1294` and stores the result at `0x0c29b96c`.
The cable detect routine `0x0c037882` reads bits 8–9 of BSC PDTRA
(`0xff800030`). Flycast defaults to cable value 3 for composite. The
SDL model had returned only the port's stored output bits, selecting the
VGA branch and leaving vertical scale 1.29 and offset zero. The model
now supplies the composite input pins and lets the retail initializer
choose the transform. Running the captured `0x0c0a1294` entry through
the native bus produces `0x0300` for cable detection and `9` as the
retail video mode result, matching the Flycast capture.

The second cold capture confirms the assembled sprite's top and bottom
Y words are now `0x40ffffff` and `0x43f35fff` at countdown 126, the same
bits as Flycast. Ten of eleven TA blocks match. The remaining block
contains the texture control word and the unused header words.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 7 --reference-title `
    --reference-state-pc 0x0c0a1294 --reference-state-pc 0x0c0a12be `
    --reference-state-pc 0x0c09588e --reference-state-pc 0x0c0958aa `
    --timeout 16 --out extract/analysis/vf3_intro_cable_ref
python tools/boot_video_probe.py extract/analysis/vf3_intro_cable_ref
$env:VF3_TALOG = '1'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 272 --headless --fps 0 `
    --ta-out extract/analysis/vf3_intro_composite_sdl.ta `
    --dump-ram extract/analysis/vf3_intro_composite_sdl.ram `
    --dump-frame extract/analysis/vf3_intro_composite_sdl.ppm `
    2> extract/analysis/vf3_intro_composite_sdl.log
```

## Holly system-bus revision and texture placement

The composite-mode run still wrote logo TCW `0x000aa810`. The reference
copy at `0x0c038a40` reads `0x000be010` from its texture table. The
allocation diverges during video initialization. Retail code checks
`SB_SBREV` (`0xa05f689c`) at `0x0c0390fc`, and the value `0x0b` from the
Flycast reset model selects the configuration at `0x0c03992a`. The SDL
device returned zero for this register. The model now returns the
Dreamcast revision and lets the retail allocator choose its layout.

That configuration also polls `SPG_STATUS` at `0x0c060710`–`0x0c06071c`
until the beam crosses line zero. The cold SDL path supplies a moving
beam position from the slice clock and the PVR timing registers. The PVR
reset values for `SPG_VBLANK_INT`, `SPG_LOAD`, and `SPG_VBLANK` are
`0x00150104`, `0x01060359`, and `0x01500104`, respectively, from Flycast's
reset model. The first 28 SDL fields now reach the retail allocations
`0x000ea000`, `0x000af800`, and `0x004e67c0` at `0x0c16ced8`,
`0x0c16cecc`, and `0x0c16cef0`, matching the reference.

At logo countdowns 127, 126 and 64, SDL fields 267, 268 and 330 match
Flycast TA frames 23, 24 and 86 in all eleven 32-byte blocks. Frame N
from `ta_split.py` contains the commands sent after marker N−1. The
title log records the game state at that starting marker. The scanout
snapshot with suffix `.23` was taken as another list began and shows
the earlier fade level (`0x05ffffff`, TA frames 21–22). Snapshot `.25`
shows the fade level for TA frames 23–24 (`0x0dffffff`). Comparing to
snapshot `.23` overstated the remaining raster differences.

The reference sets `FB_W_CTRL=0x00000009` for RGB565 with 4×4 dithering.
Matching that mode, keeping the full bilinear result through shading, and
rounding to the 8-bit color target before RGB565 writeback reduce the
error against scanout `.25` from 8,198 to 167 pixels. The maximum channel
error is 8. The earlier fade level differs at 78 pixels with a maximum
error of 4. The fully visible logo differs at 454 pixels with a maximum
error of 8 at reference snapshots `.85` and `.130`. These measurements
replay the matching TA commands with the
reference VRAM and PVR registers. The SDL presentation and PPM export
take the active scanout dimensions from `FB_R_SIZE` and the field layout
instead of using the full 640×480 raster target. The logo is 640×476.

```powershell
python tools/ta_split.py extract/analysis/vf3_intro_holly_full_sdl.ta 268 `
    --sdl-field-log extract/analysis/vf3_intro_holly_full_sdl.log `
    --out-dir extract/analysis/vf3_intro_holly_diff
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 27 --pvr-checkpoint 23 --pvr-checkpoint 25 `
    --reference-title --timeout 19 --out extract/analysis/vf3_intro_scanout_phase_ref
$ref = 'extract/analysis/vf3_intro_scanout_phase_ref'
python tools/ta_split.py "$ref/reference_ta.bin" 24 --out-dir "$ref"
python tools/ta_block_diff.py "$ref/ta_fr24.bin" `
    extract/analysis/vf3_intro_holly_diff/ta_field268.bin --words
python tools/pvr2_scanout.py "$ref/reference_pvr.bin.25" "$ref/scanout25.ppm"
.\build\vf3pvr.exe extract/analysis/vf3_intro_holly_diff/ta_field268.bin `
    "$ref/reference_pvr.bin.25" extract/analysis/vf3_intro_holly_diff/raster23.ppm --scanout
python tools/pvr2_frame_diff.py extract/analysis/vf3_intro_holly_diff/raster23.ppm `
    "$ref/scanout25.ppm" --period 4
```

### Cold SDL scanout at countdown 126

Before correcting `TA_ITP_CURRENT`, the cold boot's field 268 had the
same 352 TA bytes as Flycast frame 24 and the same 524,288 bytes of logo
texture at VRAM64 `0x5f0080`. The direct SDL output still differed from
Flycast scanout `.25` at 13,658 of 304,640 pixels, with a maximum channel
error of 20.

Flycast checkpoints `.25` and `.26` select different parameter banks.
The SDL VRAM, replayed with `.26` registers and the same TA words,
produces the same raster as the offline comparison using `.25` with
Flycast VRAM. This checks the contents used by the draw in isolation
from the SDL host's per-field register state and presentation. An SDL
checkpoint then showed `PARAM_BASE=0x00400000` with a zero-filled
background parameter in that bank. The program blends over the
previous image when the model cannot decode that parameter.

The SDK reads `TA_ITP_CURRENT` at `0x0c063fc0` and copies 48 words
starting at `0x0c064016` to the selected 32-bit VRAM address. At the
Flycast write-loop checkpoint, `r4=0x00400000` and `r2=0xa5000000`,
so the loop writes the white background to `0xa5400000`. The SDL
device bus had returned zero at `0xa05f8138` and the 48 words were
written to `0xa5000000` instead. The PVR model now latches
`TA_ISP_BASE` into `TA_ITP_CURRENT` on a `TA_LIST_INIT` strobe, as
Flycast does, and the SDL guest bus exposes the latched value.

The fixed cold boot reaches field 268 with the same `PARAM_BASE` and
`TA_ITP_CURRENT` (`0x00400000`), the same first 128 VRAM64 bytes
covering the interleaved background records, and the full logo texture
still byte-exact. The direct SDL output now differs at 167 of 304,640
pixels, with a maximum channel error of 8.

```powershell
$ref = 'extract/analysis/vf3_intro_scanout_phase_ref'
$sdl = 'extract/analysis/intro_itp268'
$ta = 'extract/analysis/intro_itp268_diff'
$env:VF3_TALOG = '1'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 268 --headless --fps 0 `
    --dump-pvr "$sdl.pvr" --dump-vram "$sdl.vram" --dump-frame "$sdl.ppm" `
    --ta-out "$sdl.ta" 2> "$sdl.log"
python tools/ta_split.py "$sdl.ta" 268 --sdl-field-log "$sdl.log" --out-dir $ta
python tools/pvr2_vram_diff.py "$ref/reference_pvr.bin.25" "$sdl.pvr" `
    --register 0x20 --register 0x138 --range 0 0x80 --range 0x5f0080 0x80000
python tools/pvr2_frame_diff.py "$sdl.ppm" "$ref/scanout25.ppm" --period 4
.\build\vf3pvr.exe "$ta/ta_field268.bin" "$ref/reference_pvr.bin.26" `
    "$sdl.mixed.ppm" --scanout --vram "$sdl.vram"
python tools/pvr2_frame_diff.py "$sdl.mixed.ppm" "$ref/scanout25.ppm" --period 4
.\build\vf3pvr.exe --self-test
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 26 --reference-state-ta 23 `
    --reference-state-pc 0x0c064014 --reference-state-pc 0x0c064022 `
    --reference-title --timeout 17 --out extract/analysis/vf3_intro_bg_param_ref
python tools/state_ram.py `
    extract/analysis/vf3_intro_bg_param_ref/reference_state.bin.0c064016 --registers
```

## First music command

The command `0xa8` enters the AICA mailbox at `0x45c`. From the Flycast
state before this write, the ARM7 firmware reads track word `0x00000034`.
At `0x6020` it sets Z by shifting the high byte, then at `0x6024` uses
`BIC` with S clear. The prior interpreter incorrectly changed NZCV on
that `BIC`, taking the branch at `0x6028` and reaching the stop sentinel
instead of advancing the track. The exact three-instruction firmware
sequence is covered by `vf3arm7`.

Starting from that same captured command and device state, the corrected
firmware keys ten AICA channels in the first 7,500 PCM frames. The first
audible frame is 6,161 frames after the command in both implementations.
The first 6,229 PCM frames are identical, including 68 audible frames.
The fourth, eighth, and tenth channel key-ons arrive one sample earlier
in the SDL model in this replay. A separate cold SDL boot without a clock
override reached the title and produced the first audible stereo frame
at WAV offset 329,664. The reference WAV starts from a different clock
origin. Match the command and scene transitions to compare timing.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 166 --reference-title --reference-pcm `
    --reference-aica-command 0xa8 --timeout 22 `
    --out extract/analysis/vf3_intro_a8_reference
python tools/aica_command_fixture.py extract/analysis/vf3_intro_a8_reference
$ref = 'extract/analysis/vf3_intro_a8_reference'
.\build\vf3aicalive.exe "$ref/command_mixer_fixture.bin" "$ref/command_arm_seed.bin"
python tools/pcm_wave_diff.py --start-a 444961 --frames 6229 --swap-b `
    "$ref/reference_aica.wav" build/native_live.wav
```

Flycast's instrumented WAV and SDL's host WAV both store left then right.
The older mixer-replay fixture and `vf3aicalive` diagnostic WAV use right
then left, so the comparison above swaps the diagnostic channels.

## Transition to the attract scene

The first matching title transition into substate 5 has countdown 1920.
Its TA stream is SDL field 441 and Flycast frame 151. They contain
22,858 and 23,369 blocks respectively. `ta_block_diff.py` aligns 5,781
identical blocks in order. The first omitted reference blocks (12–13)
are vertices of the same strip, with the same `0xe0000160` control word.
The same-position frame pairs 441/151, 442/152, 456/166 and 466/176 each
match their counterpart's primitive count (756, 992, 993 and 753).
Their command streams still differ.

Over the first 16 TA intervals in substate 5, the median Flycast
interval is 13,345,472 SH-4 cycles and the median SDL interval is
3,446,568 modeled cycles. Flycast's VBlank handler at `0x0c063d8a`
and end-of-render handler at `0x0c064324` both see zero at
`0x0c16cc68` and `0x0c16cc6c` in captures after marker 151.
The VBlank handler decrements the first word and reloads it from the
second before each release. These observations rule out a preset
four-field divider in those words during the measured interval.

The capture also exercises 155 modifier-volume parameters in each
of frames 441/151. A modifier-volume list uses 32-byte headers,
regardless of their resemblance to polygon object controls. Each
64-byte vertex parameter carries a triangle, with six ignored words
after its third vertex. The TA decoder now stores the three vertices
together and reports the actual vertex count. The software rasterizer
still skips those triangles during drawing.

The reference trace of word `0xe0000160` locates the first matching
vertex at PC `0x0c056ae4` and the two missing bursts at `0x0c056b22`.
The first call to the strip
builder at `0x0c0568a0` starts with queue cursor `0xe0000160`. From
that same captured register and RAM state, the old port emits 16 of
the 34 reference blocks. The third vertex writer at `0x0c056b20`
starts with `pref @r12`. Restoring that instruction flushes the previous
slot before preparing the next one. The captured strip now emits all
34 blocks byte for byte. The flat-RAM and store-queue variants of the
helper are tested in `vf3nativepushoffset`. Its mutation gate catches
11 of 11 changes, including removal of the queue flush.

The cold boot with both fixes produces 23,360 blocks in field 441,
502 more than before and nine fewer than Flycast's matching-position
frame 151. The byte-identical prefix grows from 12 to 68 blocks. Field
442 produces 23,263 blocks against 23,342 in Flycast frame 152. Both SDL
fields now have four completed lists and zero invalid TA blocks.

The field-442 SDL image exactly matches the software rasterizer's image
when it replays Flycast frame 152 with reference PVR checkpoint `.154`.
Both differ from the Flycast scanout at that checkpoint in 21,713 of
304,640 pixels. With an eight-level per-channel tolerance there are
1,814 differences. The measured pixel gap in this sample persists with
Flycast commands and VRAM supplied directly to the rasterizer.

```powershell
$ref = 'extract/analysis/vf3_intro_keyon_aram_ref'
$ta = 'extract/analysis/vf3_intro_holly_diff'
python tools/title_timing_compare.py "$ref/run.log" `
    extract/analysis/vf3_intro_fixed_arm_sdl.log --cadence 5
python tools/ta_block_diff.py "$ta/ta_fr151.bin" "$ta/ta_field441.bin" --limit 8 --words
.\build\vf3ta.exe --self-test
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 158 --reference-title --reference-state-ta 151 `
    --reference-state-pc 0x0c063d88 --reference-state-pc 0x0c064322 `
    --reference-write-range 0x0c16cc68 8 --timeout 28 `
    --out extract/analysis/vf3_intro_attract_irq_ref
python tools/state_ram.py `
    extract/analysis/vf3_intro_attract_irq_ref/reference_state.bin.0c063d8a 0x0c16cc68 8
$strip = 'extract/analysis/vf3_intro_first_strip_ref'
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 152 --reference-title --reference-state-ta 150 `
    --reference-state-pc 0x0c0568a0 --reference-state-pc 0x0c056aa0 `
    --reference-ta-word 0xe0000160 --timeout 18 --out $strip
python tools/ta_split.py "$strip/reference_ta.bin" 151 --out-dir $strip
$env:TICK_QACR0 = '0x10'
$env:TICK_QACR1 = '0x10'
.\build\vf3.exe "$strip/reference_state.bin.0c0568a2" --entry 0x0c0568a0 `
    --ta-out "$strip/tri_strip_fixed.bin"
python tools/ta_block_diff.py "$strip/ta_fr151.bin" "$strip/tri_strip_fixed.bin" --reference-span 11 45
```

```powershell
$ref = 'extract/analysis/vf3_intro_attract_scanout_ref'
$sdl = 'extract/analysis/intro_attract_sq442'
$ta = 'extract/analysis/intro_attract_sq_diff'
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 155 --pvr-checkpoint 154 `
    --reference-title --timeout 25 --out $ref
$env:VF3_TALOG = '1'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 442 --headless --fps 0 `
    --dump-pvr "$sdl.pvr" --dump-frame "$sdl.ppm" --ta-out "$sdl.ta" 2> "$sdl.log"
python tools/ta_split.py "$sdl.ta" 441 442 --sdl-field-log "$sdl.log" --out-dir $ta
python tools/ta_split.py "$ref/reference_ta.bin" 151 152 --out-dir $ref
python tools/ta_block_diff.py "$ref/ta_fr151.bin" "$ta/ta_field441.bin" --limit 4
python tools/pvr2_scanout.py "$ref/reference_pvr.bin.154" "$ref/scanout154.ppm"
.\build\vf3pvr.exe "$ref/ta_fr152.bin" "$ref/reference_pvr.bin.154" "$ref/raster152_154.ppm" --scanout
python tools/pvr2_frame_diff.py "$sdl.ppm" "$ref/raster152_154.ppm"
python tools/pvr2_frame_diff.py "$sdl.ppm" "$ref/scanout154.ppm" --tolerance 8
```

## Pairing repeated callback states

`flycast_capture.py --reference-state-pc` records the first hit of each target.
That can pair unrelated calls when a caller return PC is reused. For the intro
selector at `0x0c0c61a8` and its return at `0x0c096fe0`, capture both PCs in one
run and pair their register snapshots by PR and stack pointer:

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c0c61a8:1:0:1 `
    --reference-state-pc-series 0x0c096fe0:1:0:1 `
    --reference-title --timeout 60 --out extract/analysis/intro_service_pair_series
```

`EVERY:SKIP:NORAM` controls the repeated-PC capture; `NORAM=1` keeps these
pairing snapshots small. Omit the final `:1` to retain full RAM at each hit.
The selector's `0x0c0406b2` dependency polls the AICA ARM7 mailbox. A SH-4
snapshot alone starts the native model with the wrong sound-chip state, so a
replay from it cannot establish the helper's return value. Capture and seed
the serialized AICA state at the helper entry as well:

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc 0x0c0406b2 --reference-aica-state-pc 0x0c0406b2 `
    --reference-title --timeout 60 --out extract/analysis/intro_aica_service_state
python tools/aica_state_seed.py `
    extract/analysis/intro_aica_service_state/reference_aica_state.bin `
    --out extract/analysis/intro_aica_service_state/aica_seed.bin
```

The paired capture has entry `0x0c0406b4` and return `0x0c0c621e`, with the
same `PR=0x0c0c621c`; the absolute cycles are 1,955,801,792 and 2,017,898,176
(62,096,384 cycles elapsed). `aica_state_seed.py` extracts the live AICA
registers, ARAM, channels and ARM7 state into a native-tick seed. A SH-4-only
replay still uses the native model's mailbox fallback, so its matching return
registers are not a valid hardware comparison. With the AICA clocked, the
native helper times out with `r0=0xffffff00`; after correcting the ARM seed's
fetch PC and NZCV source, its ARM7 begins at Flycast's saved fetch PC
`0x0988`. The saved `CYCL_CNT` is `0xfffffffc`; the native ARM timeslice phase
is seeded from its negation because Flycast adds the sample budget and
dispatches while positive, while the native interpreter subtracts the budget
and dispatches while negative. The paired replay still differs in six SH-4
register words and 226 main-RAM bytes.

The earlier diagnosis that the native ARM never reached the queue consumer
was false. It executes `0x0664` and `0x0668`, but reads cursor `0` from ARAM
`0x44` and checks empty slot `0x400`. In the reference ARM trace the first
read of `0x44` returns `0x38`; PC `0x0668` then reads command `0x011100a0`
from `0x438`, PC `0x0688` clears that slot, and PC `0x0698` advances the
cursor to `0x3c`. The SH-4 helper writes `0x18a0` at `0x454`, and the native
replay reproduces that write. Its native ARM first reaches `0x0664` at sample
2576, where the cursor is still zero. The reference trace's first queue
consume is 8,064 SH-4 cycles after the captured helper entry. These timestamps
use different clocks and do not yet establish why the native event sequence
arrives later.

The wider ARM trace starts at cycle `1,955,700,000` and contains 80 bus events.
It reads cursor `0x38` at cycle `1,955,714,432` (87,360 cycles before the
helper entry) and again at `1,955,759,680`; slot `0x438` is still empty on
both reads. At cycle `1,955,809,856` (8,064 cycles after helper entry), the
slot contains `0x011100a0` and the ARM clears it and advances the cursor.
There is no ARM store of `0x38` in this captured interval. However, the AICA
serialization taken at the helper entry reports `0x44=0`. Those two captures
are not cycle-coherent at this word, so the zero-seeded replay cannot explain
the preceding ARM reads. Preserve both observations and resolve the capture
boundary before drawing a timing conclusion.

The full-boot ARM trace locates the earlier cursor advance. At cycle
`1,168,619,648`, PC `0x0664` reads cursor `0x34`, PC `0x0668` reads command
`0x000018a0` from slot `0x434`, PCs `0x0680`/`0x0688` copy and clear that
slot, and PC `0x0698` advances `0x44` to `0x38`. Thus the `0x38` seen later
comes from ordinary ARM queue consumption. The full-boot PCM-enabled SH-4
queue log records one SH-4 write to `0x44` (zero at PC `0x0c040512`); the
ARM bus trace has no later store that clears the cursor. Together those logs
show that the helper-entry AICA serialization is not a cycle-coherent seed
for the live ARM queue state.

`tools/oracle/aica_seed_from_arm_trace.py` repairs only a RAM word whose value
is read identically on both sides of the seed cycle and has no intervening
ARM store. At cycle `1,955,801,792`, the reads at `0x44` bracket the helper
state with `0x38`; the generated seed therefore restores that measured word.
By itself, that seed correction still returns `r0=0xffffff00` with six SH-4
register differences and 226 RAM bytes different. The helper's entry snapshot
is not cycle-coherent with the running queue; use the ARM bus trace for the
live cursor and command sequence.

The readable C producer at `0x0c040f1e` already replays to `0x0c040c6e` with all
37 registers and the full 16 MiB SH-4 RAM matching the Flycast return state; it
records one AICA device write and no unowned calls. This proves the producer's
SH-4-visible behavior for that capture. The initial AICA command probe stopped
at the first word (`0x011100a0` at `0x438`) and therefore omitted the six later
words in the same SH-4 burst. The helper consumed the first word but then
timed out on that incomplete seed.

`vf3DumpAicaQueueWrite` now serializes the AICA state after `WriteMemArr`, and
`--reference-aica-command-offset` selects which duplicate word occurrence to
capture. Targeting `0x071100a0` at `0x450` captures the complete burst:
`0x011100a0` through `0x071100a0` at `0x438..0x450`, with cursor `0x38`.
Seeding the helper from this state changes the result to `r0=0`, with all 37
SH-4 registers equal to the Flycast return snapshot. The full 16 MiB RAM still
has 216 differing bytes, beginning in the `0x0c00e000` work area. The native
ARM trace matches 105,975 consecutive reference writes from the aligned capture
window; it diverges near the tail and records 106,277 writes versus 110,406 in
the reference window. This is a successful helper return with a remaining RAM
and late ARM-event mismatch, not proof of full intro parity.

The runtime-loaded helper at `0x0c0406b2` and its channel validator at
`0x0c040154`, DMA submitter at `0x0c0400c0`, DMA-busy poll at `0x0c04013c`,
and channel setup at `0x0c040222` now have readable C mirrors. The validator
checks the four-byte descriptor tag, channel slot, AICA free-memory limit,
and shared busy flag while preserving its 32-byte guest stack frame. The
submitter programs the three AICA DMA registers and retries the command queue
with the retail `0x00400000` limit. Channel setup updates the sound-memory
allocator and per-channel tables, programs the selected AICA register, and
returns the allocated start and size. The parent charges each recovered SH-4
instruction to the native tick budget; without that charge, its AICA status
poll timed out because the sound model did not advance.

Replaying the captured tick now returns with `r0=0` and all 37 SH-4 registers
equal. The native ARM trace emits 106,277 writes against 110,406 in the
reference window; the ordered prefix matches for 105,975 writes before the
same late ARM path divergence. The full 16 MiB RAM comparison remains at 216
differing bytes. The outer readable port therefore improves the source track
without resolving the ARM schedule or main-RAM mismatch. Keep the
trace-bracketed cursor correction confined to the replay fixture.

The producer capture and native replay used for this check are reproducible
with:

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc 0x0c040f1e --reference-state-pc 0x0c040f50 `
    --reference-title --reference-pcm --timeout 60 `
    --out extract/analysis/intro_aica_producer_states
python tools/state_ram.py `
    extract/analysis/intro_audio_queue_pair/reference_state.bin.0c040c70 `
    --dump-ram extract/analysis/intro_audio_queue_pair/expected_return.ram
.\build\vf3.exe `
    extract/analysis/intro_aica_producer_states/reference_state.bin.0c040f20 `
    --entry 0x0c040f1e --stop 0x0c040c6e `
    --expect extract/analysis/intro_audio_queue_pair/expected_return.ram
```

Capture the full queue burst after the last store, while also pairing the
helper entry with the return that has the same PR. The reference hook writes
the command-state snapshot after the selected AICA RAM store:

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc 0x0c0406b2 --reference-state-pc 0x0c0c621c `
    --reference-aica-state-pc 0x0c0406b2 `
    --reference-pcm --reference-title `
    --reference-aica-command 0x071100a0 --reference-aica-command-offset 0x450 `
    --timeout 60 --out extract/analysis/intro_aica_queue_burst_pair
python tools/aica_state_seed.py `
    extract/analysis/intro_aica_queue_burst_pair/reference_aica_command.bin `
    --command-state --out extract/analysis/intro_aica_queue_burst_pair/aica_seed.bin
python tools/aica_state_seed.py `
    extract/analysis/intro_aica_queue_burst_pair/reference_aica_command.bin `
    --command-state --inspect-ram 0x44 --inspect-ram 0x438 --inspect-ram 0x43c `
    --inspect-ram 0x440 --inspect-ram 0x444 --inspect-ram 0x448 `
    --inspect-ram 0x44c --inspect-ram 0x450
cmake --build build --target vf3introaicadispatch
.\build\vf3introaicadispatch.exe `
    extract\analysis\intro_aica_queue_burst_pair\aica_seed.bin `
    extract\analysis\intro_aica_queue_burst_pair\reference_state.bin.0c0406b4 `
    extract\analysis\intro_aica_queue_burst_pair\reference_state.bin.0c0c621e
python tools/oracle/arm_write_compare.py `
    extract/analysis/intro_audio_helper_arm_full/reference_arm.bin `
    build/intro_aica_native_writes.bin `
    --cycle-range 1955804928 2017899000
```

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc 0x0c0406b2 --reference-state-pc 0x0c0c621c `
    --reference-aica-state-pc 0x0c0406b2 `
    --reference-title --timeout 60 --out extract/analysis/intro_audio_helper_pair
python tools/aica_state_seed.py `
    extract/analysis/intro_audio_helper_pair/reference_aica_state.bin `
    --out extract/analysis/intro_audio_helper_pair/aica_seed.bin
python tools/oracle/aica_seed_from_arm_trace.py `
    extract/analysis/intro_audio_helper_arm_boottrace/aica_seed.bin `
    extract/analysis/intro_audio_helper_arm_boottrace/reference_arm.bin `
    --cycle 1955801792 --offset 0x44 `
    --out extract/analysis/intro_audio_helper_arm_boottrace/aica_seed_bracketed.bin
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-title --reference-arm `
    --reference-arm-window 0 1955812000 --reference-pcm --timeout 60 `
    --out extract/analysis/intro_audio_helper_arm_boottrace
python tools/oracle/arm_trace.py `
    extract/analysis/intro_audio_helper_arm_boottrace/reference_arm.bin `
    --cycle-range 1168600000 1168630000
cmake --build build --target vf3introaicadispatch
.\build\vf3introaicadispatch.exe `
    extract/analysis/intro_audio_helper_pair/aica_seed.bin `
    extract/analysis/intro_audio_helper_pair/reference_state.bin.0c0406b4 `
    extract/analysis/intro_audio_helper_pair/reference_state.bin.0c0c621e
```

### Runtime-loaded sound-driver code

The helper at `0x0c0406b2` is copied into RAM at runtime and is absent from
the identity image. `tools/state_sh4dump.py` disassembles such code from a
captured RAM pair using the shared SH-4 decoder:

```powershell
python tools/state_sh4dump.py `
    extract/analysis/intro_aica_queue_burst_pair/reference_state.bin.0c0406b4 `
    0x0c04013c --count 12
```

That helper reads AICA status at `0xa0800098` and returns its nonzero test in
`r0`. `vf3_audio_dma_busy_c` is the readable mirror, dispatched at
`0x0c04013c`. `0x0c040154` is mirrored by
`vf3_audio_channel_check_c`: the runtime code compares a four-byte descriptor
tag, rejects channel slots already in use, checks the requested byte count
against AICA free memory, and returns an error while the shared DMA flag is
set. It preserves the runtime's 32-byte guest stack frame. Replaying the
paired burst capture with both readable routes returns at `0x0c0c621c` with
all 37 SH-4 register words equal to Flycast, but the full 16 MiB RAM comparison
remains at 216 differing bytes and the ordered ARM trace still diverges after
105,975 writes. The submitter at `0x0c0400c0` programs the AICA source, size,
and control registers, then retries the `0x002000a0` queue command up to the
observed counter limit. The setup helper at `0x0c040222` mirrors the runtime's
allocator: it updates `0x0c19e228`, selects a start from the active channel
tables at `0x0c19e310/314/318` (or the base at `0x0c19e21c`), advances later
channel offsets, writes `0xa0800060 + channel*4`, and returns the start while
storing the accumulated size through `r7`. The parent `0x0c0406b2` now mirrors
the complete request path and charges its SH-4 instruction count so AICA
status polls advance the native sound model.

### Cold SDL reaches the title logo

The 110-frame log appeared to stall after field 96, when TA lists stop during
scene 3 / sub-state 2. It was an incomplete boot: the game was still loading
the title and attract resources. The 260-frame RAM snapshot has the
`MTAKIWOL.BIN` request active at FAD `0x7133d`, with 84 of 829 sectors left.
The reusable `VF3_GDPROGRESS=1` trace shows the drive clock matching the host
frame clock exactly and the request completing at frame 270. TA resumes at
frame 276. The earlier adapter-bypass experiment did not change the cutoff
because the scene was waiting on this file load, not stuck in the scene
dispatcher.

At SDL frame 300, the retail state is 3 / sub-state 3 / countdown 94, matching
Flycast TA index 55 exactly. SDL emits 88 TA words, one render start and
302,080 pixels. The matching Flycast scanout is 640x476; direct frame
comparison reports 15,057 of 304,640 differing pixels (4.9426%), with maximum
channel error 8. The two captures and the raw comparison are under
`extract/analysis/intro_sdl300*` and
`extract/analysis/intro_flycast_title55/scanout55.ppm`.

Reproduce the SDL checkpoint and periodic drive measurements with:

```powershell
$env:VF3_GDPROGRESS = '1'
$env:VF3_TALOG = '1'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 300 --headless `
    --dump-ram extract/analysis/intro_sdl300_ram.bin `
    --dump-frame extract/analysis/intro_sdl300.ppm `
    2> extract/analysis/intro_sdl300.log
```

The matching cold Flycast state and scanout were captured with:

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 55 --reference-rgb --reference-title `
    --timeout 120 --out extract/analysis/intro_flycast_title55
python tools/pvr2_scanout.py `
    extract/analysis/intro_flycast_title55/reference_pvr.bin.55 `
    extract/analysis/intro_flycast_title55/scanout55.ppm --png
python tools/pvr2_frame_diff.py extract/analysis/intro_sdl300.ppm `
    extract/analysis/intro_flycast_title55/scanout55.ppm --period 3
```

This verifies the first title-logo render only. The intro still needs the
remaining title states, attract demo, PCM comparison and the readable-C
dispatch audit. The live AICA caveat above also remains: the isolated
helper's all-register match used a seed captured after command submission and
does not prove the live ARM schedule or audio parity.

### Readable scene event dispatch

The sub-state 4 capture enters `0x0c0c61a8` with selector 28. In its RAM
snapshot, the scene event list at `0x0c1106a8` has `{ data=0x168, type=8 }`
followed by `{ data=0x168, type=28 }`; the current-record word at
`0x0c110594` is zero. The retail function checks the selector table at
`0x0c1025f0`, walks 8-byte records until a zero type, dispatches the matching
record, updates the current-record word, and queues the selected handler-table
command. These values come from
`extract/analysis/intro_substate4_service_native_pair/reference_state.bin.0c0c61aa`.

`src/fight/scene_event_dispatch.c` now mirrors that dispatch in readable C and
`matrix_family.c` routes `0x0c0c61a8` to it. The `event-callback` mode in
`vf3introdispatch` replays from the same boot's entry snapshot to the callback
boundary at `0x0c0a7f5a`; all 37 SH-4 register words and the 36-byte scene
dispatcher stack frame match. `tools/mutate.py` catches both a changed event
type comparison and a changed callback payload. This proves the C dispatcher
through its first callback boundary. The callback at `0x0c0a7f5a` and helper
at `0x0c0409d2` still use generated adapters, and the following service
effects remain unverified, so the intro's no-generated-control-path gate is
still open.

Reproduce the paired reference capture, replay and mutation gate with:

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c0c61a8:1:0:0 `
    --reference-state-pc-series 0x0c0a7f5a:1:0:0 `
    --reference-title --timeout 60 --out extract/analysis/intro_event_dispatch_pair
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_event_dispatch_pair/reference_state.bin.0c0c61aa.000000 `
    extract/analysis/intro_event_dispatch_pair/reference_state.bin.0c0a7f5c.000000 `
    event-callback
python tools/mutate.py --port src/fight/scene_event_dispatch.c `
    --exe build/vf3introdispatch.exe `
    --mutations tests/scene_event_dispatch_mutations.json `
    --target vf3introdispatch `
    --test-arg extract/analysis/intro_event_dispatch_pair/reference_state.bin.0c0c61aa.000000 `
    --test-arg extract/analysis/intro_event_dispatch_pair/reference_state.bin.0c0a7f5c.000000 `
    --test-arg event-callback
```

For ARM sequence windows, `tools/oracle/arm_seq_window.py` prints indexed PCs
from a `VF3_ARMSEQ` capture. `tools/oracle/arm_write_compare.py` includes each
reference cycle / native sample in the first differing write report while
comparing the semantic write tuple independently of time. The corresponding
SDL and ARM captures are local under `extract/analysis/` and can be regenerated
with the boot and AICA capture commands above.
