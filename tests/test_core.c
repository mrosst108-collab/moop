#define _POSIX_C_SOURCE 200809L
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "actor.h"
#include "encode.h"
#include "eval.h"
#include "gates.h"
#include "proto.h"
#include "lexer.h"
#include "logic.h"
#include "parser.h"
#include "ram.h"
#include "tapeloop.h"

static int failures;

static void check(bool ok, const char *desc)
{
    printf("%s - %s\n", ok ? "ok  " : "FAIL", desc);
    if (!ok)
        failures = 1;
}

static void test_ccnot_truth_table(void)
{
    /* target flips iff both controls are set */
    for (int c1 = 0; c1 <= 1; c1++)
        for (int c2 = 0; c2 <= 1; c2++)
            for (int t = 0; t <= 1; t++) {
                bool k1 = c1, k2 = c2, target = t;
                bool fired = moop_ccnot(&k1, &k2, &target);
                bool expected = t ^ (c1 && c2);
                check(fired && target == expected, "ccnot truth table entry");
                fired = moop_ccnot(&k1, &k2, &target);
                check(fired && target == t, "ccnot is self-inverse");
            }
}

static void test_counter_rotation(void)
{
    bool a[5] = {0}, b[3] = {0}, ma[5], mb[3];
    MoopCore core;
    moop_core_init(&core, a, ma, 5, b, mb, 3);
    moop_core_step(&core);
    check(core.a.head == 1, "loop A rotates forward");
    check(core.b.head == 2, "loop B rotates backward");
}

static void test_gate_computes(void)
{
    /* both heads on 1-cells: the gate must flip the next cell of BOTH
     * loops — no loop is a read-only program tape (homoiconicity) */
    bool a[4] = {1, 0, 1, 0}, b[3] = {1, 1, 0}, ma[4], mb[3];
    MoopCore core;
    moop_core_init(&core, a, ma, 4, b, mb, 3);
    moop_core_step(&core);
    check(a[1] == 1, "firing flips loop A's next cell");
    check(b[2] == 1, "firing flips loop B's next cell too (code rewrites code)");
    check(ma[0] && mb[0] && ma[1] && mb[2],
          "a firing marks controls and both targets causal");
    check(!ma[2] && !mb[1], "bystander cells stay causally unmarked");
}

static void test_reversibility(void)
{
    /* coprime lengths so every cell alignment occurs before repeating */
    bool a[5]  = {1, 0, 1, 1, 0};
    bool b[7]  = {0, 1, 1, 0, 1, 0, 1};
    bool ma[5], mb[7];
    bool a0[5], b0[7];
    memcpy(a0, a, sizeof a);
    memcpy(b0, b, sizeof b);

    MoopCore core;
    moop_core_init(&core, a, ma, 5, b, mb, 7);

    enum { TICKS = 35 }; /* one full lcm(5,7) alignment cycle */
    for (int i = 0; i < TICKS; i++)
        moop_core_step(&core);
    check(memcmp(a0, a, sizeof a) != 0, "stepping transforms loop A");
    check(memcmp(b0, b, sizeof b) != 0, "stepping transforms loop B");

    for (int i = 0; i < TICKS; i++)
        moop_core_step_back(&core);
    check(memcmp(a0, a, sizeof a) == 0 &&
          memcmp(b0, b, sizeof b) == 0 &&
          core.a.head == 0 && core.b.head == 0,
          "step_back exactly inverts step over a full cycle");
}

static void test_reversible_gates(void)
{
    bool x = true, y = false;

    moop_not(&x);
    check(x == false, "not flips");
    moop_not(&x);
    check(x == true, "not is self-inverse");

    const bool on = true, off = false;
    check(moop_cnot(&on, &y) && y == true,
          "cnot flips target when control set");
    check(moop_cnot(&off, &y) && y == true,
          "cnot leaves target when control clear");
    check(moop_cnot(&on, &y) && y == false, "cnot is self-inverse");

    x = true; y = false;
    moop_swap(&x, &y);
    check(x == false && y == true, "swap exchanges");
    moop_swap(&x, &y);
    check(x == true && y == false, "swap is self-inverse");
}

static void test_gates_refuse_aliases(void)
{
    /* x ^= x would erase x: the gate must refuse and leave x alone */
    for (int v = 0; v <= 1; v++) {
        const bool on = true;
        bool x = v;
        check(!moop_cnot(&x, &x) && x == v,
              "cnot refuses an aliased target, unchanged");
        x = v;
        check(!moop_ccnot(&x, &on, &x) && x == v,
              "ccnot refuses target = first control, unchanged");
        x = v;
        check(!moop_ccnot(&on, &x, &x) && x == v,
              "ccnot refuses target = second control, unchanged");
        x = v;
        bool t = false;
        check(moop_ccnot(&x, &x, &t) && t == v,
              "ccnot allows its controls to share a cell");
    }
}

static void test_irreversible_logic(void)
{
    check(moop_and(1, 1) && !moop_and(1, 0), "and");
    check(moop_or(0, 1) && !moop_or(0, 0), "or");
    check(moop_nand(1, 0) && !moop_nand(1, 1), "nand");
    check(moop_nor(0, 0) && !moop_nor(0, 1), "nor");
    check(moop_xor(1, 0) && !moop_xor(1, 1), "xor");
}

