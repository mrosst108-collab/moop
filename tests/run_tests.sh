#!/bin/sh
# Smoke tests for the moop interpreter. Run via `make test`.
set -e
BIN=${BIN:-build/moop}
fail=0

check() {
    desc=$1; expected=$2; actual=$3
    if [ "$actual" = "$expected" ]; then
        echo "ok   - $desc"
    else
        echo "FAIL - $desc (expected '$expected', got '$actual')"
        fail=1
    fi
}

check "--version prints version" "moop 0.12.0" "$("$BIN" --version)"
check "core unit tests pass" "0" "$(build/test_core > /dev/null; echo $?)"
# Artifact identity only: the copy of the wiring-1 trace kept by the related
# Selvage tree is moop's file, byte for byte. This runs neither language;
# moop's run is test_wiring_1_trace, Selvage's is in its own suite.
check "Selvage's stored copy of the wiring-1 trace is moop's file (no language is run)" "same" "$(cmp -s related/selvage/tests/programs/ccnot_tape.trace tests/tape_vectors.txt && echo same)"
check "number unit tests pass with the default 128-bit implementation" "0" "$(build/test_number > /dev/null; echo $?)"
check "number unit tests pass with the portable implementation, forced" "0" "$(build/test_number_portable > /dev/null; echo $?)"
check "the forced build really uses the portable implementation" "wide: portable" "$(build/test_number_portable | head -1)"
check "quit exits the repl cleanly" "0" "$(printf 'quit\n' | "$BIN" >/dev/null 2>&1; echo $?)"
check "repl reports lex errors" "error: unexpected character '@'" "$(printf 'a @ b\nquit\n' | "$BIN" 2>&1 >/dev/null)"

# evaluation: is binds, bare expressions print
check "is binds and names evaluate" "1" "$(printf 'x is 42\nx\nquit\n' | "$BIN" 2>/dev/null | grep -c 42)"
check "the article births protos" "1" "$(printf 'a world\nquit\n' | "$BIN" 2>/dev/null | grep -c 'a proto')"
check "an births too" "1" "$(printf 'an world\nquit\n' | "$BIN" 2>/dev/null | grep -c 'a proto')"
check "is without an article aliases" "1" "$(printf 'd is a world\nalias is d\nalias inherits d\nquit\n' | "$BIN" 2>/dev/null | grep -c false)"
check "is with the article introduces" "1" "$(printf 'd is a world\nr is a d\nr inherits d\nquit\n' | "$BIN" 2>/dev/null | grep -c true)"
check "births come from protos only" "error: births come from protos" "$(printf 'a 5\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "generate is no longer a special word" "error: nothing in the lineage hosts \"generate\"" "$(printf 'world ask generate\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "inheritance is a lineage predicate" "1" "$(printf 'c is a world\nc <- world\nquit\n' | "$BIN" 2>/dev/null | grep -c true)"
check "grandchildren do not lie about lineage" "1" "$(printf 'c is a world\ng is a c\ng <- world\nquit\n' | "$BIN" 2>/dev/null | grep -c false)"

# maybe: unpredictable-looking but replayable
run1=$(printf 'coin is a world\ncoin -> maybe\ncoin -> maybe\ncoin -> maybe\nquit\n' | "$BIN" 2>&1)
run2=$(printf 'coin is a world\ncoin -> maybe\ncoin -> maybe\ncoin -> maybe\nquit\n' | "$BIN" 2>&1)
check "maybe is replayable across runs" "$run1" "$run2"

# teaching: user-defined messages are stored chains
check "taught messages answer and delegate" "1" "$(printf 'dog is a world\ndog -> answer is 42\nrex is a dog\nrex -> answer\nquit\n' | "$BIN" 2>/dev/null | grep -c 42)"
check "the receiver is the one asked, even delegated" "1" "$(printf 'dog is a world\ndog ask who is inherits dog\nrex is a dog\nrex ask who\nquit\n' | "$BIN" 2>/dev/null | grep -c true)"
check "headless chains address the world at top level" "1" "$(printf 'ask maybe\nquit\n' | "$BIN" 2>/dev/null | grep -cE 'true|false')"
check "self is no longer a special word" "error: unknown name 'self'" "$(printf 'self\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "re-teaching replaces the chain" "1" "$(printf 'dog is a world\ndog -> answer is 1\ndog -> answer is 2\ndog -> answer\nquit\n' | "$BIN" 2>/dev/null | grep -c ' 2$')"
check "innate messages cannot be redefined" "error: value is innate" "$(printf 'world -> value is 1\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "runaway recursion is caught" "error: message recursion too deep" "$(printf 'dog is a world\ndog ask loop is ask loop\ndog ask loop\nquit\n' | "$BIN" 2>&1 >/dev/null)"

