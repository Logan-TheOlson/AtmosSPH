#include "ui/Workspace.h"
#include "ui/Theme.h"
#include <algorithm>

namespace {
    bool leftOpen  = true;
    bool rightOpen = true;
    bool panelDrawn = false; // BeginPanel returned true, so EndPanel must call End()
    bool hudDrawn   = false;
    float leftMinContent = 0.f;

    // Everything scales with the font size so the layout follows the UI scale.
    float Unit()   { return ImGui::GetFontSize(); }
    float Margin() { return Unit() * 0.75f; }
    float Gap()    { return Unit() * 0.6f; }
    float BarHeight() { return ImGui::GetFrameHeight() + Unit() * 0.9f; }

    float PanelWidth(Workspace::Side side) {
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        float want = Unit() * (side == Workspace::Side::Left ? 17.f : 16.f);
        if (side == Workspace::Side::Left && leftMinContent > 0.f) {
            // window padding + card padding/border on both sides
            const float chrome = Unit() * 1.6f + ImGui::GetStyle().WindowPadding.x * 2.f + 4.f;
            want = std::max(want, leftMinContent + chrome);
        }
        return std::min(want, std::max(vp->WorkSize.x * 0.45f, Unit() * 12.f));
    }

    float PanelTop() { return ImGui::GetMainViewport()->WorkPos.y + Margin() + BarHeight() + Gap(); }
}

bool Workspace::IsOpen(Side side) { return side == Side::Left ? leftOpen : rightOpen; }
void Workspace::SetLeftMinContentWidth(float w) { leftMinContent = w; }
void Workspace::SetOpen(Side side, bool open) { (side == Side::Left ? leftOpen : rightOpen) = open; }

Workspace::Frame Workspace::ComputeFrame() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float m = Margin(), gap = Gap();
    Frame f;
    f.centerMin.x = vp->WorkPos.x + (leftOpen ? m + PanelWidth(Side::Left) + gap : m);
    f.centerMax.x = vp->WorkPos.x + vp->WorkSize.x - (rightOpen ? m + PanelWidth(Side::Right) + gap : m);
    f.centerMin.y = PanelTop();
    f.centerMax.y = vp->WorkPos.y + vp->WorkSize.y - m;
    // Never collapse to nothing in a tiny window.
    f.centerMax.x = std::max(f.centerMax.x, f.centerMin.x + 40.f);
    f.centerMax.y = std::max(f.centerMax.y, f.centerMin.y + 40.f);
    return f;
}

bool Workspace::BeginTopBar() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float m = Margin(), h = BarHeight();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + m, vp->WorkPos.y + m));
    ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x - m * 2.f, h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Unit() * 0.9f, Unit() * 0.45f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, h * 0.5f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Unit() * 0.5f, 0.f));
    return ImGui::Begin("##TopBar", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing);
}

void Workspace::EndTopBar() {
    ImGui::End();
    ImGui::PopStyleVar(3);
}

bool Workspace::BeginPanel(Side side, const char* id) {
    panelDrawn = false;
    if (!IsOpen(side)) return false;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float m = Margin(), w = PanelWidth(side), top = PanelTop();
    const float h = std::max(vp->WorkPos.y + vp->WorkSize.y - m - top, 60.f);
    const float x = side == Side::Left ? vp->WorkPos.x + m : vp->WorkPos.x + vp->WorkSize.x - m - w;
    ImGui::SetNextWindowPos(ImVec2(x, top));
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Unit() * 0.8f, Unit() * 0.8f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, Unit() * 0.9f);
    const bool visible = ImGui::Begin(id, nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoScrollWithMouse);
    panelDrawn = true;
    return visible;
}

void Workspace::EndPanel() {
    if (!panelDrawn) return;
    ImGui::End();
    ImGui::PopStyleVar(2);
    panelDrawn = false;
}

bool Workspace::BeginHud(const char* id) {
    const Frame f = ComputeFrame();
    ImGui::SetNextWindowPos(ImVec2((f.centerMin.x + f.centerMax.x) * 0.5f, f.centerMax.y - Gap()),
                            ImGuiCond_Always, ImVec2(0.5f, 1.f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Unit() * 1.0f, Unit() * 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, Unit() * 1.2f);
    hudDrawn = ImGui::Begin(id, nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing |
        ImGuiWindowFlags_NoScrollbar);
    return hudDrawn;
}

void Workspace::EndHud() {
    ImGui::End();
    ImGui::PopStyleVar(2);
    hudDrawn = false;
}
