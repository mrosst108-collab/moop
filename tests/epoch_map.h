#ifndef MOOP_TEST_EPOCH_MAP_H
#define MOOP_TEST_EPOCH_MAP_H

/* The epoch map E of docs/model-v0.3.md as a table, and its functional
 * graph. E(s): load cells s with heads (0, 0), marks clear and tick count
 * zero; run one epoch through moop_core_run, which prunes at the end; read
 * the cells back. */

#include <stdio.h>
#include <stdlib.h>
#include "body.h"

static inline void *table(size_t count, size_t size)
{
    void *t = calloc(count, size);
    if (t == NULL) {
        fputs("out of memory\n", stderr);
        exit(1);
    }
    return t;
}

static inline unsigned epoch_map(size_t la, size_t lb, unsigned cells,
                                 size_t *erased)
{
    Body x;
    body_init(&x, la, lb, cells);
    size_t bits = moop_core_run(&x.core, moop_core_epoch(&x.core));
    if (erased != NULL)
        *erased = bits;
    return body_cells(&x);
}

/* Synchronous peeling of indegree-zero vertices. layer[s] = n when s is in
 * A_n (reachable after n-1 epochs, not after n), and 0 when s is never
 * removed, i.e. recurrent. Returns tau, the number of layers. */
static inline unsigned peel(const unsigned *map, unsigned states,
                            unsigned *layer)
{
    unsigned *indegree = table(states, sizeof *indegree);
    unsigned *queue = table(states, sizeof *queue);
    size_t head = 0, tail = 0;
    unsigned tau = 0;
    for (unsigned s = 0; s < states; s++)
        indegree[map[s]]++;
    for (unsigned s = 0; s < states; s++) {
        layer[s] = 0;
        if (indegree[s] == 0) {
            layer[s] = 1;
            queue[tail++] = s;
        }
    }
    /* first in, first out: a vertex is freed by its last-peeled
     * predecessor, so the queue stays ordered by layer */
    while (head < tail) {
        unsigned s = queue[head++];
        tau = layer[s];
        if (--indegree[map[s]] == 0) {
            layer[map[s]] = layer[s] + 1;
            queue[tail++] = map[s];
        }
    }
    free(indegree);
    free(queue);
    return tau;
}

/* out = g after f. out may be f. */
static inline void compose(const unsigned *g, const unsigned *f,
                           unsigned *out, unsigned states)
{
    for (unsigned s = 0; s < states; s++)
        out[s] = g[f[s]];
}

/* fibre[y] = how many states f sends to y. Returns the largest. */
static inline unsigned fibres(const unsigned *f, unsigned states,
                              unsigned *fibre)
{
    unsigned max = 0;
    for (unsigned y = 0; y < states; y++)
        fibre[y] = 0;
    for (unsigned s = 0; s < states; s++)
        if (++fibre[f[s]] > max)
            max = fibre[f[s]];
    return max;
}

static inline unsigned ceil_log2(unsigned n)
{
    unsigned bits = 0;
    while (1u << bits < n)
        bits++;
    return bits;
}

#endif
