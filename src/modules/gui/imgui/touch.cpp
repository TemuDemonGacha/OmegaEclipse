// Touch input bridge for the ImGui menu on mobile.
//
// imgui-cocos only forwards a touch to ImGui when io.WantCaptureMouse is already
// true. A touchscreen has no hover, so the first touch is never captured and the
// menu ignores taps. Here we check ourselves whether the touch begins over a
// visible ImGui window: if so ImGui owns that touch until it ends, otherwise it
// goes to the game untouched (so the game and the floating button keep working).
//
// While ImGui owns a touch, a vertical drag that doesn't start on a title bar or
// scrollbar scrolls the window under the finger (touch scrolling).

#include <Geode/Geode.hpp>
#include <Geode/modify/CCTouchDispatcher.hpp>

#include <cmath>
#include <cfloat>

#include <imgui.h>
#include <imgui_internal.h>
#include <imgui-cocos.hpp>

#ifdef GEODE_IS_MOBILE

using namespace geode::prelude;

namespace {
    bool s_imguiOwnsTouch = false;
    bool s_touchScrolling = false;
    ImVec2 s_touchStart{0.f, 0.f};
    ImVec2 s_touchLast{0.f, 0.f};
    ImGuiID s_scrollWindowId = 0;

    ImGuiWindow* findWindowAt(ImVec2 pos) {
        auto* ctx = ImGui::GetCurrentContext();
        if (!ctx) return nullptr;

        for (int i = ctx->Windows.Size - 1; i >= 0; --i) {
            ImGuiWindow* window = ctx->Windows[i];
            if (!window->WasActive || window->Hidden) continue;
            if (window->Flags & (ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_Tooltip)) continue;
            if (window->Rect().Contains(pos)) return window;
        }
        return nullptr;
    }

    ImGuiWindow* findScrollableWindow(ImGuiWindow* window) {
        for (; window; window = window->ParentWindow) {
            if (window->ScrollMax.y > 0.f && !(window->Flags & ImGuiWindowFlags_NoScrollWithMouse))
                return window;
        }
        return nullptr;
    }

    void resetTouchState() {
        s_imguiOwnsTouch = false;
        s_touchScrolling = false;
        s_scrollWindowId = 0;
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
            resetTouchState();
            return CCTouchDispatcher::touches(touches, event, type);
        }

        auto* touch = static_cast<CCTouch*>(touches->anyObject());
        if (!touch) return CCTouchDispatcher::touches(touches, event, type);

        auto& io = ImGui::GetIO();
        auto pos = ImGuiCocos::cocosToFrame(touch->getLocation());

        if (type == CCTOUCHBEGAN) {
            auto* hit = findWindowAt(pos);
            s_imguiOwnsTouch = hit != nullptr;
            s_touchScrolling = false;
            s_scrollWindowId = 0;

            if (!s_imguiOwnsTouch)
                return CCTouchDispatcher::touches(touches, event, type);

            // pick the window that should scroll if the user drags
            if (auto* scrollable = findScrollableWindow(hit)) {
                bool onTitleBar = scrollable->TitleBarRect().Contains(pos);
                bool onScrollbar = scrollable->ScrollbarY &&
                    ImGui::GetWindowScrollbarRect(scrollable, ImGuiAxis_Y).Contains(pos);
                if (!onTitleBar && !onScrollbar)
                    s_scrollWindowId = scrollable->ID;
            }

            s_touchStart = s_touchLast = pos;

            io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
            io.AddMousePosEvent(pos.x, pos.y);
            io.AddMouseButtonEvent(0, true);
            return;
        }

        if (!s_imguiOwnsTouch)
            return CCTouchDispatcher::touches(touches, event, type);

        io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);

        if (type == CCTOUCHMOVED) {
            // already scrolling: move the window by the finger delta
            if (s_touchScrolling) {
                float dy = pos.y - s_touchLast.y;
                s_touchLast = pos;
                if (auto* window = ImGui::FindWindowByID(s_scrollWindowId)) {
                    float base = window->ScrollTarget.y != FLT_MAX
                        ? window->ScrollTarget.y : window->Scroll.y;
                    ImGui::SetScrollY(window, base - dy);
                }
                return;
            }

            // decide whether this drag is a scroll gesture
            auto* ctx = ImGui::GetCurrentContext();
            if (s_scrollWindowId != 0 && ctx && !ctx->MovingWindow && !io.WantTextInput) {
                float dx = pos.x - s_touchStart.x;
                float dy = pos.y - s_touchStart.y;
                float threshold = io.DisplaySize.x * 0.012f;
                if (std::fabs(dy) > threshold && std::fabs(dy) > std::fabs(dx) * 1.5f) {
                    // cancel the press so no button/toggle gets clicked, then scroll
                    io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
                    io.AddMouseButtonEvent(0, false);
                    s_touchScrolling = true;
                    s_touchLast = pos;
                    return;
                }
            }

            io.AddMousePosEvent(pos.x, pos.y);
            return;
        }

        if (type == CCTOUCHENDED || type == CCTOUCHCANCELLED) {
            if (!s_touchScrolling) {
                io.AddMousePosEvent(pos.x, pos.y);
                io.AddMouseButtonEvent(0, false);
            }
            // move the pointer away so ImGui doesn't keep a stale hover and
            // swallow the next touch meant for the game
            io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
            resetTouchState();
        }
    }
};

#endif
