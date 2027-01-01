# MOOP v0.1 (historical record)

Superseded by [model-v0.2.md](model-v0.2.md).

**The 19/19 result below is illustrative fixture validation, not validation
against the actual Moop core.** Its Python script and captured output are not
in this repository. The authoritative baseline is `tests/test_state_model.c`
and `tests/exhaustive.c`.

| v0.1 | v0.2 |
|---|---|
| State is a bit assignment on sites | Cells, heads, marks and tick count |
| Operator support is fixed per operator | Support depends on the configuration |
| Two operator classes | Three: bijective, embedding, lossy |
| MAYBE grouped with information-losing operations (§7) | MAYBE is an embedding |
| Trace cycles attributed to execution history | Cycles live in the state graph; execution history is acyclic |
| Branch commit as the irreversible example | Pruning |
| Reflection fixture | Reflection is open |

The original text follows, unedited.

---

MOOP v0.1 — Working Definition Candidate and Finite-Witness Benchmarks
Date: 2027-01-01
Status: [Definition — candidate]
Taxonomy impact: zero S7 node changes; zero RM-edge changes; zero CORR changes; zero SYN changes; no RME-7 kernel changes.
1. Architectural disposition
MOOP is treated as a fourth geometric-engine benchmark target. Its primary carrier is discrete and combinatorial; tensor algebra supplies compositional local operators. The other engine assignments remain:
- CCG_top: discrete substrate and trace incidence;
- tensor algebra / tensor networks (Tier 2.1 / 4.1): local operator representation and composition;
- RME-7: conditional only, for a separately declared continuous or hybrid physical/adaptive realization;
- ATG: NOT-INDICATED for the current Moop substrate because no arithmetic-place, valuation, or global–local balance structure is declared.
The logically irreversible operator class is denoted Op_tensor^irr; diss is reserved for a physically instantiated dissipative process. The word geometry does not identify these carriers. MOOP is not an ATG instantiation, and exact CCNOT transitions are not to be forced into an RME-7 stochastic differential equation.
2. Four typing corrections incorporated
2.1 Separate memory substrate and execution history
The carrier uses two different structures:
\[
K_{\rm mem}\qquad\text{and}\qquad K_{\rm trace}.
\]
K_mem is the oriented cell complex for memory sites and declared topological adjacency. Its incidence coboundary is induced by the oriented cells. A local operator's support is separately declared by a support relation
\[
\operatorname{Supp}:\operatorname{Op}\to\mathcal P(V(K_{\rm mem})).
\]
A support set may be represented by a cell when it belongs to the declared cell structure, but an arbitrary gate hyperedge is not automatically a cell of a regular cell complex. This prevents gate-support bookkeeping from silently changing the topology.

K_trace is a directed event DAG whose edges carry operator labels and whose vertices identify execution checkpoints. Distinct paths remain distinct even when their terminal memory projections agree.

If two directed paths \(\tau_1,\tau_2\) have the same initial and terminal trace vertices, then, in the underlying oriented graph chain complex,
\[
\partial(\tau_1-\tau_2)=0.
\]
Thus their difference is a 1-cycle. A nonzero history-sensitive period additionally requires a declared 1-cochain observable \(\omega\) satisfying
\[
\langle\omega,\tau_1-\tau_2\rangle\ne0.
\]
Endpoint equality alone does not guarantee a nonzero period. The trace path and its observable must both be retained.
2.2 Separate reversible and logically irreversible operators
The reversible core is represented by fixed-arity bijective permutation tensors over \(\mathbb R\) with entries in \(\{0,1\}\):
\[
\mathsf{Op}_{\otimes}^{\rm rev}.
\]
For a square matrix representation, these satisfy
\[
U^TU=I.
\]
They preserve the declared wire count and do not introduce copying or deletion maps. The arity/resource discipline is part of the operator type; orthogonality alone is not a substitute for declaring input and output wires.

The non-bijective class is more precisely named
\[
\mathsf{Op}_{\otimes}^{\rm irr}
\]
for logically irreversible deterministic functional tensors. Physical dissipation is not inferred from logical non-injectivity alone; it requires a separately declared physical implementation. For a deterministic map matrix \(M^y{}_x\), columns contain one 1 and row sums give fibre multiplicities:
\[
m(y)=\sum_x M^y{}_x.
\]
If an output has more than one preimage, \(M^TM\ne I\). The matrix transpose is not a unique inverse; it maps an output basis vector to the sum of its preimage basis vectors.

