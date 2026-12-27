#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "eval.h"
#include "moop.h"
#include "parser.h"

/* Entry point for the moop interpreter.
 * The pipeline is lex -> parse -> eval, driven line by line. The REPL and
 * a file are the same session read from two places: a body whose receiver
 * is `world`. Only the prompts, the way out, and what an error means
 * differ. Whatever a stage cannot do yet is reported honestly. */

typedef struct {
    FILE *in;
    const char *path;   /* NULL at the REPL */
    unsigned long line; /* lines read so far */
} Reader;

/* Report an error; a file also says where. Always returns false. */
static bool complain(const Reader *r, unsigned long line, const char *msg)
{
    fflush(stdout); /* keep answers and errors in order */
    if (r->path != NULL)
        fprintf(stderr, "%s:%lu: ", r->path, line);
    fprintf(stderr, "error: %s\n", msg);
    return false;
}

typedef enum { READ_LINE, READ_END, READ_BAD } ReadResult;

/* Read the next line of code, without its comment or trailing blanks. A
 * line holding only a comment is skipped here, so it is not a blank line
 * and cannot close a block. A line that does not fit is refused, never
 * split in two. (moop has no strings, so any `;` starts a comment.) */
static ReadResult read_line(Reader *r, const char *prompt, char *buf,
                            int size)
{
    for (;;) {
        if (r->path == NULL) {
            printf("%s", prompt);
            fflush(stdout);
        }
        if (!fgets(buf, size, r->in)) {
            if (!ferror(r->in))
                return READ_END;
            complain(r, r->line + 1, strerror(errno));
            return READ_BAD;
        }
        r->line++;

        size_t len = strcspn(buf, "\n");
        if (buf[len] != '\n' && !feof(r->in)) {
            int c;
            while ((c = getc(r->in)) != '\n' && c != EOF)
                ;
            complain(r, r->line, "the line is too long");
            return READ_BAD;
        }

        len = strcspn(buf, ";\n");
        bool comment = buf[len] == ';';
        while (len > 0 && strchr(" \t\r", buf[len - 1]) != NULL)
            len--;
        buf[len] = '\0';
        if (len > 0 || !comment)
            return READ_LINE;
    }
}

static void print_value(const MoopValue *v)
{
    switch (v->kind) {
    case MOOP_VAL_NUMBER: printf("%ld\n", v->number);              break;
    case MOOP_VAL_BOOL:   printf(v->truth ? "true\n" : "false\n"); break;
    case MOOP_VAL_PROTO:  printf("a proto\n");                     break;
    case MOOP_VAL_CHAIN:
        for (size_t i = 0; i < v->chain->count; i++) {
            moop_ast_print(v->chain->lines[i], stdout);
            putchar('\n');
        }
        break;
    }
}

/* An `is` at the end of a line opens an indented block: the body
 * follows one chain per line and a blank line (or EOF) closes it. */
static bool collect_block(Reader *r, const MoopAst *head_src)
{
    char line[1024];
    char err[128];
    MoopAst *bodies[MOOP_CHAIN_MAX];
    size_t n = 0;
    unsigned long opened = r->line;
    ReadResult got;

    /* the head's lexemes live in the caller's line buffer, which the
     * caller reuses — take an owned copy first */
    MoopAst *head = moop_ast_clone(head_src);
    if (head == NULL)
        return complain(r, opened, "out of memory");

    while ((got = read_line(r, "....> ", line, sizeof line)) == READ_LINE) {
        const char *stmt = line + strspn(line, " \t");
        if (*stmt == '\0')
            break; /* blank line closes the block */
        if (stmt == line) {
            complain(r, r->line, "expected an indented line or a blank line");
            goto out;
        }
        if (n == sizeof bodies / sizeof bodies[0]) {
            complain(r, r->line, "the definition body is too long");
            goto out;
        }

        MoopAst ast;
        if (!moop_parse(stmt, &ast, err, sizeof err)) {
            complain(r, r->line, err);
            goto out;
        }
        if (ast.nodes[ast.root].kind == MOOP_NODE_IS) {
            complain(r, r->line, "definitions cannot nest (yet)");
            goto out;
        }
        bodies[n] = moop_ast_clone(&ast);
        if (bodies[n] == NULL) {
            complain(r, r->line, "out of memory");
            goto out;
        }
        n++;
    }
    if (got == READ_BAD)
        goto out;
    if (n == 0) {
        complain(r, opened, "the definition body is empty");
        goto out;
    }

    bool ok = moop_eval_block(head, bodies, n, err, sizeof err);
    if (!ok)
        complain(r, opened, err);
    moop_ast_free(head);
    return ok;

out:
    while (n > 0)
        moop_ast_free(bodies[--n]);
    moop_ast_free(head);
    return false;
}

/* Interpret one top-level line. Indentation belongs to blocks, so an
 * indented line here is a body line whose block has already closed. */
static bool interpret(Reader *r, const char *line)
{
    if (line[0] == ' ' || line[0] == '\t')
        return complain(r, r->line,
                        "this line is indented, but no block is open");

    MoopAst ast;
    MoopValue value;
    bool quiet = false;
    char err[128];

    if (!moop_parse(line, &ast, err, sizeof err))
        return complain(r, r->line, err);
    const MoopNode *root = &ast.nodes[ast.root];
    if (root->kind == MOOP_NODE_IS && root->right == -1)
        return collect_block(r, &ast);
    if (!moop_eval(&ast, &value, &quiet, err, sizeof err))
        return complain(r, r->line, err);
    if (!quiet)
        print_value(&value);
    return true;
}

/* Run a session to its end. The REPL survives errors, since someone is
 * there to answer them; a file stops at the first one. */
static bool session(Reader *r)
{
    bool repl = r->path == NULL;
    char line[1024];
    ReadResult got;

    while ((got = read_line(r, "moop> ", line, sizeof line)) != READ_END) {
        if (repl && got == READ_LINE && strcmp(line, "quit") == 0)
            break;
        bool ok = got == READ_LINE &&
                  (line[0] == '\0' || interpret(r, line));
        if (!ok && (!repl || ferror(r->in)))
            return false;
    }
    return true;
}

int main(int argc, char **argv)
{
    Reader r = { .in = stdin };

    if (argc > 2) {
        fprintf(stderr, "usage: moop [file]\n");
        return 1;
    }
    if (argc == 2) {
        if (strcmp(argv[1], "--version") == 0) {
            printf("moop %s\n", MOOP_VERSION);
            return 0;
        }
        r.path = argv[1];
        r.in = fopen(r.path, "r");
        if (r.in == NULL) {
            fprintf(stderr, "error: cannot open %s: %s\n", r.path,
                    strerror(errno));
            return 1;
        }
    } else {
        printf("moop %s\n", MOOP_VERSION);
        printf("type \"quit\" to leave\n");
    }

    moop_eval_init();
    bool ok = session(&r);
    if (r.in != stdin)
        fclose(r.in);
    return ok ? 0 : 1;
}
