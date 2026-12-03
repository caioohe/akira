#pragma once
#include <switch.h>
#include "platform/pads/extended/dualsense_fx_protocol.hpp"
namespace akira::platform::extended {
// No audio/haptic synthesis commands: rumble stays on the HOS fallback.
class DualsenseFxClient {
public:
    ~DualsenseFxClient() { close(); }
    DualsenseFxClient() = default;
    DualsenseFxClient(const DualsenseFxClient&) = delete;
    DualsenseFxClient& operator=(const DualsenseFxClient&) = delete;
    bool open();
    void close();
    bool read(fx::Input& input);
    bool effects(const fx::Effects& effects);
    static bool connected();
private:
    Service service{};
    bool haveEffects=false;
    fx::Effects lastEffects{};
};
unsigned ExternalFullKeyCount();
}
