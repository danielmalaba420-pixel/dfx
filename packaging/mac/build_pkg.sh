#!/bin/bash
# Fabrique l'installateur Mac de DFX (.pkg) : Audio Unit + VST3 + application + banque de sons.
# Signature/notarisation facultatives si les secrets Apple Developer sont fournis :
#   APP_SIGN_ID, INSTALLER_SIGN_ID, NOTARY_APPLE_ID, NOTARY_TEAM_ID, NOTARY_PASSWORD
set -euo pipefail
set -x
VERSION="$1"; ART="$2"; OUT="$3"; BANK="$4"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
mkdir -p "$OUT"

stage () { mkdir -p "$WORK/$1"; cp -R "$2" "$WORK/$1/"; }
stage au   "$ART/AU/DFX.component"
stage vst3 "$ART/VST3/DFX.vst3"
stage app  "$ART/Standalone/DFX.app"

for b in "$WORK"/au/*.component "$WORK"/vst3/*.vst3 "$WORK"/app/*.app; do
  if [ -n "${APP_SIGN_ID:-}" ]; then
    codesign --force --deep --timestamp --options runtime --sign "$APP_SIGN_ID" "$b"
  else
    codesign --force --deep --sign - "$b"
  fi
done

component_pkg () { # nom dossier emplacement bundle
  local plist="$WORK/$1.plist"
  cat > "$plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><array><dict>
  <key>BundleHasStrictIdentifier</key><true/>
  <key>BundleIsRelocatable</key><false/>
  <key>BundleIsVersionChecked</key><false/>
  <key>BundleOverwriteAction</key><string>upgrade</string>
  <key>RootRelativeBundlePath</key><string>$4</string>
</dict></array></plist>
PLIST
  pkgbuild --root "$WORK/$2" --component-plist "$plist" --identifier "com.danova.dfx.$1" \
           --version "$VERSION" --install-location "$3" "$WORK/$1.pkg"
}
component_pkg au   au   "/Library/Audio/Plug-Ins/Components" "DFX.component"
component_pkg vst3 vst3 "/Library/Audio/Plug-Ins/VST3" "DFX.vst3"
component_pkg app  app  "/Applications" "DFX.app"

# la banque de sons (FLAC sans perte), commune a tous les formats
if [ ! -f "$BANK/bank.txt" ]; then echo "Banque introuvable"; exit 1; fi
mkdir -p "$WORK/bank"
cp -R "$BANK"/. "$WORK/bank/"
pkgbuild --root "$WORK/bank" --identifier "com.danova.dfx.banque" --version "$VERSION" \
         --install-location "/Library/Application Support/Danova/DFX/Banque" "$WORK/banque.pkg"

sed "s/@VERSION@/$VERSION/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"
RES="$WORK/resources"; cp -R "$HERE/resources" "$RES"; cp "$HERE/../LICENCE-DFX.txt" "$RES/licence.txt"
PKG="$OUT/DFX-$VERSION-Mac.pkg"
if [ -n "${INSTALLER_SIGN_ID:-}" ]; then
  productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK" --resources "$RES" --sign "$INSTALLER_SIGN_ID" "$PKG"
else
  productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK" --resources "$RES" "$PKG"
fi
if [ -n "${NOTARY_APPLE_ID:-}" ] && [ -n "${INSTALLER_SIGN_ID:-}" ]; then
  xcrun notarytool submit "$PKG" --apple-id "$NOTARY_APPLE_ID" --team-id "$NOTARY_TEAM_ID" --password "$NOTARY_PASSWORD" --wait
  xcrun stapler staple "$PKG"
fi
echo "Built $PKG"
