#pragma once
#include <array>
#include <chrono>
#include <cstdint>
#include <string_view>
namespace akira::input {
enum class MenuShortcut { Default, Minus, Plus, Sticks, Shoulders, Triggers, PlusMinus, Count };
inline constexpr std::array<std::string_view, 7> MenuShortcutNames{
    "default", "minus", "plus", "sticks", "shoulders", "triggers", "plus_minus"};
inline MenuShortcut ParseMenuShortcut(std::string_view name) {
    for (std::size_t i=0; i<MenuShortcutNames.size(); ++i)
        if (MenuShortcutNames[i]==name) return static_cast<MenuShortcut>(i);
    return MenuShortcut::Default;
}
inline std::string_view MenuShortcutName(MenuShortcut key) {
    auto i=static_cast<std::size_t>(key);
    return MenuShortcutNames[i<MenuShortcutNames.size()?i:0];
}
inline int NormalizeMenuHoldMs(int64_t ms) {
    return ms==500 || ms==1000 || ms==2000 ? static_cast<int>(ms) : 3000;
}
struct MenuButtons { bool minus=false, plus=false, l3=false, r3=false, l=false, r=false, zl=false, zr=false; };
inline bool MenuShortcutHeld(MenuShortcut key, bool legacy, MenuButtons b) {
    switch(key) {
        case MenuShortcut::Minus: return b.minus;
        case MenuShortcut::Plus: return b.plus;
        case MenuShortcut::Sticks: return b.l3&&b.r3;
        case MenuShortcut::Shoulders: return b.l&&b.r;
        case MenuShortcut::Triggers: return b.zl&&b.zr;
        case MenuShortcut::PlusMinus: return b.plus&&b.minus;
        default: return legacy;
    }
}
class MenuHoldTrigger {
public:
    using Clock=std::chrono::steady_clock;
    bool update(bool held, Clock::time_point now, int ms) {
        if(!held) { holding=fired=false; return false; }
        if(!holding) { start=now; holding=true; }
        if(fired || now-start<std::chrono::milliseconds(NormalizeMenuHoldMs(ms))) return false;
        fired=true; return true;
    }
private:
    Clock::time_point start{};
    bool holding=false, fired=false;
};
}
