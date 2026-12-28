# Shared foundations: reader, values, numeric messages, certified transformations

**Status: ratified 2026-11-18.** F1 to F6 and F8 to F14 are adopted,
with the qualifications recorded here, and so are U1 to U4. F7 (text)
is deferred. What `mirrors` means was ruled on 2026-11-24 and
is recorded below. **Built: Stage 1 (comments, 0.9.0), Stage 2 (values,
0.10.0), Stage 3 (arithmetic, 0.11.0) and Stage 4 (certified mirrors,
0.12.0).** The rulings settle the design;
building it is authorized stage by stage, in the order of the plan at
the end, and never all at once. U1's bound on reading literals and the
testing arrangement were confirmed on the same day.

The ruling covered the common architecture, and it keeps the fourteen
decisions as separate entries so that approving one does not blur
another. Wiring 2 stays independent and gated. Reflection stays
deferred as a user-facing capability.

## The criterion

Each decision answers one question: **does it create a reusable
capability that makes other capabilities simpler, rather than a
mechanism used once?**

| Capability | What it reuses |
|---|---|
| Comments | the existing reader |
| Truth literals | the existing truth values |
| Arithmetic | the argument and message machinery of 0.8.0 |
| Equality and printing | two protocols shared by every value kind |
| Certified mirrors | the existing chain grammar and the word `mirrors` |
| Re-deriving a mirror at each send | the nearest-teaching lookup already ruled for arity |

That synergy is not a licence to expand. Text and user-facing reflection
stay deferred.

## Numbering

The rulings were made on a summary and numbered by topic. This document
now follows that numbering. The draft numbered differently:

- its F5 (number literal forms) and F11 (the form that defines a mirror)
  were not covered by the first rulings;
- its F14 (the domain) is replaced by the partial-bijection
  qualification on F11 to F14.

Those two points, the word for division and proto equality were then
ruled as U1 to U4 (below).

## The fourteen decisions

| # | Decision | Ruling, 2026-11-18 | As recorded |
|---|---|---|---|
| F1 | `;` comments | Adopted | **Full-line comments only.** A line whose first non-whitespace character is `;` is a comment, and the whole line is ignored. Comments on the same line as code are not part of this decision: a `;` after code stays a stray character, and the line is refused |
| F2 | Comment lines and blocks | Adopted | A comment line is set aside before indentation and blocks are considered. It does not run, does not open or close a block, and its indentation never triggers the refusal of an indented line under no open block. Inside a block it leaves the block open, even when the comment line is not indented |
| F3 | Blank lines | Retained | A blank line still closes a block |
| F4 | Rational values | Adopted, with a qualification | Exact, canonical and **bounded** (below) |
| F5 | Overflow and division by zero | Adopted | Refused **if and only if the exact reduced result is not representable**; division by zero always. Never wrapped, rounded or saturated |
| F6 | Truth literals | Adopted | `true` and `false` are reserved literals denoting the existing truth values |
| F7 | Text | Deferred | No text-literal syntax now (below) |
| F8 | Round-trip printing | Adopted | *Every implemented literal value has a canonical representation that can be read back as an equal value* |
| F9 | Equality | Adopted, with a qualification | One `equals` protocol, with semantics defined for each value kind; protos by identity (U4) |
| F10 | Arithmetic | Adopted | Messages on numbers, not new infix operators |
| F11 | Arithmetic inverses | Adopted, with a qualification | Only mathematically invertible steps (below) |
| F12 | Chain inversion | Adopted | Reverse the chain and invert each step |
| F13 | Dynamic derivation | Adopted | Derive the mirror from the current nearest teaching, at each send |
| F14 | Mirror involution | Adopted, with a qualification | The mirror of a mirror restores the original, **under an unchanged teaching environment** |

### F1 to F3: one reader, two kinds of line that do not run

A blank line and a comment line both run nothing, and the reader treats
them differently on purpose:
- a **blank line** closes an open block;
- a **comment line** is set aside before blocks are considered, so it
  changes nothing.

Comments add this second kind of line; they do not remove the
blank-line question. The draft said they did, and that is corrected. A
body still cannot hold a blank line.

