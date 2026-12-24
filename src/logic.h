#ifndef MOOP_LOGIC_H
#define MOOP_LOGIC_H

#include <stdbool.h>

/* The irreversible operator layer, for user-facing values. These are pure
 * value functions: inputs are consumed into one output, and information is
 * discarded, which is exactly what the reversible layer must never do.
 *
 * Segregation rule: nothing in this layer may write system memory. This
 * header does not include tapeloop.h, so it cannot even name a tape;
 * keep it that way. What crosses between the layers is in bridge.h. */

bool moop_and(bool a, bool b);
bool moop_or(bool a, bool b);
bool moop_nand(bool a, bool b);
bool moop_nor(bool a, bool b);
bool moop_xor(bool a, bool b);

#endif
