// From erluza 574be913: validates and streams Java world packages (.ochworld / .zip)
// into the active save directory, filtering obsolete McRegion backups on Anvil worlds.
#include "WorldPackReader.h"

#include "CompressedStreamTools.h"
#include "NBTTagCompound.h"
#include "platform/ClientPlatformPolicy.h"
#include "platform/Log.h"
#include "platform/PlatformConfig.h"
#include "platform/Storage.h"
#include "platform/storage/PathUtils.h"
#include "unzip.h"

#if PLATFORM_PS2
#include "ps2/storage/assets/Ps2Assets.h"
#endif

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <sstream>

namespace
{
struct ZipEntry
{
    std::string path;
    std::string lowerPath;
    uLong uncompressedSize = 0;
    bool directory = false;
};

struct ZipHandle
{
    unzFile file = nullptr;
    ~ZipHandle()
    {
        if (file != nullptr)
            unzClose(file);
    }
};

std::string lowerAscii(const std::string& value)
{
    std::string result = value;
    for (char& c : result)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return result;
}

bool equalsIgnoreCase(const std::string& left, const std::string& right)
{
    return lowerAscii(left) == lowerAscii(right);
}

std::string normalizeEntryName(const std::string& raw)
{
    std::string result = PlatformStorage::normalizeSlashes(raw);
    while (result.rfind("./", 0) == 0)
        result.erase(0, 2);
    return result;
}

std::string baseName(const std::string& path)
{
    const std::size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

std::string directoryName(const std::string& path)
{
    const std::size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? std::string() : path.substr(0, slash);
}

std::string stripExtension(const std::string& name)
{
    const std::size_t dot = name.find_last_of('.');
    return dot == std::string::npos ? name : name.substr(0, dot);
}

bool hasSuffixIgnoreCase(const std::string& value, const char* suffix)
{
    if (suffix == nullptr)
        return false;
    const std::string lower = lowerAscii(value);
    const std::string wanted = lowerAscii(suffix);
    return lower.size() >= wanted.size() &&
           lower.compare(lower.size() - wanted.size(), wanted.size(), wanted) == 0;
}

void addUnique(std::vector<std::string>& values, const std::string& value)
{
    if (value.empty())
        return;
    for (const std::string& existing : values)
        if (existing == value)
            return;
    values.push_back(value);
}

std::vector<std::string> pathCandidates(const std::string& path)
{
    std::vector<std::string> candidates;
    addUnique(candidates, path);
    addUnique(candidates, PlatformStorage::normalizeSlashes(path));

    const std::size_t colon = path.find(':');
    if (colon == std::string::npos)
    {
        std::string slashPath = PlatformStorage::normalizeSlashes(path);
        addUnique(candidates, slashPath);
        addUnique(candidates, "./" + slashPath);
        std::string backslashPath = path;
        for (char& c : backslashPath)
            if (c == '/')
                c = '\\';
        addUnique(candidates, backslashPath);
        return candidates;
    }

    const std::string scheme = lowerAscii(path.substr(0, colon + 1));
    std::string rest = path.substr(colon + 1);
    while (!rest.empty() && (rest.front() == '/' || rest.front() == '\\'))
        rest.erase(rest.begin());

    std::string slashRest = PlatformStorage::normalizeSlashes(rest);
    std::string backslashRest = rest;
    for (char& c : backslashRest)
        if (c == '/')
            c = '\\';

    addUnique(candidates, scheme + slashRest);
    addUnique(candidates, scheme + "/" + slashRest);
    addUnique(candidates, scheme + "\\" + backslashRest);

    std::string alternateScheme = scheme;
    if (scheme == "mass:")
        alternateScheme = "mass0:";
    else if (scheme == "mass0:")
        alternateScheme = "mass:";
    if (alternateScheme != scheme)
    {
        addUnique(candidates, alternateScheme + slashRest);
        addUnique(candidates, alternateScheme + "/" + slashRest);
        addUnique(candidates, alternateScheme + "\\" + backslashRest);
    }

    addUnique(candidates, slashRest);
    addUnique(candidates, "./" + slashRest);
    return candidates;
}

unzFile openZip(const std::string& path, std::string* outResolved)
{
    for (const std::string& candidate : pathCandidates(path))
    {
        unzFile file = unzOpen(candidate.c_str());
        if (file != nullptr)
        {
            if (outResolved != nullptr)
                *outResolved = candidate;
            return file;
        }
    }
    return nullptr;
}

bool locateEntry(unzFile file, const std::string& wanted)
{
    if (file == nullptr)
        return false;
    if (unzGoToFirstFile(file) != UNZ_OK)
        return false;

    do
    {
        char name[1024];
        if (unzGetCurrentFileInfo(file, nullptr, name, sizeof(name), nullptr, 0, nullptr, 0) == UNZ_OK)
        {
            if (normalizeEntryName(name) == wanted)
                return true;
        }
    } while (unzGoToNextFile(file) == UNZ_OK);
    return false;
}

bool readEntry(unzFile file, const std::string& path, std::size_t maxBytes,
               std::vector<unsigned char>& out)
{
    out.clear();
    if (!locateEntry(file, path))
        return false;

    unz_file_info info;
    if (unzGetCurrentFileInfo(file, &info, nullptr, 0, nullptr, 0, nullptr, 0) != UNZ_OK)
        return false;
    if (info.uncompressed_size > maxBytes)
        return false;
    if (info.uncompressed_size == 0)
        return true;

    if (unzOpenCurrentFile(file) != UNZ_OK)
        return false;

    out.resize(static_cast<std::size_t>(info.uncompressed_size));
    const int read = unzReadCurrentFile(file, out.data(),
                                        static_cast<unsigned int>(out.size()));
    unzCloseCurrentFile(file);
    if (read < 0)
    {
        out.clear();
        return false;
    }
    out.resize(static_cast<std::size_t>(read));
    return true;
}

void trim(std::string& value)
{
    while (!value.empty() && (value.back() == '\r' || value.back() == ' ' || value.back() == '\t'))
        value.pop_back();
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t'))
        value.erase(value.begin());
}

void parseManifest(const std::string& text, WorldPackInfo& info, std::string& outType)
{
    std::istringstream stream(text);
    std::string line;
    while (std::getline(stream, line))
    {
        trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';')
            continue;

        std::size_t separator = line.find('=');
        if (separator == std::string::npos)
            separator = line.find(':');
        if (separator == std::string::npos)
            continue;

        std::string key = line.substr(0, separator);
        std::string value = line.substr(separator + 1);
        trim(key);
        trim(value);
        key = lowerAscii(key);

        if (key == "name")
            info.name = value;
        else if (key == "author")
            info.author = value;
        else if (key == "version")
            info.version = value;
        else if (key == "description")
            info.description = value;
        else if (key == "type")
            outType = lowerAscii(value);
    }
}

bool readLevelInfo(const std::vector<unsigned char>& bytes, WorldPackInfo& info)
{
    if (bytes.empty())
        return false;

    std::unique_ptr<NBTTagCompound> root;
    try
    {
#if PLATFORM_PS2
        const std::vector<char> compressed(bytes.begin(), bytes.end());
        root.reset(CompressedStreamTools::decompress(compressed));
#else
        const std::string blob(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        std::istringstream stream(blob, std::ios::binary);
        root.reset(CompressedStreamTools::readGzippedCompound(stream));
#endif
    }
    catch (...)
    {
        root.reset();
    }

    if (!root || !root->hasKey("Data"))
        return false;

    NBTTagCompound* data = root->getCompoundTag("Data");
    if (data == nullptr)
        return false;

    info.levelName = data->getString("LevelName");
    info.saveVersion = data->getInteger("version");
    return true;
}

bool safeRelativePath(const std::string& path)
{
    if (path.empty() || path.front() == '/' || path.find(':') != std::string::npos)
        return false;

    std::size_t start = 0;
    while (start <= path.size())
    {
        const std::size_t slash = path.find('/', start);
        const std::string component = path.substr(start,
            slash == std::string::npos ? std::string::npos : slash - start);
        if (component.empty() || component == "." || component == "..")
            return false;
        if (slash == std::string::npos)
            break;
        start = slash + 1;
    }
    return true;
}

bool isWorldPayloadFile(const std::string& path, int saveVersion)
{
    const std::string lower = lowerAscii(path);

    // Reject Mac and Windows OS junk
    if (lower.find(".ds_store") != std::string::npos ||
        lower.find("__macosx") != std::string::npos ||
        lower.find("thumbs.db") != std::string::npos ||
        lower.find("desktop.ini") != std::string::npos)
        return false;

    // Reject transient session lock (the game creates this fresh on launch)
    if (lower == "session.lock")
        return false;

    // Primary world level metadata
    if (lower == "level.dat" || lower == "level.dat_old")
        return true;

    // In Anvil worlds (19133), omit obsolete McRegion .mcr backups.
    // Converted worlds leave .mcr files alongside .mca, wasting space on PS2 storage.
    if (saveVersion == 19133)
    {
        if (hasSuffixIgnoreCase(lower, ".mcr") || hasSuffixIgnoreCase(lower, ".mcr.old") || lower == "level.dat_mcr")
            return false;
    }

    const std::size_t slash = lower.find('/');
    if (slash == std::string::npos)
        return lower == "icon.png";

    const std::string first = lower.substr(0, slash);
    if (first == "region" || first == "data" || first == "players" ||
        first == "stats" || first == "icons" || first == "advancements")
    {
        return true;
    }

    // Dimension directories: DIM-1 (Nether), DIM1 (The End), or custom DIM*
    if (first.rfind("dim", 0) == 0)
    {
        const std::string sub = lower.substr(slash + 1);
        const std::size_t subSlash = sub.find('/');
        const std::string second = subSlash == std::string::npos ? sub : sub.substr(0, subSlash);
        return second == "region" || second == "data";
    }

    return false;
}

bool stripRootPrefix(const std::string& path, const std::string& prefix, std::string& outRelative)
{
    if (prefix.empty())
    {
        outRelative = path;
        return true;
    }
    if (path.size() <= prefix.size())
        return false;
    if (!equalsIgnoreCase(path.substr(0, prefix.size()), prefix))
        return false;
    if (path[prefix.size()] != '/')
        return false;
    outRelative = path.substr(prefix.size() + 1);
    return true;
}

std::string sanitizeFolderName(const std::string& value)
{
    std::string result;
    for (unsigned char c : value)
    {
        if (std::isalnum(c) || c == '_' || c == '-')
            result.push_back(static_cast<char>(c));
        else if (c == ' ' || c == '.')
            result.push_back('_');
    }
    while (!result.empty() && result.front() == '_')
        result.erase(result.begin());
    while (!result.empty() && result.back() == '_')
        result.pop_back();
    if (result.empty())
        result = "ImportedWorld";
    if (result.size() > 24)
        result.resize(24);
    return result;
}

std::string uniqueWorldFolder(const std::string& savesDir, const std::string& desiredName)
{
    std::vector<std::string> entries;
    PlatformStorage::listPathEntries(savesDir, entries);

    const auto taken = [&entries](const std::string& name)
    {
        for (const std::string& entry : entries)
            if (equalsIgnoreCase(entry, name))
                return true;
        return false;
    };

    const std::string base = sanitizeFolderName(desiredName);
    if (!taken(base))
        return base;

    for (int index = 2; index < 1000; ++index)
    {
        const std::string suffix = "-" + std::to_string(index);
        std::string stem = base;
        if (stem.size() + suffix.size() > 28)
            stem.resize(28 - suffix.size());
        const std::string candidate = stem + suffix;
        if (!taken(candidate))
            return candidate;
    }
    return base + "-new";
}

void removeRecursively(const std::string& path)
{
    std::vector<std::string> entries;
    if (PlatformStorage::listPathEntries(path, entries) && !entries.empty())
    {
        for (const std::string& entry : entries)
            removeRecursively(PlatformStorage::join(path, entry));
    }
    PlatformStorage::removeFile(path);
}

bool extractCurrentEntry(unzFile file, const std::string& destination, uLong expectedSize, std::string& outError)
{
    if (unzOpenCurrentFile(file) != UNZ_OK)
    {
        MC_LOG_ERROR("worldimport", "unzOpenCurrentFile failed for '%s'\n", destination.c_str());
        outError = "Could not open entry in package";
        return false;
    }

    uLong totalBytesRead = 0;
    bool streamError = false;

    bool ok = PlatformStorage::writeStreaming(destination, [&](void* buffer, std::size_t maxLen) -> int
    {
        const int count = unzReadCurrentFile(file, buffer, static_cast<unsigned int>(maxLen));
        if (count < 0)
        {
            MC_LOG_ERROR("worldimport", "unzReadCurrentFile failed (code=%d) for '%s'\n",
                         count, destination.c_str());
            streamError = true;
            return -1;
        }
        if (count > 0)
            totalBytesRead += static_cast<uLong>(count);
        return count;
    });

    if (unzCloseCurrentFile(file) != UNZ_OK)
    {
        MC_LOG_ERROR("worldimport", "unzCloseCurrentFile failed for '%s'\n", destination.c_str());
        ok = false;
    }

    if (!ok)
    {
        PlatformStorage::removeFile(destination);
        outError = streamError ? "Decompression failed" : "Write failed (storage or card full)";
        return false;
    }

    if (expectedSize > 0 && totalBytesRead != expectedSize)
    {
        MC_LOG_ERROR("worldimport", "Extracted size mismatch (%lu vs expected %lu) for '%s'\n",
                     totalBytesRead, expectedSize, destination.c_str());
        PlatformStorage::removeFile(destination);
        outError = "Size mismatch";
        return false;
    }

    return true;
}
} // namespace

namespace WorldPackReader
{
std::vector<std::string> importDirectories(const std::string& dataDir)
{
    std::vector<std::string> directories;

    if (!dataDir.empty())
    {
        addUnique(directories, PlatformStorage::join(dataDir, "impworlds"));
        addUnique(directories, PlatformStorage::join(dataDir, "IMPWORLDS"));
        if (!hasSuffixIgnoreCase(dataDir, ".minecraft"))
            addUnique(directories, PlatformStorage::join(dataDir, ".minecraft/impworlds"));
    }

#if PLATFORM_PS2
    const std::string installDir = Ps2Assets::installDir();
    if (!installDir.empty())
    {
        addUnique(directories, PlatformStorage::join(installDir, "impworlds"));
        addUnique(directories, PlatformStorage::join(installDir, "IMPWORLDS"));
    }
    addUnique(directories, "mass:/OptiCraftHeritage/impworlds");
    addUnique(directories, "mass:/OptiCraftHeritage/IMPWORLDS");
    addUnique(directories, "mass:/impworlds");
    addUnique(directories, "mass:/IMPWORLDS");
#endif

    addUnique(directories, "./impworlds");
    addUnique(directories, "impworlds");
    addUnique(directories, "./IMPWORLDS");
    addUnique(directories, "IMPWORLDS");
    return directories;
}

void ensureImportDirectories(const std::string& dataDir)
{
    if (dataDir.empty() || PlatformStorage::hasPrefix(dataDir, "nosave:"))
        return;

    PlatformStorage::mkdirs(PlatformStorage::join(dataDir, "impworlds"));

#if PLATFORM_PS2
    const std::string installDir = Ps2Assets::installDir();
    if (!installDir.empty() && installDir != dataDir)
        PlatformStorage::mkdirs(PlatformStorage::join(installDir, "impworlds"));
#endif
}

std::string savesDirectory(const std::string& dataDir)
{
    if (dataDir.empty() || PlatformStorage::hasPrefix(dataDir, "nosave:"))
        return std::string();
    if (ClientPlatformPolicy::saveConverterUsesSavesSubdirectory())
        return PlatformStorage::join(dataDir, "saves");
    return dataDir;
}

bool readInfo(const std::string& filePath, WorldPackInfo& outInfo)
{
    outInfo = WorldPackInfo();
    outInfo.filePath = filePath;
    outInfo.fileName = baseName(PlatformStorage::normalizeSlashes(filePath));
    outInfo.name = stripExtension(outInfo.fileName);
    outInfo.version = "1.0";
    outInfo.author = "Unknown";
    outInfo.description = "Minecraft world package";

    std::string resolvedPath;
    ZipHandle zip;
    zip.file = openZip(filePath, &resolvedPath);
    if (zip.file == nullptr)
    {
        outInfo.error = "Could not open package.";
        return false;
    }

    outInfo.filePath = resolvedPath.empty() ? filePath : resolvedPath;
    outInfo.archiveSize = PlatformStorage::getFileSize(outInfo.filePath);

    std::vector<ZipEntry> entries;
    if (unzGoToFirstFile(zip.file) == UNZ_OK)
    {
        do
        {
            char name[1024];
            unz_file_info info;
            if (unzGetCurrentFileInfo(zip.file, &info, name, sizeof(name),
                                      nullptr, 0, nullptr, 0) != UNZ_OK)
                continue;

            ZipEntry entry;
            entry.path = normalizeEntryName(name);
            if (entry.path.empty())
                continue;
            entry.lowerPath = lowerAscii(entry.path);
            entry.uncompressedSize = info.uncompressed_size;
            entry.directory = entry.path.back() == '/';
            entries.push_back(entry);
        } while (unzGoToNextFile(zip.file) == UNZ_OK);
    }

    struct LevelEntry
    {
        std::string path;
        std::string prefix;
        std::size_t depth = 0;
    };

    std::vector<LevelEntry> levels;
    std::vector<std::string> manifests;
    for (const ZipEntry& entry : entries)
    {
        const std::string base = baseName(entry.lowerPath);
        if (base == "level.dat")
        {
            LevelEntry level;
            level.path = entry.path;
            level.prefix = directoryName(entry.path);
            level.depth = static_cast<std::size_t>(std::count(level.prefix.begin(), level.prefix.end(), '/'));
            if (!level.prefix.empty())
                ++level.depth;
            levels.push_back(level);
        }
        else if (base == "world.info" || base == "ochworld.info")
        {
            manifests.push_back(entry.path);
        }
    }

    if (levels.empty())
    {
        outInfo.error = "level.dat not found: this is not a world.";
        return false;
    }

    std::sort(levels.begin(), levels.end(), [](const LevelEntry& left, const LevelEntry& right)
    {
        if (left.depth != right.depth)
            return left.depth < right.depth;
        return left.prefix.size() < right.prefix.size();
    });

    std::vector<LevelEntry> shallowest;
    for (const LevelEntry& level : levels)
    {
        if (level.depth != levels.front().depth)
            break;
        shallowest.push_back(level);
    }

    LevelEntry selected = shallowest.front();
    if (shallowest.size() > 1)
    {
        const auto root = std::find_if(shallowest.begin(), shallowest.end(),
            [](const LevelEntry& level) { return level.prefix.empty(); });
        if (root != shallowest.end())
            selected = *root;
        else
        {
            outInfo.error = "Package contains more than one world.";
            return false;
        }
    }

    outInfo.rootPrefix = selected.prefix;

    std::vector<unsigned char> levelBytes;
    if (!readEntry(zip.file, selected.path, 1024 * 1024, levelBytes))
    {
        outInfo.error = "level.dat could not be read.";
        return false;
    }
    if (!readLevelInfo(levelBytes, outInfo))
    {
        outInfo.error = "level.dat is not a valid world.";
        return false;
    }

    std::string manifestPath;
    for (const std::string& candidate : manifests)
    {
        if (equalsIgnoreCase(directoryName(candidate), selected.prefix))
        {
            manifestPath = candidate;
            break;
        }
    }
    if (manifestPath.empty())
    {
        // A manifest outside the selected world's folder must not decide the
        // type of this package. Only accept one at the archive root.
        for (const std::string& candidate : manifests)
        {
            if (directoryName(candidate).empty())
            {
                manifestPath = candidate;
                break;
            }
        }
    }

    std::string manifestType;
    if (!manifestPath.empty())
    {
        std::vector<unsigned char> manifestBytes;
        if (readEntry(zip.file, manifestPath, 64 * 1024, manifestBytes))
        {
            const std::string text(manifestBytes.begin(), manifestBytes.end());
            parseManifest(text, outInfo, manifestType);
        }
    }

    if (!manifestType.empty() && manifestType != "world")
    {
        outInfo.error = "Package type is '" + manifestType + "', not a world.";
        return false;
    }

    if (outInfo.name.empty())
        outInfo.name = outInfo.levelName.empty() ? stripExtension(outInfo.fileName) : outInfo.levelName;
    if (outInfo.version.empty())
        outInfo.version = "1.0";
    if (outInfo.author.empty())
        outInfo.author = "Unknown";
    if (outInfo.description.empty())
        outInfo.description = "Minecraft world package";

    if (outInfo.saveVersion != 19132 && outInfo.saveVersion != 19133)
    {
        outInfo.error = "Unsupported world version " + std::to_string(outInfo.saveVersion) +
                        " (need 19132 or 19133).";
        return false;
    }

    std::uint64_t totalBytes = 0;
    for (const ZipEntry& entry : entries)
    {
        if (entry.directory)
            continue;
        std::string relative;
        if (!stripRootPrefix(entry.path, selected.prefix, relative))
            continue;
        if (!isWorldPayloadFile(relative, outInfo.saveVersion))
            continue;
        if (totalBytes > std::numeric_limits<std::uint64_t>::max() - entry.uncompressedSize)
            totalBytes = std::numeric_limits<std::uint64_t>::max();
        else
            totalBytes += entry.uncompressedSize;
    }
    outInfo.worldBytes = static_cast<std::int64_t>(
        std::min<std::uint64_t>(totalBytes,
            static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())));

