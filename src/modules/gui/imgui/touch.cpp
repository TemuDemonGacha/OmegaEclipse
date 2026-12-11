// Touch input bridge for the ImGui menu on mobile.
//
// imgui-cocos only forwards a touch to ImGui when io.WantCaptureMouse is already
// true. A touchscreen has no hover, so the first touch is never captured and the
// menu ignores taps. Here we check ourselves what a touch begins on:
//  - the floating button  -> goes to the game (so it can open/close the menu even
//                            when it is drawn over an ImGui window)
//  - a visible ImGui window -> ImGui owns the touch until it ends
//  - anything else        -> goes to the game untouched
//
// While ImGui owns a touch, dragging works like this:
//  - vertical drag in a scrollable window -> scrolls the window
//  - any other drag                       -> moves the window (from anywhere on it)
// Sliders, text fields and the title bar / scrollbar keep their normal behavior.

#include <Geode/Geode.hpp>
#include <Geode/modify/CCTouchDispatcher.hpp>

#include <cmath>
#include <cfloat>

#include <imgui.h>
#include <imgui_internal.h>
#include <imgui-cocos.hpp>

#include <modules/gui/float-button.hpp>

#ifdef GEODE_IS_MOBILE

using namespace geode::prelude;

namespace {
    bool s_imguiOwnsTouch = false;
    bool s_touchScrolling = false;
    bool s_touchMoving = false;
    ImVec2 s_touchStart{0.f, 0.f};
    ImVec2 s_touchLast{0.f, 0.f};
    ImGuiID s_scrollWindowId = 0; // window that scrolls on a vertical drag (0 = none)
    ImGuiID s_moveWindowId = 0;   // root window that moves on a drag (0 = none)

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
        s_touchMoving = false;
        s_scrollWindowId = 0;
        s_moveWindowId = 0;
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
            resetTouchState();

            // the floating button is drawn above the menu, so it always wins
            auto* button = eclipse::gui::FloatingButton::get();
            bool onButton = button && button->containsTouch(touch->getLocation());

            auto* hit = onButton ? nullptr : findWindowAt(pos);
            if (hit) {
                s_imguiOwnsTouch = true;
                s_touchStart = s_touchLast = pos;

                // window that scrolls if the user drags vertically
                if (auto* scrollable = findScrollableWindow(hit)) {
                    bool onTitleBar = scrollable->TitleBarRect().Contains(pos);
                    bool onScrollbar = scrollable->ScrollbarY &&
                        ImGui::GetWindowScrollbarRect(scrollable, ImGuiAxis_Y).Contains(pos);
                    if (!onTitleBar && !onScrollbar)
                        s_scrollWindowId = scrollable->ID;
                }

                // window that moves if the user drags
                if (auto* root = hit->RootWindow) {
                    if (!(root->Flags & ImGuiWindowFlags_NoMove))
                        s_moveWindowId = root->ID;
                }

                io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
                io.AddMousePosEvent(pos.x, pos.y);
                io.AddMouseButtonEvent(0, true);
                return;
            }
        }

        // not an ImGui touch: let the game handle it
        if (!s_imguiOwnsTouch) {
            // we already decided this touch isn't ImGui's, so make sure imgui-cocos'
            // own hook doesn't capture it because of a stale hover state
            io.WantCaptureMouse = false;
            CCTouchDispatcher::touches(touches, event, type);

            if (type == CCTOUCHENDED || type == CCTOUCHCANCELLED)
                io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
            return;
        }

        io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);

        if (type == CCTOUCHMOVED) {
            // already scrolling: move the content by the finger delta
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

            // decide what this drag is, unless a widget (slider, text field...) is
            // already using it or ImGui is already moving a window
            auto* ctx = ImGui::GetCurrentContext();
            if (!s_touchMoving && ctx && !ctx->MovingWindow &&
                !io.WantTextInput && !ctx->ActiveIdHasBeenEditedBefore) {
                float dx = pos.x - s_touchStart.x;
                float dy = pos.y - s_touchStart.y;
                float threshold = io.DisplaySize.x * 0.012f;

                if (std::sqrt(dx * dx + dy * dy) > threshold) {
                    bool vertical = std::fabs(dy) > std::fabs(dx) * 1.5f;

                    if (vertical && s_scrollWindowId != 0) {
                        // cancel the press so no button/toggle gets clicked, then scroll
                        io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
                        io.AddMouseButtonEvent(0, false);
                        s_touchScrolling = true;
                        s_touchLast = pos;
                        return;
                    }

                    if (s_moveWindowId != 0) {
                        // take over the press and drag the whole window
                        if (auto* root = ImGui::FindWindowByID(s_moveWindowId)) {
                            io.AddMousePosEvent(pos.x, pos.y);
                            ImGui::StartMouseMovingWindow(root);
                            s_touchMoving = true;
                            return;
                        }
                    }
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
