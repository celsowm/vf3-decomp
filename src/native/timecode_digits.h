/* timecode_digits.h - native port of 0x8C0A04DC.  See timecode_digits.c and
 * docs/re/native_timecode_digits.md. */
#ifndef VF3_NATIVE_TIMECODE_DIGITS_H
#define VF3_NATIVE_TIMECODE_DIGITS_H

#include "aim_math.h"

/* The clock source answers in r0.  The division helper takes dividend in r1
 * and divisor in r0 and answers quotient in r0 / remainder in r4.  The final
 * frame callback is called with the seven stacked argument words in place. */
typedef int (*vf3_native_timecode_time)(vf3_native_aim *);
typedef int (*vf3_native_timecode_div)(vf3_native_aim *);
typedef int (*vf3_native_timecode_frame)(vf3_native_aim *);

int vf3_native_timecode_digits(vf3_native_aim *a,
                               vf3_native_timecode_time time,
                               vf3_native_timecode_div div,
                               vf3_native_timecode_frame frame);

#endif
