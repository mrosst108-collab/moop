# moop

moop is a new programming language. Its implementation is written in C23.

moop is a [derived language](docs/derivation.md): constructs are derived
from a small set of axioms — and derived *away* when a uniform rule
covers them — rather than added feature by feature. Two influences
anchor the axioms:

- **Naturalism**, in the spirit of Quorum (Andreas Stefik): syntax that reads
  naturally and favors learnability, with design choices grounded in evidence
  about how people actually read and write code.
- **Minimalism**, in the spirit of Io (Steve Dekorte): a tiny core with few
  concepts, kept simple enough to hold in your head — implementation included.

## The core model

moop's central primitive is a **CCNOT (Toffoli) gate connected to two
counter-rotating circular Turing tapes**. The tapes are reversible *and*
homoiconic, and the pair is synergistic: the gate fires symmetrically into
both loops, so there is no designated program tape — code rewrites code —
while every tick remains exactly invertible. The system is causally closed:
running any state backward recovers the program that produced it.

The loops can prune: cells that stay causally unrelated to the rest of the
state through a full alignment cycle are discarded at the epoch boundary —
the machine's single, explicit act of forgetting.

**These are properties of the core, shown by its C tests.** A moop
program reaches the core through four things only: births, `maybe`,
`value` and `mirrors`. In 0.12.0 it cannot run a body backward, and no
body is pruned during a session. The core is also one fixed circuit
applied again and again: CCNOT is a universal gate, but it has not been
shown that this machine can be programmed.
[docs/model.md](docs/model.md) says what the core is and what a program
reaches.

Around that core sit two segregated memory systems with matching operator
layers: gate-based system memory driven by reversible operators (NOT, CNOT,
CCNOT, SWAP), and conventional user-facing RAM driven by irreversible ones
(AND, OR, NAND, NOR, XOR, MAYBE). MAYBE is the one bridge between the
layers: a deterministic, replayable observation of the reversible core,
and not a source of randomness. See [docs/model.md](docs/model.md) for
the wiring and open design questions.

**The language, described:** [docs/language.md](docs/language.md), a
single readable description of moop 0.12.0, whose examples all run as
written.

## Building

```sh
make        # builds build/moop
make test   # runs the smoke tests
make clean
```

```sh
./build/moop                           # the REPL
./build/moop tests/programs/pets.moop  # run a file
```

Numbers are exact rationals (`9/5`, `-7`), and `true` and `false` are
literals; `2/3 equals 4/6` is `true`. Numbers answer `plus`, `minus`,
`times` and `over`, exactly and from left to right:
`100 times 9/5 plus 32` is 212, and `2 plus 3 times 4` is 20. Teach one
direction, and `world celsius mirrors fahrenheit` derives the other.

A file is a session without the banner and the prompts: each statement
that is not a definition prints its value. A file stops at its first
error, named by file and line, and exits with status 1. A line that
begins with `;` is a comment; it leaves an open block open.

Requires a C compiler with C23 support (`-std=c23`, or `-std=c2x` on older
compilers such as GCC 13 — the Makefile detects which one to use).

## Status

The first slice of the language runs. Four relational operators — `->`
message passing, `<-` lineage, `<->` bijection, `is` naming (see
[docs/syntax.md](docs/syntax.md)) — whose shapes mirror the machine:
one-way arrows forget, the two-way arrow is reversible.

```
moop> animal is a world
moop> animal ask mood is
....>     ask maybe
....>
moop> cat is an animal
moop> cat ask mood is 9
moop> dog is an animal
moop> dog ask mood
false
moop> cat ask mood
9
moop> dog inherits animal
true
moop> box is a world
moop> box ask value
52
moop> 5 mirrors box
a proto
moop> box ask value
49
moop> 5 mirrors box
a proto
moop> box ask value
52
```

Words are the canonical operators (`ask`, `inherits`, `mirrors`, `is`);
the arrows `->`, `<-`, `<->` are exact aliases. The indefinite article
is birth: `cat is an animal` introduces a new proto generated from
`animal`, while `alias is animal` (no article) names the same one —
exactly the identity/membership distinction English draws. There is no
creation keyword. A trailing `is` opens an indented block; a blank line
closes it.

Messages can take something (0.8.0): the message stands where an
operator stands, and the teaching names what it takes.

```
moop> box is a world
moop> box add n is mirrors n
moop> box ask value
181
moop> box add 5 ask value
176
moop> c is a world
moop> t is c inherits world
moop> t and t
true
```

Prototype-based OOP works: teach a message with `receiver -> message is
chain` (the body is stored as a chain — code as data — and runs at each
send addressed to the receiver — headless chains like `ask maybe` speak to it), delegate up the lineage,
override in children.

`world` is the user-facing root proto, generated at startup by the system
actor through the system root. `maybe` draws a replayable truth from a
proto's reversible body; `value` decodes a body's loop A as a number. `<->` compiles to real gates and every form is an
involution — the same `<->` twice is the identity (5 XOR-deposited onto
181 gives 176; deposited again, 181 returns). General invertible
functions under `<->` are the next open problem, and the interpreter
says so rather than pretending.

## Licence

MIT (`LICENSE`): anyone may use, change and share moop, keeping the
copyright and licence notice. `related/selvage` carries its own
`LICENSE`, with the same terms.
