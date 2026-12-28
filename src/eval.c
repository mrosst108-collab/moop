#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "encode.h"
#include "eval.h"
#include "logic.h"

/* Loop lengths for interpreter-made protos: coprime, so an epoch
 * covers every alignment. 8 cells on loop A = values 0..255. */
#define LEN_A 8
#define LEN_B 13
#define TABLE_CAP 4

/* --- the world ------------------------------------------------------- */

static MoopActor the_actor;
static bool actor_a[5] = {1, 0, 1, 1, 0};
static bool actor_b[7] = {0, 1, 1, 0, 1, 0, 1};
static bool actor_ma[5], actor_mb[7];
static MoopMessage actor_table[2];

static MoopProto sysroot;
static bool sys_a[LEN_A], sys_ma[LEN_A], sys_b[LEN_B], sys_mb[LEN_B];
static MoopProtoMessage sys_table[TABLE_CAP];

static MoopProto world;
static bool world_a[LEN_A], world_ma[LEN_A], world_b[LEN_B], world_mb[LEN_B];
static MoopProtoMessage world_table[TABLE_CAP];

/* --- the environment: names are the mutable user-layer handle -------- */

typedef struct {
    char *name;
    MoopValue value;
} Binding;

#define ENV_MAX 64
static Binding env[ENV_MAX];
static size_t env_n;

static Binding *env_find(const char *name, size_t len)
{
    for (size_t i = 0; i < env_n; i++)
        if (strlen(env[i].name) == len && memcmp(env[i].name, name, len) == 0)
            return &env[i];
    return NULL;
}

static bool env_bind(const char *name, size_t len, MoopValue value)
{
    Binding *b = env_find(name, len);
    if (b == NULL) {
        if (env_n == ENV_MAX)
            return false;
        char *copy = malloc(len + 1);
        if (copy == NULL)
            return false;
        memcpy(copy, name, len);
        copy[len] = '\0';
        b = &env[env_n++];
        b->name = copy;
    }
    b->value = value;
    return true;
}

/* --- teachings: user-defined messages, stored as chains --------------
 * The user layer is homoiconic in its own medium: a message body is the
 * same data the parser produced, kept in RAM, evaluated at each send.
 * A body is a sequence of chains (one per indented line, or a single
 * inline chain); the last chain's value answers. Nothing user-facing
 * lives on the tapes. */

#define BODY_MAX 16

typedef struct {
    MoopProto *owner;
    char *name;
    char *param;                /* what it takes, by the name its teaching
                                   gave; NULL if it takes nothing */
    char *mirrors;              /* a derived mirror (U2): the name of its
                                   forward, and no param and no bodies;
                                   otherwise NULL */
    MoopAst *bodies[BODY_MAX];  /* owned deep copies */
    size_t nbodies;
} Teaching;

#define TEACHINGS_MAX 128
static Teaching teachings[TEACHINGS_MAX];
static size_t teachings_n;

static void free_bodies(MoopAst **bodies, size_t n)
{
    for (size_t i = 0; i < n; i++)
        moop_ast_free(bodies[i]);
}

static Teaching *find_teaching(const MoopProto *owner,
                               const char *name, size_t len)
{
    for (size_t i = 0; i < teachings_n; i++)
        if (teachings[i].owner == owner &&
            strlen(teachings[i].name) == len &&
            memcmp(teachings[i].name, name, len) == 0)
            return &teachings[i];
    return NULL;
}

/* Whoever a headless chain addresses. Taught bodies set it to the
 * object that was asked; between sends it is the world — the top level
 * is a body whose receiver is the world. */
static MoopValue current_receiver;

/* The parameter of the body being run, and the argument it was given.
 * It is that body's own: saved and restored with the receiver around
 * every send, so no body sees another body's parameter. Inside the body
 * it shadows a name bound outside; it is never rebound (a body holds no
 * `is`). */
static const char *current_param;   /* NULL: the body takes nothing */
static MoopValue current_arg;

