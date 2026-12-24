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

check "--version prints version" "moop 0.9.0" "$("$BIN" --version)"
check "core unit tests pass" "0" "$(build/test_core > /dev/null; echo $?)"
check "tape programs pass" "0" "$(build/test_tape > /dev/null; echo $?)"
check "tape programs run exactly as recorded" "" "$(build/test_tape --trace | diff - tests/tape_traces.txt)"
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

ex=$(printf 'box is a world\noth is a world\nbox -> value\noth -> value\nbox <-> oth\nbox -> value\noth -> value\nquit\n' | "$BIN" 2>/dev/null | grep -oE '[0-9]+$' | tail -4)
x1=$(echo "$ex" | sed -n 1p); y1=$(echo "$ex" | sed -n 2p)
x2=$(echo "$ex" | sed -n 3p); y2=$(echo "$ex" | sed -n 4p)
check "body <-> body exchanges one way" "$x2" "$y1"
check "body <-> body exchanges the other way" "$y2" "$x1"

# unask: messages run backwards
moop() { printf "$1\nquit\n" | "$BIN" 2>&1 | sed 's/^\(moop> \|\.\.\.\.> \)*//' | grep -E '^(true|false|[0-9]+|error.*)$' | tr '\n' ' '; }
trick='dog is a world\nbox is a world\ndog ask step is\n    ask maybe\n    ask maybe\n\ndog ask trick is\n    mirrors 5\n    ask step\n    mirrors box ask maybe\n    box mirrors 9\n    ask maybe\n\nrex is a dog\n'
look='rex ask value\nbox ask value\nrex ask maybe\nrex ask maybe\nrex ask maybe\nrex ask maybe\nrex ask maybe\nrex ask maybe\nrex ask maybe\nrex ask maybe\nbox ask maybe\nbox ask maybe\nbox ask maybe\n'
before=$(moop "$trick$look")
check "a taught message changes its bodies" "yes" "$([ "$before" != "$(moop "${trick}x is rex ask trick\n$look")" ] && echo yes)"
check "unask restores what ask changed" "$before" "$(moop "${trick}x is rex ask trick\nx is rex unask trick\n$look")"
check "ask restores what unask changed" "$before" "$(moop "${trick}x is rex unask trick\nx is rex ask trick\n$look")"
answers=$(moop "${trick}rex ask trick\nrex unask trick")
check "unask gives the answer back" "${answers%% *}" "$(echo "$answers" | cut -d' ' -f2)"
back='dog ask back is unask trick\n'
check "unasking an unask is asking" "$(moop "$trick${back}x is rex ask trick\n$look")" "$(moop "$trick${back}x is rex unask back\n$look")"
stuck='dog is a world\nrex is a dog\ndog ask litter is\n    a dog\n    mirrors 5\n\n'
check "births refuse to run backwards" "error: a birth cannot run backwards " "$(moop "${stuck}rex unask litter")"
check "a refused unask changes nothing" "$(moop "${stuck}rex ask value")" "$(moop "${stuck}rex unask litter\nrex ask value" | sed 's/error: a birth cannot run backwards //')"
check "computed operands refuse to run backwards" "error: a computed operand cannot run backwards " "$(moop 'dog is a world\nbox is a world\ndog ask copy is ask value mirrors box\ndog unask copy')"
check "unknown messages refuse to run backwards" 'error: nothing in the lineage can run "dance" backwards ' "$(moop 'world unask dance')"
check "unask teaches nothing" "error: only names and messages can be defined " "$(moop 'world unask dance is ask maybe')"

