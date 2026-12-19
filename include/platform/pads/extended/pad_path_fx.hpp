#pragma once
#include "platform/pads/extended/pad_path_hos.hpp"
#include "platform/pads/extended/dualsense_fx.hpp"
namespace akira::platform::extended {
class DualsenseFxPath : public HosPadPath {
public:
    explicit DualsenseFxPath(HidNpadIdType npad, const play::ControllerSettings& controllers, platform::PadRumble& rumble);
    ~DualsenseFxPath() override;
    PadPathKind kind() const override { return PadPathKind::McGeneric; }
    const char* label() const override { return "DualSense (DualsenseFX)"; }
    bool switchNative() const override { return false; }
    uint16_t vendorId() const override { return 0x054c; }
    uint16_t productId() const override { return 0x0ce6; }
    PadCapabilities capabilities() const override;
    bool poll() override;
    void readTriggers(libchiaking::controllers::ControllerState& state) override;
    void readButtons(libchiaking::controllers::ControllerState& state) override;
    bool menuHeld(input::MenuShortcut shortcut=input::MenuShortcut::Default) const override;
    void sendTriggerEffects(const TriggerEffect& left, const TriggerEffect& right) override;
    void sendEffectIntensity(uint8_t vibration, uint8_t trigger) override;
    void setFeedbackPaused(bool paused) override;
private:
    bool allowed() const;
    DualsenseFxClient client;
    fx::Input input{};
    bool valid=false, attempted=false;
    bool effectsPending=false, triggersOff=false;
    bool userDisabled=false;
    fx::Effects requestedEffects{};
    uint64_t nextEffectsMs=0;
    bool feedbackPaused=false;
    bool homeBlocked=false;
};
}
