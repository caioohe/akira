#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/tests/present-loop
"${CXX:-c++}" -std=c++23 -pthread -g -fsanitize=address,undefined \
    -I tests/system_buttons/stubs -I include -I tests \
    tests/test_main.cpp tests/test_present_loop.cpp source/play/present_loop.cpp \
    source/play/present_timing.cpp source/play/audio_gain.cpp source/play/volume.cpp \
    source/play/colour_adjustments.cpp source/util/text_format.cpp \
    -o build/tests/present-loop/pacing
ASAN_OPTIONS=detect_leaks=0 build/tests/present-loop/pacing