# reversible code: `the` points at a message, `mirrors` swaps two
light='light is a world\nlight ask lamp is 1\nlight ask next is 2\nlight ask tick is\n    the lamp mirrors the next\n    ask lamp\n\n'
check "a message can change messages" "2 1 2 " "$(moop "${light}light ask tick\nlight ask tick\nlight ask tick")"
check "unask changes them back" "2 1 1 2 1 " "$(moop "${light}light ask tick\nlight ask tick\nlight unask tick\nlight unask tick\nlight ask lamp")"
check "swapping inherited messages leaves the parent alone" "2 2 1 " "$(moop "${light}dim is a light\ndim ask tick\ndim ask lamp\nlight ask lamp")"
check "a parent's swap reaches its children" "2 " "$(moop "${light}dim is a light\nx is light ask tick\ndim ask lamp")"
check "teaching after a swap teaches the word as it now stands" "7 1 " "$(moop "${light}x is light ask tick\nlight ask lamp is 7\nlight ask lamp\nlight ask next")"
check "a running message cannot be swapped" 'error: "spin" is still running, so it cannot be swapped 5 ' "$(moop "${light}light ask spin is the spin mirrors the lamp\nlight ask spin\nlight ask other is 5\nlight ask other")"
check "three swaps make a cycle, and unask walks it back" "2 3 1 3 " "$(moop 'r is a world\nr ask x is 1\nr ask y is 2\nr ask z is 3\nr ask turn is\n    the x mirrors the y\n    the y mirrors the z\n\nk is r ask turn\nr ask x\nk is r ask turn\nr ask x\nk is r ask turn\nr ask x\nk is r unask turn\nr ask x')"
check "a refused unask puts tried swaps back" "error: a birth cannot run backwards 2 " "$(moop "${light}light ask odd is\n    a world\n    the lamp mirrors the next\n\nk is light ask odd\nlight unask odd\nlight ask lamp")"
check "a swap inside an unask does not run backwards" "error: a swap inside an unask cannot run backwards 2 " "$(moop "${light}light ask back is unask tick\nk is light ask back\nlight unask back\nlight ask lamp")"
check "unknown messages do not swap" 'error: nothing in the lineage was taught "lamb" ' "$(moop "${light}light ask no is the lamp mirrors the lamb\nlight ask no")"
check "innate messages do not swap" 'error: nothing in the lineage was taught "value" ' "$(moop "${light}light ask no is the lamp mirrors the value\nlight ask no")"
apart="error: 'the lamp' is a message, not its answer; it can only mirror another "
check "a message is not a value" "$apart$apart" "$(moop 'x is the lamp\n5 mirrors the lamp')"
check "the needs a name" "error: 'the' points at a message: its name must follow " "$(moop 'the 5')"

# chance: the noise port
seeded() { printf "$2\nquit\n" | "$BIN" --seed "$1" 2>&1 | sed 's/^\(moop> \|\.\.\.\.> \)*//' | grep -E '^(true|false|[0-9]+|error.*)$' | tr '\n' ' '; }
draws=$(printf 'chance ask maybe\\n%.0s' $(seq 64))
check "a seed replays a run" "$(seeded 42 "$draws")" "$(seeded 42 "$draws")"
check "another seed is another run" "yes" "$([ "$(seeded 42 "$draws")" != "$(seeded 43 "$draws")" ] && echo yes)"
check "runs differ without a seed" "yes" "$([ "$(moop "$draws")" != "$(moop "$draws")" ] && echo yes)"
check "chance leaves the world alone" "$(moop 'x is a world\nx ask value\nx ask maybe')" "$(moop 'c is a chance\nx is a world\nx ask value\nx ask maybe')"
toss='toss is a world\ntoss ask flip is\n    chance ask maybe\n    mirrors 5\n    chance ask maybe\n\n'
check "unask gives chance back" "$(seeded 7 "$toss$draws")" "$(seeded 7 "${toss}x is toss ask flip\nx is toss unask flip\n$draws")"
check "births from chance are random" "yes" "$([ "$(seeded 1 'r is a chance\nr ask value\nr is a chance\nr ask value')" != "$(seeded 2 'r is a chance\nr ask value\nr is a chance\nr ask value')" ] && echo yes)"
check "births from chance inherit from it" "true " "$(moop 'r is a chance\nr inherits chance')"
port='error: chance has no tapes; a proto born from it does '
check "chance has no value" "$port" "$(moop 'chance ask value')"
check "chance does not mirror" "$port$port" "$(moop '5 mirrors chance\nworld mirrors chance')"
check "a bad seed is refused" "error: --seed takes one number, up to 18446744073709551615" "$("$BIN" --seed 12x 2>&1 </dev/null)"
check "an oversized seed is refused" "error: --seed takes one number, up to 18446744073709551615" "$("$BIN" --seed 18446744073709551616 2>&1 </dev/null)"

# honesty: what is not implemented says so
check "oversized values are refused, not truncated" "error: an 8-cell loop carries at most 255" "$(printf 'c is a world\n256 <-> c\nquit\n' | "$BIN" 2>&1 >/dev/null)"
max=9223372036854775807  # LONG_MAX where long is 64 bits
check "the largest number survives intact" "1" "$(printf '%s\nquit\n' "$max" | "$BIN" 2>/dev/null | grep -c " $max\$")"
check "one past the largest number is refused" "error: numbers go up to $max" "$(printf '%s\nquit\n' "${max%?}8" | "$BIN" 2>&1 >/dev/null)"
check "very long numbers are refused, not cut short" "error: numbers go up to $max" "$(printf 'x is 12345678901234567890123456789012345\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "leading zeros are not overflow" "1" "$(printf '0000000000000000000000000000000000000042\nquit\n' | "$BIN" 2>/dev/null | grep -c ' 42$')"
check "number-number bijection is honestly absent" "error: a bijection relates a value and a body, or two bodies" "$(printf '1 <-> 2\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "unknown names are reported" "error: unknown name 'ghost'" "$(printf 'ghost\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "unhosted messages are reported" "error: nothing in the lineage hosts \"dance\"" "$(printf 'world -> dance\nquit\n' | "$BIN" 2>&1 >/dev/null)"

exit $fail
