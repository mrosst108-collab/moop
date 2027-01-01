/* The claims of docs/model-v0.2.md, checked against the real core.
 * Exhaustive over every cell assignment at the lengths named. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "body.h"
#include "encode.h"
#include "logic.h"
#include "proto.h"

static int failures;

static void check(bool ok, const char *desc)
{
    printf("%s - %s\n", ok ? "ok  " : "FAIL", desc);
    if (!ok)
        failures = 1;
}

/* A set of small integers; add() reports whether the key was new. */
static bool *set_new(size_t size)
{
    bool *set = calloc(size, sizeof *set);
    if (set == NULL)
        exit(1);
    return set;
}

static bool add(bool *set, size_t key)
{
    bool fresh = !set[key];
    set[key] = true;
    return fresh;
}

/* ---- T1: every state component is necessary ---- */

static void test_heads_are_state(void)
{
    Body x, y;
    body_init(&x, 3, 4, 0x09); /* a = 100, b = 1000 */
    body_init(&y, 3, 4, 0x09);
    y.core.a.head = 1;
    moop_core_step(&x.core);
    moop_core_step(&y.core);
    check(body_cells(&x) != body_cells(&y),
          "same cells, different heads: the next cells differ");
}

static void test_marks_are_state(void)
{
    Body x, y;
    body_init(&x, 3, 4, 0x01);
    body_init(&y, 3, 4, 0x01);
    body_set_marks(&y, 0x01);
    moop_core_prune(&x.core);
    moop_core_prune(&y.core);
    check(body_cells(&x) != body_cells(&y),
          "same cells and heads, different marks: pruning differs");
}

static void test_ticks_are_state(void)
{
    Body x, y;
    body_init(&x, 3, 4, 0x01); /* B blank: nothing ever fires */
    body_init(&y, 3, 4, 0x01);
    y.core.ticks = moop_core_epoch(&y.core) - 1;
    moop_core_run(&x.core, 1);
    moop_core_run(&y.core, 1);
    check(body_cells(&x) != body_cells(&y),
          "same cells, heads and marks, different tick count: run differs");
}

static void test_support_follows_heads(void)
{
    bool inside = true;
    for (unsigned s = 0; s < 1u << 12; s++)
        for (size_t t = 0; t < 35; t++) {
            Body x;
            body_init(&x, 5, 7, s);
            size_t ha = x.core.a.head = t % 5;
            size_t hb = x.core.b.head = t % 7;
            moop_core_step(&x.core);
            unsigned targets = 1u << (ha + 1) % 5 | 1u << (5 + (hb + 6) % 7);
            inside = inside && ((body_cells(&x) ^ s) & ~targets) == 0;
        }
    check(inside, "a step writes only the two cells its heads select");
}

/* ---- T2: the class of each real operation ---- */

static void test_step(void)
{
    enum { STATES = (1 << 12) * 35 };
    bool *image = set_new(STATES);
    bool bijective = true, inverse = true;
    size_t unrestored = 0, prune_differs = 0;
    for (unsigned s = 0; s < 1u << 12; s++)
        for (size_t ha = 0; ha < 5; ha++)
            for (size_t hb = 0; hb < 7; hb++) {
                Body x, y;
                body_init(&x, 5, 7, s);
                x.core.a.head = ha;
                x.core.b.head = hb;
                size_t start = body_index(&x);
                moop_core_step(&x.core);
                bijective = add(image, body_index(&x)) && bijective;
                moop_core_step_back(&x.core);
                inverse = inverse && body_index(&x) == start;
                unrestored += body_marks(&x) != 0;
                body_init(&y, 5, 7, s);
                moop_core_prune(&x.core);
                moop_core_prune(&y.core);
                prune_differs += body_cells(&x) != body_cells(&y);
            }
    free(image);
    check(bijective, "step is a bijection on (cells, heads)");
    check(inverse, "step_back inverts step on (cells, heads)");
    check(unrestored == 35840,
          "step_back leaves marks behind in 35840 of 143360 states");
    check(prune_differs == 35840,
          "step; step_back; prune differs from prune in those states");
}

static void test_step_loses_marks(void)
{
    /* both heads on set cells: the firing marks its cells whether or
     * not they were marked before, so two full states become one */
    Body x, y;
    body_init(&x, 3, 4, 0x09);
    body_init(&y, 3, 4, 0x09);
    body_set_marks(&y, 0x01);
    moop_core_step(&x.core);
    moop_core_step(&y.core);
    check(body_index(&x) == body_index(&y) && body_marks(&x) == body_marks(&y),
          "step is not injective once marks are counted as state");
}

