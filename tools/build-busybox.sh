#!/usr/bin/env bash
set -euo pipefail

BUSYBOX_VERSION="1.36.1"
WORKSPACE_DIR="/home/michael/azurix"
DEPS_DIR="$WORKSPACE_DIR/.deps"
SRC_DIR="$DEPS_DIR/busybox-$BUSYBOX_VERSION"
TARBALL="$DEPS_DIR/busybox-$BUSYBOX_VERSION.tar.bz2"
URL="https://busybox.net/downloads/busybox-$BUSYBOX_VERSION.tar.bz2"

INITRD_DIR="$WORKSPACE_DIR/initrd"
INITRD_OUT="$WORKSPACE_DIR/initrd.cpio"

mkdir -p "$DEPS_DIR"
mkdir -p "$INITRD_DIR"

if [[ ! -f "$TARBALL" ]]; then
    echo "[BusyBox] Downloading $URL"
    curl -L "$URL" -o "$TARBALL"
fi

if [[ ! -d "$SRC_DIR" ]]; then
    echo "[BusyBox] Extracting sources to $SRC_DIR"
    mkdir -p "$SRC_DIR"
    tar -xjf "$TARBALL" -C "$DEPS_DIR"
fi

cd "$SRC_DIR"

echo "[BusyBox] Preparing clean tree"
make distclean >/dev/null 2>&1 || true

echo "[BusyBox] Preparing minimal non-Linux config (ash only, static, no PIE)"
CFG_FRAG="$(pwd)/.cfg.static_minimal"
cat > "$CFG_FRAG" << 'CFG'
# Core
CONFIG_BUSYBOX=y
CONFIG_FEATURE_INSTALLER=y
CONFIG_INSTALL_APPLET_SYMLINKS=y

# Shell
CONFIG_SH_IS_ASH=y
CONFIG_ASH=y
CONFIG_ASH_OPTIMIZE_FOR_SIZE=y

# Tool groups to avoid Linux-only headers are left disabled by allnoconfig

# Linking
CONFIG_STATIC=y
# CONFIG_PIE is not set
# CONFIG_DESKTOP is not set
CFG
make distclean >/dev/null 2>&1 || true
# Seed minimal config and finalize defaults non-interactively
make KCONFIG_ALLCONFIG="$CFG_FRAG" allnoconfig >/dev/null
yes "" | make olddefconfig >/dev/null 2>&1 || true
sed -i 's/^# CONFIG_STATIC is not set/CONFIG_STATIC=y/' .config || true
grep -q '^CONFIG_STATIC=y' .config || echo 'CONFIG_STATIC=y' >> .config
echo "[BusyBox] Effective config flags:"; grep -E '^(CONFIG_STATIC|# CONFIG_PIE|CONFIG_ASH|CONFIG_BUSYBOX|CONFIG_INSTALL_APPLET_SYMLINKS|CONFIG_FEATURE_INSTALLER|CONFIG_SH_IS_ASH)' .config || true

CC_CMD="gcc"
LD_CMD="gcc"
if command -v x86_64-linux-musl-gcc >/dev/null 2>&1; then
    CC_CMD="x86_64-linux-musl-gcc"
    LD_CMD="x86_64-linux-musl-gcc"
elif command -v musl-gcc >/dev/null 2>&1; then
    CC_CMD="musl-gcc"
    LD_CMD="musl-gcc"
fi

echo "[BusyBox] Building with CC=$CC_CMD (static, non-PIE, baseline x86-64)"
make clean >/dev/null 2>&1 || true
# Force baseline ISA to avoid AVX/AVX2/AVX-512 in userspace
ISA_BASE_FLAGS="-march=x86-64 -mtune=generic -mno-sse -mno-sse2 -mno-sse3 -mno-ssse3 -mno-sse4.1 -mno-sse4.2 -mno-avx -mno-avx2 -mno-avx512f -mno-avx512vl -mno-avx512bw -mno-avx512dq"
# Check whether compiler supports -fno-ifunc
EXTRA_NIFLAG=""
echo 'int main(){return 0;}' > .cctest.c
if "$CC_CMD" -c -fno-ifunc .cctest.c -o .cctest.o >/dev/null 2>&1; then
  EXTRA_NIFLAG="-fno-ifunc"
  echo "[BusyBox] Compiler supports -fno-ifunc"
else
  echo "[BusyBox] Compiler does NOT support -fno-ifunc; proceeding without it"
fi
rm -f .cctest.c .cctest.o || true
# Ensure configuration is fully non-interactive just before build
yes "" | make olddefconfig >/dev/null 2>&1 || true
make -j"$(nproc)" \
    CC="$CC_CMD -static -fno-pie -no-pie $EXTRA_NIFLAG $ISA_BASE_FLAGS" \
    LD="$LD_CMD -static -no-pie" \
    CFLAGS+=" -fno-pie $EXTRA_NIFLAG $ISA_BASE_FLAGS" \
    LDFLAGS+=" -static -no-pie" \
    CONFIG_STATIC=y CONFIG_PIE=n busybox

echo "[BusyBox] Installing into $INITRD_DIR"
make CONFIG_PREFIX="$INITRD_DIR" install

echo "[initrd] Repacking $INITRD_OUT"
cd "$INITRD_DIR"
find . -print0 \
  | cpio --null -ov --owner 0:0 --format=newc \
  > "$INITRD_OUT"

echo "[verify] file(1) output for busybox:"
file "$INITRD_DIR/bin/busybox" || true

echo "[verify] readelf -h busybox:"
readelf -h "$INITRD_DIR/bin/busybox" | sed -n '1,50p' || true

echo "[verify] readelf -l busybox (should have no INTERP):"
readelf -l "$INITRD_DIR/bin/busybox" | sed -n '1,120p' || true
echo "[verify] relocations (should NOT contain IRELATIVE):"
readelf -r "$INITRD_DIR/bin/busybox" | sed -n '1,200p' || true

echo "[Done] BusyBox is built and initrd.cpio updated."


