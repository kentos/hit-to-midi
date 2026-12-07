#!/bin/zsh
# Builds, tests, signs and packages HitToMIDI into dist/HitToMIDI-<version>.pkg.
#
# Optional environment:
#   APP_IDENTITY        "Developer ID Application: ..."  (ad hoc signing without it)
#   INSTALLER_IDENTITY  "Developer ID Installer: ..."    (unsigned pkg without it)
#   NOTARY_PROFILE      keychain profile from `xcrun notarytool store-credentials` (no notarization without it)
set -euo pipefail
cd "${0:A:h}/.."

BUNDLE_ID=com.placeholder.hittomidi
VERSION=$(sed -n 's/^project(HitToMIDI VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
ARTEFACTS=build-release/plugin/HitToMIDI_artefacts/Release
STAGE=build-release/stage
OUT=dist/HitToMIDI-$VERSION.pkg

cmake --preset macos-release
cmake --build --preset macos-release
ctest --test-dir build-release --output-on-failure

rm -rf $STAGE && mkdir -p $STAGE/{vst3,au,app} dist
cp -R $ARTEFACTS/VST3/HitToMIDI.vst3 $STAGE/vst3/
cp -R $ARTEFACTS/AU/HitToMIDI.component $STAGE/au/
cp -R $ARTEFACTS/Standalone/HitToMIDI.app $STAGE/app/

for bundle in $STAGE/vst3/HitToMIDI.vst3 $STAGE/au/HitToMIDI.component $STAGE/app/HitToMIDI.app; do
    mkdir -p $bundle/Contents/Resources
    cp LICENSE THIRD_PARTY_NOTICES.txt $bundle/Contents/Resources/
    if [[ -n ${APP_IDENTITY:-} ]]; then
        codesign --force --options runtime --timestamp --sign "$APP_IDENTITY" $bundle
    else
        codesign --force --sign - $bundle
    fi
    codesign --verify --strict $bundle
done

package() { # name, install location
    local plist=$STAGE/$1.plist
    # Without this, the installer moves the plugin to any other copy of the bundle it finds on disk.
    pkgbuild --analyze --root $STAGE/$1 $plist
    plutil -replace 0.BundleIsRelocatable -bool NO $plist
    pkgbuild --root $STAGE/$1 --component-plist $plist --install-location $2 \
        --identifier $BUNDLE_ID.$1 --version $VERSION $STAGE/$1.pkg
}
package vst3 /Library/Audio/Plug-Ins/VST3
package au /Library/Audio/Plug-Ins/Components
package app /Applications

productbuild ${INSTALLER_IDENTITY:+--sign "$INSTALLER_IDENTITY"} \
    --package $STAGE/vst3.pkg --package $STAGE/au.pkg --package $STAGE/app.pkg $OUT

if [[ -n ${NOTARY_PROFILE:-} ]]; then
    xcrun notarytool submit $OUT --keychain-profile "$NOTARY_PROFILE" --wait
    xcrun stapler staple $OUT
fi

echo "Built $OUT"
