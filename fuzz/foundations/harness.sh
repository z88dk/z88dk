#!/usr/bin/env bash
# Shared paths for run-one.sh and run-diff.sh. Sourced, not executed.
if [ -z "${BASH_SOURCE[0]:-}" ]; then
    echo "harness.sh: source this file from bash" >&2
    return 1 2>/dev/null || exit 1
fi

HARNESS_DIR=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
HARNESS_ROOT=$(CDPATH= cd -- "$HARNESS_DIR/../.." && pwd)
HARNESS_BIN="$HARNESS_DIR/build-asan/bin"
HARNESS_CONFIGS="$HARNESS_DIR/configs.txt"

# Leak reports on process exit are not compiler crashes. Real ASan/UBSan
# findings still abort when halt_on_error and abort_on_error are set.
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0:halt_on_error=1:abort_on_error=1}"
export UBSAN_OPTIONS="${UBSAN_OPTIONS:-halt_on_error=1:abort_on_error=1:print_stacktrace=1}"
export ZCCCFG="${ZCCCFG:-$HARNESS_ROOT/lib/config}"

# zcc finds ucpp, sccz80, copt, and zpragma beside argv[0]. The link step
# runs the bare name z88dk-z80asm, and the shell searches PATH. Put the
# sanitizer bin first so a missing PATH entry cannot link with another
# assembler or fail every row while run-diff still exits 0.
case ":${PATH:-}:" in
    *":$HARNESS_BIN:"*) ;;
    *) PATH="$HARNESS_BIN${PATH:+:$PATH}" ;;
esac
export PATH

harness_zcc() {
    if [ -x "$HARNESS_BIN/zcc" ]; then
        printf '%s\n' "$HARNESS_BIN/zcc"
        return 0
    fi
    echo "harness: missing $HARNESS_BIN/zcc (run fuzz/foundations/build-asan.sh)" >&2
    return 1
}

# Prefer FUZZ_TICKS, then this checkout's bin/z88dk-ticks, then the asan
# build, then z88dk-ticks on PATH.
harness_ticks() {
    local built="$HARNESS_BIN/z88dk-ticks"
    if [ -n "${FUZZ_TICKS:-}" ] && [ -x "$FUZZ_TICKS" ]; then
        printf '%s\n' "$FUZZ_TICKS"
        return 0
    fi
    if [ -x "$HARNESS_ROOT/bin/z88dk-ticks" ]; then
        printf '%s\n' "$HARNESS_ROOT/bin/z88dk-ticks"
        return 0
    fi
    if [ -x "$built" ]; then
        printf '%s\n' "$built"
        return 0
    fi
    if command -v z88dk-ticks >/dev/null 2>&1; then
        command -v z88dk-ticks
        return 0
    fi
    echo "harness: no z88dk-ticks; run fuzz/foundations/build-asan.sh" >&2
    return 1
}

# Map a configs.txt zcc argument string to the ticks CPU flag.
# An explicit -m<cpu> is passed through. Otherwise -clib=8080 and
# -clib=8085 select that model. The default +test clib is Z80.
harness_ticks_model() {
    local args=$1 w explicit=""
    # Flags in configs.txt are whitespace-separated and contain no spaces.
    # shellcheck disable=SC2086
    for w in $args; do
        case "$w" in
            -m*) explicit=$w ;;
        esac
    done
    if [ -n "$explicit" ]; then
        printf '%s\n' "$explicit"
        return 0
    fi
    case " $args " in
        *" -clib=8080 "*) printf '%s\n' -m8080 ;;
        *" -clib=8085 "*) printf '%s\n' -m8085 ;;
        *) printf '%s\n' -mz80 ;;
    esac
}

# Print the zcc argument string for a config name. Empty and comment lines are skipped.
harness_config_args() {
    local want="$1" name args
    [ -f "$HARNESS_CONFIGS" ] || { echo "harness: missing $HARNESS_CONFIGS" >&2; return 1; }
    while IFS="$(printf '\t')" read -r name args || [ -n "${name:-}" ]; do
        case "$name" in
            ''|\#*) continue ;;
        esac
        if [ "$name" = "$want" ]; then
            printf '%s\n' "$args"
            return 0
        fi
    done < "$HARNESS_CONFIGS"
    echo "harness: unknown config $want" >&2
    return 1
}
