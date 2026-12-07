# Event scene SR-tail child (0x0c096864)

The intro event callback (`0x0c0a7f5a`, scene_event_object_callback.c) calls
this entry from three of its sites (return PCs `0x0c0a7fd6`, `0x0c0a8000`,
`0x0c0a8024`) through its matrix router.  It was the callback's **only
remaining generated-adapter direct child** (served by `c82_adapter`); the
readable port `src/fight/scene_sr_tail.c` (registered in `matrix_family.c`
as `vf3_scene_priv_tail_c`) replaces it, so every direct child of the
callback is now readable C.

## What it does

The guest saves `r14` and `pr`, parks `r4`/`r5` on the stack (r4 at `sp`,
r5 at `sp+4`), and drives five helpers through literal-pool pointers before
it re-tunes SR and tail-jumps into a matrix operation:

```
r14 = *pool[0x0c0968b4](r4, r5)              ; jsr @r3, delay mov.l r5,@(4,r15)
if (r14 != 0) {
    *pool[0x0c0968b8](r14);                  ; jsr @r3, delay mov r14,r4
    *pool[0x0c0968bc](r14);                  ; jsr @r2, delay mov r14,r4
}
SR = SR & (int16)pool[0x0c0968b0] | 0xE0    ; stc sr,r0 / and / or #0xE0 / ldc
*pool[0x0c0968c0]();                         ; jsr @r2, nop
*pool[0x0c0968c4]();                         ; jsr @r1, nop
SR = SR & (int16)pool[0x0c0968b0]
r4 = [sp]; r5 = [sp+4]; pr = pop; r14 = pop
jmp *pool[0x0c0968c8]                        ; a matrix operation, in the caller's frame
```

The mask halfword at `pool[0x0c0968b0]` is `0xff0f`, sign-extended to
`0xffffff0f` (it clears SR bits 4-7; the `0xE0` inserted by the `or` is
cleared again by the second `and`, so the net effect is just clearing bits
4-7 and preserving the rest, including the T bit).  The six pool slots are
function pointers at `0x0c0968b4/0xb8/0xbc/0xc0/0xc4/0xc8` (`0x0c035ca4`,
`0x0c035a4e`, `0x0c0355a0`, `0x0c0371e6`, `0x0c035bc6`, `0x0c03571c`).

Both the five helpers and the tail transfer are routed through
`vf3_matrix_family`, exactly as the generated adapter did.  Two details the
port has to keep: each target is read into the **register** the guest loaded
it into (call5's `r1` and the tail's `r3` are left holding their pool
pointers at the tail, so they are observable), and the tail is a `jmp @r3`
with the `mov.l @r15+,r14` in its delay slot — `pr` is restored before the
jump, so the matrix operation runs in the caller's frame.

## Proof

`tests/scene_sr_tail_replay.c` (`vf3scenesrtail.exe`) runs the readable port
and the retained generated translation (`vf3_c82_adapter`) on identical
states with the six leaf targets stubbed through `vf3_family_override`, and
compares the whole 37-register file, SR, pc, failed/lost PC, the OOB counter
and every RAM byte for the `r14==0` arm, the `r14!=0` arm and a third SR.
It also asserts which helpers each arm invokes.  The mutation gate
(`tests/scene_sr_tail_mutations.json`, `python tools/mutate.py --port
src/fight/scene_sr_tail.c --exe build/vf3scenesrtail.exe --mutations
tests/scene_sr_tail_mutations.json --target vf3scenesrtail`) catches **8/8**:
the wrong branch arm, dropping the sign extension of the mask, `or` for the
second `and`, the wrong tail slot, call5's wrong pool slot, the swapped
r4/r5 prologue stores, the wrong call1 return address, and restoring r14
from the pr slot.
