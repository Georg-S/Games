#!/usr/bin/env bash
set -euo pipefail

CONFIG="${1:-Release}"
if [[ "$CONFIG" != "Release" && "$CONFIG" != "Debug" ]]; then
    echo "Usage: $0 [Release|Debug]" >&2
    exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
BUILD_DIR="$REPO_ROOT/build/client-$CONFIG"
DEPLOY_DIR="$REPO_ROOT/build/deploy/$CONFIG/GamesClient"

echo "Configuring GamesClient ($CONFIG) in $BUILD_DIR..."
cmake -S "$REPO_ROOT" -B "$BUILD_DIR" \
    -DCMAKE_BUILD_TYPE="$CONFIG" \
    -DGAMES_BUILD_CLIENT=ON \
    -DGAMES_BUILD_SERVER=OFF \
    -DGAMES_BUILD_TESTS=OFF

echo "Building GamesClient ($CONFIG)..."
cmake --build "$BUILD_DIR" --target GamesClient --parallel

rm -rf "$DEPLOY_DIR"

echo "Deploying Client package to $DEPLOY_DIR..."
cmake --install "$BUILD_DIR" --component Client --prefix "$DEPLOY_DIR"

echo "Client deployed successfully: $DEPLOY_DIR"
