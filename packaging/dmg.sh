#!/bin/bash
set -euo pipefail
umask 022
cd "$(dirname "$0")/.."
: "${SIGN_ID:?Set a Developer ID Application identity}"
app='.build/Gliff Mac.app'
codesign --verify --strict "$app"
version=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$app/Contents/Info.plist")
image=".build/Gliff-Mac-$version.dmg"
swift packaging/background.swift
uvx --from dmgbuild==1.6.7 dmgbuild -s packaging/dmg.py 'Gliff Mac' "$image"
codesign --force --sign "$SIGN_ID" "${TIMESTAMP:---timestamp=none}" "$image"
codesign --verify --verbose "$image"
hdiutil verify "$image" >/dev/null
