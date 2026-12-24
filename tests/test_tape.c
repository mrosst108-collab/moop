/* The tapes as a machine that runs programs (docs/tape.md).
 *
 *   test_tape               the instruction table on small loops, and every
 *                           program in the registry, forwards and back
 *   test_tape --trace       print every program's run, tick by tick
 *   test_tape --exhaustive  measure every configuration of the 8x13 core
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bridge.h"
#include "tapeloop.h"

#define A 8
#define B 13
#define EPOCH (A * B)
#define STATES (1u << (A + B))

static int failures;

static void check(bool ok, const char *desc)
{
    printf("%s - %s\n", ok ? "ok  " : "FAIL", desc);
    if (!ok)
        failures = 1;
}

typedef struct {
    bool a[A], b[B], marks_a[A], marks_b[B];
    MoopCore core;
} Machine;

/* The travelling bit is not stored: it is what the cells under the heads
 * say together. */
static bool bit(const MoopCore *c)
{
    return c->a.cells[c->a.head] && c->b.cells[c->b.head];
}

typedef enum { PASS, NOT, CLEAR } Instruction;
static const char *const NAMES[] = { "PASS", "NOT", "CLEAR" };

/* The pair about to come under the heads. */
static Instruction next_instruction(const MoopCore *c)
{
    bool x = c->a.cells[(c->a.head + 1) % c->a.len];
    bool y = c->b.cells[(c->b.head + c->b.len - 1) % c->b.len];
    return x != y ? CLEAR : x ? NOT : PASS;
}

static bool obey(Instruction instruction, bool in)
{
    return instruction == PASS ? in : instruction == NOT ? !in : false;
}

/* One tick: the bit must do what the pair says, and the tick must undo to
 * the same heads and bit. The caller compares the tapes. */
static bool lawful_tick(MoopCore *c)
{
    size_t ha = c->a.head, hb = c->b.head;
    bool in = bit(c), want = obey(next_instruction(c), in);
    moop_core_step(c);
    bool ok = bit(c) == want;
    moop_core_step_back(c);
    ok = ok && c->a.head == ha && c->b.head == hb && bit(c) == in;
    moop_core_step(c);
    return ok;
}

/* Cell i of loop A is bit i of `state`; loop B's cells follow. */
static void unpack(unsigned state, bool *a, size_t la, bool *b, size_t lb)
{
    for (size_t i = 0; i < la; i++)
        a[i] = state >> i & 1;
    for (size_t i = 0; i < lb; i++)
        b[i] = state >> (la + i) & 1;
}

static unsigned pack(const MoopCore *c)
{
    unsigned state = 0;
    for (size_t i = 0; i < c->a.len; i++)
        state |= (unsigned)c->a.cells[i] << i;
    for (size_t i = 0; i < c->b.len; i++)
        state |= (unsigned)c->b.cells[i] << (c->a.len + i);
    return state;
}

static void start(Machine *m)
{
    moop_core_init(&m->core, m->a, m->marks_a, A, m->b, m->marks_b, B);
}

static void load(Machine *m, unsigned state)
{
    unpack(state, m->a, A, m->b, B);
    start(m);
}

/* --- the instruction table ------------------------------------------- */

static void test_table_on_small_loops(void)
{
    static const size_t sizes[][2] = {
        {2, 2}, {2, 3}, {3, 2}, {3, 4}, {4, 4}, {4, 6}, {5, 3}, {5, 7},
    };
    bool lawful = true, back = true;
    for (size_t s = 0; s < sizeof sizes / sizeof *sizes; s++) {
        size_t la = sizes[s][0], lb = sizes[s][1];
        for (unsigned state = 0; state < 1u << (la + lb); state++) {
            bool a[A], b[B], ma[A], mb[B];
            MoopCore c;
            unpack(state, a, la, b, lb);
            moop_core_init(&c, a, ma, la, b, mb, lb);
            size_t epoch = moop_core_epoch(&c);
            for (size_t t = 0; t < epoch; t++)
                lawful = lawful_tick(&c) && lawful;
            for (size_t t = 0; t < epoch; t++)
                moop_core_step_back(&c);
            back = back && pack(&c) == state &&
                   c.a.head == 0 && c.b.head == 0;
        }
    }
    check(lawful, "the pair ahead is an instruction to the travelling bit");
    check(back, "every small machine runs its epoch back to the start");
}

/* --- programs -------------------------------------------------------- */

