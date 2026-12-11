// Automatically saves the config a moment after it changes, and applies a few
// mobile-only defaults.
//
// The config used to be written only when the menu was closed from the toggle,
// so on mobile (where the game is usually just killed) options were lost.

#include <Geode/Geode.hpp>
#include <Geode/modify/CCScheduler.hpp>

#include <chrono>
#include <functional>
#include <string>

#include <modules/config/config.hpp>

using namespace geode::prelude;

namespace {
    using AutosaveClock = std::chrono::steady_clock;

    AutosaveClock::time_point s_autosaveLastCheck = AutosaveClock::now();
    bool s_autosaveHasSnapshot = false;
    size_t s_autosaveLastHash = 0;
    bool s_autosaveMobileDefaultsDone = false;
}

class $modify(EclipseAutosaveScheduler, CCScheduler) {
    void update(float dt) {
        CCScheduler::update(dt);

        #ifdef GEODE_IS_MOBILE
        // Windows used to snap back to the auto-stacked layout when released, which
        // made them impossible to place by touch. Turn that off once by default;
        // it can still be re-enabled from the Interface tab.
        if (!s_autosaveMobileDefaultsDone) {
            s_autosaveMobileDefaultsDone = true;
            if (!eclipse::config::get<bool>("mobile.defaultsApplied", false)) {
                eclipse::config::set<bool>("menu.stackWindows", false);
                eclipse::config::set<bool>("mobile.defaultsApplied", true);
            }
        }
        #endif

        auto now = AutosaveClock::now();
        if (now - s_autosaveLastCheck < std::chrono::seconds(2)) return;
        s_autosaveLastCheck = now;

        auto hash = std::hash<std::string>{}(eclipse::config::getStorage().dump());

        // first check only records the loaded state
        if (!s_autosaveHasSnapshot) {
            s_autosaveHasSnapshot = true;
            s_autosaveLastHash = hash;
            return;
        }

        if (hash != s_autosaveLastHash) {
            s_autosaveLastHash = hash;
            eclipse::config::save();
        }
    }
};
