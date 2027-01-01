# MOOP v0.3 — epoch dynamics

Status: [Definition — candidate]. Built on [model-v0.2.md](model-v0.2.md),
which defines one epoch from the inside: cells, heads, marks, tick count. This
document defines what happens when epochs are repeated.

$$
\mathsf{MOOP}_{v0.3}=\Big(\mathsf{MOOP}_{v0.2},\;E,\;\{X_n\},\;S_\infty,\;
\{A_n\},\;\tau_{\rm img},\;\operatorname{Cycles}(E|_{S_\infty}),\;\{G_k\}\Big)
$$

Claims marked *(tested)* are checked by `tests/test_epoch_map.c` on every state
of ten loop pairs, up to (6,9), unless a pair is named. All numbers are in
`tests/audit-results.tsv`, which also covers (8,12) and (8,13).

## 1. The epoch map

Let $X=\{0,1\}^{L_A+L_B}$. The epoch map $E:X\to X$ is:

1. **Load** the cells, with heads at (0,0), marks clear and tick count zero.
2. **Run** `moop_core_run` for $\operatorname{lcm}(L_A,L_B)$ ticks. Each tick
   fires the gate, then rotates the loops. On the last tick the core prunes:
   it zeroes unmarked cells, then clears marks and tick count.
3. **Read** the cells.

An epoch returns heads, marks and tick count to their starting values
*(tested)*. The cells alone therefore determine every later epoch, and running
$k$ epochs in one call is $E^k$ *(tested for $k=3$)*. Starting the heads
elsewhere only relabels the cells *(tested at (4,6))*.

$E$ belongs to the C API. The interpreter never prunes, so $E$ is not an
operation of the language; `make test` checks that only `src/tapeloop.c` calls
the pruning functions.

## 2. What one epoch loses

Let $P:X\to X$ be one epoch of ticks without the prune. It is a bijection,
because each tick is. Let $\operatorname{trim}(s)$ be $s$ with the bits that
the coming prune would erase already cleared. Then

$$
E=P\circ\operatorname{trim}.
$$

This holds because an unmarked cell takes part in no firing and is never
written, so clearing it beforehand changes nothing else. Consequently:

- $E(s)=E(\operatorname{trim}(s))$. A state that erases bits always collides
  with its trimmed twin, which erases nothing *(tested)*.
- $E$ is injective on states that erase nothing *(tested)*.
- The number of states with no predecessor equals the number of states that
  erase bits: $|X\setminus E(X)|=|\{s:\operatorname{trim}(s)\neq s\}|$
  *(tested)*.

## 3. Image filtration

$$
X_0=X,\qquad X_{n+1}=E(X_n),\qquad X_0\supseteq X_1\supseteq X_2\supseteq\cdots
$$

$X$ is finite, so the chain stabilizes:

$$
\tau_{\rm img}=\min\{n:X_n=X_{n+1}\},\qquad
S_\infty=\bigcap_{n\ge0}X_n=X_{\tau_{\rm img}}.
$$

$S_\infty$ is the **eventual image**; its members are the **recurrent** states.
The **transient layers** are what each epoch removes:

$$
A_n=X_{n-1}\setminus X_n,\qquad
X=\Big(\bigsqcup_{n=1}^{\tau_{\rm img}}A_n\Big)\sqcup S_\infty.
$$

**Computing the layers.** Draw an edge $s\to E(s)$ for each state. Removing all
vertices with no incoming edge, in simultaneous rounds, removes exactly $A_n$
in round $n$; the vertices never removed are $S_\infty$. This takes one
enumeration of $E$ and time linear in $|X|$. It agrees with literally
re-enumerating the image *(tested)*, and for every pair in the table with the
image sizes of $E^k$ computed by repeated squaring.

| Loops | States | After 1 epoch | $\lvert S_\infty\rvert$ | $\tau_{\rm img}$ |
|---|---:|---:|---:|---:|
| (2,3) | 32 | 22 | 22 | 1 |
| (3,4) | 128 | 106 | 106 | 1 |
| (3,5) | 256 | 218 | 218 | 1 |
| (4,6) | 1,024 | 682 | 131 | 41 |
| (5,6) | 2,048 | 1,954 | 1,954 | 1 |
| (5,7) | 4,096 | 3,938 | 3,938 | 1 |
| (4,8) | 4,096 | 854 | 82 | 8 |
| (6,6) | 4,096 | 416 | 128 | 6 |
| (6,8) | 16,384 | 12,811 | 715 | 112 |
| (6,9) | 32,768 | 16,394 | 636 | 228 |
| (8,12) | 1,048,576 | 418,978 | 3,642 | 198 |
| (8,13) | 2,097,152 | 2,087,528 | 69,508 | 102,585 |

Loss in one epoch does not predict loss in the long run: (8,13) loses 0.46% of
its states in the first epoch and 96.7% in the end. The exact size of every
layer is recorded in the register.

## 4. Recurrent dynamics

**Theorem.** $E|_{S_\infty}:S_\infty\to S_\infty$ is a bijection.
*Proof.* Stabilization gives $E(S_\infty)=S_\infty$, and a surjective self-map
of a finite set is bijective. ∎ *(tested)*

Every recurrent state therefore lies on a cycle *(tested)*. Two limits on what
this says:

- **Recurrent does not mean fixed.** Cycles can be long.
- **The machine has not become reversible.** The result concerns $E$ on
  $S_\infty$ only. Marks are still overwritten within each epoch.

**Erasing bits is not losing information.** A recurrent state can have set bits
erased every time round its cycle. Its trimmed twin has the same successor, so
bijectivity forces the twin to be transient *(tested)*: within $S_\infty$, the
erased bits were already determined by what remains.

