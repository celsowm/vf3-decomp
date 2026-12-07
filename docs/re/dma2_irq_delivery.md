# Channel 2 DMA interrupt delivery

The Flycast capture `extract/analysis/intro_dma2_irq_ref/run.log` is the
reference for this study. Between `ST0C.TEX` completing and `ST_ETC.BIN`
starting, channel 2 DMA asserts its normal ASIC bit 36 times. At each
assertion the SH-4 is in kernel mode with `SR = 0x600000E0` (`IMASK=14`,
`BL` clear), so the freshly raised bit is worth nothing until an SR write
lowers the mask; the DMA bit is enabled on the ASIC's level 6 route. All 36
interrupt entries happen right after the same status restore - event `0x320`
with `SSR = 0x60000000` (`IMASK=0`) and resume PC `0x0c063180`, the
instruction after `ldc r0,sr` at `0x0c06317e`.
See [the capture procedure](boot_sdl_intro.md#repeat-flycast-capture-through-the-first-attract-fight).

## What the runtime does today

| Component | Behavior and consequence |
|---|---|
| `native_tick.c`, `dma2_ch2_transfer` | Copies the data and sets `SB_ISTNRM` bit 19 immediately. Keep that assertion separate from CPU acceptance. |
| `native_tick.c`, `device_read` and `device_write` | The normal ASIC register model now stores `SB_IML2NRM`, `SB_IML4NRM` and `SB_IML6NRM`. It can select the eligible event from SR and the guest's mask writes. `0x1F000028` (`0xFF000028`) serves `vf3_sh4_intevt`, the CCN's INTEVT word the entry publishes; the slice dispatcher does not call the selector yet. |
| `tickgap_adapters.c`, label `P_0c06317e` | Calls `vf3_sh4_ldc_sr_at` with the continuation `0x0c063180` (the generator emits the `_at` form for every `ldc Rn,SR` now), so the write commits the restored SR and then polls the interrupt seam. |
| `vf3_gap_b01/b04` `ldc.l` sites | Call `vf3_sh4_ldcl_sr_at` with the next PC (`0x0c010e34`, `0x0c100baa`); the load, the address increment and the SR commit happen before the poll. |
| `irq_route.c`, `vf3_irq_host_poll` | The host's policy behind the poll hook: deliver, charge the handler's instructions, continue when nothing was entered, stop when a handler did not finish. Not installed yet (no runner in this workspace). |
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
the rebuilt SR helper, `tickgap` and `gap_b01` objects passed. The helper
polls the host's seam after every write that names its continuation
(below); a write that cannot name one stays local.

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

## The delivery route

`src/sys/irq_route.{h,c}` is the CPU-to-executor seam.
`vf3_irq_deliver` asks the entry (`vf3_sh4_enter_asic_irq`) for an entry at
`VBR+0x600`, exports the port's register file into the executor's
`vf3_ram_cpu`, attaches the port's own bus, runs the injected runner with the
exception frame set and the resumed PC as its return sentinel, imports the
result, and accepts the run only when the executor ends on the guest's `RTE`
(or a plain return) **and** the CPU is back at the saved `SPC`.  Anything else
- an exhausted budget, a bus fault, an RTE to another PC - is refused with the
partial state kept and the stop reason, fault address and width recorded in
`vf3_irq_delivery`.

The register layout is the port's: `v[0..15]` are r0-r15, `v[16]` PR, `v[17]`
SR, `v[18]` FPSCR, `v[19]` MACL, `v[20]` MACH, `v[21..36]` FR0-FR15,
`v[37..52]` XF0-XF15 and `v[53]` FPUL.  The export/import round trip keeps
every one of them plus the inactive bank, `GBR` and the exception registers.
`vf3_irq_charge` takes the handler's own instruction count out of the live
countdown, so a handler taken mid-slice is time the slice really spent; a
delivery made from the boundary hook charges after the hook has refilled the
countdown, and an exhausted countdown is left to that hook.

The trigger is the status write, because that is where the reference accepts
the interrupt (`UpdateSR`, with the new SR and bank already in place): the
generated `ldc Rn,SR` calls `vf3_sh4_ldc_sr_at` with the PC the guest
continues at, and the helper commits SR (bank swap included) and then asks
`vf3_sh4_irq_poll`, whose hook the host installs.  A write without a known
continuation (the memory form, or an older generated site) never polls, and a
poll raised while a handler is being delivered is ignored, so the handler's
own SR writes cannot nest a second entry.  A hook that cannot finish the
handler returns 0, and the translated body stops at the write with
`failed_pc = 0x0c06317e`; the delivery keeps the partial handler state for
the host to resume.  The measured site is the one divergence from a clean
regeneration of `tickgap_adapters.c`: `0x0c06317e` now carries
`0x0c063180`, and `tools/oracle/translate_adapters.py` emits the same form
for every register-form `ldc Rn,SR` and the next PC for every memory-form
`ldc.l @Rn+,SR`.

The failure arm is a fault, not a resume.  By the time the runner stops, the
entry has changed SR and the PC and the handler may have written memory, so
there is nothing to roll back; the route imports what the handler did, and the
generated site stops at the write with `failed_pc` naming it.  Re-running that
write is not a retry: the write already retired, and for the memory form even
the address increment would happen twice.  Give the executor a limit that
covers the handler (the measured DMA handler is short) and treat a non-`RTE`
stop as the fault it is.

The host's decision is `vf3_irq_host_poll` (`src/sys/irq_route.c`), which is
what the scheduler will install behind `vf3_sh4_irq_poll_hook`.  It binds the
tick's map, a snapshot of the machine's ASIC registers, the VBR, the handler's
instruction limit and the runner; `vf3_native_asic_snapshot` copies the
machine's ASIC registers, and the copy is refreshed before every poll because
the handler's acknowledgement lands in the machine.  The rule is the one the
route needs: no entry (nothing eligible, or the bank is missing) lets the
guest continue and leaves the request pending; an entry is counted and its
instructions charged whether it finished or not; only an entry that did not
finish stops the translated body.

`vf3sh4sr` proves the seam: the write that names its continuation polls once
with that PC, the memory form polls with its own next PC (after the load's
address increment and the status commit), the local write does not poll, a
refused bank write does not, and a stopped handler fails the helper.
`vf3irqroute` proves the route with a
stub runner that plays the kernel's RTE: entry PC, exception bank, saved
`SPC`/`SSR`/`SGR`/`INTEVT`, both register banks, the port's bus, the return
contract, the failure arms and the charge.  It also drives the boundary end to
end: the real generated body at `0x0c06317e` writes SR, the host policy
delivers through the stub, and the body resumes at `0x0c063180` with the
handler's write in the guest, exactly eleven body steps plus the handler's 250
charged to the countdown; with the same request under `IMASK=14` the body runs
on and the bit stays pending; and a handler stopped at its limit parks the
body at the write with the exception state imported.  The ASIC registers come
from the machine's own device model (`vf3_native_asic_snapshot` after the
raise and the `SB_IML6NRM` write through the guest bus).  25/25 mutations of
the route, 10/10 of the SR seam, 7/7 of the entry and 2/2 of the snapshot are
caught.

