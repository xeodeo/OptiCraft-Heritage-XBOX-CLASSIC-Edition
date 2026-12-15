#include "Packet53BlockChange.h"

#include "NetHandler.h"

Packet53BlockChange::Packet53BlockChange() :
	xPosition(0),
	yPosition(0),
	zPosition(0),
	type(0),
	metadata(0)
{
	isChunkDataPacket = true;
}

void Packet53BlockChange::readPacketData(std::istream &is)
{
	xPosition = IOUtil::readInt(is);
	yPosition = IOUtil::readUnsignedByte(is);
	zPosition = IOUtil::readInt(is);
	// Java 1.5.2 (proto 61, Packet53BlockChange.java:31): 16-bit block ID (supports >255 / NewFeatures).
	type = static_cast<int_t>(static_cast<ushort_t>(IOUtil::readShort(is)));
	metadata = IOUtil::readUnsignedByte(is);
}

void Packet53BlockChange::writePacketData(std::ostream &os)
{
	IOUtil::writeInt(os, xPosition);
	os.put(static_cast<char>(yPosition));
	IOUtil::writeInt(os, zPosition);
	IOUtil::writeShort(os, type);
	os.put(static_cast<char>(metadata));
}

void Packet53BlockChange::processPacket(NetHandler &nethandler)
{
	nethandler.handleBlockChange(*this);
}

int_t Packet53BlockChange::getPacketSize()
{
	return 12;
}
