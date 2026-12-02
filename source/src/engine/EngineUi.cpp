// Top bar, left panel sections (setup / live / render progress), HUD and DrawUi(), the single UI
// callback. The right panel and the sim-view overlay live in EnginePanels.cpp; custom widgets in
// ui/Widgets.cpp; the fixed glass layout in ui/Workspace.cpp.
#include <imgui_internal.h>
#include <SDL3/SDL.h>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include "util/ColorPattern.h"
#include "engine/Engine.h"
#include "engine/Scene.h"
#include "engine/ScenePresetIO.h"
#include "engine/SceneHelpers.h"
#include "renderer/App.h"
#include "ui/EventGizmo.h"
#include "ui/Theme.h"
#include "ui/Widgets.h"
#include "ui/Workspace.h"
#include "util/DataRecorder.h"
#include "util/Filename.h"
#include "util/Profiler.h"
#include "util/RunNaming.h"
#include "Config.h"
#include <imgui.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "engine/EngineInternal.h"


// Fills the Custom curve from a function sampled at `n` evenly spaced points.
template <typename F>
static void BakeCurve(ColorRamp& ramp, F f, int n = 6) {
    n = std::clamp(n, 2, MaxCurvePoints);
    for (int i = 0; i < n; i++) {
        const float x = static_cast<float>(i) / (n - 1);
        ramp.curvePts[i] = { x, std::clamp(f(x), 0.f, 1.f) };
    }
    ramp.curveCount = n;
    ramp.curve = ColorCurve::Custom;
}

// The curve graph: field value (x, across the resolved range) -> ramp position (y), over a
// histogram of the current values, the linear diagonal and the stops' positions as guides. With the
// Custom curve the control points are draggable (double-click empty space adds one; double-click or
// right-click a point removes it; hold Shift to snap to 0.05), so the gradient rate is drawn by
// hand. Below it: the resulting "effective" gradient next to the plain one.
static void DrawCurveEditor(ColorRamp& ramp, float contentWidth) {
    ImDrawList* dl   = ImGui::GetWindowDrawList();
    const float plotH = std::floor(std::min(contentWidth * 0.75f, 220.f));
    const float barH  = ImGui::GetFrameHeight() * 0.8f;
    const ImU32 guideCol = ImGui::GetColorU32(ImGuiCol_TextDisabled, 0.30f);
    constexpr int Samples = 128;
    const bool custom = ramp.curve == ColorCurve::Custom;

    ImGui::Spacing();
    ImGui::TextDisabled("Value -> ramp position");
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const ImVec2 p1(p0.x + contentWidth, p0.y + plotH);
    auto toScreen = [&](float x, float y) { return ImVec2(p0.x + x * contentWidth, p1.y - y * plotH); };

    ImGui::InvisibleButton("##curveCanvas", ImVec2(contentWidth, plotH));
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const float mx = std::clamp((mouse.x - p0.x) / contentWidth, 0.f, 1.f);
    const float my = std::clamp((p1.y - mouse.y) / plotH, 0.f, 1.f);

    static int dragIdx = -1;
    const float hitR = 12.f;
    auto pointAt = [&]() {
        int best = -1; float bestD = hitR * hitR;
        for (int i = 0; i < ramp.curveCount; i++) {
            const ImVec2 sp = toScreen(ramp.curvePts[i].x, ramp.curvePts[i].y);
            const float d = (sp.x - mouse.x) * (sp.x - mouse.x) + (sp.y - mouse.y) * (sp.y - mouse.y);
            if (d < bestD) { bestD = d; best = i; }
        }
        return best;
    };
    auto removePoint = [&](int i) {
        if (i <= 0 || i >= ramp.curveCount - 1) return; // the end points stay
        for (int k = i; k + 1 < ramp.curveCount; k++) ramp.curvePts[k] = ramp.curvePts[k + 1];
        ramp.curveCount--;
    };
    if (custom) {
        if (ImGui::IsItemActivated()) dragIdx = pointAt();
        if (!ImGui::IsItemActive()) dragIdx = -1;
        if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            const int hit = pointAt();
            if (hit >= 0) removePoint(hit);
            else if (ramp.curveCount < MaxCurvePoints) {
                int at = 1;
                while (at < ramp.curveCount - 1 && ramp.curvePts[at].x < mx) at++;
                for (int k = ramp.curveCount; k > at; k--) ramp.curvePts[k] = ramp.curvePts[k - 1];
                ramp.curvePts[at] = { mx, EvalCustomCurve(ramp, mx) };
                ramp.curveCount++;
                dragIdx = -1;
            }
        }
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) removePoint(pointAt());
        if (dragIdx >= 0 && ImGui::IsItemActive()) {
            const bool snap = ImGui::GetIO().KeyShift;
            auto sn = [&](float v) { return snap ? std::round(v / 0.05f) * 0.05f : v; };
            CurvePoint& pt = ramp.curvePts[dragIdx];
            pt.y = std::clamp(sn(my), 0.f, 1.f);
            if (dragIdx > 0 && dragIdx < ramp.curveCount - 1) {
                const float lo = ramp.curvePts[dragIdx - 1].x + 0.01f, hi = ramp.curvePts[dragIdx + 1].x - 0.01f;
                pt.x = std::clamp(sn(mx), lo, std::max(lo, hi));
            }
        }
    }

    dl->AddRectFilled(p0, p1, Theme::U32(Theme::WithAlpha(Theme::Panel, 0.85f)), 8.f);
    dl->PushClipRect(p0, p1, true);
    // Grid.
    for (int i = 1; i < 4; i++) {
        const float f = i / 4.f;
        dl->AddLine(toScreen(f, 0.f), toScreen(f, 1.f), IM_COL32(255, 255, 255, 14));
        dl->AddLine(toScreen(0.f, f), toScreen(1.f, f), IM_COL32(255, 255, 255, 14));
    }
    // Where the field's values currently sit across the range.
    for (int i = 0; i < HistBins; i++) {
        const float x0 = static_cast<float>(i) / HistBins, x1 = static_cast<float>(i + 1) / HistBins;
        if (ramp.hist[i] <= 0.f) continue;
        dl->AddRectFilled(toScreen(x0, ramp.hist[i] * 0.45f), ImVec2(toScreen(x1, 0.f).x - 1.f, p1.y),
                          Theme::U32(Theme::WithAlpha(Theme::Violet, 0.30f)));
    }
    // Stop positions on the y axis: how much of the value range each color band gets is where the
    // curve crosses between two guides.
    for (int i = 0; i < ramp.stopCount; i++) {
        const float y = ramp.stops[i].pos;
        const Color c = ramp.stops[i].color;
        dl->AddLine(toScreen(0.f, y), toScreen(1.f, y), guideCol);
        dl->AddRectFilled({ p0.x, toScreen(0.f, y).y - 3.f }, { p0.x + 6.f, toScreen(0.f, y).y + 3.f },
                          ImGui::ColorConvertFloat4ToU32({ c.r, c.g, c.b, 1.f }));
    }
    dl->AddLine(toScreen(0.f, 0.f), toScreen(1.f, 1.f), guideCol, 1.f); // linear reference

    // The curve: an area under it tinted with the color each point maps to, then the line.
    ImVec2 prev = toScreen(0.f, NormalizeRampValue(ramp, 0.f, 0.f, 1.f));
    for (int i = 1; i <= Samples; i++) {
        const float x = static_cast<float>(i) / Samples;
        const float y = NormalizeRampValue(ramp, x, 0.f, 1.f);
        const ImVec2 cur = toScreen(x, y);
        const Color c = SampleRamp(ramp, y);
        dl->AddRectFilled({ prev.x, std::min(prev.y, cur.y) }, { cur.x + 0.5f, p1.y },
                          ImGui::ColorConvertFloat4ToU32({ c.r, c.g, c.b, 0.20f }));
        dl->AddLine(prev, cur, ImGui::ColorConvertFloat4ToU32({ c.r, c.g, c.b, 1.f }), 2.5f);
        prev = cur;
    }
    if (custom) {
        const int hot = dragIdx >= 0 ? dragIdx : (hovered ? pointAt() : -1);
        for (int i = 0; i < ramp.curveCount; i++) {
            const ImVec2 sp = toScreen(ramp.curvePts[i].x, ramp.curvePts[i].y);
            dl->AddCircleFilled(sp, i == hot ? 8.f : 6.f, Theme::U32(i == hot ? Theme::Mint : Theme::Text));
            dl->AddCircle(sp, i == hot ? 8.f : 6.f, Theme::U32(Theme::Panel), 0, 2.f);
        }
        if (hovered || dragIdx >= 0) {
            ImGui::SetTooltip("x %.2f  ->  y %.2f", dragIdx >= 0 ? ramp.curvePts[dragIdx].x : mx,
                              dragIdx >= 0 ? ramp.curvePts[dragIdx].y : my);
        }
    } else {
        const float mid = NormalizeRampValue(ramp, 0.5f, 0.f, 1.f);
        dl->AddCircleFilled(toScreen(0.5f, mid), 3.5f, ImGui::GetColorU32(ImGuiCol_Text));
    }
    dl->PopClipRect();
    dl->AddRect(p0, p1, Theme::U32(Theme::Border), 8.f);
    ImGui::TextDisabled(custom ? "Drag points. Double-click: add / remove. Shift: snap."
                               : "Pick a shape below, or edit the curve by hand.");

    // Effective gradient across the value range, with the plain ramp under it for comparison.
    auto drawBar = [&](bool curved) {
        const ImVec2 b0 = ImGui::GetCursorScreenPos();
        for (int i = 0; i < Samples; i++) {
            const float x0 = static_cast<float>(i) / Samples, x1 = static_cast<float>(i + 1) / Samples;
            const float xm = (x0 + x1) * 0.5f;
            const Color c = SampleRamp(ramp, curved ? NormalizeRampValue(ramp, xm, 0.f, 1.f) : xm);
            dl->AddRectFilled({ b0.x + x0 * contentWidth, b0.y }, { b0.x + x1 * contentWidth + 1.f, b0.y + barH },
                              ImGui::ColorConvertFloat4ToU32({ c.r, c.g, c.b, 1.f }));
        }
        ImGui::Dummy({ contentWidth, barH });
    };
    ImGui::TextDisabled("Effective (with curve)");
    drawBar(true);
    ImGui::TextDisabled("Linear (for comparison)");
    drawBar(false);

    // The resolved range's ends under the bars, in field units.
    char buf[48];
    ImGui::TextDisabled("%.4g", ramp.lastLo);
    std::snprintf(buf, sizeof(buf), "%.4g", ramp.lastHi);
    ImGui::SameLine(std::max(contentWidth - ImGui::CalcTextSize(buf).x, 0.f));
    ImGui::TextDisabled("%s", buf);
}

