#!/usr/bin/env bash
# Setup Ubuntu 22.04 WSL2 build environment, ZyC Clang 10.0.1, and RMX3370 kernel source.
set -euo pipefail

BASE_DIR="${BASE_DIR:-$HOME/realmeNeo2}"
TOOLCHAIN_DIR="$BASE_DIR/toolchain/clang-10"
KERNEL_DIR="$BASE_DIR/kernel"
KERNEL_REPO="${KERNEL_REPO:-https://github.com/hongphong5115/android_kernel_realme_sm8250.git}"
KERNEL_BRANCH="${KERNEL_BRANCH:-feat/sukisu-nova-susfs-nomount}"
CLANG_URL="https://github.com/ZyCromerZ/Clang/releases/download/10.0.1-20220724-release/Clang-10.0.1-20220724.tar.gz"

echo "[1/3] Installing kernel build dependencies..."
sudo apt-get update
sudo apt-get install -y \
  bc bison build-essential ccache cpio curl flex git kmod \
  libelf-dev libncurses5-dev libssl-dev libtinfo5 libz3-4 \
  python-is-python3 python3 unzip wget zip

echo "[2/3] Installing ZyC Clang 10.0.1 + LLD 10.0.1..."
if [ ! -x "$TOOLCHAIN_DIR/bin/clang" ]; then
  mkdir -p "$TOOLCHAIN_DIR"
  curl -fsSL -o /tmp/clang-10.tar.gz "$CLANG_URL"
  tar -xzf /tmp/clang-10.tar.gz -C "$TOOLCHAIN_DIR"
  rm -f /tmp/clang-10.tar.gz
fi
"$TOOLCHAIN_DIR/bin/clang" --version

echo "[3/3] Cloning RMX3370 kernel source ($KERNEL_BRANCH)..."
if [ ! -d "$KERNEL_DIR/.git" ]; then
  mkdir -p "$BASE_DIR"
  git clone --depth=1 -b "$KERNEL_BRANCH" "$KERNEL_REPO" "$KERNEL_DIR"
fi

echo "WSL2 kernel environment ready at $BASE_DIR"
