# moop surface syntax

Design notes for the surface language. The pipeline is lex
(`src/lexer.{h,c}`) → parse (`src/parser.{h,c}`) → eval
(`src/eval.{h,c}`). `is`, `->`, and `<-` evaluate today (see status at
the end); `<->` does not, and says so.

Guiding principle: **minimalism through synergy and orthogonality** —
one grammar rule, a few operators with one non-overlapping job each, and
every construct must compound with the machine model rather than sit
beside it.

## The relational operators

Words are the canonical spellings (Quorum's evidence: words read better
than symbols, especially for newcomers); the arrows are exact aliases —
the lexer maps both to the same token, so there is one semantics with
two notations. The words are reserved and cannot name values or
messages.

| Word | Arrow | Reading | Symmetry | Layer |
|---|---|---|---|---|
| `ask` | `->` | message passing | asymmetric | user (irreversible) |
| `unask` | — | message passing, backwards | asymmetric | user (reversible effect only) |
| `inherits` | `<-` | lineage predicate | asymmetric | user (irreversible) |
| `mirrors` | `<->` | bijection | symmetric | system (reversible) |
| `is` | — | identity | asymmetric | binding |
| `a` / `an` | — | birth | prefix | generation (the bridge) |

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
  Two designator shapes, one meaning ("the left now denotes the right"):
  - `name is chain` — the right side evaluates now; the name denotes the
    value.
  - `receiver -> message is chain` — teaching. The right side is NOT
    evaluated; it is stored as a chain and evaluated at each send,
    addressed to the receiver (so delegated sends answer from the
    receiver's own body). Re-teaching replaces the chain. `generate` and
    `maybe` are innate and cannot be redefined — the interpreter says so.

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

## Running backwards: `unask`

`rex unask trick` runs the message `trick` backwards: the last chain
first, each chain from its right end to its left, every effect inverted.
It gives back the answer `ask` gave.

```
dog ask trick is
    mirrors 5
    ask maybe

rex ask trick        ; deposits 5, then draws
rex unask trick      ; returns the draw, then takes the 5 back out
```

Its derivation:

- **Forced by** causal closure. Every effect a body can feel is a
  reversible one, so the way back always existed; the language could not
  say it.
- **Compounds with** homoiconicity: a taught body is stored chains, so
  running it backwards is reading the same data from the other end.
  Nothing is logged. `mirrors` is its own inverse, `maybe` steps the core
  back, `value` and `inherits` have no effect to undo, and the way back
  through an `unask` is an `ask`.
- **Survives the deletion test**: no context says which way a message
  should run, so the direction needs a word. An innate `back` message is
  what dissolves instead: `rex unask maybe` already says it.

Rules:

- **Checked whole, then run.** A message that cannot run backwards is
  refused before anything moves, never left half undone.
- **Refused:** births (the child would outlive its own birth), operands
  that must be computed (`ask value mirrors box`; undoing needs the value
  before the chain that produced it is undone), and C-hosted messages (no
  chain to read).
- **It inverts the program, not a history.** `unask` undoes an `ask` when
  the bodies, names, and teachings involved are as that `ask` left them.
  With no earlier `ask`, it runs into the past the present state implies,
  and asking then returns.
- There is no arrow alias, and `unask` cannot teach.

## Reversible code: `the`

`the lamp` is the receiver's message itself; `ask lamp` is its answer.
Mirroring one message with another exchanges what the two words mean:

```
light ask lamp is 1
light ask next is 2
light ask tick is
    the lamp mirrors the next
    ask lamp

light ask tick       ; 2
light ask tick       ; 1
light unask tick     ; 1
light unask tick     ; 2
```

Its derivation:

- **Forced by** the pair of axioms. On the tapes, code rewrites code and
  the rewrite can be undone. In the language, `is` rewrites and forgets.
  Only an exchange rewrites and loses nothing.
- **Compounds with** `mirrors`, which keeps its one meaning, and with
  `unask`, which needs no new rule to undo it.
- **Survives the deletion test**: `lamp` alone is a name and `ask lamp` is
  an answer, so pointing at the message needs a form of its own. The
  articles already divide the work: `a` introduces what is new, `the`
  points at what is there.

Rules:

- **An object changes only its own code.** `the lamp` is always the
  receiver's. To change another object, teach it a message that does so,
  and ask.
- **Words move, chains stay.** Swapping inherited messages changes what
  they mean for the receiver, not for the ancestor that was taught them.
  `is` teaches the word as it now stands.
- **A running message cannot be swapped**, directly or through others. The
  way back would start from other chains.
- **Refused:** messages nobody in the lineage was taught, innate and
  C-hosted ones, and `the lamp` anywhere but opposite another message.
- A message that swaps by unasking another cannot itself be unasked: the
  check reads that part in the wrong order to follow a swap.

This rearranges code a program already has. Writing new code from inside
a message is still open (see reflection, below).

## Chance: the noise port

`chance` is a name bound at startup, beside `world`. Noise enters moop
there and nowhere else.

```
chance ask maybe     ; a fresh answer
chance unask maybe   ; the same answer, given back
rex is a chance      ; rex is born with random tapes
rex ask value        ; so this is a random number, 0..255
```

Its derivation:

- **Forced by** determinism: every body descends from fixed tapes, so
  without a port every run is the same run, and `maybe` can only replay
  it.
- **Compounds with** what is already there: `ask` draws, `unask`
  undraws, birth randomizes a whole body. It adds one name and no
  grammar.
- **Survives the deletion test**: no arrangement of deterministic bodies
  can produce something from outside.

Rules:

- **Reversible.** The noise is a fixed tape with a moving head, computed
  from a seed, so going back finds the same answers and nothing is
  logged.
- **Replayable.** The operating system picks the seed; `moop --seed 42`
  fixes it, and the whole run with it.
- **No tapes.** `chance ask value` and `mirrors` on `chance` are refused.
  A proto born from it has ordinary tapes.
- **Not for secrets.** It suits games, simulations and sampling.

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
is `world`, so `ask generate` at the prompt births a proto from the
world. English drops the subject of imperatives; moop does the same.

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

## Blocks (pythonic whitespace)

An `is` with nothing after it opens an indented block — the definition
body follows, one chain per line, closed by a blank line:

```
animal ask mood is
    ask maybe

treasure is
    world ask generate
    42
```

A body is a *sequence*: chains evaluate in order and the last value
answers. Teaching designators store the sequence (deferred, receiver-
bound at each send); name designators evaluate it now and bind the last
value. Unindented body lines, empty bodies, and nested definitions are
refused with plain errors. The parser stays line-shaped — indentation
is handled entirely by the reader.

## Lexical rules

- Words: letters, digits, underscores; must start with a letter or
  underscore. Keywords (`is`, `ask`, `unask`, `inherits`, `mirrors`, `a`, `an`,
  `the`) are matched exactly, so `island`, `asked`, and `answer` stay words.
- Numbers: decimal digit runs.
- `<->` is matched before `<-` (longest match).
- A bare `-`, `<`, or any other stray character is a lex error: the
  interpreter reports it rather than guessing.

## Evaluation status

Implemented: `name is chain` (binds; definitions are quiet), teaching
(`receiver -> message is chain`, deferred body, implicit receiver,
delegation, override — moop is a working prototype-based OOP language),
the article (`a dog` births), `x unask message` (runs it
backwards), `x -> maybe` (observes the body), `child
<- parent` (lineage predicate), numbers, and the preopened `world`
(user-facing root proto, generated at startup through actor → system
root). Chains associate left: `p -> q -> r` is a pipeline. Dispatch
order: innate (`maybe`, `value`), then taught (walking the lineage),
then C-hosted tables.

`<->` is implemented for value↔body (XOR deposit) and body↔body
(exchange), and message↔message (`the lamp mirrors the next`);
`x -> value` decodes a body. Interpreter bodies carry 8-cell
A-loops: values 0..255.

Not implemented, and honestly erroring: number↔number bijections
(general invertible functions — `celsius <-> fahrenheit` — remain the
open design work), running files, reflection (reading a taught chain
back as a value).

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
- No creation word: the indefinite article births; `is` + article
  introduces, `is` alone aliases (see above).

## Open questions

- Running births and computed operands backwards. A birth would have to
  step the generator back and unmake the child; a computed operand needs
  proof that the body it was read from is not the one it was written to.

- General invertible functions under `<->` (`celsius <-> fahrenheit`):
  the primitive involutions exist (deposit, exchange); composing them
  into definable bijections is the next design step.
- Whether inheritance interacts with `<->` (bijective inheritance would be
  strange — flag if it ever seems tempting).
- Reflection: `is` stores chains as data, but the surface language
  cannot yet read one back (quote a chain, inspect a body, rewrite a
  teaching programmatically). The data is there; the mirror is missing.
- String and boolean literal forms; whether the logic operator words
  (and, or, nand, nor, xor) are keywords or ordinary messages.
