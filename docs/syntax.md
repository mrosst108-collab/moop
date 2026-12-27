# moop surface syntax

Design notes for the surface language. The pipeline is lex
(`src/lexer.{h,c}`) → parse (`src/parser.{h,c}`) → eval
(`src/eval.{h,c}`). Every operator evaluates today; the status at the
end says what does not.

Guiding principle: **minimalism through synergy and orthogonality** —
one grammar rule, operators with one non-overlapping job each, and
every construct must compound with the machine model rather than sit
beside it.

## Three relations, one lookup

The arrows are the three relations of the language. Each carries its own
obligation, and none can stand in for another:

| Relation | Obligation |
|---|---|
| `x -> m` message | find the chain and run it for the receiver |
| `x <- y` lineage | tell the truth about a birth; it never changes one |
| `x <-> y` bijection | be its own inverse, by gates |

`'s` is not a fourth relation. It is the first half of the message arrow:

```
x's m  =  find(x, m)
x -> m =  run(find(x, m), for x)
```

`find` is one function in the evaluator: x's own chain, else the nearest
ancestor's. Lineage decides where it looks, and `is` decides what it finds
there, by teaching or giving to the receiver alone. (`maybe`, `value` and
C-hosted messages have no chain, so asking answers them directly and `'s`
refuses them.)

`<->` stands apart. It acts on bodies, in system memory. Teaching, giving
and reading act on chains, in user memory, and are not reversible: teaching
a message again replaces what was there.

## The operators

Words are the canonical spellings (Quorum's evidence: words read better
than symbols, especially for newcomers); the arrows are exact aliases —
the lexer maps both to the same token, so there is one semantics with
two notations. The words are reserved and cannot name values or
messages.

| Word | Arrow | Reading | Symmetry | Layer |
|---|---|---|---|---|
| `ask` | `->` | message passing | asymmetric | user (irreversible) |
| `inherits` | `<-` | lineage predicate | asymmetric | user (irreversible) |
| `mirrors` | `<->` | bijection | symmetric | system (reversible) |
| `is` | — | identity | asymmetric | binding |
| `a` / `an` | — | birth | prefix | generation (the bridge) |
| `'s` | — | possession: the chain a message names, unrun | asymmetric | user |

`mirrors` earns its name: every bijection form is an involution, so
mirroring twice restores. The arrows wear the same information behavior
in their shape — the two-layer model surfacing in the syntax:

- **`x -> y` (message passing).** Flow reads left to right: x is sent to y.
  Sending is consumption; the receiver is free to forget. Irreversible, so
  it belongs to the user layer.
