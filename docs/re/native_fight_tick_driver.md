# Native fight tick driver (0x8C055BE0)

`src/native/fight_tick_driver.c` (`vf3_native_fight_tick_driver`) ports the
per-object submit driver:

- it clears the header mode flag, saves r14..r8, pr and fr12..fr15, then runs
  the fixed helper sequence (matrix select, GBR prepare, a two-float step,
  the GBR helper, matrix pop), raises GBR[+68] around the submit walk, copies
  GBR[+48] into GBR[+44] and GBR[+60] into GBR[+56], clears the flag and
  restores the saved state;
- all six calls are explicit callbacks; the GBR lives in `a->gbr`.

The fixture's callbacks read GBR[+68] and the test compares the FR bank, so
the flag set and the float-cell loads are observable — earlier those
mutations passed because the flag is cleared again before exit and the FR
bank was not compared.

## Evidence

`tests/fight_tick_driver_native_replay.c` (`vf3nativetickdriver`) runs the
generated translation with a family hook and the native port with callback
doubles over the same RAM.  It compares r0..r7, r14..r17, the FR bank, all six
callbacks' arguments/continuations/observed flag, and all RAM.  Three mode
values are covered: **3/3 pass**.

`tests/fight_tick_driver_native_mutations.json` has eleven mutations (mode
pointer, four skipped callbacks, both float cells, a helper argument, both
flag writes and the GBR copy); the gate catches **11/11**.  No captured oracle
corpus is used; the evidence is differential against the generated
translation.
