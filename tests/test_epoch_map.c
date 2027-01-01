/* The claims of docs/model-v0.3.md, checked against the real core. The
 * larger loop pairs are covered by tests/epochs.c. */

#include <string.h>
#include "epoch_map.h"

static int failures;

static void check(bool ok, const char *desc)
{
    printf("%s - %s\n", ok ? "ok  " : "FAIL", desc);
    if (!ok)
        failures = 1;
}

static const size_t pairs[][2] = {
    {2, 3}, {3, 4}, {3, 5}, {4, 6}, {5, 6}, {5, 7},
    {4, 8}, {6, 6}, {6, 8}, {6, 9},
};
enum { PAIRS = sizeof pairs / sizeof *pairs };

/* ---- T1: epoch-map semantics ---- */

static void test_definition(void)
{
    bool steps = true, reset = true, repeats = true;
    for (size_t p = 0; p < PAIRS; p++) {
        size_t la = pairs[p][0], lb = pairs[p][1];
        for (unsigned s = 0; s < 1u << (la + lb); s++) {
            Body x, y;
            body_init(&x, la, lb, s);
            size_t epoch = moop_core_epoch(&x.core);
            body_steps(&x, epoch);
            moop_core_prune(&x.core);
            steps = steps && body_cells(&x) == epoch_map(la, lb, s, NULL);

            body_init(&y, la, lb, s);
            moop_core_run(&y.core, epoch);
            reset = reset && y.core.a.head == 0 && y.core.b.head == 0
                    && y.core.ticks == 0 && body_marks(&y) == 0;
            moop_core_run(&y.core, 2 * epoch);
            unsigned e = s;
            for (int k = 0; k < 3; k++)
                e = epoch_map(la, lb, e, NULL);
            repeats = repeats && body_cells(&y) == e;
        }
    }
    check(steps, "the epoch map is lcm steps and then a prune");
    check(reset, "an epoch returns heads, marks and ticks to their start");
    check(repeats, "one run of three epochs is the epoch map three times");
}

static unsigned rotate(unsigned s, size_t la, size_t lb, size_t ha, size_t hb)
{
    unsigned out = 0;
    for (size_t i = 0; i < la; i++)
        out |= (s >> (i + ha) % la & 1) << i;
    for (size_t i = 0; i < lb; i++)
        out |= (s >> (la + (i + hb) % lb) & 1) << (la + i);
    return out;
}

static void test_start_heads(void)
{
    bool same = true;
    for (unsigned s = 0; s < 1u << 10; s++)
        for (size_t ha = 0; ha < 4; ha++)
            for (size_t hb = 0; hb < 6; hb++) {
                Body x;
                body_init(&x, 4, 6, s);
                x.core.a.head = ha;
                x.core.b.head = hb;
                moop_core_run(&x.core, 12);
                same = same && rotate(body_cells(&x), 4, 6, ha, hb)
                       == epoch_map(4, 6, rotate(s, 4, 6, ha, hb), NULL);
            }
    check(same, "other starting heads only relabel the cells");
}

static void test_trim(void)
{
    /* E(s) = E(s with its doomed bits already cleared), and E is
     * injective on states that erase nothing */
    bool collides = true, clean = true, injective = true, counts = true;
    for (size_t p = 0; p < PAIRS; p++) {
        size_t la = pairs[p][0], lb = pairs[p][1];
        unsigned states = 1u << (la + lb);
        unsigned *fibre = table(states, sizeof *fibre);
        bool *hit = table(states, sizeof *hit);
        size_t erasing = 0, image = 0;
        for (unsigned s = 0; s < states; s++) {
            Body x;
            size_t erased = 0, again = 0;
            body_init(&x, la, lb, s);
            body_steps(&x, moop_core_epoch(&x.core));
            unsigned trimmed = s & body_marks(&x);
            unsigned e = epoch_map(la, lb, s, &erased);
            collides = collides && epoch_map(la, lb, trimmed, &again) == e;
            clean = clean && again == 0 && (erased > 0) == (trimmed != s);
            erasing += erased > 0;
            if (erased == 0)
                injective = injective && ++fibre[e] == 1;
            image += !hit[e];
            hit[e] = true;
        }
        counts = counts && image == states - erasing;
        free(fibre);
        free(hit);
    }
    check(collides && clean,
          "a state that erases bits collides with its trimmed twin");
    check(injective, "the epoch map is injective on states that erase nothing");
    check(counts, "the first layer has as many states as erase bits");
}

