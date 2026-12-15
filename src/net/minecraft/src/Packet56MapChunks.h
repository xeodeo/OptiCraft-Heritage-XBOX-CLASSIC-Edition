#pragma once

#include "Packet.h"
#include <functional>
#include <vector>

class NetHandler;

// net.minecraft.src.Packet56MapChunks (Java 1.5.2, protocol 61).
// Keeps the wire payload compressed in the read queue and inflates column-by-column
// through a single bounded scratch buffer so Xbox (64 MB) and PS2 (32 MB) avoid the
// multi-megabyte burst allocation Java 1.5.2 does in Packet56MapChunks.readPacketData.
class Packet56MapChunks : public Packet
{
public:
	struct ColumnMeta
	{
		int_t chunkX = 0;
		int_t chunkZ = 0;
		int_t primaryMask = 0;
		int_t addMask = 0;
	};

	Packet56MapChunks();

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	bool hasSkyLight() const { return skyLightSent; }
	std::size_t columnCount() const { return columns.size(); }
	const std::vector<ColumnMeta> &getColumns() const { return columns; }

	// Streaming inflate: calls fn(meta, data, size, skyLightSent) once per column
	// using a single reusable column buffer (~30-197 KB peak instead of N*197 KB).
	bool forEachColumn(const std::function<void(const ColumnMeta &, const byte_t *, std::size_t, bool)> &fn) const;

	// Exact byte length of one decompressed column in this bulk payload.
	static std::size_t columnInflatedSize(int_t primaryMask, int_t addMask, bool skyLight);

private:
	bool skyLightSent = true;
	int_t dataLength = 0;
	std::vector<byte_t> compressedBuffer;
	std::vector<ColumnMeta> columns;
};