// One labelled input row: the label in a fixed left column (wrapping if long), the widget filling
// the right. Call immediately before the widget and give it a "##"-hidden label.
void FormRow(float contentWidth, const char* label) {
    const float labelW  = std::floor(contentWidth * 0.52f);
    const float startX  = ImGui::GetCursorPosX();
    const float spacing = ImGui::GetStyle().ItemInnerSpacing.x;
    ImGui::AlignTextToFramePadding();
    ImGui::PushTextWrapPos(startX + labelW - spacing);
    ImGui::TextUnformatted(label);
    ImGui::PopTextWrapPos();
    ImGui::SameLine();
    ImGui::SetCursorPosX(startX + labelW);
    ImGui::SetNextItemWidth(contentWidth - labelW);
}

// Label on the left, color swatch on the right edge.
static void SwatchRow(const char* label, const char* id, float* rgba, bool withAlpha) {
    const float w = ImGui::GetContentRegionAvail().x;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(ImGui::GetCursorPosX() + w - ImGui::GetFrameHeight() * 1.3f);
    if (withAlpha) ImGui::ColorEdit4(id, rgba, ImGuiColorEditFlags_NoInputs);
    else           ImGui::ColorEdit3(id, rgba, ImGuiColorEditFlags_NoInputs);
}

