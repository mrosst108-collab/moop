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

# files: the same session, read from disk; the first error stops it
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
status() { "$@" 2>&1 && echo "exit 0" || echo "exit $?"; }
run() { printf "$1" > "$TMP/t.moop"; (cd "$TMP" && status "$ABS" t.moop); }
ABS=$(cd "$(dirname "$BIN")" && pwd)/$(basename "$BIN")
check "a file runs without prompts" "42
exit 0" "$(run 'x is 42\nx\n')"
check "a file teaches with blocks" "7
exit 0" "$(run 'dog is a world\ndog ask age is\n    7\n\nrex is a dog\nrex ask age\n')"
check "the end of a file closes a block" "exit 0" "$(run 'age is\n    7')"
check "a file stops at its first error and says where" "1
t.moop:3: error: unknown name 'ghost'
exit 1" "$(run '1\n\nghost\n2\n')"
check "block errors name their own line" "t.moop:3: error: definitions cannot nest (yet)
exit 1" "$(run 'dog is a world\ndog ask mood is\n    x is 1\n')"
check "a blank line cannot spill a block into the top level" "t.moop:5: error: this line is indented, but no block is open
exit 1" "$(run 'dog is a world\ndog ask mood is\n    1\n\n    2\n')"
check "tabs count as indentation" "t.moop:1: error: this line is indented, but no block is open
exit 1" "$(run '\t42\n')"
check "lines of only spaces are blank" "42
exit 0" "$(run '   \n42\n \t\n')"
check "the repl refuses stray indentation too" "error: this line is indented, but no block is open" "$(printf '  42\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "quit is only the prompt's way out" "t.moop:1: error: unknown name 'quit'
exit 1" "$(run 'quit\n')"
check "carriage returns before a newline are part of the ending" "42
exit 0" "$(run 'x is 42\r\nx\r\n')"
check "comments run to the end of the line" "42
exit 0" "$(run '; a note\nx is 42 ; the answer\nx;\n')"
check "a comment line does not close its block" "2
exit 0" "$(run 'dog is a world\ndog ask mood is ; a block\n    1\n    ; indented\n; flush left\n    2\n\ndog ask mood\n')"
check "a blank line still closes a block of comments" "t.moop:1: error: the definition body is empty
exit 1" "$(run 'age is\n    ; nothing here\n\n')"
check "comment lines are counted" "t.moop:3: error: unknown name 'ghost'
exit 1" "$(run '; one\n; two\nghost\n')"
check "quit may carry a comment" "0" "$(printf 'quit ; bye\n42\n' | "$BIN" 2>&1 | grep -c -e 42 -e error)"
long=$(printf '%01100d' 0)
check "overlong lines are refused, not split" "t.moop:2: error: the line is too long
exit 1" "$(run "x is 1\n$long\nx\n")"
check "the repl survives an overlong line" "1" "$(printf '%s\n42\nquit\n' "$long" | "$BIN" 2>/dev/null | grep -c ' 42$')"
check "a missing file is reported" "error: cannot open $TMP/none: No such file or directory
exit 1" "$(status "$BIN" "$TMP/none")"
check "a directory is not a program" "exit 1" "$(status "$BIN" "$TMP" | tail -1)"

