#include "ui/AppStyle.hpp"

#include "imgui.h"

namespace kasircore::ui {

void applyTheme() {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();

    // Proporsi & sudut membulat agar terasa seperti aplikasi kasir modern
    style.WindowPadding = ImVec2(14.0f, 14.0f);
    style.FramePadding = ImVec2(10.0f, 7.0f);
    style.CellPadding = ImVec2(8.0f, 7.0f);
    style.ItemSpacing = ImVec2(10.0f, 9.0f);
    style.ScrollbarSize = 14.0f;

    style.WindowRounding = 0.0f;
    style.ChildRounding = 6.0f;
    style.FrameRounding = 5.0f;
    style.PopupRounding = 6.0f;
    style.TabRounding = 5.0f;
    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg]          = ImVec4(0.09f, 0.11f, 0.14f, 1.00f);
    colors[ImGuiCol_ChildBg]           = ImVec4(0.12f, 0.14f, 0.18f, 1.00f);
    colors[ImGuiCol_PopupBg]           = ImVec4(0.13f, 0.16f, 0.20f, 1.00f);
    colors[ImGuiCol_Border]            = ImVec4(0.24f, 0.29f, 0.36f, 0.80f);

    colors[ImGuiCol_FrameBg]           = ImVec4(0.16f, 0.19f, 0.24f, 1.00f);
    colors[ImGuiCol_FrameBgHovered]    = ImVec4(0.21f, 0.25f, 0.32f, 1.00f);
    colors[ImGuiCol_FrameBgActive]     = ImVec4(0.24f, 0.30f, 0.38f, 1.00f);

    colors[ImGuiCol_Button]            = ImVec4(0.20f, 0.44f, 0.72f, 1.00f);
    colors[ImGuiCol_ButtonHovered]     = ImVec4(0.26f, 0.52f, 0.82f, 1.00f);
    colors[ImGuiCol_ButtonActive]      = ImVec4(0.16f, 0.37f, 0.62f, 1.00f);

    colors[ImGuiCol_Header]            = ImVec4(0.20f, 0.44f, 0.72f, 0.45f);
    colors[ImGuiCol_HeaderHovered]     = ImVec4(0.20f, 0.44f, 0.72f, 0.70f);
    colors[ImGuiCol_HeaderActive]      = ImVec4(0.20f, 0.44f, 0.72f, 0.90f);

    colors[ImGuiCol_Tab]               = ImVec4(0.14f, 0.17f, 0.22f, 1.00f);
    colors[ImGuiCol_TabHovered]        = ImVec4(0.24f, 0.50f, 0.80f, 0.85f);
    colors[ImGuiCol_TabSelected]       = ImVec4(0.20f, 0.44f, 0.72f, 1.00f);
    colors[ImGuiCol_TabDimmed]         = ImVec4(0.12f, 0.14f, 0.18f, 1.00f);
    colors[ImGuiCol_TabDimmedSelected] = ImVec4(0.17f, 0.34f, 0.55f, 1.00f);

    colors[ImGuiCol_TableHeaderBg]     = ImVec4(0.16f, 0.20f, 0.26f, 1.00f);
    colors[ImGuiCol_TableRowBg]        = ImVec4(0.12f, 0.14f, 0.18f, 0.00f);
    colors[ImGuiCol_TableRowBgAlt]     = ImVec4(1.00f, 1.00f, 1.00f, 0.03f);

    colors[ImGuiCol_Separator]         = ImVec4(0.24f, 0.29f, 0.36f, 1.00f);
    colors[ImGuiCol_Text]              = ImVec4(0.92f, 0.94f, 0.97f, 1.00f);
    colors[ImGuiCol_TextDisabled]      = ImVec4(0.55f, 0.60f, 0.67f, 1.00f);
}

} // namespace kasircore::ui