// The mode + gradient picker used by the Color section, shared by setup and the live view so a
// batch render can set it before starting. The mode, ramp preview and preset are always visible;
// stops, range and curve sit in dropdowns.
void DrawColorByControls(float contentWidth) {
    FormRow(contentWidth, "Color by");
    int modeIdx = static_cast<int>(colorMode);
    if (ImGui::Combo("##colorby", &modeIdx, ColorModeNames, IM_ARRAYSIZE(ColorModeNames)))
        colorMode = static_cast<ColorMode>(modeIdx);

    if (colorMode == ColorMode::Off) return;
    ColorRamp& ramp = colorRamps[modeIdx];
    ImGui::PushID(modeIdx);
    ImGui::Spacing();

    // ---- Preview: the ramp across 0..1, as the stops and banding define it.
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const float  h  = ImGui::GetFrameHeight() * 0.9f;
        constexpr int Slices = 96;
        for (int i = 0; i < Slices; i++) {
            const float t0 = static_cast<float>(i) / Slices, t1 = static_cast<float>(i + 1) / Slices;
            const Color c = SampleRamp(ramp, (t0 + t1) * 0.5f);
            dl->AddRectFilled({ p0.x + t0 * contentWidth, p0.y }, { p0.x + t1 * contentWidth + 1.f, p0.y + h },
                              ImGui::ColorConvertFloat4ToU32({ c.r, c.g, c.b, 1.f }));
        }
        for (int i = 0; i < ramp.stopCount; i++) { // stop markers
            const float x = p0.x + ramp.stops[i].pos * contentWidth;
            dl->AddTriangleFilled({ x, p0.y + h - 6.f }, { x - 4.f, p0.y + h }, { x + 4.f, p0.y + h }, IM_COL32(255, 255, 255, 220));
        }
        dl->AddRect(p0, { p0.x + contentWidth, p0.y + h }, Theme::U32(Theme::Border), 4.f);
        ImGui::Dummy({ contentWidth, h });
    }
    ImGui::TextDisabled("Range %.4g .. %.4g  (frame min %.4g, max %.4g)", ramp.lastLo, ramp.lastHi, ramp.lastMin, ramp.lastMax);

    // ---- Gradients: a gallery of ready-made ramps; click one to replace the stops.
    struct Palette { const char* name; int n; Color c[8]; };
    static const Palette palettes[] = {
        { "Viridis", 5, { {0.27f,0.00f,0.33f,1}, {0.23f,0.32f,0.55f,1}, {0.13f,0.57f,0.55f,1}, {0.37f,0.79f,0.38f,1}, {0.99f,0.91f,0.14f,1} } },
        { "Plasma", 5, { {0.05f,0.03f,0.53f,1}, {0.49f,0.01f,0.66f,1}, {0.80f,0.28f,0.47f,1}, {0.97f,0.59f,0.25f,1}, {0.94f,0.98f,0.13f,1} } },
        { "Inferno", 5, { {0.00f,0.00f,0.02f,1}, {0.34f,0.06f,0.43f,1}, {0.73f,0.21f,0.33f,1}, {0.98f,0.55f,0.04f,1}, {0.99f,1.00f,0.64f,1} } },
        { "Magma", 5, { {0.00f,0.00f,0.02f,1}, {0.32f,0.07f,0.48f,1}, {0.72f,0.22f,0.47f,1}, {0.99f,0.60f,0.43f,1}, {0.99f,0.99f,0.75f,1} } },
        { "Turbo", 7, { {0.19f,0.07f,0.23f,1}, {0.27f,0.51f,0.98f,1}, {0.10f,0.90f,0.70f,1}, {0.64f,0.99f,0.24f,1}, {0.98f,0.80f,0.18f,1}, {0.98f,0.40f,0.08f,1}, {0.48f,0.02f,0.01f,1} } },
        { "Rainbow", 6, { {0.19f,0.07f,0.23f,1}, {0.27f,0.51f,0.98f,1}, {0.10f,0.90f,0.70f,1}, {0.64f,0.99f,0.24f,1}, {0.98f,0.55f,0.13f,1}, {0.48f,0.02f,0.01f,1} } },
        { "Spectral", 5, { {0.62f,0.00f,0.26f,1}, {0.99f,0.68f,0.38f,1}, {1.00f,1.00f,0.75f,1}, {0.67f,0.87f,0.64f,1}, {0.37f,0.31f,0.64f,1} } },
        { "Cool-warm", 3, { {0.23f,0.30f,0.75f,1}, {0.87f,0.87f,0.87f,1}, {0.71f,0.02f,0.15f,1} } },
        { "Fire", 5, { {0.00f,0.00f,0.00f,1}, {0.55f,0.05f,0.02f,1}, {0.93f,0.30f,0.05f,1}, {1.00f,0.80f,0.15f,1}, {1.00f,1.00f,0.90f,1} } },
        { "Ocean", 5, { {0.01f,0.05f,0.20f,1}, {0.03f,0.25f,0.50f,1}, {0.08f,0.55f,0.70f,1}, {0.45f,0.85f,0.85f,1}, {0.95f,1.00f,1.00f,1} } },
        { "Ice", 4, { {1.00f,1.00f,1.00f,1}, {0.70f,0.90f,0.98f,1}, {0.25f,0.60f,0.90f,1}, {0.08f,0.18f,0.50f,1} } },
        { "Aurora", 4, { {0.07f,0.09f,0.25f,1}, {0.48f,0.36f,1.00f,1}, {0.12f,0.78f,0.80f,1}, {0.11f,0.91f,0.66f,1} } },
        { "Sunset", 5, { {0.12f,0.08f,0.35f,1}, {0.50f,0.12f,0.55f,1}, {0.90f,0.28f,0.40f,1}, {0.99f,0.60f,0.25f,1}, {1.00f,0.92f,0.50f,1} } },
        { "Terrain", 5, { {0.15f,0.35f,0.75f,1}, {0.20f,0.60f,0.30f,1}, {0.80f,0.75f,0.45f,1}, {0.50f,0.35f,0.25f,1}, {1.00f,1.00f,1.00f,1} } },
        { "Hue wheel", 7, { {0.95f,0.15f,0.15f,1}, {0.98f,0.90f,0.15f,1}, {0.15f,0.85f,0.25f,1}, {0.15f,0.85f,0.90f,1}, {0.20f,0.30f,0.95f,1}, {0.85f,0.20f,0.90f,1}, {0.95f,0.15f,0.15f,1} } },
        { "Grayscale", 2, { {0.05f,0.05f,0.05f,1}, {1.f,1.f,1.f,1} } },
    };
    if (Widgets::Dropdown("Gradients")) {
        const float dw = ImGui::GetContentRegionAvail().x;
        const float rowH = ImGui::GetFrameHeight() * 0.85f;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        for (const Palette& pal : palettes) {
            ImGui::PushID(pal.name);
            const ImVec2 a = ImGui::GetCursorScreenPos();
            const bool clicked = ImGui::InvisibleButton("##pal", ImVec2(dw, rowH));
            const bool hov = ImGui::IsItemHovered();
            ColorRamp tmp;
            tmp.stopCount = pal.n;
            for (int i = 0; i < pal.n; i++) tmp.stops[i] = { static_cast<float>(i) / (pal.n - 1), pal.c[i] };
            constexpr int Slices = 48;
            for (int i = 0; i < Slices; i++) {
                const float t0 = static_cast<float>(i) / Slices, t1 = static_cast<float>(i + 1) / Slices;
                const Color c = SampleRamp(tmp, (t0 + t1) * 0.5f);
                dl->AddRectFilled({ a.x + t0 * dw, a.y }, { a.x + t1 * dw + 1.f, a.y + rowH },
                                  ImGui::ColorConvertFloat4ToU32({ c.r, c.g, c.b, 1.f }),
                                  4.f, i == 0 ? ImDrawFlags_RoundCornersLeft : i == Slices - 1 ? ImDrawFlags_RoundCornersRight : ImDrawFlags_RoundCornersNone);
            }
            dl->AddRect(a, { a.x + dw, a.y + rowH }, hov ? Theme::U32(Theme::Mint) : Theme::U32(Theme::Border), 4.f, 0, hov ? 2.f : 1.f);
            const ImVec2 ts = ImGui::CalcTextSize(pal.name);
            const ImVec2 tp(a.x + 8.f, a.y + (rowH - ts.y) * 0.5f);
            dl->AddText({ tp.x + 1.f, tp.y + 1.f }, IM_COL32(0, 0, 0, 200), pal.name);
            dl->AddText(tp, IM_COL32(255, 255, 255, 255), pal.name);
            if (clicked) {
                ramp.stopCount = pal.n;
                for (int i = 0; i < pal.n; i++) ramp.stops[i] = tmp.stops[i];
            }
            ImGui::PopID();
        }
        if (Widgets::OutlineButton("Reverse gradient", { dw, 0.f })) {
            for (int i = 0; i < ramp.stopCount / 2; i++) {
                const Color c = ramp.stops[i].color;
                ramp.stops[i].color = ramp.stops[ramp.stopCount - 1 - i].color;
                ramp.stops[ramp.stopCount - 1 - i].color = c;
            }
            if (ramp.stopCount % 2 == 1) {} // middle stop keeps its color
        }
        Widgets::EndDropdown();
    }

    // ---- Fine-tune: stops, range and curve, out of the way until needed.
    if (Widgets::Dropdown("Fine-tune")) {
    // ---- Stops: color + position. Positions are clamped between neighbors so the list stays
    // sorted while dragging (reordering mid-drag would swap the widget under the cursor).
    if (Widgets::Dropdown("Color stops")) {
        const float dw = ImGui::GetContentRegionAvail().x;
        const float swatchSize = ImGui::GetFrameHeight();
        int removeIdx = -1;
        const float delW = ImGui::GetFrameHeight();
        const float spacing = ImGui::GetStyle().ItemSpacing.x;
        for (int i = 0; i < ramp.stopCount; i++) {
            ImGui::PushID(i);
            ImGui::ColorEdit3("##c", &ramp.stops[i].color.r, ImGuiColorEditFlags_NoInputs);
            ImGui::SameLine();
            const float lo = i > 0 ? ramp.stops[i - 1].pos : 0.f;
            const float hi = i + 1 < ramp.stopCount ? ramp.stops[i + 1].pos : 1.f;
            ImGui::SetNextItemWidth(dw - swatchSize - delW - 2.f * spacing);
            if (Widgets::Slider("##p", &ramp.stops[i].pos, lo, hi, "%.3f", ImGuiSliderFlags_AlwaysClamp))
                ramp.stops[i].pos = std::clamp(ramp.stops[i].pos, lo, hi);
            ImGui::SameLine();
            ImGui::BeginDisabled(ramp.stopCount <= 2);
            if (Widgets::IconButton("##del", Widgets::Icon::Close, false, Widgets::Tint::Coral, delW)) removeIdx = i;
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        if (removeIdx >= 0) {
            for (int i = removeIdx; i + 1 < ramp.stopCount; i++) ramp.stops[i] = ramp.stops[i + 1];
            ramp.stopCount--;
        }
        ImGui::BeginDisabled(ramp.stopCount >= MaxColorStops);
        if (Widgets::OutlineButton("+ Add stop", { dw, 0.f })) {
            // Split the widest gap, taking the color already shown there so nothing visibly changes.
            int gap = 0;
            for (int i = 1; i + 1 < ramp.stopCount; i++)
                if (ramp.stops[i + 1].pos - ramp.stops[i].pos > ramp.stops[gap + 1].pos - ramp.stops[gap].pos) gap = i;
            const float pos = (ramp.stops[gap].pos + ramp.stops[gap + 1].pos) * 0.5f;
            const ColorStop s{ pos, SampleRamp(ramp, pos) };
            for (int i = ramp.stopCount; i > gap + 1; i--) ramp.stops[i] = ramp.stops[i - 1];
            ramp.stops[gap + 1] = s;
            ramp.stopCount++;
        }
        ImGui::EndDisabled();
        Widgets::Switch("Banded (hard steps)", &ramp.banded);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Each stop's color holds until the next stop instead of blending");
        Widgets::EndDropdown();
    }

    // ---- Range: which field values map to the ramp's ends.
    if (Widgets::Dropdown("Range")) {
        const float dw = ImGui::GetContentRegionAvail().x;
        static const char* rangeNames[] = { "Auto (frame min/max)", "Percentile (clip outliers)", "Fixed" };
        int rangeIdx = static_cast<int>(ramp.rangeMode);
        FormRow(dw, "Mode");
        if (ImGui::Combo("##range", &rangeIdx, rangeNames, IM_ARRAYSIZE(rangeNames)))
            ramp.rangeMode = static_cast<ColorRangeMode>(rangeIdx);
        if (ramp.rangeMode == ColorRangeMode::Percentile) {
            FormRow(dw, "Low percentile");
            Widgets::Slider("##clipLo", &ramp.clipLow, 0.f, 100.f, "%.1f%%", ImGuiSliderFlags_AlwaysClamp);
            FormRow(dw, "High percentile");
            Widgets::Slider("##clipHi", &ramp.clipHigh, 0.f, 100.f, "%.1f%%", ImGuiSliderFlags_AlwaysClamp);
            ImGui::TextDisabled("Values outside the percentiles take the end colors.");
        } else if (ramp.rangeMode == ColorRangeMode::Fixed) {
            const float speed = std::max(std::fabs(ramp.fixedMax - ramp.fixedMin) * 0.005f, 1e-4f);
            FormRow(dw, "Min value");
            ImGui::DragFloat("##fmin", &ramp.fixedMin, speed, 0.f, 0.f, "%.4g");
            FormRow(dw, "Max value");
            ImGui::DragFloat("##fmax", &ramp.fixedMax, speed, 0.f, 0.f, "%.4g");
            if (Widgets::OutlineButton("Use current frame range", { dw, 0.f })) {
                ramp.fixedMin = ramp.lastMin;
                ramp.fixedMax = ramp.lastMax;
            }
            ImGui::TextDisabled("Stays put across frames and runs, so colors are comparable.\nMin > max inverts the ramp.");
        }
        Widgets::EndDropdown();
    }

    // ---- Curve: reshapes how values spread across the stops; draw it by hand with Custom.
    if (Widgets::Dropdown("Curve")) {
        const float dw = ImGui::GetContentRegionAvail().x;
        static const char* curveNames[] = { "Linear", "Gamma", "Logarithmic", "Exponential", "Custom" };
        int curveIdx = static_cast<int>(ramp.curve);
        FormRow(dw, "Shape");
        if (ImGui::Combo("##curve", &curveIdx, curveNames, IM_ARRAYSIZE(curveNames))) {
            const ColorCurve next = static_cast<ColorCurve>(curveIdx);
            // Entering Custom starts from the curve that was showing, so nothing jumps.
            if (next == ColorCurve::Custom && ramp.curve != ColorCurve::Custom)
                BakeCurve(ramp, [&](float x) { return NormalizeRampValue(ramp, x, 0.f, 1.f); }, 6);
            ramp.curve = next;
        }
        if (ramp.curve == ColorCurve::Gamma) {
            FormRow(dw, "Gamma");
            Widgets::Slider("##gamma", &ramp.gamma, 0.1f, 5.f, "%.2f", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("< 1 gives low values more of the ramp, > 1 gives high values more");
        } else if (ramp.curve == ColorCurve::Log) {
            ImGui::TextDisabled("Spreads the low end; good for heavy-tailed fields like speed.");
        } else if (ramp.curve == ColorCurve::Exponential) {
            FormRow(dw, "Rate");
            Widgets::Slider("##exprate", &ramp.expRate, -8.f, 8.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("> 0 keeps low values dark and changes fast near the top; < 0 the reverse");
        }

        // One-click shapes: each writes editable control points and switches to Custom.
        ImGui::TextDisabled("Quick shapes");
        struct Shape { const char* name; float (*f)(float); };
        static const Shape shapes[] = {
            { "Linear",   [](float x) { return x; } },
            { "Ease in",  [](float x) { return x * x * x; } },
            { "Ease out", [](float x) { const float u = 1.f - x; return 1.f - u * u * u; } },
            { "S-curve",  [](float x) { return x * x * (3.f - 2.f * x); } },
            { "Exp",      [](float x) { return std::expm1(4.f * x) / std::expm1(4.f); } },
            { "Log",      [](float x) { return std::log1p(x * 99.f) / std::log(100.f); } },
            { "Invert",   [](float x) { return 1.f - x; } },
            { "Bump",     [](float x) { return 1.f - std::fabs(2.f * x - 1.f); } },
        };
        // Buttons fit their labels and wrap onto the next row when the panel runs out of width.
        float used = 0.f;
        for (int i = 0; i < IM_ARRAYSIZE(shapes); i++) {
            const float bw = ImGui::CalcTextSize(shapes[i].name).x + ImGui::GetStyle().FramePadding.x * 2.f + 8.f;
            if (i > 0) {
                if (used + ImGui::GetStyle().ItemSpacing.x + bw <= dw) { ImGui::SameLine(); used += ImGui::GetStyle().ItemSpacing.x; }
                else used = 0.f;
            }
            if (Widgets::OutlineButton(shapes[i].name))
                BakeCurve(ramp, shapes[i].f, std::string(shapes[i].name) == "Bump" ? 5 : 8);
            used += bw;
        }
        DrawCurveEditor(ramp, dw);
        Widgets::EndDropdown();
    }
        Widgets::EndDropdown(); // Fine-tune
    }
    ImGui::PopID();
}

// The simulated area: the video's resolution and the space the whole scene is laid out in. The
// view shows it scaled to fit; changing it scales the layout (groups, obstacles, ...) along.
void DrawResolutionSection(Scene& s, float contentWidth) {
    int w = s.boundary.resWidth, h = s.boundary.resHeight;
    bool changed = false;
    FormRow(contentWidth, "Width (px)");
    ImGui::InputInt("##ResWidth", &w, 0, 0);
    changed |= ImGui::IsItemDeactivatedAfterEdit();
    FormRow(contentWidth, "Height (px)");
    ImGui::InputInt("##ResHeight", &h, 0, 0);
    changed |= ImGui::IsItemDeactivatedAfterEdit();

    struct Preset { const char* label; int w, h; };
    static constexpr Preset presets[] = { { "720p", 1280, 720 }, { "1080p", 1920, 1080 }, { "1440p", 2560, 1440 }, { "4K", 3840, 2160 } };
    const float bw = (contentWidth - ImGui::GetStyle().ItemSpacing.x * 3.f) / 4.f;
    for (const Preset& p : presets) {
        if (Widgets::OutlineButton(p.label, ImVec2(bw, 0.f))) { w = p.w; h = p.h; changed = true; }
        if (&p != &presets[3]) ImGui::SameLine();
    }

    if (changed) SetSceneResolution(s, w, h);
    ImGui::TextDisabled("Simulated area and video resolution. The view shows it scaled to fit;\n"
                         "changing it scales groups, obstacles, events and colors with it.");
}

void DrawBoundarySection(SceneBoundary& b, float contentWidth) {
    FormRow(contentWidth, "Width (frac)");
    Widgets::Slider("##Width (frac)", &b.widthFrac, 0.05f, 1.f, "%.2f");
    FormRow(contentWidth, "Height (frac)");
    Widgets::Slider("##Height (frac)", &b.heightFrac, 0.05f, 1.f, "%.2f");
    // > 0 overrides the matching fraction above with a fixed size (see SceneBoundary).
    FormRow(contentWidth, "Half-width (px, 0 = frac)");
    ImGui::InputFloat("##Half-width (px, 0 = frac)", &b.halfWidthPx);
    FormRow(contentWidth, "Half-height (px, 0 = frac)");
    ImGui::InputFloat("##Half-height (px, 0 = frac)", &b.halfHeightPx);
    Widgets::Switch("Periodic X", &b.periodicX);
}

// ---- Physics sections: the few everyday knobs are always visible, the rest sit in dropdowns.

const char* GravityMethodNames[] = { "Barnes-Hut", "Genuine 2D" };
const char* EosModelNames[] = { "WCSPH", "Polytropic" };
const char* ViscosityModelNames[] = { "Monaghan (artificial)", "Morris (physical)" };

// Always visible: the uniform force, how viscous the fluid is and how stiff it is.
void DrawFlowControls(Scene& s, float contentWidth) {
    ScenePhysics& p = s.physics;
    SceneParticles& pr = s.particles;
    FormRow(contentWidth, "Force (x, y)");
    ImGui::InputFloat2("##Force (x, y)", &p.force.x);
    if (pr.viscosityModel == ViscosityModel::Monaghan) {
        FormRow(contentWidth, "Viscosity");
        ImGui::InputFloat("##Viscosity", &pr.viscosity);
    } else {
        FormRow(contentWidth, "Kinematic viscosity (px^2/s)");
        ImGui::InputFloat("##Kinematic viscosity (px^2/s)", &pr.kinematicViscosity);
        pr.kinematicViscosity = std::max(pr.kinematicViscosity, 0.f);
    }
    FormRow(contentWidth, "Stiffness");
    ImGui::InputFloat("##Stiffness", &pr.stiffness);
}

// The fluid itself: equation of state, rest density, smoothing radius and the viscosity model.
void DrawFluidSection(SceneParticles& pr, float contentWidth) {
    int eosIdx = static_cast<int>(pr.eos);
    FormRow(contentWidth, "Equation of state");
    if (ImGui::Combo("##EOS", &eosIdx, EosModelNames, IM_ARRAYSIZE(EosModelNames)))
        pr.eos = static_cast<EosModel>(eosIdx);
    if (pr.eos == EosModel::WCSPH) {
        FormRow(contentWidth, "Exponent");
        ImGui::InputInt("##Exponent", &pr.exponent);
    } else {
        FormRow(contentWidth, "Polytropic index");
        ImGui::InputFloat("##Polytropic index", &pr.polytropicIndex);
    }
    FormRow(contentWidth, "Target density");
    ImGui::InputFloat("##Target density", &pr.targetDensity, 0.f, 0.f, "%.6f");
    FormRow(contentWidth, "Smoothing radius");
    ImGui::InputFloat("##Smoothing radius", &pr.smoothingRadius);

    int viscIdx = static_cast<int>(pr.viscosityModel);
    FormRow(contentWidth, "Viscosity model");
    if (ImGui::Combo("##Viscosity model", &viscIdx, ViscosityModelNames, IM_ARRAYSIZE(ViscosityModelNames)))
        pr.viscosityModel = static_cast<ViscosityModel>(viscIdx);
    if (pr.viscosityModel == ViscosityModel::Monaghan) {
        FormRow(contentWidth, "Viscosity (quadratic)");
        ImGui::InputFloat("##Viscosity (quadratic)", &pr.viscosityQuadratic);
    }
}

void DrawWallsSection(ScenePhysics& p, float contentWidth) {
    FormRow(contentWidth, "Restitution");
    Widgets::Slider("##Restitution", &p.restitution, 0.f, 1.f, "%.2f");
    FormRow(contentWidth, "Friction");
    Widgets::Slider("##Friction", &p.friction, 0.f, 1.f, "%.2f");
    Widgets::Switch("No-slip walls", &p.noSlipWalls);
    ImGui::TextDisabled("Applies to the container and to obstacles.");
}

void DrawIntegrationSection(ScenePhysics& p, float contentWidth) {
    FormRow(contentWidth, "Substeps");
    ImGui::InputInt("##Substeps", &p.substeps);
    p.substeps = std::max(p.substeps, 1);
    FormRow(contentWidth, "Force interval");
    ImGui::InputInt("##Force interval", &p.forceInterval);
    p.forceInterval = std::max(p.forceInterval, 1);
    ImGui::TextDisabled("Substeps per frame; forces are recomputed every <interval> substeps.");
}

void DrawGravitySection(SceneGravity& g, float contentWidth) {
    Widgets::Switch("Enabled", &g.enabled);
    if (!g.enabled) return;

    int methodIdx = static_cast<int>(g.method);
    FormRow(contentWidth, "Method");
    if (ImGui::Combo("##Method", &methodIdx, GravityMethodNames, IM_ARRAYSIZE(GravityMethodNames)))
        g.method = static_cast<GravityMethod>(methodIdx);

    FormRow(contentWidth, "G");
    ImGui::InputFloat("##G", &g.g);
    FormRow(contentWidth, "Particle mass");
    ImGui::InputFloat("##Particle mass", &g.particleMass);
    FormRow(contentWidth, "Softening");
    ImGui::InputFloat("##Softening", &g.softening);

    if (g.method == GravityMethod::BarnesHut) {
        FormRow(contentWidth, "MAC theta");
        Widgets::Slider("##MAC theta", &g.macTheta, 0.1f, 1.5f, "%.2f");
        FormRow(contentWidth, "Max leaf particles");
        ImGui::InputInt("##Max leaf particles", &g.maxLeafParticles);
        g.maxLeafParticles = std::max(g.maxLeafParticles, 1);
    }
    Widgets::Switch("Validate vs. brute-force", &g.validate);
}

// ================================================================================================
// Glass UI: a floating top bar (nav + transport), a left panel (setup / live / render sections), a
// right panel (objects, in EnginePanels.cpp), a bottom HUD and the sim view filling the rest. All
// drawn by DrawUi(), the single UI callback.
// ================================================================================================

// The event list the panels/gizmo edit: the menu's scene before a run, the live scene during one.
std::vector<SceneEvent>& UiEvents() {
    return appState == AppState::Menu ? menuConfig.scene.events : ActiveScene.events;
}

// A tinted, rounded "card" grouping related rows. Take widths from GetContentRegionAvail().
void BeginCard(const char* id) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Theme::WithAlpha(Theme::PanelAlt, 0.75f));
    ImGui::PushStyleColor(ImGuiCol_Border, Theme::Border);
    ImGui::BeginChild(id, ImVec2(0.f, 0.f),
        ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_Borders);
    ImGui::PushTextWrapPos(0.f); // child windows don't inherit the parent's wrap position
}
void EndCard() {
    ImGui::PopTextWrapPos();
    ImGui::EndChild();
    ImGui::PopStyleColor(2);
}

