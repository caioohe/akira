#pragma once

#include <switch.h>
#include <atomic>

namespace akira::platform::extended {

class SystemButtons {
public:
    SystemButtons() = default;
    ~SystemButtons();
    SystemButtons(const SystemButtons&) = delete;
    SystemButtons& operator=(const SystemButtons&) = delete;

    bool activate(bool home = true, bool capture = true);
    void deactivate();
    bool active() const { return blocked; }
    bool homeHeld();
    bool takeMenuRequest() { return menuRequested.exchange(false); }

private:
    static void onAppletEvent(AppletHookType event, void* context);
    AppletHookCookie hook{};
    bool hidReady = false;
    bool blocked = false;
    bool homeOwned = false;
    bool captureOwned = false;
    bool homeArmed = false;
    std::atomic<bool> menuRequested{false};
};

}