static void test_maybe(void)
{
    enum { STATES = (1 << 7) * 12 };
    bool *image = set_new(STATES * 2);
    size_t hits = 0, ones = 0;
    for (unsigned s = 0; s < 1u << 7; s++)
        for (size_t ha = 0; ha < 3; ha++)
            for (size_t hb = 0; hb < 4; hb++) {
                Body x;
                body_init(&x, 3, 4, s);
                x.core.a.head = ha;
                x.core.b.head = hb;
                bool bit = moop_maybe(&x.core);
                ones += bit;
                hits += add(image, body_index(&x) * 2 + bit);
            }
    free(image);
    check(hits == STATES, "maybe is injective: core -> core x bit");
    check(hits < STATES * 2, "maybe is not onto core x bit");
    check(ones > 1 && STATES - ones > 1,
          "keeping only maybe's bit discards the core");
}

static void test_deposit(void)
{
    bool bijective = true, involution = true;
    for (unsigned long v = 0; v <= 7; v++) {
        bool *image = set_new(1u << 7);
        for (unsigned s = 0; s < 1u << 7; s++) {
            Body x;
            body_init(&x, 3, 4, s);
            moop_encode_xor(&x.core, v);
            bijective = add(image, body_cells(&x)) && bijective;
            moop_encode_xor(&x.core, v);
            involution = involution && body_cells(&x) == s;
        }
        free(image);
    }
    check(bijective && involution, "deposit is a self-inverse bijection on cells");
    Body x, y;
    body_init(&x, 5, 7, 31);
    body_init(&y, 5, 7, 31);
    moop_encode_xor(&x.core, 31);
    moop_encode_xor(&x.core, 31);
    moop_core_prune(&x.core);
    moop_core_prune(&y.core);
    check(moop_decode(&x.core) == 31 && moop_decode(&y.core) == 0,
          "deposit twice leaves marks that change a later prune");
}

static void test_exchange(void)
{
    /* B-loops and their marks take no part; vary all of A's */
    bool swaps = true, involution = true;
    for (unsigned s = 0; s < 1u << 12; s++) {
        Body x, y;
        body_init(&x, 3, 4, s & 7);
        body_init(&y, 3, 4, s >> 3 & 7);
        body_set_marks(&x, s >> 6 & 7);
        body_set_marks(&y, s >> 9 & 7);
        moop_exchange(&x.core, &y.core);
        swaps = swaps && body_cells(&x) == (s >> 3 & 7)
                && body_marks(&x) == (s >> 9 & 7);
        moop_exchange(&x.core, &y.core);
        involution = involution && body_cells(&x) == (s & 7)
                     && body_cells(&y) == (s >> 3 & 7)
                     && body_marks(&x) == (s >> 6 & 7)
                     && body_marks(&y) == (s >> 9 & 7);
    }
    check(swaps && involution,
          "exchange is a self-inverse bijection on cells and marks");
}

static void birth(Body *parent, Body *child, MoopProto *generator)
{
    MoopProto born;
    generator->core = parent->core;
    generator->facing = MOOP_FACING_USER;
    moop_proto_generate(generator, &born, child->a, child->ma, 3,
                        child->b, child->mb, 4, NULL, 0);
    parent->core = generator->core;
    child->core = born.core;
}

static void test_birth(void)
{
    bool *image = set_new((size_t)(1 << 7) * 12 * (1 << 7));
    bool injective = true, undone = true, overwrites = true;
    for (unsigned s = 0; s < 1u << 7; s++) {
        Body parent, child = {0}, again, used;
        MoopProto generator = {0};
        body_init(&parent, 3, 4, s);
        size_t start = body_index(&parent);
        birth(&parent, &child, &generator);
        injective = add(image, body_index(&parent) * (1 << 7)
                               + body_cells(&child)) && injective;
        for (int i = 0; i < 7; i++)
            moop_core_step_back(&parent.core);
        undone = undone && body_index(&parent) == start;

        body_init(&again, 3, 4, s);
        body_init(&used, 3, 4, 0x7f);
        birth(&again, &used, &generator);
        overwrites = overwrites && body_cells(&used) == body_cells(&child);
    }
    free(image);
    check(injective, "birth is injective: parent -> parent x child");
    check(undone, "the generator steps back to before the birth");
    check(overwrites, "birth into used storage forgets what was there");
}

