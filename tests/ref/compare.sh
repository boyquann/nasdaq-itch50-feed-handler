#!/usr/bin/env bash
# compare.sh: run itch_stats and the Python reference decoder on one input
# and require byte-identical reports and CSVs.
#
# usage: compare.sh <itch_stats> <python> <decode.py> <input>
# exit:  0 match, 1 mismatch or a program failed, 2 usage or setup error

set -uo pipefail
if [ "$#" -ne 4 ]; then
    echo "usage: $0 <itch_stats> <python> <decode.py> <input>" >&2
    exit 2
fi

itch_stats=$1
python=$2
ref=$3
input=$4

work=$(mktemp -d) || exit 2
trap 'rm -rf "$work"' EXIT

if ! "$itch_stats" "$input" "$work/c.csv" > "$work/c.txt" 2> "$work/c.err"; then
    echo "FAIL: itch_stats exited non-zero:" >&2
    cat "$work/c.err" >&2
    exit 1
fi

if ! "$python" "$ref" "$input" "$work/py.csv" > "$work/py.txt" 2> "$work/py.err"; then
    echo "FAIL: reference decoder exited non-zero:" >&2
    cat "$work/py.err" >&2
    exit 1
fi

status=0
if ! diff -u "$work/c.txt" "$work/py.txt" | head -n 60; then
    echo "MISMATCH: report differs (- itch_stats, + reference)" >&2
    status=1
fi

if ! diff -u "$work/c.csv" "$work/py.csv" | head -n 60; then
    echo "MISMATCH: csv differs (- itch_stats, + reference)" >&2
    status=1
fi

if [ "$status" -eq 0 ]; then
    echo "match: $(wc -l < "$work/c.txt") report lines, $(wc -l < "$work/c.csv") csv lines"
fi
exit "$status"
