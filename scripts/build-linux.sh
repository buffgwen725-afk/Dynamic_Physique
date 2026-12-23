#!/usr/bin/env bash
# Configures and builds Dynamic_Physique for Windows from Linux.
# Requires phase 0 of docs/PLAN.md to have been completed first.
#
# Usage:
#   scripts/build-linux.sh              # configure if needed and build
#   scripts/build-linux.sh --reconfigure
#   scripts/build-linux.sh --clean

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

# shellcheck source=scripts/env-linux.sh
source "$ROOT/scripts/env-linux.sh"

BUILD_DIR="$ROOT/build/linux-clangcl"
RECONFIGURE=0
CLEAN=0

for arg in "$@"; do
    case "$arg" in
        --reconfigure) RECONFIGURE=1 ;;
        --clean) CLEAN=1; RECONFIGURE=1 ;;
        *) echo "Unknown argument: $arg" >&2; exit 2 ;;
    esac
done

if [[ "$CLEAN" -eq 1 ]]; then
    rm -rf "$BUILD_DIR"
fi

if [[ "$RECONFIGURE" -eq 1 || ! -f "$BUILD_DIR/CMakeCache.txt" ]]; then
    cmake -S "$ROOT" -B "$BUILD_DIR" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_MAKE_PROGRAM=/usr/bin/ninja \
        -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
        -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
        -DVCPKG_TARGET_TRIPLET=x64-windows-clangcl \
        -DVCPKG_HOST_TRIPLET=x64-windows-clangcl \
        -DVCPKG_OVERLAY_TRIPLETS="$CLIBDT_COMMONLIB_SOURCE/examples/linux-cross-compile/custom-triplets" \
        -DVCPKG_OVERLAY_PORTS="$CLIBDT_COMMONLIB_SOURCE/examples/linux-cross-compile/custom-ports" \
        -DVCPKG_CHAINLOAD_TOOLCHAIN_FILE="$CLIBDT_COMMONLIB_SOURCE/cmake/toolchain-linux-clangcl.cmake" \
        -DVCPKG_MANIFEST_DIR="$CLIBDT_COMMONLIB_SOURCE" \
        -DVCPKG_INSTALLED_DIR="$ROOT/.vcpkg-installed" \
        -DVCPKG_MANIFEST_FEATURES= \
        -DXWIN_SYSROOT="$XWIN_SYSROOT" \
        -DENABLE_SKYRIM_SE=ON \
        -DENABLE_SKYRIM_AE=ON \
        -DENABLE_SKYRIM_VR=ON \
        -DBUILD_TESTS=OFF \
        -DCOMMONLIB_ENABLE_IPO=OFF \
        -DSKSE_SUPPORT_PATCH_SAFETY=OFF
fi

cmake --build "$BUILD_DIR" --parallel

DLL="$BUILD_DIR/Dynamic_Physique.dll"
if [[ ! -f "$DLL" ]]; then
    # Some generators place the artifact in a subdirectory.
    DLL="$(find "$BUILD_DIR" -maxdepth 3 -name 'Dynamic_Physique.dll' -print -quit)"
fi

if [[ -z "${DLL:-}" || ! -f "$DLL" ]]; then
    echo "Dynamic_Physique.dll not found" >&2
    exit 1
fi

echo
echo "Artifact: $DLL"
file "$DLL"
ls -lh "$DLL"
