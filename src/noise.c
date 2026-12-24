#include "noise.h"

/* SplitMix64's finalizer (Steele, Lea and Flood, 2014). */
static uint64_t mix(uint64_t x)
{
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9u;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBu;
    return x ^ (x >> 31);
}

static bool cell(const MoopNoise *noise)
{
    return mix(mix(noise->seed) + noise->head * 0x9E3779B97F4A7C15u) >> 63;
}

bool moop_noise_draw(MoopNoise *noise)
{
    noise->head++;
    return cell(noise);
}

bool moop_noise_undraw(MoopNoise *noise)
{
    bool drawn = cell(noise);
    noise->head--;
    return drawn;
}