static void test_maybe(void)
{
    bool a[5] = {1, 0, 1, 1, 0}, b[7] = {0, 1, 1, 0, 1, 0, 1};
    bool ma[5], mb[7], ma2[5], mb2[7];
    bool a2[5], b2[7];
    memcpy(a2, a, sizeof a);
    memcpy(b2, b, sizeof b);

    enum { DRAWS = 12 };
    bool first[DRAWS], second[DRAWS];
    MoopCore core, core2;

    moop_core_init(&core, a, ma, 5, b, mb, 7);
    for (int i = 0; i < DRAWS; i++)
        first[i] = moop_maybe(&core);

    moop_core_init(&core2, a2, ma2, 5, b2, mb2, 7);
    for (int i = 0; i < DRAWS; i++)
        second[i] = moop_maybe(&core2);
    check(memcmp(first, second, sizeof first) == 0,
          "maybe is deterministic for identical tapes");

    for (int i = 0; i < DRAWS; i++)
        moop_core_step_back(&core);
    check(a[0] == 1 && a[1] == 0 && a[2] == 1 && a[3] == 1 && a[4] == 0 &&
          core.a.head == 0 && core.b.head == 0,
          "maybe's effect on system memory is fully reversible");
}

/* A failed assertion aborts, so each misuse runs in a child process. */
static bool aborts(void (*misuse)(void))
{
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0)
        return false;
    if (pid == 0) {
        close(STDERR_FILENO);
        misuse();
        _exit(0);
    }
    int status;
    return waitpid(pid, &status, 0) == pid
        && WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
}

static void init_core(size_t len_a, size_t len_b, bool prune_then_back)
{
    bool a[8] = {0}, ma[8] = {0}, b[8] = {0}, mb[8] = {0};
    MoopCore core;
    moop_core_init(&core, a, ma, len_a, b, mb, len_b);
    if (prune_then_back) {
        moop_core_step(&core);
        moop_core_prune(&core);
        moop_core_step_back(&core);
    }
}

static void shared_factor(void) { init_core(4, 6, false); }
static void coprime(void) { init_core(5, 6, false); }
static void back_past_prune(void) { init_core(5, 6, true); }

static void test_admissibility(void)
{
    check(!aborts(coprime), "coprime loop lengths are accepted");
    check(aborts(shared_factor), "loop lengths with a shared factor are refused");
    check(aborts(back_past_prune), "stepping back past a prune is refused");
}

static void test_causal_pruning(void)
{
    /* one firing, then prune: the causal web survives, inert bits go */
    bool a[4] = {1, 0, 1, 0}, b[3] = {1, 0, 0}, ma[4], mb[3];
    MoopCore core;
    moop_core_init(&core, a, ma, 4, b, mb, 3);
    moop_core_step(&core); /* fires: controls a[0], b[0]; targets a[1], b[2] */
    size_t discarded = moop_core_prune(&core);
    check(a[0] == 1 && a[1] == 1 && b[0] == 1 && b[2] == 1,
          "pruning preserves the causal web");
    check(a[2] == 0, "pruning zeroes causally inert cells");
    check(discarded == 1, "prune reports discarded set bits");
    check(core.ticks == 0 && !ma[0] && !mb[0],
          "prune starts a fresh causal epoch");
}

static void test_auto_prune_epoch(void)
{
    /* all-zero B: the gate never fires, so after one full alignment
     * cycle nothing on A is causally connected to anything — the whole
     * tape is prunable and the machine returns to a blank rotor */
    bool a[5] = {1, 1, 0, 1, 0}, b[7] = {0}, ma[5], mb[7];
    MoopCore core;
    moop_core_init(&core, a, ma, 5, b, mb, 7);
    check(moop_core_epoch(&core) == 35, "epoch is lcm(len_a, len_b)");
    size_t discarded = moop_core_run(&core, 35);
    check(discarded == 3, "run auto-prunes at the epoch boundary");
    bool blank = true;
    for (int i = 0; i < 5; i++)
        blank = blank && !a[i];
    check(blank, "causally disconnected information is fully pruned");
}

static void test_epoch_overshoot(void)
{
    /* maybe steps without pruning, so a core can pass its boundary */
    bool a[3] = {1, 0, 1}, b[4] = {0, 0, 0, 1}, ma[3], mb[4];
    MoopCore core;
    moop_core_init(&core, a, ma, 3, b, mb, 4);
    for (int i = 0; i < 13; i++) /* the epoch is 12 */
        moop_maybe(&core);
    check(core.ticks == 13, "single steps never prune");
    moop_core_run(&core, 1);
    check(core.ticks == 0, "run prunes a core that overshot its boundary");
    moop_core_run(&core, 1000);
    check(core.ticks == 1000 % 12, "and still handles every later boundary");

    /* several boundaries late: one prune, equal to one made by hand */
    bool la[2] = {1, 0}, lb[3] = {1, 0, 0}, mla[2], mlb[3];
    bool ha[2] = {1, 0}, hb[3] = {1, 0, 0}, mha[2], mhb[3];
    MoopCore late, hand;
    moop_core_init(&late, la, mla, 2, lb, mlb, 3);
    moop_core_init(&hand, ha, mha, 2, hb, mhb, 3);
    for (int i = 0; i < 20; i++) /* the epoch is 6 */
        moop_core_step(&late);
    moop_core_run(&late, 1);
    for (int i = 0; i < 21; i++)
        moop_core_step(&hand);
    moop_core_prune(&hand);
    check(late.ticks == 0 && memcmp(la, ha, sizeof la) == 0 &&
          memcmp(lb, hb, sizeof lb) == 0 &&
          (la[0] || la[1] || lb[0] || lb[1] || lb[2]),
          "one prune pays for every boundary crossed; live cells survive");
}

