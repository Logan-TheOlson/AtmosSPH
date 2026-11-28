#pragma once
#include <filesystem>

// Where the app keeps what it writes (presets/, recordings/, data/) and looks for a bundled ffmpeg.
// Normally the executable's folder. Inside an AppImage the executable sits in a read-only mount,
// so this is the folder containing the .AppImage file instead.
std::filesystem::path AppDir();
// Folder holding the executable itself (a bundled ffmpeg lives here).
std::filesystem::path ExeDir();
