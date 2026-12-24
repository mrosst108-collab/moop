# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

moop is a new programming language implemented in C23. Two influences anchor every design decision:

- **Naturalism** (Quorum, Andreas Stefik): syntax should read naturally and favor learnability; prefer design choices backed by evidence about how people read and write code.
- **Minimalism** (Io, Steve Dekorte): a tiny core with few concepts. Resist adding features, concepts, or implementation machinery — the whole language and its implementation should stay small enough to hold in your head.

When making language or implementation decisions, weigh them against both principles. If a change adds a concept, it needs to earn its place.

**We optimize for minimalism through synergy and orthogonality.** Every feature must compound with the rest of the design (synergy: reversibility × homoiconicity = causal closure; pruning × homoiconicity = GC and dead-code elimination as one operation) and own exactly one non-overlapping job (orthogonality: generation is who-made-you, inheritance is whom-you-defer-to, names are the only mutable handle). A feature that duplicates another's role, or that doesn't multiply the value of what's already there, doesn't get in.

**moop is a derived language** (`docs/derivation.md` — read it before proposing features). Constructs are derived from the axioms, never added by fiat, and they are *derived away* when a uniform rule covers them (`self` → headless chains; `generate` → the article). Apply the **deletion test** to every proposal: a construct is redundant iff a uniform contextual rule covers all its uses without creating silence (mistakes becoming actions) or ambiguity (one form, two meanings). A proposal must name what forces it, what it compounds with, and why the deletion test doesn't dissolve it. When an axiom and the implementation conflict, the implementation loses. Borrowings from Quorum/Io must be re-derivable in moop's own terms, not copied on authority.

## The computational core

The central primitive is a **CCNOT (Toffoli) gate connected to two counter-rotating circular Turing tape loops** (`src/tapeloop.{h,c}`, design notes in `docs/model.md`). Loop A rotates forward, loop B backward; each tick the gate fires symmetrically (controls = cells under both heads, driving two CCNOTs that target the next cell of *each* loop) and then the loops rotate.

**Reversibility and homoiconicity are the load-bearing invariants, and they work as a pair** (causal closure: the state alone determines future *and* past, and running backward recovers the program that produced any state — see `docs/model.md`).

- *Reversibility*: the two CCNOTs share controls and write distinct targets, so each tick is self-inverse before rotation; `moop_core_step_back()` must exactly undo `moop_core_step()` — `tests/test_core.c` enforces this with a full-cycle round-trip. Each loop needs ≥ 2 cells or its target aliases a control and reversibility breaks (asserted in `moop_core_init`).
- *Homoiconicity*: no loop may become a read-only "program tape" — both loops must remain writable by execution (the symmetric targets guarantee this; the tests assert both loops are transformed). Code and data are the same substrate by design.

Any change to the core (wiring, gate placement, tape encoding) must preserve both properties and keep those tests passing.

**Causal pruning is the one sanctioned exception.** Cells are marked into the causal web when they participate in an actual firing; `moop_core_prune()` zeroes unmarked (causally inert) cells — whose values are provably independent of the rest of the state — and `moop_core_run()` auto-prunes at each epoch boundary (`lcm(len_a, len_b)` ticks). Pruning is explicit, irreversible, and resets the causal epoch: the round-trip guarantee holds *between* prunes, never across them. Marks/ticks are heuristic metadata, not reversible state. Don't add any other information-losing path to the core. The interpreter never prunes the cells of live bodies (it would change values and break `unask`); it prunes whole bodies instead: `reclaim()` in `src/eval.c` frees protos no name leads to, between statements only, and user code can neither trigger nor observe it. Anything new that can hold a proto across statements must be made a root there.

The gate wiring is an initial design and expected to iterate — keep wiring decisions confined to `src/tapeloop.c` and update `docs/model.md` when they change.

## Two memories, two logics (segregation)

The machine has two memory systems and two operator layers, and the boundary between them is a hard rule:

- **System layer** — gate-based memory (the tape loops) operated on only by the reversible gates in `src/gates.{h,c}`: NOT, CNOT, CCNOT, SWAP. All self-inverse; never touch RAM from this layer.
- **User layer** — conventional byte-addressable RAM (`src/ram.{h,c}`) operated on by the irreversible logic in `src/logic.{h,c}`: AND, OR, NAND, NOR, XOR. These consume values and forget; never write system memory from this layer (`logic.h` does not include `tapeloop.h`, so it cannot name a tape — keep it that way).
- **Bridging has exactly one sanctioned shape** — reversible effect inside, irreversible observation outside. MAYBE (`src/bridge.{h,c}`, with the value encoding) is the primitive bridge: it steps the reversible core once and observes the cell under loop A's head, deterministic given the same tapes. **Actors** (`src/actor.{h,c}`) generalize that shape into the object model: an actor's body is a reversible core (so actors inherit reversibility and homoiconicity from the substrate, not from each other), and its surface is a table of hosted, irreversible, user-facing messages. Actors are non-hereditary — message lookup is strictly local, a miss never delegates, and `<-` has no meaning for them. Handlers receive only the body (`MoopCore *`) and may act on it only via reversible operations and observation. Actors and protos share one hosted table, `MoopSurface`; only the lookup differs (local vs. delegating). Don't add cross-layer paths of any other shape without updating `docs/model.md` and the tests.

