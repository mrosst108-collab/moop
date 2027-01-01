# MOOP v0.2 — definition

Status: [Definition — candidate]. This defines the machine in `src/`; the
design rationale is in [model.md](model.md). Every claim marked *(tested)* is
checked against the real C core by `tests/test_state_model.c`; the numbers in
the pruning and period tables come from `tests/exhaustive.c`.

$$
\mathsf{MOOP}_{v0.2}=\Big(K_{\rm mem},\;Z_{\rm core},\;Z_{\rm aux},\;
\mathsf{Op}^{\rm bij}\sqcup\mathsf{Op}^{\rm emb}\sqcup\mathsf{Op}^{\rm loss},\;
G_{\rm state},\;K_{\rm exec},\;\mathsf{Reflect}_{\rm OPEN}\Big)
$$

| Component | Responsibility |
|---|---|
| $K_{\rm mem}$ | Memory sites and their adjacency: two cycles, of lengths $L_A$ and $L_B$ |
| $Z_{\rm core}$ | Cell contents and head positions |
| $Z_{\rm aux}$ | Auxiliary state governing pruning: causal marks and the epoch's tick count |
| $\mathsf{Op}^{\rm bij}$ | Bijections of a fixed state space |
| $\mathsf{Op}^{\rm emb}$ | Injections that are not onto |
| $\mathsf{Op}^{\rm loss}$ | Non-injective maps |
| $G_{\rm state}$ | Directed graph of configurations and transitions |
| $K_{\rm exec}$ | Time-indexed execution history |
| $\mathsf{Reflect}_{\rm OPEN}$ | Reserved; no semantics |

## 1. State

$$
Z_{\rm core}=\{0,1\}^{L_A+L_B}\times\mathbb Z_{L_A}\times\mathbb Z_{L_B},
\qquad
Z_{\rm aux}=\{0,1\}^{L_A+L_B}\times\mathbb N=(\text{marks},n_{\rm tick}),
\qquad
Z_{\rm full}=Z_{\rm core}\times Z_{\rm aux}.
$$

Each component is necessary: two states that differ only in that component
can have different futures *(tested)*.

- **Heads.** The same cells under different heads step to different cells.
- **Marks.** The same cells and heads under different marks prune differently.
- **Tick count.** `moop_core_run` prunes when the count reaches the epoch, so
  the same cells, heads and marks can prune now or later.

The support of an operation depends on the configuration:
$\operatorname{Supp}(U;z)\subseteq V(K_{\rm mem})$. For a step with heads
$(h_A,h_B)$ it is the two control cells $A[h_A],B[h_B]$ and the two target
cells $A[h_A+1],B[h_B-1]$. Only the targets are written *(tested)*.

## 2. Operator classes

An operation's class belongs to the operation **together with its declared
state space**. For a function with matrix $M$, $M^TM=I$ exactly when it is
injective.

- **Bijective**, $f:X\to X$: an inverse exists on all of $X$.
- **Embedding**, $e:X\to X\times Y$: $M^TM=I$, but the map is not onto. It has
  a left inverse on its image, so nothing is lost while the whole output is
  kept.
- **Lossy**, $p:X\to Y$: $M^TM\neq I$. Distinct inputs collapse, and the loss
  must be recorded.

| Operation | On $Z_{\rm core}$ | On $Z_{\rm full}$ |
|---|---|---|
| Step, step back | bijective *(tested)* | lossy: a firing sets marks whether or not they were set *(step tested)* |
| Deposit of a fixed value | bijective, self-inverse *(tested)* | lossy: it sets marks |
| Exchange | bijective, self-inverse *(tested)* | bijective: marks travel with cells *(tested)* |
| MAYBE, core and bit kept | embedding *(tested)* | lossy: it contains a step |
| MAYBE, only the bit kept | lossy *(tested)* | lossy |
| Birth, parent → parent × child | embedding *(tested)* | lossy: it contains steps |
| Birth into used storage | lossy: old contents are overwritten *(tested)* | lossy |
| Prune | needs marks, so not defined here | lossy |

