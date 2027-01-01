/* Enumerates the epoch map for one loop pair and prints the rows of
 * tests/audit-results.tsv that belong to it. docs/model-v0.3.md defines
 * every quantity. Usage: epochs LEN_A LEN_B */

#include <math.h>
#include <string.h>
#include "epoch_map.h"

/* The commit whose core these results describe. */
#define SOURCE_COMMIT "f66507d"
#define START "cells=all heads=0:0 marks=clear ticks=0"
#define POWERS 20

static size_t la, lb;

static void row(const char *assertion, const char *expected,
                const char *method)
{
    printf("%zu-%zu/%s\t%s\t%zu\t%zu\t%s\t%s\t%s\t%s\n", la, lb, assertion,
           SOURCE_COMMIT, la, lb, START, assertion, expected, method);
}

static void count_row(const char *assertion, size_t value, const char *method)
{
    char text[32];
    snprintf(text, sizeof text, "%zu", value);
    row(assertion, text, method);
}

/* Run-length text: "value*count value*count ...". */
static void runs_row(const char *assertion, const size_t *value, size_t count,
                     const char *method)
{
    char *text = table(count + 1, 48), *end = text;
    for (size_t i = 0; i < count;) {
        size_t j = i;
        while (j < count && value[j] == value[i])
            j++;
        end += sprintf(end, "%s%zu*%zu", i ? " " : "", value[i], j - i);
        i = j;
    }
    row(assertion, count ? text : "none", method);
    free(text);
}

/* The four separate measurements of loss after k epochs, from E^k itself. */
static size_t loss_rows(size_t k, const unsigned *power, unsigned states,
                      unsigned *fibre)
{
    char name[48], text[32];
    unsigned max = fibres(power, states, fibre);
    size_t image = 0;
    double entropy = 0;
    for (unsigned y = 0; y < states; y++)
        if (fibre[y] > 0) {
            image++;
            entropy += fibre[y] * log2(fibre[y]);
        }
    snprintf(name, sizeof name, "image_size@%zu", k);
    count_row(name, image, "fibres of E^k");
    snprintf(name, sizeof name, "max_fibre@%zu", k);
    count_row(name, max, "fibres of E^k");
    snprintf(name, sizeof name, "garbage_bits@%zu", k);
    count_row(name, ceil_log2(max), "fibres of E^k");
    snprintf(name, sizeof name, "uniform_entropy_bits@%zu", k);
    snprintf(text, sizeof text, "%.4f", entropy / states);
    row(name, text, "fibres of E^k");
    return image;
}

int main(int argc, char **argv)
{
    if (argc != 3)
        return 2;
    la = strtoul(argv[1], NULL, 10);
    lb = strtoul(argv[2], NULL, 10);
    if (la < 2 || lb < 2 || la > BODY_MAX || lb > BODY_MAX || la + lb > 24)
        return 2;
    unsigned states = 1u << (la + lb);

    unsigned *power[POWERS]; /* power[j] = E^(2^j) */
    unsigned *map = power[0] = table(states, sizeof *map);
    bool *erases = table(states, sizeof *erases);
    size_t erasing = 0;
    for (unsigned s = 0; s < states; s++) {
        size_t bits;
        map[s] = epoch_map(la, lb, s, &bits);
        erases[s] = bits > 0;
        erasing += erases[s];
    }

    unsigned *layer = table(states, sizeof *layer);
    unsigned tau = peel(map, states, layer);
    size_t *size = table((size_t)tau + 1, sizeof *size);
    size_t recurrent_erasing = 0;
    for (unsigned s = 0; s < states; s++) {
        size[layer[s]]++;
        recurrent_erasing += layer[s] == 0 && erases[s];
    }
    size_t *cycles = table((size_t)size[0] + 1, sizeof *cycles);
    bool *seen = table(states, sizeof *seen);
    for (unsigned s = 0; s < states; s++) {
        size_t length = 0;
        if (layer[s] != 0)
            continue;
        for (unsigned t = s; !seen[t]; t = map[t]) {
            seen[t] = true;
            length++;
        }
        cycles[length] += length > 0;
    }
    char *text = table(size[0] + 1, 48), *end = text;
    for (size_t n = 1; n <= size[0]; n++)
        if (cycles[n] > 0)
            end += sprintf(end, "%s%zu*%zu", end == text ? "" : " ",
                           n, cycles[n]);

    count_row("states", states, "enumeration");
    count_row("states_erasing_bits@1", erasing, "enumeration");
    count_row("tau_img", tau, "peeling");
    count_row("eventual_image", size[0], "peeling");
    count_row("recurrent_erasing_bits", recurrent_erasing, "peeling");
    runs_row("layer_sizes", size + 1, tau, "peeling");
    row("cycle_lengths", text, "cycle walk");

    /* loss at selected epochs; E^k by repeated squaring, so the late
     * epochs are an independent check on the peeling */
    unsigned *at = table(states, sizeof *at);
    unsigned *next = table(states, sizeof *next);
    unsigned *fibre = table(states, sizeof *fibre);
    int top = 0;
    while (1u << top < tau + 1) {
        power[top + 1] = table(states, sizeof *at);
        compose(power[top], power[top], power[top + 1], states);
        top++;
    }
    size_t selected[] = {1, 2, 3, 10, 100, 1000, 10000, tau, tau + 1};
    size_t last = 0;
    for (size_t i = 0; i < sizeof selected / sizeof *selected; i++) {
        size_t k = selected[i];
        if (k <= last || (k > tau && k != tau + 1u))
            continue;
        last = k;
        for (unsigned s = 0; s < states; s++)
            at[s] = s;
        for (int j = 0; j <= top; j++)
            if (k >> j & 1)
                compose(power[j], at, at, states);
        size_t peeled = states;
        for (size_t n = 1; n <= k && n <= tau; n++)
            peeled -= size[n];
        if (loss_rows(k, at, states, fibre) != peeled) {
            printf("INCONSISTENT: peeling leaves %zu states\n", peeled);
            return 1;
        }
    }
    unsigned final = fibres(at, states, fibre);

    /* the first epoch whose largest fibre is already the final one:
     * max_fibre never decreases, so descend through the powers */
    size_t before = 0;
    for (unsigned s = 0; s < states; s++)
        at[s] = s;
    for (int j = top; j >= 0; j--) {
        compose(power[j], at, next, states);
        if (fibres(next, states, fibre) < final) {
            unsigned *swap = at;
            at = next;
            next = swap;
            before += (size_t)1 << j;
        }
    }
    count_row("tau_fibre", before + 1, "fibres of E^k");
    return 0;
}