- **Why `;`.** moop's own documentation already writes its notes that
  way. One of its examples, `docs/syntax.md` line 100, is a comment-only
  line inside an open block, and under F2 it runs. The other example
  notes sit after code on the same line, so under F1 they remain prose,
  not moop.
- **Why a blank line still closes.** If a block closed at the first
  unindented line, a body line whose indent was forgotten would end the
  block silently and run against the world: a mistake becoming an
  action. With a blank line as the close, that line is refused.
- **What forces comments.** A program read by people cannot explain
  itself, and nothing present can carry an explanation: a value on a
  line of its own would print, and binding it to a name adds a name.
- **Comments are not data.** A taught chain holds none.

### F4 and F5: bounded exact rationals

A number is a rational **p/q** in canonical form:

- q > 0 and gcd(|p|, q) = 1, so zero is 0/1;
- **|p| ≤ 2⁶³ − 1 and 1 ≤ q ≤ 2⁶³ − 1.**

That is a finite subset of ℚ, not ℚ itself. "Exact" means exact
representation, not unbounded representation: arithmetic is not closed
on this set, so every operation is partial on it. A result is exact
whenever it is representable, and refused when it is not.

**F5, as ratified: refuse exactly when the reduced result does not
fit.** An arithmetic operation is refused if and only if its exact
result, in lowest terms, cannot be represented within the bounds above.
Division by zero is always refused. Three reasons:

- **No needless refusals.** With 64-bit temporaries, even with
  cross-cancellation, an operation can be refused although its result
  fits. `4000000000000000001/2 plus -6000000000000000001/3` is exactly
  1/6, yet the 64-bit prototype refused it, as it refused 2 of 3,985
  operations drawn near the bounds. With 128-bit intermediates the
  prototype followed this rule exactly in all 3,985 (*measured*).
- **One answer.** The rule depends on the value, not on how it is
  computed, so every implementation gives the same refusals and
  conformance tests can be exact.
- **It makes F11 to F14 precise** (below).

**Why 128-bit intermediates are enough.** Let M = 2⁶³ − 1.
- **Sums.** For p/q ± r/s the unreduced numerator is ps ± rq, with
  |ps ± rq| ≤ 2M² < 2¹²⁷, and the denominator qs ≤ M² < 2¹²⁶.
- **Products and quotients** are bounded by M² in the same way.

So each binary operation can be computed exactly in signed 128 bits,
then reduced, normalized to a positive denominator, and only then
checked against the 64-bit bounds. The rule is about the reduced value;
the width only makes it cheap to apply.

**Implementation requirements:**
- reduce before checking representability;
- never wrap, saturate or round;
- keep every representable result exact;
- refuse division by zero;
- reduce each operation's result before the next step of a chain uses
  it;
- keep 128-bit arithmetic behind one internal abstraction.

The language does not depend on GCC extensions or Clang's C23
facilities:
- `__int128` (as `__extension__`, so `-Wpedantic` stays quiet) works in
  GCC 13 and Clang 18;
- C23's `_BitInt(128)` and `<stdckdint.h>` work in Clang 18 but not
  GCC 13;
- a portable fallback is built and tested alongside the native one.

A body still carries whole numbers from 0 to 255. Depositing a fraction
or a negative number is refused, as an oversized one is now.

### F6: truth literals

`true` and `false` are reserved, and denote the truth values moop
already has; there is no second boolean type.

- **Why not names bound at startup**, as `world` is: a name can be
  rebound, and `true is false` would break F8.
- **The logic words stay messages.** Reserving these two values does not
  reserve `and`, `or`, `nand`, `nor` or `xor`.

### F7: text, deferred

No text syntax is chosen now, delimiter included. F1 does not force one,
since a full-line comment rule cannot meet a `;` inside a literal. Text
returns when a second substantial consumer exists, as one immutable
value with an explicit encoding, length, escaping, equality, and
printing that reads back. Until then F8 and F9 say nothing about text.

### F8 and F9: printing and equality, the value protocols

- **F8 applies to every implemented literal value:** numbers and truths
  now, text when it exists. A proto is not a literal value and prints as
  `a proto`, as now.
