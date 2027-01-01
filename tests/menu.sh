#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
clang -std=c23 -fobjc-arc tests/menu.m -framework ImageIO -framework AppKit -framework VideoToolbox -framework IOKit -framework CoreMedia -framework CoreVideo -framework ScreenCaptureKit -framework ApplicationServices -framework ServiceManagement -o .build/menu-test
.build/menu-test
clang -std=c23 -fobjc-arc tests/setup091.m -framework AppKit -framework ServiceManagement -framework ApplicationServices -o .build/setup-test
.build/setup-test