The worst-case number of garbage bits needed to distinguish all inputs within each output fibre is
\[
b_{\rm garbage}=\left\lceil\log_2\max_y m(y)\right\rceil.
\]
This is a worst-case reversible-embedding bound, not an average Landauer cost. For an input random variable \(X\) and output \(Y=f(X)\), the average discarded information is distribution-dependent and is represented by \(H(X\mid Y)\). A Landauer work/heat bound requires a physical reset model, temperature, bath, and thermodynamic assumptions; it is not a numerical prediction from a Boolean map alone. See the Stanford Encyclopedia of Philosophy discussion of Landauer's principle and Faist et al., The minimal work cost of information processing.
2.3 Memory as separable classical sections
A classical memory assignment on \(N\) sites is a bit-valued section
\[
s:V(K_{\rm mem})\to\{0,1\},
\]
with a basis-product representation
\[
|s\rangle=\bigotimes_{v\in V(K_{\rm mem})}|s_v\rangle
\in (\mathbb R^2)^{\otimes N}.
\]
The section is stored as an \(O(N)\) bit assignment, not as an explicitly materialized vector of dimension \(2^N\). The section and the tensor ket are related representations, not literally the same typed object: the former is a discrete assignment; the latter is its basis embedding.

A deterministic operator supported on a fixed subset of sites maps a basis assignment to another basis assignment. Hence the represented state remains a rank-one product of local basis vectors. This does not claim that arbitrary quantum superpositions or entangled states are part of classical Moop memory.

