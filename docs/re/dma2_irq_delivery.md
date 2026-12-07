# Channel 2 DMA interrupt delivery

The Flycast capture `extract/analysis/intro_dma2_irq_ref/run.log` is the
reference for this study. Between `ST0C.TEX` completing and `ST_ETC.BIN`
starting, channel 2 DMA asserts its normal ASIC bit 36 times. At each
assertion the SH-4 has `IMASK=14`; the DMA bit is enabled on the ASIC's
level 6 route. All 36 interrupt entries have event `0x320`, `IMASK=0`,
and resume PC `0x0c063180`, the instruction after `ldc r0,sr`.
See [the capture procedure](boot_sdl_intro.md#repeat-flycast-capture-through-the-first-attract-fight).

## What the runtime does today

| Component | Behavior and consequence |
|---|---|
| `native_tick.c`, `dma2_ch2_transfer` | Copies the data and sets `SB_ISTNRM` bit 19 immediately. Keep that assertion separate from CPU acceptance. |
| `native_tick.c`, `device_read` and `device_write` | The normal ASIC register model now stores `SB_IML2NRM`, `SB_IML4NRM` and `SB_IML6NRM`. It can select the eligible event from SR and the guest's mask writes. The slice dispatcher does not call that selector yet. |
| `tickgap_adapters.c`, label `P_0c06317e` | Calls the shared SR write helper and continues at `P_0c063180`. There is no interrupt check between the instructions yet. |
| `frame_events.c`, `dispatch_asic` | Runs a host-selected guest subroutine for a pending normal interrupt at the slice boundary. That entry is not SH-4 exception entry and it does not check SR or the level 6 mask. |
| `sdl3_host.c`, `run_handler` and `slice_hook` | Runs the subroutine with a synthetic return address and charges a full slice at budget exhaustion. A hook invoked halfway through a slice cannot use that full-slice accounting. |

The Flycast interpreter calls `UpdateSR` after both forms of `ldc` to
SR. That updates the active register bank and reevaluates pending
interrupts. `Do_Interrupt` then saves `SSR`, `SPC` and `SGR`, sets
`INTEVT`, switches mode and bank, and enters at `VBR+0x600`. The port has
module-level `SSR` and `SPC` for a boot context-switch stub, and a
constant `STC VBR` path; these do not model general interrupt entry.
The deferred interrupt behavior should live in the shared SH-4 runtime,
with the saved state belonging to each live CPU context.

The old `LDC.L @Rn+,SR` lowering assigned the loaded value to the
**source address register** and then added four to it, without assigning
SR. It also matched opcodes with other destinations. The translator now
matches the exact operation. The helper in `src/sys/sh4_sr.c` reads the
memory word, advances the address in its original bank, and installs SR
with its writable bit mask and any bank transition. Three generated
sites with this exact opcode and the register-form site at `0x0c06317e`
now call the helper. Other previously emitted paths still require an
audit before enabling general IRQ delivery. The measured wait uses
register-form `LDC`, so the memory-form defect does not explain it.

## Implementation and evidence gates

1. Model normal ASIC masks for levels 2, 4 and 6 and preserve the pending
   bit until the guest acknowledges it. Verify mask selection, priority,
   `SR.BL`, and equal or higher `SR.IMASK` using synthetic values.
2. Route translated SR writes through a shared instruction helper. Carry
   the continuation PC, preserve the register update order of the memory
   form, and respect branch delay slots. Include `RTE` in the audit of
   instructions that change interrupt eligibility. Regenerate or migrate
   existing generated bodies explicitly; changing just the generator
   does not change the adapter used by the current build.
3. Enter the interrupt with the saved state and register-bank semantics
   of the reference. Continue at the saved PC after `RTE`. Account for
   executed instructions on both sides of an early interrupt without
   charging the rest of the slice. Make the new route the sole consumer
   of each event it handles, including when delivery remains masked across
   a slice boundary.
4. Check a synthetic case where an IRQ is raised under `IMASK=14` and
   accepted after `LDC` lowers it, plus a case that remains masked across
   a slice boundary. Verify vector, event, saved registers, return PC and
   one acknowledgement per event. For the measured window, repeat the
   boot with both slice sizes and check the 36 IRQ entries, elapsed cycles,
   and the matching GD request sequence. Only then check through the demo.

The first gate is implemented in `src/sys/asic_irq.c`. `vf3asicirq`
checks register readback, IRQ priority, the observed DMA mask transition,
blocking by `SR.BL`, and write-one-to-clear acknowledgements. A four-field
SDL boot checked startup and linkage; it did not reach the texture DMA.

```powershell
cmake --build build --target vf3asicirq vf3sdl
.\build\vf3asicirq.exe
.\build\vf3sdl.exe --assets build/vf3_assets --frames 4 --headless --fps 0
```

`vf3sh4sr` exercises both forms through the migrated adapters. It grants
one step for the adapter dispatcher and one for the guest instruction,
then checks the resume PC, writable SR bits, bank selection, and the
address increment when an SR load changes banks. A focused link against
the rebuilt SR helper, `tickgap` and `gap_b01` objects passed. The SR
helper does not accept or enter an interrupt yet.

`src/sys/sh4_irq.c` implements the isolated CPU entry transition. With a
pending and eligible ASIC event it saves `SPC`, `SSR` and `SGR`, sets
`INTEVT`, switches to the exception bank as needed and places the PC at
`VBR+0x600`. The guest's acknowledgement still owns the ASIC bit. The
`vf3sh4irq` test covers a request masked until an SR write, repeated
acceptance blocked by `BL`, both bank paths, and preserving both contexts
if the second bank is unavailable. It passes in a focused build; the SDL
dispatcher does not use this transition yet.

`vf3_sh4_rte` now models the CPU return for a slot already fetched under
the old SR. Its executor sees the restored SR flags and the bank active
before the return. The bank update and the jump to the saved PC follow
the slot. The test checks a flag and a banked-register write in the slot,
then verifies that an unacknowledged request is still eligible at the
resumed PC. `vf3sh4irq`, `vf3sh4sr`, and `vf3asicirq` all pass in the
normal CMake build. The rebuilt SDL also passes a four-field smoke boot.

Runtime integration remains open. The generated instruction path needs
to supply the fetched slot and the live CPU's exception registers; the
SDL slice path still calls the ASIC subroutine directly. A real replay
must validate dispatch through the vector and return before removing
the slice fallback.

The follow-up Flycast capture in `extract/analysis/intro_dma2_irq_vector_ref`
records `VBR=0x8c00f400` at the measured DMA interrupts. With the hardware
offset of `0x600`, entry is `0x8c00fa00`. The static router audit, including
its fallback, finds no adapter for that vector, `0x8c00fa0c`, or the SDK
entry `0x8c004c66`. It does find the resume point at `0x0c063180`. The
existing `boot_rte` stub handles `0x0c00fa20` only; it cannot service the
vector. A scheduler change alone would transfer control to an unowned PC.

```powershell
python tools/gap_serve_audit.py --pc 0x8c00fa00 0x8c00fa0c 0x8c004c66 0x0c063180
```

## Existing RAM executor evaluated

Dream-recomp `51ca276` with `DREAM_DEV_INTERPRETER=ON` can execute an
untranslated interrupt vector from RAM. Its upstream runtime suite passes.
The standalone `tools/recomp/probe_ram_irq.cpp` uses a synthetic vector
and no disc. It confirms that a masked channel 2 interrupt remains pending,
enters at `VBR+0x600` when unmasked, delivers event `0x320`, acknowledges
the ASIC bit, runs the RTE slot in the original active bank, and returns
to the saved PC.

Do not assume the interpreter is equivalent to the reference for every
slot. With `-CheckSlotSr`, the synthetic slot reads SR through `STC SR,R2`.
It reports `0x70000000` (handler SR) where the reference interpreter's
`ExecuteDelayslot_RTE` restores SSR before running the slot, which makes
the expected value `0x40000000` in this specimen. The strict probe fails
on the unmodified revision. [The RTE patch](patches/dream_recomp_rte_slot.patch)
changes both the interpreter and emitter to expose the restored SR before
the slot, preserve slot writes to flags, and change the active bank after
the slot. The basic probe, the SR read probe and the T flag write probe
all pass with the patch. The runtime and translator suites also pass
(four CTest entries). The executor is still separate from `vf3sdl`.

```powershell
# Use a Windows GNU/Ninja dream-recomp build of commit 51ca276.
git -C $DreamRecomp apply --recount (Join-Path (Get-Location) 'docs/re/patches/dream_recomp_rte_slot.patch')
cmake --build "$DreamRecomp/build" --target dream_runtime_tests dream_translator_tests dream_emit_tests
ctest --test-dir "$DreamRecomp/build" -R '^(runtime[.]unit|translator[.](unit|version|programs))$' --output-on-failure
powershell -File tools/recomp/probe_ram_irq.ps1 -DreamRecomp $DreamRecomp
powershell -File tools/recomp/probe_ram_irq.ps1 -DreamRecomp $DreamRecomp -CheckSlotSr
powershell -File tools/recomp/probe_ram_irq.ps1 -DreamRecomp $DreamRecomp -CheckSlotT
```

## C interface for borrowed RAM

`tools/recomp/ram_executor.h` exposes the interpreter to a C caller. The
caller provides the instruction and data bus, both register banks and
the exception registers. The executor returns the updated state and
distinguishes normal return, RTE, exhausted budget and bus faults. It
reports the address and width of an unsuccessful bus access. It does not
allocate or copy a second guest RAM image. The bridge requires exclusive
access to the dream-recomp runtime hooks and does not schedule devices.
The declarations themselves now live in `src/sys/ram_executor.h`, so the
port's C bus adapter can name the types without depending on the runtime's
headers; the `tools/recomp` header forwards to it and the probe's include
path is unchanged.

The C probe passes with the patched runtime. It executes from a C memory
buffer, stops at the budget, resumes, writes directly into the same
buffer, and reports a refused write. A second path runs an RTE from that
buffer and checks the saved PC, restored SR, and both banks. This gives
the host a callable executor boundary; the bus it can be handed is now the
port's own (below), but it is not connected to the SDL scheduler yet.

```powershell
powershell -File tools/recomp/probe_ram_irq.ps1 -DreamRecomp $DreamRecomp -CheckBridge
```

## The SDL bus adapter

`src/sys/guest_bus.c` implements the `vf3_ram_bus` operations over the port's
own guest memory, so the interpreter and the translated code see one decode:

| Piece | Behavior |
|---|---|
| `vf3_native_bus_map` (`native_tick.c`) | Fills the same `vf3_ram_map` a tick run builds: one 16 MiB window at `0x0C000000` and the device models behind it. |
| `vf3_guest_bus_read` / `_write` | 1, 2 and 4-byte accesses go straight to `vf3_matrix_read` / `vf3_matrix_write`; an 8-byte access is two 4-byte cycles, because the SH-4 has no 64-bit data bus. |
| `vf3_guest_bus_sq_write` | A 32-bit store to `0xE0000000..` fills SQ0/SQ1, exactly as a translated store does. |
| `vf3_guest_bus_sq_flush` | The PREF burst through `vf3_matrix_pref`: QACR0/1 select the area; area 4 below 8 MB reaches the TA hook, area 1 the VRAM hook. |

The bus is permissive the way the port is: an address the device model does
not know reads as zero and a write to it is dropped, because that is what the
generated code gets from `vf3_matrix_read` / `vf3_matrix_write`; the RAM
mirrors (`0x8c`, `0xac`, `0x0d..0x0f`) are the map's own. The only refusal is
an access width the SH-4 does not have (not 1, 2, 4 or 8), which is the
`VF3_RAM_BUS_FAULT` the probe's strict bus exercises. The store queue follows
`vf3_sq_model`, which every tick run turns on, so an executor called between
two translated instructions sees the model on; `vf3_guest_bus_attach` does not
change that switch itself.

`vf3guestbus` checks the decode: every width and the little-endian assembly,
the four RAM mirrors, an ASIC status read and its write-one-to-clear, the
byte-store narrowing before the device model, both store queues and both burst
destinations. 7/7 mutations of the adapter are caught.

```powershell
cmake --build build --target vf3guestbus
.\build\vf3guestbus.exe
python tools/mutate.py --port src/sys/guest_bus.c --exe build/vf3guestbus.exe `
  --mutations tests/guest_bus_mutations.json --target vf3guestbus
```

Two boundaries remain. The bus is not mounted on `vf3sdl` yet: `slice_hook`
still dispatches the ASIC subroutine and the executor still needs the live
register file, the exception registers and the instruction accounting of
gates 3 and 4 above. The intro delay has not been measured on this route.

