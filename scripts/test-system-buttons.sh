#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/tests/system-buttons
"${CXX:-c++}" -std=c++23 -pthread -g -fsanitize=address,undefined \
    -I tests/system_buttons/stubs -I include \
    tests/system_buttons/test_buttons.cpp source/platform/pads/extended/system_buttons.cpp \
    -o build/tests/system-buttons/test_buttons
ASAN_OPTIONS=detect_leaks=0 build/tests/system-buttons/test_buttons
"${CXX:-c++}" -std=c++23 -pthread -g -DTOML_EXCEPTIONS=0 -fsanitize=address,undefined \
    -I tests/system_buttons/stubs -I include -I library/tomlplusplus/include \
    -I library/libchiaki-core/include \
    tests/system_buttons/test_settings.cpp source/play/controller_settings.cpp source/play/button_board.cpp source/play/combo_capture.cpp \
    -o build/tests/system-buttons/test_settings
ASAN_OPTIONS=detect_leaks=0 build/tests/system-buttons/test_settings