static void test_prune_is_a_quotient(void)
{
    /* every state of 3x4 loops, spans up to two epochs: the pruned state
     * is the one the start would reach with its inert cells zeroed */
    enum { NA = 3, NB = 4, N = NA + NB };
    bool same = true, lossy = false;
    for (unsigned s = 0; s < 1u << N; s++)
        for (int span = 1; span <= 24; span++) {
            bool c[N], m[N], z[N], mz[N];
            for (int i = 0; i < N; i++)
                c[i] = s >> i & 1;
            MoopCore core, zeroed;
            moop_core_init(&core, c, m, NA, c + NA, m + NA, NB);
            for (int i = 0; i < span; i++)
                moop_core_step(&core);
            for (int i = 0; i < N; i++)
                z[i] = (s >> i & 1) && m[i];
            lossy = moop_core_prune(&core) > 0 || lossy;
            moop_core_init(&zeroed, z, mz, NA, z + NA, mz + NA, NB);
            for (int i = 0; i < span; i++)
                moop_core_step(&zeroed);
            same = same && memcmp(c, z, sizeof c) == 0;
        }
    check(lossy, "pruning really discards information");
    check(same, "a prune merges the start with its inert cells zeroed");
}

static void test_ram(void)
{
    uint8_t bytes[16] = {0};
    MoopRam ram;
    moop_ram_init(&ram, bytes, sizeof bytes);
    moop_ram_write(&ram, 3, 0xAB);
    check(moop_ram_read(&ram, 3) == 0xAB, "ram write/read round-trip");
    moop_ram_write(&ram, 3, 0xCD);
    check(moop_ram_read(&ram, 3) == 0xCD, "ram overwrites (forgets) freely");
}

static bool msg_maybe(MoopActor *self)
{
    return moop_maybe(&self->core);
}

static bool msg_ping(MoopActor *self)
{
    (void)self;
    return true;
}

static void test_actor(void)
{
    bool a[5] = {1, 0, 1, 1, 0}, b[7] = {0, 1, 1, 0, 1, 0, 1};
    bool a0[5], b0[7], ma[5], mb[7];
    memcpy(a0, a, sizeof a);
    memcpy(b0, b, sizeof b);

    MoopMessage table[4];
    MoopActor actor;
    moop_actor_init(&actor, a, ma, 5, b, mb, 7, table, 4);

    bool reply = false;
    check(!moop_actor_send(&actor, "ping", &reply),
          "an unhosted message is a miss");
    check(moop_actor_host(&actor, "ping", msg_ping) &&
          moop_actor_send(&actor, "ping", &reply) && reply,
          "a hosted message answers");

    check(!moop_actor_send(&actor, "parent", &reply),
          "lookup never delegates: actors are non-hereditary");

    /* the body inherits reversibility from the substrate: undo the
     * reversible effects of every observation and the actor's entire
     * state is back — replies were the only irreversible product */
    moop_actor_host(&actor, "maybe", msg_maybe);
    enum { DRAWS = 9 };
    for (int i = 0; i < DRAWS; i++)
        moop_actor_send(&actor, "maybe", &reply);
    for (int i = 0; i < DRAWS; i++)
        moop_core_step_back(&actor.core);
    check(memcmp(a0, a, sizeof a) == 0 && memcmp(b0, b, sizeof b) == 0 &&
          actor.core.a.head == 0 && actor.core.b.head == 0,
          "actor bodies inherit reversibility from the substrate");
}

static void test_encoding(void)
{
    bool a[8] = {0}, b[13] = {0}, ma[8], mb[13];
    MoopCore core;
    moop_core_init(&core, a, ma, 8, b, mb, 13);

    check(moop_encode_max(&core) == 255, "an 8-cell loop carries 0..255");
    moop_encode_xor(&core, 5);
    check(moop_decode(&core) == 5, "decode reads back what encode wrote");
    check(a[0] && !a[1] && a[2], "bit i of the value is cell i of loop A");
    check(ma[0] && ma[2] && !ma[1],
          "deliberate deposits are causally marked (pruning spares them)");
    moop_encode_xor(&core, 5);
    check(moop_decode(&core) == 0, "encoding is self-inverse");

    /* `mirrors 0` is the identity idiom: it must change no cell and no
     * mark, so that answering with the receiver leaves the body as it was */
    bool ca[8], cm[8], cb[13], cmb[13];
    size_t head_a = core.a.head, head_b = core.b.head;
    memcpy(ca, a, sizeof a); memcpy(cm, ma, sizeof ma);
    memcpy(cb, b, sizeof b); memcpy(cmb, mb, sizeof mb);
    moop_encode_xor(&core, 0);
    check(memcmp(ca, a, sizeof a) == 0 && memcmp(cm, ma, sizeof ma) == 0 &&
          memcmp(cb, b, sizeof b) == 0 && memcmp(cmb, mb, sizeof mb) == 0 &&
          core.a.head == head_a && core.b.head == head_b,
          "depositing 0 changes no cell, no mark and no head");

    bool xa[8] = {0}, xb[13] = {0}, mxa[8], mxb[13];
    MoopCore other;
    moop_core_init(&other, xa, mxa, 8, xb, mxb, 13);
    moop_encode_xor(&core, 9);
    moop_encode_xor(&other, 3);
    moop_exchange(&core, &other);
    check(moop_decode(&core) == 3 && moop_decode(&other) == 9,
          "exchange moves values both ways");
    moop_exchange(&core, &other);
    check(moop_decode(&core) == 9 && moop_decode(&other) == 3,
          "exchange is self-inverse");
}

