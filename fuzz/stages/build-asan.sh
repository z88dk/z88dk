#!/usr/bin/env bash
# Build sanitizer pipeline tools into fuzz/stages/build-asan/bin.
# Objects stay under fuzz/stages/build-asan/work. src/ and ext/ are not written.
# Does not install into the repo bin/ and does not edit sources.
#
# Campaign binaries:
#   z88dk-sccz80   -fno-sanitize-address-use-after-scope
#   z88dk-z80asm   -fno-sanitize=alignment
# Repro binaries, written by this same script:
#   z88dk-sccz80.scope   use-after-scope left on (ledger S0001)
#   z88dk-z80asm.align   alignment checks left on (ledger S0002)
# UBSan stays recoverable (no -fno-sanitize-recover). ASan still aborts.
set -euo pipefail

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/../.." && pwd)
BUILD="$SCRIPT_DIR/build-asan"
WORK="$BUILD/work"
PREFIX="$BUILD"

SAN_CFLAGS="-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined"
SAN_LDFLAGS="-fsanitize=address,undefined"
JOBS=$(nproc 2>/dev/null || echo 2)

if [ "${1:-}" = clean ]; then
    rm -rf "$BUILD"
    exit 0
fi

if [ ! -f "$ROOT/src/zcc/Makefile" ]; then
    echo "build-asan.sh: $ROOT is not a z88dk tree" >&2
    exit 1
fi

