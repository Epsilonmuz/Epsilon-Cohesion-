#!/usr/bin/env bash
# Builds dist/: a zip of the plugins and an installer .pkg that places
#   VST3 -> /Library/Audio/Plug-Ins/VST3, AU -> /Library/Audio/Plug-Ins/Components,
#   Standalone -> /Applications. No build needed by the user.
# The package is NOT code-signed or notarized yet (M6); see INSTALL.txt.
set -euo pipefail
ART="$1"; OUT="$2"
VERSION="$(grep -m1 -E '^project\(EpsilonCohesion VERSION' CMakeLists.txt | sed -E 's/.*VERSION ([0-9.]+).*/\1/')"
STAGE="$(mktemp -d)"
mkdir -p "$OUT" "$STAGE/vst3" "$STAGE/au" "$STAGE/app"
cp -R "$ART/VST3/Epsilon Cohesion.vst3" "$STAGE/vst3/"
cp -R "$ART/AU/Epsilon Cohesion.component" "$STAGE/au/"
cp -R "$ART/Standalone/Epsilon Cohesion.app" "$STAGE/app/"
pkgbuild --root "$STAGE/vst3" --install-location "/Library/Audio/Plug-Ins/VST3" --identifier com.epsilonsounds.cohesion.vst3 --version "$VERSION" "$STAGE/vst3.pkg"
pkgbuild --root "$STAGE/au" --install-location "/Library/Audio/Plug-Ins/Components" --identifier com.epsilonsounds.cohesion.au --version "$VERSION" "$STAGE/au.pkg"
pkgbuild --root "$STAGE/app" --install-location "/Applications" --identifier com.epsilonsounds.cohesion.app --version "$VERSION" "$STAGE/app.pkg"
productbuild --package "$STAGE/vst3.pkg" --package "$STAGE/au.pkg" --package "$STAGE/app.pkg" "$OUT/Epsilon-Cohesion-$VERSION-macOS.pkg"
cp scripts/INSTALL-macos.txt "$OUT/INSTALL.txt"
( cd "$STAGE" && ditto -c -k --sequesterRsrc vst3 vst3.zip && ditto -c -k --sequesterRsrc au au.zip )
mkdir -p "$STAGE/zip" && cp -R "$STAGE/vst3/"* "$STAGE/au/"* "$STAGE/app/"* "$STAGE/zip/"
ditto -c -k --sequesterRsrc "$STAGE/zip" "$OUT/Epsilon-Cohesion-$VERSION-macOS-plugins.zip"
ls -la "$OUT"
