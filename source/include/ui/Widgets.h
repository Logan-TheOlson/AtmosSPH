#pragma once
#include "ui/Theme.h"
#include <imgui.h>
#include <cfloat>

// Custom-drawn widgets for the glass UI (implemented in ui/Widgets.cpp). They follow ImGui's
// conventions: they take an ID/label, advance the layout cursor and return true on interaction.
namespace Widgets {
    enum class Tint { Teal, Violet, Coral };
    enum class Icon { Play, Pause, Step, StepBig, Restart, Back, More, ChevronLeft, ChevronRight,
                      PanelLeft, PanelRight, Close };

    // ---- Drawing helpers -------------------------------------------------------------------------
    // Rounded rect filled with a left-to-right (or top-to-bottom) two-color gradient.
    void FillGradient(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c0, ImU32 c1, float rounding,
                      ImDrawFlags flags = 0, bool horizontal = true);
    void GradientColors(Tint t, ImVec4& c0, ImVec4& c1);

    // ---- Text / labels ---------------------------------------------------------------------------
    // A rounded, tinted pill with text, drawn inline (advances the layout cursor like a button).
    void Chip(const char* text, const ImVec4& color);
    // Small dim caption above a group of fields.
    void Caption(const char* text);
    // A section title with an optional "?" that shows `help` as a tooltip (help may be null).
    void SectionTitle(const char* title, const char* help = nullptr);
    // Round "?" marker (like the reference) with a tooltip; draws inline.
    void HelpMarker(const char* help);
    // Left label, right-aligned value (stats, readouts).
    void Stat(const char* label, const char* value, const ImVec4* valueColor = nullptr);
    float StatRowWidth(const char* label, const char* value); // width a Stat row needs to avoid wrapping

    // ---- Buttons ---------------------------------------------------------------------------------
    // Gradient-filled button. size.x == 0 fits the label, < 0 fills the remaining width.
    bool GradientButton(const char* label, const ImVec2& size = ImVec2(0.f, 0.f), Tint tint = Tint::Teal);
    inline bool PrimaryButton(const char* label, const ImVec2& size = ImVec2(0.f, 0.f)) { return GradientButton(label, size, Tint::Teal); }
    inline bool SecondaryButton(const char* label, const ImVec2& size = ImVec2(0.f, 0.f)) { return GradientButton(label, size, Tint::Violet); }
    // Dark button with a thin teal outline ("Normal" in the reference).
    bool OutlineButton(const char* label, const ImVec2& size = ImVec2(0.f, 0.f));
    // Tinted outline button for destructive actions.
    bool DangerButton(const char* label, const ImVec2& size = ImVec2(0.f, 0.f));
    // Square icon button; `active` fills it with the tint's gradient. size 0 = frame height.
    bool IconButton(const char* id, Icon icon, bool active = false, Tint tint = Tint::Teal, float size = 0.f);

    // ---- Selection / toggles ---------------------------------------------------------------------
    // Pill-shaped segmented control. width 0 sizes to the labels, < 0 fills the remaining width.
    bool Segmented(const char* id, const char* const* labels, int count, int* selected, float width = 0.f);
    // On/off switch alone (no label).
    bool Toggle(const char* id, bool* value);
    // Label on the left (wrapping if long), switch on the right edge.
    bool Switch(const char* label, bool* value);

    // ---- Value inputs ----------------------------------------------------------------------------
    // Drop-in for ImGui::SliderFloat: a rounded track with a gradient fill, value text over it.
    bool Slider(const char* label, float* v, float vMin, float vMax, const char* format = "%.2f",
                ImGuiSliderFlags flags = 0);
    // Gradient progress bar; overlay may be null.
    void ProgressBar(float fraction, const ImVec2& size = ImVec2(-FLT_MIN, 0.f), const char* overlay = nullptr);

    // ---- Dropdowns -------------------------------------------------------------------------------
    // Collapsible section with a gradient header when open. Open state is remembered per ID.
    // `if (Dropdown("Advanced")) { ...; EndDropdown(); }`
    bool Dropdown(const char* label, bool defaultOpen = false);
    void EndDropdown();
}
