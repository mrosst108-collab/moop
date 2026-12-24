# The tapes as a machine that runs programs

This is about the system layer. The surface language does not expose any
of it. The wiring is in [model.md](model.md), and everything stated here
as tested is in `tests/test_tape.c`.

## The travelling bit

Call the AND of the two cells under the heads the **travelling bit**. It
is what the gate acts on: when it is 1, both target cells flip. It is not
stored anywhere, because the tapes and heads already determine it.

## The instruction table

The pair of cells one step ahead (A's next, B's next) is an instruction to
the bit:

| Pair (A, B) | Instruction | Bit after the tick |
|---|---|---|
| 0, 0 | PASS | unchanged |
| 1, 1 | NOT | inverted |
| 0, 1 or 1, 0 | CLEAR | 0 |

It follows from the wiring. A tick XORs the bit `c` into both cells of the
pair ahead, then moves the heads onto them, so the new bit is
`(a ^ c) & (b ^ c)`. That is `a ^ c` when `a = b`, and 0 when they differ.

Within one tick, in order:

1. The bit is read from the cells under the heads.
2. If it is 1, both cells of the pair ahead flip. The pair is the
   instruction, and executing it rewrites it.
3. A's head moves forward one cell and B's moves back one, onto that pair.

PASS and NOT leave the bit's new value in both cells. CLEAR leaves the two
cells different, whichever way round. That is where the old bit went, so
CLEAR loses nothing either.

## Programs

Tapes are written in the order the heads meet them, so column i is
instruction i. Loop B is therefore written backwards from its head. The
heads start at column 0, and cells not shown are 0. The loops are the
interpreter's, 8 and 13 cells.

| Program | Loop A | Loop B | Ticks | Answer |
|---|---|---|---|---|
| COPY | `x` | `1` | 1 | x in columns 0 and 1 of A |
| AND | `x` | `y` | 1 | column 1 of A |
| NAND | `x1` | `y1` | 1 | column 1 of A |
| HALF ADDER | `x00xy` | `y01xy` | 4 | carry in column 1 of A, sum in column 4 |
| SELF-MODIFY | `1` | `x01000001` | 9 | the travelling bit: NOT x |

The tapes are fixtures in `tests/test_tape.c`, and
[tests/tape_traces.txt](../tests/tape_traces.txt) records every run: tapes,
heads, bit and next instruction at each tick, for every input. `make test`
fails if a run differs from the record, or if running back does not meet
the same configurations in reverse.

**HALF ADDER** is composed. PASS carries the AND along, CLEAR ends that
computation, and the next two pairs hold inputs, so each is PASS or NOT
according to its input. Together they compute XOR.

**SELF-MODIFY** goes once round loop A and meets a cell it has already
written. The pair at column 9 is loaded as PASS. If x is 0 it is still
PASS on arrival. If x is 1 the program has made it CLEAR. The bit arrives
as 1 either way, so the answer depends only on which instruction it finds.

## Every configuration

`make exhaustive` checks the 8x13 core completely. Each tick is a
bijection, and 8 and 13 are coprime, so running all 2^21 tapes through one
epoch of 104 ticks visits every configuration of tapes and heads exactly
once. It takes under a minute.

- The table holds in all 218,103,808 configurations. PASS and NOT are each
  met in exactly a quarter of them, CLEAR in half.
- Every tick and every epoch runs back to where it started.

Marks and the tick counter are excluded: they are metadata for pruning,
not reversible state.

**Step and prune do not commute.** From a fresh epoch, comparing the tapes
after step-then-prune with prune-then-step:

| Ticks run first | Tapes that differ, of 2,097,152 |
|---|---|
| 1 | 491,520 |
| 104 (an epoch) | 68 |

**`maybe` shows less than the whole state.** Heads at their start:

| Answers drawn | Tapes told apart, of 2,097,152 |
|---|---|
| 12 | 1,296 |
| 208 | 2,088,953 (99.6%) |

## One machine, two descriptions

Taken whole, the machine has a fixed law and everything that changes is
state: the tapes and the heads.

Taken from the bit's side, the bit is the state and the pair ahead is the
rule it obeys. For a pair `p = (a, b)`:

```
bit'  = (a ^ bit) & (b ^ bit)
p'    = (a ^ bit, b ^ bit)
```

The rule changes the bit and the bit changes the rule. These are two
factorings of one machine, not two machines. Data, code and memory are
roles a cell plays, not kinds of cell.

## What is not claimed

- **Universality is open.** The gate is universal, but that says nothing
  about programs under this fixed wiring. A loop of any fixed size is a
  finite machine, so the question is about how programs grow with it.
- **Reversible is not the same as safe.** A write can always be undone.
  It can still change a later instruction nobody meant to change.