/* Tapes are written in the order the heads meet them, so column i is
 * instruction i; x and y are inputs, and missing cells are 0. The heads
 * start at column 0. Results are the travelling bit (BIT) or loop A's
 * cell of that column. `answers` lists them for each input in order. */
#define BIT (-1)

typedef struct {
    const char *name, *a, *b;
    int inputs, ticks;
    int results[2];
    int nresults;
    const char *answers;
} Program;

static const Program PROGRAMS[] = {
    { "COPY",        "x",        "1",         1, 1, {0, 1},  2, "00 11" },
    { "AND",         "x",        "y",         2, 1, {1},     1, "0 0 0 1" },
    { "NAND",        "x1",       "y1",        2, 1, {1},     1, "1 1 1 0" },
    /* carry, sum */
    { "HALF ADDER",  "x00xy",    "y01xy",     2, 4, {1, 4},  2, "00 01 01 10" },
    { "SELF-MODIFY", "1",        "x01000001", 1, 9, {BIT},   1, "1 0" },
};
#define NPROGRAMS (sizeof PROGRAMS / sizeof *PROGRAMS)

static size_t column_b(size_t column)
{
    return (B - column) % B;
}

static bool written(char c, bool x, bool y)
{
    return c == '1' || (c == 'x' && x) || (c == 'y' && y);
}

static void load_program(Machine *m, const Program *p, bool x, bool y)
{
    *m = (Machine){0};
    for (size_t i = 0; p->a[i] != '\0'; i++)
        m->a[i] = written(p->a[i], x, y);
    for (size_t i = 0; p->b[i] != '\0'; i++)
        m->b[column_b(i)] = written(p->b[i], x, y);
    start(m);
}

static void print_config(const MoopCore *c, int tick)
{
    printf("  %4d  A@%zu ", tick, c->a.head);
    for (size_t i = 0; i < A; i++)
        putchar('0' + c->a.cells[i]);
    printf("  B@%-2zu ", c->b.head);
    for (size_t i = 0; i < B; i++)
        putchar('0' + c->b.cells[column_b(i)]);
    printf("  bit %d", bit(c));
}

/* Run it, compare its answer, and undo it, meeting every configuration
 * again on the way back. */
static bool run_program(const Program *p, int input, bool trace)
{
    bool x = p->inputs == 2 ? input >> 1 : input, y = input & 1;
    Machine m, seen[16];
    load_program(&m, p, x, y);
    if (trace)
        printf(p->inputs == 2 ? "\n%s x=%d y=%d\n" : "\n%s x=%d\n",
               p->name, x, y);
    for (int t = 0; t < p->ticks; t++) {
        seen[t] = m;
        if (trace) {
            print_config(&m.core, t);
            printf("  next %s\n", NAMES[next_instruction(&m.core)]);
        }
        moop_core_step(&m.core);
    }
    if (trace) {
        print_config(&m.core, p->ticks);
        printf("  answer ");
    }

    bool ok = true;
    const char *want = p->answers + input * (p->nresults + 1);
    for (int i = 0; i < p->nresults; i++) {
        bool got = p->results[i] == BIT ? bit(&m.core) : m.a[p->results[i]];
        ok = ok && got == (want[i] == '1');
        if (trace)
            putchar('0' + got);
    }

    for (int t = p->ticks; t-- > 0;) {
        moop_core_step_back(&m.core);
        ok = ok && memcmp(m.a, seen[t].a, sizeof m.a) == 0 &&
             memcmp(m.b, seen[t].b, sizeof m.b) == 0 &&
             m.core.a.head == seen[t].core.a.head &&
             m.core.b.head == seen[t].core.b.head;
    }
    if (trace)
        printf(ok ? "; undone\n" : "; WRONG\n");
    return ok;
}

static void test_programs(bool trace)
{
    for (size_t i = 0; i < NPROGRAMS; i++) {
        bool ok = true;
        for (int input = 0; input < 1 << PROGRAMS[i].inputs; input++)
            ok = run_program(&PROGRAMS[i], input, trace) && ok;
        char desc[64];
        snprintf(desc, sizeof desc, "tape program %s runs, and runs back",
                 PROGRAMS[i].name);
        if (!trace)
            check(ok, desc);
        else if (!ok)
            failures = 1;
    }
}

/* The point of SELF-MODIFY: the instruction loaded at column 9 is PASS,
 * and for x = 1 the program has made it CLEAR by the time it is met. */
