#ifndef VF3_ENV_CACHE_H
#define VF3_ENV_CACHE_H

#include <stdlib.h>

/* For diagnostic switches fixed at process launch on guest execution paths.
 * Memoize presence, including an unset variable, on the first access. */
#define VF3_DEFINE_ENV_FLAG(function, variable)           \
    static inline int function(void)                      \
    {                                                     \
        static int enabled = -1;                          \
        if (enabled < 0) enabled = getenv(variable) != NULL; \
        return enabled;                                   \
    }

#endif