- **`child <- parent` (inheritance — decided: a lineage predicate).**
  Parents are fixed at generation and can never be rewired; `<-` asks
  "is parent my birth parent?" and evaluates to true/false. Reads
  naturally as a statement of standing fact ("child inherits from
  parent"), and facts that can't silently stop being true are what
  naturalism wants. Immutable parents also make delegation cycles
  impossible by construction — no cycle-detection machinery to carry
  (minimalism). To change behavior, generate a fresh proto and rebind
  names; lineage is physics, names are the mutable handle.
- **`x <-> y` (bijection).** An information-preserving, invertible relation,
  compiled to gate-layer constructions — the syntax's window onto the
  reversible core. Every implemented form is an **involution**: applying
  the same `<->` twice is the identity, so "bijective" is a tested fact.
  - `5 <-> box` (value ↔ body): XOR-encodes the number onto the body's
    loop A via gate-layer NOTs. Self-inverse — depositing and erasing are
    the same act. Values that don't fit are refused, never truncated
    (truncation would make `<->` lossy — the one thing it must never be).
  - `a <-> b` (body ↔ body): exchanges the two bodies' A-tapes via
    gate-layer SWAPs; causal marks travel with their bits.
  - Yields the (left) body, so pipelines continue: `5 <-> box -> value`.
  - The innate message `value` decodes loop A as binary (bit i = cell i):
    pure observation, the bridge shape with zero effect.
- **`name is thing` (asymmetric identity).** Definitional naming, written as
  the natural word rather than a symbol (naturalism: `is` reads aloud).
  Asymmetric: the name becomes a way to reach the thing; the thing is not
  altered and does not refer back. `is` is identity, not equality-testing.
  Three designator shapes, one meaning ("the left now denotes the right"):
  - `name is chain` — the right side evaluates now; the name denotes the
    value.
  - `receiver's message is chain` — giving. A name for a slot: the right
    side evaluates now, and must yield a chain (see the possessive below).
  - `receiver -> message is chain` — teaching. The right side is NOT
    evaluated; it is stored as a chain and evaluated at each send,
    addressed to the receiver (so delegated sends answer from the
    receiver's own body). Re-teaching replaces the chain. `maybe` and
    `value` are innate and cannot be redefined — the interpreter says so.

## Birth: the indefinite article (decided: no creation word)

There is no `generate`/`create`/`new`. Birth is grammar — the
indefinite article, used exactly as English uses it:

```
rex is dog       ; identity: rex names that very proto (an alias)
rex is a dog     ; membership: rex names a NEW proto generated from dog
a world          ; an anonymous birth
```

"Clark is Superman" versus "Clark is a reporter" — the article is how
English separates identity from instantiation, so `is` keeps one
meaning per *syntactic* form (no type-dependent behavior). This follows
Quorum's own precedent: Quorum has no `new`; declaration instantiates.
`a` and `an` are the same token — use whichever reads well. The article
applies to a single term; `a 5` is refused (births come from protos).
Underneath, a birth is still `moop_proto_generate`: tapes seeded from
the generator's reversible dynamics, deterministic, costing the
generator nothing irreversible.

## The receiver (decided: no keyword)

There is no `self`/`me` word. Every context has a **receiver**, and a
*headless chain* — one that begins with an operator — addresses it:

```
animal ask mood is
    ask maybe            ; an imperative: "ask maybe", addressed to
                         ; whoever was asked for mood
```

Inside a taught body the receiver is the object that was asked (even
when the message was found on an ancestor). At the top level the
receiver is the world: the REPL session is itself a body whose receiver
is `world`, so `ask maybe` at the prompt observes the world's own body.
English drops the subject of imperatives; moop does the same.

Known, accepted losses (revisit when messages take arguments): the
receiver cannot appear as the right operand of `inherits`, and a body
cannot answer with the receiver itself.

## Ubiquitous homoiconicity (decided)

Homoiconicity holds everywhere, but each layer keeps its code in its own
medium — nothing user-facing lives on the tapes:

- **System layer**: code is data *on the loops* — every cell is
  simultaneously instruction (control) and data (target).
- **User layer**: code is data *in RAM* — a taught message body is the
  same chain structure the parser produced, stored and evaluated on
  send. Lisp-style homoiconicity in the user medium.

The layer discipline is untouched: the two homoiconicities never share a
substrate, and the bridge shape (reversible effect inside, observation
outside) remains the only crossing.

## Reading and giving chains: the possessive

`dog ask size` runs a chain; `dog's size` is the chain. `cat's size is
dog's size` gives it to `cat`, where it answers for `cat`. Reading uses
the same lookup as asking, never touches the tapes, and yields a value
that prints as source. The derivation is in `docs/reflection.md`.

## Blocks (pythonic whitespace)

An `is` with nothing after it opens an indented block — the definition
body follows, one chain per line, closed by a blank line:

```
animal ask mood is
    ask maybe

treasure is
    a world
    42
```

A body is a *sequence*: chains evaluate in order and the last value
answers. Teaching designators store the sequence (deferred, receiver-
bound at each send); name designators evaluate it now and bind the last
value. Unindented body lines, empty bodies, and nested definitions are
refused with plain errors. So is an indented line when no block is open:
indentation has one meaning, and a body line left behind by a stray blank
line must not quietly run at the top level. The parser stays line-shaped — indentation
is handled entirely by the reader.

## Files

`moop prog.moop` runs a file. A file is not a new concept: it is the
same session as the REPL, read from disk — its receiver is `world`, bare
chains print their answers, and blocks open and close the same way (the
end of the file also closes one). Three things follow from nobody being
at the prompt:

- There are no prompts.
- `quit` is the prompt's way out, not a word of the language, so in a
  file it is an ordinary name. A file ends where it ends.
- The first error stops the file, reported as `path:line: error: ...`
  with exit status 1. Continuing would turn a mistake into an action.

## Lexical rules

- Words: letters, digits, underscores; must start with a letter or
  underscore. Keywords (`is`, `ask`, `inherits`, `mirrors`, `a`, `an`)
  are matched exactly, so `island`, `asked`, and `answer` stay words.
- Numbers: decimal digit runs.
- `<->` is matched before `<-` (longest match).
- `;` starts a comment, which runs to the end of the line. A line holding
  only a comment is skipped entirely: unlike a blank line, it does not
  close a block. Comments are for the reader of the source, so the
  session reader drops them before the lexer; they are never part of a
  stored chain.
- A bare `-`, `<`, or any other stray character is a lex error: the
  interpreter reports it rather than guessing.

## Evaluation status

Implemented: `name is chain` (binds; definitions are quiet), teaching
(`receiver -> message is chain`, deferred body, implicit receiver,
delegation, override — moop is a working prototype-based OOP language),
the article (`a dog` births), `x -> maybe` (observes the body), `child
<- parent` (lineage predicate), numbers, and the preopened `world`
(user-facing root proto, generated at startup through actor → system
root). Chains associate left: `p -> q -> r` is a pipeline. Dispatch
order: innate (`maybe`, `value`), then taught (walking the lineage),
then C-hosted tables.

`<->` is implemented for value↔body (XOR deposit) and body↔body
(exchange); `x -> value` decodes a body. Interpreter bodies carry 8-cell
A-loops: values 0..255.

Not implemented, and honestly erroring: number↔number bijections
(general invertible functions — `celsius <-> fahrenheit` — remain the
open design work), definitions nested inside blocks.

## Decisions

- Words are canonical, arrows are aliases: `ask`/`inherits`/`mirrors`
  are the same tokens as `->`/`<-`/`<->`, resolved in the lexer.
- Blocks are indentation-shaped: trailing `is` opens, blank line
  closes, bodies are sequences whose last value answers.
- Chains associate left (pipelines read naturally).
- `<-` is a predicate; parents are birth-fixed (see above).
- Ubiquitous homoiconicity is layered: user code is data in RAM, system
  code is data on tapes; nothing user-facing on the tapes (see above).
- No receiver keyword: headless chains address the receiver; the top
  level's receiver is the world (see above).
- The possessive names a chain; `ask` runs it (see above).
- No creation word: the indefinite article births; `is` + article
  introduces, `is` alone aliases (see above).

## Open questions

- General invertible functions under `<->` (`celsius <-> fahrenheit`):
  the primitive involutions exist (deposit, exchange); composing them
  into definable bijections is the next design step.
- Whether inheritance interacts with `<->` (bijective inheritance would be
  strange — flag if it ever seems tempting).
- Reflection beyond the possessive: building chains piece by piece,
  comparing them, listing what a proto was taught, quoting a chain
  without teaching it first.
- String and boolean literal forms; whether the logic operator words
  (and, or, nand, nor, xor) are keywords or ordinary messages.
