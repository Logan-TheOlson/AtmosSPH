#include "ui/Style.h"
#include "ui/Theme.h"
#include <imgui.h>

// Dark navy glass: translucent panels with hairline borders, softly-rounded inputs, teal accents.
// The custom widgets (ui/Widgets.cpp) draw most controls themselves; this styles what remains
// stock ImGui (inputs, combos, popups, scrollbars, selectables, tooltips).
void Style::Apply() {
    ImGuiStyle& style = ImGui::GetStyle();

    style.WindowRounding    = 18.0f;
    style.ChildRounding     = 14.0f;
    style.FrameRounding     = 10.0f;
    style.PopupRounding     = 12.0f;
    style.ScrollbarRounding = 12.0f;
    style.GrabRounding      = 10.0f;
    style.WindowBorderSize  = 1.0f;
    style.ChildBorderSize   = 0.0f;
    style.FrameBorderSize   = 1.0f;
    style.PopupBorderSize   = 1.0f;
    style.WindowPadding     = ImVec2(14.f, 14.f);
    style.FramePadding      = ImVec2(10.f, 6.f);
    style.ItemSpacing       = ImVec2(10.f, 8.f);
    style.ItemInnerSpacing  = ImVec2(8.f, 6.f);
    style.ScrollbarSize     = 8.f;
    style.GrabMinSize       = 10.f;
    style.SeparatorTextBorderSize = 1.f;
    style.ScaleAllSizes(1.2f);

    using namespace Theme;
    const ImVec4 headerBase = WithAlpha(Teal, 0.20f);
    const ImVec4 headerHov  = WithAlpha(Teal, 0.34f);
    const ImVec4 headerAct  = WithAlpha(Teal, 0.50f);

    ImVec4* c = style.Colors;
    c[ImGuiCol_Text]                 = Text;
    c[ImGuiCol_TextDisabled]         = TextDim;
    c[ImGuiCol_WindowBg]             = WithAlpha(Panel, 0.90f);
    c[ImGuiCol_ChildBg]              = ImVec4(0.f, 0.f, 0.f, 0.f);
    c[ImGuiCol_PopupBg]              = WithAlpha(PanelAlt, 0.98f);
    c[ImGuiCol_Border]               = Border;
    c[ImGuiCol_BorderShadow]         = ImVec4(0.f, 0.f, 0.f, 0.f);
    c[ImGuiCol_FrameBg]              = WithAlpha(Field, 0.85f);
    c[ImGuiCol_FrameBgHovered]       = FieldHov;
    c[ImGuiCol_FrameBgActive]        = FieldHov;
    c[ImGuiCol_TitleBg]              = Panel;
    c[ImGuiCol_TitleBgActive]        = Panel;
    c[ImGuiCol_TitleBgCollapsed]     = Panel;
    c[ImGuiCol_MenuBarBg]            = PanelAlt;
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0.f, 0.f, 0.f, 0.f);
    c[ImGuiCol_ScrollbarGrab]        = WithAlpha(Teal, 0.30f);
    c[ImGuiCol_ScrollbarGrabHovered] = WithAlpha(Teal, 0.55f);
    c[ImGuiCol_ScrollbarGrabActive]  = Teal;
    c[ImGuiCol_CheckMark]            = Mint;
    c[ImGuiCol_SliderGrab]           = Teal;
    c[ImGuiCol_SliderGrabActive]     = AccentHov;
    c[ImGuiCol_Button]               = Field;
    c[ImGuiCol_ButtonHovered]        = FieldHov;
    c[ImGuiCol_ButtonActive]         = AccentAct;
    c[ImGuiCol_Header]               = headerBase;
    c[ImGuiCol_HeaderHovered]        = headerHov;
    c[ImGuiCol_HeaderActive]         = headerAct;
    c[ImGuiCol_Separator]            = ImVec4(1.f, 1.f, 1.f, 0.08f);
    c[ImGuiCol_SeparatorHovered]     = Teal;
    c[ImGuiCol_SeparatorActive]      = AccentHov;
    c[ImGuiCol_ResizeGrip]           = ImVec4(0.f, 0.f, 0.f, 0.f);
    c[ImGuiCol_ResizeGripHovered]    = ImVec4(0.f, 0.f, 0.f, 0.f);
    c[ImGuiCol_ResizeGripActive]     = ImVec4(0.f, 0.f, 0.f, 0.f);
    c[ImGuiCol_PlotLines]            = Teal;
    c[ImGuiCol_PlotLinesHovered]     = AccentHov;
    c[ImGuiCol_PlotHistogram]        = Teal;
    c[ImGuiCol_PlotHistogramHovered] = AccentHov;
    c[ImGuiCol_TextSelectedBg]       = WithAlpha(Teal, 0.35f);
    c[ImGuiCol_DragDropTarget]       = Mint;
    c[ImGuiCol_NavCursor]            = Teal;
    c[ImGuiCol_ModalWindowDimBg]     = ImVec4(0.f, 0.f, 0.05f, 0.45f);
}
