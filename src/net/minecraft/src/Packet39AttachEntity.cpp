#include "Packet39AttachEntity.h"

#include "NetHandler.h"

void Packet39AttachEntity::readPacketData(std::istream &is)
{
	entityId = IOUtil::readInt(is);
	vehicleEntityId = IOUtil::readInt(is);
	attachState = Packet::isWire78() ? IOUtil::readUnsignedByte(is) : 0;
}

void Packet39AttachEntity::writePacketData(std::ostream &os)
{
	IOUtil::writeInt(os, entityId);
	IOUtil::writeInt(os, vehicleEntityId);
	if (Packet::isWire78())
		IOUtil::writeByte(os, attachState);
}

void Packet39AttachEntity::processPacket(NetHandler &nethandler)
{
	nethandler.handleAttachEntity(*this);
}

int_t Packet39AttachEntity::getPacketSize()
{
	return Packet::isWire78() ? 9 : 8;
}
