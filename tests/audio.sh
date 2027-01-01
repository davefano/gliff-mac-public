#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -f "$tmp/audio"; rmdir "$tmp"' EXIT
clang -std=c23 -fobjc-arc -Wall -Werror tests/audio.m -framework Foundation -framework ScreenCaptureKit -framework CoreMedia -framework CoreGraphics -o "$tmp/audio"
"$tmp/audio"
python3 -I tests/audio.py
python3 -I tests/audio-relay.py
