#!/usr/bin/env bash
set -euo pipefail

SCRIPT_REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SRC_DIR=""
IN_PLACE=0

if [ -d "$SCRIPT_REPO/player" ] && [ -d "$SCRIPT_REPO/studio" ]; then
  case "$SCRIPT_REPO" in
    /mnt/c/*|/media/sf_*|/mnt/ba-l2d*)
      SRC_DIR="$SCRIPT_REPO"
      ;;
    *)
      DEST_DIR="$SCRIPT_REPO"
      IN_PLACE=1
      ;;
  esac
fi

if [ "$IN_PLACE" -eq 0 ] && [ -z "$SRC_DIR" ]; then
  for cand in /mnt/c/Nur/BA-L2D-Studio-Final /media/sf_BA-L2D /media/sf_BA-L2D-Studio-Final /mnt/ba-l2d; do
    if [ -d "$cand/player" ] && [ -d "$cand/studio" ]; then
      SRC_DIR="$cand"
      break
    fi
  done
fi

if [ "$IN_PLACE" -eq 0 ] && [ -z "$SRC_DIR" ]; then
  echo "[ERROR] Repo BA-L2D-Studio-Final not found. Run this script from inside the cloned repo."
  exit 1
fi

if [ "$IN_PLACE" -eq 0 ]; then
  DEST_DIR="$HOME/BA-L2D-Studio-Final"
fi

echo "[1/6] Installing Linux build dependencies, GStreamer audio & Mesa Vulkan ..."
sudo apt-get update
sudo apt-get install -y --no-install-recommends \
  build-essential cmake ninja-build pkg-config curl tar git rsync nodejs npm \
  libvulkan-dev mesa-vulkan-drivers vulkan-tools \
  gstreamer1.0-plugins-base gstreamer1.0-plugins-good gstreamer1.0-pulseaudio gstreamer1.0-alsa \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev \
  libxfixes-dev libxss-dev libwayland-dev libwayland-bin \
  libxkbcommon-dev wayland-protocols libasound2-dev libpulse-dev \
  libdbus-1-dev libudev-dev libgtk-4-dev libwebkitgtk-6.0-dev

if [ "$IN_PLACE" -eq 0 ]; then
  echo "[2/6] Syncing $SRC_DIR -> $DEST_DIR ..."
  mkdir -p "$DEST_DIR"
  rsync -a --delete \
    --exclude='.git' \
    --exclude='player/build' \
    --exclude='player/build-*' \
    --exclude='studio/build' \
    --exclude='studio/build-*' \
    --exclude='player/tools/linux_dxc' \
    "$SRC_DIR/" "$DEST_DIR/"
else
  echo "[2/6] Building in-place at $DEST_DIR ..."
fi

cd "$DEST_DIR"

if [ -d "$DEST_DIR/studio/engine" ] && { [ ! -d "$DEST_DIR/studio/engine/dist" ] || [ ! -d "$DEST_DIR/studio/engine/dist-studio" ] || [ ! -d "$DEST_DIR/studio/engine/dist-hybrid" ]; }; then
  echo "[3/6] Building Studio web engine (dist, dist-studio & dist-hybrid) ..."
  (cd "$DEST_DIR/studio/engine" && npm ci && npm run build && npm run build:studio && npm run build:hybrid)
fi

if [ ! -x "$DEST_DIR/player/tools/linux_dxc/bin/dxc" ]; then
  echo "[4/6] Downloading Linux DXC (SPIR-V compiler) ..."
  mkdir -p "$DEST_DIR/player/tools/linux_dxc"
  curl -fSL -o /tmp/linux_dxc.tar.gz \
    "https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.8.2407/linux_dxc_2024_07_31.x86_64.tar.gz"
  tar -xzf /tmp/linux_dxc.tar.gz -C "$DEST_DIR/player/tools/linux_dxc"
  rm -f /tmp/linux_dxc.tar.gz
fi
export PATH="$DEST_DIR/player/tools/linux_dxc/bin:$PATH"
dxc --version

echo "[5/6] Building ba_l2d_linux (SDL3 GPU Vulkan + SPIR-V) ..."
cmake -S player -B player/build-linux -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DBA_COMPILE_SPIRV=ON
cmake --build player/build-linux --target ba_l2d_linux --parallel

echo "[6/6] Building BA-L2D-Studio (GTK4 + WebKitGTK 6.0) & running tests ..."
cmake -S studio -B studio/build-linux -G Ninja \
  -DCMAKE_BUILD_TYPE=Release
cmake --build studio/build-linux --target BA-L2D-Studio studio_tests --parallel
./studio/build-linux/studio_tests

echo "[VERIFY] Running ba_l2d_linux Vulkan smoke test ..."
./player/build-linux/ba_l2d_linux --renderer gpu --smoke-test

echo "=== ALL DONE! Launch Studio with: $DEST_DIR/studio/build-linux/BA-L2D-Studio ==="