void moop_eval_init(void)
{
    static bool done = false;
    if (done)
        return;
    done = true;
    moop_actor_init(&the_actor, actor_a, actor_ma, 5, actor_b, actor_mb, 7,
                    actor_table, 2);
    moop_actor_generate_root(&the_actor, &sysroot,
                             sys_a, sys_ma, LEN_A, sys_b, sys_mb, LEN_B,
                             sys_table, TABLE_CAP);
    moop_proto_generate(&sysroot, &world,
                        world_a, world_ma, LEN_A, world_b, world_mb, LEN_B,
                        world_table, TABLE_CAP);
    MoopValue w = { .kind = MOOP_VAL_PROTO, .proto = &world };
    env_bind("world", 5, w);
    current_receiver = w;
}

/* --- evaluation ------------------------------------------------------ */

/* A born proto with the tapes and table it runs on. Every user-facing
 * proto but `world` is the first member of one of these. */
typedef struct Body {
    MoopProto proto;
    struct Body *next;          /* every born body, for reclaiming */
    bool reached;               /* scratch, used while reclaiming */
    bool a[LEN_A], marks_a[LEN_A];
    bool b[LEN_B], marks_b[LEN_B];
    MoopProtoMessage table[TABLE_CAP];
} Body;

static Body *born;
static size_t born_n;

static MoopProto *birth_proto(MoopProto *generator)
{
    Body *child = malloc(sizeof *child);
    if (child == NULL)
        return NULL;
    moop_proto_generate(generator, &child->proto,
                        child->a, child->marks_a, LEN_A,
                        child->b, child->marks_b, LEN_B,
                        child->table, TABLE_CAP);
    child->next = born;
    born = child;
    born_n++;
    return &child->proto;
}

/* --- reclaiming ------------------------------------------------------
 * A body that no name leads to, directly or through a descendant's
 * lineage, can never be addressed again. It is freed with what it was
 * taught. A teaching keeps nothing alive: its chains refer to things by
 * name. This runs only between statements, when no chain holds a proto
 * that has no name yet. */

#define RECLAIM_MIN 64
static size_t reclaim_at = RECLAIM_MIN;

size_t moop_eval_bodies(void)
{
    return born_n;
}

static void reclaim(void)
{
    /* Waiting for the population to double keeps the cost in proportion.
     * A full table of teachings does not wait, so "too many teachings"
     * always means teachings that can still be asked. */
    if (born_n < reclaim_at && teachings_n < TEACHINGS_MAX)
        return;

    for (Body *b = born; b != NULL; b = b->next)
        b->reached = false;
    for (size_t i = 0; i < env_n; i++) {
        if (env[i].value.kind != MOOP_VAL_PROTO)
            continue;
        /* every lineage ends at `world`, which is never freed */
        for (MoopProto *p = env[i].value.proto;
             p != &world && !((Body *)p)->reached; p = p->parent)
            ((Body *)p)->reached = true;
    }

    size_t kept = 0;
    for (size_t i = 0; i < teachings_n; i++) {
        Teaching *t = &teachings[i];
        if (t->owner == &world || ((Body *)t->owner)->reached) {
            teachings[kept++] = *t;
            continue;
        }
        free_bodies(t->bodies, t->nbodies);
        free(t->param);
        free(t->mirrors);
        free(t->name);
    }
    teachings_n = kept;

    for (Body **at = &born; *at != NULL;) {
        Body *b = *at;
        if (b->reached) {
            at = &b->next;
            continue;
        }
        *at = b->next;
        free(b);
        born_n--;
    }
    reclaim_at = 2 * born_n + RECLAIM_MIN;
}

static bool eval_node(const MoopAst *ast, int idx, MoopValue *out,
                      char *err, size_t errlen);

static bool same_word(const char *word, const char *start, size_t len)
{
    return strlen(word) == len && memcmp(word, start, len) == 0;
}

/* Innate messages cannot be taught. `equals` is innate on every kind:
 * equality must not depend on teachings (U4). */
static bool is_innate(const MoopNode *msg)
{
    return same_word("maybe", msg->start, msg->len) ||
           same_word("value", msg->start, msg->len) ||
           same_word("equals", msg->start, msg->len);
}

