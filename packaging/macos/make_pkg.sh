#!/usr/bin/env bash
# Builds the macOS installer (.pkg) and zip from the JUCE build artefacts.
#
#   packaging/macos/make_pkg.sh <artefacts dir> <version> <output dir>
#   e.g. packaging/macos/make_pkg.sh build/SuperPattern_artefacts/Release 1.1.0 dist
#
# Signing and notarization are optional and controlled by environment variables:
#   SP_SIGN_APP         codesign identity, e.g. "Developer ID Application: Name (TEAMID)"
#   SP_SIGN_INSTALLER   installer identity, e.g. "Developer ID Installer: Name (TEAMID)"
#   SP_KEYCHAIN         keychain that holds both identities (optional)
#   Notarization, either:
#     SP_NOTARY_KEY, SP_NOTARY_KEY_ID, SP_NOTARY_ISSUER
#                        App Store Connect API key: path to the .p8 file, its Key ID, the Issuer ID
#   or:
#     SP_NOTARY_PROFILE  a profile saved with `xcrun notarytool store-credentials`
#
# Without SP_SIGN_APP the bundles are ad-hoc signed and the pkg is unsigned (local testing only).
set -euo pipefail

if [[ $# -ne 3 ]]; then
    sed -n '2,5p' "$0"
    exit 1
fi

ARTEFACTS=$(cd "$1" && pwd)
VERSION=$2
mkdir -p "$3"
OUT=$(cd "$3" && pwd)
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)

NAME="SuperPattern-$VERSION-macOS"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

KC_ARGS=()
[[ -n "${SP_KEYCHAIN:-}" ]] && KC_ARGS=(--keychain "$SP_KEYCHAIN")

# ---- Stage and sign the bundles ----------------------------------------------------
mkdir -p "$WORK/payload/Components" "$WORK/payload/VST3" "$WORK/payload/Applications"
ditto "$ARTEFACTS/AU/SuperPattern.component"  "$WORK/payload/Components/SuperPattern.component"
ditto "$ARTEFACTS/VST3/SuperPattern.vst3"     "$WORK/payload/VST3/SuperPattern.vst3"
ditto "$ARTEFACTS/Standalone/SuperPattern.app" "$WORK/payload/Applications/SuperPattern.app"

BUNDLES=("$WORK/payload/Components/SuperPattern.component"
         "$WORK/payload/VST3/SuperPattern.vst3"
         "$WORK/payload/Applications/SuperPattern.app")

# The MCP bridge inside the app (Contents/MacOS/superpattern-mcp) is signed first: codesign
# does not sign nested programs of a bundle by itself.
BRIDGE="$WORK/payload/Applications/SuperPattern.app/Contents/MacOS/superpattern-mcp"
if [[ -f "$BRIDGE" ]]; then
    if [[ -n "${SP_SIGN_APP:-}" ]]; then
        codesign --force --timestamp --options runtime ${KC_ARGS[@]+"${KC_ARGS[@]}"} --sign "$SP_SIGN_APP" "$BRIDGE"
    else
        codesign --force --sign - "$BRIDGE"
    fi
fi

for b in "${BUNDLES[@]}"; do
    if [[ -n "${SP_SIGN_APP:-}" ]]; then
        codesign --force --timestamp --options runtime ${KC_ARGS[@]+"${KC_ARGS[@]}"} --sign "$SP_SIGN_APP" "$b"
    else
        codesign --force --sign - "$b"
    fi
    codesign --verify --deep --strict "$b"
done

# ---- Component packages ------------------------------------------------------------
# make_component <payload subdir> <install location> <identifier>
make_component()
{
    local src="$WORK/payload/$1" plist="$WORK/$3.plist"

    # Install exactly where we say: without this, Installer "relocates" the bundle to any
    # copy with the same bundle ID it finds on disk (e.g. a build folder).
    pkgbuild --analyze --root "$src" "$plist" >/dev/null
    local i=0
    while /usr/libexec/PlistBuddy -c "Print :$i" "$plist" >/dev/null 2>&1; do
        /usr/libexec/PlistBuddy -c "Delete :$i:BundleIsRelocatable" "$plist" >/dev/null 2>&1 || true
        /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$plist"
        i=$((i + 1))
    done

    local scripts=()
    [[ "$3" == "com.toranux.superpattern.pkg.au" ]] && scripts=(--scripts "$HERE/scripts")

    pkgbuild --root "$src" --component-plist "$plist" --install-location "$2" \
             --identifier "$3" --version "$VERSION" ${scripts[@]+"${scripts[@]}"} \
             "$WORK/pkgs/$3.pkg" >/dev/null
}

mkdir -p "$WORK/pkgs"
make_component Components   /Library/Audio/Plug-Ins/Components com.toranux.superpattern.pkg.au
make_component VST3         /Library/Audio/Plug-Ins/VST3       com.toranux.superpattern.pkg.vst3
make_component Applications /Applications                      com.toranux.superpattern.pkg.app

# ---- Product archive ---------------------------------------------------------------
sed "s/@VERSION@/$VERSION/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"
mkdir -p "$WORK/resources"
cp "$HERE/resources/"* "$WORK/resources/"
cp "$ROOT/LICENSE" "$WORK/resources/LICENSE.txt"

PKG="$OUT/$NAME.pkg"
SIGN_PKG=()
if [[ -n "${SP_SIGN_INSTALLER:-}" ]]; then
    SIGN_PKG=(--sign "$SP_SIGN_INSTALLER" --timestamp ${KC_ARGS[@]+"${KC_ARGS[@]}"})
elif [[ -n "${SP_SIGN_APP:-}" ]]; then
    echo "error: SP_SIGN_APP is set but SP_SIGN_INSTALLER is not" >&2
    exit 1
fi
productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK/pkgs" \
             --resources "$WORK/resources" ${SIGN_PKG[@]+"${SIGN_PKG[@]}"} "$PKG"

# ---- Notarize ----------------------------------------------------------------------
NOTARY=()
if [[ -n "${SP_NOTARY_KEY:-}" ]]; then
    NOTARY=(--key "$SP_NOTARY_KEY" --key-id "$SP_NOTARY_KEY_ID" --issuer "$SP_NOTARY_ISSUER")
elif [[ -n "${SP_NOTARY_PROFILE:-}" ]]; then
    NOTARY=(--keychain-profile "$SP_NOTARY_PROFILE")
fi

if [[ ${#NOTARY[@]} -gt 0 && -n "${SP_SIGN_INSTALLER:-}" ]]; then
    echo "Notarizing $PKG (usually takes a few minutes)…"
    if ! xcrun notarytool submit "$PKG" "${NOTARY[@]}" --wait --timeout 30m --output-format json > "$WORK/notary.json"; then
        cat "$WORK/notary.json" >&2 || true
        exit 1
    fi
    cat "$WORK/notary.json"
    if ! grep -q '"status" *: *"Accepted"' "$WORK/notary.json"; then
        ID=$(sed -nE 's/.*"id" *: *"([^"]+)".*/\1/p' "$WORK/notary.json")
        [[ -n "$ID" ]] && xcrun notarytool log "$ID" "${NOTARY[@]}" >&2 || true
        echo "error: notarization was not accepted" >&2
        exit 1
    fi
    xcrun stapler staple "$PKG"
    # The bundles are notarized too (same code as in the pkg); staple what can be stapled.
    for b in "${BUNDLES[@]}"; do xcrun stapler staple "$b" >/dev/null 2>&1 || true; done
    spctl --assess --type install -vv "$PKG"
else
    echo "warning: $PKG is not notarized (no signing identity or notary credentials)" >&2
fi

# ---- Zip (manual install) ----------------------------------------------------------
mkdir -p "$WORK/$NAME"
for b in "${BUNDLES[@]}"; do ditto "$b" "$WORK/$NAME/$(basename "$b")"; done
cp "$ROOT/README.md" "$ROOT/LICENSE" "$ROOT/CHANGELOG.md" "$ROOT/docs/PLATFORMS.md" "$WORK/$NAME/"
rm -f "$OUT/$NAME.zip"
ditto -c -k --keepParent "$WORK/$NAME" "$OUT/$NAME.zip"

echo "Created:"
echo "  $PKG"
echo "  $OUT/$NAME.zip"
