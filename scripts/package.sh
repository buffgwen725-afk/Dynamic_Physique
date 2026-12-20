#!/usr/bin/env bash
# Empaqueta el DLL y el config en un layout listo para MO2/Vortex.
#
# Uso:
#   scripts/package.sh [version]
#
# Salida:
#   dist/DynamicPhysique-<version>.zip
#   dist/DynamicPhysique-<version>/

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

VERSION="${1:-1.0.0}"
ZIP="${ZIP_ROOT:-/home/christian/dev/tools/zip-root}/usr/bin/zip"
DLL="$ROOT/build/linux-clangcl/Dynamic_Physique.dll"

if [[ ! -f "$DLL" ]]; then
    echo "Falta $DLL. Ejecuta scripts/build-linux.sh primero." >&2
    exit 1
fi

python3 "$ROOT/scripts/build-esp.py" "$ROOT/DynamicPhysique.esp"
python3 "$ROOT/scripts/validate-esp.py" "$ROOT/DynamicPhysique.esp"

OUT="$ROOT/dist/DynamicPhysique-$VERSION"
rm -rf "$OUT"
mkdir -p "$OUT/SKSE/Plugins/DynamicPhysique"

cp "$DLL" "$OUT/SKSE/Plugins/DynamicPhysique.dll"
cp "$ROOT/config/DynamicPhysique/config.json" "$OUT/SKSE/Plugins/DynamicPhysique/config.json"
cp "$ROOT/config/DynamicPhysique/config.schema.json" "$OUT/SKSE/Plugins/DynamicPhysique/config.schema.json"
cp "$ROOT/README.md" "$OUT/README.md"
cp "$ROOT/CHANGELOG.md" "$OUT/CHANGELOG.md"
cp "$ROOT/LICENSE" "$OUT/LICENSE"
cp "$ROOT/NOTICE.md" "$OUT/NOTICE.md"
cp "$ROOT/DynamicPhysique.esp" "$OUT/DynamicPhysique.esp"

mkdir -p "$OUT/licenses" "$OUT/fomod"
cp "$ROOT/licenses/CommonLibSSE-NG-COPYING.txt" "$OUT/licenses/CommonLibSSE-NG-COPYING.txt"
cp "$ROOT/licenses/CommonLibSSE-NG-EXCEPTIONS.md" "$OUT/licenses/CommonLibSSE-NG-EXCEPTIONS.md"
cp "$ROOT/fomod/info.xml" "$OUT/fomod/info.xml"
cp "$ROOT/fomod/ModuleConfig.xml" "$OUT/fomod/ModuleConfig.xml"

mkdir -p "$OUT/MCM/Config/DynamicPhysique"
cp "$ROOT/config/DynamicPhysique/mcm/config.json" "$OUT/MCM/Config/DynamicPhysique/config.json"
cp "$ROOT/config/DynamicPhysique/mcm/settings.ini" "$OUT/MCM/Config/DynamicPhysique/settings.ini"

rm -f "$ROOT/dist/DynamicPhysique-$VERSION.zip"
(
    cd "$OUT"
    "$ZIP" -r -9 "$ROOT/dist/DynamicPhysique-$VERSION.zip" . >/dev/null
)

echo "Paquete: $ROOT/dist/DynamicPhysique-$VERSION.zip"
ls -lh "$ROOT/dist/DynamicPhysique-$VERSION.zip"