- **F9:**
  - **Numbers** are equal when numerically equal, whatever their
    spelling (`2/3 equals 4/6` is true).
  - **Truths** are equal when they are the same truth value.
  - **Text**, when introduced, will compare by its specified contents.
  - **Different kinds are unequal,** even when their printed forms look
    alike. That is an answer, not a refusal.
  - **Protos:** identity, never structural (U4).

The 702 print-and-read-back checks the prototype passed are evidence,
not conformance; the boundary tests listed below are the conformance
requirement.

### F10: arithmetic as messages

Arithmetic extends the message grammar. The adopted argument mechanism
already supplies the dispatch form, parameter binding, eager evaluation
and receiver-first order, so there is no arithmetic parser and no infix
operator:

```
c times 9/5 plus 32
```

- **No precedence.** Chains read left to right, so `2 plus 3 times 4`
  is 20. That cost against school arithmetic is stated, not hidden;
  naming an intermediate result writes anything else.
- **Negation** is `0 minus x`.
- **Refusals:** overflow and division by zero (F5), and an argument
  that is not a number.
- **Not reserved:** the arithmetic words are messages.
- **Layer:** these are user-layer operations, since as two-place
  functions they lose information.

Division is `over` (U3).

### F11 to F14: certified mirrors

**F11: the steps that can be inverted.**

| Forward step | Inverse step | Condition |
|---|---|---|
| plus n | minus n | always |
| minus n | plus n | always |
| times n | over n | n ≠ 0 |
| over n | times n | n ≠ 0 |

Multiplication by 0 is ordinary arithmetic, but it is not invertible,
so it is never a certified step. `equals` observes and transforms
nothing, so it is never a step. A step's argument must be a number
literal:
- a name could be rebound between the two directions;
- the parameter itself would make the step read the value it changes,
  as `c times c` does.

**F12: inversion.** The mirror of a certified chain is the same steps in
reverse order, each inverted: the mirror of `c times 9/5 plus 32` is
`f minus 32 over 9/5`.

**F13: derivation at each send.** The mirror is derived from the
forward that the receiver's lineage gives at that moment, which is the
same nearest-teaching lookup ruled for arity. Deriving once would leave
the mirror out of date after a re-teaching: a stale inverse that still
answers. A child that re-teaches the forward gets its own mirror; the
parent's is unchanged.

The boundary on reflection:
- the implementation may traverse a taught chain internally to derive a
  mirror;
- returning a taught chain to a program as a value is still
  unauthorized;
- so is editing or running a reflected chain.

**F14: involution.** The mirror of a mirror restores the original as
long as the teachings involved are unchanged. If a relevant teaching
changes, later derivations use the new one; nothing is cached.

**The partial-bijection qualification, on F11 to F14.** Over ℚ,
F(C) = 9/5·C + 32 and C(F) = 5/9·(F − 32) are inverses. Over the
bounded set of F4 the claim is narrower:

> The realized transformation is a partial bijection over the
> representable values for which its forward steps succeed, with its
> inverse defined over the resulting image.

**Ratified sharpening: a derived mirror is defined exactly on the image
of its forward,** Domain(F⁻¹) = Image(F). It holds under F5's rule and
describes the semantics over the bounded value model. The mirror is
defined on the forward's image and nowhere else. Let D be
the representable inputs on which every forward step succeeds.
- **Forward then mirror.** For x in D, each step of the mirror applied
  to f(x) reproduces one of the forward's intermediate values, in
  reverse. Those values are representable, so no mirror step refuses,
  and the mirror gives x back.
- **Mirror then forward.** Symmetrically, if the mirror succeeds on y,
  the forward succeeds on its result and gives y back.

So the forward is a bijection from D onto its image E, and the mirror is
exactly its inverse: defined on E, refused outside it.

The argument needs refusal to depend only on values. With
implementation-dependent temporaries, a mirror could refuse a point of
the image that the forward reached. No such case appeared in 1,000
probes with either prototype (*measured*), but under the exact rule none
can occur.

Lossy transformations stay distinct. They are ordinary teachings, and
they have no mirror.

## U1 to U4, ratified 2026-11-18

**U1. Rational and negative literals.**

```
0      -7      9/5      -9/5
```

