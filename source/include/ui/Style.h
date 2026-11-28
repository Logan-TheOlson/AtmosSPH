#pragma once

namespace Style {
    // Builds ImGui's style (rounding, spacing, colors) from ui/Theme.h. Call once after
    // ImGui::CreateContext(), before loading fonts.
    void Apply();
}
