#!/usr/bin/env bash
set -euo pipefail

REPO_URL="https://github.com/f3d-app/clip/archive/refs/heads/main.tar.gz"
DEST_DIR="$(dirname "$0")/clip"
TMP_DIR="$(mktemp -d)"

trap 'rm -rf "$TMP_DIR"' EXIT

curl -L "$REPO_URL" -o "$TMP_DIR/clip.tar.gz"
tar -xzf "$TMP_DIR/clip.tar.gz" -C "$TMP_DIR"

rm -rf "$DEST_DIR"
mkdir -p "$DEST_DIR"

cp -r "$TMP_DIR"/clip-main/* "$DEST_DIR"/

echo "Updated $DEST_DIR from $REPO_URL"
