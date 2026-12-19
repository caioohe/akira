#include "play/controller_settings.hpp"
#include "play/button_board.hpp"
#include "play/combo_capture.hpp"
#include "play/remap_target.hpp"
#include "play/switch_button.hpp"
#include "settings/settings_store.hpp"
#include <cassert>
static toml::table fixture;
namespace akira::settings {
SettingsStore::SettingsStore(std::filesystem::path) : config(fixture) {}
void SettingsStore::attach(const Section&) {}
void SettingsStore::detach(const Section&) {}
}
int main() {
    using namespace akira::play;
    using akira::settings::SettingsStore;
    SettingsStore empty("unused");
    ControllerSettings first(empty);
    assert(first.fxTriggers() && !first.dualsenseFx());
    first.setDualsenseFx(true);
    first.setFxTriggers(false);
    ButtonBoard editor(first);
    assert(editor.mapping(remapKey(RemapTarget::Ps)) == std::vector<uint64_t>{bits(SwitchButton::Home)});
    assert(editor.mapping(remapKey(RemapTarget::Share)) == std::vector<uint64_t>{bits(SwitchButton::Minus)});
    assert(editor.mapping(remapKey(RemapTarget::Menu)) == std::vector<uint64_t>{bits(SwitchButton::Capture)});
    editor.assign(remapKey(RemapTarget::Ps), {bits(SwitchButton::ZL)});
    editor.assign(remapKey(RemapTarget::Share), {bits(SwitchButton::Capture)});
    editor.assign(remapKey(RemapTarget::Menu), {bits(SwitchButton::StickL),bits(SwitchButton::StickR)});
    assert(!first.switchSystemButtons());
    assert(first.usesSystemButton(bits(SwitchButton::Capture)));
    toml::table saved;
    first.write(saved);
    assert(!saved["input"]["switch_system_buttons"]);
    fixture=saved;
    SettingsStore stored("unused");
    ControllerSettings loaded(stored);
    assert(loaded.dualsenseFx() && !loaded.fxTriggers());
    assert(loaded.buttonMapping()==first.buttonMapping());
    ButtonBoard edited(loaded);
    edited.resetAll();
    assert(edited.isDefault(remapKey(RemapTarget::Menu)));
    assert(loaded.switchSystemButtons());
    fixture=toml::table{{"input",toml::table{{"switch_system_buttons",true}}}};
    SettingsStore legacy("unused");
    ControllerSettings migrated(legacy);
    assert(migrated.buttonMapping()==ControllerSettings::defaultButtonMapping());
    fixture=toml::table{{"input",toml::table{{"menu_shortcut","sticks"}}}};
    SettingsStore oldMenu("unused");
    ControllerSettings old(oldMenu);
    assert(old.buttonMapping().at(remapKey(RemapTarget::Menu)) ==
        (std::vector<uint64_t>{bits(SwitchButton::StickL),bits(SwitchButton::StickR)}));
    ComboCapture capture;
    capture.feed(0);
    capture.feed(bits(SwitchButton::Home));
    capture.feed(0);
    std::optional<std::vector<uint64_t>> result;
    for (int i=0;i<ComboCapture::graceFrames;++i)
        if(auto value=capture.feed(0)) result=value;
    assert(result && *result==std::vector<uint64_t>{bits(SwitchButton::Home)});
}
