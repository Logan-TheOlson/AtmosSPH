#include "ui/Widgets.h"
#include <imgui_internal.h>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <vector>

namespace Widgets {
namespace {
    constexpr float Pi = 3.14159265f;

    ImU32 Col(const ImVec4& c) { return Theme::U32(c); }
    ImU32 Col(const ImVec4& c, float alpha) { return Theme::U32(Theme::WithAlpha(c, alpha)); }
    ImVec4 Brighten(const ImVec4& c, float t) { return Theme::Lerp(c, ImVec4(1.f, 1.f, 1.f, c.w), t); }
    ImVec4 Darken(const ImVec4& c, float t)   { return Theme::Lerp(c, ImVec4(0.f, 0.f, 0.f, c.w), t); }

    // The dropdown header's open-state gradient (teal -> blue, like the reference's "Dropdown Main").
    const ImVec4 DropdownA(0.059f, 0.569f, 0.627f, 1.f);
    const ImVec4 DropdownB(0.165f, 0.443f, 0.855f, 1.f);

    // Glyphs for IconButton, drawn centered on `c` with half-extent `r`.
    void DrawIcon(ImDrawList* dl, Icon icon, ImVec2 c, float r, ImU32 col) {
        const float th = std::max(1.8f, r * 0.2f);
        switch (icon) {
            case Icon::Play:
                dl->AddTriangleFilled(ImVec2(c.x - r * 0.45f, c.y - r * 0.7f), ImVec2(c.x - r * 0.45f, c.y + r * 0.7f),
                                      ImVec2(c.x + r * 0.75f, c.y), col);
                break;
            case Icon::Pause:
                dl->AddRectFilled(ImVec2(c.x - r * 0.62f, c.y - r * 0.68f), ImVec2(c.x - r * 0.12f, c.y + r * 0.68f), col, 2.f);
                dl->AddRectFilled(ImVec2(c.x + r * 0.12f, c.y - r * 0.68f), ImVec2(c.x + r * 0.62f, c.y + r * 0.68f), col, 2.f);
                break;
            case Icon::Step:
                dl->AddTriangleFilled(ImVec2(c.x - r * 0.65f, c.y - r * 0.62f), ImVec2(c.x - r * 0.65f, c.y + r * 0.62f),
                                      ImVec2(c.x + r * 0.35f, c.y), col);
                dl->AddRectFilled(ImVec2(c.x + r * 0.45f, c.y - r * 0.62f), ImVec2(c.x + r * 0.75f, c.y + r * 0.62f), col, 1.5f);
                break;
            case Icon::StepBig:
                dl->AddTriangleFilled(ImVec2(c.x - r * 0.85f, c.y - r * 0.55f), ImVec2(c.x - r * 0.85f, c.y + r * 0.55f),
                                      ImVec2(c.x - r * 0.1f, c.y), col);
                dl->AddTriangleFilled(ImVec2(c.x - r * 0.15f, c.y - r * 0.55f), ImVec2(c.x - r * 0.15f, c.y + r * 0.55f),
                                      ImVec2(c.x + r * 0.6f, c.y), col);
                dl->AddRectFilled(ImVec2(c.x + r * 0.68f, c.y - r * 0.55f), ImVec2(c.x + r * 0.92f, c.y + r * 0.55f), col, 1.5f);
                break;
            case Icon::Restart: {
                const float rr = r * 0.7f;
                dl->PathArcTo(c, rr, -Pi * 0.35f, Pi * 1.5f, 24);
                dl->PathStroke(col, 0, th);
                // Arrow head at the arc's start, pointing along the direction of travel.
                const ImVec2 tip(c.x + std::cos(-Pi * 0.35f) * rr, c.y + std::sin(-Pi * 0.35f) * rr);
                dl->AddTriangleFilled(ImVec2(tip.x - r * 0.1f, tip.y - r * 0.55f), ImVec2(tip.x + r * 0.55f, tip.y + r * 0.2f),
                                      ImVec2(tip.x - r * 0.5f, tip.y + r * 0.3f), col);
                break;
            }
            case Icon::Back:
                dl->AddLine(ImVec2(c.x + r * 0.7f, c.y), ImVec2(c.x - r * 0.6f, c.y), col, th);
                dl->AddLine(ImVec2(c.x - r * 0.6f, c.y), ImVec2(c.x - r * 0.05f, c.y - r * 0.55f), col, th);
                dl->AddLine(ImVec2(c.x - r * 0.6f, c.y), ImVec2(c.x - r * 0.05f, c.y + r * 0.55f), col, th);
                break;
            case Icon::More:
                for (int i = -1; i <= 1; i++) dl->AddCircleFilled(ImVec2(c.x + i * r * 0.62f, c.y), r * 0.17f, col);
                break;
            case Icon::ChevronLeft:
                dl->AddLine(ImVec2(c.x + r * 0.25f, c.y - r * 0.55f), ImVec2(c.x - r * 0.3f, c.y), col, th);
                dl->AddLine(ImVec2(c.x - r * 0.3f, c.y), ImVec2(c.x + r * 0.25f, c.y + r * 0.55f), col, th);
                break;
            case Icon::ChevronRight:
                dl->AddLine(ImVec2(c.x - r * 0.25f, c.y - r * 0.55f), ImVec2(c.x + r * 0.3f, c.y), col, th);
                dl->AddLine(ImVec2(c.x + r * 0.3f, c.y), ImVec2(c.x - r * 0.25f, c.y + r * 0.55f), col, th);
                break;
            case Icon::PanelLeft:
            case Icon::PanelRight: {
                const ImVec2 a(c.x - r * 0.8f, c.y - r * 0.65f), b(c.x + r * 0.8f, c.y + r * 0.65f);
                dl->AddRect(a, b, col, r * 0.22f, 0, th * 0.8f);
                if (icon == Icon::PanelLeft)
                    dl->AddRectFilled(ImVec2(a.x, a.y), ImVec2(a.x + (b.x - a.x) * 0.38f, b.y), col, r * 0.22f,
                                      ImDrawFlags_RoundCornersLeft);
                else
                    dl->AddRectFilled(ImVec2(b.x - (b.x - a.x) * 0.38f, a.y), ImVec2(b.x, b.y), col, r * 0.22f,
                                      ImDrawFlags_RoundCornersRight);
                break;
            }
            case Icon::Close:
                dl->AddLine(ImVec2(c.x - r * 0.55f, c.y - r * 0.55f), ImVec2(c.x + r * 0.55f, c.y + r * 0.55f), col, th);
                dl->AddLine(ImVec2(c.x - r * 0.55f, c.y + r * 0.55f), ImVec2(c.x + r * 0.55f, c.y - r * 0.55f), col, th);
                break;
        }
    }

