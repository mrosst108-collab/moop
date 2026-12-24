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

The core can also forget, in one explicit way: pruning zeroes cells that
took part in nothing through a full alignment cycle. The interpreter does
not prune the bodies of live protos, because that could change their
values and break running backwards. It forgets whole bodies instead: once
no name leads to a proto, directly or through a descendant, the system
reclaims it, and no program can tell.

Around that core sit two segregated memory systems with matching operator
layers: gate-based system memory driven by reversible operators (NOT, CNOT,
CCNOT, SWAP), and conventional user-facing RAM driven by irreversible ones
(AND, OR, NAND, NOR, XOR). MAYBE is the bridge between the
layers: an unpredictable-looking but replayable truth value drawn from the
reversible core. See [docs/model.md](docs/model.md) for the wiring and open
design questions.

The tapes run programs of their own: each pair of cells is an instruction
to a bit travelling the loops, which rewrites the pair as it passes.
[docs/tape.md](docs/tape.md) has the instruction table and programs,
including a half adder and one that rewrites itself.

## Building

```sh
make        # builds build/moop
make test   # runs the smoke tests
make clean
```

Requires a C compiler with C23 support (`-std=c23`, or `-std=c2x` on older
compilers such as GCC 13 — the Makefile detects which one to use).

## Status

The first slice of the language runs. Four relational operators — `->`
message passing, `<-` lineage, `<->` bijection, `is` naming (see
[docs/syntax.md](docs/syntax.md)) — whose shapes mirror the machine:
one-way arrows forget, the two-way arrow is reversible. `unask` runs a
message backwards, restoring what `ask` changed.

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

Prototype-based OOP works: teach a message with `receiver -> message is
chain` (the body is stored as a chain — code as data — and runs at each
send addressed to the receiver — headless chains like `ask maybe` speak to it), delegate up the lineage,
override in children.

`the` points at a message itself, so a message can exchange two others
(`the lamp mirrors the next`), and `unask` puts them back: code that
changes code, reversibly.

`chance` is the noise port: `chance ask maybe` gives a fresh answer,
`chance unask maybe` gives it back, and `rex is a chance` is born with
random tapes. `moop --seed 42` replays a run. It is not for secrets.

`world` is the user-facing root proto, generated at startup by the system
actor through the system root. `maybe` draws a replayable truth from a
proto's reversible body; `value` decodes a body's loop A as a number. `<->` compiles to real gates and every form is an
involution — the same `<->` twice is the identity (5 XOR-deposited onto
181 gives 176; deposited again, 181 returns). General invertible
functions under `<->` are the next open problem, and the interpreter
says so rather than pretending.