The user-layer operators AND, OR, NAND, NOR and XOR are lossy maps from two
bits to one.

Bijections compose to bijections and embeddings to embeddings. A composition
that begins with a lossy map is lossy, so pruning loss accumulates: at (4,6)
the 1,024 initial states become 682, 521 and 431 distinct states after one,
two and three epochs *(tested)*.

## 3. Scope of reversibility

$$
\operatorname{step\_back}\circ\operatorname{step}=\operatorname{id}_{Z_{\rm core}},
\qquad
\operatorname{step\_back}\circ\operatorname{step}\neq\operatorname{id}_{Z_{\rm full}}.
$$

The core transition is reversible on its declared core state. The extended
transition, including causal-mark updates, is not reversible unless the mark
history is also reconstructible.

The difference is observable. At (5,7), over all 143,360 combinations of cells
and heads with marks clear, step then step back leaves marks behind in 35,840,
and in each of those a following prune gives a different result *(tested)*.
Depositing 31 twice into a body holding 31 restores its cells, yet a following
prune leaves 31 where a prune alone leaves 0 *(tested)*.

## 4. State graph and execution history

$G_{\rm state}=(\mathcal Z,E_{\rm transition})$ is the graph of configurations.
Step permutes $Z_{\rm core}$, so its graph there is a union of closed orbits.

$K_{\rm exec}=(\mathcal E,E_{\rm precedence})$ is the history of events. It is
acyclic even when the machine returns to an earlier configuration.

- Cycles are closed orbits of $G_{\rm state}$.
- Alternative paths come from independent operations on separate bodies, which
  reach the same state in either order *(tested)*.
- One body running forward has one path. Consecutive ticks share cells, and
  their order matters: swapping two changes the result for 512 of 4,096 states
  at (5,7) *(tested)*.

The heads have period $P_{\rm heads}=\operatorname{lcm}(L_A,L_B)$, with
$\gcd(L_A,L_B)$ distinct head orbits. The period of the whole core state is a
multiple of that and must be computed from the dynamics:

| Loops | Head period | Longest state period |
|---|---:|---:|
| (2,3) | 6 | 66 |
| (3,4) | 12 | 372 |
| (3,5) | 15 | 1,635 |
| (4,6) | 12 | 444 |
| (5,6) | 30 | 15,690 |
| (5,7) | 35 | 49,840 |
| (8,12) | 24 | NOT_COMPUTED |
| (8,13) | 104 | NOT_COMPUTED |

## 5. Pruning

Pruning zeroes every unmarked cell, then clears the marks and tick count. It
is the system layer's one deliberate loss. The table covers one epoch ending
in a prune, from every cell assignment, with heads at (0,0) and marks clear.

| Loops | States losing set bits | Fraction | Largest fibre | Garbage bits | Head pairs met |
|---|---:|---:|---:|---:|---:|
| (2,3) | 10 / 32 | 31.25% | 11 | 4 | 6 / 6 |
| (3,4) | 22 / 128 | 17.19% | 23 | 5 | 12 / 12 |
| (3,5) | 38 / 256 | 14.84% | 39 | 6 | 15 / 15 |
| (4,6) | 342 / 1,024 | 33.40% | 121 | 7 | 12 / 24 |
| (5,6) | 94 / 2,048 | 4.59% | 95 | 7 | 30 / 30 |
| (5,7) | 158 / 4,096 | 3.86% | 159 | 8 | 35 / 35 |
| (8,12) | 629,598 / 1,048,576 | 60.04% | 14,641 | 14 | 24 / 96 |
| (8,13) | 9,624 / 2,097,152 | 0.459% | 8,447 | 14 | 104 / 104 |

These are losses in one epoch. They do not bound the loss over
many, which [model-v0.3.md](model-v0.3.md) defines.

**API and language.** $\mathsf{Prune}\in\mathsf{CAPI}$ but
$\mathsf{Prune}\notin\mathsf{Interpreter}$. The interpreter's bodies use
(8,13), but nothing it runs calls `moop_core_prune` or `moop_core_run`, so no
program can cause or observe a prune.