    // Y of the top of each open Dropdown body's left rail, innermost last (dropdowns may nest).
    std::vector<float> g_railTop;
    std::vector<float> g_railX;
}

// ---- Drawing helpers ---------------------------------------------------------------------------

void FillGradient(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c0, ImU32 c1, float rounding, ImDrawFlags flags, bool horizontal) {
    // The gradient helper keeps each vertex's alpha, so fill with the first color's alpha (the
    // antialiasing fringe vertices are already transparent) and let the helper swap in the colors.
    const ImU32 base = (c0 & IM_COL32_A_MASK) | 0x00FFFFFF;
    const int v0 = dl->VtxBuffer.Size;
    dl->AddRectFilled(a, b, base, rounding, flags);
    const ImVec2 g0 = a, g1 = horizontal ? ImVec2(b.x, a.y) : ImVec2(a.x, b.y);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, v0, dl->VtxBuffer.Size, g0, g1,
                                                  (c0 & IM_COL32_A_MASK) ? (c0 | IM_COL32_A_MASK) : c0,
                                                  (c1 & IM_COL32_A_MASK) ? (c1 | IM_COL32_A_MASK) : c1);
}

void GradientColors(Tint t, ImVec4& c0, ImVec4& c1) {
    switch (t) {
        case Tint::Teal:   c0 = Theme::Teal;   c1 = Theme::Mint;  break;
        case Tint::Violet: c0 = Theme::Violet; c1 = Theme::Lilac; break;
        case Tint::Coral:  c0 = Theme::Coral;  c1 = ImVec4(1.f, 0.58f, 0.42f, 1.f); break;
    }
}

