#ifndef MOOP_TEST_BODY_H
#define MOOP_TEST_BODY_H

/* A small core with its storage, addressable as integers so tests can
 * enumerate every state. Bit i of `cells`/`marks` is cell i of loop A;
 * bit len_a + i is cell i of loop B. */

#include "tapeloop.h"

#define BODY_MAX 16

typedef struct {
    bool a[BODY_MAX], b[BODY_MAX], ma[BODY_MAX], mb[BODY_MAX];
    MoopCore core;
} Body;

static inline void unpack(bool *a, size_t len_a, bool *b, size_t len_b,
                          unsigned bits)
{
    for (size_t i = 0; i < len_a; i++)
        a[i] = bits >> i & 1;
    for (size_t i = 0; i < len_b; i++)
        b[i] = bits >> (len_a + i) & 1;
}

static inline unsigned pack(const bool *a, size_t len_a,
                            const bool *b, size_t len_b)
{
    unsigned bits = 0;
    for (size_t i = 0; i < len_a; i++)
        bits |= (unsigned)a[i] << i;
    for (size_t i = 0; i < len_b; i++)
        bits |= (unsigned)b[i] << (len_a + i);
    return bits;
}

/* Heads at (0, 0), marks clear, tick count zero. */
static inline void body_init(Body *x, size_t len_a, size_t len_b,
                             unsigned cells)
{
    moop_core_init(&x->core, x->a, x->ma, len_a, x->b, x->mb, len_b);
    unpack(x->a, len_a, x->b, len_b, cells);
}

static inline unsigned body_cells(const Body *x)
{
    return pack(x->a, x->core.a.len, x->b, x->core.b.len);
}

static inline unsigned body_marks(const Body *x)
{
    return pack(x->ma, x->core.a.len, x->mb, x->core.b.len);
}

static inline void body_set_marks(Body *x, unsigned marks)
{
    unpack(x->ma, x->core.a.len, x->mb, x->core.b.len, marks);
}

/* Index of the core state (cells, heads). */
static inline size_t body_index(const Body *x)
{
    return ((size_t)body_cells(x) * x->core.a.len + x->core.a.head)
           * x->core.b.len + x->core.b.head;
}

static inline void body_steps(Body *x, size_t ticks)
{
    while (ticks-- > 0)
        moop_core_step(&x->core);
}

#endif
