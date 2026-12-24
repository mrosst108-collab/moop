#ifndef MOOP_NOISE_H
#define MOOP_NOISE_H

#include <stdbool.h>
#include <stdint.h>

/* Noise from outside the machine, as a tape too long to store: cell i is
 * a fixed function of the seed, and a draw moves the head one cell. So
 * drawing loses nothing (stepping back finds the same cell), keeps no
 * log, and the same seed replays the same run.
 *
 * Good for games, simulations and sampling. Not for secrets. */

typedef struct {
    uint64_t seed;
    uint64_t head;
} MoopNoise;

/* Exact inverses, with MAYBE's convention: move, then observe; and going
 * back, observe the last answer again, then move. */
bool moop_noise_draw(MoopNoise *noise);
bool moop_noise_undraw(MoopNoise *noise);

#endif