bool moop_value_equal(MoopValue a, MoopValue b)
{
    if (a.kind != b.kind)
        return false;
    switch (a.kind) {
    case MOOP_VAL_NUMBER: return moop_number_equal(a.number, b.number);
    case MOOP_VAL_BOOL:   return a.truth == b.truth;
    case MOOP_VAL_PROTO:  return a.proto == b.proto;  /* identity */
    }
    return false;
}

/* Whether a C-hosted message of this name is found up the lineage. */
static bool hosted(const MoopProto *proto, const char *start, size_t len)
{
    for (const MoopProto *p = proto; p != NULL; p = p->parent)
        for (size_t i = 0; i < p->hosted; i++)
            if (same_word(p->messages[i].name, start, len))
                return true;
    return false;
}

/* Arithmetic on numbers: two-place, so irreversible, like the logic.
 * Each step sits beside its inverse (F11): the inverse of word i is word
 * i ^ 1, certified only for a fixed number, not 0 for times and over. */
static const struct {
    const char *name;
    bool (*fn)(MoopNumber, MoopNumber, MoopNumber *, char *, size_t);
} number_words[] = {
    { "plus", moop_number_plus }, { "minus", moop_number_minus },
    { "times", moop_number_times }, { "over", moop_number_over },
};
#define NUMBER_WORDS (sizeof number_words / sizeof number_words[0])

/* The index of an arithmetic word, or NUMBER_WORDS. */
static size_t number_word(const MoopNode *msg)
{
    size_t i = 0;
    while (i < NUMBER_WORDS &&
           !same_word(number_words[i].name, msg->start, msg->len))
        i++;
    return i;
}

/* The nearest teaching of a message in the lineage: delegation. */
static const Teaching *nearest_teaching(const MoopProto *proto,
                                        const char *name, size_t len)
{
    for (const MoopProto *p = proto; p != NULL; p = p->parent) {
        const Teaching *t = find_teaching(p, name, len);
        if (t != NULL)
            return t;
    }
    return NULL;
}

/* --- derived mirrors (docs/foundations.md, F11 to F14, U2) ----------- */

typedef struct {
    size_t word;   /* in number_words */
    MoopNumber n;
} Step;

/* Certify that a forward loses nothing: one chain from its parameter,
 * every step arithmetic with a written number, and never by 0. Fills
 * `steps` in reading order, or refuses, naming what cannot be undone. */
static bool certify(const Teaching *t, Step *steps, size_t *nsteps,
                    char *err, size_t errlen)
{
    if (t->param == NULL) {
        snprintf(err, errlen, "%s has no mirror: it takes nothing", t->name);
        return false;
    }
    if (t->nbodies != 1) {
        snprintf(err, errlen, "%s has no mirror: its body is more than one "
                 "line", t->name);
        return false;
    }
    const MoopAst *ast = t->bodies[0];
    int at[MOOP_AST_MAX]; /* the chain's steps, last first */
    size_t n = 0;
    int idx = ast->root;
    while (ast->nodes[idx].left != -1 &&
           ast->nodes[idx].kind != MOOP_NODE_BIRTH) {
        at[n++] = idx;
        idx = ast->nodes[idx].left;
    }
    const MoopNode *head = &ast->nodes[idx];
    if (head->kind != MOOP_NODE_WORD ||
        !same_word(t->param, head->start, head->len)) {
        snprintf(err, errlen, "%s has no mirror: its chain must start from "
                 "%s", t->name, t->param);
        return false;
    }
    *nsteps = n;
    for (size_t i = 0; i < n; i++) {
        const MoopNode *step = &ast->nodes[at[n - 1 - i]];
        size_t w = step->kind == MOOP_NODE_TELL ? number_word(step)
                                                : NUMBER_WORDS;
        if (w == NUMBER_WORDS) {
            const char *op = step->kind == MOOP_NODE_SEND      ? "ask"
                             : step->kind == MOOP_NODE_INHERIT ? "inherits"
                                                               : "mirrors";
            bool tell = step->kind == MOOP_NODE_TELL;
            snprintf(err, errlen, "%s has no mirror: \"%.*s\" is not a step "
                     "that can be undone (plus, minus, times and over are)",
                     t->name, tell ? (int)step->len : (int)strlen(op),
                     tell ? step->start : op);
            return false;
        }
        const MoopNode *arg = &ast->nodes[step->right];
        if (arg->kind != MOOP_NODE_NUMBER) {
            snprintf(err, errlen, "%s has no mirror: what %s takes must be a "
                     "written number", t->name, number_words[w].name);
            return false;
        }
        steps[i].word = w;
        if (!moop_number_read(arg->start, arg->len, &steps[i].n, err, errlen))
            return false;
        if (steps[i].n.p == 0 && w >= 2) {
            snprintf(err, errlen, "%s has no mirror: %s 0 cannot be undone",
                     t->name, number_words[w].name);
            return false;
        }
    }
    return true;
}

