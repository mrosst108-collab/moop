#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bridge.h"
#include "eval.h"

/* --- bodies ---------------------------------------------------------- */

/* Loop lengths for interpreter-made protos: coprime, so an epoch
 * covers every alignment. 8 cells on loop A = values 0..255. */
#define LEN_A 8
#define LEN_B 13
#define TABLE_CAP 4

/* A proto together with the tapes and table it runs on. */
typedef struct Body {
    MoopProto proto;
    struct Body *next; /* all born bodies, for reclaiming */
    bool a[LEN_A], marks_a[LEN_A];
    bool b[LEN_B], marks_b[LEN_B];
    MoopProtoMessage table[TABLE_CAP];
} Body;

static void birth(MoopProto *generator, Body *child)
{
    moop_proto_generate(generator, &child->proto,
                        child->a, child->marks_a, LEN_A,
                        child->b, child->marks_b, LEN_B,
                        child->table, TABLE_CAP);
}

static Body world;
static MoopNoise noise;
static MoopProto chance = { .facing = MOOP_FACING_USER, .noise = &noise };

static MoopValue a_proto(MoopProto *proto)
{
    return (MoopValue){ .kind = MOOP_VAL_PROTO, .proto = proto };
}

static MoopValue a_number(long number)
{
    return (MoopValue){ .kind = MOOP_VAL_NUMBER, .number = number };
}

static MoopValue a_truth(bool truth)
{
    return (MoopValue){ .kind = MOOP_VAL_BOOL, .truth = truth };
}

/* actor -> system root -> world, and chance from outside */
void moop_eval_init(uint64_t seed)
{
    static bool done = false;
    static MoopActor actor;
    static bool a[5] = {1, 0, 1, 1, 0}, marks_a[5];
    static bool b[7] = {0, 1, 1, 0, 1, 0, 1}, marks_b[7];
    static MoopMessage table[2];
    static Body root;
    if (done)
        return;
    done = true;
    moop_actor_init(&actor, a, marks_a, 5, b, marks_b, 7, table, 2);
    moop_actor_generate_root(&actor, &root.proto,
                             root.a, root.marks_a, LEN_A,
                             root.b, root.marks_b, LEN_B,
                             root.table, TABLE_CAP);
    birth(&root.proto, &world);
    moop_lore_name("world", 5, a_proto(&world.proto));
    noise.seed = seed;
    moop_lore_name("chance", 6, a_proto(&chance));
}

/* --- reclaiming ------------------------------------------------------ */

/* Pruning, one level up: a body that no name leads to, directly or
 * through a descendant, can never be asked anything again. It is causally
 * inert, and forgetting it changes no answer. Only the system does this,
 * and only between statements, when no chain holds a body in hand. */
#define RECLAIM_MIN 64

static Body *born;
static size_t born_n;
static size_t reclaim_at = RECLAIM_MIN;

size_t moop_eval_bodies(void)
{
    return born_n;
}

static void reach(MoopProto *proto)
{
    for (; proto != NULL && !proto->reached; proto = proto->parent)
        proto->reached = true;
}

static void reclaim(void)
{
    if (born_n < reclaim_at)
        return;
    world.proto.reached = chance.reached = false;
    for (Body *b = born; b != NULL; b = b->next)
        b->proto.reached = false;

    reach(&world.proto); /* the top level's receiver, whatever its name */
    reach(&chance);
    moop_lore_each_named(reach);

    moop_lore_forget_unreached();
    for (Body **at = &born; *at != NULL;) {
        Body *b = *at;
        if (b->proto.reached) {
            at = &b->next;
            continue;
        }
        *at = b->next;
        free(b);
        born_n--;
    }
    /* wait for the population to double, so the cost stays in proportion */
    reclaim_at = 2 * born_n + RECLAIM_MIN;
}

/* --- context --------------------------------------------------------- */

/* Where a chain is running: whom a headless chain addresses, how deep
 * the sends go, and where to explain a refusal. Each send gets its own
 * copy, so there is nothing to restore afterwards. */
typedef struct {
    MoopValue receiver;
    int depth;
    char *err;
    size_t errlen;
} Context;

/* The top level is a body whose receiver is the world. */
static Context top_level(char *err, size_t errlen)
{
    return (Context){ .receiver = a_proto(&world.proto),
                      .err = err, .errlen = errlen };
}

