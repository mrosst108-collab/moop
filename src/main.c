#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include "eval.h"
#include "moop.h"
#include "parser.h"

/* Entry point for the moop interpreter.
 * The pipeline is lex -> parse -> eval; whatever a stage cannot do yet
 * is reported honestly (bijections, files) — nothing pretends to work. */

static void print_value(const MoopValue *v)
{
    switch (v->kind) {
    case MOOP_VAL_NUMBER: printf("%ld\n", v->number);              break;
    case MOOP_VAL_BOOL:   printf(v->truth ? "true\n" : "false\n"); break;
    case MOOP_VAL_PROTO:  printf("a proto\n");                     break;
    }
}

/* An `is` at the end of a line opens an indented block: the body
 * follows one chain per line and a blank line (or EOF) closes it. */
static void collect_block(const MoopAst *head_src)
{
    char line[1024];
    char err[128];
    MoopAst *bodies[MOOP_BODY_MAX];
    size_t n = 0;

    /* the head's lexemes live in the caller's line buffer, which the
     * loop below reuses — take an owned copy first */
    MoopAst *head = moop_ast_clone(head_src);
    if (head == NULL) {
        fprintf(stderr, "error: out of memory\n");
        return;
    }

    for (;;) {
        printf("....> ");
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin))
            break;
        line[strcspn(line, "\n")] = '\0';
        if (line[strspn(line, " \t")] == '\0')
            break; /* blank line closes the block */
        if (line[0] != ' ' && line[0] != '\t') {
            fprintf(stderr,
                    "error: expected an indented line or a blank line\n");
            goto out;
        }
        if (n == sizeof bodies / sizeof bodies[0]) {
            fprintf(stderr, "error: the definition body is too long\n");
            goto out;
        }

        MoopAst ast;
        const char *stmt = line + strspn(line, " \t");
        if (!moop_parse(stmt, &ast, err, sizeof err)) {
            fprintf(stderr, "error: %s\n", err);
            goto out;
        }
        if (ast.nodes[ast.root].kind == MOOP_NODE_IS) {
            fprintf(stderr, "error: definitions cannot nest (yet)\n");
            goto out;
        }
        bodies[n] = moop_ast_clone(&ast);
        if (bodies[n] == NULL) {
            fprintf(stderr, "error: out of memory\n");
            goto out;
        }
        n++;
    }

    if (n == 0) {
        fprintf(stderr, "error: the definition body is empty\n");
        goto out;
    }
    if (!moop_eval_block(head, bodies, n, err, sizeof err))
        fprintf(stderr, "error: %s\n", err);
    moop_ast_free(head);
    return;

out:
    while (n > 0)
        moop_ast_free(bodies[--n]);
    moop_ast_free(head);
}

static void interpret(const char *line)
{
    MoopAst ast;
    MoopValue value;
    bool quiet = false;
    char err[128];

    if (!moop_parse(line, &ast, err, sizeof err)) {
        fprintf(stderr, "error: %s\n", err);
        return;
    }
    const MoopNode *root = &ast.nodes[ast.root];
    if (root->kind == MOOP_NODE_IS && root->right == -1) {
        collect_block(&ast);
        return;
    }
    if (!moop_eval(&ast, &value, &quiet, err, sizeof err)) {
        fprintf(stderr, "error: %s\n", err);
        return;
    }
    if (!quiet)
        print_value(&value);
}

static void repl(void)
{
    char line[1024];
    printf("moop %s\n", MOOP_VERSION);
    printf("type \"quit\" to leave\n");
    for (;;) {
        printf("moop> ");
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin))
            break;
        line[strcspn(line, "\n")] = '\0';
        if (strcmp(line, "quit") == 0)
            break;
        if (line[strspn(line, " \t")] != '\0')
            interpret(line);
    }
}

/* The whole of `text` as a number, or false. */
static bool read_seed(const char *text, uint64_t *seed)
{
    uint64_t n = 0;
    if (*text == '\0')
        return false;
    for (; *text != '\0'; text++) {
        if (*text < '0' || *text > '9')
            return false;
        uint64_t digit = (uint64_t)(*text - '0');
        if (n > (UINT64_MAX - digit) / 10)
            return false;
        n = n * 10 + digit;
    }
    *seed = n;
    return true;
}

static bool outside_seed(uint64_t *seed)
{
    FILE *f = fopen("/dev/urandom", "rb");
    bool ok = f != NULL && fread(seed, sizeof *seed, 1, f) == 1;
    if (f != NULL)
        fclose(f);
    return ok;
}

int main(int argc, char **argv)
{
    uint64_t seed;
    if (argc == 2 && strcmp(argv[1], "--version") == 0) {
        printf("moop %s\n", MOOP_VERSION);
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--seed") == 0) {
        if (argc != 3 || !read_seed(argv[2], &seed)) {
            fprintf(stderr, "error: --seed takes one number, up to %ju\n",
                    (uintmax_t)UINT64_MAX);
            return 1;
        }
    } else if (argc > 1) {
        fprintf(stderr, "error: running files is not implemented yet\n");
        return 1;
    } else if (!outside_seed(&seed)) {
        fprintf(stderr, "error: no source of chance here; "
                        "choose one with --seed\n");
        return 1;
    }
    moop_eval_init(seed);
    repl();
    return 0;
}