static void test_self_modification(void)
{
    const Program *p = &PROGRAMS[NPROGRAMS - 1];
    Instruction met[2];
    for (int x = 0; x < 2; x++) {
        Machine m;
        load_program(&m, p, x, false);
        bool loaded_pass = !m.a[9 % A] && !m.b[column_b(9)];
        check(loaded_pass, "the instruction is loaded as PASS");
        for (int t = 0; t < 8; t++)
            moop_core_step(&m.core);
        met[x] = next_instruction(&m.core);
        check(bit(&m.core), "the bit arrives set");
    }
    check(met[0] == PASS && met[1] == CLEAR,
          "a program rewrites an instruction before reaching it");
}

/* --- every configuration of the 8x13 core ---------------------------- */

/* Each tick is a bijection, and 8 and 13 are coprime, so running every
 * tape through one epoch visits every configuration (tapes and heads)
 * exactly once: 2^21 x 104. */
static void exhaust_table(void)
{
    static Machine m;
    unsigned long configurations = 0, unlawful = 0, lost = 0;
    unsigned long met[3] = {0};
    for (unsigned state = 0; state < STATES; state++) {
        load(&m, state);
        for (int t = 0; t < EPOCH; t++) {
            met[next_instruction(&m.core)]++;
            unlawful += !lawful_tick(&m.core);
            configurations++;
        }
        for (int t = 0; t < EPOCH; t++)
            moop_core_step_back(&m.core);
        lost += pack(&m.core) != state ||
                m.core.a.head != 0 || m.core.b.head != 0;
    }
    printf("%lu configurations: PASS %lu, NOT %lu, CLEAR %lu\n",
           configurations, met[PASS], met[NOT], met[CLEAR]);
    check(configurations == 218103808 && unlawful == 0,
          "the instruction table holds in every configuration");
    check(lost == 0, "every epoch runs back to its start");
}

/* From a fresh epoch run `ticks`, then compare the tapes after one more
 * step and a prune, taken in either order. */
static unsigned long order_matters(int ticks)
{
    static Machine first, second;
    unsigned long differ = 0;
    for (unsigned state = 0; state < STATES; state++) {
        load(&first, state);
        load(&second, state);
        for (int t = 0; t < ticks; t++) {
            moop_core_step(&first.core);
            moop_core_step(&second.core);
        }
        moop_core_step(&first.core);
        moop_core_prune(&first.core);
        moop_core_prune(&second.core);
        moop_core_step(&second.core);
        differ += pack(&first.core) != pack(&second.core);
    }
    return differ;
}

typedef struct {
    unsigned long word[4];
} Answers;

static int by_answers(const void *x, const void *y)
{
    return memcmp(x, y, sizeof(Answers));
}

/* How many tapes, heads at 0, are told apart by this many MAYBEs. */
static unsigned long told_apart(int draws)
{
    Answers *all = calloc(STATES, sizeof *all);
    static Machine m;
    if (all == NULL)
        return 0;
    for (unsigned state = 0; state < STATES; state++) {
        load(&m, state);
        for (int i = 0; i < draws; i++)
            all[state].word[i / 64] |=
                (unsigned long)moop_maybe(&m.core) << (i % 64);
    }
    qsort(all, STATES, sizeof *all, by_answers);
    unsigned long distinct = 1;
    for (unsigned i = 1; i < STATES; i++)
        distinct += by_answers(&all[i - 1], &all[i]) != 0;
    free(all);
    return distinct;
}

static void exhaust_order_and_sight(void)
{
    unsigned long one = order_matters(1), epoch = order_matters(EPOCH);
    printf("step and prune: order matters for %lu tapes after 1 tick, "
           "%lu after an epoch\n", one, epoch);
    check(one == 491520 && epoch == 68, "step and prune do not commute");

    unsigned long few = told_apart(12), many = told_apart(208);
    printf("maybe: 12 answers tell apart %lu tapes, 208 tell apart %lu\n",
           few, many);
    check(few == 1296 && many == 2088953,
          "maybe shows less than the whole state");
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--trace") == 0) {
        test_programs(true);
    } else if (argc == 2 && strcmp(argv[1], "--exhaustive") == 0) {
        exhaust_table();
        exhaust_order_and_sight();
    } else {
        test_table_on_small_loops();
        test_programs(false);
        test_self_modification();
    }
    return failures;
}