| Loops | Recurrent states erasing bits | Cycles | Fixed states | Longest cycle, in epochs |
|---|---:|---:|---:|---:|
| (2,3) | 0 | 4 | 1 | 11 |
| (3,4) | 0 | 12 | 1 | 31 |
| (3,5) | 0 | 8 | 1 | 109 |
| (4,6) | 3 | 49 | 13 | 9 |
| (5,6) | 0 | 46 | 1 | 523 |
| (5,7) | 0 | 36 | 1 | 1,424 |
| (4,8) | 16 | 26 | 1 | 33 |
| (6,6) | 0 | 36 | 1 | 21 |
| (6,8) | 0 | 247 | 85 | 35 |
| (6,9) | 69 | 249 | 19 | 27 |
| (8,12) | 110 | 1,365 | 97 | 17 |
| (8,13) | 27 | 474 | 105 | 39,073 |

One epoch is $\operatorname{lcm}(L_A,L_B)$ ticks, so a cycle of length $c$ has
period $c\cdot\operatorname{lcm}(L_A,L_B)$ ticks. The head period is only the
first factor. These are periods of the machine *with* pruning; the state
periods in v0.2 are for the unpruned core. At (5,7), where no recurrent state
erases bits, the two agree: $1{,}424\times35=49{,}840$.

## 5. Cumulative loss

Four quantities measure different things and are recorded separately:

| Measure | Definition |
|---|---|
| Bit erasure | States in which a prune zeroes a set bit |
| Collision | $\lvert X\rvert-\lvert X_k\rvert$, outputs no longer reachable |
| Worst-case garbage | $G_k=\lceil\log_2\max_y m_k(y)\rceil$, with $m_k(y)=\lvert\{x:E^k(x)=y\}\rvert$ |
| Average loss | $H(X\mid E^k(X))$ in bits, for a uniform initial state |

$G_k$ is the number of extra bits that is necessary and sufficient, in the
worst case, to recover the initial state from the $k$-epoch output.

- **$G_{k+1}\ge G_k$.** Everything that reaches $y$ in $k$ epochs reaches
  $E(y)$ in $k+1$, so $\max_y m_k(y)$ never decreases *(tested)*.
- **$G_k=G_{\tau_{\rm img}}$ for $k\ge\tau_{\rm img}$.** From then on $E$
  permutes the outputs and fibre sizes do not change *(tested)*.
- **$G_k$ can settle earlier.** $\tau_{\rm img}$ bounds when the worst case
  settles; it does not locate it. Let $\tau_{\rm fib}$ be the first epoch whose
  largest fibre is already the final one. At (8,13) it is 1, while the image
  goes on shrinking for 102,585 epochs.
- **Average loss settles exactly at $\tau_{\rm img}$.** The image shrinks in an
  epoch exactly when two occupied fibres merge *(tested)*, and any merger
  strictly increases $H(X\mid E^k(X))$.

The worst case describes one unlucky output, the average describes them all.

| Loops | $\max m_1$ | $G_1$ | $\max m_{\tau}$ | $G_\tau$ | $\tau_{\rm fib}$ | $\tau_{\rm img}$ | $H$ at 1 | $H$ at $\tau_{\rm img}$ |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| (2,3) | 11 | 4 | 11 | 4 | 1 | 1 | 1.1892 | 1.1892 |
| (3,4) | 23 | 5 | 23 | 5 | 1 | 1 | 0.8128 | 0.8128 |
| (3,5) | 39 | 6 | 39 | 6 | 1 | 1 | 0.8052 | 0.8052 |
| (4,6) | 121 | 7 | 121 | 7 | 1 | 41 | 1.3025 | 3.9925 |
| (5,6) | 95 | 7 | 95 | 7 | 1 | 1 | 0.3048 | 0.3048 |
| (5,7) | 159 | 8 | 159 | 8 | 1 | 1 | 0.2839 | 0.2839 |
| (4,8) | 625 | 10 | 625 | 10 | 1 | 8 | 4.0716 | 6.5208 |
| (6,6) | 729 | 10 | 729 | 10 | 1 | 6 | 5.3492 | 6.2025 |
| (6,8) | 529 | 10 | 529 | 10 | 1 | 112 | 0.7381 | 6.3799 |
| (6,9) | 1,331 | 11 | 1,331 | 11 | 1 | 228 | 1.8976 | 7.8033 |
| (8,12) | 14,641 | 14 | 37,878 | 16 | 157 | 198 | 2.5272 | 11.9238 |
| (8,13) | 8,447 | 14 | 8,447 | 14 | 1 | 102,585 | 0.0537 | 5.7595 |

None of these is a heat or an energy cost.

## 6. Audit registers

- `tests/audit-results.tsv` has one row per numerical result: source commit,
  loop pair, starting conditions, assertion, expected value and method.
  `@k` in an assertion means after $k$ epochs; `a*b` in a list means the value
  $a$, $b$ times. `tau_fibre` is $\tau_{\rm fib}$.
- `tests/audit-cards.tsv` links each GINT card, for v0.2 and v0.3, to the test
  assertions it rests on, with its state space, classification, loss,
  obstruction and compatibility warrant.

`make test` recomputes the first and compares it exactly. For the second, it
fails if a card names an assertion that no longer exists or no longer passes.
Two cards, for the tensor representation and the physical adapter, rest on no
test and say so. Verdicts and classifications are written by hand; the tests
check their support, not their wording.

## 7. Scope

The results are exact for the twelve loop pairs listed, and nothing is
extrapolated to others. The theorem of section 4 and the relations of sections
2 and 5 hold for every pair. This definition adds no taxonomy nodes, edges,
correspondences or synergy tracks.