// ---- Text / labels -----------------------------------------------------------------------------

void Chip(const char* text, const ImVec4& color) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 pad(10.f, 3.f);
    const ImVec2 ts  = ImGui::CalcTextSize(text);
    const ImVec2 size(ts.x + pad.x * 2.f, ts.y + pad.y * 2.f);
    // Occupies a full frame-height cell so it lines up with neighboring buttons.
    const float  cell = std::max(size.y, ImGui::GetFrameHeight());
    ImVec2 pos = ImGui::GetCursorScreenPos();
    pos.y += (cell - size.y) * 0.5f;
    dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), Col(color, 0.18f), size.y * 0.5f);
    dl->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), Col(color, 0.55f), size.y * 0.5f, 0, 1.f);
    dl->AddText(ImVec2(pos.x + pad.x, pos.y + pad.y), Col(color), text);
    ImGui::Dummy(ImVec2(size.x, cell));
}

void Caption(const char* text) {
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, Theme::TextDim);
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
}

void HelpMarker(const char* help) {
    const float s = ImGui::GetFrameHeight() * 0.8f;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::PushID(help);
    ImGui::InvisibleButton("##help", ImVec2(s, s));
    ImGui::PopID();
    const bool hov = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 c(p.x + s * 0.5f, p.y + s * 0.5f);
    const ImVec4 col = hov ? Theme::Lilac : Theme::Violet;
    dl->AddCircle(c, s * 0.46f, Col(col), 0, 1.6f);
    const ImVec2 ts = ImGui::CalcTextSize("?");
    dl->AddText(ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), Col(col), "?");
    if (hov && help) {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 22.f);
        ImGui::TextUnformatted(help);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

void SectionTitle(const char* title, const char* help) {
    const float avail = ImGui::GetContentRegionAvail().x;
    const float startX = ImGui::GetCursorPosX();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(title);
    if (help) {
        ImGui::SameLine(startX + avail - ImGui::GetFrameHeight() * 0.8f);
        HelpMarker(help);
    }
}

void Stat(const char* label, const char* value, const ImVec4* valueColor) {
    // Never wrap: a row that doesn't fit would flip between one and two lines as the value changes.
    ImGui::PushTextWrapPos(-1.f);
    ImGui::TextUnformatted(label);
    ImGui::SameLine();
    const float valueW = ImGui::CalcTextSize(value).x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(ImGui::GetContentRegionAvail().x - valueW, 0.f));
    if (valueColor) ImGui::TextColored(*valueColor, "%s", value);
    else            ImGui::TextUnformatted(value);
    ImGui::PopTextWrapPos();
}

float StatRowWidth(const char* label, const char* value) {
    return ImGui::CalcTextSize(label).x + ImGui::CalcTextSize(value).x + ImGui::GetFontSize() * 1.5f;
}

// ---- Buttons -----------------------------------------------------------------------------------

bool GradientButton(const char* label, const ImVec2& size, Tint tint) {
    const ImGuiStyle& st = ImGui::GetStyle();
    const ImVec2 ts = ImGui::CalcTextSize(label, nullptr, true);
    const ImVec2 sz = ImGui::CalcItemSize(size, ts.x + st.FramePadding.x * 2.f + 8.f, ImGui::GetFrameHeight());
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool pressed = ImGui::InvisibleButton(label, sz);
    const bool hov = ImGui::IsItemHovered(), act = ImGui::IsItemActive();

    ImVec4 c0, c1;
    GradientColors(tint, c0, c1);
    if (act)      { c0 = Darken(c0, 0.18f);   c1 = Darken(c1, 0.18f); }
    else if (hov) { c0 = Brighten(c0, 0.14f); c1 = Brighten(c1, 0.14f); }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float r = std::min(st.FrameRounding, sz.y * 0.5f);
    const ImVec2 q(p.x + sz.x, p.y + sz.y);
    FillGradient(dl, p, q, Col(c0), Col(c1), r);
    dl->AddRect(p, q, Col(Brighten(c0, 0.35f), 0.45f), r, 0, 1.f);

    const ImVec4 textCol = tint == Tint::Violet ? ImVec4(1.f, 1.f, 1.f, 1.f) : Theme::Panel;
    const char* end = std::strstr(label, "##");
    const ImVec2 tsz = ImGui::CalcTextSize(label, end);
    dl->PushClipRect(p, q, true);
    dl->AddText(ImVec2(p.x + (sz.x - tsz.x) * 0.5f, p.y + (sz.y - tsz.y) * 0.5f), Col(textCol), label, end);
    dl->PopClipRect();
    return pressed;
}