# vocabulary: words and arrows are the same operators
check "word vocabulary evaluates" "1" "$(printf 'c is a world\nc inherits world\nquit\n' | "$BIN" 2>/dev/null | grep -c true)"

# pythonic whitespace: trailing is opens an indented block
check "block teaching delegates" "1" "$(printf 'dog is a world\ndog ask mood is\n    ask maybe\n\nrex is a dog\nrex ask mood\nquit\n' | "$BIN" 2>/dev/null | grep -cE 'true|false')"
check "name blocks answer with the last value" "1" "$(printf 'treasure is\n    a world\n    42\n\ntreasure\nquit\n' | "$BIN" 2>/dev/null | grep -c ' 42$')"
check "unindented block lines are refused" "error: expected an indented line or a blank line" "$(printf 'dog is a world\ndog ask mood is\nself ask maybe\nquit\n' | "$BIN" 2>&1 >/dev/null | head -1)"
check "empty bodies are refused" "error: the definition body is empty" "$(printf 'dog is a world\ndog ask mood is\n\nquit\n' | "$BIN" 2>&1 >/dev/null | head -1)"
check "nested definitions are refused" "error: definitions cannot nest (yet)" "$(printf 'dog is a world\ndog ask mood is\n    x is 1\nquit\n' | "$BIN" 2>&1 >/dev/null | head -1)"

# bijection: every <-> is an involution — twice is identity
vals=$(printf 'c is a world\nc -> value\n5 <-> c\nc -> value\n5 <-> c\nc -> value\nquit\n' | "$BIN" 2>/dev/null | grep -oE '[0-9]+$' | tail -3)
v1=$(echo "$vals" | sed -n 1p); v2=$(echo "$vals" | sed -n 2p); v3=$(echo "$vals" | sed -n 3p)
check "value <-> body applied twice is identity" "$v1" "$v3"
check "value <-> body actually transforms" "yes" "$([ "$v1" != "$v2" ] && echo yes)"

# mirrors 0 is the identity idiom: a body answers with its receiver, and
# the body is left as it was (retained 2026-11-18)
check "mirrors 0 answers with the receiver, even when delegated" "true" "$(printf 'box is a world\nbox ask me is mirrors 0\nkid is a box\nkid ask me inherits box\nquit\n' | "$BIN" 2>/dev/null | grep -oE 'true|false')"
idv=$(printf 'box is a world\nbox ask me is mirrors 0\nbox ask value\nbox ask me ask value\nbox ask value\nquit\n' | "$BIN" 2>/dev/null | sed '1,2d' | grep -oE '[0-9]+$' | tr '\n' ' ')
check "mirrors 0 leaves the body's value as it was" "yes" "$(echo $idv | awk '{print ($1==$2 && $2==$3 && NF==3) ? "yes" : "no"}')"

ex=$(printf 'box is a world\noth is a world\nbox -> value\noth -> value\nbox <-> oth\nbox -> value\noth -> value\nquit\n' | "$BIN" 2>/dev/null | grep -oE '[0-9]+$' | tail -4)
x1=$(echo "$ex" | sed -n 1p); y1=$(echo "$ex" | sed -n 2p)
x2=$(echo "$ex" | sed -n 3p); y2=$(echo "$ex" | sed -n 4p)
check "body <-> body exchanges one way" "$x2" "$y1"
check "body <-> body exchanges the other way" "$y2" "$x1"