[[gnu::format(printf, 2, 3)]]
static bool refuse(const Context *cx, const char *why, ...)
{
    va_list args;
    va_start(args, why);
    vsnprintf(cx->err, cx->errlen, why, args);
    va_end(args);
    return false;
}

/* --- effects --------------------------------------------------------- */

/* Which way a message runs. CHECK walks the backward path and touches
 * nothing, so a message that cannot run backwards is refused whole,
 * never left half undone. */
typedef enum { FORWARD, CHECK, BACKWARD } Way;

static bool run(const Context *cx, const MoopAst *ast, int idx,
                MoopValue *out);
static bool run_back(const Context *cx, const MoopAst *ast, int idx, Way way,
                     MoopValue *out);

static bool says(const MoopNode *node, const char *word)
{
    return node->len == strlen(word) &&
           memcmp(node->start, word, node->len) == 0;
}

/* Run stored chains, addressed to whoever was asked. */
static bool run_taught(const Context *cx, const MoopLore *taught,
                       MoopValue receiver, Way way, MoopValue *out)
{
    if (cx->depth == 32)
        return refuse(cx, "message recursion too deep");
    Context inner = *cx;
    inner.receiver = receiver;
    inner.depth++;

    MoopAst *const *chains = taught->chains;
    size_t n = taught->nchains;
    if (way == FORWARD) {
        for (size_t i = 0; i < n; i++)
            if (!run(&inner, chains[i], chains[i]->root, out))
                return false;
        return true;
    }
    /* the last chain answered, so its answer is the one given back */
    MoopValue earlier;
    for (size_t i = n; i-- > 0;)
        if (!run_back(&inner, chains[i], chains[i]->root, way,
                      i == n - 1 ? out : &earlier))
            return false;
    return true;
}

/* Reading or mirroring a port would look random and not be. */
static bool refuse_port(const Context *cx)
{
    return refuse(cx, "chance has no tapes; a proto born from it does");
}

/* Dispatch: innate, then taught (delegating), then C-hosted. */
static bool send(const Context *cx, MoopValue to, const MoopNode *msg,
                 Way way, MoopValue *out)
{
    if (msg->kind != MOOP_NODE_WORD)
        return refuse(cx, "a message must be a name");
    if (to.kind != MOOP_VAL_PROTO)
        return refuse(cx, "only protos host messages (yet)");

    if (says(msg, "maybe")) {
        *out = a_truth(way == FORWARD    ? moop_proto_draw(to.proto)
                       : way == BACKWARD ? moop_proto_undraw(to.proto)
                                         : false);
        return true;
    }
    if (says(msg, "value")) {
        if (moop_proto_is_port(to.proto))
            return refuse_port(cx);
        *out = a_number((long)moop_decode(&to.proto->core));
        return true;
    }

    for (const MoopProto *p = to.proto; p != NULL; p = p->parent) {
        const MoopLore *taught = moop_lore_find(p, msg->start, msg->len);
        if (taught != NULL)
            return run_taught(cx, taught, to, way, out);
    }

    if (way != FORWARD) /* a C handler has no chains to read backwards */
        return refuse(cx, "nothing in the lineage can run \"%.*s\" backwards",
                      (int)msg->len, msg->start);

    char name[64];
    if (msg->len >= sizeof name)
        return refuse(cx, "message name too long");
    memcpy(name, msg->start, msg->len);
    name[msg->len] = '\0';
    bool reply;
    if (!moop_proto_send(to.proto, name, &reply))
        return refuse(cx, "nothing in the lineage hosts \"%s\"", name);
    *out = a_truth(reply);
    return true;
}

static bool inherits(const Context *cx, MoopValue child, MoopValue parent,
                     MoopValue *out)
{
    if (child.kind != MOOP_VAL_PROTO || parent.kind != MOOP_VAL_PROTO)
        return refuse(cx, "inheritance relates protos");
    *out = a_truth(child.proto->parent == parent.proto);
    return true;
}

/* An involution, so running it backwards is running it: CHECK only
 * withholds the effect. Answers the (left) body, so pipelines continue. */
