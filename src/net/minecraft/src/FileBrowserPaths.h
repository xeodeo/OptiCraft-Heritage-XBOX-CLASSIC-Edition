#pragma once

#include <string>
#include <vector>

// From erluza 574be913: path helpers for the in-game file browser used by
// PS2 world import so players can pick .ochworld/.zip files from anywhere on USB.
namespace FileBrowserPaths
{
    std::string baseName(const std::string &path);
    std::string parentPath(const std::string &path);
    bool hasAcceptedExtension(const std::string &name, const std::vector<std::string> &extensions);
}