/* Send to a derived mirror. The forward is found, certified and inverted
 * now, from the receiver's lineage, so no stale inverse can answer. A
 * mirror of a mirror runs the original's steps forward, and needs the
 * same certificate. */
static bool eval_mirror(const Teaching *mirror, MoopValue receiver,
                        const MoopValue *arg, MoopValue *out,
                        char *err, size_t errlen)
{
    if (arg->kind != MOOP_VAL_NUMBER) {
        snprintf(err, errlen, "%s is a mirror: it takes a number",
                 mirror->name);
        return false;
    }
    const Teaching *t = mirror;
    bool invert = false;
    for (size_t hops = 0; t->mirrors != NULL; hops++) {
        if (hops == teachings_n) {
            snprintf(err, errlen, "%s has no mirror to give: its mirrors "
                     "lead back to each other", mirror->name);
            return false;
        }
        const char *name = t->mirrors;
        t = nearest_teaching(receiver.proto, name, strlen(name));
        if (t == NULL) {
            snprintf(err, errlen, "%s mirrors %s, and nothing in the lineage "
                     "was taught %s", mirror->name, name, name);
            return false;
        }
        invert = !invert;
    }

    Step steps[MOOP_AST_MAX];
    size_t n;
    if (!certify(t, steps, &n, err, errlen))
        return false;
    MoopNumber v = arg->number;
    for (size_t i = 0; i < n; i++) {
        const Step *s = invert ? &steps[n - 1 - i] : &steps[i];
        size_t w = invert ? s->word ^ 1 : s->word;
        if (!number_words[w].fn(v, s->n, &v, err, errlen))
            return false;
    }
    *out = (MoopValue){ .kind = MOOP_VAL_NUMBER, .number = v };
    return true;
}

/* Run a taught body addressed to the receiver: headless chains inside
 * it resolve to the object that was asked, then the outer receiver is
 * restored. */
static int send_depth;

/* `arg` is the argument already evaluated, or NULL for a send with
 * `ask`, which gives nothing. Arity is strict: the teaching decides
 * whether the message takes something, and a send that does not match
 * is refused before the body runs. */
static bool eval_teaching(const Teaching *t, MoopValue receiver,
                          const MoopValue *arg,
                          MoopValue *out, char *err, size_t errlen)
{
    bool takes = t->param != NULL || t->mirrors != NULL;
    if (takes && arg == NULL) {
        snprintf(err, errlen,
                 "%s takes something: write it after %s, without ask",
                 t->name, t->name);
        return false;
    }
    if (!takes && arg != NULL) {
        snprintf(err, errlen, "%s takes nothing: ask %s", t->name, t->name);
        return false;
    }
    if (t->mirrors != NULL)
        return eval_mirror(t, receiver, arg, out, err, errlen);
    if (send_depth == 32) {
        snprintf(err, errlen, "message recursion too deep");
        return false;
    }

    MoopValue saved = current_receiver;
    const char *saved_param = current_param;
    MoopValue saved_arg = current_arg;
    current_receiver = receiver;
    current_param = t->param;
    if (arg != NULL)
        current_arg = *arg;
    send_depth++;
    bool ok = true;
    for (size_t i = 0; ok && i < t->nbodies; i++)
        ok = eval_node(t->bodies[i], t->bodies[i]->root, out, err, errlen);
    send_depth--;
    current_receiver = saved;
    current_param = saved_param;
    current_arg = saved_arg;
    return ok;
}

