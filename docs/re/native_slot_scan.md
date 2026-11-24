# Native slot scan (0x8C0CC4DC)

`src/native/slot_scan.c` (`vf3_native_slot_scan`) ports the Group B entry that
walks an object's table of 32-byte slots:

- r4 = object; the slot count is its word at +52 and the slot base is the
  object plus a signed halfword from the pool at `0x0C0CC540`;
- a zero count returns at once; otherwise two setup calls run and every slot
  whose halfword at +26 has bit 0 set is handed to two callbacks (the slot
  pointer and the signed halfword at +28), then the routine tail-transfers to
  the closing pass;
- all five calls are explicit callbacks; six registers and pr are
  pushed/popped on both exit paths.

The fixture had to place the slot flags at the *relocated* base for the
offset scenario to be meaningful, rather than at a fixed address.

## Evidence

`tests/slot_scan_native_replay.c` (`vf3nativeslotscan`) runs the generated
translation with a family hook and the native port with callback doubles over
the same RAM.  It compares r0..r5, r10..r17, all five callbacks' arguments and
continuations, and all RAM.  Four cases cover the empty count, two active
slots, a sparsely active table and a relocated slot base: **4/4 pass**.

`tests/slot_scan_native_mutations.json` has eleven mutations (count source,
stride, both slot offsets, the active mask/test, the counter step, two
callbacks, the tail pr and the leave pop); the gate catches **11/11**.  No
captured oracle corpus is used; the evidence is differential against the
generated translation.