# reflection: asking runs a chain, the possessive names it
D='dog is a world\ndog ask size is ask value\n'
check "the possessive reads a chain without running it" "ask value
exit 0" "$(run "${D}dog's size\n")"
F='dog is a world\ndog ask flip is ask maybe\n'
check "reading leaves the tapes alone" "$(run "${F}dog ask flip\ndog ask flip\ndog ask value\n")" "$(run "${F}x is dog's flip\ndog ask flip\nx is dog's flip\ndog ask flip\nx is dog's flip\ndog ask value\n")"
check "reading follows the lineage, as asking does" "ask value
exit 0" "$(run "${D}rex is a dog\nrex's size\n")"
check "a given chain answers for its new receiver" "$(run "${D}cat is a world\ncat ask value\n")" "$(run "${D}cat is a world\ncat's size is dog's size\ncat ask size\n")"
check "giving shadows, and never changes the ancestor" "7
ask value
7
exit 0" "$(run "${D}cat is a world\ncat ask size is 7\nrex is a dog\nrex's size is cat's size\nrex's size\ndog's size\nrex ask size\n")"
check "a chain already read survives re-teaching" "ask value
9
ask value
exit 0" "$(run "${D}cat is a world\ncat's size is dog's size\nold is dog's size\ndog ask size is 9\nold\ndog's size\ncat's size\n")"
check "a block is read and given whole" "ask maybe
42
42
exit 0" "$(run "dog is a world\ndog ask mood is\n    ask maybe ; stir\n    42\n\ncat is a world\ncat's mood is dog's mood\ncat's mood\ncat ask mood\n")"
check "a possessive block gives its last value" "ask value
exit 0" "$(run "${D}cat is a world\ncat's size is\n    1\n    dog's size\n\ncat's size\n")"
check "the possessive may be headless" "7
exit 0" "$(run "ask size is 7\n's size\n")"
run "${D}dog ask m is\n    a dog -> size -> x\n    an dog <- world <-> 5\n    <- dog\n    's size\n    dog's size ask 007\n\ndog's m\n" > "$TMP/printed"
check "chains print as source, in words" "a dog ask size ask x
an dog inherits world mirrors 5
inherits dog
's size
dog's size ask 007
exit 0" "$(cat "$TMP/printed")"
lines=$(sed '/^exit/d; s/^/    /' "$TMP/printed")
check "printed chains teach back to themselves" "$(cat "$TMP/printed")" "$(run "${D}dog ask m is\n$lines\n\ndog's m\n")"
refuse() { check "$1" "t.moop:3: error: $2
exit 1" "$(run "${D}$3\n")"; }
refuse "only chains can be given" "only a chain can be given; to teach an answer, say: ask size is ..." "dog's size is 9"
refuse "innate messages have no chain" "value is innate: it has no chain" "dog's value"
refuse "innate messages cannot be given" "maybe is innate" "dog's maybe is dog's size"
refuse "untaught messages have no chain" 'nothing in the lineage was taught "tail"' "dog's tail"
refuse "chains are not asked" "only protos host messages (yet)" "dog's size ask value"
refuse "chains are not mirrored" "a bijection relates a value and a body, or two bodies" "dog's size mirrors dog"
refuse "other apostrophes are still errors" "unexpected character '''" "dog'size"

# three relations in two notations, one lookup
arrows="animal is a world\nanimal -> size is -> value\ndog is an animal\nrex is a dog\nrex -> size\nrex's size\nrex <- dog\nrex <- animal\nrex -> size is 7\nrex -> size\ndog -> size\n5 <-> rex -> value\n5 <-> rex -> value\n"
words=$(printf '%s' "$arrows" | sed 's/<->/mirrors/g; s/->/ask/g; s/<-/inherits/g')
check "arrows and words are one language" "$(run "$arrows")" "$(run "$words")"
check "stating a lineage does not create one" "false
t.moop:5: error: nothing in the lineage hosts \"size\"
exit 1" "$(run 'animal is a world\ndog is a world\ndog <- animal\nanimal -> size is 4\ndog -> size\n')"

# honesty: what is not implemented says so
check "oversized values are refused, not truncated" "error: an 8-cell loop carries at most 255" "$(printf 'c is a world\n256 <-> c\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "number-number bijection is honestly absent" "error: a bijection relates a value and a body, or two bodies" "$(printf '1 <-> 2\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "unknown names are reported" "error: unknown name 'ghost'" "$(printf 'ghost\nquit\n' | "$BIN" 2>&1 >/dev/null)"
check "unhosted messages are reported" "error: nothing in the lineage hosts \"dance\"" "$(printf 'world -> dance\nquit\n' | "$BIN" 2>&1 >/dev/null)"

exit $fail
