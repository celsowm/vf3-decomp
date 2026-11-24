# Native GD status wrapper (0x8C0432DE)

`src/native/gd_status_wrapper.c` (`vf3_native_gd_status_wrapper`) ports the
service entry that translates a BIOS GET_CMD_STAT status into loader result
codes:

- r4 = request id, r5 = result pointer; the BIOS stub at 0x8C0430A0 fills a
  16-byte quad (error, error1, size, wait) at the frame and answers a status
  through an explicit callback;
- status 0 -> 0, 1 -> 4 with result=size, 2 -> 1 with result=size, 3 -> 7,
  4 -> 4.  r14 and pr are saved/restored.

**Limitation**: the status -1 error arm in the generated body dispatches
through an indirect halfword table at `0x0C043360`.  The image table values
(36, 42, ... ) produce jump targets (`0x0C043382`, ...) that do not match the
generated module's switch cases, so that arm cannot be replayed faithfully
from the image.  The native port fails closed (returns 0) on that path instead
of inventing a code; it is not covered by the differential.

## Evidence

`tests/gd_status_wrapper_native_replay.c` (`vf3nativegdstatus`) runs the
generated translation with a family hook and the native port with a callback
double over the same RAM.  It compares r0..r6, r14..r17, the callback's
argument and continuation, and all RAM.  Five cases cover statuses 0..4:
**5/5 pass**.

`tests/gd_status_wrapper_native_mutations.json` has ten mutations (callee
indirection, all five result codes, the size source, the result write, the
stack restore and the callback); the gate catches **10/10**.  No captured
oracle corpus is used; the evidence is differential against the generated
translation.
