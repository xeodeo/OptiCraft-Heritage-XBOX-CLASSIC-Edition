#include "MapGenStructureData.h"

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <sstream>

#include "ChunkCoordIntPair.h"
#include "CompressedStreamTools.h"
#include "MapGenStructureIO.h"
#include "NBTBase.h"
#include "NBTTagCompound.h"
#include "StructureStart.h"
#include "platform/Log.h"
#include "platform/Storage.h"

namespace
{
// Upper bound for the decompressed file while merging or restoring (about 150
// mineshafts' worth). Reading it costs this much RAM for a moment, so past it
// the file is left as it is rather than risk the 64 MB heap: starts are then
// rebuilt from the seed alone, as 1.5.2 always did.
constexpr std::size_t kMaxRawBytes = 2u * 1024u * 1024u;
// An autosave writes the pending starts once they pass this.
constexpr std::size_t kAutosaveFlushBytes = 256u * 1024u;

// Minimal reader over raw (uncompressed) NBT, used to walk the file without
// creating tags. Every read is bounds-checked; a short or corrupt buffer just
// sets ok = false.
struct RawReader
{
	const unsigned char *data;
	std::size_t size;
	std::size_t pos = 0;
	bool ok = true;

	bool need(std::size_t n)
	{
		if (!ok || n > size - pos)
		{
			ok = false;
			return false;
		}
		return true;
	}
	unsigned u8()
	{
		if (!need(1)) return 0;
		return data[pos++];
	}
	unsigned u16()
	{
		if (!need(2)) return 0;
		const unsigned v = (static_cast<unsigned>(data[pos]) << 8) | data[pos + 1];
		pos += 2;
		return v;
	}
	std::int32_t i32()
	{
		if (!need(4)) return 0;
		const std::uint32_t v = (static_cast<std::uint32_t>(data[pos]) << 24) |
		                        (static_cast<std::uint32_t>(data[pos + 1]) << 16) |
		                        (static_cast<std::uint32_t>(data[pos + 2]) << 8) |
		                        static_cast<std::uint32_t>(data[pos + 3]);
		pos += 4;
		return static_cast<std::int32_t>(v);
	}
	void skip(std::size_t n)
	{
		if (need(n)) pos += n;
	}
	std::string name()
	{
		const unsigned len = u16();
		if (!need(len)) return std::string();
		std::string s(reinterpret_cast<const char *>(data + pos), len);
		pos += len;
		return s;
	}
};

void skipPayload(RawReader &r, unsigned type, int depth)
{
	if (!r.ok || depth > 64)
	{
		r.ok = false;
		return;
	}
	switch (type)
	{
	case 1: r.skip(1); break;
	case 2: r.skip(2); break;
	case 3: r.skip(4); break;
	case 4: r.skip(8); break;
	case 5: r.skip(4); break;
	case 6: r.skip(8); break;
	case 7:
	{
		const std::int32_t len = r.i32();
		if (len < 0) r.ok = false; else r.skip(static_cast<std::size_t>(len));
		break;
	}
	case 8: r.skip(r.u16()); break;
	case 9:
	{
		const unsigned elem = r.u8();
		const std::int32_t count = r.i32();
		if (count < 0) { r.ok = false; break; }
		for (std::int32_t i = 0; i < count && r.ok; ++i)
			skipPayload(r, elem, depth + 1);
		break;
	}
	case 10:
		for (;;)
		{
			const unsigned child = r.u8();
			if (!r.ok || child == 0) break;
			r.skip(r.u16());
			skipPayload(r, child, depth + 1);
		}
		break;
	case 11:
	{
		const std::int32_t count = r.i32();
		if (count < 0 || static_cast<std::size_t>(count) > (r.size - r.pos) / 4) r.ok = false;
		else r.skip(static_cast<std::size_t>(count) * 4);
		break;
	}
	default:
		r.ok = false;
		break;
	}
}

// Java MapGenStructureData.func_143042_b: "[" + chunkX + "," + chunkZ + "]".
std::string featureName(int_t chunkX, int_t chunkZ)
{
	return "[" + std::to_string(chunkX) + "," + std::to_string(chunkZ) + "]";
}

bool parseFeatureName(const std::string &s, int_t &chunkX, int_t &chunkZ)
{
	if (s.size() < 5 || s.front() != '[' || s.back() != ']')
		return false;
	const char *begin = s.c_str() + 1;
	char *end = nullptr;
	const long x = std::strtol(begin, &end, 10);
	if (end == begin || *end != ',')
		return false;
	const char *zBegin = end + 1;
	const long z = std::strtol(zBegin, &end, 10);
	if (end == zBegin || *end != ']')
		return false;
	chunkX = static_cast<int_t>(x);
	chunkZ = static_cast<int_t>(z);
	return true;
}

struct FeatureSpan
{
	ulong_t key;
	std::size_t begin;
	std::size_t end;
};

// Finds root -> "data" -> "Features" and lists its children, each as the byte
// range of the whole named tag (type, name and payload). Returns false if the
// buffer is not a well-formed structure file.
bool listFeatures(const std::vector<char> &raw, std::vector<FeatureSpan> &out)
{
	RawReader r{reinterpret_cast<const unsigned char *>(raw.data()), raw.size()};
	if (r.u8() != 10)
		return false;
	r.skip(r.u16());
	for (;;)
	{
		const unsigned type = r.u8();
		if (!r.ok) return false;
		if (type == 0) return true;
		const std::string tagName = r.name();
		if (type != 10 || tagName != "data")
		{
			skipPayload(r, type, 0);
			continue;
		}
		for (;;)
		{
			const unsigned dataType = r.u8();
			if (!r.ok) return false;
			if (dataType == 0) break;
			const std::string dataName = r.name();
			if (dataType != 10 || dataName != "Features")
			{
				skipPayload(r, dataType, 0);
				continue;
			}
			for (;;)
			{
				const std::size_t begin = r.pos;
				const unsigned entryType = r.u8();
				if (!r.ok) return false;
				if (entryType == 0) break;
				const std::string entryName = r.name();
				skipPayload(r, entryType, 0);
				if (!r.ok) return false;
				int_t chunkX = 0;
				int_t chunkZ = 0;
				if (entryType == 10 && parseFeatureName(entryName, chunkX, chunkZ))
					out.push_back(FeatureSpan{ChunkCoordIntPair::chunkXZ2Long(chunkX, chunkZ), begin, r.pos});
			}
		}
	}
}

void putU16Name(std::vector<char> &out, const char *s)
{
	const std::size_t len = std::char_traits<char>::length(s);
	out.push_back(static_cast<char>((len >> 8) & 0xFF));
	out.push_back(static_cast<char>(len & 0xFF));
	out.insert(out.end(), s, s + len);
}

NBTTagCompound *parseEntry(const char *bytes, std::size_t size)
{
	std::string copy(bytes, size);
	std::istringstream input(copy, std::ios::binary);
	std::unique_ptr<NBTBase> tag(NBTBase::readTag(input));
	NBTTagCompound *compound = dynamic_cast<NBTTagCompound *>(tag.get());
	if (compound == nullptr)
		return nullptr;
	tag.release();
	return compound;
}
}