static bool msg_observe(MoopProto *self)
{
    /* answers from the receiver's own body: proves self stays the
     * receiver even when the handler is found on an ancestor */
    return self->core.a.cells[0];
}

static void test_proto_generation(void)
{
    bool aa[5] = {1, 0, 1, 1, 0}, ab[7] = {0, 1, 1, 0, 1, 0, 1};
    bool maa[5], mab[7];
    MoopMessage atable[2];
    MoopActor actor;
    moop_actor_init(&actor, aa, maa, 5, ab, mab, 7, atable, 2);

    bool sa[4], sb[5], msa[4], msb[5];
    bool ua[4], ub[5], mua[4], mub[5];
    bool pa[4], pb[5], mpa[4], mpb[5];
    MoopProtoMessage stable[2], utable[2], ptable[2];
    MoopProto sysroot, uroot, proto;

    /* actor -> system root -> user root -> proto */
    moop_actor_generate_root(&actor, &sysroot, sa, msa, 4, sb, msb, 5,
                             stable, 2);
    moop_proto_generate(&sysroot, &uroot, ua, mua, 4, ub, mub, 5,
                        utable, 2);
    moop_proto_generate(&uroot, &proto, pa, mpa, 4, pb, mpb, 5,
                        ptable, 2);

    check(sysroot.facing == MOOP_FACING_SYSTEM && sysroot.parent == NULL,
          "the actor generates the system-facing root");
    check(uroot.facing == MOOP_FACING_USER && uroot.parent == NULL,
          "the system root generates user-facing roots with no parent");
    check(proto.facing == MOOP_FACING_USER && proto.parent == &uroot,
          "user-facing protos generate hereditary children");

    /* delegation is hereditary among user protos, self = receiver */
    bool reply = false;
    moop_proto_host(&uroot, "observe", msg_observe);
    check(moop_proto_send(&proto, "observe", &reply) && reply == pa[0],
          "lookup delegates to the parent; self stays the receiver");

    /* ...but never crosses the layer boundary */
    moop_proto_host(&sysroot, "system", msg_observe);
    check(!moop_proto_send(&uroot, "system", &reply),
          "delegation never crosses into the system-facing root");

    /* every generated body inherits reversibility from the substrate */
    bool pa0[4], pb0[5];
    memcpy(pa0, pa, sizeof pa0);
    memcpy(pb0, pb, sizeof pb0);
    for (int i = 0; i < 11; i++)
        moop_core_step(&proto.core);
    for (int i = 0; i < 11; i++)
        moop_core_step_back(&proto.core);
    check(memcmp(pa0, pa, sizeof pa0) == 0 &&
          memcmp(pb0, pb, sizeof pb0) == 0,
          "generated protos inherit reversibility");

    /* generation itself is reversible for the generator: undo the
     * seeding draws and the actor is back before the birth */
    for (int i = 0; i < 4 + 5; i++)
        moop_core_step_back(&actor.core); /* undo sysroot's 9 seed draws */
    bool aa0[5] = {1, 0, 1, 1, 0}, ab0[7] = {0, 1, 1, 0, 1, 0, 1};
    check(memcmp(aa, aa0, sizeof aa0) == 0 &&
          memcmp(ab, ab0, sizeof ab0) == 0 &&
          actor.core.a.head == 0 && actor.core.b.head == 0,
          "generating costs the generator nothing irreversible");
}

/* Wiring 1, pinned. tests/tape_vectors.txt is a trace of the tape that a
 * second implementation (Selvage's CcnotTape, see docs/model.md) must
 * reproduce byte for byte, so it is written in that implementation's
 * output format. A deliberate wiring change regenerates it: the trace
 * this run produced is left in build/tape_vectors.txt on a mismatch. */
static char trace[8192];
static size_t trace_len;

static void trace_line(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(trace + trace_len, sizeof trace - trace_len, fmt, ap);
    va_end(ap);
    if (n > 0)
        trace_len += (size_t)n;
    if (trace_len >= sizeof trace)
        trace_len = sizeof trace - 1;
}

static void trace_tape(const MoopCore *core)
{
    trace_line("CcnotTape([");
    for (size_t k = 0; k < core->a.len; k++)
        trace_line("%s%d", k ? ", " : "", core->a.cells[k]);
    trace_line("], [");
    for (size_t k = 0; k < core->b.len; k++)
        trace_line("%s%d", k ? ", " : "", core->b.cells[k]);
    trace_line("], %zu, %zu)\n", core->a.head, core->b.head);
}

