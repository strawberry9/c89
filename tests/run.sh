#!/bin/bash
# Conformance suite runner.
#   tests/run.sh [compiler] [filter...]   default compiler: build/c89
#   tests/run.sh --gcc [filter...]        validate the suite itself with gcc
#   tests/run.sh --flags "FLAGS" ...      first option: extra compiler flags for every
#                                         test, e.g. tests/run.sh --flags -glibc
# Categories: run (language), lib (C library), err (must be rejected), abi (gcc interop).
# A filter is a substring of "category/name" (e.g. err/ or run/pp_).
# Environment:
#   CFLAGS_T   same as --flags
#   REFCC      reference compiler for the abi tests (default: gcc -std=c89 -O2)
#   JOBS       parallelism (default 4)      T_LIMIT  seconds per step (default 20)
#   FULL=1     keep the optimization of REFCC for the big generated abi pairs too
#   V=1        for err tests, also show the diagnostic each file produced
TESTS=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)

if [ "$1" = --one ]; then
    t=$2; cat=${t%%/*}; name=${t#*/}
    d=$(mktemp -d "$WORK/XXXXXX") || exit 1
    trap 'rm -rf "$d"' EXIT
    fail() { # reason, optional file with details
        { echo "FAIL $t: $1"; [ -n "$2" ] && head -n "${3:-5}" "$2" | cut -c1-200 | sed 's/^/    /'; } >"$d/msg"
        cat "$d/msg"; echo "$t" >>"$WORK/failed"; exit 0
    }
    why() { case $1 in 124|137) echo "timed out";; *) if [ "$1" -ge 128 ]; then echo "killed by signal $(($1-128))"; else echo "exit status $1"; fi;; esac; }
    lim() { timeout -k 2 "$T_LIMIT" "$@"; }
    case $cat in
    run|lib)
        src=$TESTS/$t.c; want=$TESTS/$t.expected
        # .expected is what the standard requires; NAME.glibc is there where glibc deviates
        [ -n "$GLIBC" ] && [ -f "$TESTS/$t.glibc" ] && want=$TESTS/$t.glibc
        lim $CC $CCFLAGS -I"$TESTS/run/inc" -o "$d/x" "$src" $CCLIBS >"$d/cc" 2>&1; s=$?
        [ $s = 0 ] || fail "compile: $(why $s)" "$d/cc"
        [ -x "$d/x" ] || fail "compiler produced no executable"
        (cd "$d" && lim ./x </dev/null >out 2>err) 2>/dev/null; s=$?
        if ! cmp -s "$d/out" "$want"; then
            diff "$want" "$d/out" >"$d/diff"
            r="wrong output (< expected, > actual)"; [ $s = 0 ] || r="$r, $(why $s)"
            fail "$r" "$d/diff" 8
        fi
        [ $s = 0 ] || fail "run: $(why $s)" "$d/err"
        ;;
    err)
        lim $CC $CCFLAGS -I"$TESTS/run/inc" -c -o "$d/x.o" "$TESTS/err/$name.c" >"$d/cc" 2>&1; s=$?
        rule=$(head -n 1 "$TESTS/err/$name.c")
        [ $s = 0 ] && fail "accepted; $rule"
        [ $s = 124 ] && fail "compiler timed out"
        [ $s -ge 128 ] && fail "compiler $(why $s)" "$d/cc"
        [ -s "$d/cc" ] || fail "rejected without any diagnostic; $rule"
        grep -qiE 'segmentation fault|assertion .*failed|core dumped|internal compiler error' "$d/cc" &&
            fail "compiler crashed" "$d/cc"
        [ -n "$V" ] && { echo "$t: $rule"; grep -m1 -i error "$d/cc" || head -n 1 "$d/cc"; } | paste -s -d'~' | sed 's/~/\n      /'
        ;;
    abi)
        # the generated pairs are big; gcc is slow on them when optimizing
        case $name in gen_*) [ -n "$FULL" ] || REFCC="$REFCC -O0";; esac
        for h in a b; do
            lim $CC $CCFLAGS -c -o "$d/$h.t.o" "$TESTS/abi/${name}_$h.c" >"$d/cc" 2>&1; s=$?
            [ $s = 0 ] || fail "compile ${name}_$h.c: $(why $s)" "$d/cc"
            lim $REFCC -w -c -o "$d/$h.r.o" "$TESTS/abi/${name}_$h.c" >"$d/cc" 2>&1 ||
                fail "reference compiler rejected ${name}_$h.c" "$d/cc"
        done
        for v in "t r" "r t"; do
            set -- $v
            [ $1 = t ] && w="_a by compiler under test, _b by reference" || w="_a by reference, _b by compiler under test"
            ${REFCC%% *} -o "$d/x" "$d/a.$1.o" "$d/b.$2.o" -lm >"$d/cc" 2>&1 || fail "link ($w)" "$d/cc"
            (cd "$d" && lim ./x </dev/null >out 2>&1) 2>/dev/null; s=$?
            [ $s = 0 ] || fail "$(why $s) ($w)" "$d/out"
        done
        ;;
    esac
    exit 0
fi

CCFLAGS=; CCLIBS=
[ "$1" = --flags ] && { CFLAGS_T=$2; shift 2; }
if [ "$1" = --gcc ]; then
    shift; CC=gcc; GLIBC=1; CCFLAGS="-std=c89 -pedantic-errors"; CCLIBS=-lm
else
    CC=${1:-$TESTS/../build/c89}; shift
    case $CC in */*) CC=$(cd "$(dirname "$CC")" 2>/dev/null && pwd)/$(basename "$CC");; esac
fi
command -v "$CC" >/dev/null || { echo "run.sh: compiler not found: $CC" >&2; exit 2; }
CCFLAGS="$CCFLAGS $CFLAGS_T"
case " $CCFLAGS " in *" -glibc "*) GLIBC=1;; esac
REFCC=${REFCC:-gcc -std=c89 -O2}
T_LIMIT=${T_LIMIT:-20}
WORK=$(mktemp -d) || exit 2
trap 'rm -rf "$WORK"' EXIT
export CC CCFLAGS CCLIBS REFCC T_LIMIT WORK V FULL GLIBC LC_ALL=C
unset TZ

{
    cd "$TESTS" || exit 2
    shopt -s nullglob
    for f in run/*.c lib/*.c err/*.c; do echo "${f%.c}"; done
    for f in abi/*_a.c; do echo "${f%_a.c}"; done
} | while read -r t; do
    [ $# = 0 ] && echo "$t"
    for p; do case $t in *"$p"*) echo "$t"; break;; esac; done
done >"$WORK/list"

xargs -P "${JOBS:-4}" -n 1 "$TESTS/run.sh" --one <"$WORK/list"
touch "$WORK/failed"
for c in run lib err abi; do
    n=$(grep -c "^$c/" "$WORK/list"); f=$(grep -c "^$c/" "$WORK/failed")
    [ "$n" = 0 ] || printf '%s: %d/%d passed\n' $c $((n-f)) "$n"
done
[ -s "$WORK/list" ] || { echo "no tests selected"; exit 2; }
[ ! -s "$WORK/failed" ]