MapGenStructureData::MapGenStructureData(const char *structureName, const std::string &path)
	: name(structureName), filePath(path)
{
}

bool MapGenStructureData::readRawFileLocked(std::vector<char> &raw)
{
	raw.clear();
	if (filePath.empty() || !PlatformStorage::exists(filePath))
		return false;
	std::vector<unsigned char> bytes;
	if (!PlatformStorage::readFile(filePath, bytes) || bytes.empty())
		return false;
	std::vector<char> compressed(bytes.begin(), bytes.end());
	bytes.clear();
	bytes.shrink_to_fit();
	if (!CompressedStreamTools::gunzipBytes(compressed, raw, kMaxRawBytes))
	{
		MC_LOG_WARN("struct", "data/%s.dat: unreadable or larger than %u bytes\n",
		            name.c_str(), static_cast<unsigned>(kMaxRawBytes));
		raw.clear();
		return false;
	}
	return true;
}

void MapGenStructureData::ensureIndexLocked()
{
	if (indexed)
		return;
	indexed = true;
	std::vector<char> raw;
	if (!readRawFileLocked(raw))
		return;
	std::vector<FeatureSpan> spans;
	listFeatures(raw, spans);
	for (const FeatureSpan &span : spans)
		savedKeys.insert(span.key);
	MC_LOG_INFO("struct", "data/%s.dat: %u saved starts\n", name.c_str(), static_cast<unsigned>(spans.size()));
}

bool MapGenStructureData::knows(ulong_t key)
{
	std::lock_guard<PlatformMutex> lock(mutex);
	ensureIndexLocked();
	return savedKeys.count(key) != 0 || pending.count(key) != 0;
}