static bool eval_send(const MoopAst *ast, const MoopNode *node,
                      MoopValue *out, char *err, size_t errlen)
{
    MoopValue recv;
    if (!eval_node(ast, node->left, &recv, err, errlen))
        return false;

    const MoopNode *msg = &ast->nodes[node->right];
    if (msg->kind != MOOP_NODE_WORD) {
        snprintf(err, errlen, "a message must be a name");
        return false;
    }
    if (same_word("equals", msg->start, msg->len)) {
        snprintf(err, errlen,
                 "equals takes something: write it after equals, without ask");
        return false;
    }
    if (recv.kind != MOOP_VAL_PROTO) {
        snprintf(err, errlen, "only protos host messages (yet)");
        return false;
    }

    /* dispatch: innate, then taught (delegating), then C-hosted */
    if (msg->len == 5 && memcmp(msg->start, "maybe", 5) == 0) {
        *out = (MoopValue){ .kind = MOOP_VAL_BOOL,
                            .truth = moop_maybe(&recv.proto->core) };
        return true;
    }
    if (msg->len == 5 && memcmp(msg->start, "value", 5) == 0) {
        *out = (MoopValue){
            .kind = MOOP_VAL_NUMBER,
            .number = moop_number_whole((int64_t)moop_decode(&recv.proto->core)),
        };
        return true;
    }

    const Teaching *t = nearest_teaching(recv.proto, msg->start, msg->len);
    if (t != NULL)
        return eval_teaching(t, recv, NULL, out, err, errlen);

    char name[64];
    if (msg->len >= sizeof name) {
        snprintf(err, errlen, "message name too long");
        return false;
    }
    memcpy(name, msg->start, msg->len);
    name[msg->len] = '\0';
    bool reply;
    if (moop_proto_send(recv.proto, name, &reply)) {
        *out = (MoopValue){ .kind = MOOP_VAL_BOOL, .truth = reply };
        return true;
    }
    snprintf(err, errlen, "nothing in the lineage hosts \"%s\"", name);
    return false;
}

/* The user layer's own logic: two-place, and irreversible. */
static const struct {
    const char *name;
    bool (*fn)(bool, bool);
} logic_words[] = {
    { "and", moop_and }, { "or", moop_or }, { "nand", moop_nand },
    { "nor", moop_nor }, { "xor", moop_xor },
};

/* A message that takes something: `box add 5`. The receiver is
 * evaluated, then the argument, then the message is dispatched. Eager:
 * whatever evaluating the argument did (a birth steps its generator's
 * tapes) stands, even if dispatch then refuses the message. */
