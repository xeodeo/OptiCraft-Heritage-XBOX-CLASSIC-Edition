#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Texture pack downloader: the few Modrinth API answers it needs, read with a
// tiny pull parser over the response bytes (no JSON library, no tree: only the
// fields kept below are copied, everything else is skipped in place).
namespace TexDl
{
// Newest Minecraft version whose packs this build takes as "old format" (the
// converter, TexDlConvert, rebuilds them). The 1.5.2 build stopped at 1.5.2, so
// on the 1.6.4 build every 1.6 pack was thrown out as multi-version (user 15-12:
// "no carga los packs"). 1.6.x and 1.7.x packs are pack_format 1 with the
// assets/minecraft/textures/{blocks,items} layout TexDlConvert reads, and Java
// 1.6.4 itself loads them (buzon 203). pack_format 1 runs from 1.6.1 to 1.8.9,
// and most packs publish one zip for that whole range ("1.6.1 - 1.8.9", Bare
// Bones for one): a 1.7.10 limit hid nearly all of them (user 28-12: 4 found).
// scripts/port164/hacer_cache_modrinth.py uses the same limit.
constexpr int kNewestOldFormat[3] = {1, 8, 9};
inline bool newerThanOldFormat(const int parts[3])
{
    for (int i = 0; i < 3; ++i)
        if (parts[i] != kNewestOldFormat[i])
            return parts[i] > kNewestOldFormat[i];
    return false;
}

struct SearchHit
{
    std::string projectId;
    std::string slug;
    std::string title;
    std::string author;
    std::string description;
    std::string iconUrl;
    std::int64_t downloads = 0;
    std::int64_t follows = 0;
    // Lists a game version after kNewestOldFormat: most likely a newer-format pack that only
    // "claims" the old version too (user 23-11: hidden from the default list).
    bool newerThanConsole = false;
};

struct SearchPage
{
    std::vector<SearchHit> hits;
    int totalHits = 0;
    int offset = 0;
};

struct VersionFile
{
    std::string url;
    std::string fileName;
    std::string sha1;        // lowercase hex, may be empty
    std::int64_t size = 0;
    bool primary = false;
};

struct ProjectVersion
{
    std::string name;
    std::string versionNumber;
    std::string datePublished;
    // The newest Minecraft version the file claims to support ("1.21.4"), and
    // whether it lists anything from 1.13 on (renamed textures: most likely
    // a modern-format pack the console cannot use).
    std::string newestGameVersion;
    bool listsModernVersions = false;
    int gameVersionCount = 0;
    VersionFile file;
};

// Search answer: {"hits":[...],"offset":n,"limit":n,"total_hits":n}.
bool parseSearch(const char *data, std::size_t size, SearchPage &out);

// /project/<id>/version answer (array). Picks the newest version that lists
// `gameVersion`, and its primary file (else its first .zip). False when the
// JSON is broken or nothing fits.
bool parseVersions(const char *data, std::size_t size, const std::string &gameVersion, ProjectVersion &out);

// pack.mcmeta (1.6+ packs): {"pack":{"description": "..." | {"text":...} | [...]}}
// -> plain text, Minecraft colour codes removed.
bool parseMcmetaDescription(const char *data, std::size_t size, std::string &out);

// Percent-encoding for a query parameter (RFC 3986 unreserved kept).
std::string urlEncode(const std::string &value);
}
