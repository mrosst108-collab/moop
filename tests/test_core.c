#include <stdio.h>
#include <string.h>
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
        bool x = v, on = true;
        check(!moop_cnot(&x, &x) && x == v,
              "cnot refuses an aliased target, unchanged");
        check(!moop_ccnot(&x, &on, &x) && x == v,
              "ccnot refuses target = first control, unchanged");
        check(!moop_ccnot(&on, &x, &x) && x == v,
              "ccnot refuses target = second control, unchanged");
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
    for (int i = 0; i < 11; i++)
        moop_maybe(&core);
    moop_core_settle(&core);
    check(core.ticks == 11, "settle does nothing before the boundary");
    moop_maybe(&core);
    moop_maybe(&core); /* 13 draws, 12-tick epoch */
    moop_core_run(&core, 1);
    check(core.ticks == 0, "run prunes a core that overshot its boundary");
    moop_core_run(&core, 1000);
    check(core.ticks == 1000 % 12, "every later boundary is still handled");

    /* several boundaries late: exactly one prune, live cells survive */
    bool la[2] = {1, 0}, lb[3] = {1, 0, 0}, mla[2], mlb[3];
    moop_core_init(&core, la, mla, 2, lb, mlb, 3);
    for (int i = 0; i < 20; i++) /* epoch is 6 */
        moop_core_step(&core);
    bool live = false;
    for (int i = 0; i < 2; i++)
        live = live || (la[i] && mla[i]);
    for (int i = 0; i < 3; i++)
        live = live || (lb[i] && mlb[i]);
    moop_core_settle(&core);
    moop_core_settle(&core);
    bool survives = la[0] || la[1] || lb[0] || lb[1] || lb[2];
    check(live && survives && core.ticks == 0,
          "one prune pays for every crossed boundary");
}

static void test_back_past_epoch_start(void)
{
    bool a[3] = {1, 0, 1}, b[4] = {1, 0, 0, 1}, ma[3], mb[4];
    bool a0[3], b0[4];
    memcpy(a0, a, sizeof a);
    memcpy(b0, b, sizeof b);
    MoopCore core;
    moop_core_init(&core, a, ma, 3, b, mb, 4);
    moop_core_step_back(&core);
    check(core.ticks == -1, "stepping back from tick 0 does not wrap");
    check(moop_core_settle(&core) == 0 && core.ticks == -1,
          "a position before the epoch start is not a crossed boundary");
    moop_core_step(&core);
    check(core.ticks == 0 && memcmp(a, a0, sizeof a) == 0 &&
          memcmp(b, b0, sizeof b) == 0 &&
          core.a.head == 0 && core.b.head == 0,
          "back then forward is the identity");
}