static void test_prune(void)
{
    /* zeroing every unmarked cell at once leaves the elapsed epoch's
     * replay unchanged; what may change is the future */
    bool replays = true;
    size_t future = 0;
    for (unsigned s = 0; s < 1u << 10; s++) {
        Body x, y, kept;
        body_init(&x, 4, 6, s);
        body_steps(&x, 12);
        unsigned marks = body_marks(&x);
        kept = x;
        kept.core.a.cells = kept.a;
        kept.core.a.marks = kept.ma;
        kept.core.b.cells = kept.b;
        kept.core.b.marks = kept.mb;
        moop_core_prune(&x.core);
        body_init(&y, 4, 6, s & marks);
        body_steps(&y, 12);
        replays = replays && body_cells(&y) == body_cells(&x)
                  && body_marks(&y) == marks;
        body_steps(&x, 12);
        body_steps(&kept, 12);
        future += ((body_cells(&x) ^ body_cells(&kept)) & marks) != 0;
    }
    check(replays, "zeroing unmarked cells preserves the elapsed epoch");
    printf("#      future of marked cells differs in %zu of 1024 at (4,6)\n",
           future);
    check(future > 0, "zeroing unmarked cells can change later epochs");
}

static void test_unmarked_is_not_independent(void)
{
    /* a[0] = 0 prevents a firing and stays unmarked; a[0] = 1 fires */
    Body x, y;
    body_init(&x, 3, 4, 0x08);
    body_init(&y, 3, 4, 0x09);
    moop_core_step(&x.core);
    moop_core_step(&y.core);
    check(!x.ma[0] && (body_cells(&x) ^ body_cells(&y)) != 0x01,
          "flipping an unmarked 0 changes other cells");
}

/* ---- T3: closure under composition ---- */

static void test_maybe_composes(void)
{
    /* three draws: still injective with the core kept */
    bool *image = set_new((size_t)(1 << 7) * 12 * 8);
    bool injective = true;
    for (unsigned s = 0; s < 1u << 7; s++) {
        Body x;
        body_init(&x, 3, 4, s);
        unsigned bits = 0;
        for (int i = 0; i < 3; i++)
            bits = bits << 1 | moop_maybe(&x.core);
        injective = add(image, body_index(&x) * 8 + bits) && injective;
    }
    free(image);
    check(injective, "embeddings compose: repeated maybe stays injective");
}

static size_t image_after(size_t epochs)
{
    bool *image = set_new(1u << 10);
    size_t count = 0;
    for (unsigned s = 0; s < 1u << 10; s++) {
        Body x;
        body_init(&x, 4, 6, s);
        moop_core_run(&x.core, 12 * epochs);
        count += add(image, body_cells(&x));
    }
    free(image);
    return count;
}

static void test_loss_accumulates(void)
{
    size_t one = image_after(1), two = image_after(2), three = image_after(3);
    printf("#      distinct states left at (4,6): 1024, %zu, %zu, %zu\n",
           one, two, three);
    check(one < 1024 && two < one && three < two,
          "pruning loss accumulates over epochs");
}

static void test_ordering(void)
{
    /* gates of consecutive ticks share cells and do not commute */
    size_t differ = 0;
    for (unsigned s = 0; s < 1u << 12; s++) {
        unsigned end[2];
        for (size_t order = 0; order < 2; order++) {
            Body x;
            body_init(&x, 5, 7, s);
            for (size_t i = 0; i < 2; i++) {
                size_t t = i ^ order;
                x.core.a.head = t;
                x.core.b.head = (7 - t) % 7;
                moop_core_step(&x.core);
            }
            end[order] = body_cells(&x);
        }
        differ += end[0] != end[1];
    }
    check(differ == 512,
          "reordering two consecutive ticks changes 512 of 4096 states");
}

static void test_separate_bodies(void)
{
    bool same = true;
    for (unsigned s = 0; s < 1u << 14; s++) {
        Body x[2], y[2];
        for (int order = 0; order < 2; order++) {
            body_init(&x[order], 3, 4, s & 0x7f);
            body_init(&y[order], 3, 4, s >> 7);
            moop_core_step(order ? &y[order].core : &x[order].core);
            moop_core_step(order ? &x[order].core : &y[order].core);
        }
        same = same && body_index(&x[0]) == body_index(&x[1])
               && body_index(&y[0]) == body_index(&y[1]);
    }
    check(same, "steps of separate bodies reach one state in either order");
}

int main(void)
{
    test_heads_are_state();
    test_marks_are_state();
    test_ticks_are_state();
    test_support_follows_heads();
    test_step();
    test_step_loses_marks();
    test_maybe();
    test_deposit();
    test_exchange();
    test_birth();
    test_prune();
    test_unmarked_is_not_independent();
    test_maybe_composes();
    test_loss_accumulates();
    test_ordering();
    test_separate_bodies();
    return failures;
}
