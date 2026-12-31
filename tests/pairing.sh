#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
clang -std=c23 -fobjc-arc tests/pairing.m -framework ImageIO -framework AppKit -framework VideoToolbox -framework IOKit -framework CoreMedia -framework CoreVideo -framework ScreenCaptureKit -framework ApplicationServices -framework ServiceManagement -o .build/pair-test
python3 tests/pairing.py
