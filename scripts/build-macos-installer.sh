#!/bin/bash
set -euo pipefail

# Run through the CMake macos_installer target so dependencies and version agree.
if [[ "$(uname -s)" != Darwin || $# -ne 4 ]]; then
    echo "Usage (macOS): $0 BUILD_DIR VERSION CONFIGURATION NOTICES_DIR" >&2
    exit 1
fi
build_dir="$(cd "$1" && pwd)"
version="$2"
configuration="$3"
notices_dir="$4"
source_dir="$(cd "$(dirname "$0")/.." && pwd)"
output_dir="$build_dir/installers"
mkdir -p "$output_dir"
stage="$(mktemp -d "$output_dir/.stage.XXXXXX")"
trap 'rm -rf "$stage"' EXIT

app_identity="${GROOVESTACK_APPLICATION_IDENTITY:--}"
installer_identity="${GROOVESTACK_INSTALLER_IDENTITY:-}"
notary_profile="${GROOVESTACK_NOTARY_PROFILE:-}"
if [[ -n "$notary_profile" && ( "$app_identity" == - || -z "$installer_identity" ) ]]; then
    echo "Notarisation requires both application and installer signing identities." >&2
    exit 1
fi

mkdir -p "$stage/packages" "$stage/resources"
for format in AU VST3; do
    if [[ "$format" == AU ]]; then
        bundle="GrooveStack.component"
        location="/Library/Audio/Plug-Ins/Components"
        package_id="audio.groovestack.installer.au"
    else
        bundle="GrooveStack.vst3"
        location="/Library/Audio/Plug-Ins/VST3"
        package_id="audio.groovestack.installer.vst3"
    fi
    payload="$stage/payload-$format"
    mkdir -p "$payload"
    /usr/bin/ditto "$build_dir/GrooveStack_artefacts/$configuration/$format/$bundle" "$payload/$bundle"
    /usr/bin/lipo "$payload/$bundle/Contents/MacOS/GrooveStack" -verify_arch x86_64 arm64

    if [[ "$app_identity" == - ]]; then
        /usr/bin/codesign --force --sign - --timestamp=none "$payload/$bundle"
    else
        /usr/bin/codesign --force --sign "$app_identity" --options runtime --timestamp "$payload/$bundle"
    fi
    /usr/bin/codesign --verify --strict "$payload/$bundle"
    /bin/chmod -R a+rX,go-w "$payload/$bundle"

    plist="$stage/$format-components.plist"
    /usr/bin/pkgbuild --analyze --root "$payload" "$plist"
    # Fixed destinations must also be honoured when an older copy is elsewhere.
    index=0
    while /usr/libexec/PlistBuddy -c "Print :$index" "$plist" >/dev/null 2>&1; do
        /usr/libexec/PlistBuddy -c "Set :$index:BundleIsRelocatable false" "$plist" 2>/dev/null || \
            /usr/libexec/PlistBuddy -c "Add :$index:BundleIsRelocatable bool false" "$plist"
        /usr/libexec/PlistBuddy -c "Set :$index:BundleOverwriteAction upgrade" "$plist" 2>/dev/null || \
            /usr/libexec/PlistBuddy -c "Add :$index:BundleOverwriteAction string upgrade" "$plist"
        index=$((index + 1))
    done
    /usr/bin/pkgbuild --root "$payload" --component-plist "$plist" \
        --identifier "$package_id" --version "$version" --install-location "$location" \
        --ownership recommended "$stage/packages/GrooveStack-$format.pkg"
done

/usr/bin/ditto "$source_dir/packaging/macos/Welcome.html" "$stage/resources/Welcome.html"
{
    for notice in JUCE.md Signalsmith-Stretch.txt Signalsmith-Linear.txt; do
        echo "$notice"
        echo "============================================================"
        cat "$notices_dir/$notice"
        echo
        echo
    done
} > "$stage/resources/Dependency-Licences.txt"
cat > "$stage/Distribution.xml" <<EOF_XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>GrooveStack $version</title>
  <welcome file="Welcome.html" mime-type="text/html"/>
  <readme file="Dependency-Licences.txt" mime-type="text/plain"/>
  <options customize="always" require-scripts="false" hostArchitectures="x86_64,arm64"/>
  <domains enable_anywhere="false" enable_currentUserHome="false" enable_localSystem="true"/>
  <allowed-os-versions><os-version min="11.0"/></allowed-os-versions>
  <choices-outline>
    <line choice="au"/>
    <line choice="vst3"/>
  </choices-outline>
  <choice id="au" title="Audio Unit (AU)" description="Installs GrooveStack.component for Logic Pro and other AU hosts." start_selected="true">
    <pkg-ref id="audio.groovestack.installer.au"/>
  </choice>
  <choice id="vst3" title="VST3" description="Installs GrooveStack.vst3 for Ableton Live and other VST3 hosts." start_selected="true">
    <pkg-ref id="audio.groovestack.installer.vst3"/>
  </choice>
  <pkg-ref id="audio.groovestack.installer.au" version="$version" auth="Root">GrooveStack-AU.pkg</pkg-ref>
  <pkg-ref id="audio.groovestack.installer.vst3" version="$version" auth="Root">GrooveStack-VST3.pkg</pkg-ref>
</installer-gui-script>
EOF_XML

package="$output_dir/GrooveStack-$version-macOS-Universal2.pkg"
product_args=(--distribution "$stage/Distribution.xml" --package-path "$stage/packages" --resources "$stage/resources")
if [[ -n "$installer_identity" ]]; then
    product_args+=(--sign "$installer_identity" --timestamp)
fi
# Publish only a completed package; keep a previous installer on packaging failure.
/usr/bin/productbuild "${product_args[@]}" "$stage/GrooveStack.pkg"
if [[ -n "$notary_profile" ]]; then
    /usr/bin/xcrun notarytool submit "$stage/GrooveStack.pkg" --keychain-profile "$notary_profile" --wait
    /usr/bin/xcrun stapler staple "$stage/GrooveStack.pkg"
fi
/bin/mv -f "$stage/GrooveStack.pkg" "$package"
(cd "$output_dir" && /usr/bin/shasum -a 256 "$(basename "$package")" > "$(basename "$package").sha256")
echo "Installer ready: $package"
