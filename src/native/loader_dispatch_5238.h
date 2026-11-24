/* loader_dispatch_5238.h - native port of 0x8C035238.  See loader_dispatch_5238.c
 * and docs/re/native_loader_dispatch_5238.md. */
#ifndef VF3_NATIVE_LOADER_DISPATCH_5238_H
#define VF3_NATIVE_LOADER_DISPATCH_5238_H

#include "aim_math.h"

/* The virtual call and the optional tail (0x8C034852) are explicit callbacks. */
typedef int (*vf3_native_loader_dispatch_cb)(vf3_native_aim *);

int vf3_native_loader_dispatch_5238(vf3_native_aim *a,
                                    vf3_native_loader_dispatch_cb virt,
                                    vf3_native_loader_dispatch_cb tail);

#endif
