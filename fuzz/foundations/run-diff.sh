#!/usr/bin/env bash
# Run every row in configs.txt. One stdout line per config:
#   CONFIG <name> CHECKSUM <hex|CRASH|TIMEOUT>
# Exit 0 when every config ran and the tokens are one hex checksum.
# Exit 1 when every config ran and every token is CRASH or TIMEOUT.
#   Identical crash tokens are not agreement: a missing tool or library
#   prints CRASH on every row.
# Exit 3 when every config ran and the tokens are not all the same.
# Stdout stays the CONFIG lines in every case. The exit-1 note is stderr.
set -euo pipefail

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
# shellcheck source=harness.sh
source "$SCRIPT_DIR/harness.sh"

if [ "$#" -ne 1 ]; then
    echo "usage: run-diff.sh <prog.c>" >&2
    exit 2
fi

src=$(readlink -f -- "$1")
if [ ! -f "$src" ]; then
    echo "run-diff: not a file: $src" >&2
    exit 2
fi
if [ ! -f "$HARNESS_CONFIGS" ]; then
    echo "run-diff: missing $HARNESS_CONFIGS" >&2
    exit 2
fi

first=""
disagree=0
ran=0
while IFS="$(printf '\t')" read -r name args || [ -n "${name:-}" ]; do
    case "$name" in
        ''|\#*) continue ;;
    esac
    ran=1
    if ! result=$("$SCRIPT_DIR/run-one.sh" "$src" "$name"); then
        echo "run-diff: harness failed for $name" >&2
        exit 2
    fi
    # run-one prints one token. Keep the last line if a wrapper added a blank.
    result=$(printf '%s\n' "$result" | awk 'NF { s = $0 } END { print s }')
    printf 'CONFIG %s CHECKSUM %s\n' "$name" "$result"
    if [ -z "$first" ]; then
        first=$result
    elif [ "$result" != "$first" ]; then
        disagree=1
    fi
done < "$HARNESS_CONFIGS"

if [ "$ran" -eq 0 ]; then
    echo "run-diff: no configs in $HARNESS_CONFIGS" >&2
    exit 2
fi
if [ "$disagree" -eq 1 ]; then
    exit 3
fi
# A shared hex checksum is agreement. A shared CRASH or TIMEOUT is not:
# that is what a missing z88dk-z80asm or a missing classic library prints.
case "$first" in
    CRASH|TIMEOUT)
        echo "run-diff: every row is $first; not agreement" >&2
        exit 1
        ;;
esac
exit 0