static void test_wiring_1_trace(void)
{
    /* 8- and 13-cell tapes, the interpreter's body size */
    bool a[8], b[13], ma[8], mb[13];
    for (int k = 0; k < 8; k++)
        a[k] = (k * k + 1) % 2;
    for (int k = 0; k < 13; k++)
        b[k] = ((k * 5) / 3 + 1) % 2;
    bool a0[8], b0[13];
    memcpy(a0, a, sizeof a0);
    memcpy(b0, b, sizeof b0);

    MoopProto parent = { .parent = NULL, .facing = MOOP_FACING_USER };
    moop_core_init(&parent.core, a, ma, 8, b, mb, 13);
    trace_len = 0;
    trace_tape(&parent.core);

    /* 40 draws */
    for (int k = 0; k < 40; k++)
        trace_line("%d\n", moop_maybe(&parent.core));
    trace_tape(&parent.core);

    /* a birth, through the real generation path */
    bool ca[8], cb[13], mca[8], mcb[13];
    MoopProtoMessage table[1];
    MoopProto child;
    size_t a_head = parent.core.a.head, b_head = parent.core.b.head;
    memcpy(a0, a, sizeof a0);
    memcpy(b0, b, sizeof b0);
    moop_proto_generate(&parent, &child, ca, mca, 8, cb, mcb, 13, table, 1);
    trace_tape(&parent.core);
    trace_tape(&child.core);

    /* 20 draws from the child */
    for (int k = 0; k < 20; k++)
        trace_line("%d\n", moop_maybe(&child.core));
    trace_tape(&child.core);

    /* the birth undone: the parent steps back one tick per seeded cell */
    for (int k = 0; k < 8 + 13; k++)
        moop_core_step_back(&parent.core);
    trace_tape(&parent.core);
    check(memcmp(a, a0, sizeof a0) == 0 && memcmp(b, b0, sizeof b0) == 0 &&
          parent.core.a.head == a_head && parent.core.b.head == b_head,
          "wiring 1: undoing a birth restores the parent");

    static char expected[sizeof trace];
    FILE *f = fopen("tests/tape_vectors.txt", "rb");
    if (f == NULL) {
        check(false, "wiring 1: tests/tape_vectors.txt opens "
                     "(run from the repository root)");
        return;
    }
    size_t n = fread(expected, 1, sizeof expected, f);
    fclose(f);
    bool same = n == trace_len && memcmp(expected, trace, n) == 0;
    check(same, "wiring 1: the tape reproduces tests/tape_vectors.txt "
                "(the trace a second implementation must match)");
    if (!same) {
        FILE *out = fopen("build/tape_vectors.txt", "wb");
        if (out != NULL) {
            fwrite(trace, 1, trace_len, out);
            fclose(out);
            printf("     this run's trace is in build/tape_vectors.txt\n");
        }
    }
}

static bool say(const char *line, MoopValue *out)
{
    MoopAst ast;
    char err[MOOP_ERR_MAX];
    bool quiet;
    return moop_parse(line, &ast, err, sizeof err) &&
           moop_eval(&ast, out, &quiet, err, sizeof err);
}

static void test_reclaiming(void)
{
    MoopValue v, before;
    moop_eval_init();
    bool ok = say("elder is a world", &v) &&
              say("elder ask tale is 7", &v) &&
              say("heir is an elder", &v) &&
              say("heir ask value", &before) &&
              say("elder is 0", &v); /* now reached only through heir */
    size_t most = 0;
    for (int i = 0; i < 5000; i++) {
        ok = ok && say("passing is a world", &v) &&
             say("passing ask tale is 8", &v);
        if (moop_eval_bodies() > most)
            most = moop_eval_bodies();
    }
    check(ok && most < 200, "bodies no name leads to are freed");
    check(say("heir ask value", &v) && moop_value_equal(v, before) &&
          say("heir ask tale", &v) &&
          moop_value_equal(v, (MoopValue){ .kind = MOOP_VAL_NUMBER,
                                           .number = moop_number_whole(7) }),
          "a named body keeps its state, its ancestors and their teachings");
    /* a reused address must not inherit a freed body's teachings */
    bool haunted = false;
    for (int i = 0; i < 500; i++)
        haunted = haunted || !say("fresh is a world", &v) ||
                  say("fresh ask tale", &v);
    check(!haunted, "a new body never answers for a freed one");
}

/* --- a statement that fails leaves every body as it found it --------- */

/* *at is the body line that failed, or n. Every line must parse: a block
 * that never ran would look like one that was undone. */
static bool say_block(const char *head, const char *const *lines, size_t n,
                      size_t *at)
{
    MoopAst h, line;
    MoopAst *bodies[16];
    char err[MOOP_ERR_MAX];
    bool parsed = moop_parse(head, &h, err, sizeof err);
    for (size_t i = 0; parsed && i < n; i++)
        parsed = moop_parse(lines[i], &line, err, sizeof err) &&
                 (bodies[i] = moop_ast_clone(&line)) != NULL;
    check(parsed, "the block's lines parse");
    return parsed && moop_eval_block(&h, bodies, n, at, err, sizeof err);
}