- **Form.** An optional `-`, digits, then optionally `/` and digits,
  with no spaces. No decimal point: decimal floating-point literals are
  not introduced. `-` followed by a digit cannot be confused with `->`.
- **Meaning.** A literal denotes an exact rational, reduced on reading:
  `10/4` reads as 5/2, and `-0` and `0/5` read as 0. The sign belongs to
  the numerator. The written denominator has no sign and must not be 0.
- **Printing (F8).** A whole number prints as an integer, anything else
  as its reduced fraction: `-9/5`.
- **Refused:** a denominator of 0, and a value outside F4's bounds once
  reduced. Never truncated or saturated.
- **Read with checked intermediates.** A reducible literal is not
  refused because an unreduced part exceeds 64 bits:
  `18446744073709551614/2` reads as 9223372036854775807.

  **The bound on reading a literal (ratified 2026-11-18).** Let
  L = 2¹²⁷ − 1. A literal is read in five steps:
  1. read the magnitude of the numerator and the denominator exactly,
     each no greater than L;
  2. apply the sign to the numerator only;
  3. reduce the fraction exactly;
  4. check the canonical result against F4: |p| ≤ 2⁶³ − 1 and
     1 ≤ q ≤ 2⁶³ − 1;
  5. refuse the literal if either written part exceeds L, or if the
     reduced value is outside F4's bounds.

  The limit is the same for both signs, although signed 128-bit
  arithmetic holds one more negative value. That avoids an asymmetric
  edge case, and the absolute value of the signed minimum.

  A part beyond L is refused, even where a reduction would give a
  representable value. This bounds how literals are read; it does not
  claim arbitrary-precision arithmetic.

**U2. The form that defines a mirror.** A new statement form,
authorized by this ruling and by no other:

```
world celsius mirrors fahrenheit
```

- **What it does.** It teaches `celsius` as the derived mirror of
  `fahrenheit`. It does not let a program assert that two arbitrary
  messages are inverses: the mirror exists only if the derivation
  certifies the forward.
- **The derivation, at each send:**
  1. find the applicable teaching of the forward, the nearest one in
     the receiver's lineage;
  2. establish that every step is invertible (F11);
  3. reverse the order of the steps;
  4. replace each step with its certified inverse.
  Nothing is cached, so a stale inverse cannot answer.
- **Like any teaching otherwise.** It is a whole statement; inside a
  block it is refused, since definitions cannot nest. Re-teaching the
  name replaces it. The mirror takes one number (strict arity), and
  `maybe`, `value` and `equals` cannot be its name.
- **Not reflection.** It authorizes this one form. Taught chains do not
  become values a program can read or edit.
- **Involution.** Mirroring twice restores the original, under
  unchanged teachings (F14).

**U3. Division is `over`.**

| Operation | Message | Inverse | Condition |
|---|---|---|---|
| addition | `plus n` | `minus n` | always |
| subtraction | `minus n` | `plus n` | always |
| multiplication | `times n` | `over n` | n ≠ 0 |
| division | `over n` | `times n` | n ≠ 0 |

Multiplication by 0 is valid arithmetic but never a certified step;
division by 0 is refused; `equals` is never a step.

**U4. Proto equality is identity.** Two protos are equal exactly when
they are the same proto.
- Two references to one proto are equal; two different protos are
  unequal, even when their teachings, parents and bodies are alike.
- Equality is not recursive or structural, does not traverse teaching
  chains, and does not depend on mutable state or on the lineage.
- So `equals` is innate on protos and cannot be re-taught: a taught
  `equals` would make equality depend on teachings.

`equals` across all kinds:

| Kind | Equal when |
|---|---|
| Number | exactly equal as rationals |
| Truth | the same truth value |
| Proto | the same proto |
| Text, when implemented | its defined contents are equal |
| Different kinds | never |

## Certification is performed, not documented

In moop the derivation certifies, at every send of a mirror. It accepts
the forward only when its body is one chain from its parameter, every
step of which is an F11 step whose argument is a number literal,
non-zero for `times` and `over`. Otherwise it refuses, naming the step.