static bool mirror(const Context *cx, MoopValue l, MoopValue r, Way way,
                   MoopValue *out)
{
    if ((l.kind == MOOP_VAL_PROTO && moop_proto_is_port(l.proto)) ||
        (r.kind == MOOP_VAL_PROTO && moop_proto_is_port(r.proto)))
        return refuse_port(cx);
    if (l.kind == MOOP_VAL_PROTO && r.kind == MOOP_VAL_PROTO) {
        if (way != CHECK)
            moop_exchange(&l.proto->core, &r.proto->core);
        *out = l;
        return true;
    }

    MoopValue body = l.kind == MOOP_VAL_PROTO ? l : r;
    MoopValue num = l.kind == MOOP_VAL_PROTO ? r : l;
    if (body.kind != MOOP_VAL_PROTO || num.kind != MOOP_VAL_NUMBER)
        return refuse(cx,
                      "a bijection relates a value and a body, or two bodies");
    MoopCore *core = &body.proto->core;
    unsigned long max = moop_encode_max(core);
    if (num.number < 0 || (unsigned long)num.number > max)
        return refuse(cx, "an %zu-cell loop carries at most %lu",
                      core->a.len, max);
    if (way != CHECK)
        moop_encode_xor(core, (unsigned long)num.number);
    *out = body;
    return true;
}

/* --- backwards ------------------------------------------------------- */

/* What an operand denotes, found without running anything. Backwards,
 * an effect must know its operands before the chain that led to them is
 * undone, so an operand that has to be computed is refused, not guessed. */
static bool denote(const Context *cx, const MoopAst *ast, int idx,
                   MoopValue *out)
{
    const MoopNode *node = &ast->nodes[idx];
    MoopValue l, r;
    switch (node->kind) {
    case MOOP_NODE_WORD:
    case MOOP_NODE_NUMBER:
    case MOOP_NODE_RECEIVER:
        return run(cx, ast, idx, out);
    case MOOP_NODE_BIJECT:
        return denote(cx, ast, node->left, &l) &&
               denote(cx, ast, node->right, &r) &&
               mirror(cx, l, r, CHECK, out);
    case MOOP_NODE_BIRTH:
        return refuse(cx, "a birth cannot run backwards");
    default:
        return refuse(cx, "a computed operand cannot run backwards");
    }
}

/* Undo a chain: the outermost effect happened last, so it goes first,
 * then whatever led to its left operand (right operands are terms, and
 * have no effects). Answers what the chain answered. */
static bool run_back(const Context *cx, const MoopAst *ast, int idx, Way way,
                     MoopValue *out)
{
    const MoopNode *node = &ast->nodes[idx];
    MoopValue l, r, led;
    switch (node->kind) {
    case MOOP_NODE_SEND:
    case MOOP_NODE_UNSEND: {
        /* the way back through an unask is an ask */
        Way inner = node->kind == MOOP_NODE_UNSEND && way == BACKWARD
                        ? FORWARD : way;
        return denote(cx, ast, node->left, &l) &&
               send(cx, l, &ast->nodes[node->right], inner, out) &&
               run_back(cx, ast, node->left, way, &led);
    }
    case MOOP_NODE_INHERIT:
        return denote(cx, ast, node->left, &l) &&
               denote(cx, ast, node->right, &r) &&
               inherits(cx, l, r, out) &&
               run_back(cx, ast, node->left, way, &led);
    case MOOP_NODE_BIJECT:
        return denote(cx, ast, node->left, &l) &&
               denote(cx, ast, node->right, &r) &&
               mirror(cx, l, r, way, out) &&
               run_back(cx, ast, node->left, way, &led);
    default:
        return denote(cx, ast, idx, out); /* a term: no effect */
    }
}

/* --- forwards -------------------------------------------------------- */

static bool read_number(const Context *cx, const MoopNode *node,
                        MoopValue *out)
{
    /* refused, never clamped: a number that does not fit is an error */
    long number = 0;
    for (size_t i = 0; i < node->len; i++) {
        int digit = node->start[i] - '0';
        if (number > (LONG_MAX - digit) / 10)
            return refuse(cx, "numbers go up to %ld", LONG_MAX);
        number = number * 10 + digit;
    }
    *out = a_number(number);
    return true;
}

/* The two things `is` can say: a word names a value, or a proto answers
 * a message. Teaching takes ownership of the chains. */
static bool name(const Context *cx, const MoopNode *word, MoopValue value)
{
    return moop_lore_name(word->start, word->len, value) ||
           refuse(cx, "out of memory");
}