/* Everything about an interpreter body: cells, marks, heads, ticks. */
typedef struct {
    bool ca[8], ma[8], cb[13], mb[13];
    size_t ha, hb, ticks;
} Snapshot;

static Snapshot snap(const MoopCore *c)
{
    Snapshot s = { .ha = c->a.head, .hb = c->b.head, .ticks = c->ticks };
    memcpy(s.ca, c->a.cells, sizeof s.ca);
    memcpy(s.ma, c->a.marks, sizeof s.ma);
    memcpy(s.cb, c->b.cells, sizeof s.cb);
    memcpy(s.mb, c->b.marks, sizeof s.mb);
    return s;
}

static bool unmoved(const MoopCore *c, Snapshot s)
{
    return memcmp(s.ca, c->a.cells, sizeof s.ca) == 0 &&
           memcmp(s.ma, c->a.marks, sizeof s.ma) == 0 &&
           memcmp(s.cb, c->b.cells, sizeof s.cb) == 0 &&
           memcmp(s.mb, c->b.marks, sizeof s.mb) == 0 &&
           s.ha == c->a.head && s.hb == c->b.head && s.ticks == c->ticks;
}

static void test_failed_statements(void)
{
    MoopValue v, tin_v, box_v, world_v;
    moop_eval_init();
    if (!say("tin is a world", &tin_v) || !say("box is a world", &box_v) ||
        !say("world", &world_v)) {
        check(false, "the fixtures are born");
        return;
    }
    MoopCore *tin = &tin_v.proto->core, *box = &box_v.proto->core;
    MoopCore *world = &world_v.proto->core;
    Snapshot t = snap(tin), b = snap(box), w = snap(world);

    check(!say("tin ask maybe ask bogus", &v) && unmoved(tin, t),
          "a failed send undoes the draw before it");
    check(!say("5 mirrors tin ask bogus", &v) && unmoved(tin, t),
          "a failed send undoes a deposit");
    check(!say("tin mirrors box ask bogus", &v) && unmoved(tin, t) &&
              unmoved(box, b),
          "a failed send undoes an exchange on both bodies");
    check(!say("5 mirrors tin mirrors box mirrors 9 ask bogus", &v) &&
              unmoved(tin, t) && unmoved(box, b),
          "several effects are undone in reverse order");

    size_t held = moop_eval_bodies();
    check(!say("a world ask bogus", &v) && unmoved(world, w),
          "a failed statement undoes a birth: the parent is unmoved");
    check(moop_eval_bodies() == held, "and the child is freed");
    check(!say("true and a world", &v) && unmoved(world, w) &&
              moop_eval_bodies() == held,
          "a refused message undoes its argument's birth");

    static const char *const mixed[] = {
        "tin ask maybe", "5 mirrors tin", "a tin", "tin ask maybe",
        "tin mirrors box", "box ask maybe", "a box", "tin ask bogus",
    };
    size_t at = 0;
    check(!say_block("thing is", mixed, 8, &at) && at == 7 && unmoved(tin, t) &&
              unmoved(box, b) && moop_eval_bodies() == held,
          "a block that fails is undone whole");
    check(!say("thing", &v), "and binds no name");

    /* taught bodies: 16 rolls of 16 draws and a birth, then a failure;
     * 256 draws also cross two 104-tick epochs */
    static const char *const roll[] = {
        "ask maybe", "ask maybe", "ask maybe", "ask maybe",
        "ask maybe", "ask maybe", "ask maybe", "ask maybe",
        "ask maybe", "ask maybe", "ask maybe", "ask maybe",
        "ask maybe", "ask maybe", "ask maybe", "ask maybe",
    };
    static const char *const rolls[] = {
        "ask roll", "ask roll", "ask roll", "ask roll", "a box",
        "ask roll", "ask roll", "ask roll", "ask roll", "a box",
        "ask roll", "ask roll", "ask roll", "ask roll", "mirrors box",
        "ask bogus",
    };
    check(say_block("world ask roll is", roll, 16, NULL) &&
              say_block("world ask rolls is", rolls, 16, NULL),
          "nested messages are taught");
    check(!say("tin ask rolls", &v) && unmoved(tin, t) && unmoved(box, b) &&
              moop_eval_bodies() == held,
          "a failure inside nested messages is undone whole");

    check(say("tin ask maybe", &v) && tin->ticks == t.ticks + 1,
          "a statement that succeeds keeps what it did");
    Snapshot kept = snap(tin);
    check(!say("bogus", &v) && unmoved(tin, kept),
          "and a later failure undoes only its own");
}

static void test_sessions_never_prune(void)
{
    /* the same body stepped by hand, never pruned, over three epochs */
    MoopValue v, pup;
    moop_eval_init();
    if (!say("pup is a world", &pup)) {
        check(false, "the fixture is born");
        return;
    }
    MoopCore *core = &pup.proto->core, twin;
    Snapshot s = snap(core);
    bool ma[8], mb[13];
    moop_core_init(&twin, s.ca, ma, 8, s.cb, mb, 13);
    bool ok = true;
    for (int i = 0; i < 312; i++) {
        ok = ok && say("pup ask maybe", &v);
        moop_core_step(&twin);
    }
    check(ok && core->ticks == 312 && unmoved(core, snap(&twin)),
          "no body is pruned during a session");
}

