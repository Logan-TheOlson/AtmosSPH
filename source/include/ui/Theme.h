#pragma once
#include <imgui.h>

// Shared UI palette: Style::Apply (ui/Style.cpp) builds ImGui's style from these, and the widgets,
// panels and gizmos use the same values for their accents. Dark navy glass with two gradient
// families: teal -> mint (primary / "on") and violet -> lilac (secondary / highlight).
namespace Theme {
    // Surfaces
    inline const ImVec4 Canvas   (0.114f, 0.133f, 0.173f, 1.f); // #1d222c — sim view clear color (scene default)
    inline const ImVec4 Panel    (0.071f, 0.094f, 0.161f, 1.f); // #121829 — glass panel base
    inline const ImVec4 PanelAlt (0.102f, 0.133f, 0.235f, 1.f); // #1a223c — cards, popups, dropdown bodies
    inline const ImVec4 Field    (0.137f, 0.173f, 0.294f, 1.f); // #232c4b — inputs, idle buttons
    inline const ImVec4 FieldHov (0.176f, 0.224f, 0.376f, 1.f); // #2d3960
    inline const ImVec4 Border   (0.620f, 0.700f, 1.000f, 0.16f); // hairline outlines on glass

    // Primary gradient: teal -> mint
    inline const ImVec4 Teal     (0.122f, 0.780f, 0.800f, 1.f); // #1fc7cc
    inline const ImVec4 Mint     (0.114f, 0.914f, 0.659f, 1.f); // #1de9a8
    // Secondary gradient: violet -> lilac
    inline const ImVec4 Violet   (0.482f, 0.361f, 1.000f, 1.f); // #7b5cff
    inline const ImVec4 Lilac    (0.655f, 0.545f, 0.980f, 1.f); // #a78bfa

    // Aliases kept for the panels/gizmos: Accent is the primary (teal) family.
    inline const ImVec4 Accent   = Teal;
    inline const ImVec4 AccentHov(0.286f, 0.875f, 0.890f, 1.f);
    inline const ImVec4 AccentAct(0.075f, 0.620f, 0.650f, 1.f);

    inline const ImVec4 Amber    (1.000f, 0.706f, 0.329f, 1.f); // #ffb454 — one-shot events, paused
    inline const ImVec4 Coral    (1.000f, 0.420f, 0.478f, 1.f); // #ff6b7a — recording / destructive
    inline const ImVec4 Text     (0.902f, 0.925f, 0.980f, 1.f); // #e6ecfa
    inline const ImVec4 TextDim  (0.545f, 0.600f, 0.741f, 1.f); // #8b99bd

    inline ImVec4 WithAlpha(ImVec4 c, float a) { c.w = a; return c; }
    inline ImU32  U32(const ImVec4& c)         { return ImGui::ColorConvertFloat4ToU32(c); }
    inline ImVec4 Lerp(const ImVec4& a, const ImVec4& b, float t) {
        return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
    }
}
