#!/usr/bin/env bash

set -u

ROOT=$(cd "$(dirname "$0")/.." && pwd)
CSLINT=${CSLINT:-$ROOT/build/cslint}
CC_CHECK=${CC_CHECK:-cc}

if [ ! -x "$CSLINT" ]; then
    echo "error: $CSLINT not found; run 'make' first" >&2
    exit 2
fi

pass=0
fail=0

ok() {
    pass=$((pass + 1))
}

not_ok() {
    fail=$((fail + 1))
    echo "FAIL: $1"
    if [ -n "${2:-}" ]; then
        echo "$2" | sed 's/^/    /'
    fi
}

have_cc=0
if command -v "$CC_CHECK" >/dev/null 2>&1; then
    have_cc=1
fi

for f in "$ROOT"/tests/parser/valid/*.c; do
    name=${f#"$ROOT"/}
    if [ "$have_cc" -eq 1 ] && ! "$CC_CHECK" -std=c11 -fsyntax-only -w "$f" 2>/dev/null; then
        not_ok "$name" "not valid C according to $CC_CHECK"
        continue
    fi
    if output=$("$CSLINT" --dump=ast "$f" 2>&1 >/dev/null); then
        ok
    else
        not_ok "$name" "$output"
    fi
done

for f in "$ROOT"/tests/parser/invalid/*.c; do
    name=${f#"$ROOT"/}
    line=$(grep -n 'expect-error' "$f" | head -n 1 | cut -d: -f1)
    output=$("$CSLINT" --dump=ast "$f" 2>&1 >/dev/null)
    status=$?
    if [ "$status" -eq 2 ] && echo "$output" | grep -q ":$line:[0-9]*: error:"; then
        ok
    else
        not_ok "$name" "expected an error on line $line, got (exit $status):
$output"
    fi
done

for f in "$ROOT"/tests/ir/*.c; do
    name=${f#"$ROOT"/}
    expected=${f%.c}.ir
    actual=$("$CSLINT" --dump=ir "$f" 2>&1)
    if [ "${UPDATE:-0}" = "1" ]; then
        printf '%s\n' "$actual" > "$expected"
    fi
    if [ ! -f "$expected" ]; then
        not_ok "$name" "missing snapshot ${expected#"$ROOT"/} (run with UPDATE=1)"
    elif [ "$(cat "$expected")" = "$actual" ]; then
        ok
    else
        not_ok "$name" "$(diff -u "$expected" <(printf '%s\n' "$actual"))"
    fi
done

echo "passed: $pass, failed: $fail"
[ "$fail" -eq 0 ]
