# Intro event-child leaf helpers (0x0c035ca4, 0x0c035bc6, 0x0c0371e6, 0x0c035a4e, 0x0c03571c)

The intro event callback (`0x0c0a7f5a`, scene_event_object_callback.c) reaches
its helpers through its direct child `0x0c096864` (scene_sr_tail.c, see
docs/re/scene_sr_tail.md): the five grandchildren live behind the six
function-pointer slots at `pool[0x0c0968b4..0x0c0968c8]`.  With these five
ported readably, **every entry on the intro event path is readable C** — the
callback, its direct child, and all five grandchild leaf helpers — and
`tools/intro_zero_adapter.py` reports `12 entries: 12 readable, 0
adapter-only`.

## The five grandchildren

All five are shared, game-wide matrix-family entries, so registering them in
`matrix_family.c`'s readable block makes them readable across the whole game,
consistent with the repo.  Each was ported against the *strong* reference (the
retained generated translation served by the module that owns it) and proved
by differential + a mutation gate.

| Entry | File / symbol | Reference module | Shape |
|---|---|---|---|
| `0x0c035ca4` | `object_vtbl_dispatch.c` `vf3_object_vtbl_dispatch_c` | `matrix_adapters.c` | read global `pool[0x0c035d60]`, deref into r14, `tst`; null → return 0, else `jmp @[r14+48]` (matrix op) |
| `0x0c035bc6` | `scene_clear.c` `vf3_scene_clear_c` | `matrix_adapters.c` | read global `pool[0x0c035d64]`; null → return, else two helpers + clear the two globals |
| `0x0c0371e6` | `matrix_op_jump.c` `vf3_matrix_op_jump_c` | `matrix_adapters.c` | read op `pool[0x0c037234]`, `jmp @r3` (tail merge); no r14 save |
| `0x0c035a4e` | `scene_validate.c` `vf3_scene_validate_c` | `matrix_adapters.c` | guard: -10 / -13 / 0 on early checks, else two object primitives (second is the static literal `0x0c03550c`) |
| `0x0c03571c` | `scene_box_grow.c` `vf3_scene_box_grow_c` | `target_extended_adapters.c` | region-growth computation + object field rework + one primitive |

## What each does

**`0x0c035ca4`** — a virtual dispatch leaf (the sibling of the node-word
dispatchers in `matrix_op_dispatch.c`): it reads the global pointer out of
the pool and dereferences it (`r3 = pool[0x0c035d60]; r14 = *r3`), then tests
it.  A null object returns `0` to the caller; a non-null object's `+48` word
holds a matrix-operation entry that runs in the caller's frame (the guest pops
r14 in the `jmp`'s delay slot and leaves its own `pr` in place).