The property *defined exactly on the image* then follows from that
structure and from F5's rule, by the argument under F11 to F14, and the
conformance tests check it at the edges. No comment, annotation or
document can make a mirror certified.

## What `mirrors` means (ruled 2026-11-24)

**The ruling, as adopted:**

> `mirrors` is a certified bijection: applied twice, it is the identity
> on its domain. Every form needs a certificate that it loses nothing.
> On bodies, the certificate is that the form is made only of
> self-inverse gates. On numbers, it is the derivation of F11–F14, which
> is a user-layer operation and does not touch the tapes. The standing
> rule becomes: never add a `mirrors` form without a certificate, or one
> that can lose information.

**What it settles.** The standing rule had been "never add a `<->` form
that isn't gate-backed". F11 to F14 ratified mirrors that are arithmetic
on numbers in user memory, and this document did not say how they relate
to gates. The two now agree: the invariant is that a form is certified
to lose nothing on its domain, and gates are one certificate, not the
only one.

**What it does not do.**
- It authorizes nothing new. Stage 3 and Stage 4 are as they were, and
  Stage 4 is still built only when authorized.
- It adds no form of `mirrors`. The forms are the deposit and the
  exchange, which are built, and U2's, which is ratified.
- It does not move arithmetic to the tapes. Certified mirrors on numbers
  are user-layer operations (F10 already places arithmetic there), and
  nothing lowers them to gates.
- It leaves F11 to F14, the partial-bijection qualification and "defined
  exactly on the image of its forward" unchanged. "On its domain" in the
  ruling is that domain.

## Conformance requirements for realization

**Testing arrangement (accepted 2026-11-18).**
- `make test` stays self-contained, in shell and C, and Python stays
  outside it.
- The native 128-bit path and the portable fallback are both exercised
  by `make test`, and the fallback can be forced on a compiler that also
  has native 128-bit integers.
- The random pipelines and their independent model in Python fractions
  are run and reported at each stage they concern, with reproducible
  seeds. Agreement with the model never stands in for the conformance
  tests.

Each stage must also pass these deterministic boundary tests:

- **Reader:** a comment line inside a block, indented and not indented;
  a comment line under no open block; a blank line after a comment line;
  a `;` after code (refused).
- **Numbers:**
  - bounds: the largest and smallest numerators, the largest
    denominator, one past each (refused);
  - canonical form: zero as 0/1, negatives, lowest terms and spelling
    (`10/4` reads as 5/2, `-0` as 0);
  - refusals: division by zero, a denominator of 0, overflow at an
    intermediate step;
  - the needless-refusal case: it must give 1/6;
  - reading: a reducible literal with a part beyond 64 bits reads
    (`18446744073709551614/2` as 9223372036854775807); a part of exactly
    2¹²⁷ − 1 is read; a part one beyond it is refused, with either
    sign;
  - printing: every boundary value reads back equal.
- **Arithmetic:** each message with negative operands, zero operands and
  operands at the bounds; each result reduced before the next step.
- **Mirrors:**
  - refusals: `times 0`, a name as an argument, the parameter as an
    argument, a body of more than one line, a message that takes
    nothing, a cycle, a missing forward, the form inside a block;
  - forward then mirror, and mirror then forward, at the edges of the
    domain, and refusal outside the image;
  - re-teaching the forward after a mirror was used; a child's own
    forward;
  - the mirror of a mirror;
  - Celsius and Fahrenheit as the acceptance case: 100 to 212, −40 to
    −40, 98 to 110/3 and back.

## Implementation plan, stage by stage

Each stage is its own change with its own validation report: test
counts, sanitizers, warnings and the conformance list above. Each needs
authorization before it starts. The order is fixed by dependency.

**Stage 1. Reader (F1 to F3). Built in 0.9.0.**
- *Validation:*
  - smoke checks: 108 of 108 pass (96 before), under `sh` and `dash`;
  - C unit tests: 95 of 95 pass, unchanged, since the change is in
    `src/main.c`, which they do not link;
  - the new checks were seen to fail on four broken copies of the
    reader: line numbers counted the old way (1 failure), comments
    ignored only when not indented (2), a comment line closing the
    block (4), no comment handling (7);
  - clean under ASan and UBSan; no warnings under GCC 13 or
    `clang -std=c23`.

  The build also corrected one thing the plan did not foresee. An error
  inside a block used to be reported at the opening line plus the body
  line's position, which comment lines between body lines would make
  wrong. Each body line now keeps the number it was read at.