static void test_lexer(void)
{
    MoopLexer lx;
    moop_lexer_init(&lx, "reply is greeting -> alice <- bob <-> carol 42");
    static const MoopTokKind expect[] = {
        MOOP_TOK_WORD, MOOP_TOK_IS, MOOP_TOK_WORD, MOOP_TOK_SEND,
        MOOP_TOK_WORD, MOOP_TOK_INHERIT, MOOP_TOK_WORD, MOOP_TOK_BIJECT,
        MOOP_TOK_WORD, MOOP_TOK_NUMBER, MOOP_TOK_END,
    };
    bool ok = true;
    for (size_t i = 0; i < sizeof expect / sizeof expect[0]; i++) {
        MoopToken t = moop_lexer_next(&lx);
        ok = ok && t.kind == expect[i];
    }
    check(ok, "lexer tokenizes all four operators, words and numbers");

    moop_lexer_init(&lx, "island isnt");
    MoopToken t = moop_lexer_next(&lx);
    check(t.kind == MOOP_TOK_WORD && t.len == 6,
          "'is' prefix does not hijack longer words");
    t = moop_lexer_next(&lx);
    check(t.kind == MOOP_TOK_WORD && t.len == 4, "isnt is a word");

    moop_lexer_init(&lx, "a <-> b");
    moop_lexer_next(&lx);
    t = moop_lexer_next(&lx);
    check(t.kind == MOOP_TOK_BIJECT && t.len == 3,
          "<-> lexes as one bijective token, not <- then >");

    moop_lexer_init(&lx, "a @ b");
    moop_lexer_next(&lx);
    t = moop_lexer_next(&lx);
    check(t.kind == MOOP_TOK_ERROR && t.start[0] == '@',
          "unexpected characters become error tokens");

    /* word spellings are the same tokens as the arrows */
    moop_lexer_init(&lx, "rex inherits dog mirrors box ask maybe");
    static const MoopTokKind words[] = {
        MOOP_TOK_WORD, MOOP_TOK_INHERIT, MOOP_TOK_WORD, MOOP_TOK_BIJECT,
        MOOP_TOK_WORD, MOOP_TOK_SEND, MOOP_TOK_WORD, MOOP_TOK_END,
    };
    bool same = true;
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++)
        same = same && moop_lexer_next(&lx).kind == words[i];
    check(same, "ask/inherits/mirrors lex as the arrow tokens");

    moop_lexer_init(&lx, "asked mirrorsmith");
    t = moop_lexer_next(&lx);
    check(t.kind == MOOP_TOK_WORD && t.len == 5,
          "reserved words do not hijack longer words");
}

