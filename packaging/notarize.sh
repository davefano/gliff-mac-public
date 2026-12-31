#!/bin/bash
# SIGN_ID='<Developer ID Application identity>' NOTARY_PROFILE='<Keychain profile>' ./packaging/notarize.sh
# Running this script submits both the app (as ZIP) and the signed DMG to Apple.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${SIGN_ID:?Set a Developer ID Application identity}"
# Team API key: pass a private file path, never the key contents.
if [[ -n ${NOTARY_KEY:-}${NOTARY_KEY_ID:-}${NOTARY_ISSUER:-} ]]; then
    : "${NOTARY_KEY:?Set the private .p8 path}" "${NOTARY_KEY_ID:?Set the key ID}" "${NOTARY_ISSUER:?Set the issuer ID}"
    [[ -f "$NOTARY_KEY" && -r "$NOTARY_KEY" ]] || { echo 'Cannot read notarization key.' >&2; exit 1; }
    auth=(--key "$NOTARY_KEY" --key-id "$NOTARY_KEY_ID" --issuer "$NOTARY_ISSUER")
else
    auth=(--keychain-profile "${NOTARY_PROFILE:?Set a named notarytool Keychain profile or team API key}")
fi
export SIGN_ID TIMESTAMP=--timestamp
app='.build/Gliff Mac.app'

if ! xcrun notarytool history "${auth[@]}" >/dev/null 2>&1; then
    echo 'Cannot access notarization history. Check the selected credentials and Apple service access.' >&2
    exit 1
fi

work=$(mktemp -d "${TMPDIR:-/tmp}/gliff-notary.XXXXXXXX")
trap 'rm -rf "$work"' EXIT

verify_signature() {
    local details
    codesign --verify --strict --verbose "$1"
    details=$(codesign -dv --verbose=4 "$1" 2>&1)
    if ! grep -q '^Authority=Developer ID Application:' <<<"$details" ||
       ! grep -q '^Timestamp=' <<<"$details"; then
        echo "Expected a timestamped Developer ID Application signature: $1" >&2
        exit 1
    fi
}

notarize() {
    local result="$work/result.plist" status
    xcrun notarytool submit "$1" "${auth[@]}" --wait \
        --output-format plist >"$result"
    status=$(/usr/libexec/PlistBuddy -c 'Print :status' "$result")
    if [[ "$status" != Accepted ]]; then
        echo "Notarization status: $status. Check notarytool history and log for details." >&2
        exit 1
    fi
    xcrun stapler staple "$2"
    xcrun stapler validate "$2"
    verify_signature "$2"
}

./build.sh
verify_signature "$app"
version=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$app/Contents/Info.plist")
image=".build/Gliff-Mac-$version.dmg"
ditto -c -k --keepParent "$app" "$work/Gliff.zip"
notarize "$work/Gliff.zip" "$app"
spctl --assess --type execute --verbose "$app"

# Package only after the app ticket is attached so offline installs retain it.
./packaging/dmg.sh
verify_signature "$image"
notarize "$image" "$image"
hdiutil verify "$image" >/dev/null
spctl --assess --type open --context context:primary-signature --verbose "$image"
printf 'Notarized and verified: %s\n' "$image"
