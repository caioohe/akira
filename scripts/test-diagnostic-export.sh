#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/tests/diagnostic
c++ -std=c++23 -pthread -fsanitize=address,undefined -Iinclude tests/diagnostic/export.cpp -o build/tests/diagnostic/export
ASAN_OPTIONS=detect_leaks=0 build/tests/diagnostic/export