static bool eval_tell(const MoopAst *ast, const MoopNode *node,
                      MoopValue *out, char *err, size_t errlen)
{
    MoopValue recv, arg;
    if (!eval_node(ast, node->left, &recv, err, errlen) ||
        !eval_node(ast, node->right, &arg, err, errlen))
        return false;

    /* innate on every kind, before anything taught or built in */
    if (same_word("equals", node->start, node->len)) {
        *out = (MoopValue){ .kind = MOOP_VAL_BOOL,
                            .truth = moop_value_equal(recv, arg) };
        return true;
    }

    if (recv.kind == MOOP_VAL_BOOL) {
        /* built-in messages on truth values; the words are not reserved */
        for (size_t i = 0; i < sizeof logic_words / sizeof logic_words[0];
             i++) {
            if (!same_word(logic_words[i].name, node->start, node->len))
                continue;
            if (arg.kind != MOOP_VAL_BOOL) {
                snprintf(err, errlen, "%s relates two truths",
                         logic_words[i].name);
                return false;
            }
            *out = (MoopValue){
                .kind = MOOP_VAL_BOOL,
                .truth = logic_words[i].fn(recv.truth, arg.truth),
            };
            return true;
        }
        snprintf(err, errlen,
                 "a truth value answers and, or, nand, nor, xor and "
                 "equals, not \"%.*s\"", (int)node->len, node->start);
        return false;
    }
    if (recv.kind == MOOP_VAL_NUMBER) {
        /* built-in messages on numbers; the words are not reserved */
        size_t i = number_word(node);
        if (i < NUMBER_WORDS) {
            if (arg.kind != MOOP_VAL_NUMBER) {
                snprintf(err, errlen, "%s relates two numbers",
                         number_words[i].name);
                return false;
            }
            *out = (MoopValue){ .kind = MOOP_VAL_NUMBER };
            return number_words[i].fn(recv.number, arg.number, &out->number,
                                      err, errlen);
        }
        snprintf(err, errlen,
                 "a number answers plus, minus, times, over and equals, "
                 "not \"%.*s\"", (int)node->len, node->start);
        return false;
    }

    /* dispatch, as for ask: innate, then taught (delegating), then
     * C-hosted. Innate and hosted messages take nothing. */
    if (is_innate(node)) {
        snprintf(err, errlen, "%.*s takes nothing: ask %.*s",
                 (int)node->len, node->start, (int)node->len, node->start);
        return false;
    }
    const Teaching *t = nearest_teaching(recv.proto, node->start, node->len);
    if (t != NULL)
        return eval_teaching(t, recv, &arg, out, err, errlen);
    if (hosted(recv.proto, node->start, node->len)) {
        snprintf(err, errlen, "%.*s takes nothing: ask %.*s",
                 (int)node->len, node->start, (int)node->len, node->start);
        return false;
    }
    snprintf(err, errlen, "nothing in the lineage hosts \"%.*s\"",
             (int)node->len, node->start);
    return false;
}

/* Store a teaching, taking ownership of the bodies (freed on failure).
 * `param` names what the message takes, or is NULL if it takes nothing.
 * A derived mirror has `forward`, the message it mirrors, and nothing else.
 * Re-teaching replaces the teaching, whatever it takes. */
static bool teach_store(MoopProto *owner, const MoopNode *msg,
                        const MoopNode *param, const MoopNode *forward,
                        MoopAst **bodies, size_t nbodies,
                        char *err, size_t errlen)
{
    if (is_innate(msg)) {
        free_bodies(bodies, nbodies);
        snprintf(err, errlen, "%.*s is innate", (int)msg->len, msg->start);
        return false;
    }

    /* the one other name a teaching holds: its parameter or its forward */
    const MoopNode *other = forward != NULL ? forward : param;
    char *held = NULL;
    if (other != NULL) {
        held = malloc(other->len + 1);
        if (held == NULL) {
            free_bodies(bodies, nbodies);
            snprintf(err, errlen, "out of memory");
            return false;
        }
        memcpy(held, other->start, other->len);
        held[other->len] = '\0';
    }

    Teaching *t = find_teaching(owner, msg->start, msg->len);
    if (t != NULL) {
        free_bodies(t->bodies, t->nbodies); /* re-teaching replaces */
        free(t->param);
        free(t->mirrors);
    } else {
        char *name = malloc(msg->len + 1);
        if (teachings_n == TEACHINGS_MAX || name == NULL) {
            free(name);
            free(held);
            free_bodies(bodies, nbodies);
            snprintf(err, errlen, "too many teachings");
            return false;
        }
        memcpy(name, msg->start, msg->len);
        name[msg->len] = '\0';
        t = &teachings[teachings_n++];
        t->owner = owner;
        t->name = name;
    }
    t->param = forward != NULL ? NULL : held;
    t->mirrors = forward != NULL ? held : NULL;
    for (size_t i = 0; i < nbodies; i++)
        t->bodies[i] = bodies[i];
    t->nbodies = nbodies;
    return true;
}

/* What a teaching designator names: `x ask m` the message m, taking
 * nothing; `x m n` the message m, taking something it calls n. */
static const MoopNode *designated(const MoopAst *ast, const MoopNode *d,
                                  const MoopNode **param)
{
    if (d->kind == MOOP_NODE_TELL) {
        *param = &ast->nodes[d->right];
        return d;
    }
    *param = NULL;
    return &ast->nodes[d->right];
}

