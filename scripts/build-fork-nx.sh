#!/usr/bin/env bash
set -euo pipefail
# The runner checkout is owned by its host user; Docker compiles as root.
# Trust only this checkout and its explicitly selected public submodules.
git config --global --add safe.directory "$PWD"
for path in library/arisa library/libchiaki-core library/lwip library/tomlplusplus library/switch-wireguard; do
    git config --global --add safe.directory "$PWD/$path"
done
source "${DEVKITPRO}/switchvars.sh"
bash scripts/build_lsfg_switch.sh
cmake --preset package-switch -S library/arisa -B build/fork-arisa -DCMAKE_INSTALL_PREFIX="$PWD/build/fork-prefix" -DCMAKE_C_COMPILER_LAUNCHER= -DCMAKE_CXX_COMPILER_LAUNCHER= -DARISA_DEKO3D_SHADER_FLAGS=--min-stall=6
cmake --build build/fork-arisa -j2
cmake --install build/fork-arisa
cmake -G Ninja -S . -B build/fork-nx -DAKIRA_PLATFORM=nx -DAKIRA_ARISA_PREFIX="$PWD/build/fork-prefix" -DAKIRA_LSFG=ON -DVERSION_PRERELEASE=lsfg-ds -DCMAKE_BUILD_TYPE=RelWithDebInfo '-DCMAKE_CXX_FLAGS_RELWITHDEBINFO=-O2 -g1 -DNDEBUG'
cmake --build build/fork-nx --target akira.nro -j2
python3 scripts/verify-fork-nro.py build/fork-nx/akira.nro
(cd build/fork-nx && sha256sum akira.nro > SHA256SUMS)
