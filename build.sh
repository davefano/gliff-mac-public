#!/bin/bash
set -eu
umask 022
cd "$(dirname "$0")"
cmp -s SKILL.md skills/gliff-mac/SKILL.md || { echo 'Sync SKILL.md to skills/gliff-mac/SKILL.md before building.' >&2; exit 1; }
app='.build/Gliff Mac.app'
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
install -m644 LICENSE THIRD_PARTY_NOTICES.md "$app/Contents/Resources/"
mkdir -p "$app/Contents/Resources/notices/blood"
install -m644 notices/blood/* "$app/Contents/Resources/notices/blood/"
install -m644 assets/melt.png "$app/Contents/Resources/melt.png"
install -m644 assets/GliffMac.icns "$app/Contents/Resources/GliffMac.icns"
install -m755 gliff-mac "$app/Contents/Resources/gliff-mac"
install -m755 client/gliff-audio "$app/Contents/Resources/gliff-audio"
install -m644 client/gliff-mac "$app/Contents/Resources/gliff-client"
install -m644 client/gliff-manager "$app/Contents/Resources/gliff-manager"
for f in client/gliff-mac client/gliff-manager; do test "$(wc -c <"$f")" -lt 32768; done
adapter=$(shasum -a 256 client/gliff-mac | cut -d' ' -f1)
manager=$(shasum -a 256 client/gliff-manager | cut -d' ' -f1)
sed "s/@CLIENT@/$adapter/; s/@MANAGER@/$manager/" client/install-manager.sh.in > "$app/Contents/Resources/install-manager.sh"
for skill in gliff-mac gliff-mac-troubleshoot gliff-mac-fleet; do
    dest="$app/Contents/Resources/skills/$skill"
    mkdir -p "$dest"
    install -m644 "skills/$skill/SKILL.md" "$dest/SKILL.md"
done
blood --frozen build gliffmac.main -o "$app/Contents/MacOS/GliffMac"
cat > "$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>org.gliffmac.host</string>
<key>CFBundleIconFile</key><string>GliffMac.icns</string>
<key>CFBundleName</key><string>Gliff Mac</string>
<key>CFBundleExecutable</key><string>GliffMac</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.9.1-dev.1</string>
<key>CFBundleVersion</key><string>19</string>
<key>LSMinimumSystemVersion</key><string>15.0</string>
<key>LSUIElement</key><true/>
<key>NSScreenCaptureUsageDescription</key><string>Share the selected display with a viewer you authorize in the Gliff menu.</string>
</dict></plist>
PLIST
plutil -lint "$app/Contents/Info.plist"
chmod -R a+rX "$app"
codesign --force --options runtime "${TIMESTAMP:---timestamp=none}" --sign "${SIGN_ID:--}" "$app"
codesign --verify --strict --verbose "$app"
