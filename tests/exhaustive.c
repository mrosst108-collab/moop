/* Exhaustive enumeration of the real core, printed as CSV. `make test`
 * compares the output with tests/exhaustive.csv; docs/model-v0.2.md
 * defines the columns. Every initial cell assignment is run from heads
 * (0, 0) with marks clear. Nothing here is sampled or extrapolated: a
 * quantity that is not enumerated prints NOT_COMPUTED. */

#include <stdio.h>
#include <stdlib.h>
#include "body.h"

static size_t head_pairs_met(size_t la, size_t lb)
{
    bool met[BODY_MAX][BODY_MAX] = {0};
    size_t count = 0;
    Body x;
    body_init(&x, la, lb, 0);
    for (size_t t = moop_core_epoch(&x.core); t > 0; t--) {
        bool *seen = &met[x.core.a.head][x.core.b.head];
        count += !*seen;
        *seen = true;
        moop_core_step(&x.core);
    }
    return count;
}

static size_t max_state_period(size_t la, size_t lb)
{
    size_t max = 0;
    for (unsigned s = 0; s < 1u << (la + lb); s++) {
        Body x;
        body_init(&x, la, lb, s);
        size_t start = body_index(&x), period = 0;
        do {
            moop_core_step(&x.core);
            period++;
        } while (body_index(&x) != start);
        if (period > max)
            max = period;
    }
    return max;
}

/* Flip each cell left unmarked after one epoch and replay the epoch:
 * how often does any OTHER cell end up different? */
static void inert_flips(size_t la, size_t lb, size_t *flips, size_t *changed)
{
    *flips = *changed = 0;
    for (unsigned s = 0; s < 1u << (la + lb); s++) {
        Body x;
        body_init(&x, la, lb, s);
        size_t epoch = moop_core_epoch(&x.core);
        body_steps(&x, epoch);
        for (size_t i = 0; i < la + lb; i++) {
            if (body_marks(&x) >> i & 1)
                continue;
            Body y;
            body_init(&y, la, lb, s ^ 1u << i);
            body_steps(&y, epoch);
            ++*flips;
            *changed += body_cells(&y) != (body_cells(&x) ^ 1u << i);
        }
    }
}

static void row(size_t la, size_t lb, bool deep)
{
    unsigned states = 1u << (la + lb);
    unsigned *fibre = calloc(states, sizeof *fibre);
    if (fibre == NULL)
        exit(1);
    size_t epoch = 0, losing = 0;
    unsigned max_fibre = 0;
    for (unsigned s = 0; s < states; s++) {
        Body x;
        body_init(&x, la, lb, s);
        epoch = moop_core_epoch(&x.core);
        losing += moop_core_run(&x.core, epoch) > 0;
        unsigned size = ++fibre[body_cells(&x)];
        if (size > max_fibre)
            max_fibre = size;
    }
    free(fibre);
    unsigned garbage = 0;
    while (1u << garbage < max_fibre)
        garbage++;
    printf("%zu,%zu,%u,%zu,%zu,%zu,%u,%u,", la, lb, states, epoch,
           head_pairs_met(la, lb), losing, max_fibre, garbage);
    if (deep) {
        size_t flips, changed;
        inert_flips(la, lb, &flips, &changed);
        printf("%zu,%zu,%zu\n", max_state_period(la, lb), flips, changed);
    } else {
        printf("NOT_COMPUTED,NOT_COMPUTED,NOT_COMPUTED\n");
    }
}

int main(void)
{
    printf("len_a,len_b,states,epoch,head_pairs_met,states_losing_bits,"
           "max_fibre,garbage_bits,max_state_period,inert_flips,"
           "inert_flips_changing_rest\n");
    row(2, 3, true);
    row(3, 4, true);
    row(3, 5, true);
    row(4, 6, true);
    row(5, 6, true);
    row(5, 7, true);
    row(8, 12, false);
    row(8, 13, false); /* the interpreter's loop lengths */
    return 0;
}
