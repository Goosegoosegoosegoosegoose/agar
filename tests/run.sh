#!/bin/bash
# Builds the core once with every check on and runs the tests, several at a time.
# Usage: tests/run.sh [test_core test_learn ...]. Without names: all of them.
cd "$(dirname "$0")/.." || exit 1
export FLAGS="-std=gnu11 -O1 -g -Wall -Wextra -Wno-format-truncation -Wno-misleading-indentation -Werror -fsanitize=address,undefined" OUT="${TMPDIR:-/tmp}/petri_tests"
AT_ONCE=$(nproc 2>/dev/null || sysctl -n hw.ncpu)
rm -rf "$OUT"; mkdir -p "$OUT"
ls core/*.c | xargs -P "$AT_ONCE" -I{} sh -c 'gcc $FLAGS -c {} -o "$OUT/$(basename {} .c).o"' || exit 1
one() { gcc $FLAGS "$OUT"/*.o "tests/$1.c" -lm -o "$OUT/$1" && "$OUT/$1" > "$OUT/$1.txt" 2>&1; local is=$?; echo "== $1: $([ $is = 0 ] && echo passed || echo FAILED)"; tail -n 40 "$OUT/$1.txt"; return $is; }
export -f one
[ $# -gt 0 ] || set -- $(cd tests && ls test_*.c | sed 's/\.c$//')
printf '%s\n' "$@" | xargs -P "$AT_ONCE" -I{} bash -c 'one {}'
