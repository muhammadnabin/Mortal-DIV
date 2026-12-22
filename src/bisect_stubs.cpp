#ifdef BISECT_BUILD
/* Weak stubs for symbols normally defined in Mortal-DIV.ino (excluded
 * from bisect variants). Weak so a real definition from an included
 * DIV TU wins. Filled in from linker undefined-symbol reports. */
#include <Arduino.h>
#include "shared.h"
#include "utils.h"

#define WEAK __attribute__((weak))

WEAK bool feature_exit_requested = false;
#endif