static bool OutlineButtonImpl(const char* label, const ImVec2& size, const ImVec4& edge) {
    const ImGuiStyle& st = ImGui::GetStyle();
    const ImVec2 ts = ImGui::CalcTextSize(label, nullptr, true);
    const ImVec2 sz = ImGui::CalcItemSize(size, ts.x + st.FramePadding.x * 2.f + 8.f, ImGui::GetFrameHeight());
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool pressed = ImGui::InvisibleButton(label, sz);
    const bool hov = ImGui::IsItemHovered(), act = ImGui::IsItemActive();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float r = std::min(st.FrameRounding, sz.y * 0.5f);
    const ImVec2 q(p.x + sz.x, p.y + sz.y);
    dl->AddRectFilled(p, q, Col(act ? edge : Theme::Panel, act ? 0.35f : (hov ? 0.55f : 0.40f)), r);
    dl->AddRectFilled(p, q, Col(edge, hov ? 0.20f : 0.08f), r);
    dl->AddRect(p, q, Col(edge, hov ? 1.f : 0.75f), r, 0, 1.4f);

    const char* end = std::strstr(label, "##");
    const ImVec2 tsz = ImGui::CalcTextSize(label, end);
    dl->PushClipRect(p, q, true);
    dl->AddText(ImVec2(p.x + (sz.x - tsz.x) * 0.5f, p.y + (sz.y - tsz.y) * 0.5f), Col(Theme::Text), label, end);
    dl->PopClipRect();
    return pressed;
}

bool OutlineButton(const char* label, const ImVec2& size) { return OutlineButtonImpl(label, size, Theme::Teal); }
bool DangerButton(const char* label, const ImVec2& size)  { return OutlineButtonImpl(label, size, Theme::Coral); }

bool IconButton(const char* id, Icon icon, bool active, Tint tint, float size) {
    const float s = size > 0.f ? size : ImGui::GetFrameHeight();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool pressed = ImGui::InvisibleButton(id, ImVec2(s, s));
    const bool hov = ImGui::IsItemHovered(), act = ImGui::IsItemActive();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 q(p.x + s, p.y + s);
    const float r = s * 0.3f;
    ImVec4 c0, c1;
    GradientColors(tint, c0, c1);
    ImU32 glyph;
    if (active) {
        FillGradient(dl, p, q, Col(act ? Darken(c0, 0.15f) : (hov ? Brighten(c0, 0.12f) : c0)),
                     Col(act ? Darken(c1, 0.15f) : (hov ? Brighten(c1, 0.12f) : c1)), r);
        glyph = Col(tint == Tint::Violet ? ImVec4(1.f, 1.f, 1.f, 1.f) : Theme::Panel);
    } else {
        dl->AddRectFilled(p, q, Col(Theme::Field, hov ? 0.95f : 0.55f), r);
        dl->AddRect(p, q, Col(c0, act ? 1.f : (hov ? 0.9f : 0.55f)), r, 0, 1.4f);
        glyph = Col(hov ? Brighten(c0, 0.3f) : c0);
    }
    DrawIcon(dl, icon, ImVec2(p.x + s * 0.5f, p.y + s * 0.5f), s * 0.3f, glyph);
    return pressed;
}

// ---- Selection / toggles -----------------------------------------------------------------------

