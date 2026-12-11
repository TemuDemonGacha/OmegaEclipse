#pragma once

#include <imgui.h>

// Hand-off between the touch bridge (touch.cpp) and Window::draw().
//
// On PC a window is moved by ImGui itself: Window::draw() notices the mouse
// dragging over it and copies ImGui's window position back into its own state.
// That depends on ImGui's mouse position, which is unreliable with touches (the
// pointer is also updated by imgui-cocos every frame), so the window jumped
// around. On touch the bridge instead asks for an absolute position and
// Window::draw() applies it directly.
namespace eclipse::gui::imgui::touchdrag {

    struct Request {
        ImGuiID windowId = 0;
        ImVec2 target{0.f, 0.f};
        bool pending = false;
    };

    inline Request& request() {
        static Request r;
        return r;
    }

    /// Ask the window with this ImGui ID to move to `target` (screen pixels).
    inline void set(ImGuiID windowId, ImVec2 target) {
        auto& r = request();
        r.windowId = windowId;
        r.target = target;
        r.pending = true;
    }

    /// Called by the window itself; returns true (and the target) if it has to move.
    inline bool consume(ImGuiID windowId, ImVec2& target) {
        auto& r = request();
        if (!r.pending || r.windowId != windowId) return false;
        target = r.target;
        r.pending = false;
        return true;
    }
}