// Which left-panel section is showing. Setup offers Scene / Physics / Color / Output; a running
// sim offers Run / Color.
enum class Nav { Scene, Physics, Color, Output, Run };
static Nav nav = Nav::Scene;

// ---- Setup sections (Menu state) --------------------------------------------------------------

// Container half-extents as the setup view shows them (same rule as DrawSimOverlay's preview).
void MenuHalfExtents(const Scene& s, float& halfW, float& halfH) {
    halfW = ContainerHalfWidth(s.boundary);
    halfH = ContainerHalfHeight(s.boundary);
}

// Seeds the scene's editable groups from its spawn block (grid counts, circular, offset, packing).
// Called when a scene loads and whenever one of those block controls is edited.
void SyncGroupsFromSpawn(Scene& s) {
    float halfW, halfH;
    MenuHalfExtents(s, halfW, halfH);
    s.groups    = { SpawnBlockAsGroup(s, halfW, halfH) };
    s.useGroups = true;
}

// Which scene index menuConfig.scene was last seeded from (-1 = never); "Save Current as Preset"
// re-points it so saving doesn't reseed.
int lastSyncedSceneIndex = -1;

static bool ContainsNoCase(const std::string& hay, const char* needle) {
    auto lower = [](unsigned char c) { return static_cast<char>(std::tolower(c)); };
    std::string h(hay.size(), ' '), n(needle);
    std::transform(hay.begin(), hay.end(), h.begin(), lower);
    std::transform(n.begin(), n.end(), n.begin(), lower);
    return h.find(n) != std::string::npos;
}