static bool eval_teach(const MoopAst *ast, const MoopNode *designator,
                       int bodyidx, MoopValue *out, char *err, size_t errlen)
{
    MoopValue recv;
    if (!eval_node(ast, designator->left, &recv, err, errlen))
        return false;
    if (recv.kind != MOOP_VAL_PROTO) {
        snprintf(err, errlen, "only protos host messages");
        return false;
    }

    MoopAst *body = moop_ast_clone(ast);
    if (body == NULL) {
        snprintf(err, errlen, "out of memory");
        return false;
    }
    body->root = bodyidx; /* the stored chain, not the whole definition */

    const MoopNode *param;
    const MoopNode *msg = designated(ast, designator, &param);
    if (!teach_store(recv.proto, msg, param, NULL, &body, 1, err, errlen))
        return false;
    *out = (MoopValue){ .kind = MOOP_VAL_BOOL, .truth = true };
    return true;
}

static bool eval_node(const MoopAst *ast, int idx, MoopValue *out,
                      char *err, size_t errlen)
{
    const MoopNode *node = &ast->nodes[idx];
    switch (node->kind) {
    case MOOP_NODE_WORD: {
        if (current_param != NULL &&
            same_word(current_param, node->start, node->len)) {
            *out = current_arg;
            return true;
        }
        Binding *b = env_find(node->start, node->len);
        if (b == NULL) {
            snprintf(err, errlen, "unknown name '%.*s'",
                     (int)node->len, node->start);
            return false;
        }
        *out = b->value;
        return true;
    }
    case MOOP_NODE_RECEIVER:
        *out = current_receiver;
        return true;
    case MOOP_NODE_BIRTH: {
        MoopValue from;
        if (!eval_node(ast, node->left, &from, err, errlen))
            return false;
        if (from.kind != MOOP_VAL_PROTO) {
            snprintf(err, errlen, "births come from protos");
            return false;
        }
        MoopProto *child = birth_proto(from.proto);
        if (child == NULL) {
            snprintf(err, errlen, "out of memory");
            return false;
        }
        *out = (MoopValue){ .kind = MOOP_VAL_PROTO, .proto = child };
        return true;
    }
    case MOOP_NODE_NUMBER:
        /* the parser has already read it; read again for the value */
        *out = (MoopValue){ .kind = MOOP_VAL_NUMBER };
        return moop_number_read(node->start, node->len, &out->number,
                                err, errlen);
    case MOOP_NODE_TRUTH:
        *out = (MoopValue){ .kind = MOOP_VAL_BOOL, .truth = node->len == 4 };
        return true;
    case MOOP_NODE_SEND:
        return eval_send(ast, node, out, err, errlen);
    case MOOP_NODE_TELL:
        return eval_tell(ast, node, out, err, errlen);
    case MOOP_NODE_INHERIT: {
        MoopValue child, parent;
        if (!eval_node(ast, node->left, &child, err, errlen) ||
            !eval_node(ast, node->right, &parent, err, errlen))
            return false;
        if (child.kind != MOOP_VAL_PROTO || parent.kind != MOOP_VAL_PROTO) {
            snprintf(err, errlen, "inheritance relates protos");
            return false;
        }
        *out = (MoopValue){ .kind = MOOP_VAL_BOOL,
                            .truth = child.proto->parent == parent.proto };
        return true;
    }
    case MOOP_NODE_BIJECT: {
        MoopValue l, r;
        if (!eval_node(ast, node->left, &l, err, errlen) ||
            !eval_node(ast, node->right, &r, err, errlen))
            return false;
        if (l.kind == MOOP_VAL_PROTO && r.kind == MOOP_VAL_PROTO) {
            moop_exchange(&l.proto->core, &r.proto->core);
            *out = l; /* the left body, so pipelines continue */
            return true;
        }
        MoopValue *num = NULL, *body = NULL;
        if (l.kind == MOOP_VAL_NUMBER && r.kind == MOOP_VAL_PROTO) {
            num = &l; body = &r;
        } else if (l.kind == MOOP_VAL_PROTO && r.kind == MOOP_VAL_NUMBER) {
            num = &r; body = &l;
        }
        if (num != NULL) {
            unsigned long max = moop_encode_max(&body->proto->core);
            if (!moop_number_is_whole(num->number) || num->number.p < 0) {
                snprintf(err, errlen,
                         "an %zu-cell loop carries whole numbers from 0 to %lu",
                         body->proto->core.a.len, max);
                return false;
            }
            if ((uint64_t)num->number.p > max) {
                snprintf(err, errlen,
                         "an %zu-cell loop carries at most %lu",
                         body->proto->core.a.len, max);
                return false;
            }
            moop_encode_xor(&body->proto->core,
                            (unsigned long)num->number.p);
            *out = *body;
            return true;
        }
        snprintf(err, errlen,
                 "a bijection relates a value and a body, or two bodies");
        return false;
    }
    case MOOP_NODE_MIRROR: {
        MoopValue recv;
        if (!eval_node(ast, node->left, &recv, err, errlen))
            return false;
        if (recv.kind != MOOP_VAL_PROTO) {
            snprintf(err, errlen, "only protos host messages");
            return false;
        }
        *out = (MoopValue){ .kind = MOOP_VAL_BOOL, .truth = true };
        return teach_store(recv.proto, node, NULL, &ast->nodes[node->right],
                           NULL, 0, err, errlen);
    }
    case MOOP_NODE_IS: {
        if (node->right == -1) {
            /* the reader hands blocks to moop_eval_block; reaching this
             * inline means the body never arrived */
            snprintf(err, errlen, "the definition body is missing");
            return false;
        }
        const MoopNode *lhs = &ast->nodes[node->left];
        if (lhs->kind == MOOP_NODE_SEND || lhs->kind == MOOP_NODE_TELL)
            return eval_teach(ast, lhs, node->right, out, err, errlen);
        MoopValue value;
        if (!eval_node(ast, node->right, &value, err, errlen))
            return false;
        if (!env_bind(node->start, node->len, value)) {
            snprintf(err, errlen, "too many names");
            return false;
        }
        *out = value;
        return true;
    }
    }
    snprintf(err, errlen, "unreachable");
    return false;
}

