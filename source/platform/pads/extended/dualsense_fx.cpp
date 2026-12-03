#include "platform/pads/extended/dualsense_fx.hpp"
#include "log/log.hpp"
namespace akira::platform::extended {
unsigned ExternalFullKeyCount() {
    unsigned count=0;
    for(unsigned i=0;i<8;++i) {
        PadState pad{};
        padInitialize(&pad, static_cast<HidNpadIdType>(i)); padUpdate(&pad);
        if(padIsConnected(&pad) && (padGetStyleSet(&pad)&HidNpadStyleTag_NpadFullKey)) ++count;
    }
    return count;
}
bool DualsenseFxClient::open() {
    if(serviceIsActive(&service)) return true;
    Handle port=INVALID_HANDLE;
    const auto name=smEncodeName("mc");
    Result rc=smRegisterService(&port,name,false,1);
    if(R_SUCCEEDED(rc)) { svcCloseHandle(port); smUnregisterService(name); return false; }
    if(rc!=MAKERESULT(21,4) || R_FAILED(smGetService(&service,"mc"))) return false;
    fx::HapticsStatus status{};
    fx::Analog analog{};
    if(R_FAILED(serviceDispatchOut(&service,11,status)) ||
       R_FAILED(serviceDispatchOut(&service,8,analog))) { close(); return false; }
    return true;
}
void DualsenseFxClient::close() {
    // This fork removes effects owned by this session when it closes, including
    // on an app crash. Do not clear another client's global override explicitly.
    serviceClose(&service); haveEffects=false;
}
bool DualsenseFxClient::read(fx::Input& input) {
    input={};
    if(!serviceIsActive(&service)) return false;
    if(R_FAILED(serviceDispatchOut(&service,14,input))) { close(); return false; }
    return input.valid==1;
}
bool DualsenseFxClient::effects(const fx::Effects& value) {
    if(!serviceIsActive(&service)) return false;
    if(haveEffects && std::memcmp(&lastEffects,&value,sizeof(value))==0) return true;
    if(R_FAILED(serviceDispatchIn(&service,6,value))) {
        log::warning("DualSenseFX: output failed; closing effects session");
        close(); return false;
    }
    lastEffects=value; haveEffects=true; return true;
}
bool DualsenseFxClient::connected() {
    DualsenseFxClient client; fx::Input input{};
    return client.open() && client.read(input);
}
}