- *Change:* `src/main.c` only. A line whose first non-whitespace
  character is `;` is set aside before block handling, in the REPL and
  in files. The lexer is unchanged, so a `;` after code stays a stray
  character.
- *Tests:* the reader list; a program with comments inside and outside
  blocks, run as a file against its `.out`.
- *Not included:* comments on the same line as code.

**Stage 2. Values (F4 to F6, F8, F9, U1, U4). Built in 0.10.0.**
- *Validation:*
  - smoke checks: 126 of 126 pass (108 before), under `sh` and `dash`;
  - C unit tests: 102 of 102 pass (95 before);
  - number unit tests: 23 of 23 pass in each build, native and
    portable, each including 20,000 generated literals that are
    canonical and read back equal;
  - the independent model, `tests/model/literals.py`, seeds 1, 2 and 3:
    9,000 literals, all as the model says, for both the native and the
    portable build. That is 3,788 values, all of which read back equal,
    and 5,212 refusals with the right reason (3,414 cannot be
    represented, 572 denominator of 0, 1,226 a part too large to read);
  - eight broken copies were each caught: bounds checked before
    reduction, the reading bound off by one, no reduction, a lost carry
    in the portable addition (caught only by the portable build),
    structural proto equality, `equals` teachable, kinds compared by
    their printed form, and fractions printed with the sign on the
    denominator;
  - clean under ASan and UBSan, model runs included; no warnings under
    GCC 13 or `clang -std=c23`, in either mode.

  Two details were settled in the build:
  - **When a literal is read.** It is read when its line is read, so a
    teaching whose body holds `5/0` is refused at the line that teaches
    it.
  - **Long literals in messages.** A literal in a refusal is shown up to
    40 characters and then `...`, so no message outgrows its buffer.
- *Change:*
  - a new user-layer module, `src/number.{h,c}`: canonical bounded
    rationals, reduction, the exact operations, reading and printing;
  - wide intermediates behind one internal type: the compiler's 128-bit
    integer where it has one, otherwise a portable two-word fallback.
    `make test` runs the number unit tests on both, so the fallback is
    tested;
  - the lexer reads U1's literals and the words `true` and `false`;
  - values become rationals; `equals` is innate on every kind; printing
    follows F8;
  - a deposit takes whole numbers from 0 to 255;
  - the literal check of commit `8a5b78f` is replaced by U1's reading.
- *Tests:* the numbers list, as C unit tests on `src/number.c`; `equals`
  across kinds; refused deposits.
- *Not included:* arithmetic. Numbers answer only `equals` in this
  stage.

**Stage 3. Arithmetic (F10, U3). Authorized 2026-12-28; built in 0.11.0.**
- *Validation:*
  - smoke checks: 136 of 136 pass (129 before); C unit tests: 108 of
    108, unchanged;
  - number unit tests: 32 of 32 pass in each build, native and portable
    (23 before). They include 52,106 generated steps, whose results are
    all canonical and undone by the inverse step;
  - the independent model, `tests/model/arithmetic.py`, seeds 1, 2 and
    3: 12,000 chains of 1 to 6 steps, most of them near the bounds.
    Each is run written out and as a taught body, and all 24,000 results
    are as the model says, native and portable: 5,342 chains
    give values, 6,603 do not fit and 55 divide by 0;
  - `tests/model/literals.py`, seeds 1, 2 and 3: unchanged, 9,000 of
    9,000 in both builds;
  - ten broken copies were each caught: bounds checked before reduction,
    the bound off by one, `minus` reversed, a sum with the wrong sign, a
    sign left on the denominator, 0 over 0 let through, a lost carry in
    the portable product and a lost borrow in the portable subtraction
    (each caught only by the portable build), the argument evaluated
    before the receiver, and arithmetic on a truth value;
  - clean under ASan and UBSan, leak check and the arithmetic model
    included; no warnings under GCC 13 or Clang 18.
