# Resolving the vtable trampoline disagreement (0x8C035CBA)

The plan (`docs/re/native_completion_plan.md`, group A) required this before
any native credit could be given to `vtable_trampoline`.  The generated
translation (`next_adapters_0.c`, labels `P_0c035cba`..`P_0c035ccc`) is the
authority:

```
0c035cba  push r14
0c035cbc  r3 = [0x0c035d60]          ; pool slot, NOT the global 0x0c0ea314
0c035cbe  r14 = [r3]                 ; the object pointer
0c035cc0  T = (r14 == 0)
0c035cc4  r0 = 0x44
0c035cc6  r1 = [r14 + 0x44]          ; the vtable slot
0c035cc8  pop r14                    ; the delay slot of the jump
          jump/call the slot target with pr unchanged
0c035cca  (on the null arm) pop r14, pc = pr, return
```

## What was wrong

1. `src/fight/vtable_trampoline.c` read `0x0C0EA314` directly.  The pool slot
   holds that same address in the shipped image, so the old port agreed with
   the guest in the real game but not in a relocated RAM image.
2. It never restored `r14`.  Its comment claimed the restore happened in the
   jump's delay slot, but no store/pop existed.
3. It only set `pc` to the vtable target; the guest dispatches to the target
   (the generated module calls the chain for the 18 matrix operations it
   knows), so the operation has to run through `vf3_guest_tail_call`.

## Fix and proof

`src/fight/vtable_trampoline.c` now reads the pool slot, restores r14 on both
arms, null-arm returns through pr with only the r14 pop, and hands the target
to `vf3_guest_tail_call` (pr unchanged, as a tail transfer).

`tests/vtable_trampoline_replay.c` (`add_port_test(vf3vtable ...)`) runs the
readable port and the retained generated translation over the same RAM image,
with the pointer word deliberately relocated away from the image's value and
r14 seeded distinctively.  It compares r0/r1/r3/r14/r15/pr/SR, the exit PC
and the whole 2 MiB RAM window.  Five cases (null object, two identity tails,
a relocated pointer word and a zero target) pass: **5/5**.  The build was
verified with a standalone link against `libvf3core.a` while the repository's
mutation gate was running; the CMake target build is the next check.

`docs/re/matrix_op_dispatch.md` describes the same disagreement from the
dispatcher side; this note supersedes its "open item" language.
