/* The interface is defined in the port (src/sys/ram_executor.h) so the C bus
 * adapter (src/sys/guest_bus.h) can name its types.  This keeps the probe's
 * include path (the C++ implementation includes "ram_executor.h" next to it).
 * The guard differs from the canonical header's: including both must work. */
#ifndef VF3_RAM_EXECUTOR_FORWARD_H
#define VF3_RAM_EXECUTOR_FORWARD_H
#include "../../src/sys/ram_executor.h"
#endif
