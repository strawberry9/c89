#!/bin/bash
# Check the built-in assembler against GNU as, and the linker with objects
# made by gcc.  Needs gcc, GNU as and python3.  Usage: tools.sh [compiler]
CC=$(realpath "${1:-build/c89}"); cd "$(dirname "$0")/.." || exit 2
T=$(mktemp -d) || exit 2; trap 'rm -rf "$T"' EXIT
fail=0

for f in src/*.c src/lib/*.c tests/run/*.c tests/abi/*.c src/lib/*.s; do
    b=$T/$(echo "$f" | tr / _)
    case $f in
    *.s) cp "$f" "$b.s" ;;
    *) "$CC" -w -S -Itests/run/inc -DINCLUDE_DIR='"i"' -DLIBRARY_DIR='"l"' \
           -DC89_LIBRARY -o "$b.s" "$f" 2>/dev/null || continue ;;
    esac
    "$CC" -c -o "$b.ours" "$b.s" && as -o "$b.gnu" "$b.s" || fail=1
    pairs="$pairs $b.ours $b.gnu"
done
python3 -I tests/tools/elfcmp.py $pairs || fail=1

for o in "-O0" "-O2" "-O2 -fPIC" "-O2 -fno-pie -mcmodel=small" \
         "-O1 -ffunction-sections -fdata-sections"; do
    for x in a b; do
        gcc $o -w -fcommon -fno-stack-protector -U_FORTIFY_SOURCE \
            -c -o "$T/$x.o" "tests/tools/link_$x.c" || exit 2
    done
    rm -f "$T/libb.a"; ar rcs "$T/libb.a" "$T/b.o"
    "$CC" -o "$T/x" "$T/a.o" "$T/b.o" && "$T/x" > "$T/out" &&
        cmp "$T/out" tests/tools/link.expected &&
        "$CC" -o "$T/y" -L"$T" -lb "$T/a.o" && "$T/y" > "$T/out" &&
        cmp "$T/out" tests/tools/link.expected || { echo "FAIL link $o"; fail=1; }
done
[ $fail = 0 ] && echo "tools: all passed" || echo "tools: FAILED"
exit $fail
