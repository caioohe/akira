#pragma once
#include <array>
#include <cstdint>
#include <cstring>
namespace akira::platform::extended::fx {
// Melnikoff07/MissionControl ddd3488: mc commands 6, 8, 11 and 14.
struct Analog { uint8_t left, right, valid, reserved; };
struct Input { uint32_t buttons; uint8_t left, right, valid, reserved; };
struct HapticsStatus {
    uint32_t counters[12];
    uint8_t lastInput[8];
    uint32_t phases[4], voices;
};
struct Effects { std::array<uint8_t,11> right{}, left{}; };
static_assert(sizeof(Analog)==4 && sizeof(Input)==8 && sizeof(HapticsStatus)==76 && sizeof(Effects)==22);
inline Effects PackEffects(uint8_t leftType, const uint8_t* left,
                           uint8_t rightType, const uint8_t* right) {
    Effects out;
    out.left[0]=leftType; out.right[0]=rightType;
    if(left) std::memcpy(out.left.data()+1,left,10);
    if(right) std::memcpy(out.right.data()+1,right,10);
    return out;
}
inline bool Eligible(bool enabled, bool nativeBackend, unsigned externalPads, bool valid) {
    return enabled && !nativeBackend && externalPads==1 && valid;
}
}
