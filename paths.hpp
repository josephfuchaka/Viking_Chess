#pragma once

namespace paths
{
inline constexpr const char* kDataRoot   = "data";
inline constexpr const char* kAssetsRoot = "data/assets";
inline constexpr const char* kImages     = "data/assets/images";
inline constexpr const char* kMusic      = "data/assets/music";
inline constexpr const char* kSounds     = "data/assets/sounds";
inline constexpr const char* kFonts      = "data/assets/fonts";
inline constexpr const char* kDatabase   = "data/viking_chess.db";

void EnsureDataDirectories();
} // namespace paths
