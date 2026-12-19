#include "platform/pads/extended/pad_path_fx.hpp"
#include "play/controller_settings.hpp"
#include "platform/pads/extended/extended_input_manager.hpp"
namespace akira::platform::extended {
DualsenseFxPath::DualsenseFxPath(HidNpadIdType npad, const play::ControllerSettings& controllers, platform::PadRumble& rumble) : HosPadPath(npad,HidNpadStyleTag_NpadFullKey, controllers, rumble) {
    homeBlocked=!controllers.switchSystemButtons() && R_SUCCEEDED(appletBeginBlockingHomeButton(0));
}
DualsenseFxPath::~DualsenseFxPath() {
    client.close();
    if(homeBlocked) appletEndBlockingHomeButton();
}
PadCapabilities DualsenseFxPath::capabilities() const {
    PadCapabilities caps; caps.gyro=true; caps.rumble=true; caps.analog_triggers=true; return caps;
}
bool DualsenseFxPath::allowed() const {
    return fx::Eligible(m_controllers.dualsenseFx(),false,ExternalFullKeyCount(),true);
}
bool DualsenseFxPath::poll() {
    const bool connected=HosPadPath::poll();
    valid=false; input={};
    if(!connected || feedbackPaused || !allowed()) { client.close(); attempted=false; return connected; }
    if(!attempted) { attempted=true; client.open(); }
    valid=client.read(input);
    if(!valid) client.close();
    const uint64_t now=armTicksToNs(armGetSystemTick())/1000000;
    const bool disabled = !m_controllers.fxTriggers();
    if (disabled != userDisabled) { userDisabled = disabled; effectsPending = true; }
    if(valid && effectsPending && now>=nextEffectsMs) {
        fx::Effects value=requestedEffects;
        if(triggersOff || disabled) { value={}; value.left[0]=value.right[0]=0x05; }
        if(!client.effects(value)) valid=false;
        effectsPending=false;
        nextEffectsMs=now+33;
    }
    return connected;
}
void DualsenseFxPath::readTriggers(libchiaking::controllers::ControllerState& state) {
    // Leave HOS digital triggers intact if the optional IPC service is lost.
    if(valid) { state.l2=input.left; state.r2=input.right; }
}
void DualsenseFxPath::readButtons(libchiaking::controllers::ControllerState& state) {
    // mc uses SwitchButton bits, not libnx HidNpadButton bits (Home is bit 12).
    const auto ps=static_cast<uint32_t>(libchiaking::controllers::ControllerButton::ps);
    if(valid && (input.buttons&(1u<<12)) && m_controllers.isButtonEnabled(ps))
        state.buttons|=ps;
}
bool DualsenseFxPath::menuHeld(input::MenuShortcut shortcut) const {
    if(shortcut==input::MenuShortcut::Default) shortcut=input::MenuShortcut::Plus;
    return HosPadPath::menuHeld(shortcut);
}
void DualsenseFxPath::sendTriggerEffects(const TriggerEffect& left,const TriggerEffect& right) {
    // PS5 feedback callbacks only queue the newest state. They never wait on
    // Bluetooth IPC and bursts do not accumulate into a delayed effects queue.
    requestedEffects=fx::PackEffects(left.type,left.params,right.type,right.params);
    effectsPending=true;
}
void DualsenseFxPath::sendEffectIntensity(uint8_t, uint8_t trigger) {
    const bool off=trigger==0;
    if(off!=triggersOff) { triggersOff=off; effectsPending=true; }
}
void DualsenseFxPath::setFeedbackPaused(bool paused) {
    if (paused && homeBlocked) { appletEndBlockingHomeButton(); homeBlocked=false; }
    else if (!paused && !homeBlocked && !m_controllers.switchSystemButtons())
        homeBlocked=R_SUCCEEDED(appletBeginBlockingHomeButton(0));
    feedbackPaused=paused;
    if(paused) { client.close(); valid=false; attempted=false; }
    else { effectsPending=true; nextEffectsMs=0; }
}
}