# Real directories, symlinked sources. Generated objects then land in $WORK,
# not in the checkout. Directory symlinks are never used for trees that
# receive .o files, so a compiler cannot write through into src/ or ext/.
mirror_dir() {
    local src="$1" dst="$2" path base
    mkdir -p "$dst"
    for path in "$src"/*; do
        [ -e "$path" ] || continue
        base=$(basename "$path")
        case "$base" in
            *.o|*.d|*.obj|*.exe|*.a|*.lib|*.dll) continue ;;
            sccz80|zcc|z88dk-copt|z88dk-ucpp|z88dk-zpragma|z88dk-z80asm|z80asm) continue ;;
        esac
        if [ -d "$path" ]; then
            case "$base" in
                t|dev|probes-retired|Debug|Release|tests|build|fake) continue ;;
            esac
            mirror_dir "$path" "$dst/$base"
        elif [ -f "$path" ]; then
            ln -sfn "$(readlink -f "$path")" "$dst/$base"
        fi
    done
}

# Pass sanitizer flags in the environment. These Makefiles append to CFLAGS,
# LDFLAGS, and CXX_FLAGS with `+=`. A command-line assignment is an override,
# and `+=` does not modify it, so -DSTAND_ALONE and the tool's own -I flags
# would be dropped.
san_make() {
    local dir="$1"
    shift
    (
        export CC=gcc
        export CXX="$BUILD/cxx-wrap"
        extra=${SAN_EXTRA_CFLAGS:-}
        export CFLAGS="$SAN_CFLAGS $extra"
        export CXXFLAGS="$SAN_CFLAGS $extra"
        export CXX_FLAGS="$SAN_CFLAGS $extra"
        export LDFLAGS="$SAN_LDFLAGS"
        make -C "$dir" -j"$JOBS" CROSS=0 "$@"
    )
}

mkdir -p "$BUILD"
cat > "$BUILD/cxx-wrap" << 'EOF'
#!/bin/sh
exec g++ "$@" -Wno-error
EOF
chmod +x "$BUILD/cxx-wrap"

echo "shadow tree -> $WORK"
mkdir -p "$WORK/src" "$WORK/ext" "$PREFIX/bin"

ln -sfn "$(readlink -f "$ROOT/src/Make.common")" "$WORK/src/Make.common"
if [ -f "$ROOT/src/portability.h" ]; then
    ln -sfn "$(readlink -f "$ROOT/src/portability.h")" "$WORK/src/portability.h"
fi

mirror_dir "$ROOT/src/common" "$WORK/src/common"
mirror_dir "$ROOT/ext/regex" "$WORK/ext/regex"
mirror_dir "$ROOT/ext/optparse" "$WORK/ext/optparse"
mirror_dir "$ROOT/ext/uthash" "$WORK/ext/uthash"
mirror_dir "$ROOT/src/ucpp" "$WORK/src/ucpp"
mirror_dir "$ROOT/src/copt" "$WORK/src/copt"
mirror_dir "$ROOT/src/zpragma" "$WORK/src/zpragma"
mirror_dir "$ROOT/src/sccz80" "$WORK/src/sccz80"
mirror_dir "$ROOT/src/zcc" "$WORK/src/zcc"
mirror_dir "$ROOT/src/z80asm" "$WORK/src/z80asm"

# z80asm's makefile builds ../config.h by calling make in its parent of
# parent when the header is missing. That parent is $WORK, which has no
# makefile. Point the shadow tree at the checkout header, or write one
# under $WORK so this script does not create src/config.h.
if [ -f "$ROOT/src/config.h" ]; then
    ln -sfn "$(readlink -f "$ROOT/src/config.h")" "$WORK/src/config.h"
elif [ ! -f "$WORK/src/config.h" ]; then
    printf '%s\n' \
        '#define PREFIX "z88dk"' \
        '#define BINDIR "bin"' \
        '#define UNIX 1' \
        '#define Z88DK_VERSION "fuzz-stages"' \
        > "$WORK/src/config.h"
fi

echo "build z88dk-ucpp"
san_make "$WORK/src/ucpp" PREFIX="$PREFIX" install

echo "build z88dk-copt"
san_make "$WORK/src/copt" PREFIX="$PREFIX" install

echo "build z88dk-zpragma"
san_make "$WORK/src/zpragma" PREFIX="$PREFIX" install

echo "build zcc"
san_make "$WORK/src/zcc" PREFIX="$PREFIX" install

drop_scc() {
    rm -f "$WORK/src/sccz80"/*.o "$WORK/src/sccz80"/*.d \
        "$WORK/src/common/option.o" "$WORK/src/common/option.d"
}

# Campaign sccz80. use-after-scope aborts in reject_inline_on_object on every
# function definition (S0001). Heap ASan and UBSan stay on.
echo "build z88dk-sccz80"
drop_scc
SAN_EXTRA_CFLAGS=-fno-sanitize-address-use-after-scope \
    san_make "$WORK/src/sccz80" PREFIX="$PREFIX" install

# Same sources, use-after-scope left on. Do not install: that name is the
# campaign binary above.
echo "build z88dk-sccz80.scope"
drop_scc
san_make "$WORK/src/sccz80" sccz80
cp -f "$WORK/src/sccz80/sccz80" "$PREFIX/bin/z88dk-sccz80.scope"

# z80asm recompiles ../common and ../../ext/regex. Drop those objects so the
# sanitizer flags apply, and so nothing is reused from the compilers above.
drop_z80asm() {
    find "$WORK/src/z80asm" "$WORK/src/common" "$WORK/ext/regex" \
        \( -name '*.o' -o -name '*.d' \) -delete
}

# Campaign assembler. Alignment checks are off (S0002). The nonnull check
# stays on (S0003). Build the executable only: `make install` also copies
# z88dk-z80asm.lib into ZCCCFG.
echo "build z88dk-z80asm"
drop_z80asm
SAN_EXTRA_CFLAGS=-fno-sanitize=alignment \
    san_make "$WORK/src/z80asm" OPT=-O1 z88dk-z80asm
cp -f "$WORK/src/z80asm/z88dk-z80asm" "$PREFIX/bin/z88dk-z80asm"
cp -f "$WORK/src/z80asm/z88dk-z80asm" "$PREFIX/bin/z80asm"

echo "build z88dk-z80asm.align"
drop_z80asm
san_make "$WORK/src/z80asm" OPT=-O1 z88dk-z80asm
cp -f "$WORK/src/z80asm/z88dk-z80asm" "$PREFIX/bin/z88dk-z80asm.align"

echo "verify"
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0:halt_on_error=1:abort_on_error=1}"
export UBSAN_OPTIONS="${UBSAN_OPTIONS:-halt_on_error=0:print_stacktrace=1}"
BIN="$PREFIX/bin"
verify_ok() {
    local name="$1"
    shift
    if "$@"; then
        echo "ok $name"
    else
        echo "build-asan.sh: $name failed" >&2
        exit 1
    fi
}
verify_ok zcc "$BIN/zcc" --version
echo 'int main(void){return 0;}' > "$BUILD/verify.c"
verify_ok ucpp "$BIN/z88dk-ucpp" -o "$BUILD/verify.i" "$BUILD/verify.c"
verify_ok sccz80 "$BIN/z88dk-sccz80" --c1mode -o "$BUILD/verify-scc.s" "$BUILD/verify.c"
verify_ok copt bash -c "printf '' | $(printf '%q' "$BIN/z88dk-copt") >/dev/null"
verify_ok z80asm "$BIN/z88dk-z80asm"
verify_ok zpragma bash -c "printf '' | $(printf '%q' "$BIN/z88dk-zpragma") >/dev/null"
# .scope and .align abort on the ledger inputs. Presence is the build check.
# The repro commands are what show the sanitizer reports.
for bin in zcc z88dk-ucpp z88dk-sccz80 z88dk-sccz80.scope z88dk-copt z88dk-z80asm z88dk-z80asm.align z88dk-zpragma; do
    if [ ! -x "$BIN/$bin" ]; then
        echo "build-asan.sh: missing $BIN/$bin" >&2
        exit 1
    fi
done
echo "asan bin: $BIN"
echo "repro bin: $BIN/z88dk-sccz80.scope $BIN/z88dk-z80asm.align"
