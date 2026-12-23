/* Force-included for the host syntax check (`make syntax`).
 * The eZ80 compiler provides 24-bit integer types natively; on the host we
 * widen them so the sources parse. Sizes differ, so this build is only ever a
 * syntax and type check -- never a substitute for a real toolchain build. */
#ifndef CE_COMPAT_STUB_H
#define CE_COMPAT_STUB_H
#include <stdint.h>
typedef uint32_t uint24_t;
typedef int32_t  int24_t;
typedef uint64_t uint48_t;
#endif