static void test_parser(void)
{
    MoopAst ast;
    char err[MOOP_ERR_MAX];

    check(moop_parse("x is p -> q -> r", &ast, err, sizeof err),
          "a definition of a pipeline parses");
    const MoopNode *root = &ast.nodes[ast.root];
    bool shape = root->kind == MOOP_NODE_IS &&
                 ast.nodes[root->right].kind == MOOP_NODE_SEND &&
                 ast.nodes[ast.nodes[root->right].left].kind ==
                     MOOP_NODE_SEND;
    check(shape, "pipelines associate left");
    check(root->len == 1 && root->start[0] == 'x',
          "the definition carries its name");

    check(moop_parse("42", &ast, err, sizeof err) &&
              ast.nodes[ast.root].kind == MOOP_NODE_NUMBER,
          "a bare number parses");
    check(moop_parse("p <-> q", &ast, err, sizeof err) &&
              ast.nodes[ast.root].kind == MOOP_NODE_BIJECT,
          "a bijection parses");

    check(moop_parse("dog ask speak is ask maybe", &ast, err, sizeof err),
          "a message definition parses");
    root = &ast.nodes[ast.root];
    check(root->kind == MOOP_NODE_IS &&
              ast.nodes[root->left].kind == MOOP_NODE_SEND &&
              ast.nodes[root->right].kind == MOOP_NODE_SEND,
          "a message definition is designator + stored chain");

    check(moop_parse("ask maybe", &ast, err, sizeof err) &&
              ast.nodes[ast.root].kind == MOOP_NODE_SEND &&
              ast.nodes[ast.nodes[ast.root].left].kind ==
                  MOOP_NODE_RECEIVER,
          "a headless chain gets the receiver as its head");

    check(moop_parse("rex is a dog", &ast, err, sizeof err) &&
              ast.nodes[ast.root].kind == MOOP_NODE_IS &&
              ast.nodes[ast.nodes[ast.root].right].kind == MOOP_NODE_BIRTH,
          "the article parses as a birth");
    check(!moop_parse("a ask maybe", &ast, err, sizeof err),
          "the article must be followed by a name");

    /* messages that take something: a word in operator position */
    check(moop_parse("box add 5", &ast, err, sizeof err) &&
              ast.nodes[ast.root].kind == MOOP_NODE_TELL &&
              ast.nodes[ast.root].len == 3 &&
              ast.nodes[ast.nodes[ast.root].left].kind == MOOP_NODE_WORD &&
              ast.nodes[ast.nodes[ast.root].right].kind == MOOP_NODE_NUMBER,
          "a word in operator position is a message with one argument");
    check(moop_parse("box add 5 x 7", &ast, err, sizeof err) &&
              ast.nodes[ast.root].kind == MOOP_NODE_TELL &&
              ast.nodes[ast.root].start[0] == 'x' &&
              ast.nodes[ast.nodes[ast.root].left].kind == MOOP_NODE_TELL,
          "box add 5 x 7 is a pipeline, not two arguments");
    check(!moop_parse("box add 5 6", &ast, err, sizeof err) &&
              strstr(err, "would be a second") != NULL,
          "box add 5 6 is refused as a second argument");
    check(!moop_parse("box add 5 x", &ast, err, sizeof err) &&
              strstr(err, "would be a second") != NULL,
          "box add 5 x is refused as a second argument");
    check(!moop_parse("box add", &ast, err, sizeof err),
          "a message in operator position needs its argument");
    check(!moop_parse("box ask add 5", &ast, err, sizeof err) &&
              strstr(err, "ask sends a message that takes nothing") != NULL,
          "ask gives nothing: the form box ask add 5 is refused");
    check(!moop_parse("ask add n", &ast, err, sizeof err) &&
              strstr(err, "cannot give its own receiver") != NULL,
          "a body cannot give its own receiver something");
    check(moop_parse("box add n is mirrors n", &ast, err, sizeof err) &&
              ast.nodes[ast.root].kind == MOOP_NODE_IS &&
              ast.nodes[ast.nodes[ast.root].left].kind == MOOP_NODE_TELL &&
              ast.nodes[ast.nodes[ast.nodes[ast.root].left].right].kind ==
                  MOOP_NODE_WORD,
          "a teaching names what its message takes");
    check(!moop_parse("box add 5 is 3", &ast, err, sizeof err),
          "what a message takes is named by a word, not a value");
    /* value literals (Stage 2): read when the line is read */
    check(moop_parse("-9/5", &ast, err, sizeof err) &&
              ast.nodes[ast.root].kind == MOOP_NODE_NUMBER &&
              ast.nodes[ast.root].len == 4,
          "a signed fraction is one number literal");
    check(moop_parse("box add -5", &ast, err, sizeof err) &&
              ast.nodes[ast.nodes[ast.root].right].kind == MOOP_NODE_NUMBER,
          "a negative literal can be an argument");
    check(moop_parse("x ask y -> z", &ast, err, sizeof err),
          "a minus sign before > is still the arrow");
    check(!moop_parse("5/0", &ast, err, sizeof err) &&
              strstr(err, "denominator of 0") != NULL,
          "a literal that is not a number is refused when read");
    check(moop_parse("true", &ast, err, sizeof err) &&
              ast.nodes[ast.root].kind == MOOP_NODE_TRUTH &&
              moop_parse("false", &ast, err, sizeof err) &&
              ast.nodes[ast.root].kind == MOOP_NODE_TRUTH,
          "true and false are truth literals");
    check(!moop_parse("true is 5", &ast, err, sizeof err) &&
              strstr(err, "not a name") != NULL,
          "a truth literal cannot be bound");
    check(moop_parse("trueish is 5", &ast, err, sizeof err),
          "a word that begins like a truth literal is a name");

    check(moop_parse("x and y", &ast, err, sizeof err) &&
              ast.nodes[ast.root].kind == MOOP_NODE_TELL,
          "the logic words are messages, not reserved operators");
    check(moop_parse("and is 5", &ast, err, sizeof err) &&
              ast.nodes[ast.root].kind == MOOP_NODE_IS,
          "a logic word can still be a name");
    check(moop_parse("c inherits world", &ast, err, sizeof err) &&
              ast.nodes[ast.root].kind == MOOP_NODE_INHERIT,
          "reserved operator words are not messages");

    check(moop_parse("dog ask mood is", &ast, err, sizeof err) &&
              ast.nodes[ast.root].kind == MOOP_NODE_IS &&
              ast.nodes[ast.root].right == -1,
          "a trailing is announces an indented block");

    check(!moop_parse("5 is x", &ast, err, sizeof err),
          "only names and messages can be defined");
    check(!moop_parse("p <- q is 1", &ast, err, sizeof err),
          "inheritance is not a designator");
    check(!moop_parse("p -> -> q", &ast, err, sizeof err),
          "operators need operands");
    check(!moop_parse("p q", &ast, err, sizeof err),
          "adjacent terms need an operator");
}

int main(void)
{
    test_lexer();
    test_parser();
    test_ccnot_truth_table();
    test_reversible_gates();
    test_gates_refuse_aliases();
    test_counter_rotation();
    test_gate_computes();
    test_reversibility();
    test_admissibility();
    test_causal_pruning();
    test_auto_prune_epoch();
    test_epoch_overshoot();
    test_prune_is_a_quotient();
    test_irreversible_logic();
    test_maybe();
    test_ram();
    test_encoding();
    test_actor();
    test_proto_generation();
    test_wiring_1_trace();
    test_reclaiming();
    test_failed_statements();
    test_sessions_never_prune();
    return failures;
}