bool Segmented(const char* id, const char* const* labels, int count, int* selected, float width) {
    if (count <= 0) return false;
    const float h = ImGui::GetFrameHeight();
    const float padX = ImGui::GetStyle().FramePadding.x * 1.5f;
    float total = 0.f;
    std::vector<float> w(count);
    for (int i = 0; i < count; i++) {
        w[i] = ImGui::CalcTextSize(labels[i]).x + padX * 2.f;
        total += w[i];
    }
    if (width != 0.f) {
        const float target = width < 0.f ? ImGui::GetContentRegionAvail().x : width;
        // Equal segments when the width is fixed; keeps long labels from shifting the layout.
        total = std::max(target, 1.f);
        for (int i = 0; i < count; i++) w[i] = total / count;
    }

    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::PushID(id);
    int hovered = -1;
    bool changed = false;
    float x = origin.x;
    for (int i = 0; i < count; i++) {
        ImGui::SetCursorScreenPos(ImVec2(x, origin.y));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##seg", ImVec2(w[i], h)) && *selected != i) { *selected = i; changed = true; }
        if (ImGui::IsItemHovered()) hovered = i;
        ImGui::PopID();
        x += w[i];
    }
    ImGui::PopID();
    ImGui::SetCursorScreenPos(origin);
    ImGui::Dummy(ImVec2(total, h));

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 end(origin.x + total, origin.y + h);
    dl->AddRectFilled(origin, end, Col(Theme::Panel, 0.75f), h * 0.5f);
    dl->AddRect(origin, end, Col(Theme::Border), h * 0.5f, 0, 1.2f);
    x = origin.x;
    for (int i = 0; i < count; i++) {
        const ImVec2 a(x + 2.f, origin.y + 2.f), b(x + w[i] - 2.f, origin.y + h - 2.f);
        const bool sel = i == *selected;
        if (sel) {
            FillGradient(dl, a, b, Col(Theme::Teal), Col(Theme::Mint), (h - 4.f) * 0.5f);
        } else if (i == hovered) {
            dl->AddRectFilled(a, b, Col(Theme::Teal, 0.14f), (h - 4.f) * 0.5f);
        }
        const ImVec2 ts = ImGui::CalcTextSize(labels[i]);
        dl->AddText(ImVec2(x + (w[i] - ts.x) * 0.5f, origin.y + (h - ts.y) * 0.5f),
                    Col(sel ? Theme::Panel : (i == hovered ? Theme::Text : Theme::TextDim)), labels[i]);
        x += w[i];
    }
    return changed;
}

bool Toggle(const char* id, bool* value) {
    const float h = ImGui::GetFrameHeight() * 0.78f;
    const float w = h * 1.9f;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool pressed = ImGui::InvisibleButton(id, ImVec2(w, h));
    if (pressed) *value = !*value;
    const bool hov = ImGui::IsItemHovered();

    // Animate the knob toward its target; keyed by the widget's ID so it survives frames.
    ImGuiStorage* st = ImGui::GetStateStorage();
    const ImGuiID key = ImGui::GetItemID();
    float& t = *st->GetFloatRef(key, *value ? 1.f : 0.f);
    const float target = *value ? 1.f : 0.f;
    t += (target - t) * std::min(1.f, ImGui::GetIO().DeltaTime * 16.f);
    if (std::fabs(target - t) < 0.003f) t = target;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 q(p.x + w, p.y + h);
    const float r = h * 0.5f;
    if (t > 0.001f) {
        // "On": teal gradient, fading in over the violet "off" track.
        dl->AddRectFilled(p, q, Col(Theme::Violet, hov ? 0.55f : 0.42f), r);
        FillGradient(dl, p, q, Col(Theme::Teal, t * (hov ? 1.f : 0.95f)), Col(Theme::Mint, t * (hov ? 1.f : 0.95f)), r);
    } else {
        dl->AddRectFilled(p, q, Col(Theme::Violet, hov ? 0.55f : 0.42f), r);
    }
    dl->AddRect(p, q, Col(Theme::Lilac, 0.30f * (1.f - t) + 0.05f), r, 0, 1.f);
    const float pad = h * 0.14f;
    const float kr = r - pad;
    const float kx = p.x + r + (w - h) * t;
    dl->AddCircleFilled(ImVec2(kx, p.y + r), kr, Col(ImVec4(0.95f, 0.96f, 1.f, 1.f)));
    return pressed;
}