```powershell
cmake --build build --target vf3irqroute vf3sh4sr vf3sh4irq vf3guestbus
.\build\vf3irqroute.exe
.\build\vf3sh4sr.exe
python tools/mutate.py --port src/sys/irq_route.c --exe build/vf3irqroute.exe `
  --mutations tests/irq_route_mutations.json --target vf3irqroute
python tools/mutate.py --port src/sys/sh4_sr.c --exe build/vf3sh4sr.exe `
  --mutations tests/sh4_sr_mutations.json --target vf3sh4sr
python tools/mutate.py --port src/fight/native_tick.c --exe build/vf3irqroute.exe `
  --mutations tests/native_asic_snapshot_mutations.json --target vf3irqroute
```

One boundary was a build one, and it is built now: the wiring lives in
`src/host/irq_host.{c,h}` (the host's glue, pure C) and `ram_exec_runner.c`
(the shim, built only under the `VF3_EXECUTOR` CMake option, which links the
executor's `tools/recomp/ram_executor.cpp` and the dream-recomp archives into
`vf3sdl`).  Arming the route is a single call that builds the tick's map from
`vf3_native_bus_map`, installs `vf3_sh4_irq_poll_hook` with a shim that
refreshes the ASIC snapshot from the machine before each poll, and sets
`g_events.irq_through_vector` so `dispatch_asic` *parks* the ASIC bit and lets
the SR-write boundary deliver it, instead of double-dispatching the handler
directly:

```c
vf3_irq_host_arm(&g_irq_host, ram, VF3_SH4_BOOT_VBR,
                 VF3_IRQ_HOST_INSTRUCTION_LIMIT, vf3_executor_irq_runner(), NULL);
