#!/usr/bin/env python3
"""An independent model of arithmetic on numbers (docs/foundations.md, F5, F10).

Not part of `make test`: an optional check, run and reported with the
stages that concern numbers. It shares no code with moop. Python's
fractions decide what each chain must answer:

  - steps run left to right, and each result is reduced before the next;
  - a step is refused if and only if its exact reduced result has a
    numerator or denominator above 2^63 - 1, or it divides by 0. The
    refusal names that step.

Each chain is also run as a taught body, `world mI x is x times 9/5 ...`,
and must give the same result.

Usage:  python3 tests/model/arithmetic.py BINARY [SEED ...]
"""
import random
import subprocess
import sys
from fractions import Fraction

M = 2**63 - 1
STEPS = {
    'plus': lambda a, b: a + b,
    'minus': lambda a, b: a - b,
    'times': lambda a, b: a * b,
    'over': lambda a, b: a / b,
}


def text(v):
    if v.denominator == 1:
        return str(v.numerator)
    return f"{v.numerator}/{v.denominator}"


def fits(v):
    return abs(v.numerator) <= M and v.denominator <= M


def expected(start, steps):
    v = start
    for word, n in steps:
        if word == 'over' and n == 0:
            return ('zero', f"error: {text(v)} over 0 divides by 0")
        r = STEPS[word](v, n)
        if not fits(r):
            return ('unfit', f"error: {text(v)} {word} {text(n)} cannot be "
                    "represented: reduced, its numerator and denominator must "
                    f"be at most {M}")
        v = r
    return ('value', text(v))


def number(rng, near):
    if not near:
        v = Fraction(rng.randint(-50, 50), rng.randint(1, 12))
    else:
        def part():
            r = rng.random()
            if r < 0.4:
                return M - rng.randint(0, 3)
            if r < 0.7:
                return rng.getrandbits(rng.randint(1, 63)) or 1
            return rng.randint(1, 6)
        v = Fraction(part() * rng.choice([1, -1]), part())
    return v


def chain(rng):
    near = rng.random() < 0.6
    start, v, steps = number(rng, near), None, []
    v = start
    for _ in range(rng.randint(1, 6)):
        word = rng.choice(list(STEPS))
        n = number(rng, near)
        if near and v is not None and rng.random() < 0.5:
            # aim the result at the edge of what fits, from either side
            target = Fraction(rng.choice([1, -1]) * (M + rng.randint(-2, 2)),
                              rng.choice([1, 1, 2, 3, M, M - 1]))
            aimed = {'plus': lambda: target - v, 'minus': lambda: v - target,
                     'times': lambda: target / v if v else n,
                     'over': lambda: v / target}[word]()
            if fits(aimed):
                n = aimed
        steps.append((word, n))
        if v is not None and not (word == 'over' and n == 0):
            v = STEPS[word](v, n)
            if not fits(v):
                v = None
        else:
            v = None
    return start, steps


def run(binary, lines):
    proc = subprocess.run([binary], input='\n'.join(lines) + '\nquit\n',
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          text=True)
    return [x.strip() for x in proc.stdout.split('moop> ')[1:]][:len(lines)]


def main():
    binary = sys.argv[1]
    seeds = [int(s) for s in sys.argv[2:]] or [1, 2, 3]
    total = agree = 0
    kinds = {'value': 0, 'zero': 0, 'unfit': 0}
    for seed in seeds:
        rng = random.Random(seed)
        chains = [chain(rng) for _ in range(4000)]
        tails = [' '.join(f"{w} {text(n)}" for w, n in steps)
                 for _, steps in chains]
        direct = run(binary, [f"{text(s)} {t}"
                              for (s, _), t in zip(chains, tails)])
        # one name, taught again for each chain
        lines = []
        for (s, _), t in zip(chains, tails):
            lines += [f"world m x is x {t}", f"world m {text(s)}"]
        taught = run(binary, lines)[1::2]
        for (s, steps), t, d, b in zip(chains, tails, direct, taught):
            kind, what = expected(s, steps)
            kinds[kind] += 1
            for how, got in (('written out', d), ('taught', b)):
                total += 1
                agree += got == what
                if got != what:
                    print(f"seed {seed}, {how}: {text(s)} {t}: "
                          f"expected {what!r}, got {got!r}")
    print(f"{binary}: seeds {seeds}: {sum(kinds.values())} chains, each written "
          f"out and taught; as the model says {agree} of {total} "
          f"({kinds['value']} values, {kinds['unfit']} that do not fit, "
          f"{kinds['zero']} divisions by 0)")
    return 0 if agree == total else 1


if __name__ == '__main__':
    sys.exit(main())
