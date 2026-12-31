#!/usr/bin/env bash
# Compile one C program with one named configuration and run it under ticks.
# Stdout is a single token: a hex checksum, CRASH, or TIMEOUT.
set -euo pipefail

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
# shellcheck source=harness.sh
source "$SCRIPT_DIR/harness.sh"

if [ "$#" -ne 2 ]; then
    echo "usage: run-one.sh <prog.c> <config-name>" >&2
    exit 2
fi

src=$(readlink -f -- "$1")
cfg=$2
if [ ! -f "$src" ]; then
    echo "run-one: not a file: $src" >&2
    exit 2
fi

args=$(harness_config_args "$cfg") || exit 2
zcc=$(harness_zcc) || exit 2
ticks=$(harness_ticks) || exit 2
model=$(harness_ticks_model "$args")

tmp=$(mktemp -d "${TMPDIR:-/tmp}/z88dk-fuzz.XXXXXX")
cleanup() {
    if [ "${FUZZ_KEEP_TMP:-}" = 1 ]; then
        echo "run-one: kept $tmp" >&2
    else
        rm -rf "$tmp"
    fi
}
trap cleanup EXIT

# configs.txt arguments are whitespace-separated flags with no embedded spaces.
read -r -a zargs <<< "$args"

# The 10s budget is the emulated program. A compiler hang is reported as CRASH
# after a separate wall-clock limit so one stuck process cannot stall the matrix.
set +e
(
    cd "$tmp"
    timeout --foreground 180 "$zcc" "${zargs[@]}" -o "$tmp/prog.bin" "$src"
) >"$tmp/zcc.out" 2>"$tmp/zcc.err"
crc=$?
set -e
if [ "$crc" -ne 0 ] || [ ! -s "$tmp/prog.bin" ]; then
    cat "$tmp/zcc.err" >&2 || true
    printf '%s\n' CRASH
    exit 0
fi

# -counter is far above a 10s host run, so an infinite loop hits the wall clock
# instead of the default 1e8 T-state cap (which would look like a bad checksum).
# The CPU flag comes from the config (-m or -clib) and is before the binary.
set +e
timeout --foreground -k 2 10 "$ticks" "$model" -counter 1000000000000 "$tmp/prog.bin" \
    >"$tmp/ticks.out" 2>"$tmp/ticks.err"
trc=$?
set -e
cat "$tmp/ticks.err" >&2 || true

if [ "$trc" -eq 124 ] || [ "$trc" -eq 137 ]; then
    printf '%s\n' TIMEOUT
    exit 0
fi
if grep -q 'stopped at counter limit' "$tmp/ticks.err"; then
    printf '%s\n' TIMEOUT
    exit 0
fi

# cmd_exit in this tree's ticks always prints a leading blank line and
# "Ticks: N". -no-cycles does not suppress that footer.
result=$(awk '
    { gsub(/\r/, ""); line[NR] = $0 }
    END {
        n = NR + 0
        while (n > 0 && (line[n] ~ /^[[:space:]]*$/ || line[n] ~ /^Ticks: [0-9]+$/))
            n--
        if (n < 1)
            exit 1
        s = line[n]
        gsub(/^[[:space:]]+|[[:space:]]+$/, "", s)
        print s
    }
' "$tmp/ticks.out") || result=""

if printf '%s\n' "$result" | grep -Eq '^[0-9A-Fa-f]+$'; then
    printf '%s\n' "$result" | tr '[:upper:]' '[:lower:]'
    exit 0
fi
printf '%s\n' CRASH
exit 0
