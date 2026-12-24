#ifndef MOOP_LORE_H
#define MOOP_LORE_H

#include <stdbool.h>
#include <stddef.h>
#include "parser.h"
#include "proto.h"

/* What a word can denote. */
typedef enum {
    MOOP_VAL_NUMBER,
    MOOP_VAL_BOOL,
    MOOP_VAL_PROTO,
} MoopValueKind;

typedef struct {
    MoopValueKind kind;
    long number;
    bool truth;
    MoopProto *proto;
} MoopValue;

/* Everything a program has said with `is`. One table, because `is` has
 * one meaning (the left now denotes the right) and two designators:
 *
 *   name is chain              owner NULL; denotes a value
 *   receiver ask word is chain owner = receiver; denotes stored chains
 *
 * The user layer is homoiconic in its own medium: a taught body is the
 * same data the parser produced, kept in RAM and run at each send.
 * Bodies change by reversible effects on tapes. Lore changes by `is`,
 * which replaces, and by swapping what two messages mean, which loses
 * nothing. The two are coupled at each send, never merged. */

#define MOOP_BODY_MAX 16

typedef struct MoopLore {
    struct MoopLore *next;
    const MoopProto *owner;
    char *word;
    size_t len;
    MoopValue value;
    MoopAst *chains[MOOP_BODY_MAX]; /* owned */
    size_t nchains;                 /* 0: nothing taught here */
    struct MoopLore *means;         /* whose chains answer this word: its
                                       own, until swapped */
} MoopLore;

/* Both are NULL if nothing was said. moop_lore_answer looks up the
 * lineage of whoever was asked. */
const MoopLore *moop_lore_named(const char *word, size_t len);
const MoopLore *moop_lore_answer(const MoopProto *asked,
                                 const char *word, size_t len);

/* Saying a thing again replaces it. Both return false only when memory
 * runs out; moop_lore_teach takes ownership of the chains either way. */
bool moop_lore_name(const char *word, size_t len, MoopValue value);
bool moop_lore_teach(const MoopProto *owner, const char *word, size_t len,
                     MoopAst **chains, size_t nchains);

/* Exchange what two words mean when `owner` is asked them. The words
 * move and the chains stay, so inherited messages can be swapped without
 * touching the ancestor. An involution. False when memory runs out. */
bool moop_lore_swap(const MoopProto *owner, const char *a, size_t alen,
                    const char *b, size_t blen);

/* For reclaiming bodies. Names are what keep a proto reachable; a
 * teaching holds nothing alive (its chains refer to things by name), so
 * it goes when its owner does. */
void moop_lore_each_named(void (*visit)(MoopProto *proto));
void moop_lore_forget_unreached(void);

void moop_chains_free(MoopAst **chains, size_t n);

#endif