bool Switch(const char* label, bool* value) {
    const float avail = ImGui::GetContentRegionAvail().x;
    const float frameH = ImGui::GetFrameHeight();
    const float toggleW = frameH * 0.78f * 1.9f;
    const float toggleH = frameH * 0.78f;
    const float startX = ImGui::GetCursorPosX();
    const float startY = ImGui::GetCursorPosY();

    ImGui::PushID(label);
    ImGui::AlignTextToFramePadding();
    ImGui::PushTextWrapPos(startX + avail - toggleW - ImGui::GetStyle().ItemSpacing.x);
    const char* end = std::strstr(label, "##");
    ImGui::TextUnformatted(label, end);
    ImGui::PopTextWrapPos();
    const float endY = ImGui::GetCursorPosY();
    // Clicking the label toggles too.
    bool changed = false;
    const ImVec2 itemMin = ImGui::GetItemRectMin(), itemMax = ImGui::GetItemRectMax();
    const bool disabled = (ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled) != 0;
    if (!disabled && ImGui::IsMouseHoveringRect(itemMin, itemMax) && ImGui::IsWindowHovered() && ImGui::IsMouseClicked(0)) {
        *value = !*value;
        changed = true;
    }
    ImGui::SetCursorPos(ImVec2(startX + avail - toggleW, startY + std::max(0.f, (frameH - toggleH) * 0.5f)));
    changed |= Toggle("##toggle", value);
    ImGui::SetCursorPosY(std::max(endY, ImGui::GetCursorPosY()));
    ImGui::Dummy(ImVec2(0.f, 0.f)); // commits the cursor move so the parent window grows correctly
    ImGui::PopID();
    return changed;
}

// ---- Value inputs ------------------------------------------------------------------------------

bool Slider(const char* label, float* v, float vMin, float vMax, const char* format, ImGuiSliderFlags flags) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->ChannelsSplit(2);
    dl->ChannelsSetCurrent(1);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.f, 0.f, 0.f, 0.f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.f, 0.f, 0.f, 0.f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0.f, 0.f, 0.f, 0.f));
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImVec4(0.f, 0.f, 0.f, 0.f));
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImVec4(0.f, 0.f, 0.f, 0.f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.f);
    const bool changed = ImGui::SliderFloat(label, v, vMin, vMax, format, flags);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(5);
    const bool hov = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();

    dl->ChannelsSetCurrent(0);
    const float h = b.y - a.y;
    const float r = std::min(ImGui::GetStyle().FrameRounding, h * 0.5f);
    float t = 0.f;
    if (vMax != vMin) {
        if ((flags & ImGuiSliderFlags_Logarithmic) && vMin > 0.f && vMax > 0.f && *v > 0.f)
            t = std::log(*v / vMin) / std::log(vMax / vMin);
        else
            t = (*v - vMin) / (vMax - vMin);
    }
    t = std::clamp(t, 0.f, 1.f);
    dl->AddRectFilled(a, b, Col(Theme::Field, hov ? 1.f : 0.85f), r);
    const float fillW = std::max((b.x - a.x) * t, h * 0.9f);
    const ImVec2 fb(std::min(a.x + fillW, b.x), b.y);
    FillGradient(dl, a, fb, Col(Theme::Teal, 0.85f), Col(Theme::Mint, 0.85f), r);
    dl->AddCircleFilled(ImVec2(fb.x - h * 0.5f, a.y + h * 0.5f), h * (act ? 0.2f : 0.15f), Col(ImVec4(1.f, 1.f, 1.f, 0.95f)));
    dl->AddRect(a, b, Col(hov || act ? Theme::Teal : Theme::Border, hov || act ? 0.8f : 1.f), r, 0, 1.f);
    dl->ChannelsMerge();
    return changed;
}

