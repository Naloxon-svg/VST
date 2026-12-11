#!/usr/bin/env bash
set -euo pipefail

if [[ $# -lt 1 || $# -gt 2 ]]; then
  echo "Usage: $0 <path-to-vst3-bundle> [output-zip]" >&2
  exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PLUGIN_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
REPO_ROOT="$(cd "$PLUGIN_ROOT/.." && pwd)"

BUNDLE_SRC="$1"
OUTPUT_ZIP="${2:-$REPO_ROOT/generated-artifacts/hybrid-analog-drum-machine-windows-x64.zip}"
case "$OUTPUT_ZIP" in
  /*) ;;
  *) OUTPUT_ZIP="$PWD/$OUTPUT_ZIP" ;;
esac

if [[ ! -d "$BUNDLE_SRC" ]]; then
  echo "Error: VST3 bundle directory not found: $BUNDLE_SRC" >&2
  exit 1
fi

BUNDLE_NAME="$(basename "$BUNDLE_SRC")"
if [[ "$BUNDLE_NAME" != *.vst3 ]]; then
  echo "Error: Expected a .vst3 bundle directory, got: $BUNDLE_NAME" >&2
  exit 1
fi

STAGING_DIR="$(mktemp -d)"
trap 'rm -rf "$STAGING_DIR"' EXIT

cp -R "$BUNDLE_SRC" "$STAGING_DIR/$BUNDLE_NAME"
find "$STAGING_DIR/$BUNDLE_NAME" -type f \( -name '*.pdb' -o -name '*.lib' \) -delete
cp "$PLUGIN_ROOT/assets/factory-packs/FACTORY_SAMPLE_LICENSES.txt" \
  "$STAGING_DIR/$BUNDLE_NAME/Contents/Resources/FACTORY_SAMPLE_LICENSES.txt"

cp "$PLUGIN_ROOT/scripts/install-vst3.ps1" "$STAGING_DIR/install-vst3.ps1"
mkdir -p "$STAGING_DIR/sample-packs"
cp "$PLUGIN_ROOT/assets/factory-packs/source-archives/"*.tgz \
  "$STAGING_DIR/sample-packs/"
cp "$PLUGIN_ROOT/assets/factory-packs/FACTORY_SAMPLE_LICENSES.txt" \
  "$STAGING_DIR/FACTORY_SAMPLE_LICENSES.txt"

cat > "$STAGING_DIR/README.txt" <<'EOF'
Hybrid Analog Drum Machine VST3 - Windows x64

This package contains the VST3 bundle, installer, installation
instructions, sample source packs, and SHA256 checksum. See INSTALL.txt
before installing and FACTORY_SAMPLE_LICENSES.txt before redistributing.
The plugin is a prerelease prototype. Review native-plugin/README.md
in the source repository for feature scope and licensing information.
EOF

cat > "$STAGING_DIR/INSTALL.txt" <<'EOF'
Hybrid Analog Drum Machine VST3 - Windows x64

1. Extract this ZIP file.
2. Open PowerShell as Administrator in the extracted folder.
3. Run:
   .\install-vst3.ps1 -PluginBundle ".\Hybrid Analog Drum Machine.vst3"
4. Rescan VST3 plug-ins in your DAW.

The installer refuses to overwrite an existing bundle. Back up or
remove the existing bundle before installing an update.

The VST embeds factory sounds. The full original sample source packs are
included in the sample-packs folder. Read FACTORY_SAMPLE_LICENSES.txt before
redistributing this package; the TR-909 recordings may not be distributed
for profit.
EOF

MODULE_REL="$(cd "$STAGING_DIR" && find "$BUNDLE_NAME" -type f -name '*.vst3' | head -n 1)"
if [[ -z "$MODULE_REL" ]]; then
  echo "Error: Packaged bundle does not contain a .vst3 binary module." >&2
  exit 1
fi

(
  cd "$STAGING_DIR"
  sha256sum "$MODULE_REL" > SHA256SUMS.txt
)

mkdir -p "$(dirname "$OUTPUT_ZIP")"
rm -f "$OUTPUT_ZIP"
(
  cd "$STAGING_DIR"
  zip -qr "$OUTPUT_ZIP" .
)

echo "Packaged release archive: $OUTPUT_ZIP"
