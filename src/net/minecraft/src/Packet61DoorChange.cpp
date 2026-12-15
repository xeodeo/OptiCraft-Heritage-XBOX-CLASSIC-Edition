#include "Packet61DoorChange.h"

#include "NetHandler.h"

void Packet61DoorChange::readPacketData(std::istream &is)
{
	soundType = IOUtil::readInt(is);
	xPosition = IOUtil::readInt(is);
	yPosition = IOUtil::readUnsignedByte(is);
	zPosition = IOUtil::readInt(is);
	soundData = IOUtil::readInt(is);
	// Java 1.5.2 (proto 61, Packet61DoorChange.java:33): global sound flag (wither/dragon).
	disableRelativeVolume = IOUtil::readBoolean(is);
}

void Packet61DoorChange::writePacketData(std::ostream &os)
{
	IOUtil::writeInt(os, soundType);
	IOUtil::writeInt(os, xPosition);
	IOUtil::writeByte(os, static_cast<byte_t>(yPosition & 0xff));
	IOUtil::writeInt(os, zPosition);
	IOUtil::writeInt(os, soundData);
	IOUtil::writeBoolean(os, disableRelativeVolume);
}

void Packet61DoorChange::processPacket(NetHandler &nethandler)
{
	nethandler.handleDoorChange(*this);
}

int_t Packet61DoorChange::getPacketSize()
{
	return 21;
}