Garbage bits are $b_{\min}=\lceil\log_2\max_y|p^{-1}(y)|\rceil$: the extra bits
a reversible embedding needs in the worst case. They are not an average
entropy or a heat.

Being unmarked is a property of a cell **at an epoch** $t$: it took part in no
firing during that epoch. It is not a theorem of independence, of the other
cells or of future computation. Three separate claims follow:

1. **Zeroing it preserves the elapsed epoch.** Replaying from the zeroed cells
   gives the same marks and the same marked cells. An unmarked cell was never
   written, and whenever a set one was under its head the opposite control was
   0, so zeroing it adds and removes no firing. This holds for zeroing all
   unmarked cells at once *(tested at (4,6))*.
2. **It is not independent of the other cells.** An unmarked 0 may be what
   prevented a firing. Flipping unmarked cells and replaying the epoch changes
   some other cell in 7,234 of 8,326 cases at (5,7).
3. **Zeroing it can change the future.** The cell might have fired in a later
   epoch. At (4,6), one further epoch differs on the marked cells for 193 of
   1,024 initial states *(tested)*.

## 6. Reflection

`Reflect` is open. The repository stores taught chains as data but has no way
to read them back as values, so there is no transition to type, no inverse to
witness and nothing to test.

## 7. GINT audit cards

*Certified* preservation is what the argument or test named under Warrant
establishes; *actual* is what was observed. These cards are hand-written from
the results above.

| Interface | Verdict | Domain | Certified preservation | Actual preservation | Loss | Obstruction | Warrant | Warrant compatibility |
|---|---|---|---|---|---|---|---|---|
| Bijective class | MATCH | $Z_{\rm core}$ | All of $Z_{\rm core}$ | Same | None on $Z_{\rm core}$ | Marks, except under exchange | Gates are self-inverse; exhaustive test at (5,7) | Holds only for $Z_{\rm core}$ |
| Embedding class | MATCH | $Z_{\rm core}\to Z_{\rm core}\times Y$ | The input, while the core is kept | Same | None until the core is discarded | Not onto; marks | Contains a step; exhaustive test at (3,4) | Composes with the bijective card on $Z_{\rm core}$ |
| Lossy class: pruning | MATCH | One epoch from heads (0,0), marks clear | Marked cells, and the elapsed epoch's replay | Same at (4,6) | Unmarked set bits; section 5 | No inverse without garbage | Argument in section 5; enumeration at eight loop pairs | Needs $Z_{\rm full}$, so it does not compose with a $Z_{\rm core}$-only card |
| CCG substrate | CONDITIONAL | $K_{\rm mem}$, $G_{\rm state}$, $K_{\rm exec}$ | Incidence of two cycles; orbit structure | Orbits enumerated up to (5,7) | Gate semantics, marks | Support moves with the heads, so it is not fixed cell incidence | By construction | Incidence only; carries no operator claim |
| Tensor representation | MATCH | Finite maps of section 2 | Composition; class as $M^TM=I$ or not | Maps tested as functions; matrices not built | None | Exponential size if written out densely | Functions compose as their matrices do | Inherits each operation's declared state space |
| Physical adapter | CONDITIONAL | None declared | None | Not measured | Not stated | No erasure model, bath, temperature or input distribution | None | Logical loss does not imply a heat cost |

RME-7 and ATG are NOT-INDICATED: the core declares no continuous or hybrid
realization, and no places, valuations or global–local balance. This
definition adds no taxonomy nodes, edges, correspondences or synergy tracks.

## 8. Reproducing the results

```sh
make test
```

This runs the state-model tests and compares a fresh enumeration with
`tests/exhaustive.csv`, which holds every number in the tables of sections 4
and 5. The baseline was taken from the core at commit `f66507d`. A quantity
that is not enumerated is recorded as `NOT_COMPUTED`, never extrapolated.
