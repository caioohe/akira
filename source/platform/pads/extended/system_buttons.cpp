#include "platform/pads/extended/system_buttons.hpp"
#include <mutex>
#include <thread>
#include "log/log.hpp"

namespace akira::platform::extended {
namespace {
std::recursive_mutex ownership;
unsigned captureUsers = 0, homeUsers = 0;
Event homeEvent{};
std::jthread homeReader;
std::atomic<bool> homeDown{false}, homePulse{false};
// Like Moonlight-Switch, observe the shared edge event before AM clears it.
// The event represents transitions, not a readable HOME bit in Npad state.
bool startHomeReader()
{
    const Result rc = hidsysAcquireHomeButtonEventHandle(&homeEvent, false);
    if (R_FAILED(rc)) {
        log::warning("HOME: acquire edge event failed: {}", rc);
        return false;
    }
    eventClear(&homeEvent);
    homeDown.store(false);
    homePulse.store(false);
    std::atomic<Result> startup{UINT32_MAX};
    homeReader = std::jthread([&startup](std::stop_token stop) {
        const Result priority = svcSetThreadPriority(CUR_THREAD_HANDLE, 0x20);
        startup.store(priority);
        if (R_FAILED(priority)) { log::warning("HOME: reader priority failed: {}", priority); return; }
        while (!stop.stop_requested()) {
            const Result rc = eventWait(&homeEvent, 50'000'000);
            if (rc == KERNELRESULT(TimedOut)) continue;
            if (R_FAILED(rc)) { log::warning("HOME: event wait failed: {}", rc); break; }
            eventClear(&homeEvent);
            const bool pressed = !homeDown.load();
            homeDown.store(pressed);
            if (pressed) homePulse.store(true);
            log::info("HOME: physical edge pressed={}", pressed);
        }
        homeDown.store(false);
    });
    while (startup.load() == UINT32_MAX) std::this_thread::yield();
    if (R_FAILED(startup.load())) {
        homeReader.join();
        eventClose(&homeEvent);
        return false;
    }
    return true;
}
void stopHomeReader()
{
    homeReader.request_stop();
    if (homeReader.joinable()) homeReader.join();
    eventClose(&homeEvent);
    homeDown.store(false);
    homePulse.store(false);
}
}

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
    if (home && (!hidReady || (homeUsers == 0 && !startHomeReader())))
        return false;
    if (capture && captureUsers == 0 && R_FAILED(appletSetRequiresCaptureButtonShortPressedMessage(true))) {
        if (home && homeUsers == 0) stopHomeReader();
        return false;
    }
    if (home && homeUsers == 0 && R_FAILED(appletBeginBlockingHomeButtonShortAndLongPressed(0)))
    {
        if (home && homeUsers == 0) stopHomeReader();
        if (capture && captureUsers == 0) appletSetRequiresCaptureButtonShortPressedMessage(false);
        return false;
    }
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
    if (homeOwned && --homeUsers == 0) {
        stopHomeReader();
        appletEndBlockingHomeButtonShortAndLongPressed();
    }
    if (captureOwned && --captureUsers == 0) appletSetRequiresCaptureButtonShortPressedMessage(false);
    blocked = false;
    menuRequested.store(false);
}

bool SystemButtons::homeHeld()
{
    if (!blocked || !homeOwned)
        return false;
    const bool pulse = homePulse.exchange(false);
    return homeDown.load() || pulse;
}

void SystemButtons::onAppletEvent(AppletHookType event, void* context)
{
    if (event == AppletHookType_OnCaptureButtonShortPressed)
        static_cast<SystemButtons*>(context)->menuRequested.store(true);
}

}
