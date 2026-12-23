#!/usr/bin/env bash
# Packages the DLL and configs into a MO2/Vortex-ready layout.
#
# Usage:
#   scripts/package.sh [version]
#
# Output:
#   dist/DynamicPhysique-<version>.zip
#   dist/DynamicPhysique-<version>/
#
# The ZIP is a FOMOD installer that asks SunHelm or Last Seed. Both variants
# are stored under variants/<provider>/ and the FOMOD copies the chosen one to
# the final paths.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

VERSION="${1:-1.1.0}"
ZIP="${ZIP_ROOT:-/home/christian/dev/tools/zip-root}/usr/bin/zip"
DLL="$ROOT/build/linux-clangcl/Dynamic_Physique.dll"

if [[ ! -f "$DLL" ]]; then
    echo "Missing $DLL. Run scripts/build-linux.sh first." >&2
    exit 1
fi

for required in \
    data/Magelight/DynamicPhysique/views/hud/index.html \
    config/DynamicPhysique/config.json \
    config/DynamicPhysique/config.lastseed.json \
    config/DynamicPhysique/mcm/config.json \
    config/DynamicPhysique/mcm/config.lastseed.json \
    config/DynamicPhysique/mcm/settings.ini \
    config/DynamicPhysique/mcm/settings.lastseed.ini \
    data/Scripts/DPH_MCM.pex \
    data/Scripts/DPH_Native.pex; do
    if [[ ! -f "$ROOT/$required" ]]; then
        echo "Missing $required" >&2
        exit 1
    fi
done

python3 "$ROOT/scripts/build-esp.py" "$ROOT/DynamicPhysique.esp"
python3 "$ROOT/scripts/validate-esp.py" "$ROOT/DynamicPhysique.esp"

OUT="$ROOT/dist/DynamicPhysique-$VERSION"
rm -rf "$OUT"
mkdir -p "$OUT/SKSE/Plugins/DynamicPhysique"

cp "$DLL" "$OUT/SKSE/Plugins/DynamicPhysique.dll"
cp "$ROOT/config/DynamicPhysique/config.schema.json" "$OUT/SKSE/Plugins/DynamicPhysique/config.schema.json"
cp "$ROOT/README.md" "$OUT/README.md"
cp "$ROOT/CHANGELOG.md" "$OUT/CHANGELOG.md"
cp "$ROOT/LICENSE" "$OUT/LICENSE"
cp "$ROOT/NOTICE.md" "$OUT/NOTICE.md"
cp "$ROOT/DynamicPhysique.esp" "$OUT/DynamicPhysique.esp"

mkdir -p "$OUT/Magelight/DynamicPhysique/views/hud"
cp "$ROOT/data/Magelight/DynamicPhysique/views/hud/index.html" \
   "$OUT/Magelight/DynamicPhysique/views/hud/index.html"

mkdir -p "$OUT/Scripts"
cp "$ROOT/data/Scripts/DPH_MCM.pex" "$OUT/Scripts/DPH_MCM.pex"
cp "$ROOT/data/Scripts/DPH_Native.pex" "$OUT/Scripts/DPH_Native.pex"

mkdir -p "$OUT/licenses" "$OUT/fomod"
cp "$ROOT/licenses/CommonLibSSE-NG-COPYING.txt" "$OUT/licenses/CommonLibSSE-NG-COPYING.txt"
cp "$ROOT/licenses/CommonLibSSE-NG-EXCEPTIONS.md" "$OUT/licenses/CommonLibSSE-NG-EXCEPTIONS.md"
cp "$ROOT/fomod/info.xml" "$OUT/fomod/info.xml"
cp "$ROOT/fomod/ModuleConfig.xml" "$OUT/fomod/ModuleConfig.xml"

# SunHelm variant.
mkdir -p "$OUT/variants/sunhelm/SKSE/Plugins/DynamicPhysique" \
         "$OUT/variants/sunhelm/MCM/Config/DynamicPhysique"
cp "$ROOT/config/DynamicPhysique/config.json" "$OUT/variants/sunhelm/SKSE/Plugins/DynamicPhysique/config.json"
cp "$ROOT/config/DynamicPhysique/mcm/config.json" "$OUT/variants/sunhelm/MCM/Config/DynamicPhysique/config.json"
cp "$ROOT/config/DynamicPhysique/mcm/settings.ini" "$OUT/variants/sunhelm/MCM/Config/DynamicPhysique/settings.ini"

# Last Seed variant.
mkdir -p "$OUT/variants/lastseed/SKSE/Plugins/DynamicPhysique" \
         "$OUT/variants/lastseed/MCM/Config/DynamicPhysique"
cp "$ROOT/config/DynamicPhysique/config.lastseed.json" "$OUT/variants/lastseed/SKSE/Plugins/DynamicPhysique/config.json"
cp "$ROOT/config/DynamicPhysique/mcm/config.lastseed.json" "$OUT/variants/lastseed/MCM/Config/DynamicPhysique/config.json"
cp "$ROOT/config/DynamicPhysique/mcm/settings.lastseed.ini" "$OUT/variants/lastseed/MCM/Config/DynamicPhysique/settings.ini"

rm -f "$ROOT/dist/DynamicPhysique-$VERSION.zip"
(
    cd "$OUT"
    "$ZIP" -r -9 "$ROOT/dist/DynamicPhysique-$VERSION.zip" . >/dev/null
)

echo "Package: $ROOT/dist/DynamicPhysique-$VERSION.zip"
ls -lh "$ROOT/dist/DynamicPhysique-$VERSION.zip"
