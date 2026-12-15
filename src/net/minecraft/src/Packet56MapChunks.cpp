#include "Packet56MapChunks.h"

#include <stdexcept>
#include <zlib.h>

#include "NetHandler.h"

namespace
{
// Java 1.5.2 sends at most 5 columns per Packet56 (~20-120 KB compressed);
// cap conservatively so a malformed packet cannot exhaust console RAM.
constexpr int_t kMaxBulkColumns = 64;
constexpr int_t kMaxBulkCompressedBytes = 512 * 1024;
constexpr std::size_t kMaxSingleColumnBytes = 16u * 12288u + 256u; // 196,864 B

int_t popcount16(int_t mask)
{
	int_t count = 0;
	for (int_t i = 0; i < 16; ++i)
		count += (mask >> i) & 1;
	return count;
}
} // namespace

Packet56MapChunks::Packet56MapChunks()
{
	isChunkDataPacket = true;
}

std::size_t Packet56MapChunks::columnInflatedSize(int_t primaryMask, int_t addMask, bool skyLight)
{
	const std::size_t sections = static_cast<std::size_t>(popcount16(primaryMask & 0xffff));
	const std::size_t adds = static_cast<std::size_t>(popcount16(addMask & 0xffff));
	// Per primary section: 4096 LSB + 2048 meta + 2048 blockLight + [2048 skyLight].
	// Plus 2048 per add section + 256 biomes (always ground-up in Packet56).
	const std::size_t perSection = skyLight ? 10240u : 8192u;
	return sections * perSection + adds * 2048u + 256u;
}

void Packet56MapChunks::readPacketData(std::istream &is)
{
	const short_t count = IOUtil::readShort(is);
	dataLength = IOUtil::readInt(is);
	skyLightSent = IOUtil::readBoolean(is);

	if (count < 0 || count > kMaxBulkColumns)
		throw std::runtime_error("Invalid Packet56 column count: " + std::to_string(count));
	if (dataLength < 0 || dataLength > kMaxBulkCompressedBytes)
		throw std::runtime_error("Invalid Packet56 compressed size: " + std::to_string(dataLength));

	compressedBuffer.resize(static_cast<std::size_t>(dataLength));
	if (dataLength > 0)
	{
		is.read(reinterpret_cast<char *>(compressedBuffer.data()), dataLength);
		if (!is)
			throw std::runtime_error("Truncated Packet56MapChunks payload");
	}

	columns.resize(static_cast<std::size_t>(count));
	for (int_t i = 0; i < count; ++i)
	{
		ColumnMeta &col = columns[static_cast<std::size_t>(i)];
		col.chunkX = IOUtil::readInt(is);
		col.chunkZ = IOUtil::readInt(is);
		col.primaryMask = static_cast<int_t>(static_cast<ushort_t>(IOUtil::readShort(is)));
		col.addMask = static_cast<int_t>(static_cast<ushort_t>(IOUtil::readShort(is)));
	}
}

void Packet56MapChunks::writePacketData(std::ostream &os)
{
	IOUtil::writeShort(os, static_cast<int_t>(columns.size()));
	IOUtil::writeInt(os, dataLength);
	IOUtil::writeBoolean(os, skyLightSent);
	if (dataLength > 0 && !compressedBuffer.empty())
		os.write(reinterpret_cast<const char *>(compressedBuffer.data()), dataLength);
	for (const ColumnMeta &col : columns)
	{
		IOUtil::writeInt(os, col.chunkX);
		IOUtil::writeInt(os, col.chunkZ);
		IOUtil::writeShort(os, static_cast<int_t>(col.primaryMask & 0xffff));
		IOUtil::writeShort(os, static_cast<int_t>(col.addMask & 0xffff));
	}
}

bool Packet56MapChunks::forEachColumn(
    const std::function<void(const ColumnMeta &, const byte_t *, std::size_t, bool)> &fn) const
{
	if (columns.empty())
		return true;
	if (compressedBuffer.empty())
		return false;

	z_stream zs{};
	if (inflateInit(&zs) != Z_OK)
		return false;

	zs.next_in = reinterpret_cast<Bytef *>(const_cast<byte_t *>(compressedBuffer.data()));
	zs.avail_in = static_cast<uInt>(compressedBuffer.size());

	std::vector<byte_t> scratch;
	bool ok = true;
	for (const ColumnMeta &col : columns)
	{
		const std::size_t need = columnInflatedSize(col.primaryMask, col.addMask, skyLightSent);
		if (need > kMaxSingleColumnBytes)
		{
			ok = false;
			break;
		}
		if (scratch.size() < need)
			scratch.resize(need);

		std::size_t got = 0;
		while (got < need)
		{
			zs.next_out = reinterpret_cast<Bytef *>(scratch.data() + got);
			zs.avail_out = static_cast<uInt>(need - got);
			const int rc = inflate(&zs, Z_NO_FLUSH);
			got = need - static_cast<std::size_t>(zs.avail_out);
			if (rc == Z_STREAM_END)
				break;
			if (rc != Z_OK)
			{
				ok = false;
				break;
			}
			if (zs.avail_in == 0 && got < need)
			{
				ok = false;
				break;
			}
		}
		if (!ok || got < need)
		{
			ok = false;
			break;
		}
		fn(col, scratch.data(), need, skyLightSent);
	}

	inflateEnd(&zs);
	return ok;
}

void Packet56MapChunks::processPacket(NetHandler &nethandler)
{
	nethandler.handleMapChunks(*this);
}

int_t Packet56MapChunks::getPacketSize()
{
	return 6 + dataLength + 12 * static_cast<int_t>(columns.size());
}