static void test_back_across_prune(void)
{
    /* every state of 3x4 loops, every span up to two epochs: stepping
     * back over a prune gives the start with its inert cells zeroed, and
     * stepping forward again returns to the pruned state */
    enum { NA = 3, NB = 4, N = NA + NB };
    bool canonical = true, forward = true, lossy = false;
    for (unsigned s = 0; s < 1u << N; s++)
        for (int span = 1; span <= 24; span++) {
            bool c[N], m[N], web[N], pruned[N];
            for (int i = 0; i < N; i++)
                c[i] = s >> i & 1;
            MoopCore core;
            moop_core_init(&core, c, m, NA, c + NA, m + NA, NB);
            for (int i = 0; i < span; i++)
                moop_core_step(&core);
            memcpy(web, m, sizeof web);
            lossy = moop_core_prune(&core) > 0 || lossy;
            memcpy(pruned, c, sizeof pruned);
            for (int i = 0; i < span; i++)
                moop_core_step_back(&core);
            for (int i = 0; i < N; i++)
                canonical = canonical && c[i] == ((s >> i & 1) && web[i]);
            for (int i = 0; i < span; i++)
                moop_core_step(&core);
            forward = forward && memcmp(c, pruned, sizeof c) == 0;
        }
    check(lossy, "pruning really discards information");
    check(canonical, "back across a prune: the start minus its inert cells");
    check(forward, "forward again returns to the pruned state");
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
    char err[64];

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

/* --- evaluator: statements happen entirely or not at all ------------- */

static bool run_line(const char *line, MoopValue *out)
{
    MoopAst ast;
    char err[128];
    bool quiet;
    return moop_parse(line, &ast, err, sizeof err) &&
           moop_eval(&ast, out, &quiet, err, sizeof err);
}

static bool run_block(const char *head, const char *const *lines, size_t n)
{
    MoopAst h, body;
    MoopAst *bodies[16];
    char err[128];
    if (!moop_parse(head, &h, err, sizeof err))
        return false;
    for (size_t i = 0; i < n; i++) {
        if (!moop_parse(lines[i], &body, err, sizeof err) ||
            (bodies[i] = moop_ast_clone(&body)) == NULL)
            return false;
    }
    return moop_eval_block(&h, bodies, n, err, sizeof err);
}

static MoopCore *core_of(const char *name)
{
    MoopValue v;
    return run_line(name, &v) && v.kind == MOOP_VAL_PROTO ? &v.proto->core
                                                          : NULL;
}

/* Everything about an interpreter body: cells, marks, heads, position. */
typedef struct {
    bool ca[8], ma[8], cb[13], mb[13];
    size_t ha, hb;
    ptrdiff_t ticks;
} Snapshot;

static Snapshot snap(const MoopCore *c)
{
    Snapshot s;
    memcpy(s.ca, c->a.cells, sizeof s.ca);
    memcpy(s.ma, c->a.marks, sizeof s.ma);
    memcpy(s.cb, c->b.cells, sizeof s.cb);
    memcpy(s.mb, c->b.marks, sizeof s.mb);
    s.ha = c->a.head;
    s.hb = c->b.head;
    s.ticks = c->ticks;
    return s;
}

static bool same(const MoopCore *c, Snapshot s)
{
    return memcmp(s.ca, c->a.cells, sizeof s.ca) == 0 &&
           memcmp(s.ma, c->a.marks, sizeof s.ma) == 0 &&
           memcmp(s.cb, c->b.cells, sizeof s.cb) == 0 &&
           memcmp(s.mb, c->b.marks, sizeof s.mb) == 0 &&
           s.ha == c->a.head && s.hb == c->b.head && s.ticks == c->ticks;
}

static void test_eval_rollback(void)
{
    MoopValue v;
    moop_eval_init();
    check(run_line("rex is a world", &v) && run_line("box is a world", &v),
          "rollback fixtures are born");
    MoopCore *rex = core_of("rex"), *box = core_of("box");
    MoopCore *world = core_of("world");
    if (rex == NULL || box == NULL || world == NULL) {
        check(false, "rollback fixtures resolve");
        return;
    }
    Snapshot r = snap(rex), b = snap(box), w = snap(world);

    check(!run_line("rex ask maybe ask bogus", &v) && same(rex, r),
          "a failed send undoes the draw before it");
    check(!run_line("5 mirrors rex ask bogus", &v) && same(rex, r),
          "a failed send undoes a deposit");
    check(!run_line("rex mirrors box ask bogus", &v) && same(rex, r) &&
              same(box, b),
          "a failed send undoes an exchange on both bodies");
    check(!run_line("5 mirrors rex mirrors box mirrors 9 ask bogus", &v) &&
              same(rex, r) && same(box, b),
          "mixed effects are undone in reverse order");
    check(!run_line("a world ask bogus", &v) && same(world, w),
          "a failed birth chain returns the generator to before it");

    static const char *const mixed[] = {
        "rex ask maybe", "5 mirrors rex", "rex ask maybe",
        "rex mirrors box", "box ask maybe", "a rex", "rex ask bogus",
    };
    check(!run_block("thing is", mixed, 7) && same(rex, r) && same(box, b),
          "a failing block rolls back as one statement");
    check(!run_line("thing", &v), "a failed block binds no name");

    /* 256 draws cross two 104-tick boundaries before the failure */
    static const char *const maybes[] = {
        "ask maybe", "ask maybe", "ask maybe", "ask maybe",
        "ask maybe", "ask maybe", "ask maybe", "ask maybe",
        "ask maybe", "ask maybe", "ask maybe", "ask maybe",
        "ask maybe", "ask maybe", "ask maybe", "ask maybe",
    };
    static const char *const rolls[] = {
        "ask roll", "ask roll", "ask roll", "ask roll",
        "ask roll", "ask roll", "ask roll", "ask roll",
        "ask roll", "ask roll", "ask roll", "ask roll",
        "ask roll", "ask roll", "ask roll", "ask roll",
    };
    check(run_block("world ask roll is", maybes, 16) &&
              run_block("world ask rolls is", rolls, 16),
          "teaching succeeds");
    check(!run_line("rex ask rolls ask bogus", &v) && same(rex, r),
          "rollback is exact even past an epoch boundary");

    check(run_line("rex ask maybe", &v) && rex->ticks == r.ticks + 1,
          "a statement that succeeds keeps its effects");
}

static void test_eval_settles_epochs(void)
{
    MoopValue v;
    moop_eval_init();
    run_line("pup is a world", &v);
    MoopCore *pup = core_of("pup");
    if (pup == NULL) {
        check(false, "epoch fixture resolves");
        return;
    }

    /* the same body, pruned by hand after 104 ticks */
    Snapshot s = snap(pup);
    MoopCore twin;
    bool ma[8], mb[13];
    moop_core_init(&twin, s.ca, ma, 8, s.cb, mb, 13);
    for (int i = 0; i < 103; i++) {
        run_line("pup ask maybe", &v);
        moop_core_step(&twin);
    }
    check(pup->ticks == 103, "no prune before the boundary");
    run_line("pup ask maybe", &v);
    moop_core_step(&twin);
    moop_core_prune(&twin);
    check(pup->ticks == 0 && same(pup, snap(&twin)),
          "the interpreter prunes a body at its epoch boundary");

    check(run_line("pup ask rolls", &v) && pup->ticks == 0,
          "a statement that overshoots settles once, when it succeeds");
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
    test_causal_pruning();
    test_auto_prune_epoch();
    test_epoch_overshoot();
    test_back_past_epoch_start();
    test_back_across_prune();
    test_irreversible_logic();
    test_maybe();
    test_ram();
    test_encoding();
    test_actor();
    test_proto_generation();
    test_eval_rollback();
    test_eval_settles_epochs();
    return failures;
}