For pure local tensor actions, disjoint supports commute:
\[
S_1\cap S_2=\varnothing
\quad\Longrightarrow\quad
[U_{S_1}\otimes I, U_{S_2}\otimes I]=0.
\]
Overlapping supports need not commute; their commutator is determined by the actual operators. This formalizes local concurrency but does not, by itself, prove that a physical implementation eliminates all centralized control or communication bottlenecks.
2.4 Reflection as a meta-level partial map
Reflection acts on an extended computational state:
\[
\mathsf{Reflect}:
(K_{\rm mem},s,\tau,\Pi)
\dashrightarrow
(K'_{\rm mem},s',\tau',\Pi').
\]
The tag is mandatory, but the tag itself is not a proof:
- LOG_PRESERVING_REV requires an inverse/reconstruction witness on the declared domain of the extended state;
- BRANCH_COMMITTING_IRR records branch pruning, the commit event, and the information discarded or retained as garbage.
A branch commit can still be reversible at the extended level if the pruned branch information is retained. It is logically irreversible only when that distinguishing information is actually discarded from the declared state.
3. Refined candidate tuple
\[
\boxed{
\begin{aligned}
\mathsf{MOOP}_{\rm v0.1}=\Big(&K_{\rm mem},\operatorname{Supp},\mathsf{Mem},\\
&\mathsf{Op}_{\otimes}^{\rm rev}\sqcup\mathsf{Op}_{\otimes}^{\rm irr},\\
&K_{\rm trace},\mathsf{Trace},\mathsf{Reflect}\Big).
\end{aligned}
}
\]
The reversible class, logically irreversible class, trace structure, and reflection meta-step have separate typing and custody. The physical-dissipation interpretation is an extension rather than a primitive of the exact discrete core.
4. Important cyclic-orbit correction
For simultaneous unit shifts on the product of cyclic tapes \(\mathbb Z_{L_A}\times\mathbb Z_{L_B}\),
\[
(a,b)\mapsto(a+1\bmod L_A,b+1\bmod L_B),
\]
the orbit period is
\[
\operatorname{lcm}(L_A,L_B),
\]
while the number of distinct orbits is
\[
\gcd(L_A,L_B).
\]
For \(L_A=6,L_B=4\), there are two orbits, each of period twelve. The benchmark tests both, rather than describing the gcd as the period.
5. Finite-witness benchmark results
The Python/NumPy benchmark executed 19 checks:
\[
\boxed{19\;\text{PASS}\quad/\quad0\;\text{FAIL}\quad/\quad19\;\text{total}.}
\]
These are finite fixture results, not a proof of every possible Moop implementation.
T1 — Minimality and negative controls
- The memory incidence complex satisfies \(d_1d_0=0\), but the substrate alone has no update semantics; a transition request without a typed operator is rejected.
- The CCNOT permutation belongs to the reversible class; AND does not.
- Memory endpoints alone do not reconstruct distinct execution histories.
- For AND, \(A^TA\ne I\), and \(A^T\) maps output 0 to the sum of three preimage basis vectors rather than to a unique inverse.
For AND, the fibre sizes are \((3,1)\), so two garbage bits are necessary and sufficient in the tested fixed-width encoding. A concrete injective encoding of input by (output, garbage) was verified.
T2 — Expressivity
CCNOT. The order-six tensor
\[
U^{a'b'c'}{}_{abc}
=\delta_{a'a}\delta_{b'b}\delta_{c',c\oplus ab}
\]
reshapes to an \(8\times8\) permutation matrix. It swaps 110 and 111, fixes the other six basis states, and satisfies
\[
U^TU=I,\qquad U^2=I.
\]
“Order-six” refers to the number of tensor indices; it should not be confused with matrix rank or tensor rank.

Cyclic tape loops. The \((6,4)\) simultaneous-shift fixture has period 12 and orbit count 2.

Concurrency. Disjoint CCNOT supports commute in the finite witness. Overlapping supports are shown not to commute in a selected witness where one gate changes a control bit of the other.

Trace. Two paths from the same start to the same terminal checkpoint give a zero-boundary chain difference. A separately declared edge observable has nonzero pairing with that cycle.

Memory locality. A 64-site bit assignment remains a bit assignment under the tested local deterministic updates. Its representation stays \(O(N)\); no dense \(2^N\)-component state vector is materialized.
T3 — Closure
- A composition of CNOT and CCNOT remains a bijective permutation tensor.
- An illustrative reflection meta-step on the extended state has an explicit inverse witness.
- A reversible permutation followed by AND is classified logically irreversible; the preimage multiplicity and loss ledger propagate.
- A branch-commit fixture records the pruned branch identity and commit event.
The reflection test is a typing witness, not a claim that the complete Moop reflection procedure has already been formalized or proven reversible.
T4 — GINT v0.2 audit cards
Six cards were emitted using the full GINT v0.2 tuple: declared domain D, certified preservation Pres_cert, observed/actual preservation Pres_actual, Loss, Obstr, Warrant, and Warrant_compat. Certified preservation is not silently equated with actual preservation. The cards are:
Interface	Verdict	Scope
MOOP ↔ CCG_top	MATCH	Incidence and trace-chain structure; not gate semantics
Reversible Moop ↔ tensor contraction	MATCH	Exact finite permutation-gate composition
Logically irreversible Moop ↔ tensor contraction	CONDITIONAL	Deterministic map and fibre semantics; no physical dissipation inferred
Exact discrete Moop ↔ RME-7	NOT-INDICATED	No continuous/hybrid realization declared
Moop ↔ ATG	NOT-INDICATED	No places, valuations, or global–local balance data
Logical irreversibility ↔ Landauer physical adapter	CONDITIONAL	Requires a physical erasure model and input distribution
The tensor-tensor match is limited to the finite exact tensor representation and composition tested here. It does not imply that every tensor-network formalism, quantum model, or hardware architecture is identical to Moop.
6. Landauer diagnostic for the AND fixture
For uniform two-bit inputs to AND:
\[
P(Y=0)=\tfrac34,\qquad P(Y=1)=\tfrac14.
\]
The output entropy is
\[
H(Y)= -\tfrac34\log_2\tfrac34-\tfrac14\log_2\tfrac14
\approx0.811278\;\text{bits}.
\]
Since \(H(X)=2\) bits,
\[
H(X\mid Y)=H(X)-H(Y)
\approx1.188722\;\text{bits}.
\]
This is the average information about the input not recoverable from the output for this input distribution. The worst-case fibre still requires two garbage bits in a fixed-width reversible embedding. Neither number is an energy measurement. A physical Landauer work/heat calculation requires the physical realization and reset assumptions.
7. What the benchmark does not establish
1. It does not prove that a physical Moop machine can be built with no centralized controller. Disjoint-support commutation is an algebraic concurrency property, not a hardware-performance result.
2. It does not prove that the actual 73-check/reflection/selvage procedure has a reversible extension. That requires the actual state and schedule transition map plus an inverse or loss witness.
3. It does not establish a thermodynamic cost for AND, MAYBE, or branch commitment. Logical information loss is recorded; physical dissipation remains conditional.
4. It does not establish ATG or RME-7 applicability. Both remain outside the current exact-discrete core.
5. It does not add taxonomy nodes, edges, correspondences, or synergy tracks.
8. Reproducibility
Run with Python 3 and NumPy:
python MOOP_v0.1_benchmarks.py
The script prints all 19 checks, numerical diagnostics, and the six GINT audit cards, including the composite-domain and compatibility-warrant fields. The captured output is provided separately.
9. Disposition
MOOP v0.1 remains [Definition — candidate]. The finite-witness suite passes, and the proposed architecture is now precise enough for the next stage of formalization. The next meaningful upgrade is not adding more geometric primitives; it is replacing the illustrative reflection and trace fixtures with the actual Moop transition/schedule semantics, then proving the reversible or information-losing properties of those concrete operations.
