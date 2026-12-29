#ifndef MOOP_GATES_H
#define MOOP_GATES_H

#include <stdbool.h>

/* The reversible operator layer. These act in place on cells of the
 * gate-based system memory (tape loops) and each is its own inverse.
 * Segregation rule: nothing in this layer may touch user-facing RAM.
 *
 * A controlled gate is self-inverse only while its target is not one of
 * its controls: x ^= x always answers 0, which erases x. Controls are
 * therefore passed by address, so the gate itself can see the alias: it
 * refuses (returns false) before writing anything. Two controls may
 * share a cell; that loses nothing. */

void moop_not(bool *a);                            /* a ^= 1            */
[[nodiscard]] bool moop_cnot(const bool *c, bool *target); /* target ^= c */
[[nodiscard]] bool moop_ccnot(const bool *c1, const bool *c2,
                              bool *target);       /* target ^= c1 & c2 */
void moop_swap(bool *a, bool *b);

#endif