**`0x0c035bc6`** — the two-global clear helper: it reads `pool[0x0c035d64]`'s
global and, only when that word is non-null, drives two helpers (the object
behind `pool[0x0c035d60]`'s `+20` function pointer, then `pool[0x0c035d74]`)
and clears the two globals at `pool[0x0c035d64]` and `pool[0x0c035d60]`,
then restores `pr`.  On the null path nothing is touched.

**`0x0c0371e6`** — the simplest matrix-op router: `r3 = pool[0x0c037234]`
(the operation's entry, one of the 18 the generated switch names) and
`jmp @r3`.  No save, no node indirection — the readable port just hands the
operation to `vf3_matrix_family`.

**`0x0c035a4e`** — the guard (the grandchildren's most complex branching).  It
saves r14 and pr, tests the object, and returns:
```
r14 == 0            -> -10
sext16 [r14+0x48] == 0 -> -10
[[r14]+0x28] != 0   -> 0        (well, [r14]->+40)
sext16 [r14+0x4c] != 2 -> clears [r14+0x4c], -> 0
[[r14]+0x28] != r14 -> -13
else:  jsr [[[r14]+0x14]+0x14] (r4=[r14+0x3c]);
       jsr @0x0c03550c (r4=r14);            ; static literal
       restore pr ; rts (pop r14)           -> return
```
The second primitive's target is a *static* literal — `mov.l @(0x0c035b7c),r3`
+ `jsr @r3` reads the constant `0x0c03550c` out of the image, exactly the
"static destination" pattern the translator resolves.  Its r3 (caller-clobbered)
is not part of the observable contract, so the port matches the translation and
docs the omission.

**`0x0c03571c`** — the growth helper (the largest body).  It saves
r13/r12/r11/r10/pr, sets `r12 = r5`, then:
```
if (r14 == 0)                    -> -10
if (sext16 [r14+0x48] == 0)      -> -10
if ([[r14]+0x28] != 0)           -> 0
r10 = [r14+0x14]; r11 = 1; r4 = [r14+0x8]; r3 = [r14+0x10]
r10 += r4; r4 += r3
if (r10 >= r4) { [r14+0x18] = r13; goto 0x7a8 }
r3 = r12 + r10
if (r3 > r4) r12 = r4 - r10
[r14+0x18] = r13                { both arms }
if (r12 == 0) goto 0x7a8
r3 = [r14]; [r3+0x24] = r11; r2 = [r14]; r5 = r12; r7 = 0
r3 = [r2+0x14]; r1 = [r3+4]; r4 = r10; jsr @r1  (pr 0x0c03577e)
r4 = r0
if (r4 == 0) { r2 = [r14]; [r2+0x24] = r13; goto 0x7a8 }
r2 = [r14]; [r2+0x28] = r14; r3 = 2; [r14+0x3c] = r4
[r14+0x4c] = r3 (16); [r14+0x46] = r11 (16); [r14+0x44] = r11 (16)
[r14+0x18] = r13; [r14]+0x24 = r13; r0 = r12; goto ret
0x7a8: r0 = 0x4c; [r14+0x4c] = r11 (16); r0 = r13
ret: pop pr,r10,r11,r12,r13 ; r14 = pop ; return to pr
```
A detail both this and the guard share: a branch's **delay slot** runs the
`[r14+0x18] = r13` write on both the `r10 >= r4` and `r10 < r4` arms, and the
earlier `r12 = r5` delay runs on both the null and non-null paths.  The
`0x7a8` arm is reached both directly (from the `r10 >= r4` test) and from the
called primitive's zero answer.

## Proof

Each port ships a differential replay against the generated module that owns
it (both sides drive their matrix calls through the same `vf3_family_override`
stub, which pins the return PC of each call), comparing the whole 37-register
file, SR, pc, failed/lost PC, the OOB counter and every RAM byte across the
arms, plus fixture assertions on the return value and reworked fields:

| Entry | Test (exe) | Reference dispatcher | Arms | Gate |
|---|---|---|---|---|
| `0x0c035ca4` | `tests/object_vtbl_dispatch_replay.c` | `vf3_matrix_adapter` | null / non-null | 5/5 |
| `0x0c035bc6` | `tests/scene_clear_replay.c` | `vf3_matrix_adapter` | null / body, both helpers | 6/6 |
| `0x0c0371e6` | `tests/matrix_op_jump_replay.c` | `vf3_matrix_adapter` | two known ops | 5/5 |
| `0x0c035a4e` | `tests/scene_validate_replay.c` | `vf3_matrix_adapter` | -10 / -10 / clear+0 / -13 / success | 6/6 |
| `0x0c03571c` | `tests/scene_box_grow_replay.c` | `vf3_target_extended_adapter` | -10 / -10 / 0 / direct-0x7a8 / call-r0==0 / call-r0!=0 | 5/5 |

Re-run a gate with, e.g. `python tools/mutate.py --port
src/fight/scene_box_grow.c --exe build/vf3sceneboxgrow.exe --mutations
tests/scene_box_grow_mutations.json --target vf3sceneboxgrow`.