g_events.irq_through_vector = 1;
```

```powershell
cmake -B build -DVF3_EXECUTOR=ON -DVF3_DREAM_RECOMP=refs/dream-recomp
cmake --build build --target vf3sdl
$env:VF3_IRQ_VECTOR='1'; .\build\vf3sdl.exe --assets build\vf3_assets --headless --frames N
```

The route is gated behind `VF3_EXECUTOR` (link) and `VF3_IRQ_VECTOR` (arm), so
the default host build is unchanged: without the option the runner shim is not
compiled, arming is never called, `irq_through_vector` stays off and
`dispatch_asic` runs the ASIC subroutine as before.  The route logic itself is
proved by `vf3irqroute` (25/25) and the new host glue by `vf3irqhost`
(6/6 mutations, `tests/irq_host_mutations.json`):

```powershell
cmake --build build --target vf3irqhost
.\build\vf3irqhost.exe
python tools/mutate.py --port src/host/irq_host.c --exe build/vf3irqhost.exe `
  --mutations tests/irq_host_mutations.json --target vf3irqhost
```

The decisive fact that makes a vector delivery dispatch the real handler
rather than the stub is that the **live boot registers it**: a headless
`--dump-ram` at frame 200 has slot `0x8C00F624` = `0x0C06423A` and
`0x8C00F634` = `0x0C0460E8`, and every slot matches the reference booted state
(`python tools/irq_slot.py port200_ram.bin --ref ref47_ram.bin`: "slots that
differ port vs ref (0)").  The 3-frame early boot still carries the default
stub, which is why an isolated delivery into that frozen snapshot spins in the
boot blob - the delivery has to be made in the live host, after registration.
The armed host boots headless to the same per-frame guest counts as the
default (no stall) and prints a delivery count at the end of the run.

The intro delay has not yet been measured on this route: that needs the
instrumented Flycast (`tools/emu`) and fresh captures of the reference's 36
per-`ST0C.TEX`-interval entries to compare step counts and elapsed cycles.

## What the vector's code actually does (2026-12-07)

Running the real executor against the port's own `--dump-ram` image answers
why an isolated delivery does not return, and it pins the exact word the live
wiring needs.  `tools/irq_slot.py` reads the route out of a flat 16 MiB RAM
image (a port `--dump-ram`, or a `flycast_ram.py --dump` of a reference
savestate) and diffs it against a second image:

```powershell
python tools/irq_slot.py C:\...\port_ram.bin --ref C:\...\ref47_ram.bin
```

The dispatcher that the trampoline reaches (`0x0C004C66`, the SDK entry the
boot copies into low RAM) reads CCN INTEVT (`0xFF000028`), stores it at
`[0x8C00FA18]`, then hands `0x0C004058` the event.  That routine indexes the
SDK's *event table* at `0x8C00F5C0` with the event shifted right by three and
**added** to the base - it does not scale by four:

    slot = 0x8C00F5C0 + (event >> 3)

so event `0x320` (channel-2 DMA end) is slot `0x8C00F624`, and it jumps to the
word stored there.  The default, unregistered slot holds the stub
`0xAC004054` (`rts; mov #1,r0` - "no handler").  The reference's booted state
(a `vf3_47` capture in the intro) has slot `0x8C00F624` = **`0x0C06423A`**,
the ASIC normal-interrupt handler, and slot `0x8C00F634` (event `0x3A0`)
carries the complementary finish - exactly the two handlers `frame_events`
already runs (`asic_entry` and `asic2_entry`).

The port's early `--dump-ram` (the 3-frame headless boot) still has the
default stub in every slot, because the game registers its handlers on its
own during startup, after the port's capture stops.  A synthetic delivery
into that early state therefore dispatches the stub (returns 1, wipes
INTEVT, restores the SDK's thread context at `0xAC00F560`) and then resumes a
**stale context** - the port's boot code - so the executor spins in the boot
blob (a 128-instruction cycle around `0x0C004182`, never RTE).  That is not a
defect in the route; it is evidence the delivery has to be made in the live
host, at the real point in the boot where the game has registered its
handlers, not into a frozen early snapshot.

The tool also confirms the trampoline bytes at `VBR+0x600` (`0x8C00FA00`) are
identical port vs reference, and that both record the interrupt-stack pointer
`0x8C00E000` at `[0x8C00FA1C]`/`[0x8C00F520]`.  The measure of a correct
delivery is therefore: the executor enters `0x8C00FA00`, the slot `0x8C00F624`
holds `0x0C06423A` in the live boot, and the run returns to the interrupted
`0x0C063180`.

