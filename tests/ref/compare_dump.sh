#!/usr/bin/env bash
# compare_dump.sh: stream itch_dump and the reference decoder's --dump output
# through cmp whilst storing neither and requires both of them to be identical.
#
# usage: compare_dump.sh <itch_dump> <python> <decode.py> <input>
# exit:  0 match, 1 mismatch or a program failed, 2 usage or setup error

set -uo pipefail

if [ "$#" -ne 4 ]; then
    echo "usage: $0 <itch_dump> <python> <decode.py> <input>" >&2
    exit 2
fi

itch_dump=$1
python=$2
ref=$3
input=$4

work=$(mktemp -d) || exit 2
trap 'rm -rf "$work"' EXIT
mkfifo "$work/c" "$work/py" || exit 2

"$itch_dump" "$input" > "$work/c" 2> "$work/c.err" &
c_pid=$!
"$python" "$ref" --dump "$input" > "$work/py" 2> "$work/py.err" &
py_pid=$!

cmp "$work/c" "$work/py" > "$work/cmp.out" 2>&1
cmp_rc=$?
wait "$c_pid"; c_rc=$?
wait "$py_pid"; py_rc=$?

# MATCH
if [ "$cmp_rc" -eq 0 ] && [ "$c_rc" -eq 0 ] && [ "$py_rc" -eq 0 ]; then
    echo "match: dumps identical"
    exit 0
fi

# 141: ended by SIGPIPE because cmp stopped reading early. Expected after a mismatch.
if [ "$c_rc" -ne 0 ] && [ "$c_rc" -ne 141 ]; then
    echo "FAIL: itch_dump exited $c_rc:" >&2
    cat "$work/c.err" >&2
fi
if [ "$py_rc" -ne 0 ] && [ "$py_rc" -ne 141 ]; then
    echo "FAIL: reference decoder exited $py_rc:" >&2
    cat "$work/py.err" >&2
fi

if [ "$cmp_rc" -ne 0 ]; then
    echo "MISMATCH: dump differs: $(cat "$work/cmp.out")" >&2
    line=$(sed -n 's/.*line \([0-9][0-9]*\).*/\1/p' "$work/cmp.out")
    if [ -n "$line" ]; then
        echo "itch_dump line $line:" >&2
        "$itch_dump" "$input" 2>/dev/null | sed -n "${line}{p;q}" >&2
        echo "reference line $line:" >&2
        "$python" "$ref" --dump "$input" 2>/dev/null | sed -n "${line}{p;q}" >&2
    fi
fi
exit 1
