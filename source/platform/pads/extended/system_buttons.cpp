#include "platform/pads/extended/system_buttons.hpp"

namespace akira::platform::extended {

SystemButtons::~SystemButtons()
{
    deactivate();
    if (hidReady)
        hidsysExit();
}

bool SystemButtons::activate()
{
    if (blocked)
        return true;
    if (!hidReady)
        hidReady = R_SUCCEEDED(hidsysInitialize());
    if (!hidReady || R_FAILED(hidsysActivateHomeButton()))
        return false;
    if (R_FAILED(appletSetRequiresCaptureButtonShortPressedMessage(true)))
        return false;
    if (R_FAILED(appletBeginBlockingHomeButtonShortAndLongPressed(0)))
    {
        appletSetRequiresCaptureButtonShortPressedMessage(false);
        return false;
    }
    homeArmed = false;
    menuRequested.store(false);
    appletHook(&hook, onAppletEvent, this);
    blocked = true;
    return true;
}

void SystemButtons::deactivate()
{
    if (!blocked)
        return;
    appletUnhook(&hook);
    appletEndBlockingHomeButtonShortAndLongPressed();
    appletSetRequiresCaptureButtonShortPressedMessage(false);
    blocked = false;
    homeArmed = false;
    menuRequested.store(false);
}

bool SystemButtons::homeHeld()
{
    if (!blocked)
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
