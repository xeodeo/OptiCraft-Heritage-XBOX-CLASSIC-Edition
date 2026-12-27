#include "protocol/OcProtoTable.h"

#include "platform/PlatformConfig.h"
#include "protocol/PreFlatteningMappings.h"
#include "protocol/ProtocolRegistry.h"

#ifndef PROTOCOL_STANDALONE_TEST
#include "GameResources.h"
#include "Minecraft.h"
#include "java/File.h"
#include "platform/Log.h"
#include "platform/Resources.h"
#include "platform/Storage.h"
#include "platform/storage/PakArchive.h"
#if PLATFORM_PS2
#include "ps2/storage/assets/Ps2Assets.h"
#endif
#endif

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include "platform/NetCodeSection.h"
#if PLATFORM_XBOX
// Code from here on goes to the OCPROTO section, freed outside multiplayer
// (platform/NetCodeSection.h, buzon 244). After the includes on purpose: inline
// functions of shared headers must stay in .text.
#pragma code_seg("OCPROTO")
#endif

namespace protocol
{
namespace
{

inline uint16_t readLe16(const uint8_t *p)
{
	return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

inline uint32_t readLe32(const uint8_t *p)
{
	return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
	       (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

inline uint32_t readBe32(const uint8_t *p)
{
	return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
	       (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

bool readEntryStandaloneMcpk(const std::string &pakPath, const std::string &entryKey,
                             std::vector<uint8_t> &out)
{
	std::ifstream ifs(pakPath, std::ios::binary);
	if (!ifs.is_open())
		return false;

	uint8_t hdr[32];
	if (!ifs.read(reinterpret_cast<char *>(hdr), 32))
		return false;
	if (std::memcmp(hdr, "MCPK", 4) != 0 || readBe32(hdr + 4) != 1u)
		return false;

	const uint32_t count = readBe32(hdr + 8);
	const uint32_t tableOff = readBe32(hdr + 12);
	const uint32_t namesOff = readBe32(hdr + 16);
	const uint32_t namesBytes = readBe32(hdr + 20);
	if (count > 4096u || namesBytes > 1048576u || tableOff < 32u)
		return false;

	std::string targetKey = entryKey;
	for (char &ch : targetKey)
		ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
	const uint32_t targetHash = OcProtoTable::fnv1a32(targetKey);

	std::vector<uint8_t> table(static_cast<std::size_t>(count) * 16u);
	ifs.seekg(static_cast<std::streamoff>(tableOff));
	if (!table.empty() && !ifs.read(reinterpret_cast<char *>(table.data()),
	                                static_cast<std::streamsize>(table.size())))
		return false;

	std::vector<char> names(static_cast<std::size_t>(namesBytes) + 1u, '\0');
	ifs.seekg(static_cast<std::streamoff>(namesOff));
	if (namesBytes > 0 && !ifs.read(names.data(), static_cast<std::streamsize>(namesBytes)))
		return false;

	for (uint32_t i = 0; i < count; ++i)
	{
		const uint8_t *rec = table.data() + static_cast<std::size_t>(i) * 16u;
		const uint32_t h = readBe32(rec);
		if (h != targetHash)
			continue;
		const uint32_t nameOff = readBe32(rec + 4);
		const uint32_t dataOff = readBe32(rec + 8);
		const uint32_t sz = readBe32(rec + 12);
		if (nameOff >= namesBytes || sz == 0 || sz > 8u * 1024u * 1024u)
			continue;
		std::string name(names.data() + nameOff);
		for (char &ch : name)
			ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
		if (name != targetKey)
			continue;
		out.resize(sz);
		ifs.seekg(static_cast<std::streamoff>(dataOff));
		return static_cast<bool>(ifs.read(reinterpret_cast<char *>(out.data()),
		                                  static_cast<std::streamsize>(sz)));
	}
	return false;
}

std::vector<std::string> candidatePakPaths(const std::string &explicitPakPath)
{
	std::vector<std::string> out;
	if (!explicitPakPath.empty())
		out.push_back(explicitPakPath);
#ifndef PROTOCOL_STANDALONE_TEST
#if PLATFORM_PS2
	const std::string installDir = Ps2Assets::installDir();
	if (!installDir.empty())
		out.push_back(PlatformStorage::join(installDir, "proto.pak"));
#elif PLATFORM_XBOX
	// Xbox disc/ISO root and staged data/resources/proto folder (D:/).
	out.push_back(PlatformResources::baseDir() + "/proto.pak");
	out.push_back(PlatformResources::audioDir() + "/proto/proto.pak");
#else
	const std::string exeDir = GameResources::getExeDir();
	if (!exeDir.empty())
		out.push_back(PlatformStorage::join(exeDir, "proto.pak"));
#endif
	File *dir = Minecraft::getMinecraftDir();
	if (dir != nullptr)
		out.push_back(PlatformStorage::join(dir->toString(), "proto.pak"));
#endif
	out.push_back("proto.pak");
	out.push_back("resources/proto/proto.pak");
	return out;
}

} // namespace

uint32_t OcProtoTable::fnv1a32(const std::string &s)
{
	uint32_t h = 0x811C9DC5u;
	for (unsigned char c : s)
	{
		h ^= c;
		h *= 0x01000193u;
	}
	return h;
}

std::string OcProtoTable::canonicalizeIdentifier(const std::string &name)
{
	std::string out;
	out.reserve(name.size() + 10);
	bool hasColon = false;
	for (char ch : name)
	{
		if (ch == ':')
			hasColon = true;
		out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
	}
	if (!hasColon && !out.empty())
		out.insert(0, "minecraft:");
	return out;
}

void OcProtoTable::clear()
{
	loaded_ = false;
	protoId_ = 0;
	std::vector<uint16_t>().swap(blockStates_);
	std::vector<OcProtoItem>().swap(items_);
	std::vector<OcProtoHashEntry>().swap(hashes_);
}

bool OcProtoTable::loadFromMemory(const uint8_t *data, std::size_t size, uint32_t expectedProto)
{
	clear();
	if (data == nullptr || size < 22u)
		return false;

	if (std::memcmp(data, "OCPR", 4) != 0)
		return false;
	const uint16_t ver = readLe16(data + 4);
	const uint32_t pid = readLe32(data + 6);
	const uint32_t bsCount = readLe32(data + 10);
	const uint32_t itemCount = readLe32(data + 14);
	const uint32_t hashCount = readLe32(data + 18);

	if (ver != 1u)
		return false;
	if (expectedProto != 0 && pid != expectedProto)
		return false;
	if (bsCount > 1000000u || itemCount > 1000000u || hashCount > 1000000u)
		return false;

	const std::size_t expectedBytes =
	    22u + static_cast<std::size_t>(bsCount) * 2u +
	    static_cast<std::size_t>(itemCount) * 4u +
	    static_cast<std::size_t>(hashCount) * 6u;
	if (size < expectedBytes)
		return false;

	std::size_t off = 22u;
	blockStates_.resize(bsCount);
	for (uint32_t i = 0; i < bsCount; ++i)
	{
		blockStates_[i] = readLe16(data + off);
		off += 2u;
	}

	items_.resize(itemCount);
	for (uint32_t i = 0; i < itemCount; ++i)
	{
		items_[i].id = static_cast<int16_t>(readLe16(data + off));
		items_[i].damage = static_cast<int16_t>(readLe16(data + off + 2u));
		off += 4u;
	}

	hashes_.resize(hashCount);
	for (uint32_t i = 0; i < hashCount; ++i)
	{
		hashes_[i].hash = readLe32(data + off);
		hashes_[i].packed = readLe16(data + off + 4u);
		off += 6u;
	}

	// 1.6.4 build: the tables are shared data files that still name the
	// NewFeatures ids for blocks Java 1.6.4 has (terracotta, hay, coal block).
	// Those are not registered there, so rewrite them once here instead of
	// keeping a second set of tables (buzon-xbox 203).
	if (g_remapNativePacked != nullptr)
	{
		auto remap = [](uint16_t packed) -> uint16_t
		{
			const uint16_t id = static_cast<uint16_t>(packed >> 4);
			return (id >= 512 && id < 1024) ? g_remapNativePacked(packed) : packed;
		};
		for (uint16_t &state : blockStates_)
			state = remap(state);
		for (OcProtoHashEntry &entry : hashes_)
			entry.packed = remap(entry.packed);
		for (OcProtoItem &item : items_)
		{
			if (item.id < 512 || item.id >= 1024)
				continue;
			// Stairs are display items here, not block ids, so the block remap below misses
			// them. Left alone, acacia/dark oak stairs had no wire id on the way out and the
			// server got whatever item its registry holds at 163/164.
			const int stair = g_nativeStairItemBlock != nullptr
			    ? g_nativeStairItemBlock(item.id, item.damage) : -1;
			if (stair >= 0)
			{
				item.id = static_cast<int16_t>(stair >> 4);
				item.damage = static_cast<int16_t>(stair & 0xF);
				continue;
			}
			const uint16_t packed = remap(static_cast<uint16_t>(item.id << 4 | (item.damage & 0xF)));
			if ((packed >> 4) != static_cast<uint16_t>(item.id))
			{
				item.id = static_cast<int16_t>(packed >> 4);
				item.damage = static_cast<int16_t>(packed & 0xF);
			}
		}
	}

	protoId_ = pid;
	loaded_ = true;
	return true;
}

bool OcProtoTable::loadEntryFromPak(const std::string &entryKey, uint32_t expectedProto,
                                    const std::string &explicitPakPath)
{
	const auto candidates = candidatePakPaths(explicitPakPath);
	std::vector<uint8_t> blob;
	for (const std::string &pakPath : candidates)
	{
#ifndef PROTOCOL_STANDALONE_TEST
		PakArchive pak;
		if (pak.open(pakPath))
		{
			const PakArchive::Entry *ent = pak.find(entryKey);
			if (ent != nullptr && ent->size > 0 && ent->size <= 8u * 1024u * 1024u)
			{
				blob.resize(ent->size);
				const bool ok = pak.read(*ent, 0, blob.data(), ent->size);
				pak.close();
				if (ok && loadFromMemory(blob.data(), blob.size(), expectedProto))
					return true;
			}
		}
#else
		if (readEntryStandaloneMcpk(pakPath, entryKey, blob) &&
		    loadFromMemory(blob.data(), blob.size(), expectedProto))
			return true;
#endif
	}

	// Standalone raw .ocproto fallback beside binary, in resources/proto/, or Xbox D:/data/resources/proto/.
	std::string fileName = entryKey;
	const std::size_t slash = fileName.find_last_of("/\\");
	if (slash != std::string::npos)
		fileName = fileName.substr(slash + 1);
	std::vector<std::string> rawCandidates;
#if !defined(PROTOCOL_STANDALONE_TEST) && PLATFORM_XBOX
	const std::string resolvedPakOrDisc = PlatformResources::resolveExisting("resources/proto/" + fileName);
	if (!resolvedPakOrDisc.empty())
	{
		unsigned int loadedSize = 0;
		unsigned char *loadedBytes = PlatformResources::loadFile(resolvedPakOrDisc, &loadedSize);
		if (loadedBytes != nullptr)
		{
			const bool ok = loadedSize > 22u && loadedSize <= 8u * 1024u * 1024u &&
			                loadFromMemory(loadedBytes, loadedSize, expectedProto);
			std::free(loadedBytes);
			if (ok)
			{
				MC_LOG_INFO("proto", "loaded %s (%u bytes, table ~%u KB)\n",
				            resolvedPakOrDisc.c_str(), loadedSize,
				            static_cast<unsigned>(approxBytes() / 1024u));
				return true;
			}
		}
	}
	rawCandidates.push_back(PlatformResources::audioDir() + "/proto/" + fileName);
#endif
	rawCandidates.push_back(fileName);
	rawCandidates.push_back("resources/proto/" + fileName);
	for (const std::string &p : rawCandidates)
	{
		std::ifstream ifs(p, std::ios::binary | std::ios::ate);
		if (!ifs.is_open())
			continue;
		const std::streamsize sz = ifs.tellg();
		if (sz <= 22 || sz > 8 * 1024 * 1024)
			continue;
		ifs.seekg(0);
		blob.resize(static_cast<std::size_t>(sz));
		if (ifs.read(reinterpret_cast<char *>(blob.data()), sz) &&
		    loadFromMemory(blob.data(), blob.size(), expectedProto))
		{
#ifndef PROTOCOL_STANDALONE_TEST
			MC_LOG_INFO("proto", "loaded %s (%u bytes, table ~%u KB)\n",
			            p.c_str(), static_cast<unsigned>(blob.size()),
			            static_cast<unsigned>(approxBytes() / 1024u));
#endif
			return true;
		}
	}
#ifndef PROTOCOL_STANDALONE_TEST
	MC_LOG_WARN("proto", "mapping table not found: %s (modern blocks fall back to stone)\n",
	            entryKey.c_str());
#endif
	(void)&readEntryStandaloneMcpk;
	return false;
}

bool OcProtoTable::loadJava(int javaProtocolId, const std::string &explicitPakPath)
{
	const int canon = canonicalOcProtoId(javaProtocolId);
	const std::string key = "proto/java_" + std::to_string(canon) + ".ocproto";
	return loadEntryFromPak(key, static_cast<uint32_t>(canon), explicitPakPath);
}

bool OcProtoTable::loadBedrock(const std::string &explicitPakPath)
{
	return loadEntryFromPak("proto/bedrock.ocproto", kBedrockOcProtoId, explicitPakPath);
}

uint16_t OcProtoTable::mapBlockState(uint32_t wireStateId) const
{
	if (!loaded_ || blockStates_.empty())
		return (wireStateId == 0) ? 0u : static_cast<uint16_t>(1u << 4);
	if (wireStateId < blockStates_.size())
	{
		const uint16_t packed = blockStates_[wireStateId];
		const int id = static_cast<int>(packed >> 4);
		// Guard against erluza .ocproto IDs outside this build's Block::blocksList (e.g. 300+, 2000+).
		if (id != 0 && g_nativeBlockExists != nullptr && !g_nativeBlockExists(id))
			return static_cast<uint16_t>(1u << 4);
		return packed;
	}
	return static_cast<uint16_t>(1u << 4); // Safe stone fallback
}

OcProtoItem OcProtoTable::mapItem(int32_t wireItemId) const
{
	if (!loaded_ || items_.empty())
		return {1, 0};
	int64_t idx = static_cast<int64_t>(wireItemId);
	if (protoId_ == kBedrockOcProtoId)
		idx += 2048;
	if (idx >= 0 && idx < static_cast<int64_t>(items_.size()))
		return items_[static_cast<std::size_t>(idx)];
	return {-1, 0};
}

int32_t OcProtoTable::findWireItem(int16_t nativeId, int16_t damage) const
{
	// Several wire items fold into one native item (e.g. all logs of a kind); the first one in
	// registry order is the plain vanilla item (stone before polished stones, oak_log before
	// stripped_oak_log), which is the one the server should get back.
	if (!loaded_ || items_.empty() || nativeId < 0)
		return -1;
	int64_t idOnly = -1, idDamage0 = -1;
	for (std::size_t i = 0; i < items_.size(); ++i)
	{
		const OcProtoItem &it = items_[i];
		if (it.id != nativeId)
			continue;
		if (it.damage == damage)
		{
			idOnly = static_cast<int64_t>(i);
			idDamage0 = -2; // exact hit, stop
			break;
		}
		if (it.damage == 0 && idDamage0 == -1)
			idDamage0 = static_cast<int64_t>(i);
		if (idOnly == -1)
			idOnly = static_cast<int64_t>(i);
	}
	int64_t idx = (idDamage0 >= 0) ? idDamage0 : idOnly;
	if (idx < 0)
		return -1;
	if (protoId_ == kBedrockOcProtoId)
		idx -= 2048;
	return static_cast<int32_t>(idx);
}

bool OcProtoTable::mapHash(uint32_t hash, uint16_t &outPacked) const
{
	if (!loaded_ || hashes_.empty())
		return false;
	const auto it = std::lower_bound(
	    hashes_.begin(), hashes_.end(), hash,
	    [](const OcProtoHashEntry &ent, uint32_t key) { return ent.hash < key; });
	if (it != hashes_.end() && it->hash == hash)
	{
		outPacked = it->packed;
		return true;
	}
	return false;
}

uint16_t OcProtoTable::mapBlockName(const std::string &name) const
{
	uint16_t packed = static_cast<uint16_t>(1u << 4);
	const std::string canon = canonicalizeIdentifier(name);
	if (canon == "minecraft:air" || canon == "minecraft:cave_air" || canon == "minecraft:void_air")
		return 0;
	if (mapHash(fnv1a32(canon), packed))
	{
		const int id = static_cast<int>(packed >> 4);
		if (id != 0 && g_nativeBlockExists != nullptr && !g_nativeBlockExists(id))
			return static_cast<uint16_t>(1u << 4);
		return packed;
	}
	return static_cast<uint16_t>(1u << 4);
}

std::size_t OcProtoTable::approxBytes() const
{
	return blockStates_.capacity() * sizeof(uint16_t) +
	       items_.capacity() * sizeof(OcProtoItem) +
	       hashes_.capacity() * sizeof(OcProtoHashEntry);
}

} // namespace protocol
