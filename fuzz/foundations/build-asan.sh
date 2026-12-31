#!/usr/bin/env bash
# Build the zcc pipeline with AddressSanitizer and UndefinedBehaviorSanitizer.
# Objects stay under fuzz/foundations/build-asan/. Sources in src/ are not modified.
set -euo pipefail

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/../.." && pwd)
BUILD="$SCRIPT_DIR/build-asan"
WORK="$BUILD/work"
PREFIX="$BUILD"

SAN_CFLAGS="-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=undefined"
SAN_LDFLAGS="-fsanitize=address,undefined -fno-sanitize-recover=undefined"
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
            sccz80|zcc|z88dk-80cc|z88dk-copt|z88dk-ucpp|z88dk-zpragma|z88dk-z80asm|z80asm) continue ;;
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

# Placed after every other flag. src/z80asm adds -Werror, and gcc 15 with these
# sanitizers warns inside libstdc++ <regex> (-Wmaybe-uninitialized). -Wno-error
# must follow -Werror; a command-line CXXFLAGS cannot, because += ignores it.
mkdir -p "$BUILD"
cat > "$BUILD/cxx-wrap" << 'EOF'
#!/bin/sh
exec g++ "$@" -Wno-error
EOF
chmod +x "$BUILD/cxx-wrap"

# Fail before the compiler's own include error when a gitlink is empty.
# ext/lua is checked only when ticks is built.
need_tree() {
    local path="$1"
    if [ ! -e "$ROOT/$path" ]; then
        echo "build-asan.sh: missing $path" >&2
        echo "build-asan.sh: git submodule update --init ext/regex ext/optparse ext/uthash ext/lua" >&2
        exit 1
    fi
}
need_tree ext/regex/regcomp.c
need_tree ext/optparse/optparse.h
need_tree ext/uthash/src/uthash.h

# z80asm's makefile builds ../config.h by calling make in its parent of
# parent when the header is missing. That parent is $WORK, which has no
# makefile. Point the shadow tree at the checkout header, or write one
# under the shadow tree. This does not create src/config.h.
write_config_h() {
    local dest="$1"
    if [ -f "$ROOT/src/config.h" ]; then
        ln -sfn "$(readlink -f "$ROOT/src/config.h")" "$dest"
        return 0
    fi
    rm -f "$dest"
    printf '%s\n' \
        '#define PREFIX "z88dk"' \
        '#define BINDIR "bin"' \
        '#define UNIX 1' \
        '#define Z88DK_VERSION "fuzz-foundations"' \
        > "$dest"
}

echo "shadow tree -> $WORK"
mkdir -p "$WORK/src" "$WORK/ext" "$PREFIX/bin"

write_config_h "$WORK/src/config.h"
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
if [ -d "$ROOT/src/80cc" ]; then
    mirror_dir "$ROOT/src/80cc" "$WORK/src/80cc"
fi

# This tree's preprocessor binary is z88dk-ucpp. There is no zpp target.
echo "build z88dk-ucpp"
san_make "$WORK/src/ucpp" PREFIX="$PREFIX" install

echo "build z88dk-copt"
san_make "$WORK/src/copt" PREFIX="$PREFIX" install

# zcc always runs zpragma from its own bin directory. It is part of the
# pipeline even though it is not a compiler.
echo "build z88dk-zpragma"
san_make "$WORK/src/zpragma" PREFIX="$PREFIX" install

