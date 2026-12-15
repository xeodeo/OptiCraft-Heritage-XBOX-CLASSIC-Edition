#include "Packet55BlockDestroy.h"

#include "NetHandler.h"

void Packet55BlockDestroy::readPacketData(std::istream &is)
{
	entityId = IOUtil::readInt(is);
	posX = IOUtil::readInt(is);
	posY = IOUtil::readInt(is);
	posZ = IOUtil::readInt(is);
	destroyedStage = IOUtil::readUnsignedByte(is);
}

void Packet55BlockDestroy::writePacketData(std::ostream &os)
{
	IOUtil::writeInt(os, entityId);
	IOUtil::writeInt(os, posX);
	IOUtil::writeInt(os, posY);
	IOUtil::writeInt(os, posZ);
	IOUtil::writeByte(os, static_cast<byte_t>(destroyedStage));
}

void Packet55BlockDestroy::processPacket(NetHandler &nethandler)
{
	nethandler.handleBlockDestroy(*this);
}

int_t Packet55BlockDestroy::getPacketSize()
{
	return 17;
}