# honesty: what is not implemented says so
check "oversized values are refused, not truncated" "error: an 8-cell loop carries at most 255" "$(printf 'c is a world\n256 <-> c\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "number-number bijection is honestly absent" "error: a bijection relates a value and a body, or two bodies" "$(printf '1 <-> 2\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "the largest number literal is read exactly" "9223372036854775807" "$(printf '9223372036854775807\nquit\n' | "$BIN" 2>/dev/null | sed -e '1,2d' -e 's/moop> //g' -e '/^$/d')"
check "a number literal one past it is refused, not saturated" "error: 9223372036854775808 cannot be represented: reduced, its numerator and denominator must be at most 9223372036854775807" "$(printf '9223372036854775808\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a long literal is refused, not cut short" "1" "$(printf '99999999999999999999999999999999999999\nquit\n' | "$BIN" 2>&1 >/dev/null | grep -c 'cannot be represented')"
check "unknown names are reported" "error: unknown name 'ghost'" "$(printf 'ghost\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "unhosted messages are reported" "error: nothing in the lineage hosts \"dance\"" "$(printf 'world -> dance\nquit\n' | "$BIN" 2>&1 >/dev/null)"

# messages that take something (0.8.0; docs/arguments.md, Q1-Q5)
P=tests/programs
check "argument sends and teachings, as a program" "$(cat $P/arguments.out)" "$("$BIN" $P/arguments.moop 2>&1)"
check "and, or, nand, nor and xor on truth values, as a program" "$(cat $P/logic.out)" "$("$BIN" $P/logic.moop 2>&1)"
A='box is a world\nbox add n is mirrors n\nbox x n is n\n'
check "a second argument is refused (a number)" "error: add takes one argument, and '6' would be a second" "$(printf "${A}box add 5 6\nquit\n" | "$BIN" 2>&1 >/dev/null)"
check "a second argument is refused (a word)" "error: add takes one argument, and 'x' would be a second" "$(printf "${A}box add 5 x\nquit\n" | "$BIN" 2>&1 >/dev/null)"
check "box add 5 x 7 is a pipeline: what box add 5 answers is sent x with 7" "7" "$(printf "${A}box add 5 x 7\nquit\n" | "$BIN" 2>&1 | sed -e '1,2d' -e 's/moop> //g' -e '/^$/d')"
pipe=$(printf "${A}box add 5 x 7\nbox ask value\nquit\n" | "$BIN" 2>&1 | sed -e '1,2d' -e 's/moop> //g' -e '/^$/d' | tail -1)
plain=$(printf "${A}box add 5\nbox ask value\nquit\n" | "$BIN" 2>&1 | sed -e '1,2d' -e 's/moop> //g' -e '/^$/d' | tail -1)
check "in that pipeline box add 5 still deposits 5" "$plain" "$pipe"
check "a message that takes something needs its argument" "error: 'add' stands where a message stands, and nothing follows it: it needs an argument" "$(printf "${A}box add\nquit\n" | "$BIN" 2>&1 >/dev/null)"
check "ask gives nothing: box ask add 5 is refused" "error: ask sends a message that takes nothing: to give add something, write it without ask" "$(printf "${A}box ask add 5\nquit\n" | "$BIN" 2>&1 >/dev/null)"
check "a body cannot give its own receiver something (Q3)" "error: ask sends a message that takes nothing, and a body cannot give its own receiver something" "$(printf "${A}box twice n is\n    ask add n\n\nquit\n" | "$BIN" 2>&1 >/dev/null)"
check "strict arity: a message that takes something is not asked" "error: add takes something: write it after add, without ask" "$(printf "${A}box ask add\nquit\n" | "$BIN" 2>&1 >/dev/null)"
check "strict arity: a message that takes nothing is given nothing" "error: size takes nothing: ask size" "$(printf "${A}box ask size is 4\nbox size 5\nquit\n" | "$BIN" 2>&1 >/dev/null)"
check "innate messages take nothing" "error: maybe takes nothing: ask maybe" "$(printf "${A}box maybe 5\nquit\n" | "$BIN" 2>&1 >/dev/null)"
check "a teaching without ask must name what it takes" "error: 'helper' takes something here, and nothing names it: write 'ask helper' to teach a message that takes nothing" "$(printf "${A}box helper is 1\nquit\n" | "$BIN" 2>&1 >/dev/null)"
check "what a message takes is named by a word" "error: the word after add names what it takes: write a name there, not a value" "$(printf "${A}box add 5 is 3\nquit\n" | "$BIN" 2>&1 >/dev/null)"
check "a parameter is its own body's: another body does not see it" "error: unknown name 'n'" "$(printf "${A}box peek n is ask look\nbox ask look is n\nbox peek 5\nquit\n" | "$BIN" 2>&1 >/dev/null)"
check "logic relates truths only" "error: and relates two truths" "$(printf 'c is a world\nt is c inherits world\nt and c\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a truth value answers only the logic words and equals" "error: a truth value answers and, or, nand, nor, xor and equals, not \"add\"" "$(printf 'c is a world\nt is c inherits world\nt add 5\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a number answers its built-in messages and no others" "error: a number answers plus, minus, times, over and equals, not \"add\"" "$(printf '5 add 3\nquit\n' | "$BIN" 2>&1 >/dev/null)"

# arity across inheritance (ruled 2026-11-18): the nearest teaching decides,
# a mismatch is refused, and dispatch never falls back to an ancestor's teaching
check "the nearest teaching decides, down the lineage, and a parameter shadows an outer name" "$(cat $P/arity.out)" "$("$BIN" $P/arity.moop 2>&1)"
L='animal is a world\nanimal speak n is n\ncat is an animal\ncat ask speak is 9\nkitten is a cat\nanimal ask sound is 1\ncat sound n is n\n'
check "a child that re-teaches without a parameter refuses an argument; no fallback to the parent's" "error: speak takes nothing: ask speak" "$(printf "${L}cat speak 5\nquit\n" | "$BIN" 2>&1 >/dev/null)"
check "so does its descendant, which inherits the child's teaching" "error: speak takes nothing: ask speak" "$(printf "${L}kitten speak 5\nquit\n" | "$BIN" 2>&1 >/dev/null)"
check "a child that re-teaches with a parameter refuses ask; no fallback to the parent's" "error: sound takes something: write it after sound, without ask" "$(printf "${L}cat ask sound\nquit\n" | "$BIN" 2>&1 >/dev/null)"
check "the parent's teaching is unchanged when the parent is addressed" "error: speak takes something: write it after speak, without ask" "$(printf "${L}animal ask speak\nquit\n" | "$BIN" 2>&1 >/dev/null)"

# eager: the argument is evaluated before dispatch, and what it did stands
# even when dispatch refuses (f and a w births from w, then and refuses)
E='coin is a world\nw is a world\nf is w inherits coin\n'
refused=$(printf "${E}f and a w\nw ask value\nquit\n" | "$BIN" 2>/dev/null | sed -e '1,2d' -e 's/moop> //g' -e '/^$/d' | tail -1)
born=$(printf "${E}a w\nw ask value\nquit\n" | "$BIN" 2>/dev/null | sed -e '1,2d' -e 's/moop> //g' -e '/^$/d' | tail -1)
before=$(printf "${E}w ask value\nquit\n" | "$BIN" 2>/dev/null | sed -e '1,2d' -e 's/moop> //g' -e '/^$/d' | tail -1)
check "a refused logic message still births its argument, as a plain birth does" "$born" "$refused"
check "and the birth is seen: the generator is not where it was" "yes" "$([ "$refused" != "$before" ] && echo yes)"
check "the refusal is reported" "error: and relates two truths" "$(printf "${E}f and a w\nquit\n" | "$BIN" 2>&1 >/dev/null)"
# order: the receiver is evaluated first, then the argument
O='w is a world\nw pair other is other\n'
one=$(printf "${O}r is a w pair a w\nr ask value\nquit\n" | "$BIN" 2>/dev/null | sed -e '1,2d' -e 's/moop> //g' -e '/^$/d')
two=$(printf "${O}p is a w\nq is a w\np ask value\nq ask value\nquit\n" | "$BIN" 2>/dev/null | sed -e '1,2d' -e 's/moop> //g' -e '/^$/d' | tr '\n' ' ')
check "the receiver is born before the argument" "$(echo $two | cut -d' ' -f2)" "$one"
check "and the two births differ, so the order is seen" "yes" "$([ "$(echo $two | cut -d' ' -f1)" != "$(echo $two | cut -d' ' -f2)" ] && echo yes)"

# values (0.10.0; docs/foundations.md, Stage 2): exact bounded rationals,
# truth literals, canonical printing, one equals
check "literals, printing and equals on every kind, as a program" "$(cat $P/values.out)" "$("$BIN" $P/values.moop 2>&1)"
check "a denominator of 0 is refused" "error: 5/0 has a denominator of 0" "$(printf '5/0\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a part above 2^127 - 1 is refused as too large to read" "1" "$(printf '170141183460469231731687303715884105728/2\nquit\n' | "$BIN" 2>&1 >/dev/null | grep -c 'has a part too large to read')"
check "a part of exactly 2^127 - 1 is read" "1" "$(printf '170141183460469231731687303715884105727/170141183460469231731687303715884105727\nquit\n' | "$BIN" 2>/dev/null | sed -e '1,2d' -e 's/moop> //g' -e '/^$/d')"
check "a reducible part beyond 64 bits is read" "9223372036854775807" "$(printf '18446744073709551614/2\nquit\n' | "$BIN" 2>/dev/null | sed -e '1,2d' -e 's/moop> //g' -e '/^$/d')"
check "a reduced value beyond the bounds is refused" "1" "$(printf '18446744073709551616/2\nquit\n' | "$BIN" 2>&1 >/dev/null | grep -c 'cannot be represented')"
check "a negative denominator is not a literal" "error: unexpected character '/'" "$(printf '5/-3\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a literal is read when its line is read, even in a teaching" "error: 5/0 has a denominator of 0" "$(printf 'world ask m is 5/0\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "true and false are not names" "error: true is a truth value, not a name: it cannot be bound" "$(printf 'true is 5\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "equals is innate: a proto cannot be taught its own" "error: equals is innate" "$(printf 'box is a world\nbox equals n is n\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "equals takes something" "error: equals takes something: write it after equals, without ask" "$(printf '5 ask equals\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a body takes no fraction" "error: an 8-cell loop carries whole numbers from 0 to 255" "$(printf 'box is a world\n1/2 mirrors box\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "nor a negative number" "error: an 8-cell loop carries whole numbers from 0 to 255" "$(printf 'box is a world\n-1 mirrors box\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a number that is a whole number still deposits" "yes" "$(v=$(printf 'box is a world\nbox ask value\n10/2 mirrors box\nbox ask value\n5 mirrors box\nbox ask value\nquit\n' | "$BIN" 2>/dev/null | sed -e '1,2d' -e 's/moop> //g' -e '/^$/d' | grep -v proto | tr '\n' ' '); set -- $v; [ "$1" = "$3" ] && [ "$1" != "$2" ] && echo yes)"

# arithmetic (0.11.0; docs/foundations.md, Stage 3)
check "arithmetic, as a program" "$(cat $P/arithmetic.out)" "$("$BIN" $P/arithmetic.moop 2>&1)"
check "dividing by 0 is refused" "error: 5 over 0 divides by 0" "$(printf '5 over 0\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a result that does not fit is refused whole" "error: 9223372036854775807 plus 1 cannot be represented: reduced, its numerator and denominator must be at most 9223372036854775807" "$(printf '9223372036854775807 plus 1\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "an intermediate step that does not fit is refused, though the end would" "1" "$(printf '9223372036854775807 times 2 over 2\nquit\n' | "$BIN" 2>&1 >/dev/null | grep -c '^error: 9223372036854775807 times 2 cannot')"
check "arithmetic takes numbers only" "error: plus relates two numbers" "$(printf '5 plus true\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "not protos" "error: times relates two numbers" "$(printf '5 times world\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a truth value does no arithmetic" "error: a truth value answers and, or, nand, nor, xor and equals, not \"plus\"" "$(printf 'true plus 5\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a number cannot be taught arithmetic" "error: only protos host messages" "$(printf '5 plus n is n\nquit\n' | "$BIN" 2>&1 >/dev/null)"

# certified mirrors on numbers (0.12.0; docs/foundations.md, Stage 4)
check "mirrors on numbers, as a program" "$(cat $P/mirrors.out)" "$("$BIN" $P/mirrors.moop 2>&1)"
check "times 0 has no mirror" "error: f has no mirror: times 0 cannot be undone" "$(printf 'world g mirrors f\nworld f x is x times 0\nworld g 0\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "nor over 0" "error: f has no mirror: over 0 cannot be undone" "$(printf 'world g mirrors f\nworld f x is x plus 1 over 0\nworld g 1\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a name as an argument is not certified" "error: f has no mirror: what plus takes must be a written number" "$(printf 'k is 3\nworld g mirrors f\nworld f x is x plus k\nworld g 5\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "nor is the parameter" "error: f has no mirror: what times takes must be a written number" "$(printf 'world g mirrors f\nworld f x is x times x\nworld g 4\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a chain must start from the parameter" "error: f has no mirror: its chain must start from x" "$(printf 'world g mirrors f\nworld f x is 5 minus 3\nworld g 2\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "not from another name" "error: f has no mirror: its chain must start from x" "$(printf 'k is 3\nworld g mirrors f\nworld f x is k plus 1\nworld g 4\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "equals is not a step" "error: f has no mirror: \"equals\" is not a step that can be undone (plus, minus, times and over are)" "$(printf 'world g mirrors f\nworld f x is x plus 1 equals 2\nworld g 2\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "nor is ask" "error: f has no mirror: \"ask\" is not a step that can be undone (plus, minus, times and over are)" "$(printf 'world g mirrors f\nworld f x is x ask value\nworld g 2\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "nor is a deposit" "error: f has no mirror: \"mirrors\" is not a step that can be undone (plus, minus, times and over are)" "$(printf 'world g mirrors f\nworld f x is x mirrors world\nworld g 2\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "nor is a birth a start" "error: f has no mirror: its chain must start from x" "$(printf 'world g mirrors f\nworld f x is a x\nworld g 2\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a body of two lines has no mirror" "error: f has no mirror: its body is more than one line" "$(printf 'world g mirrors f\nworld f x is\n    x plus 1\n    x plus 2\n\nworld g 2\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a message that takes nothing has no mirror" "error: f has no mirror: it takes nothing" "$(printf 'world g mirrors f\nworld ask f is 7\nworld g 7\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a missing forward is refused when the mirror is sent" "error: g mirrors f, and nothing in the lineage was taught f" "$(printf 'world g mirrors f\nworld g 7\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a built-in message is not a forward" "error: g mirrors plus, and nothing in the lineage was taught plus" "$(printf 'world g mirrors plus\nworld g 7\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a mirror of itself is refused" "error: g has no mirror to give: its mirrors lead back to each other" "$(printf 'world g mirrors g\nworld g 7\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "so is a longer circle" "error: g has no mirror to give: its mirrors lead back to each other" "$(printf 'world g mirrors f\nworld f mirrors h\nworld h mirrors f\nworld g 7\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "the mirror of a mirror needs the same certificate" "error: f has no mirror: times 0 cannot be undone" "$(printf 'world g mirrors f\nworld h mirrors g\nworld f x is x times 0\nworld h 7\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a mirror refuses what its forward never reaches" "error: -9223372036854775807 minus 1 cannot be represented: reduced, its numerator and denominator must be at most 9223372036854775807" "$(printf 'world g mirrors f\nworld f x is x plus 1\nworld g -9223372036854775807\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a mirror takes something" "error: g takes something: write it after g, without ask" "$(printf 'world g mirrors f\nworld f x is x\nworld ask g\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "and it takes a number" "error: g is a mirror: it takes a number" "$(printf 'world g mirrors f\nworld f x is x\nworld g true\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "innate messages cannot be mirrors" "error: value is innate" "$(printf 'world value mirrors f\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "numbers cannot be taught mirrors" "error: only protos host messages" "$(printf '5 g mirrors f\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "the form is refused inside a definition" "error: definitions cannot nest (yet)" "$(printf 'world ask m is world g mirrors f\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "and inside a block" "error: definitions cannot nest (yet)" "$(printf 'world ask m is\n    world g mirrors f\n\nquit\n' | "$BIN" 2>&1 >/dev/null | head -1)"
check "nothing can follow the form" "error: teaching g as a mirror is a whole statement: nothing can follow it" "$(printf 'world g mirrors f plus 1\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a mirror is of a message, by name" "error: g is taught as a mirror here: after mirrors comes the name of the message it undoes" "$(printf 'world g mirrors 5\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a refused form teaches nothing" "7" "$(printf 'world g n is n\nworld g mirrors 5\nworld g 7\nquit\n' | "$BIN" 2>/dev/null | sed -e '1,2d' -e 's/moop> //g' -e '/^$/d')"
check "the teachings of forgotten mirrors are freed with them" "3" "$({ i=0; while [ $i -lt 300 ]; do printf 'p is a world\np f x is x plus 1\np g mirrors f\n'; i=$((i+1)); done; printf 'p g 4\n'; } > build/mirrors.moop; "$BIN" build/mirrors.moop 2>&1)"

# full-line comments (0.9.0; docs/foundations.md, F1-F3)
check "comments, inside and outside blocks, as a program" "$(cat $P/comments.out)" "$("$BIN" $P/comments.moop 2>&1)"
check "a comment line in the repl runs and prints nothing" "" "$(printf '; a note\n    ; an indented note\nquit\n' | "$BIN" 2>&1 | sed -e '1,2d' -e 's/moop> //g' -e '/^$/d')"
check "a comment line in the repl keeps a block open" "42" "$(printf 'treasure is\n    a world\n; a note\n    42\n\ntreasure\nquit\n' | "$BIN" 2>&1 | sed -e '1,2d' -e 's/moop> //g' -e 's/\.\.\.\.> //g' -e '/^$/d')"
check "a blank line after a comment line still closes the block" "error: an indented line belongs to a block, and none is open" "$(printf 'treasure is\n    a world\n; a note\n\n    42\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a comment line does not excuse an unindented line in a block" "error: expected an indented line or a blank line" "$(printf 'treasure is\n    a world\n; a note\n42\nquit\n' | "$BIN" 2>&1 >/dev/null | head -1)"
check "a body of comment lines only is empty" "error: the definition body is empty" "$(printf 'treasure is\n    ; nothing here\n\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "a semicolon after code is not a comment" "error: unexpected character ';'" "$(printf 'x is 5 ; five\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "nor after code in a block" "error: unexpected character ';'" "$(printf 'treasure is\n    42 ; the answer\n\nquit\n' | "$BIN" 2>&1 >/dev/null | head -1)"
T=build/files
mkdir -p $T
printf 'treasure is\n    a world\n    ; a note\n    ghost\n\n' > $T/body_line.moop
check "an error in a block names its real line, with comment lines between" "$T/body_line.moop:4: error: unknown name 'ghost'" "$("$BIN" $T/body_line.moop 2>&1)"
printf '; a note\nghost\n' > $T/count.moop
check "comment lines are counted in line numbers" "$T/count.moop:2: error: unknown name 'ghost'" "$("$BIN" $T/count.moop 2>&1)"
printf 'x is 5\n; a note \000 with a NUL\nx\n' > $T/nul_comment.moop
check "a comment line holding a NUL byte is still refused" "$T/nul_comment.moop:2: error: a NUL byte in the line" "$("$BIN" $T/nul_comment.moop 2>&1)"
printf 'x is 5\n;%01100d\nx\n' 0 > $T/long_comment.moop
check "a comment line too long is still refused" "$T/long_comment.moop:2: error: line too long" "$("$BIN" $T/long_comment.moop 2>&1)"

# running files: a file is a session without the banner and the prompts
P=tests/programs
check "a file prints the value of each statement that is not a definition" "$(cat $P/lineage.out)" "$("$BIN" $P/lineage.moop 2>&1)"
check "a file that runs exits 0" "0" "$("$BIN" $P/lineage.moop >/dev/null 2>&1; echo $?)"
repl=$({ cat $P/pets.moop; echo quit; } | "$BIN" 2>&1 | sed -e '1,2d' -e 's/moop> //g' -e 's/\.\.\.\.> //g' -e '/^$/d')
check "the same lines give the same values in a file and in the repl" "$repl" "$("$BIN" $P/pets.moop 2>&1)"
check "a file run twice gives the same values" "$("$BIN" $P/pets.moop 2>&1)" "$("$BIN" $P/pets.moop 2>&1)"
check "a file prints no banner and no prompt" "0" "$("$BIN" $P/pets.moop 2>&1 | grep -c -e 'moop' -e '> ')"

# a file stops at its first error, names the line, and exits 1
check "an error names the file and the line" "$P/stops.moop:3: error: unknown name 'ghost'" "$("$BIN" $P/stops.moop 2>&1 >/dev/null)"
check "nothing runs after the first error" "1" "$("$BIN" $P/stops.moop 2>/dev/null)"
check "what was printed before an error comes before it" "1
$P/stops.moop:3: error: unknown name 'ghost'" "$("$BIN" $P/stops.moop 2>&1)"
check "a file with an error exits 1" "1" "$("$BIN" $P/stops.moop >/dev/null 2>&1 && echo 0 || echo $?)"
check "an error inside a block names the body line" "$P/block_error.moop:4: error: unknown name 'ghost'" "$("$BIN" $P/block_error.moop 2>&1)"
check "an indented line under no open block is refused" "$P/gap.moop:5: error: an indented line belongs to a block, and none is open" "$("$BIN" $P/gap.moop 2>&1)"
check "the repl refuses it too" "error: an indented line belongs to a block, and none is open" "$(printf '  world\nquit\n' | "$BIN" 2>&1 >/dev/null)"

# files made here, for bytes a text file should not be asked to hold
T=build/files
rm -rf $T && mkdir -p $T
printf '' > $T/empty.moop
check "an empty file runs and prints nothing" "0:" "$("$BIN" $T/empty.moop 2>&1; echo "$?:")"
printf 'treasure is\n    a world\n    7' > $T/open.moop
printf 'treasure is\n    a world\n    7\n\ntreasure' > $T/noeol.moop
check "the end of the file closes a block" "0" "$("$BIN" $T/open.moop >/dev/null 2>&1; echo $?)"
check "a last line needs no newline" "7" "$("$BIN" $T/noeol.moop 2>&1)"
printf 'x is 5\r\nx\r\n' > $T/crlf.moop
check "CRLF line endings are line endings" "5" "$("$BIN" $T/crlf.moop 2>&1)"
printf 'x is 5\nx\rx\n' > $T/cr.moop
check "a carriage return inside a line is not" "$T/cr.moop:2: error: unexpected byte 0x0D" "$("$BIN" $T/cr.moop 2>&1)"
printf 'x is 5\nx\000ghost\nx\n' > $T/nul.moop
check "a line holding a NUL byte is refused whole" "$T/nul.moop:2: error: a NUL byte in the line" "$("$BIN" $T/nul.moop 2>&1)"
printf 'x is 5\nx%01100d\nx\n' 0 > $T/long.moop
check "a line too long is refused, never split" "$T/long.moop:2: error: line too long" "$("$BIN" $T/long.moop 2>&1)"
check "the repl refuses it too, and goes on" "5" "$({ cat $T/long.moop; echo quit; } | "$BIN" 2>/dev/null | sed -e '1,2d' -e 's/moop> //g' -e '/^$/d')"
printf 'quit\n' > $T/quit.moop
check "quit is the repl's command, not a word of the language" "$T/quit.moop:1: error: unknown name 'quit'" "$("$BIN" $T/quit.moop 2>&1)"
check "a missing file is reported" "1" "$("$BIN" $T/none.moop 2>&1 | grep -c "^error: cannot open $T/none.moop: ")"
check "a missing file exits 1" "1" "$("$BIN" $T/none.moop >/dev/null 2>&1 && echo 0 || echo $?)"
check "a directory is not run as an empty file" "1" "$("$BIN" $T 2>&1 | grep -c "^error: cannot read $T: ")"
check "a directory exits 1" "1" "$("$BIN" $T >/dev/null 2>&1 && echo 0 || echo $?)"
check "moop runs one file" "error: moop runs one file" "$("$BIN" $P/lineage.moop $P/lineage.moop 2>&1)"
check "an unknown option is reported" "error: unknown option --help" "$("$BIN" --help 2>&1)"
check "bytes that do not print are named by code" "error: unexpected byte 0xC3" "$(printf 'x \303\251\nquit\n' | "$BIN" 2>&1 >/dev/null)"

# reclaiming (docs/model.md): what no name leads to is freed
check "teachings of forgotten protos do not fill the table" "7" "$({ i=0; while [ $i -lt 300 ]; do printf 'p is a world\np ask m is 7\n'; i=$((i+1)); done; printf 'p ask m\n'; } > $T/reclaim.moop; "$BIN" $T/reclaim.moop 2>&1)"
check "teachings that can still be asked do fill it" "$T/reclaim.moop:129: error: too many teachings" "$({ i=0; while [ $i -lt 129 ]; do printf 'world ask m%s is 7\n' $i; i=$((i+1)); done; } > $T/reclaim.moop; "$BIN" $T/reclaim.moop 2>&1)"

exit $fail
