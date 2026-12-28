#!/usr/bin/env python3
"""An independent model of certified mirrors (docs/foundations.md, F11-F14).

Not part of `make test`: an optional check, run and reported with the
stages that concern numbers. It shares no code with moop, only the
fractions model beside it (arithmetic.py). For random forwards f, with
`g mirrors f` and `h mirrors g` taught once, before any forward:

  - wherever f succeeds, g gives the input back;
  - on any number, g answers as the inverted steps do in Python's
    fractions, or is refused at the same step; and where it answers, f
    gives the number back. So g is defined exactly on the image of f;
  - h answers as f does, refusals included.

Usage:  python3 tests/model/mirrors.py BINARY [SEED ...]
"""
import random
import sys
from fractions import Fraction

from arithmetic import M, chain, expected, number, run, text

INVERSE = {'plus': 'minus', 'minus': 'plus', 'times': 'over', 'over': 'times'}


def main():
    binary = sys.argv[1]
    seeds = [int(s) for s in sys.argv[2:]] or [1, 2, 3]
    forwards = total = agree = round_trips = refused = 0
    for seed in seeds:
        rng = random.Random(seed)
        lines, wants = ['world g mirrors f', 'world h mirrors g'], ['', '']

        def ask(line, want):
            lines.append(line)
            wants.append(want)

        for _ in range(1500):
            start, steps = chain(rng)
            steps = [(w, n) for w, n in steps if n != 0 or w in ('plus', 'minus')]
            back = [(INVERSE[w], n) for w, n in reversed(steps)]
            forwards += 1
            ask('world f x is x ' + ' '.join(f"{w} {text(n)}" for w, n in steps), '')
            for x in (start, number(rng, False), number(rng, True)):
                kind, y = expected(x, steps)
                ask(f"world f {text(x)}", y)
                ask(f"world h {text(x)}", y)
                if kind == 'value':
                    ask(f"world g {y}", text(x))
                    round_trips += 1
            for y in (number(rng, False), number(rng, True),
                      Fraction(rng.choice([1, -1]) * (M - rng.randint(0, 2)))):
                kind, x = expected(y, back)
                ask(f"world g {text(y)}", x)
                if kind == 'value':
                    ask(f"world f {x}", text(y))
                    round_trips += 1
                else:
                    refused += 1
        got = run(binary, lines)
        for line, g, w in zip(lines, got, wants):
            total += 1
            agree += g == w
            if g != w:
                print(f"seed {seed}: {line}: expected {w!r}, got {g!r}")
        if len(got) != len(lines):
            print(f"seed {seed}: {len(got)} answers for {len(lines)} lines")
            agree = -1
    print(f"{binary}: seeds {seeds}: {forwards} forwards; as the model says "
          f"{agree} of {total} lines; {round_trips} round trips, "
          f"{refused} refusals outside the image")
    return 0 if agree == total else 1


if __name__ == '__main__':
    sys.exit(main())