/* ---- T2, T3, T4 for one loop pair ---- */

typedef struct {
    bool layers, bijective, cycles, erasure, monotone, settles, entropy;
} Verdict;

static void test_pair(size_t la, size_t lb, Verdict *v)
{
    unsigned states = 1u << (la + lb);
    unsigned *map = table(states, sizeof *map);
    unsigned *layer = table(states, sizeof *layer);
    unsigned *power = table(states, sizeof *power);
    unsigned *fibre = table(states, sizeof *fibre);
    bool *in = table(states, sizeof *in);
    bool *erases = table(states, sizeof *erases);
    for (unsigned s = 0; s < states; s++) {
        size_t erased;
        map[s] = epoch_map(la, lb, s, &erased);
        erases[s] = erased > 0;
        power[s] = s;
        in[s] = true;
    }
    unsigned tau = peel(map, states, layer);

    /* literal repeated image enumeration, against the peeled layers */
    size_t size = states;
    unsigned max = 1, n = 0;
    for (;;) {
        bool *out = table(states, sizeof *out);
        size_t next = 0;
        for (unsigned s = 0; s < states; s++)
            if (in[s] && !out[map[s]]) {
                out[map[s]] = true;
                next++;
            }
        /* fibres of E^(n+1): classes merge exactly while the image shrinks */
        compose(map, power, power, states);
        unsigned wider = fibres(power, states, fibre);
        size_t classes = 0;
        for (unsigned y = 0; y < states; y++)
            classes += fibre[y] > 0;
        v->monotone = v->monotone && wider >= max;
        v->entropy = v->entropy && classes == next;
        if (next == size) {
            v->settles = v->settles && wider == max && n == tau;
            free(out);
            break;
        }
        n++;
        max = wider;
        size = next;
        for (unsigned s = 0; s < states; s++)
            v->layers = v->layers && (in[s] && !out[s]) == (layer[s] == n);
        free(in);
        in = out;
    }

    /* in is now the eventual image */
    size_t erasing = 0;
    for (unsigned y = 0; y < states; y++)
        fibre[y] = 0;
    for (unsigned s = 0; s < states; s++) {
        v->layers = v->layers && in[s] == (layer[s] == 0);
        if (!in[s])
            continue;
        v->bijective = v->bijective && in[map[s]] && ++fibre[map[s]] == 1;
        unsigned t = map[s];
        size_t steps = 1;
        for (; t != s && steps <= size; steps++)
            t = map[t];
        v->cycles = v->cycles && t == s;
        if (erases[s]) {
            /* the trimmed twin has the same successor, so bijectivity on
             * the eventual image forces it to be transient */
            Body x;
            body_init(&x, la, lb, s);
            body_steps(&x, moop_core_epoch(&x.core));
            unsigned twin = s & body_marks(&x);
            v->erasure = v->erasure && twin != s && !in[twin]
                         && map[twin] == map[s];
            erasing++;
        }
    }
    if (la == 4 && lb == 6)
        check(erasing == 3,
              "three recurrent states at (4,6) erase bits every time round");
    free(map);
    free(layer);
    free(power);
    free(fibre);
    free(in);
    free(erases);
}

int main(void)
{
    test_definition();
    test_start_heads();
    test_trim();
    Verdict v = {true, true, true, true, true, true, true};
    for (size_t p = 0; p < PAIRS; p++)
        test_pair(pairs[p][0], pairs[p][1], &v);
    check(v.layers, "peeling matches repeated image enumeration");
    check(v.bijective, "the epoch map is a bijection on the eventual image");
    check(v.cycles, "every state of the eventual image lies on a cycle");
    check(v.erasure, "a recurrent state that erases bits has a transient twin");
    check(v.monotone, "the largest fibre never shrinks");
    check(v.settles, "the largest fibre is final once the image is stable");
    check(v.entropy, "fibres merge exactly in the epochs where the image shrinks");
    return failures;
}
