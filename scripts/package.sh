#!/usr/bin/env bash
# Assemble the handheld package (PortMaster layout) from an aarch64 build.
#   scripts/package.sh BUILD_DIR OUT_ZIP
set -euo pipefail
BUILD="${1:-build-arm64}"
OUT="${2:-dist/ReplicantX0X-aarch64.zip}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
STAGE="$(mktemp -d)"

mkdir -p "$STAGE/replicantx0x/projects" "$STAGE/replicantx0x/exports"
cp "$ROOT/package/ReplicantX0X.sh" "$STAGE/"
cp "$BUILD/replicantx0x" "$STAGE/replicantx0x/"
cp "$ROOT/scripts/usb_midi_gadget.sh" "$STAGE/replicantx0x/"
cp "$ROOT/package/port.json" "$STAGE/replicantx0x/"
mkdir -p "$STAGE/replicantx0x/docs"
cp "$ROOT/README.md" "$ROOT/LICENSE" "$STAGE/replicantx0x/"
cp "$ROOT/docs/"*.md "$STAGE/replicantx0x/docs/"
chmod +x "$STAGE/ReplicantX0X.sh" "$STAGE/replicantx0x/replicantx0x" "$STAGE/replicantx0x/usb_midi_gadget.sh"
command -v llvm-strip >/dev/null && llvm-strip "$STAGE/replicantx0x/replicantx0x" || true

mkdir -p "$(dirname "$OUT")"
OUT_ABS="$(cd "$(dirname "$OUT")" && pwd)/$(basename "$OUT")"
rm -f "$OUT_ABS"
(cd "$STAGE" && zip -qr "$OUT_ABS" .)
rm -rf "$STAGE"
echo "package: $OUT_ABS"
