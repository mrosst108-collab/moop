# Reflection: the possessive

Asking runs a message. The possessive names the chain behind it:

```
dog is a world
dog ask size is ask value

dog ask size                ; runs the chain: 181
dog's size                  ; the chain itself: ask value

cat is a world
cat's size is dog's size    ; cat now has the same chain
cat ask size                ; cat's own value: 52
```

The possessive is one operator (`'s`) with one kind of value (a chain).
A chain can be printed, named, and given to another proto.

## What forces it

moop holds that user code is data: a taught body is stored as the
structure the parser produced, but only the interpreter could see that
data. Without the possessive, a program can write a chain and run it but
never hold one, so for the programmer the axiom is not true.

The gap also has a practical cost. One proto could take on another's
behavior only through the lineage, which is fixed at birth. The nearest
attempt means something else:

```
cat ask size is dog ask size
cat ask size                ; 181: dog's value, not cat's
```

This stores a chain that asks `dog`, so `dog` is the receiver.

## Reading: `dog's size`

`X's M` selects the chain that `X ask M` would run, without running it.
There is one lookup, and asking and the possessive share it, so reading
can never describe a different language from the one that runs. The
possessive is half of the message arrow, not a relation of its own.

- **It has no effect.** `dog ask mood` may step the reversible core
  through `maybe`. `dog's mood` never touches a tape.
- **It follows the lineage**, as asking does. If `rex` is a dog with no
  `size` of its own, `rex's size` is the chain `dog` was taught. It shows
  what would run, not who owns it.
- **It is a snapshot.** Teaching `dog` a new `size` later does not change
  a chain already read.
- **It refuses what has no chain.** `maybe` and `value` are innate, and
  C-hosted messages are not chains. Each gets a plain error.

It joins the other operators in the one grammar rule, associating left:

```
chain := [term] (op term)*      's is an op
```

So `rex ask friend's size` reads as "ask rex for friend; that one's
size". A chain may begin with an operator, so `'s size` addresses the
receiver, with no extra rule.

## Giving: `cat's size is dog's size`

`is` already has two forms. A name evaluates its right side now; a
message stores its right side unevaluated. The possessive is a name, so
it follows the first form: the right side evaluates now, and `cat` is
taught the chain that results. As with all teaching, only `cat` changes:
a chain that `cat` inherited is shadowed, never altered in the ancestor.

Only a chain can be given. `cat's size is 9` is refused, with an error
that suggests `cat ask size is 9`.

## The value: a chain

- It is the whole taught body: one line, or a block's sequence of lines.
- It prints as source, one chain per line, using the word operators.
  Chains associate left and every right operand is a single term, so the
  text never needs parentheses. Teaching the printed text gives back the
  same structure. Comments are not part of a chain and do not appear.
- It is immutable, so giving shares it rather than copying it, and nobody
  can tell the difference. It lives in RAM. Nothing goes on the tapes, so
  `mirrors` refuses it.
- It has no messages, is not a proto, and cannot be born from or asked.
- There is no operator to run one. Give it to a proto and ask.

## What it compounds with

- **The implicit receiver.** Stored chains name no owner, so a chain read
  from one proto works on another. A `self` bound to its owner would have
  needed rewriting.
- **Fixed parents.** Lineage stays physics; behavior can still be shared
  across it, one message at a time.
- **Files.** Printed chains are valid source.

## The deletion test

Could an existing form cover this?

- **`dog ask size` on the right of `is`.** It already means "run it".
  Making it sometimes mean "read it" gives one form two meanings.
- **An innate message, such as `dog ask source`.** This needs no grammar
  and is the strongest rival. But messages take no arguments, so it can
  only return everything `dog` was taught, as a listing. It cannot pick
  one chain or give it to another proto.
- **A proto that holds the chain.** This avoids a new kind of value. But
  every proto is born from a generator and has a reversible body, and
  this one would have a body with no purpose.
- **A word, such as `size of dog`.** It reads well but runs right to left,
  against every other chain, and `size` is not a name on its own.

None covers the uses without ambiguity, so the possessive earns its place.

## Costs

- One more operator, with no word spelling.
- A second way to teach. `cat ask size is ...` writes a new chain;
  `cat's size is ...` gives an existing one. The difference must be taught
  early, because `cat ask size is dog ask size` looks similar.
- `a dog's size` applies the article to `dog` alone, so it births an
  unused proto on the way. This is harmless but wasteful.
- That the possessive reads naturally is a judgment from English. It has
  not been tested with learners.

## Left out

Building chains piece by piece, comparing them, listing what a proto was
taught, and quoting a chain without teaching it first. Each needs its own
case.

## Where it lives

- **Lexer:** `'s` is a token when no letter, digit or underscore follows.
  Any other `'` is an error.
- **Parser:** one operator, one designator on the left of `is`, and
  `moop_ast_print`, which writes a chain as source.
- **Evaluator:** `find_chain` is the one lookup. A taught message holds a
  shared `MoopChain`, kept for the session as protos are, so a chain in
  hand never dangles. Each line costs about 2 KB.
