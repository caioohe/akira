#include "play/controller_settings.hpp"
#include "settings/settings_store.hpp"
#include <cassert>
static toml::table fixture;
namespace akira::settings {
SettingsStore::SettingsStore(std::filesystem::path) : config(fixture) {}
void SettingsStore::attach(const Section&) {}
void SettingsStore::detach(const Section&) {}
}
int main() {
    using akira::settings::SettingsStore;
    using akira::play::ControllerSettings;
    SettingsStore empty("unused");
    ControllerSettings first(empty);
    assert(!first.switchSystemButtons());
    const auto mapping = first.buttonMapping();
    first.setSwitchSystemButtons(true);
    toml::table saved;
    first.write(saved);
    assert(saved["input"]["switch_system_buttons"].value_or(false));
    fixture = saved;
    SettingsStore store("unused");
    ControllerSettings reloaded(store);
    assert(reloaded.switchSystemButtons());
    assert(reloaded.buttonMapping() == mapping);
    reloaded.setSwitchSystemButtons(false);
    saved.clear();
    reloaded.write(saved);
    fixture = saved;
    SettingsStore disabled("unused");
    ControllerSettings last(disabled);
    assert(!last.switchSystemButtons());
    assert(last.buttonMapping() == mapping);
}
