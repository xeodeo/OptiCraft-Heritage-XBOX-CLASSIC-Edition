#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace protocol
{

constexpr uint32_t kOcProtoMagic = 0x5250434Fu; // "OCPR" little-endian
constexpr uint32_t kBedrockOcProtoId = 0xBED20C00u;

struct OcProtoItem
{
	int16_t id = -1;
	int16_t damage = 0;
};

struct OcProtoHashEntry
{
	uint32_t hash = 0;
	uint16_t packed = 0;
};

// Loads ONE active .ocproto binary table from proto.pak (or disk fallback),
// keeping active RAM usage small (~20-210 KB depending on protocol) and freeing
// all tables automatically upon destruction.
class OcProtoTable
{
public:
	static uint32_t fnv1a32(const std::string &s);
	static std::string canonicalizeIdentifier(const std::string &name);

	bool loadJava(int javaProtocolId, const std::string &explicitPakPath = "");
	bool loadBedrock(const std::string &explicitPakPath = "");
	bool loadFromMemory(const uint8_t *data, std::size_t size, uint32_t expectedProto = 0);
	void clear();

	bool isLoaded() const { return loaded_; }
	uint32_t protoId() const { return protoId_; }

	// Returns packed (nativeBlockId << 4) | (nativeMeta & 0xF).
	uint16_t mapBlockState(uint32_t wireStateId) const;
	// Handles Bedrock negative signed item IDs (+2048 offset) automatically.
	OcProtoItem mapItem(int32_t wireItemId) const;
	// Reverse of mapItem: the first wire item whose native id+damage match (then id with damage 0,
	// then id alone). -1 if none. Linear scan: only used for the rare client->server item stacks.
	int32_t findWireItem(int16_t nativeId, int16_t damage) const;
	// Binary search over sorted FNV-1a 32 hashes (Bedrock network_id & name hashes).
	bool mapHash(uint32_t fnvHash, uint16_t &outPacked) const;
	uint16_t mapBlockName(const std::string &name) const;

	std::size_t blockStateCount() const { return blockStates_.size(); }
	std::size_t itemCount() const { return items_.size(); }
	std::size_t hashCount() const { return hashes_.size(); }
	std::size_t approxBytes() const;

private:
	bool loadEntryFromPak(const std::string &entryKey, uint32_t expectedProto,
	                      const std::string &explicitPakPath);

	bool loaded_ = false;
	uint32_t protoId_ = 0;
	std::vector<uint16_t> blockStates_;
	std::vector<OcProtoItem> items_;
	std::vector<OcProtoHashEntry> hashes_;
};

} // namespace protocol
