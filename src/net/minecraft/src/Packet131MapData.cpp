#include "Packet131MapData.h"

#include "NetHandler.h"
#include <stdexcept>


Packet131MapData::Packet131MapData()
{
	isChunkDataPacket = true;
}

void Packet131MapData::readPacketData(std::istream &is)
{
	itemId = IOUtil::readShort(is);
	mapId = IOUtil::readShort(is);
	// Java 1.5.2 (proto 61, Packet131MapData.java:26): payload length widened from ubyte to ushort.
	const int_t len = static_cast<int_t>(static_cast<ushort_t>(IOUtil::readShort(is)));
	data.resize(static_cast<size_t>(len));
	if (len > 0)
	{
		is.read(reinterpret_cast<char*>(data.data()), len);
		if (!is)
			throw std::runtime_error("Truncated map data packet");
	}
}

void Packet131MapData::writePacketData(std::ostream &os)
{
	IOUtil::writeShort(os, itemId);
	IOUtil::writeShort(os, mapId);
	if (data.size() > 65535)
		throw std::runtime_error("Map data packet payload exceeds 65535 bytes");
	IOUtil::writeShort(os, static_cast<int_t>(data.size()));
	if (!data.empty())
		os.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
}

void Packet131MapData::processPacket(NetHandler &nethandler)
{
	nethandler.handleMapData(*this);
}

int_t Packet131MapData::getPacketSize()
{
	return 4 + (int_t)data.size();
}
