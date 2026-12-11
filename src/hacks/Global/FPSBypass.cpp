#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/float-toggle.hpp>
#include <modules/hack/hack.hpp>

#if defined(GEODE_IS_DESKTOP) || defined(GEODE_IS_ANDROID)

constexpr float MIN_FPS = 10.f;
constexpr float MAX_FPS = 100000.f;

#ifdef GEODE_IS_WINDOWS
#include <Geode/modify/GameManager.hpp>
#endif

#ifdef GEODE_IS_ANDROID
#include <Geode/modify/CCScheduler.hpp>
#include <chrono>
#endif

namespace eclipse::hacks::Global {

    class $hack(FPSBypass) {
    public:

#if defined(GEODE_IS_WINDOWS)

        static void updateRefreshRate() {
            auto* gm = utils::get<GameManager>();

            bool enabled = config::get<bool>(
                "global.fpsbypass.toggle", false
            );

            float value = config::get<float>(
                "global.fpsbypass", gm->m_customFPSTarget
            );

            float actualFPS = std::clamp(value, MIN_FPS, MAX_FPS);

            gm->setGameVariable(GameVar::UnlockFPS, enabled);
            gm->m_customFPSTarget = actualFPS;

            float frameTime = 1.f / (enabled ? actualFPS : 60.f);
            utils::get<cocos2d::CCDirector>()->setAnimationInterval(frameTime);
        }

#elif defined(GEODE_IS_ANDROID)

        // Android has no SDL mod, so (like on Windows) the frame rate is set
        // straight on the director. The real limit is the screen's refresh rate.
        static void updateRefreshRate() {
            bool enabled = config::get<bool>(
                "global.fpsbypass.toggle", false
            );

            float value = config::get<float>(
                "global.fpsbypass", 60.f
            );

            float actualFPS = std::clamp(value, MIN_FPS, MAX_FPS);

            double frameTime = 1.0 / (enabled ? actualFPS : 60.f);
            utils::get<cocos2d::CCDirector>()->setAnimationInterval(frameTime);
        }

#else

        static void updateRefreshRate() {
            auto sdl = geode::Loader::get()->getInstalledMod("zmx.sdl");

            if (!sdl || !sdl->isLoaded())
                return;

            bool enabled = config::get<bool>(
                "global.fpsbypass.toggle", false
            );

            float value = config::get<float>(
                "global.fpsbypass",
                static_cast<float>(
                    sdl->getSettingValue<int64_t>("framerate-limit")
                )
            );

            int actualFPS = static_cast<int>(
                std::clamp(value, MIN_FPS, MAX_FPS)
            );

            sdl->setSettingValue("uncap-framerate", !enabled);
            sdl->setSettingValue("framerate-limit", actualFPS);
        }

#endif

        void init() override {
#ifdef GEODE_IS_MACOS
            auto sdl = geode::Loader::get()->getInstalledMod("zmx.sdl");

            if (!sdl || !sdl->shouldLoad())
                return;
#endif

            auto tab = gui::MenuTab::find("tab.global");

            tab->addFloatToggle(
                "global.fpsbypass",
                "global.fpsbypass",
                MIN_FPS,
                MAX_FPS,
                "%.2f FPS"
            )
            ->handleKeybinds()
            ->toggleCallback([] {
                if (config::get<bool>("global.fpsbypass.toggle", false)) {
                    config::setTemp("global.vsync", false);

#if defined(GEODE_IS_WINDOWS)
                    utils::get<GameManager>()->setGameVariable(
                        GameVar::VerticalSync, false
                    );

                    utils::get<AppDelegate>()->toggleVerticalSync(false);
#elif !defined(GEODE_IS_ANDROID)
                    auto sdl = geode::Loader::get()->getInstalledMod("zmx.sdl");

                    if (sdl && sdl->isLoaded())
                        sdl->setSettingValue("disable-vsync", true);
#endif
                }

                updateRefreshRate();
            })
            ->valueCallback([](float) {
                updateRefreshRate();
            });
        }

        void lateInit() override {
#if defined(GEODE_IS_WINDOWS)

            auto* gm = utils::get<GameManager>();

            auto enabled = gm->getGameVariable(GameVar::UnlockFPS);
            auto value = gm->m_customFPSTarget;

            if (value == 0)
                value = 60.f;

            config::set("global.fpsbypass", value);
            config::set("global.fpsbypass.toggle", enabled);

#elif defined(GEODE_IS_ANDROID)

            // nothing to read from the game here: the saved config is the source

#else

            auto sdl = geode::Loader::get()->getInstalledMod("zmx.sdl");

            if (!sdl || !sdl->isLoaded())
                return;

            auto enabled = !sdl->getSettingValue<bool>("uncap-framerate");
            auto value = sdl->getSettingValue<int64_t>("framerate-limit");

            config::set("global.fpsbypass", static_cast<float>(value));
            config::set("global.fpsbypass.toggle", enabled);

            geode::listenForSettingChanges<bool>(
                "uncap-framerate",
                [](bool enabled) {
                    config::set("global.fpsbypass.toggle", !enabled);
                },
                sdl
            );

            geode::listenForSettingChanges<int64_t>(
                "framerate-limit",
                [](int64_t value) {
                    config::set("global.fpsbypass", static_cast<float>(value));
                },
                sdl
            );

#endif

            updateRefreshRate();
        }

        [[nodiscard]] const char* getId() const override {
            return "FPSBypass";
        }

        [[nodiscard]] int32_t getPriority() const override {
            return -15;
        }
    };

    REGISTER_HACK(FPSBypass)

#ifdef GEODE_IS_WINDOWS

    class $modify(FPSBypassGMHook, GameManager) {
        void setGameVariable(char const* key, bool value) {
            GameManager::setGameVariable(key, value);

            if (
                strcmp(key, GameVar::UnlockFPS) == 0 &&
                value
            ) {
                if (this->getGameVariable(GameVar::VerticalSync)) {
                    config::setTemp("global.vsync", false);

                    GameManager::setGameVariable(
                        GameVar::VerticalSync, false
                    );

                    geode::queueInMainThread([] {
                        utils::get<AppDelegate>()->toggleVerticalSync(false);
                    });
                }
            }
        }
    };

#endif

#ifdef GEODE_IS_ANDROID

    // The game can reset the animation interval to 60 FPS (for example when the
    // app comes back to the foreground), so re-apply ours about once a second.
    class $modify(FPSBypassAndroidScheduler, cocos2d::CCScheduler) {
        void update(float dt) {
            cocos2d::CCScheduler::update(dt);

            static auto lastApply = std::chrono::steady_clock::now();
            auto now = std::chrono::steady_clock::now();
            if (now - lastApply < std::chrono::seconds(1))
                return;
            lastApply = now;

            if (!config::get<bool>("global.fpsbypass.toggle", false))
                return;

            FPSBypass::updateRefreshRate();
        }
    };

#endif
}

#endif