## Protos: generation vs. inheritance

The object ladder (`src/proto.{h,c}`): the system-facing actor generates the system-facing root proto → which generates user-facing root protos → which generate protos, all the way down. Two relations, kept strictly apart:

- **Generation** (who made you) is the only downward system→user path. It seeds the child's tapes via MAYBE draws from the generator's dynamics — deterministic, and reversible for the generator (tests assert the generator can step back to before the birth). Every generated body is a core on the substrate, so all protos inherit reversibility and homoiconicity *by construction*.
- **Inheritance/delegation** (whom you defer to, `<-`) walks parent links among user-facing protos only; the original receiver stays the one addressed. It never crosses the layer boundary: user roots have no parent; nothing delegates into the system root or the actor.

Preserve both rules when extending the object model: generation may cross the boundary (in that one shape); delegation never does.

When adding operators, put them in the layer that matches their information behavior: if it loses information it cannot be a gate; if it's self-inverse it belongs in `gates.{h,c}` and must be covered by a self-inverse test in `tests/test_core.c`.

## Commands

```sh
make          # build the interpreter to build/moop
make test     # build, then run tests/run_tests.sh against build/moop
make exhaustive  # check every 8x13 core configuration (under a minute); run after any wiring change
make clean    # remove build/
./build/moop            # start the REPL ("quit" exits)
./build/moop --seed 42  # start the REPL with a fixed seed for `chance`
./build/moop --version  # print version
```

There is no separate lint step; the build uses `-Wall -Wextra -Wpedantic` and warnings should be treated as errors to fix.

## Toolchain notes

- The Makefile probes the compiler and uses `-std=c23` when supported, falling back to `-std=c2x` (GCC 13, the compiler in this environment, only knows `c2x`). Both mean C23; write C23 code.
- Tests come in three parts, all run by `make test`: `tests/test_core.c` (C unit tests linked against everything in `src/` except `main.c`, built to `build/test_core`), `tests/test_tape.c` (tape programs, linked the same way; `build/test_tape --trace` must match `tests/tape_traces.txt`, so regenerate and read the diff when a program is added) and `tests/run_tests.sh` (POSIX-sh smoke tests against the binaries, using the `check` expected-vs-actual helper). Add C tests for core semantics, `check` lines for CLI behavior.

## Structure and state

- `src/` — interpreter sources. All `.c` files in `src/` are compiled and linked into the single `moop` binary (`src/moop.h` holds the version constant). `src/tapeloop.{h,c}` is the computational core; `src/gates.{h,c}` the reversible operators; `src/logic.{h,c}` the irreversible operators; `src/ram.{h,c}` user-facing memory; `src/noise.{h,c}` the noise port behind `chance`; `src/actor.{h,c}` the actor runtime; `src/proto.{h,c}` the generative proto hierarchy; `src/bridge.{h,c}` everything the user layer can do to a body (MAYBE and the value encoding); `src/lexer.{h,c}`, `src/parser.{h,c}`, `src/eval.{h,c}` the interpreter pipeline; `src/lore.{h,c}` everything said with `is` (the values words denote, names and taught chains, one table; it does not depend on the evaluator). Keep the split: bodies change by reversible effects in `eval.c`, definitions only through `lore.c`, and where a chain is running (receiver, depth, error buffer) travels as a `Context` argument, never as a global.
- `docs/model.md` — the core model's design rationale and open questions; keep it in sync with wiring changes.
- `docs/tape.md` — the tapes as a machine: the instruction table (the pair ahead tells the travelling bit PASS, NOT or CLEAR), tape programs, and what was measured over every 8x13 configuration. System-facing: never surface it in the language.
- `docs/syntax.md` — surface syntax design notes and decisions.
- `docs/derivation.md` — the design methodology: moop as a derived language, the deletion test, and what a feature proposal must prove.
- `tests/` — see the test layers above.

## Surface syntax and the interpreter pipeline

The pipeline is lex (`src/lexer.{h,c}`) → parse (`src/parser.{h,c}`) → eval (`src/eval.{h,c}`), driven line-by-line by the REPL in `src/main.c`. One grammar rule: `statement := chain ["is" [chain]]`, `chain := [term] (op term)*`, `term := ("a"|"an") term | "the" WORD | WORD | NUMBER`, left-associative — `p ask q ask r` is a pipeline. A trailing `is` opens an indented block (pythonic whitespace): one chain per line, blank line closes, the body is a sequence whose last value answers; indentation is handled by the reader, never the parser.

Relational operators. **Words are canonical** (Quorum-like vocabulary; naturalism), arrows are exact lexer-level aliases of the same tokens: `ask` = `->`, `inherits` = `<-`, `mirrors` = `<->`; the words are reserved. The arrow shapes mirror the two-layer model — one-way arrows are irreversible (user layer), the two-way arrow is information-preserving and compiles to the gate layer. Each has exactly one job:

