#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
source_dir="$PWD/build/lsfg-source"
revision=ebee4ceefe0bdadb0c564986098f29a58dc4baf6
if [[ ! -d "$source_dir/.git" ]]; then git init -q "$source_dir"; fi
if [[ "$(git -C "$source_dir" rev-parse --verify HEAD 2>/dev/null)" != "$revision" ]]; then
    git -C "$source_dir" fetch -q --depth 1 https://github.com/NaGaa95/DrasticDS_nx.git "$revision"
    git -C "$source_dir" checkout -q --detach FETCH_HEAD
fi
base="$source_dir/third_party/lsfg-deko3d"
mkdir -p build/tests/lsfg
c++ -std=c++23 -g -O1 -fsanitize=address,undefined -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -I"$base/include" -Isource/platform/video/deko3d/lsfg tests/lsfg/prepared_bindings.cpp \
    "$base/src/image_graph.cpp" "$base/src/schedule.cpp" "$base/src/binding.cpp" "$base/src/layout.cpp" \
    "$base/src/shader_set.cpp" -o build/tests/lsfg/bindings
ASAN_OPTIONS=detect_leaks=0 build/tests/lsfg/bindings
c++ -std=c++23 -pthread -g -O1 -fsanitize=address,undefined \
    -Isource/platform/video/deko3d/lsfg tests/lsfg/preparation.cpp -o build/tests/lsfg/preparation
ASAN_OPTIONS=detect_leaks=0 build/tests/lsfg/preparation
