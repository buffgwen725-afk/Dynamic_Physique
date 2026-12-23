#!/usr/bin/env bash
# Native tests for the pure logic (no SKSE or Windows required).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

mkdir -p build/tests
c++ -std=c++23 -O2 -Wall -Wextra -I src \
    tests/scoring_test.cpp src/State.cpp \
    -o build/tests/scoring_test

./build/tests/scoring_test