bool moop_eval(const MoopAst *ast, MoopValue *out, bool *quiet,
               char *err, size_t errlen)
{
    reclaim();
    MoopNodeKind kind = ast->nodes[ast->root].kind;
    *quiet = kind == MOOP_NODE_IS || kind == MOOP_NODE_MIRROR;
    return eval_node(ast, ast->root, out, err, errlen);
}

bool moop_eval_block(const MoopAst *head, MoopAst **bodies, size_t nbodies,
                     size_t *at, char *err, size_t errlen)
{
    reclaim();
    const MoopNode *root = &head->nodes[head->root];
    const MoopNode *lhs = &head->nodes[root->left];
    if (at != NULL)
        *at = nbodies; /* the head's, unless a body line fails below */

    if (lhs->kind == MOOP_NODE_SEND || lhs->kind == MOOP_NODE_TELL) {
        MoopValue recv;
        if (!eval_node(head, lhs->left, &recv, err, errlen)) {
            free_bodies(bodies, nbodies);
            return false;
        }
        if (recv.kind != MOOP_VAL_PROTO) {
            free_bodies(bodies, nbodies);
            snprintf(err, errlen, "only protos host messages");
            return false;
        }
        const MoopNode *param;
        const MoopNode *msg = designated(head, lhs, &param);
        return teach_store(recv.proto, msg, param, NULL, bodies, nbodies,
                           err, errlen);
    }

    /* name block: evaluate the sequence now, the last value gets the name */
    MoopValue value = { .kind = MOOP_VAL_BOOL, .truth = false };
    for (size_t i = 0; i < nbodies; i++) {
        if (!eval_node(bodies[i], bodies[i]->root, &value, err, errlen)) {
            if (at != NULL)
                *at = i;
            free_bodies(bodies, nbodies);
            return false;
        }
    }
    free_bodies(bodies, nbodies);
    if (!env_bind(root->start, root->len, value)) {
        snprintf(err, errlen, "too many names");
        return false;
    }
    return true;
}