static bool teach(const Context *cx, const MoopAst *ast,
                  const MoopNode *designator, MoopAst **chains, size_t n)
{
    const MoopNode *msg = &ast->nodes[designator->right];
    MoopValue owner;
    bool ok = run(cx, ast, designator->left, &owner);
    if (ok && owner.kind != MOOP_VAL_PROTO)
        ok = refuse(cx, "only protos host messages");
    if (ok && (says(msg, "maybe") || says(msg, "value")))
        ok = refuse(cx, "%.*s is innate", (int)msg->len, msg->start);
    if (!ok) {
        moop_chains_free(chains, n);
        return false;
    }
    return moop_lore_teach(owner.proto, msg->start, msg->len, chains, n) ||
           refuse(cx, "out of memory");
}

static bool define(const Context *cx, const MoopAst *ast,
                   const MoopNode *is, MoopValue *out)
{
    if (is->right == -1) /* the reader hands blocks to moop_eval_block */
        return refuse(cx, "the definition body is missing");

    const MoopNode *designator = &ast->nodes[is->left];
    if (designator->kind != MOOP_NODE_SEND)
        return run(cx, ast, is->right, out) && name(cx, designator, *out);

    MoopAst *chain = moop_ast_clone(ast);
    if (chain == NULL)
        return refuse(cx, "out of memory");
    chain->root = is->right; /* the stored chain, not the whole definition */
    *out = a_truth(true);
    return teach(cx, ast, designator, &chain, 1);
}

static bool run(const Context *cx, const MoopAst *ast, int idx,
                MoopValue *out)
{
    const MoopNode *node = &ast->nodes[idx];
    MoopValue l, r;
    switch (node->kind) {
    case MOOP_NODE_WORD: {
        const MoopLore *named = moop_lore_find(NULL, node->start, node->len);
        if (named == NULL)
            return refuse(cx, "unknown name '%.*s'",
                          (int)node->len, node->start);
        *out = named->value;
        return true;
    }
    case MOOP_NODE_NUMBER:
        return read_number(cx, node, out);
    case MOOP_NODE_RECEIVER:
        *out = cx->receiver;
        return true;
    case MOOP_NODE_BIRTH: {
        if (!run(cx, ast, node->left, &l))
            return false;
        if (l.kind != MOOP_VAL_PROTO)
            return refuse(cx, "births come from protos");
        Body *child = malloc(sizeof *child);
        if (child == NULL)
            return refuse(cx, "out of memory");
        birth(l.proto, child);
        child->next = born;
        born = child;
        born_n++;
        *out = a_proto(&child->proto);
        return true;
    }
    case MOOP_NODE_SEND:
        return run(cx, ast, node->left, &l) &&
               send(cx, l, &ast->nodes[node->right], FORWARD, out);
    case MOOP_NODE_UNSEND:
        return run(cx, ast, node->left, &l) &&
               send(cx, l, &ast->nodes[node->right], CHECK, out) &&
               send(cx, l, &ast->nodes[node->right], BACKWARD, out);
    case MOOP_NODE_INHERIT:
        return run(cx, ast, node->left, &l) &&
               run(cx, ast, node->right, &r) &&
               inherits(cx, l, r, out);
    case MOOP_NODE_BIJECT:
        return run(cx, ast, node->left, &l) &&
               run(cx, ast, node->right, &r) &&
               mirror(cx, l, r, FORWARD, out);
    case MOOP_NODE_IS:
        return define(cx, ast, node, out);
    }
    return refuse(cx, "unreachable");
}

/* --- entry points ---------------------------------------------------- */

bool moop_eval(const MoopAst *ast, MoopValue *out, bool *quiet,
               char *err, size_t errlen)
{
    reclaim();
    Context cx = top_level(err, errlen);
    *quiet = ast->nodes[ast->root].kind == MOOP_NODE_IS;
    return run(&cx, ast, ast->root, out);
}

bool moop_eval_block(const MoopAst *head, MoopAst **bodies, size_t nbodies,
                     char *err, size_t errlen)
{
    reclaim();
    Context cx = top_level(err, errlen);
    const MoopNode *is = &head->nodes[head->root];
    const MoopNode *designator = &head->nodes[is->left];
    if (designator->kind == MOOP_NODE_SEND)
        return teach(&cx, head, designator, bodies, nbodies);

    /* a name block runs now, and the last value gets the name */
    MoopValue value = a_truth(false);
    bool ok = true;
    for (size_t i = 0; ok && i < nbodies; i++)
        ok = run(&cx, bodies[i], bodies[i]->root, &value);
    moop_chains_free(bodies, nbodies);
    return ok && name(&cx, designator, value);
}
