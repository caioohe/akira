#include "play/menu_hold.hpp"

namespace akira::play {

bool MenuHold::update(bool pressed, Clock::time_point now, std::chrono::milliseconds duration)
{
    if (!pressed) {
        fired = false;
        holding = false;
        return false;
    }
    if (!holding) {
        start = now;
        holding = true;
        return false;
    }
    if (fired || now - start < duration)
        return false;
    fired = true;
    return true;
}

std::chrono::seconds MenuHold::heldFor(Clock::time_point now) const
{
    if (!holding)
        return std::chrono::seconds{0};
    return std::chrono::duration_cast<std::chrono::seconds>(now - start);
}

}