- `a` / `an` — **birth, with no creation word** (decided; there is no `generate`/`create`/`new`): the indefinite article births a new proto from a term, exactly as English separates identity from membership — `rex is dog` aliases, `rex is a dog` introduces a new proto generated from dog, bare `a dog` is an anonymous birth. One token for both spellings; article + non-proto is refused ("births come from protos"). Follows Quorum's own precedent (no `new`; declaration instantiates). Underneath it is still `moop_proto_generate` — the concept keeps its name in the model and C API.
- `->` message passing: `x -> maybe` observes x's reversible body, `x -> value` decodes it; other messages look up x's taught and hosted tables (delegating; the original receiver stays the one addressed).
- `unask` runs a message backwards (word only, no arrow): `run_taught` reads the stored chains last to first and `run_back` inverts each (`maybe` → `moop_unmaybe`, `mirrors` is its own inverse, `unask` → `ask`), giving back the answer `ask` gave. A `CHECK` pass walks the whole path first, so a refusal (births, computed operands, C-hosted messages) changes nothing. Any new effect must define its inverse here or be refused.
- `<-` **lineage predicate** (decided, not open): parents are fixed at generation and `<-` cannot rewire them — it evaluates to true/false ("is this my birth parent?"). Immutable parents keep the delegation graph acyclic by construction; behavior changes are done by generating anew and rebinding names, never by re-parenting.
- `<->` bijection: gate-backed and implemented as **involutions** (applying the same `<->` twice is the identity — tested). `5 <-> box` XOR-deposits a value onto the body's loop A via NOTs (self-inverse; oversized values are refused, never truncated); `a <-> b` exchanges two bodies' A-tapes via SWAPs (marks travel with bits). Yields the (left) body so pipelines continue. The innate `value` message decodes loop A (bit i = cell i). The value encoding lives in `src/bridge.{h,c}` — general invertible *functions* under `<->` are still open. `the x <-> the y` exchanges what two of the receiver's messages mean. Never add a `<->` form that can lose information: on bodies it must be gate-backed; on teachings, which live in RAM where there are no gates, it must be an exact involution covered by tests.
- `the` — **a message itself**, the counterpart of the birth article: `the lamp` points at the receiver's message rather than asking it, and is valid only opposite another in `mirrors`. A swap moves words, not chains (`means` in `src/lore.h`), so inherited messages swap without touching the ancestor. A message that is running cannot be swapped (`swap()` in `eval.c` checks every asker), or `unask` would start from other chains. `CHECK` has to try swaps to follow the way back; `can_unask()` puts them back.
- `is` asymmetric identity, two designator shapes: `name is chain` binds a name (right side evaluates now; names are the mutable user-layer handle, rebinding is fine); `receiver -> message is chain` teaches — the body is stored *unevaluated* as a chain and runs at each send, addressed to the receiver. Re-teaching replaces the chain; `maybe`/`value` are innate and refuse redefinition.

**No receiver keyword** (decided; `self`/`me` do not exist): a *headless chain* — one that begins with an operator, e.g. `ask maybe` — addresses the current receiver (grammar: `chain := [term] (op term)*`, the parser inserts a RECEIVER node). In a taught body that is the object that was asked, even for delegated sends; at the top level it is the world (the REPL session is a body whose receiver is `world`). Accepted losses until messages take arguments: the receiver can't be the right operand of `inherits`, and a body can't answer with the receiver itself.

**Ubiquitous homoiconicity is layered** (decided): each layer keeps code as data in its own medium — system code on the tapes, user code (taught chains) in RAM. Nothing user-facing goes on the tapes, and no taught behavior may bypass the bridge shape. Dispatch order: innate → taught (delegating up the lineage) → C-hosted tables.

At startup the evaluator builds the world as the model prescribes: static actor → system root → user-facing root proto, bound to the name `world`. Beside it is `chance`, the only source of nondeterminism: a root proto with a seeded, reversible noise tape instead of a body (`--seed N` replays a run). Draw through `moop_proto_draw`/`moop_proto_undraw`, never from the core directly, and never let noise in anywhere else. Values are numbers, booleans, and proto references. `<->` lexes before `<-` (longest match); stray characters are lex errors, never guessed at.

Current state: core, gates, logic, RAM, actors, protos, encoding, lexer, parser, and an evaluator with user-defined messages (single-line and indented-block bodies) and gate-backed bijections are implemented and tested — moop is a working prototype-based OOP language (article births, teaching, delegation, override, implicit receiver, late binding, word vocabulary, whitespace blocks) whose `mirrors` compiles to real gates and whose messages run backwards (`unask`). Interpreter bodies use 8/13-cell loops (values 0..255). Not implemented (and honestly erroring): number↔number bijections (definable invertible functions), running births or computed operands backwards, running files, reflection (reading taught chains back as values; messages can be swapped but not composed), nested definitions inside blocks. The REPL deliberately reports what it cannot do rather than pretending — keep that honesty: never stub behavior in a way that silently looks functional.

Update this file as the interpreter grows (e.g., when the lexer/parser/evaluator land, document the pipeline and where each stage lives).
