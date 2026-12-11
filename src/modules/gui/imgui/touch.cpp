// Touch input bridge for the ImGui menu on mobile.
//
// imgui-cocos only forwards a touch to ImGui when io.WantCaptureMouse is already
// true. A touchscreen has no hover, so the first touch is never captured and the
// menu ignores taps. Here we check ourselves whether the touch begins over a
// visible ImGui window: if so ImGui owns that touch until it ends, otherwise it
// goes to the game untouched (so the game and the floating button keep working).

#include <Geode/Geode.hpp>
#include <Geode/modify/CCTouchDispatcher.hpp>

#include <imgui.h>
#include <imgui_internal.h>
#include <imgui-cocos.hpp>

#ifdef GEODE_IS_MOBILE

using namespace geode::prelude;

namespace {
    bool s_imguiOwnsTouch = false;

    bool isOverImGuiWindow(ImVec2 pos) {
        auto* ctx = ImGui::GetCurrentContext();
        if (!ctx) return false;

        for (int i = ctx->Windows.Size - 1; i >= 0; --i) {
            ImGuiWindow* window = ctx->Windows[i];
            if (!window->WasActive || window->Hidden) continue;
            if (window->Flags & (ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_Tooltip)) continue;
            if (window->Rect().Contains(pos)) return true;
        }
        return false;
    }
}

class $modify(EclipseTouchDispatcher, CCTouchDispatcher) {
    static void onModify(auto& self) {
        // run before imgui-cocos' own touch hook so we can decide first
        (void)self.setHookPriorityPre("cocos2d::CCTouchDispatcher::touches", Priority::Early);
    }

    void touches(CCSet* touches, CCEvent* event, unsigned int type) {
        auto& inst = ImGuiCocos::get();
        if (!touches || !inst.isInitialized() || !inst.isVisible()) {
            s_imguiOwnsTouch = false;
            return CCTouchDispatcher::touches(touches, event, type);
        }

        auto* touch = static_cast<CCTouch*>(touches->anyObject());
        if (!touch) return CCTouchDispatcher::touches(touches, event, type);

        auto& io = ImGui::GetIO();
        auto pos = ImGuiCocos::cocosToFrame(touch->getLocation());

        if (type == CCTOUCHBEGAN) {
            s_imguiOwnsTouch = isOverImGuiWindow(pos);
            if (!s_imguiOwnsTouch)
                return CCTouchDispatcher::touches(touches, event, type);

            io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
            io.AddMousePosEvent(pos.x, pos.y);
            io.AddMouseButtonEvent(0, true);
            return;
        }

        if (!s_imguiOwnsTouch)
            return CCTouchDispatcher::touches(touches, event, type);

        io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
        io.AddMousePosEvent(pos.x, pos.y);

        if (type == CCTOUCHENDED || type == CCTOUCHCANCELLED) {
            io.AddMouseButtonEvent(0, false);
            // move the pointer away so ImGui doesn't keep a stale hover and
            // swallow the next touch meant for the game
            io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
            s_imguiOwnsTouch = false;
        }
    }
};

#endif
