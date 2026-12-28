# Lines of development and ruling ledger

moop was developed on four lines that split from one commit, `a83d087`
(2026-07-15), and did not see each other's work. This file records what
each decided, what is merged, and what is not.

An implementation is not a ruling. Neither is a branch name, a version
number, or a count of commits or tests. Version numbers were assigned on
each line separately: two different languages are both called 0.10.0.

| Line | Head | Holds | State |
|---|---|---|---|
| `claude/great-ramanujan-2b1xlg` | `57be625` | the November rulings; arguments, rational values, `equals` | the base |
| `main` | `011057a` | core assertions, the crossing port, `bookended-thinking/`, `prompts/`, GitHub tests | merged, with the exceptions below |
| `claude/nifty-einstein-04d174` | `b87a18d` | reflection by possessive (`rex's mood`) | deferred, unmerged |
| `claude/nifty-pasteur-55us4j` | `f6ae939` | reflection by quotes, `<-` as declaration, a paper, gate-backed births | deferred, unmerged |
| `claude/vigilant-gauss-itnogy` | `deaf05c` | `unask`, `the`, `chance`, freeing of unreachable protos, an exhaustive core test | deferred, unmerged, except the freeing of protos (`1dc40b6`), which is adapted here |

`claude/nifty-einstein-04d174` is `main` plus three commits, not a fifth
line from the split.

## Ratified rulings

The maintainer confirmed on 2026-12-27 that the November rulings are
theirs, and made the December rulings below.

| Ruling | Date | Record |
|---|---|---|
| Comments are whole lines only; they leave blocks open, and a blank line closes one (F1 to F3) | 2026-11-18 | `foundations.md` |
| Stray indentation, overlong lines, NUL bytes and unreadable input are refused | 2026-11-18 | `syntax.md` |
| A message takes at most one argument (Q1 to Q5); shadowing; arity from the nearest teaching | 2026-11-18 | `arguments.md` |
| Values, truth literals, printing and equality (F4 to F6, F8, F9) | 2026-11-18 | `foundations.md` |
| Arithmetic and derived mirrors (F10 to F14, U1 to U4); F10 is built in 0.11.0, F11 to F14 in 0.12.0 | 2026-11-18 | `foundations.md` |
| Text is deferred (F7) | 2026-11-18 | `foundations.md` |
| `mirrors` is a certified bijection: applied twice, it is the identity on its domain | 2026-11-24 | `foundations.md` |
| Reflection stays deferred until the maintainer lifts the deferral | 2026-12-27 | here; `foundations.md`, F11 to F14 |
| `<-` asks about established lineage and does not create it | 2026-12-27 | here; `syntax.md` |
| Words are canonical; arrows are exact aliases | 2026-12-27 | here; `syntax.md` |
| Stage 3 (arithmetic) and Stage 4 (certified mirrors) may be built, each authorized on its own | 2026-12-28 | `foundations.md` |

## Proposed on a line, not adopted

| Proposal | Line | Meets |
|---|---|---|
| `<-` declares inheritance; arrows are canonical (`a119376`) | nifty-pasteur | the 2026-12-27 rulings on `<-` and on words |
| Quoted code, `first`, `rest`, and `<-` joining code | nifty-pasteur | the deferral of reflection |
| `rex's mood` reads a teaching; reading does not run it | nifty-einstein | the deferral of reflection |
| `unask`, `the`, `chance` | vigilant-gauss | no ruling yet; `the` extends `mirrors` to messages, so it needs a certificate |

`docs/choice.md` (D1 to D5) is a draft, also not adopted.

## Conflicts Git cannot see

- `c <- p` answers true or false here and re-parents `c` on nifty-pasteur.
- nifty-pasteur uses `"` and `'` for code, nifty-einstein uses `'` for the
  possessive, and text has no delimiter chosen. These cannot all stand.
- Three lines each have their own way to name a message without running
  it. At most one should survive.

## Commits on `main` that were not carried over

| Commit | Content | Disposition | Reason |
|---|---|---|---|
| `a4b2075` | Run files | rejected | the base already has it |
| `8411e1f` | Refuse stray indentation | rejected | the base already has it, with a ruling |
| `881ce8e` | `;` comments anywhere in a line | rejected | contradicts F1 |
| `e2e2502` | Corrections to `syntax.md` | rejected | the base rewrote those passages |
| `99fc392` | `MoopValue` member order | deferred | the struct is different here; the change is cosmetic |

Every other content commit on `main` is carried over. All of them stay in
the history.
