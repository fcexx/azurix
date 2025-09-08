#!/usr/bin/env bash
set -euo pipefail

OUT_INITRD="${1:-/home/michael/azurix/initrd.cpio}"
WS="/home/michael/azurix"
INITRD_DIR="$WS/initrd"

mkdir -p "$INITRD_DIR"

echo "[INITRD] (re)building BusyBox and initrd"
bash "$WS/tools/build-busybox.sh"

cd "$INITRD_DIR"
if [[ ! -f bin/sh ]]; then
  ln -sf busybox bin/sh || true
fi

# Add simple /init if missing
if [[ ! -f init ]]; then
  cat > init <<'EOF'
#!/bin/sh
echo "[init] running"
echo "--- BusyBox banner ---"
/bin/busybox --help | head -n 5
echo "-----------------------"
echo "Spawning shell..."
exec /bin/busybox sh
EOF
  chmod +x init
fi

echo "[INITRD] packing -> $OUT_INITRD"
find . -print0 | cpio --null -ov --owner 0:0 --format=newc > "$OUT_INITRD"
echo "[INITRD] done"


