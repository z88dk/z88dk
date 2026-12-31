#!/bin/bash
# Local stub for fuzz/foundations/run-diff.sh.
# The foundations block owns the real oracle. This stub matches its contract:
#   run-diff.sh <prog.c>
#   prints `CONFIG <name> CHECKSUM <hex|CRASH|TIMEOUT>` per configuration
#   exits 3 when the checksum tokens are not all equal
#   exits 1 when every token is CRASH or TIMEOUT (not agreement)
#   exits 0 when every token is the same hex checksum
# Campaign code does not change when the real runner replaces this stub.
#
# Configurations are read from configs.txt next to this script.
# Z88DK_FUZZ_BIN, when set, is placed on PATH in front of this worktree.
# Z88DK_FUZZ_INNER_JOBS > 1 compiles the configurations in parallel.

set -uo pipefail

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
CFG="$HERE/configs.txt"
# Wall clock for the emulated program. The counter sits above that window so
# a hang is TIMEOUT, not a truncated checksum. The compiler has its own limit.
COUNTER=1000000000000
ZCC_TIMEOUT=180
TICKS_TIMEOUT=10

if [ "${1:-}" = "" ] || [ ! -f "$1" ]; then
    echo "usage: run-diff.sh <prog.c>" >&2
    exit 2
fi
PROG=$(CDPATH= cd -- "$(dirname -- "$1")" && pwd)/$(basename -- "$1")

if [ -z "${Z88DK_FUZZ_BIN:-}" ]; then
    echo "run-diff: Z88DK_FUZZ_BIN is unset; refusing $ROOT/bin" >&2
    exit 2
fi
fresh=$(readlink -f -- "$Z88DK_FUZZ_BIN")
stale=$(readlink -f -- "$ROOT/bin")
if [ "$fresh" = "$stale" ]; then
    echo "run-diff: Z88DK_FUZZ_BIN is the worktree bin/; refusing stale prebuilt tools" >&2
    exit 2
fi
if [ "${Z88DK_FUZZ_PROVENANCE_OK:-}" != 1 ]; then
    if ! python3 -c 'import sys; sys.path.insert(0, "'"$HERE"'"); import oracle; oracle.toolchain_record()'; then
        echo "run-diff: toolchain provenance check failed" >&2
        exit 2
    fi