    outInfo.valid = true;
    return true;
}

std::vector<WorldPackInfo> scan(const std::string& dataDir, std::vector<std::string>* outDebugLogs)
{
    std::vector<WorldPackInfo> results;
    for (const std::string& directory : importDirectories(dataDir))
    {
        if (outDebugLogs != nullptr)
            outDebugLogs->push_back("Scanning: " + directory);

        std::vector<std::string> entries;
        if (!PlatformStorage::listPathEntries(directory, entries) || entries.empty())
            continue;

        for (const std::string& fileName : entries)
        {
            if (!hasSuffixIgnoreCase(fileName, ".ochworld") &&
                !hasSuffixIgnoreCase(fileName, ".zip"))
                continue;

            const std::string fullPath = PlatformStorage::join(directory, fileName);
            WorldPackInfo info;
            readInfo(fullPath, info);

            bool duplicate = false;
            for (WorldPackInfo& existing : results)
            {
                if (equalsIgnoreCase(existing.fileName, info.fileName))
                {
                    duplicate = true;
                    if (!existing.valid && info.valid)
                        existing = info;
                    break;
                }
            }
            if (!duplicate)
                results.push_back(info);

            if (outDebugLogs != nullptr)
            {
                if (info.valid)
                    outDebugLogs->push_back("Found world: " + info.name + " (" + fileName + ")");
                else
                    outDebugLogs->push_back("Rejected: " + fileName + ": " + info.error);
            }
        }
    }
    return results;
}

bool importTo(const WorldPackInfo& info, const std::string& savesDir,
              const std::string& desiredName, std::string& outWorldDir,
              std::string& outError)
{
    outWorldDir.clear();
    outError.clear();

    if (!info.valid)
    {
        outError = info.error.empty() ? "Package is not a valid world." : info.error;
        return false;
    }
    if (savesDir.empty() || PlatformStorage::hasPrefix(savesDir, "nosave:"))
    {
        outError = "Save storage is not available.";
        return false;
    }
    if (!PlatformStorage::mkdirs(savesDir))
    {
        outError = "Could not create the save directory.";
        return false;
    }

    const std::string folder = uniqueWorldFolder(savesDir,
        desiredName.empty() ? "ImportedWorld" : desiredName);
    const std::string worldDir = PlatformStorage::join(savesDir, folder);
    if (!PlatformStorage::mkdirs(worldDir))
    {
        outError = "Could not create the world directory.";
        return false;
    }

    std::string resolvedPath;
    ZipHandle zip;
    zip.file = openZip(info.filePath, &resolvedPath);
    if (zip.file == nullptr)
    {
        removeRecursively(worldDir);
        outError = "Could not open package.";
        return false;
    }

    bool wroteLevel = false;
    bool ok = true;
    std::string failure;

    if (unzGoToFirstFile(zip.file) == UNZ_OK)
    {
        do
        {
            char name[1024];
            unz_file_info fileInfo;
            if (unzGetCurrentFileInfo(zip.file, &fileInfo, name, sizeof(name),
                                      nullptr, 0, nullptr, 0) != UNZ_OK)
                continue;

            const std::string entry = normalizeEntryName(name);
            std::string relative;
            if (!stripRootPrefix(entry, info.rootPrefix, relative))
                continue;

            const bool directory = !relative.empty() && relative.back() == '/';
            if (directory)
                relative.pop_back();
            if (relative.empty())
                continue;
            if (!safeRelativePath(relative))
            {
                ok = false;
                failure = "Package contains an unsafe path.";
                break;
            }
            if (!isWorldPayloadFile(relative, info.saveVersion))
                continue;

            const std::string destination = PlatformStorage::join(worldDir, relative);
            if (directory)
            {
                PlatformStorage::mkdirs(destination);
                continue;
            }

            const std::string parent = PlatformStorage::parent(destination);
            if (!parent.empty() && !PlatformStorage::mkdirs(parent))
            {
                ok = false;
                failure = "Could not create a world subdirectory.";
                break;
            }

            std::string extractErr;
            if (!extractCurrentEntry(zip.file, destination, fileInfo.uncompressed_size, extractErr))
            {
                ok = false;
                failure = "Could not extract '" + relative + "': " + extractErr;
                break;
            }
            if (equalsIgnoreCase(relative, "level.dat"))
                wroteLevel = true;
        } while (unzGoToNextFile(zip.file) == UNZ_OK);
    }

    if (!ok || !wroteLevel)
    {
        removeRecursively(worldDir);
        outError = !ok ? failure : "Package did not contain level.dat.";
        return false;
    }

    outWorldDir = worldDir;
    MC_LOG_INFO("worldimport", "Imported '%s' -> '%s'\n",
                info.fileName.c_str(), worldDir.c_str());
    return true;
}
} // namespace WorldPackReader