- *Change:* numbers answer `plus`, `minus`, `times` and `over` through
  `src/number.c`.
- *Tests:* the arithmetic list; the 0.8.0 checks for eager evaluation
  and receiver-first order still pass; the random-pipeline script and
  its fractions model.

**Stage 4. Certified mirrors (F11 to F14, U2). Authorized 2026-12-28; built in 0.12.0.**
- *Validation:*
  - smoke checks: 165 of 165 pass (136 before); C unit tests: 110 of 110
    (108 before); number unit tests unchanged, 32 of 32 in each build;
  - the independent model, `tests/model/mirrors.py`, seeds 1, 2 and 3:
    4,500 forwards. All 53,418 lines are as the model says, native and
    portable, with 8,412 round trips and 10,262 refusals outside the
    image. The arithmetic and literal models are unchanged;
  - thirteen broken copies were each caught: `times 0` certified, steps
    not reversed, steps not inverted, a mirror of a mirror inverted
    again, the forward looked up from the world instead of the receiver,
    a chain not starting from the parameter (missed at first, and a check
    added), a block of two lines certified, a name accepted as an
    argument, an old mirror surviving re-teaching, the form accepted in a
    definition or a block, a trailing chain ignored, and circles not
    detected (the copy never answers);
  - clean under ASan and UBSan, leak check and the model included; no
    warnings under GCC 13 or Clang 18.

  Three details were settled in the build:
  - **When a mirror is refused.** Certification is performed at each send
    and only there, so a mirror may be taught before its forward, and a
    bad forward is refused when the mirror is sent.
  - **A mirror of a mirror** runs the original's steps forward, and only
    if the original is certified.
  - **No steps at all** (`same n is n`) is the identity, and is certified.
- *Change:* the parser reads the U2 statement; a mirror teaching holds
  its forward's name; the derivation certifies, reverses and inverts at
  each send, and refuses cycles.
- *Tests:* the mirrors list; Celsius and Fahrenheit as a program with a
  `.out`, which does not depend on the wiring; the random pipelines with
  mirrors.

**Stage 5. Text (F7).** Deferred, until a second substantial consumer
exists.

## Prototype evidence (measured)

It was built on 0.8.0, outside the repository, and it is not proposed
as a patch. It implemented the draft rather than the rulings: inline
comments, a text literal, and the `over` and `mirrors`-definition forms
of U2 and U3. Its arithmetic was then rebuilt on 128-bit intermediates.

| Claim | Result |
|---|---|
| Existing checks | 92 of 93 pass. The one that changed is meant to: numbers now answer messages |
| Comment-only line in an open block (`docs/syntax.md` line 100) | The block stays open, and the example runs |
| Exact arithmetic, left to right | `2 plus 3 times 4` is 20; `1/3 plus 1/3` is 2/3; `10/4` reads as 5/2; `2/3 equals 4/6` and `1/3 times 3 equals 1` are true |
| The refusal rule of F5 | 64-bit temporaries: 2 of 3,985 operations near the bounds refused though their results fit. 128-bit intermediates: refused exactly when the reduced result does not fit, in 3,985 of 3,985 |
| Celsius and Fahrenheit | 100 to 212 and back; −40 to −40; 98 to 110/3 and back; the round trip from 37, checked with `equals`, is true |
| The mirror of a mirror | equals the forward, with teachings unchanged |
| Derivation at each send | after the forward is re-taught, the mirror follows it; a child's own forward gives the child its own mirror, and the parent's is unchanged |
| Random pipelines, 3 seeds | 1,200 forwards of 1 to 6 steps and 3,600 inputs. All 10,800 round trips hold, all 3,600 mirror values equal the independent model, and none is refused |
| Pipelines near the bounds | 1,000 probes on 40 pipelines. Wherever the forward succeeded (202 cases), the mirror gave the input back, with either kind of arithmetic |
| Printing round trip | 702 of 702 values read back equal |
| Sanitizers | the checks, the example programs and one seed of the random pipelines run clean under ASan and UBSan, after one prototype bug was fixed |

**What it does not show:**
- that these forms read well to people;
- that the bounds of F4 are large enough for the programs moop will
  have;
- anything about text, whose syntax is deferred.
