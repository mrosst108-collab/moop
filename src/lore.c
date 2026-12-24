#include <stdlib.h>
#include <string.h>
#include "lore.h"

static MoopLore *lore;

static MoopLore *find(const MoopProto *owner, const char *word, size_t len)
{
    for (MoopLore *l = lore; l != NULL; l = l->next)
        if (l->owner == owner && l->len == len &&
            memcmp(l->word, word, len) == 0)
            return l;
    return NULL;
}

static MoopLore *find_or_add(const MoopProto *owner,
                             const char *word, size_t len)
{
    MoopLore *l = find(owner, word, len);
    if (l != NULL)
        return l;
    l = calloc(1, sizeof *l);
    char *copy = malloc(len);
    if (l == NULL || copy == NULL) {
        free(l);
        free(copy);
        return NULL;
    }
    memcpy(copy, word, len);
    l->owner = owner;
    l->word = copy;
    l->len = len;
    l->means = l;
    l->next = lore;
    return lore = l;
}

void moop_chains_free(MoopAst **chains, size_t n)
{
    for (size_t i = 0; i < n; i++)
        moop_ast_free(chains[i]);
}

const MoopLore *moop_lore_named(const char *word, size_t len)
{
    return find(NULL, word, len);
}

const MoopLore *moop_lore_answer(const MoopProto *asked,
                                 const char *word, size_t len)
{
    for (const MoopProto *p = asked; p != NULL; p = p->parent) {
        const MoopLore *l = find(p, word, len);
        if (l == NULL)
            continue;
        if (l->means->nchains > 0)
            return l->means;
        word = l->means->word; /* ask the parent for what it means here */
        len = l->means->len;
    }
    return NULL;
}

bool moop_lore_swap(const MoopProto *owner, const char *a, size_t alen,
                    const char *b, size_t blen)
{
    MoopLore *x = find_or_add(owner, a, alen);
    MoopLore *y = find_or_add(owner, b, blen);
    if (x == NULL || y == NULL)
        return false;
    MoopLore *meant = x->means;
    x->means = y->means;
    y->means = meant;
    return true;
}

bool moop_lore_name(const char *word, size_t len, MoopValue value)
{
    MoopLore *l = find_or_add(NULL, word, len);
    if (l == NULL)
        return false;
    l->value = value;
    return true;
}

bool moop_lore_teach(const MoopProto *owner, const char *word, size_t len,
                     MoopAst **chains, size_t nchains)
{
    MoopLore *l = find_or_add(owner, word, len);
    if (l == NULL) {
        moop_chains_free(chains, nchains);
        return false;
    }
    l = l->means;
    moop_chains_free(l->chains, l->nchains);
    memcpy(l->chains, chains, nchains * sizeof *chains);
    l->nchains = nchains;
    return true;
}

void moop_lore_each_named(void (*visit)(MoopProto *proto))
{
    for (MoopLore *l = lore; l != NULL; l = l->next)
        if (l->owner == NULL && l->value.kind == MOOP_VAL_PROTO)
            visit(l->value.proto);
}

void moop_lore_forget_unreached(void)
{
    for (MoopLore **at = &lore; *at != NULL;) {
        MoopLore *l = *at;
        if (l->owner == NULL || l->owner->reached) {
            at = &l->next;
            continue;
        }
        *at = l->next;
        moop_chains_free(l->chains, l->nchains);
        free(l->word);
        free(l);
    }
}
