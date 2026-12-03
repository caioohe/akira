#include "platform/pads/extended/system_buttons.hpp"
#include <mutex>

namespace akira::platform::extended {
namespace { std::recursive_mutex ownership; unsigned captureUsers = 0; unsigned homeUsers = 0; }

SystemButtons::~SystemButtons()
{
    deactivate();
    if (hidReady)
        hidsysExit();
}

bool SystemButtons::activate(bool home, bool capture)
{
    std::lock_guard lock(ownership);
    if (blocked && homeOwned == home && captureOwned == capture) return true;
    deactivate();
    if (!home && !capture) return true;
    if (home && !hidReady)
        hidReady = R_SUCCEEDED(hidsysInitialize());
    if (home && (!hidReady || R_FAILED(hidsysActivateHomeButton())))
        return false;
    if (capture && captureUsers == 0 && R_FAILED(appletSetRequiresCaptureButtonShortPressedMessage(true)))
        return false;
    if (home && homeUsers == 0 && R_FAILED(appletBeginBlockingHomeButtonShortAndLongPressed(0)))
    {
        if (capture && captureUsers == 0) appletSetRequiresCaptureButtonShortPressedMessage(false);
        return false;
    }
    homeArmed = false;
    menuRequested.store(false);
    homeOwned = home;
    captureOwned = capture;
    if (home) ++homeUsers;
    if (capture) ++captureUsers;
    if (capture) appletHook(&hook, onAppletEvent, this);
    blocked = true;
    return true;
}

void SystemButtons::deactivate()
{
    std::lock_guard lock(ownership);
    if (!blocked)
        return;
    if (captureOwned) appletUnhook(&hook);
    if (homeOwned && --homeUsers == 0) appletEndBlockingHomeButtonShortAndLongPressed();
    if (captureOwned && --captureUsers == 0) appletSetRequiresCaptureButtonShortPressedMessage(false);
    blocked = false;
    homeArmed = false;
    menuRequested.store(false);
}

bool SystemButtons::homeHeld()
{
    if (!blocked || !homeOwned)
        return false;
    HidHomeButtonState state{};
    if (hidGetHomeButtonStates(&state, 1) == 0)
        return false;
    const bool held = state.buttons != 0;
    if (!held)
        homeArmed = true;
    return held && homeArmed;
}

void SystemButtons::onAppletEvent(AppletHookType event, void* context)
{
    if (event == AppletHookType_OnCaptureButtonShortPressed)
        static_cast<SystemButtons*>(context)->menuRequested.store(true);
}

}
