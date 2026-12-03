#pragma once

#include <cstdint>
#include <string>
#include <vector>

// From erluza 574be913: a world package is a ZIP archive (.ochworld or .zip)
// whose payload is one Minecraft Java save. level.dat is the mandatory marker
// that separates a world from a mod or texture pack. An optional world.info
// supplies display metadata and may declare type=world explicitly.
struct WorldPackInfo
{
    std::string filePath;
    std::string fileName;
    std::string name;
    std::string author;
    std::string version;
    std::string description;
    std::string levelName;
    std::string rootPrefix; // internal directory that contains level.dat; "" for the archive root
    std::string error;
    int saveVersion = 0;
    std::int64_t archiveSize = 0;
    std::int64_t worldBytes = 0;
    bool valid = false;
};

namespace WorldPackReader
{
    // Directories checked for .ochworld / .zip packages. The first entries are
    // the platform's real data directories, so impworlds lives next to mods and
    // texturepacks instead of in an arbitrary working directory.
    std::vector<std::string> importDirectories(const std::string& dataDir);

    // Creates the writable impworlds directories. Safe to call on every boot.
    void ensureImportDirectories(const std::string& dataDir);

    // The directory the save converter actually uses on this platform.
    std::string savesDirectory(const std::string& dataDir);

    // Reads metadata and validates the package without extracting it.
    bool readInfo(const std::string& filePath, WorldPackInfo& outInfo);

    // Scans every candidate impworlds directory and removes duplicates by file
    // name. Invalid .ochworld/.zip packages are returned so the menu can explain
    // why they were rejected.
    std::vector<WorldPackInfo> scan(const std::string& dataDir,
                                    std::vector<std::string>* outDebugLogs = nullptr);

    // Extracts one validated package into a new save directory. The destination
    // name is made unique; an existing world is never overwritten.
    bool importTo(const WorldPackInfo& info, const std::string& savesDir,
                  const std::string& desiredName, std::string& outWorldDir,
                  std::string& outError);
}
