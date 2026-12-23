#!/usr/bin/env bash
# Reproducible environment for building the plugin on Linux with clang-cl + xwin.
# Usage: source scripts/env-linux.sh

set -a

export CLIBDT_PROJECT_NAME="${CLIBDT_PROJECT_NAME:-Dynamic_Physique}"
export CLIBDT_PROJECT_VERSION="${CLIBDT_PROJECT_VERSION:-1.1.2}"
export CLIBDT_PROJECT_AUTHOR="${CLIBDT_PROJECT_AUTHOR:-BuffGwen}"
export CLIBDT_PROJECT_DESCRIPTION="${CLIBDT_PROJECT_DESCRIPTION:-dynamically changes the player physique based on eating and training habits}"

export CLIBDT_COMMONLIB_SOURCE="${CLIBDT_COMMONLIB_SOURCE:-/home/christian/dev/libraries/commonlib/ea5d53a6422ac604d8dbfaf245c09775ea8a9445/source}"
export CLIBDT_CLIBUTIL_SOURCE="${CLIBDT_CLIBUTIL_SOURCE:-/home/christian/dev/libraries/clibutil/5f845f38089c7ee92f01c000de420570b8cfee0c/source}"
export CLIBDT_XBYAK_SOURCE="${CLIBDT_XBYAK_SOURCE:-/home/christian/dev/libraries/xbyak/bfb01d1187b8d721fa32e9617f04f8b40dcc2ed3/source}"

export VCPKG_ROOT="${VCPKG_ROOT:-$HOME/.local/share/vcpkg}"
export XWIN_SYSROOT="${XWIN_SYSROOT:-$HOME/xwin-out}"
export LLVM_MINGW_BIN="${LLVM_MINGW_BIN:-/home/christian/dev/tools/llvm-mingw/bin}"
export ZIP_ROOT="${ZIP_ROOT:-/home/christian/dev/tools/zip-root}"

export PATH="$LLVM_MINGW_BIN:$VCPKG_ROOT:$ZIP_ROOT/usr/bin:$PATH"

set +a