fi
export PATH="$Z88DK_FUZZ_BIN:$ROOT/bin:$PATH"
# Always this tree. An ambient ZCCCFG would point DESTDIR at another checkout.
export ZCCCFG="$ROOT/lib/config"
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0:halt_on_error=1:abort_on_error=1}"
export UBSAN_OPTIONS="${UBSAN_OPTIONS:-halt_on_error=1:abort_on_error=1:print_stacktrace=1}"
zcc_path=$(command -v zcc || true)
case "$(readlink -f -- "$zcc_path")" in
    "$fresh"/*) ;;
    *)
        echo "run-diff: zcc is not in Z88DK_FUZZ_BIN ($zcc_path)" >&2
        exit 2
        ;;
esac

if [ ! -f "$CFG" ]; then
    echo "missing configs: $CFG" >&2
    exit 2
fi

WORK=$(mktemp -d "${TMPDIR:-/tmp}/z88fuzz.XXXXXX")
cleanup() {
    rm -rf "$WORK"
}
trap cleanup EXIT

run_one() {
    local name="$1"
    local args="$2"
    local ticks="$3"
    local dir="$4"
    local rc token out err

    token=CRASH
    mkdir -p "$dir"
    cp "$PROG" "$dir/prog.c"

    set +e
    (
        cd "$dir" || exit 1
        # shellcheck disable=SC2086
        timeout "$ZCC_TIMEOUT" zcc +test $args prog.c -o prog.bin >zcc.out 2>zcc.err
    )
    rc=$?
    set -e

    if [ "$rc" -eq 124 ]; then
        token=TIMEOUT
    elif [ "$rc" -ne 0 ] || [ ! -f "$dir/prog.bin" ]; then
        token=CRASH
    else
        set +e
        # CPU flag before the binary. configs.txt sets -mz80, -m8080, or -m8085.
        timeout "$TICKS_TIMEOUT" z88dk-ticks "$ticks" -counter "$COUNTER" "$dir/prog.bin" >"$dir/ticks.out" 2>"$dir/ticks.err"
        rc=$?
        set -e
        out=$(cat "$dir/ticks.out" 2>/dev/null || true)
        err=$(cat "$dir/ticks.err" 2>/dev/null || true)
        if [ "$rc" -eq 124 ] || printf '%s\n%s\n' "$out" "$err" | grep -q "counter limit"; then
            token=TIMEOUT
        else
            token=$(printf '%s\n' "$out" | awk '/^[0-9a-fA-F]{8}$/ { h = tolower($0) } END { print h }')
            if [ -z "$token" ]; then
                token=CRASH
            fi
        fi
    fi

    printf '%s\n' "$token" > "$dir/token"
    if [ -n "${Z88DK_FUZZ_DETAIL_DIR:-}" ]; then
        mkdir -p "$Z88DK_FUZZ_DETAIL_DIR"
        {
            echo "name=$name"
            echo "args=$args"
            echo "ticks=$ticks"
            echo "zcc_rc_file_follows"
            echo "--- zcc.out ---"
            cat "$dir/zcc.out" 2>/dev/null || true
            echo "--- zcc.err ---"
            cat "$dir/zcc.err" 2>/dev/null || true
            echo "--- ticks.out ---"
            cat "$dir/ticks.out" 2>/dev/null || true
            echo "--- ticks.err ---"
            cat "$dir/ticks.err" 2>/dev/null || true
            echo "token=$token"
        } > "$Z88DK_FUZZ_DETAIL_DIR/$name.log"
    fi
}

declare -a NAMES=()
declare -a ARGS=()
declare -a TICKS=()
declare -a DIRS=()

while IFS='|' read -r name args ticks || [ -n "${name:-}" ]; do
    case "$name" in
        ''|\#*) continue ;;
    esac
    name=${name%$'\r'}
    args=${args%$'\r'}
    ticks=${ticks%$'\r'}
    if [ -z "$ticks" ]; then
        ticks=-mz80
    fi
    # Minimizer speed hint. The foundations runner may ignore this variable.
    # A full run of every row is still the result that the ledger stores.
    if [ -n "${Z88DK_FUZZ_ONLY:-}" ]; then
        case ",${Z88DK_FUZZ_ONLY}," in
            *,"$name",*) ;;
            *) continue ;;
        esac
    fi
    dir="$WORK/$name"
    NAMES+=("$name")
    ARGS+=("$args")
    TICKS+=("$ticks")
    DIRS+=("$dir")
done < "$CFG"

if [ "${#NAMES[@]}" -eq 0 ]; then
    echo "no configurations in $CFG" >&2
    exit 2
fi

inner=${Z88DK_FUZZ_INNER_JOBS:-1}
if [ "$inner" -gt 1 ]; then
    declare -a PIDS=()
    for i in "${!NAMES[@]}"; do
        run_one "${NAMES[$i]}" "${ARGS[$i]}" "${TICKS[$i]}" "${DIRS[$i]}" &
        PIDS+=($!)
    done
    for pid in "${PIDS[@]}"; do
        wait "$pid" || true
    done
else
    for i in "${!NAMES[@]}"; do
        run_one "${NAMES[$i]}" "${ARGS[$i]}" "${TICKS[$i]}" "${DIRS[$i]}"
    done
fi

base=""
differ=0
for i in "${!NAMES[@]}"; do
    token=$(cat "${DIRS[$i]}/token" 2>/dev/null || echo CRASH)
    if [ -z "$token" ]; then
        token=CRASH
    fi
    printf 'CONFIG %s CHECKSUM %s\n' "${NAMES[$i]}" "$token"
    if [ -z "$base" ]; then
        base=$token
    elif [ "$token" != "$base" ]; then
        differ=1
    fi
done

if [ "$differ" -eq 1 ]; then
    exit 3
fi
# Same rule as fuzz/foundations/run-diff.sh. Identical CRASH or TIMEOUT
# rows are a failed run, not agreement.
case "$base" in
    CRASH|TIMEOUT)
        echo "run-diff: every row is $base; not agreement" >&2
        exit 1
        ;;
esac
exit 0