# sccz80's dodeclare2 keeps a pointer into a nested DeclSpecs after that
# object is out of scope (reject_inline_on_object). AddressSanitizer reports
# stack-use-after-scope on every function definition, so a default ASan run
# cannot compile. The check stays enabled for the other tools. Heap ASan and
# UBSan stay on for sccz80. Objects are removed so a re-run picks up the flag.
echo "build z88dk-sccz80"
rm -f "$WORK/src/sccz80"/*.o
SAN_EXTRA_CFLAGS=-fno-sanitize-address-use-after-scope \
    san_make "$WORK/src/sccz80" PREFIX="$PREFIX" install

if [ -d "$ROOT/src/80cc" ]; then
    echo "build z88dk-80cc"
    san_make "$WORK/src/80cc" PREFIX="$PREFIX" install
fi

echo "build zcc"
san_make "$WORK/src/zcc" PREFIX="$PREFIX" install

# z80asm recompiles ../common/*.c with its own flags. Drop the objects the
# compilers just produced so those translation units are not reused.
rm -f "$WORK/src/common"/*.o "$WORK/src/common"/*.d

# The assembler runtime library (z88dk-z80asm.lib) is already in the tree.
# `make install` for z80asm rebuilds it and can copy it into ZCCCFG. Build
# only the executable. OPT=-O1 keeps the sanitizer build smaller than -O3.
# Two UBSan checks abort every assembly, before a binary exists:
#   alignment: DEF_CLASS / m_new returns 4-byte-aligned Section1 objects.
#   nonnull-attribute: an empty section calls fwrite(NULL, 1, 0, fp).
# AddressSanitizer and the other undefined checks stay enabled. Objects are
# removed so a re-run picks up the flags.
echo "build z88dk-z80asm"
find "$WORK/src/z80asm" \( -name '*.o' -o -name '*.d' \) -delete
SAN_EXTRA_CFLAGS=-fno-sanitize=alignment,nonnull-attribute \
    san_make "$WORK/src/z80asm" OPT=-O1 z88dk-z80asm
cp -f "$WORK/src/z80asm/z88dk-z80asm" "$PREFIX/bin/z88dk-z80asm"
cp -f "$WORK/src/z80asm/z88dk-z80asm" "$PREFIX/bin/z80asm"

# Ticks is the execution oracle, not a compiler under test. Build it only
# when this checkout and PATH have no usable z88dk-ticks. The build is not
# sanitized: a sanitizer abort inside the emulator would look like a bad program.
build_ticks() {
    local twork="$BUILD/work-ticks"
    if [ ! -e "$ROOT/ext/lua/lua.h" ]; then
        echo "build-asan.sh: missing ext/lua/lua.h" >&2
        echo "build-asan.sh: git submodule update --init ext/lua" >&2
        exit 1
    fi
    echo "build z88dk-ticks (no system ticks found)"
    rm -rf "$twork"
    mkdir -p "$twork/src/common" "$twork/ext" "$PREFIX/bin"
    ln -sfn "$(readlink -f "$ROOT/src/Make.common")" "$twork/src/Make.common"
    write_config_h "$twork/src/config.h"
    ln -sfn "$(readlink -f "$ROOT/src/common/dirname.c")" "$twork/src/common/dirname.c"
    ln -sfn "$(readlink -f "$ROOT/src/common/dirname.h")" "$twork/src/common/dirname.h"
    ln -sfn "$(readlink -f "$ROOT/ext/lua")" "$twork/ext/lua"
    ln -sfn "$(readlink -f "$ROOT/ext/uthash")" "$twork/ext/uthash"
    mkdir -p "$twork/src/ticks"
    # Copies, not symlinks: the Makefile may regenerate lexer output.
    cp -a "$ROOT/src/ticks/." "$twork/src/ticks/"
    find "$twork/src/ticks" -name '*.o' -delete
    find "$twork/src/ticks" -name '*.d' -delete
    make -C "$twork/src/ticks" -j"$JOBS" CC=gcc CXX=g++ CROSS=0 z88dk-ticks
    cp -f "$twork/src/ticks/z88dk-ticks" "$PREFIX/bin/z88dk-ticks"
}

if [ ! -x "$ROOT/bin/z88dk-ticks" ] && ! command -v z88dk-ticks >/dev/null 2>&1; then
    build_ticks
fi

echo "verify"
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0:halt_on_error=1:abort_on_error=1}"
export UBSAN_OPTIONS="${UBSAN_OPTIONS:-halt_on_error=1:abort_on_error=1:print_stacktrace=1}"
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
if [ -x "$BIN/z88dk-80cc" ]; then
    verify_ok 80cc "$BIN/z88dk-80cc" --c1mode -o "$BUILD/verify-80.s" "$BUILD/verify.c"
fi
verify_ok copt bash -c "printf '' | $(printf '%q' "$BIN/z88dk-copt") >/dev/null"
verify_ok z80asm "$BIN/z88dk-z80asm"
verify_ok zpragma bash -c "printf '' | $(printf '%q' "$BIN/z88dk-zpragma") >/dev/null"

echo "asan bin: $BIN"
