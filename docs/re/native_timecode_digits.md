# Native timecode digits (0x8C0A04DC)

`src/native/timecode_digits.c` (`vf3_native_timecode_digits`) ports the Group D
entry that splits a frame clock into six decimal digits:

- the clock source (0x8C0C66C8) answers 1/64 s units; the fraction (masked to
  63) is scaled by 100 and shifted right six, then four calls to the division
  helper (0x8C042C20) produce centi/minute/second tens and ones;
- the six digits and a format pointer are pushed on the stack for the frame
  call (0x8C0C1208); the helper and format addresses come from pool slots, and
  the frame callback runs with r4 = ((x + 12) << 7) | 46;
- r14/r13/r12, pr and MACL are saved/restored.  The clock, division and frame
  calls are explicit callbacks; the division callback models quotient in r0
  and remainder in r4.

The generated body sets T from a shift while scaling the minute digit; that
T bit is part of the exit contract.  The first fixture seeded the time and
division pool slots but not the frame-function/format slots, so the generated
side never reached the frame callback; the differential exposed it.

## Evidence

`tests/timecode_digits_native_replay.c` (`vf3nativetimecode`) runs the
generated translation with a family hook and the native port with callback
doubles over the same RAM.  It compares r0..r7, r12..r19 (including MACL), the
four division calls' arguments and continuations, the frame call's seven
stacked words, and all RAM.  Six cases cover zero, a fraction, one second, an
odd-minute clock, a mixed clock and a large one: **6/6 pass**.

`tests/timecode_digits_native_mutations.json` has eleven mutations (mask,
multiply, shifts, three division arguments, two pool indireptions, stack
order, the T bit and the MACL restore); the gate catches **11/11**.  No
captured oracle corpus is used; the evidence is differential against the
generated translation.
