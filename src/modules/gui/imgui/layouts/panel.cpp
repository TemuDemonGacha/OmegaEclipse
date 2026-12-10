
#include "panel.hpp"

#include <algorithm>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/base-component.hpp>
#include <modules/gui/imgui/imgui.hpp>
#include <modules/gui/theming/manager.hpp>
#include <modules/i18n/translations.hpp>

namespace eclipse::gui::imgui {

    void PanelLayout::init() {
        m_tabs.clear();

        auto& tabs = Engine::get().getTabs();
        m_tabs.reserve(tabs.size());

        for (auto& tab : tabs) {
            m_tabs.emplace_back(tab.getTitle(), [tab = &tab] {
                for (auto& component : tab->getComponents()) {
                    if (component->getFlags() & ComponentFlags::DisablePanel)
                        continue;

                    ImGuiRenderer::get()->visitComponent(component.get());
                }
            });
        }

        if (m_tabs.empty()) {
            m_selectedTab = 0;
        } else if (m_selectedTab >= m_tabs.size()) {
            m_selectedTab = static_cast<unsigned int>(m_tabs.size() - 1);
        }
    }

    void PanelLayout::recalculateSize() {
        const ImVec2 screenSize = ImGui::GetIO().DisplaySize;

#ifdef GEODE_IS_ANDROID
        const ImVec2 scaledSize(
            std::max(1.f, screenSize.x * 0.82f),
            std::max(1.f, screenSize.y * 0.78f)
        );
#else
        const ImVec2 initialSize(800.f, 600.f);
        const float xRatio = screenSize.x / 1280.f;
        const float yRatio = screenSize.y / 720.f;
        const float ratio = std::min(xRatio, yRatio);

        const ImVec2 scaledSize(
            initialSize.x * ratio,
            initialSize.y * ratio
        );
#endif

        ImGui::SetNextWindowSize(
            scaledSize,
            ImGuiCond_Always
        );

        ImGui::SetNextWindowPos(
            ImVec2(
                screenSize.x * 0.5f - scaledSize.x * 0.5f,
                screenSize.y * 0.5f - scaledSize.y * 0.5f
            ),
            ImGuiCond_Always
        );
    }

    void PanelLayout::draw() {
        if (!Engine::get().isToggled() || m_tabs.empty())
            return;

        auto tm = ThemeManager::get();
        ImGuiStyle* style = &ImGui::GetStyle();

#ifdef GEODE_IS_ANDROID
        const float scale = std::clamp(
            ImGui::GetIO().DisplaySize.x / 1100.f,
            0.75f,
            1.0f
        );
#else
        const float scale = tm->getGlobalScale();
#endif

        style->WindowRounding = 15.f * scale;

        recalculateSize();

        const bool windowVisible = ImGui::Begin(
            "Omega Eclipse",
            nullptr,
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoTitleBar |
            ImGuiWindowFlags_NoMove
        );

        if (windowVisible) {
            ImGui::Columns(2);

#ifdef GEODE_IS_ANDROID
            ImGui::SetColumnOffset(
                1,
                ImGui::GetWindowWidth() * 0.30f
            );
#else
            ImGui::SetColumnOffset(1, 183.f * scale);
#endif

            style->Colors[ImGuiCol_WindowShadow] =
                ImVec4(0.f, 0.f, 0.f, 1.f);

            style->WindowShadowSize = 50.f * scale;

            ImGui::BeginGroup();

#ifdef GEODE_IS_ANDROID
            ImGui::BeginChild(
                "Logo",
                ImVec2(0.f, 55.f * scale)
            );
#else
            ImGui::BeginChild(
                "Logo",
                ImVec2(188.f * scale, 50.f * scale)
            );
#endif

            ImGui::SetCursorPosY(11.f * scale);
            ImGui::TextUnformatted("Omega Eclipse");

            ImGui::EndChild();
            ImGui::EndGroup();

            ImGui::Spacing();

            ImGui::PushStyleColor(
                ImGuiCol_ChildBg,
                ImVec4(0.f, 0.f, 0.f, 0.f)
            );

#ifdef GEODE_IS_ANDROID
            const float tabsHeight = std::max(
                80.f * scale,
                ImGui::GetContentRegionAvail().y - 82.f * scale
            );

            ImGui::BeginChild(
                "tabs",
                ImVec2(0.f, tabsHeight),
                false
            );
#else
            ImGui::BeginChild("tabs");
#endif

            ImGui::PopStyleColor();

            ImGui::PushStyleVar(
                ImGuiStyleVar_FrameRounding,
                10.f * scale
            );

            auto& currentTabs = Engine::get().getTabs();

            for (int i = 0; i < static_cast<int>(currentTabs.size()); ++i) {
                const std::string name =
                    i18n::get_(currentTabs[i].getTitle());

                ImGui::PushStyleVar(
                    ImGuiStyleVar_ButtonTextAlign,
                    ImVec2(0.5f, 0.5f)
                );

                ImGui::PushStyleColor(
                    ImGuiCol_Button,
                    m_selectedTab == static_cast<unsigned int>(i)
                        ? style->Colors[ImGuiCol_Button]
                        : ImVec4(0.f, 0.f, 0.f, 0.f)
                );

                ImGui::PushStyleColor(
                    ImGuiCol_Text,
                    currentTabs[i].isSearchedFor()
                        ? static_cast<ImVec4>(tm->getSearchedColor())
                        : style->Colors[ImGuiCol_Text]
                );

#ifdef GEODE_IS_ANDROID
                const ImVec2 buttonSize(
                    ImGui::GetContentRegionAvail().x,
                    48.f * scale
                );
#else
                const ImVec2 buttonSize(
                    160.f * scale,
                    40.f * scale
                );
#endif

                if (ImGui::Button(name.c_str(), buttonSize)) {
                    m_selectedTab = static_cast<unsigned int>(i);
                }

                ImGui::PopStyleColor(2);
                ImGui::PopStyleVar();
            }

            ImGui::PopStyleVar();
            ImGui::EndChild();

            ImGui::Dummy(ImVec2(0.f, 8.f * scale));

            ImGui::BeginChild(
                "User",
                ImVec2(0.f, 65.f * scale)
            );

            ImGui::TextDisabled("OmegaDev");

            ImGui::EndChild();

            ImGui::NextColumn();

            ImGui::PushStyleColor(
                ImGuiCol_ChildBg,
                ImVec4(0.f, 0.f, 0.f, 0.f)
            );

            ImGui::BeginChild(
                "modules-wrapper",
                ImVec2(
                    ImGui::GetContentRegionAvail().x,
                    ImGui::GetContentRegionAvail().y
                ),
                true
            );

            ImGui::PopStyleColor();

            if (m_selectedTab < m_tabs.size())
                m_tabs[m_selectedTab].draw();

            ImGui::EndChild();
        }

        ImGui::End();
    }

    void PanelLayout::toggle(bool state) {
        (void)state;
    }

}
