#pragma once
#include <imgui.h>

// The fixed glass layout around the sim view: a floating top bar, a left and a right glass panel
// (each collapsible) and a bottom-center HUD. Nothing docks or persists; every window is placed by
// code each frame from the viewport size, and the sim view fills whatever the open panels leave.
namespace Workspace {
    enum class Side { Left, Right };

    struct Frame {
        // The free area for the sim view, in ImGui points.
        ImVec2 centerMin, centerMax;
    };

    // Whether a side panel is expanded. Collapsing one gives the sim view its space.
    bool IsOpen(Side side);
    void SetOpen(Side side, bool open);
    // Minimum left-panel content width (px) requested by the panel's own widgets; 0 = none.
    // Applied on the next frame.
    void SetLeftMinContentWidth(float w);

    // The free central area for the current panel state. Valid any time during a frame.
    Frame ComputeFrame();

    // The top bar is a window the caller fills: `if (BeginTopBar()) { ... } EndTopBar();`
    // (EndTopBar is always required.)
    bool BeginTopBar();
    void EndTopBar();

    // A side panel: `if (BeginPanel(Side::Left, "##left")) { ... } EndPanel();` BeginPanel returns
    // false (and EndPanel must still be called) while the panel is collapsed.
    bool BeginPanel(Side side, const char* id);
    void EndPanel();

    // Small floating strip at the bottom-center of the free area (live stats, render progress).
    bool BeginHud(const char* id);
    void EndHud();
}
