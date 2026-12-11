// Automatically saves the config a moment after it changes.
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
}

class $modify(EclipseAutosaveScheduler, CCScheduler) {
    void update(float dt) {
        CCScheduler::update(dt);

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
