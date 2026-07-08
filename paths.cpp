#include "paths.hpp"

#include <filesystem>

namespace
{
void CreateDir(const std::filesystem::path& path)
{
    std::filesystem::create_directories(path);
}
} // namespace

void paths::EnsureDataDirectories()
{
    CreateDir(kDataRoot);
    CreateDir(kAssetsRoot);
    CreateDir(kImages);
    CreateDir(kMusic);
    CreateDir(kSounds);
    CreateDir(kFonts);
}
