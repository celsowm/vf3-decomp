# Native GD service-vector stubs (0x8C0430A0 / 0x8C0430B4)

`src/native/gd_service_stub.c` ports the loader's two thin REIOS-vector
stubs.  Each reads its call number and vector pointer from its own literal
pool, sets `r6 = 0`, `r7 = call` and tail-calls the BIOS entry:

- `vf3_native_gd_get_cmd_stat_stub` — 0x8C0430A0, pool slots
  `0x0C0430AC` (call) and `0x0C0430B0` (pointer word);
- `vf3_native_gd_exec_server_stub` — 0x8C0430B4, pool slots
  `0x0C0430C0` and `0x0C0430C4`.

The pointer slot holds the address of the word that holds the vector, so the
native port reproduces the **double** indirection.  The callback carries both
the call number and the computed vector address; the first version of the
boundary omitted the vector and a single-indirection mutation was invisible.
The drive state behind the answer is external: the native function takes an
explicit service callback and fails closed if none is supplied.  No synthetic
drive state is invented.

Evidence: `tests/gd_service_stub_native_replay.c` (`vf3nativegdstub`) runs the
generated translation with a family hook and the native port with a callback
double over the same RAM, including a relocated vector word.  It compares the
declared registers, the recorded call number and entry, and all RAM:
**3/3 cases pass**.  `tests/gd_service_stub_native_mutations.json` has seven
mutations (both call slots, both pointer slots, single indirection, r6, call
number and the handler call); `python tools/mutate.py --port
src/native/gd_service_stub.c --exe build/vf3nativegdstub.exe --mutations
tests/gd_service_stub_native_mutations.json --target vf3nativegdstub
--keep-going` catches **7/7**.

No captured corpus is used.  The service model behind the callback is a
separate milestone; this port only proves the dispatch boundary.
