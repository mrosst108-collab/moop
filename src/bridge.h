#ifndef MOOP_BRIDGE_H
#define MOOP_BRIDGE_H

#include <stdbool.h>
#include "tapeloop.h"

/* The bridge: everything the user layer can do to a body, in the one
 * sanctioned shape: reversible effect inside, observation outside.
 * Actors and protos (actor.h, proto.h) build on it. */

/* MAYBE steps the core one tick and observes the cell under loop A's
 * head. Deterministic (same tapes, same answers), and its only effect is
 * a reversible step, so no information is lost. */
bool moop_maybe(MoopCore *oracle);

/* The same bridge walked the other way: gives back the answer the last
 * moop_maybe drew and steps the core back to before the draw. */
bool moop_unmaybe(MoopCore *oracle);

/* The value encoding: how user-visible numbers live on tape states.
 * Bit i of a value is cell i of loop A.
 *
 * It is built from involutions, so `<->` is bijective as
 * a fact, not a figure of speech:
 *
 * - moop_encode_xor deposits a value with gate-layer NOTs (XOR).
 *   Self-inverse: encoding the same value twice erases it. Writing and
 *   unwriting are the same reversible act. Deposited cells are marked
 *   causal — a deliberate deposit must survive pruning.
 * - moop_exchange swaps two bodies' A-tapes with gate-layer SWAPs.
 *   Self-inverse and symmetric; marks travel with their cells, so a
 *   bit's causal history rides along.
 * - moop_decode is pure observation (reads, changes nothing).
 *
 * Values wider than loop A do not fit; callers must refuse them rather
 * than truncate — silent truncation would make `<->` lossy, which is
 * the one thing it must never be. */

void moop_encode_xor(MoopCore *core, unsigned long value);
unsigned long moop_decode(const MoopCore *core);
void moop_exchange(MoopCore *x, MoopCore *y);

/* Largest value loop A can carry. */
unsigned long moop_encode_max(const MoopCore *core);

#endif