// Scene picker with a search field at the top of its list.
static void DrawSceneCombo(float w) {
    ImGui::SetNextItemWidth(w);
    if (ImGui::BeginCombo("##scene", CombinedName(menuConfig.sceneIndex).c_str())) {
        static char filter[64] = "";
        if (ImGui::IsWindowAppearing()) { filter[0] = '\0'; ImGui::SetKeyboardFocusHere(); }
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint("##sceneFilter", "Search...", filter, sizeof(filter));
        ImGui::Spacing();
        for (int i = 0; i < CombinedCount(); i++) {
            if (filter[0] && !ContainsNoCase(CombinedName(i), filter)) continue;
            const bool isSelected = (i == menuConfig.sceneIndex);
            if (ImGui::Selectable(CombinedName(i).c_str(), isSelected))
                menuConfig.sceneIndex = i;
            if (isSelected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
}

static bool autoTuneSph = true;

void DrawSceneTab() {
    ImGui::PushTextWrapPos(0.f);

    Widgets::Caption("SCENE");
    {
        char cnt[48];
        std::snprintf(cnt, sizeof(cnt), "%d particles", SceneParticleCount(menuConfig.scene));
        ImGui::SameLine(ImGui::GetCursorPosX() + std::max(ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(cnt).x, 0.f));
        ImGui::TextDisabled("%s", cnt);
    }
    BeginCard("##sceneCard");
    DrawSceneCombo(ImGui::GetContentRegionAvail().x);
    ImGui::TextUnformatted(CombinedDescription(menuConfig.sceneIndex).c_str());

    // Reseeds menuConfig.scene (from the preset factory or file) when the scene selection changes,
    // including the first call. Other frames leave the user's edits alone.
    if (menuConfig.sceneIndex != lastSyncedSceneIndex) {
        bool loadedOk = true;
        if (CombinedIsBuiltin(menuConfig.sceneIndex)) {
            const Scene& preset = ScenePresets[menuConfig.sceneIndex];
            menuConfig.scene = BuildScene(menuConfig.sceneIndex, preset.spawn.gridCountX, preset.spawn.gridCountY);
        } else {
            Scene loaded;
            if (LoadScenePreset(userPresets[menuConfig.sceneIndex - static_cast<int>(ScenePresets.size())].path, loaded))
                menuConfig.scene = loaded;
            else
                loadedOk = false;
        }
        if (loadedOk) {
            lastSyncedSceneIndex = menuConfig.sceneIndex;
            if (!menuConfig.scene.useGroups) SyncGroupsFromSpawn(menuConfig.scene);
        } else {
            // The preset file is gone/unreadable: fall back to the first built-in and rescan.
            RefreshUserPresets();
            menuConfig.sceneIndex = 0;
            menuConfig.scene = BuildScene(0, ScenePresets[0].spawn.gridCountX, ScenePresets[0].spawn.gridCountY);
            SyncGroupsFromSpawn(menuConfig.scene);
            lastSyncedSceneIndex = 0;
        }
    }

    EndCard();

    // Particle size lives here only; the size sets every group's lattice spacing.
    Widgets::Caption("PARTICLES");
    BeginCard("##particleCard");
    auto& pr = menuConfig.scene.particles;
    bool retune = false;
    {
        const float cw = ImGui::GetContentRegionAvail().x;
        FormRow(cw, "Particle radius (px)");
        retune = ImGui::InputFloat("##Circle radius", &pr.circleRadius);
        pr.circleRadius = std::max(pr.circleRadius, 0.5f);
    }
    EndCard();
    ImGui::Spacing();

    if (Widgets::Dropdown("Container")) {
        float dw = ImGui::GetContentRegionAvail().x;
        Widgets::Caption("RESOLUTION");
        DrawResolutionSection(menuConfig.scene, dw);
        Widgets::Caption("BOUNDARY");
        DrawBoundarySection(menuConfig.scene.boundary, dw);
        Widgets::EndDropdown();
    }

    if (Widgets::Dropdown("Particle tuning")) {
        if (Widgets::Switch("Auto-tune SPH to size", &autoTuneSph)) retune = true;
        ImGui::TextDisabled("Scales smoothing radius, target density, stiffness and viscosity so any\n"
                            "size behaves like the defaults, and refits group boxes to the lattice.");
        Widgets::EndDropdown();
    }
    if (retune) {
        if (autoTuneSph) AutoTuneSph(pr);
        for (SceneGroup& g : menuConfig.scene.groups)
            SnapGroupToLattice(g, GroupSpacing(g, pr.circleRadius));
    }

    if (Widgets::Dropdown("Presets")) {
        const float w = ImGui::GetContentRegionAvail().x;
        static char presetSaveName[128] = "";
        FormRow(w, "Name");
        ImGui::InputText("##Name", presetSaveName, sizeof(presetSaveName));
        if (Widgets::OutlineButton("Save Current as Preset", ImVec2(w, 0.f)) && std::strlen(presetSaveName) > 0) {
            const auto dir = ExecutableDir() / "presets";
            std::error_code ec;
            std::filesystem::create_directories(dir, ec);
            if (!ec) {
                std::string safeName = SanitizeFilename(presetSaveName, "preset");
                std::string displayName = presetSaveName;
                // Re-saving the selected preset updates it in place; anything else landing on an
                // existing file gets a numeric suffix.
                const bool selectedIsUser = !CombinedIsBuiltin(menuConfig.sceneIndex) &&
                    menuConfig.sceneIndex - static_cast<int>(ScenePresets.size()) < static_cast<int>(userPresets.size());
                const bool overwritingSelected = selectedIsUser &&
                    userPresets[menuConfig.sceneIndex - static_cast<int>(ScenePresets.size())].path ==
                        dir / (safeName + ".scenepreset");
                if (!overwritingSelected) {
                    const std::string unique = RunNaming::EnsureUniqueBaseName(safeName, { { dir, ".scenepreset" } });
                    if (unique != safeName) {
                        displayName += unique.substr(safeName.size()); // the "_2", "_3" ... suffix
                        safeName = unique;
                    }
                }
                const auto presetPath = dir / (safeName + ".scenepreset");
                menuConfig.scene.name = displayName;
                SaveScenePreset(presetPath, menuConfig.scene);
                RefreshUserPresets();

                // Re-scanning can shift user preset indices, so re-point sceneIndex (and
                // lastSyncedSceneIndex, to avoid a reseed) at the just-saved file.
                for (int i = 0; i < static_cast<int>(userPresets.size()); i++) {
                    if (userPresets[i].path == presetPath) {
                        menuConfig.sceneIndex = static_cast<int>(ScenePresets.size()) + i;
                        lastSyncedSceneIndex  = menuConfig.sceneIndex;
                        break;
                    }
                }
            }
        }
        ImGui::TextDisabled("Saved presets appear in the scene list above.");
        Widgets::EndDropdown();
    }

    ImGui::PopTextWrapPos();
}

void DrawPhysicsTab() {
    ImGui::PushTextWrapPos(0.f);
    Scene& s = menuConfig.scene;

    Widgets::SectionTitle("Flow", "Force is a uniform acceleration on every particle (e.g. gravity), px/s^2.");
    BeginCard("##flowCard");
    DrawFlowControls(s, ImGui::GetContentRegionAvail().x);
    EndCard();
    ImGui::Spacing();

    if (Widgets::Dropdown("Fluid model"))       { DrawFluidSection(s.particles, ImGui::GetContentRegionAvail().x);  Widgets::EndDropdown(); }
    if (Widgets::Dropdown("Walls and obstacles")) { DrawWallsSection(s.physics, ImGui::GetContentRegionAvail().x);  Widgets::EndDropdown(); }
    if (Widgets::Dropdown("Self-gravity"))      { DrawGravitySection(s.gravity, ImGui::GetContentRegionAvail().x);  Widgets::EndDropdown(); }
    if (Widgets::Dropdown("Time stepping"))     { DrawIntegrationSection(s.physics, ImGui::GetContentRegionAvail().x); Widgets::EndDropdown(); }
    ImGui::PopTextWrapPos();
}

// Appearance: live coloring by a simulation field. Always available so coloring can be set up
// before a run, including for batch renders.
void DrawColorTab() {
    ImGui::PushTextWrapPos(0.f);
    Widgets::SectionTitle("Dynamic color", "Recolors every particle by a simulation field. With Off, particles are white unless painted in the Paint tab.");
    BeginCard("##colorCard");
    DrawColorByControls(ImGui::GetContentRegionAvail().x);
    if (colorMode == ColorMode::Off)
        ImGui::TextDisabled("Particles are white. Pick a field above, or paint areas in the Paint tab.");
    else if (appState == AppState::Menu)
        ImGui::TextDisabled("Dynamic coloring overrides painted areas while a run is showing.");
    EndCard();
    ImGui::Spacing();

    // Behind everything in the view and in recordings; editable live as well as in setup.
    Widgets::Caption("BACKGROUND");
    {
        // Right edge: a red reset-to-slate icon, then the help marker.
        const float s = ImGui::GetFrameHeight() * 0.8f;
        const float sp = ImGui::GetStyle().ItemSpacing.x;
        SceneBoundary& b = (appState == AppState::Menu ? menuConfig.scene : ActiveScene).boundary;
        ImGui::SameLine(ImGui::GetCursorPosX() + std::max(ImGui::GetContentRegionAvail().x - s * 2.f - sp, 0.f));
        if (Widgets::IconButton("##resetBg", Widgets::Icon::Restart, false, Widgets::Tint::Coral, s))
            b.backgroundColor = SceneBoundary{}.backgroundColor;
        ImGui::SetItemTooltip("Reset to slate");
        ImGui::SameLine();
        Widgets::HelpMarker("Behind everything in the view and in recordings; editable live as well as in setup. "
                            "The red arrow resets it to slate.");
    }
    BeginCard("##bgCard");
    SceneBoundary& bnd = (appState == AppState::Menu ? menuConfig.scene : ActiveScene).boundary;
    SwatchRow("Background color", "##BackgroundColor", &bnd.backgroundColor.r, false);
    EndCard();
    ImGui::PopTextWrapPos();
}

// Every enabled output (video, CSV data, velocity profile) needs a title for its file name. A
// start or queue without one jumps to the Output section and marks the empty fields.
bool TitleBlank(const char* s) {
    for (; *s; ++s)
        if (!std::isspace(static_cast<unsigned char>(*s))) return false;
    return true;
}
bool MissingTitles(const RunSettings& r) {
    return (r.record && TitleBlank(r.title)) || (r.saveData && TitleBlank(r.dataTitle)) ||
           (r.saveProfile && TitleBlank(r.profileTitle));
}

bool showTitleErrors = false; // mark empty required titles (after a refused Start)

bool RequireTitles(const RunSettings& r) {
    showTitleErrors = MissingTitles(r);
    if (showTitleErrors) {
        nav = Nav::Output;
        Workspace::SetOpen(Workspace::Side::Left, true);
    }
    return !showTitleErrors;
}

void DrawTitleInput(float w, const char* label, const char* id, char* buf, size_t size) {
    FormRow(w, label);
    const bool bad = showTitleErrors && TitleBlank(buf);
    if (bad) {
        ImGui::PushStyleColor(ImGuiCol_Border, Theme::Coral);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.5f);
    }
    ImGui::InputText(id, buf, size);
    if (bad) {
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
        ImGui::TextColored(Theme::Coral, "A title is required.");
    }
}

void DrawQueueSection();

// A run's output settings. Each output is a switch; its title and length show inline when on and
// the rest sits in an options dropdown.
void DrawOutputTab() {
    ImGui::PushTextWrapPos(0.f);
    RunSettings& run = menuConfig.run;

    Widgets::SectionTitle("Save", "Choose what each run writes to disk. Every enabled output needs a title for its file name.");
    BeginCard("##videoCard");
    Widgets::Switch("Record to video", &run.record);
    if (run.record) {
        const float cw = ImGui::GetContentRegionAvail().x;
        DrawTitleInput(cw, "Title", "##Title", run.title, sizeof(run.title));
        FormRow(cw, "Length (s, 0 = unlimited)");
        ImGui::InputFloat("##Length (s, 0 = unlimited)", &run.lengthSeconds, 1.0f, 10.0f, "%.0f");
        run.lengthSeconds = std::max(run.lengthSeconds, 0.f);
        if (Widgets::Dropdown("Video options")) {
            const float dw = ImGui::GetContentRegionAvail().x;
            FormRow(dw, "FPS");
            ImGui::InputInt("##FPS", &run.fps);
            run.fps = std::clamp(run.fps, 1, 240);
            Widgets::Switch("Render as fast as possible (no live playback)", &run.batchRender);
            if (run.batchRender)
                ImGui::TextDisabled("Computes and saves the video directly at FPS/Length above, taking\n"
                                    "however long that takes to compute instead of that many real\n"
                                    "seconds. Cancel (or Space) stops it early.");
            ImGui::TextDisabled("Saved to recordings/<generated name>.mp4 (needs ffmpeg: bundled in releases, otherwise on PATH)");
            Widgets::EndDropdown();
        }
    }
    EndCard();

    BeginCard("##dataCard");
    Widgets::Switch("Save data to CSV", &run.saveData);
    if (run.saveData) {
        const float cw = ImGui::GetContentRegionAvail().x;
        DrawTitleInput(cw, "Data title", "##Data title", run.dataTitle, sizeof(run.dataTitle));
        FormRow(cw, "Save length (s, 0 = unlimited)");
        ImGui::InputFloat("##Save length (s, 0 = unlimited)", &run.dataLengthSeconds, 1.0f, 10.0f, "%.0f");
        run.dataLengthSeconds = std::max(run.dataLengthSeconds, 0.f);
        if (Widgets::Dropdown("Data options")) {
            const float dw = ImGui::GetContentRegionAvail().x;
            FormRow(dw, "Sample rate (Hz)");
            ImGui::InputInt("##Sample rate (Hz)", &run.dataRate);
            run.dataRate = std::clamp(run.dataRate, 1, 240);
            ImGui::TextUnformatted("Fields");
            Widgets::Switch("Position", &run.dataPosition);
            Widgets::Switch("Velocity", &run.dataVelocity);
            Widgets::Switch("Speed", &run.dataSpeed);
            Widgets::Switch("Density", &run.dataDensity);
            Widgets::Switch("Pressure", &run.dataPressure);
            ImGui::TextDisabled("Saved to data/<generated name>.csv (one row per particle per sample)");
            Widgets::EndDropdown();
        }
    }
    EndCard();

    BeginCard("##profileCard");
    Widgets::Switch("Save channel velocity profile", &run.saveProfile);
    if (run.saveProfile) {
        const float cw = ImGui::GetContentRegionAvail().x;
        DrawTitleInput(cw, "Profile title", "##Profile title", run.profileTitle, sizeof(run.profileTitle));
        FormRow(cw, "Profile length (sim s, 0 = unlimited)");
        ImGui::InputFloat("##Profile length (sim s, 0 = unlimited)", &run.profileLengthSeconds, 1.0f, 10.0f, "%.0f");
        run.profileLengthSeconds = std::max(run.profileLengthSeconds, 0.f);
        if (Widgets::Dropdown("Profile options")) {
            const float dw = ImGui::GetContentRegionAvail().x;
            FormRow(dw, "Profile rate (Hz, sim time)");
            ImGui::InputInt("##Profile rate (Hz, sim time)", &run.profileRate);
            run.profileRate = std::clamp(run.profileRate, 1, 60);
            FormRow(dw, "Bins across channel (0 = one per row)");
            ImGui::InputInt("##Bins across channel (0 = one per row)", &run.profileBins);
            run.profileBins = std::max(run.profileBins, 0);
            ImGui::TextDisabled("Saved to data/<name>_profile.csv + _frames.csv: per-bin v_x across the "
                                "channel height, plus per-sample density/velocity stats.");
            Widgets::EndDropdown();
        }
    }
    EndCard();
    ImGui::Spacing();

    char queueLabel[48];
    std::snprintf(queueLabel, sizeof(queueLabel), "Run queue (%d)###runQueue", static_cast<int>(runQueue.size()));
    if (Widgets::Dropdown(queueLabel)) { DrawQueueSection(); Widgets::EndDropdown(); }

    ImGui::PopTextWrapPos();
}

void DrawQueueSection() {
    const float w = ImGui::GetContentRegionAvail().x;
    ImGui::PushTextWrapPos(0.f);
    if (Widgets::OutlineButton("Add to Queue", ImVec2(w, 0.f))) {
        if (HasDeterministicEnd(menuConfig.run) && RequireTitles(menuConfig.run))
            runQueue.push_back({ menuConfig.scene, menuConfig.run });
    }
    if (!HasDeterministicEnd(menuConfig.run))
        ImGui::TextColored(Theme::Coral, "Enable recording, data-save or profile with a nonzero length first.");

    int removeIndex = -1;
    for (int i = 0; i < static_cast<int>(runQueue.size()); i++) {
        ImGui::PushID(i);
        ImGui::TextDisabled("%d.", i + 1);
        ImGui::SameLine();
        ImGui::Text("%s (%d particles)%s%s%s", runQueue[i].scene.name.c_str(),
                    SceneParticleCount(runQueue[i].scene),
                    runQueue[i].run.record      ? " [video]"   : "",
                    runQueue[i].run.saveData    ? " [data]"    : "",
                    runQueue[i].run.saveProfile ? " [profile]" : "");
        ImGui::SameLine(ImGui::GetCursorPosX() + std::max(ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight() * 0.8f, 0.f));
        if (Widgets::IconButton("##remove", Widgets::Icon::Close, false, Widgets::Tint::Coral, ImGui::GetFrameHeight() * 0.8f))
            removeIndex = i;
        ImGui::PopID();
    }
    if (removeIndex >= 0) runQueue.erase(runQueue.begin() + removeIndex);

    ImGui::BeginDisabled(runQueue.empty());
    if (Widgets::SecondaryButton("Run Queue", ImVec2(w, 0.f))) StartQueue();
    ImGui::EndDisabled();

    ImGui::PopTextWrapPos();
}

// The active setup section plus a sticky footer: particle readout and the Start button.
void DrawSetupPanel() {
    const ImGuiStyle& style = ImGui::GetStyle();
    const float buttonH = ImGui::GetFrameHeight() * 1.5f;
    const float footerH = buttonH + ImGui::GetTextLineHeight() + style.ItemSpacing.y * 3.f;

    // Errors clear once every required title is filled in, so a newly enabled output doesn't start red.
    if (showTitleErrors && !MissingTitles(menuConfig.run)) showTitleErrors = false;

    ImGui::BeginChild("##sectionScroll", ImVec2(0.f, -footerH));
    switch (nav) {
        case Nav::Scene:   DrawSceneTab();   break;
        case Nav::Physics: DrawPhysicsTab(); break;
        case Nav::Color:   DrawColorTab();   break;
        case Nav::Output:  DrawOutputTab();  break;
        default:           DrawSceneTab();   break;
    }
    ImGui::EndChild();

    ImGui::Separator();
    const int count = SceneParticleCount(menuConfig.scene);
    ImGui::TextDisabled("%d particles  |  real-time limit %d", count,
                         menuConfig.scene.realTimeLimitX * menuConfig.scene.realTimeLimitY);
    if (Widgets::PrimaryButton("Start Simulation", ImVec2(-FLT_MIN, buttonH)) && RequireTitles(menuConfig.run))
        StartSimulationFromMenu();
}

// ---- Live view controls (Running state) -------------------------------------------------------

static void DrawRunSection() {
    ImGui::PushTextWrapPos(0.f);

    Widgets::Caption("SIMULATION");
    BeginCard("##runCard");
    char buf[48];
    // The panel widens (grow-only, so it doesn't jitter) to fit the longest of these rows.
    static float runMinWidth = 0.f;
    std::snprintf(buf, sizeof(buf), "%.2f s", simTime);
    runMinWidth = std::max(runMinWidth, Widgets::StatRowWidth("Simulated time", buf));
    Widgets::Stat("Simulated time", buf);
    std::snprintf(buf, sizeof(buf), "%d", static_cast<int>(objects.size()));
    runMinWidth = std::max(runMinWidth, Widgets::StatRowWidth("Particles", buf));
    Widgets::Stat("Particles", buf);
    const float speed = simSpeed.load();
    if (paused) {
        Widgets::Stat("Sim speed", "paused");
    } else {
        std::snprintf(buf, sizeof(buf), "%.0f%%", speed * 100.f);
        const ImVec4 speedColor = speed < 0.97f ? Theme::Coral : Theme::Mint;
        Widgets::Stat("Sim speed", buf, &speedColor);
    }
    Workspace::SetLeftMinContentWidth(runMinWidth);
    ImGui::TextDisabled("Space: pause  |  Right: step  |  Left: step x10");
    if (simFaulted) {
        ImGui::Spacing();
        // TextWrapped wraps at the card's content edge; the panel's outer PushTextWrapPos(0) would clip.
        ImGui::PushStyleColor(ImGuiCol_Text, Theme::Coral);
        ImGui::TextWrapped("%s", simFaultMessage.c_str());
        ImGui::PopStyleColor();
        ImGui::TextDisabled("Stepping is stopped. Press Restart to reset the sim.");
    }
    EndCard();
    ImGui::Spacing();

    // The sim and renderer run side by side, so these don't add up: Frame is one (vsync-limited)
    // frame, Compute is the sim thread's time per step, Render is the UI thread's drawing work
    // without GPU/vsync waits, and Sim speed is the fraction of real time the sim keeps up with.
    if (Widgets::Dropdown("Performance")) {
        const Profiler::Stats& perf = profiler.GetStats();
        std::snprintf(buf, sizeof(buf), "%.0f", perf.fps);
        Widgets::Stat("FPS", buf);
        std::snprintf(buf, sizeof(buf), "%.2f ms", perf.frameMs);
        Widgets::Stat("Frame", buf);
        std::snprintf(buf, sizeof(buf), "%.2f ms", simStepMs.load());
        Widgets::Stat("Compute", buf);
        std::snprintf(buf, sizeof(buf), "%.2f ms", renderCpuMs);
        Widgets::Stat("Render (CPU)", buf);
        Widgets::EndDropdown();
    }

    if (Widgets::Dropdown("View")) {
        Widgets::Switch("Show event areas", &showEventAreas);
        if (ActiveScene.boundary.periodicX) {
            Widgets::Switch("Follow flow (camera)", &cameraFollow);
            ImGui::TextDisabled("Cancels bulk drift so the profile's relative motion reads as motion.");
        }
        Widgets::EndDropdown();
    }
    ImGui::PopTextWrapPos();
}

static void DrawLiveSection() {
    switch (nav) {
        case Nav::Color: DrawColorTab();  break;
        default:         DrawRunSection(); break;
    }
}

// ---- Render progress (Rendering state) --------------------------------------------------------

// Never reaches the recorded video: RenderFrame captures the scene pass before drawing ImGui.
void DrawRenderingPanel() {
    const float w = ImGui::GetContentRegionAvail().x;
    ImGui::PushTextWrapPos(0.f);

    Widgets::SectionTitle("Rendering");
    if (queueRunningIndex >= 0)
        ImGui::Text("Queue: %d / %d", queueRunningIndex + 1, static_cast<int>(runQueue.size()));
    ImGui::TextUnformatted(ActiveScene.name.c_str());
    ImGui::Spacing();

    char label[64];
    // A data-only entry never sets app.IsRecording(), so track elapsed time via the data-save sample count.
    if (app.IsRecording()) {
        const float recorded = app.RecordedSeconds();
        if (activeRun.lengthSeconds > 0.f) {
            ImGui::Text("%.1f / %.1f seconds rendered", recorded, activeRun.lengthSeconds);
            std::snprintf(label, sizeof(label), "%.0f%%", std::clamp(recorded / activeRun.lengthSeconds, 0.f, 1.f) * 100.f);
            Widgets::ProgressBar(recorded / activeRun.lengthSeconds, ImVec2(w, 0.f), label);
        } else {
            ImGui::Text("%.1f seconds rendered (unlimited length)", recorded);
        }
    } else if (dataRecorder.IsActive()) {
        const float dataSeconds = dataRateActive > 0 ? static_cast<float>(dataSavedFrames) / dataRateActive : 0.f;
        if (activeRun.dataLengthSeconds > 0.f) {
            ImGui::Text("%.1f / %.1f seconds sampled", dataSeconds, activeRun.dataLengthSeconds);
            std::snprintf(label, sizeof(label), "%.0f%%", std::clamp(dataSeconds / activeRun.dataLengthSeconds, 0.f, 1.f) * 100.f);
            Widgets::ProgressBar(dataSeconds / activeRun.dataLengthSeconds, ImVec2(w, 0.f), label);
        } else {
            ImGui::Text("%.1f seconds sampled (unlimited length)", dataSeconds);
        }
    } else if (profileLogger.IsActive()) {
        const float t = static_cast<float>(simTime);
        if (activeRun.profileLengthSeconds > 0.f) {
            ImGui::Text("%.1f / %.1f sim seconds profiled", t, activeRun.profileLengthSeconds);
            std::snprintf(label, sizeof(label), "%.0f%%", std::clamp(t / activeRun.profileLengthSeconds, 0.f, 1.f) * 100.f);
            Widgets::ProgressBar(t / activeRun.profileLengthSeconds, ImVec2(w, 0.f), label);
        } else {
            ImGui::Text("%.1f sim seconds profiled (unlimited length)", t);
        }
    }
    ImGui::Spacing();
    ImGui::TextDisabled("Rendering as fast as possible, straight to video - no live playback follows.");
    ImGui::Spacing();
    if (Widgets::DangerButton("Cancel", ImVec2(w, 0.f))) ReturnToMenu();

    ImGui::PopTextWrapPos();
}

void DrawLeftPanel() {
    if (appState != AppState::Running || nav == Nav::Color) Workspace::SetLeftMinContentWidth(0.f);
    if (Workspace::BeginPanel(Workspace::Side::Left, "##LeftPanel")) {
        switch (appState) {
            case AppState::Menu:      DrawSetupPanel(); break;
            case AppState::Running:
                ImGui::BeginChild("##sectionScroll", ImVec2(0.f, 0.f));
                DrawLiveSection();
                ImGui::EndChild();
                break;
            case AppState::Rendering: DrawRenderingPanel(); break;
        }
    }
    Workspace::EndPanel();
}

// ---- Top bar ----------------------------------------------------------------------------------

// Wordmark with a teal -> violet gradient.
static void DrawWordmark() {
    const char* name = "NEBULARIS";
    const ImVec2 ts = ImGui::CalcTextSize(name);
    const float h = ImGui::GetFrameHeight();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const int v0 = dl->VtxBuffer.Size;
    dl->AddText(ImVec2(p.x, p.y + (h - ts.y) * 0.5f), IM_COL32_WHITE, name);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, v0, dl->VtxBuffer.Size, p, ImVec2(p.x + ts.x, p.y),
                                                  Theme::U32(Theme::Mint), Theme::U32(Theme::Lilac));
    ImGui::Dummy(ImVec2(ts.x, h));
}

static ImVec2 overflowAnchor(0.f, 0.f); // bottom-right of the "..." button, where its menu opens

void DrawTopBarContents() {
    const ImGuiStyle& style = ImGui::GetStyle();
    using Widgets::Icon;
    using Widgets::Tint;

    DrawWordmark();
    ImGui::SameLine();
    {
        bool left = Workspace::IsOpen(Workspace::Side::Left);
        if (Widgets::IconButton("##toggleLeft", Icon::PanelLeft, left)) Workspace::SetOpen(Workspace::Side::Left, !left);
        ImGui::SetItemTooltip("%s the left panel", left ? "Hide" : "Show");
    }

    // Section nav: setup has four sections, a running sim two, a render none.
    if (appState != AppState::Rendering) {
        std::vector<Nav> items;
        std::vector<const char*> labels;
        if (appState == AppState::Menu) {
            items  = { Nav::Scene, Nav::Physics, Nav::Color, Nav::Output };
            labels = { "Scene", "Physics", "Color", "Output" };
        } else {
            items  = { Nav::Run, Nav::Color };
            labels = { "Run", "Color" };
        }
        int sel = 0;
        const auto it = std::find(items.begin(), items.end(), nav);
        if (it == items.end()) nav = items[0]; else sel = static_cast<int>(it - items.begin());
        ImGui::SameLine();
        if (Widgets::Segmented("##nav", labels.data(), static_cast<int>(labels.size()), &sel)) {
            nav = items[sel];
            Workspace::SetOpen(Workspace::Side::Left, true);
        }
    }

    // State chips.
    ImGui::SameLine();
    switch (appState) {
        case AppState::Menu:      Widgets::Chip("SETUP", Theme::Accent); break;
        case AppState::Running:   paused ? Widgets::Chip("PAUSED", Theme::Amber) : Widgets::Chip("RUNNING", Theme::Mint); break;
        case AppState::Rendering: Widgets::Chip("RENDERING", Theme::Coral); break;
    }
    if (simFaulted) { ImGui::SameLine(); Widgets::Chip(appState == AppState::Menu ? "LAST RUN DIVERGED" : "DIVERGED", Theme::Coral); }

    char buf[48];
    if (app.IsRecording()) {
        std::snprintf(buf, sizeof(buf), "REC %.1fs", app.RecordedSeconds());
        ImGui::SameLine(); Widgets::Chip(buf, Theme::Coral);
    }
    if (dataRecorder.IsActive()) {
        const float dataSeconds = dataRateActive > 0 ? static_cast<float>(dataSavedFrames) / dataRateActive : 0.f;
        std::snprintf(buf, sizeof(buf), "DATA %.1fs", dataSeconds);
        ImGui::SameLine(); Widgets::Chip(buf, Theme::Accent);
    }
    if (profileLogger.IsActive()) {
        std::snprintf(buf, sizeof(buf), "PROFILE %.1fs", static_cast<float>(simTime));
        ImGui::SameLine(); Widgets::Chip(buf, Theme::Mint);
    }

    // Right-aligned cluster: transport, then the panel toggle and overflow menu.
    const float bh = ImGui::GetFrameHeight();
    const float sp = style.ItemSpacing.x;
    const float cancelW = appState == AppState::Rendering ? ImGui::CalcTextSize("Cancel").x + style.FramePadding.x * 2.f + 8.f : 0.f;
    const int   buttons = (appState == AppState::Running ? 5 : 0) + 2; // + right toggle + overflow
    const float total = bh * buttons + sp * (buttons - 1) + (cancelW > 0.f ? cancelW + sp : 0.f);
    ImGui::SameLine(ImGui::GetWindowWidth() - total - style.WindowPadding.x);

    if (appState == AppState::Running) {
        if (Widgets::IconButton("##pause", paused ? Icon::Play : Icon::Pause, true, paused ? Tint::Teal : Tint::Violet)) TogglePause();
        ImGui::SetItemTooltip("%s (Space)", paused ? "Resume" : "Pause");
        ImGui::SameLine();
        if (Widgets::IconButton("##step", Icon::Step)) StepOnce();
        ImGui::SetItemTooltip("Step one frame (Right)");
        ImGui::SameLine();
        if (Widgets::IconButton("##stepBig", Icon::StepBig)) StepBig();
        ImGui::SetItemTooltip("Step 10 frames (Left)");
        ImGui::SameLine();
        if (Widgets::IconButton("##restart", Icon::Restart)) RestartSimulation();
        ImGui::SetItemTooltip("Restart the simulation");
        ImGui::SameLine();
        if (Widgets::IconButton("##menu", Icon::Back, false, Tint::Coral)) ReturnToMenu();
        ImGui::SetItemTooltip("Back to setup");
        ImGui::SameLine();
    } else if (appState == AppState::Rendering) {
        if (Widgets::DangerButton("Cancel")) ReturnToMenu();
        ImGui::SameLine();
    }

    {
        bool right = Workspace::IsOpen(Workspace::Side::Right);
        if (Widgets::IconButton("##toggleRight", Icon::PanelRight, right)) Workspace::SetOpen(Workspace::Side::Right, !right);
        ImGui::SetItemTooltip("%s the objects panel", right ? "Hide" : "Show");
    }
    ImGui::SameLine();
    if (Widgets::IconButton("##more", Icon::More)) ImGui::OpenPopup("##overflow");
    const ImVec2 moreMax = ImGui::GetItemRectMax();
    overflowAnchor = moreMax;

    // Overflow menu: rarely needed view options. Its style vars are pushed here because the top
    // bar's own (tight) spacing is still active while this popup is built.
    ImGui::SetNextWindowPos(ImVec2(overflowAnchor.x, overflowAnchor.y + 8.f), ImGuiCond_Always, ImVec2(1.f, 0.f));
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 15.f, 0.f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.f, 14.f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 16.f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10.f, 10.f));
    if (ImGui::BeginPopup("##overflow")) {
        Widgets::Caption("VIEW");
        if (appState == AppState::Running) {
            Widgets::Switch("Show event areas", &showEventAreas);
            if (ActiveScene.boundary.periodicX) Widgets::Switch("Follow flow (camera)", &cameraFollow);
        }
        bool l = Workspace::IsOpen(Workspace::Side::Left), r = Workspace::IsOpen(Workspace::Side::Right);
        if (Widgets::Switch("Left panel", &l))  Workspace::SetOpen(Workspace::Side::Left, l);
        if (Widgets::Switch("Objects panel", &r)) Workspace::SetOpen(Workspace::Side::Right, r);
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(3);
}