void ProgressBar(float fraction, const ImVec2& size, const char* overlay) {
    const ImVec2 sz = ImGui::CalcItemSize(size, 0.f, ImGui::GetFrameHeight() * 0.75f);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const ImVec2 q(p.x + sz.x, p.y + sz.y);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float r = sz.y * 0.5f;
    dl->AddRectFilled(p, q, Col(Theme::Field, 0.9f), r);
    const float f = std::clamp(fraction, 0.f, 1.f);
    if (f > 0.f) {
        const float w = std::max(sz.x * f, sz.y);
        FillGradient(dl, p, ImVec2(std::min(p.x + w, q.x), q.y), Col(Theme::Teal), Col(Theme::Mint), r);
    }
    dl->AddRect(p, q, Col(Theme::Border), r, 0, 1.f);
    if (overlay) {
        const ImVec2 ts = ImGui::CalcTextSize(overlay);
        dl->AddText(ImVec2(p.x + (sz.x - ts.x) * 0.5f, p.y + (sz.y - ts.y) * 0.5f), Col(Theme::Text), overlay);
    }
    ImGui::Dummy(sz);
}

// ---- Dropdowns ---------------------------------------------------------------------------------

bool Dropdown(const char* label, bool defaultOpen) {
    ImGuiStorage* st = ImGui::GetStateStorage();
    const ImGuiID id = ImGui::GetID(label);
    bool open = st->GetBool(id, defaultOpen);

    const float h = ImGui::GetFrameHeight() * 1.08f;
    const float w = ImGui::GetContentRegionAvail().x;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    if (ImGui::InvisibleButton(label, ImVec2(w, h))) {
        open = !open;
        st->SetBool(id, open);
    }
    const bool hov = ImGui::IsItemHovered();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 q(p.x + w, p.y + h);
    const float r = std::min(ImGui::GetStyle().FrameRounding, h * 0.5f);
    if (open) {
        FillGradient(dl, p, q, Col(hov ? Brighten(DropdownA, 0.1f) : DropdownA), Col(hov ? Brighten(DropdownB, 0.1f) : DropdownB), r);
    } else {
        dl->AddRectFilled(p, q, Col(hov ? Theme::FieldHov : Theme::PanelAlt, 0.95f), r);
        dl->AddRect(p, q, Col(hov ? Theme::Teal : Theme::Border, hov ? 0.7f : 1.f), r, 0, 1.f);
    }
    const char* end = std::strstr(label, "##");
    const ImVec2 ts = ImGui::CalcTextSize(label, end);
    dl->AddText(ImVec2(p.x + ImGui::GetStyle().FramePadding.x + 4.f, p.y + (h - ts.y) * 0.5f),
                Col(open ? ImVec4(1.f, 1.f, 1.f, 1.f) : Theme::Text), label, end);
    // Chevron: down when closed, up when open.
    const ImVec2 c(q.x - h * 0.5f - 2.f, p.y + h * 0.5f);
    const float cr = h * 0.17f;
    const ImU32 cc = Col(open ? ImVec4(1.f, 1.f, 1.f, 1.f) : Theme::TextDim);
    const float dir = open ? -1.f : 1.f;
    dl->AddLine(ImVec2(c.x - cr * 1.5f, c.y - dir * cr * 0.7f), ImVec2(c.x, c.y + dir * cr * 0.8f), cc, 2.f);
    dl->AddLine(ImVec2(c.x, c.y + dir * cr * 0.8f), ImVec2(c.x + cr * 1.5f, c.y - dir * cr * 0.7f), cc, 2.f);

    if (!open) return false;
    g_railTop.push_back(q.y + 6.f);
    g_railX.push_back(p.x + 7.f);
    ImGui::PushID(id);
    ImGui::BeginGroup();
    ImGui::Indent(16.f);
    ImGui::Dummy(ImVec2(0.f, 0.f)); // keeps the first row below the header with the usual spacing
    return true;
}

void EndDropdown() {
    ImGui::Unindent(16.f);
    ImGui::EndGroup();
    if (!g_railTop.empty()) {
        const float top = g_railTop.back(), x = g_railX.back();
        g_railTop.pop_back();
        g_railX.pop_back();
        const float bottom = ImGui::GetItemRectMax().y;
        if (bottom > top)
            ImGui::GetWindowDrawList()->AddLine(ImVec2(x, top), ImVec2(x, bottom), Col(Theme::Teal, 0.35f), 2.f);
    }
    ImGui::PopID();
}

} // namespace Widgets
