#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/tests/system-buttons
"${CXX:-c++}" -std=c++23 -g -fsanitize=address,undefined \
    -I tests/system_buttons/stubs -I include \
    tests/system_buttons/test_buttons.cpp source/platform/pads/extended/system_buttons.cpp \
    -o build/tests/system-buttons/test_buttons
ASAN_OPTIONS=detect_leaks=0 build/tests/system-buttons/test_buttons
