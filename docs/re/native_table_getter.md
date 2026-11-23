# Native table getters (0x8C044068 / 0x8C04409C / 0x8C0440C8)

`src/native/table_getter.c` ports the three registry entries that ask a table
for one of its records:

| entry | caller frame words | handler pool slot | continuation |
|---|---|---|---|
| 0x8C044068 | 3 | 0x8C044144 | plain 0x0c form |
| 0x8C04409C | 1 | 0x8C044148 | carries the caller's mirror |
| 0x8C0440C8 | 0 | 0x8C04414C | carries the caller's mirror |

The guest stores pr, reserves an answer word, copies the frame words (from
`sp+8`, `sp+12`, `sp+16` for the three-word variant, from `sp+0` for the
one-word variant), calls the handler, parks its answer, checks the table's
busy slot through the global at 0x0C044140 and the signed halfword at
0x0C04413A, calls the fallback 0x8C043D04 when that slot is taken, and
answers with the handler's value.  The two dynamic calls are explicit
callbacks, so no generated adapter is hidden behind the native function.

## Evidence

`tests/table_getter_native_replay.c` (`vf3nativetablegetter`) runs the
generated translation with a family hook and the native port with callback
doubles over the same RAM image.  It compares r0..r7, r14, r15, pr and T, the
number and continuation of both callback calls, and the whole RAM window.
Six cases cover empty and busy table slots, all three variants and the 0x8C
mirror: **6/6 pass**.

`tests/table_getter_native_mutations.json` has nine mutations (frame
displacement and count, mirror rule, T, both fallback branches, the answer
slot, the pr pop and a byte-sized index read).  The gate catches **9/9**.
The index fixture uses a halfword with a non-zero high byte so the byte-sized
read lands on a different table cell.

No captured oracle corpus is used; the evidence is differential against the
generated translation.  The handler/fallback callbacks are test doubles, and
wiring them to the real table manager belongs to integration (M5).