void MapGenStructureData::record(ulong_t key, int_t chunkX, int_t chunkZ, const StructureStart *start)
{
	if (filePath.empty())
		return;
	std::unique_ptr<NBTTagCompound> tag(MapGenStructureIO::writeStart(name.c_str(), start, chunkX, chunkZ));
	if (!tag)
		return;
	tag->setName(featureName(chunkX, chunkZ));
	std::ostringstream output(std::ios::binary);
	NBTBase::writeTag(tag.get(), output);
	std::string bytes = output.str();

	std::lock_guard<PlatformMutex> lock(mutex);
	auto it = pending.find(key);
	if (it != pending.end())
	{
		pendingBytes -= it->second.size();
		it->second.swap(bytes);
		pendingBytes += it->second.size();
	}
	else
	{
		pendingBytes += bytes.size();
		pending.emplace(key, std::move(bytes));
	}
}

bool MapGenStructureData::restore(ulong_t key, StructureStart *start)
{
	std::lock_guard<PlatformMutex> lock(mutex);
	std::unique_ptr<NBTTagCompound> tag;
	try
	{
		auto it = pending.find(key);
		if (it != pending.end())
		{
			// Written this session and dropped from the cache since: the pending
			// bytes are newer than the file.
			tag.reset(parseEntry(it->second.data(), it->second.size()));
		}
		else
		{
			ensureIndexLocked();
			if (savedKeys.count(key) == 0)
				return false;
			std::vector<char> raw;
			if (!readRawFileLocked(raw))
				return false;
			std::vector<FeatureSpan> spans;
			listFeatures(raw, spans);
			for (const FeatureSpan &span : spans)
			{
				if (span.key == key)
				{
					tag.reset(parseEntry(raw.data() + span.begin, span.end - span.begin));
					break;
				}
			}
		}
		if (!tag)
			return false;
		const bool restored = MapGenStructureIO::restoreStart(start, tag.get());
		if (!restored)
			MC_LOG_WARN("struct", "data/%s.dat: saved start %s does not match the seed, kept the rebuilt one\n",
			            name.c_str(), tag->getKey().c_str());
		return restored;
	}
	catch (...)
	{
		return false;
	}
}

void MapGenStructureData::flush(bool onlyIfLarge)
{
	std::lock_guard<PlatformMutex> lock(mutex);
	if (pending.empty() || filePath.empty())
		return;
	if (onlyIfLarge && pendingBytes < kAutosaveFlushBytes)
		return;
	try
	{
		ensureIndexLocked();
		std::vector<char> raw;
		std::vector<FeatureSpan> spans;
		const bool hasFile = PlatformStorage::exists(filePath) && PlatformStorage::getFileSize(filePath) > 0;
		const bool readOk = readRawFileLocked(raw);
		if ((hasFile && !readOk) || (readOk && !listFeatures(raw, spans)))
		{
			// A file we cannot read or walk is never overwritten. The pending
			// starts are dropped so they do not pile up in RAM; Java rebuilds a
			// missing start from the seed just as this port does.
			MC_LOG_WARN("struct", "data/%s.dat: cannot merge, %u pending starts dropped\n",
			            name.c_str(), static_cast<unsigned>(pending.size()));
			pending.clear();
			pendingBytes = 0;
			return;
		}

		std::size_t keptBytes = 0;
		for (const FeatureSpan &span : spans)
			keptBytes += span.end - span.begin;
		std::vector<char> out;
		out.reserve(keptBytes + pendingBytes + 32);
		// Root compound named "", as Java's MapStorage writes it.
		out.push_back(10);
		putU16Name(out, "");
		out.push_back(10);
		putU16Name(out, "data");
		out.push_back(10);
		putU16Name(out, "Features");
		for (const FeatureSpan &span : spans)
		{
			if (pending.count(span.key) == 0)
				out.insert(out.end(), raw.begin() + static_cast<std::ptrdiff_t>(span.begin),
				           raw.begin() + static_cast<std::ptrdiff_t>(span.end));
		}
		raw.clear();
		raw.shrink_to_fit();
		for (const auto &entry : pending)
			out.insert(out.end(), entry.second.begin(), entry.second.end());
		out.push_back(0); // end Features
		out.push_back(0); // end data
		out.push_back(0); // end root

		const std::vector<char> compressed = CompressedStreamTools::gzipBytes(out);
		out.clear();
		out.shrink_to_fit();
		if (compressed.empty() || !PlatformStorage::writeFile(filePath, compressed.data(), compressed.size()))
		{
			MC_LOG_WARN("struct", "data/%s.dat: write failed\n", name.c_str());
			return;
		}
		for (const auto &entry : pending)
			savedKeys.insert(entry.first);
		pending.clear();
		pendingBytes = 0;
	}
	catch (...)
	{
	}
}