// Bottom-center strip while running: the numbers worth glancing at without opening a panel.
void DrawHud() {
    if (appState != AppState::Running) return;
    if (Workspace::BeginHud("##Hud")) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "t = %.2f s", simTime);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(buf);
        ImGui::SameLine();
        std::snprintf(buf, sizeof(buf), "%d particles", static_cast<int>(objects.size()));
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", buf);
        ImGui::SameLine();
        std::snprintf(buf, sizeof(buf), "%.0f fps", profiler.GetStats().fps);
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", buf);
        ImGui::SameLine();
        const float speed = simSpeed.load();
        if (paused) {
            Widgets::Chip("PAUSED", Theme::Amber);
        } else {
            std::snprintf(buf, sizeof(buf), "%.0f%% speed", speed * 100.f);
            Widgets::Chip(buf, speed < 0.97f ? Theme::Coral : Theme::Mint);
        }
    }
    Workspace::EndHud();
}

// Drawn instead of DrawUi() when the worker is stuck in a substep and simMutex can't be taken. Touches no sim state.
void DrawUnresponsiveUi() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove;
    if (ImGui::Begin("##simNotResponding", nullptr, flags)) {
        ImGui::TextColored(Theme::Coral, "Simulation not responding");
        ImGui::TextDisabled("A single substep is taking unusually long. The window stays alive;");
        ImGui::TextDisabled("close it to quit, or wait for the sim to recover.");
    }
    ImGui::End();
}

// The single UI callback: top bar, panels, HUD, then the sim-view overlay, in that order so the
// gizmo's io.WantCaptureMouse already reflects this frame's panels.
void DrawUi() {
    // A different run state or scene means the old selection no longer points at the same event.
    static AppState lastState = AppState::Menu;
    static int      lastScene = -2;
    if (appState != lastState || menuConfig.sceneIndex != lastScene) {
        selectedEvent = -1;
        selectedObstacle = -1;
        selectedGroup = -1;
        lastState = appState;
        lastScene = menuConfig.sceneIndex;
    }

    // Particles start white; color comes only from painted areas/patterns or dynamic coloring.
    {
        Scene& ms = menuConfig.scene;
        ms.particles.circleColor = { 1.f, 1.f, 1.f, 1.f };
        ms.colorPattern.kind = ColorPatternKind::None; // patterns were dropped from the UI
        for (SceneGroup& g : ms.groups) g.customColor = false;
    }

    if (Workspace::BeginTopBar()) DrawTopBarContents();
    Workspace::EndTopBar();

    DrawLeftPanel();
    DrawRightPanel();
    DrawHud();
    DrawSimOverlay(Workspace::ComputeFrame());
}
