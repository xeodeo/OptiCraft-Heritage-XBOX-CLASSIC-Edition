#include "Packet39AttachEntity.h"

#include "NetHandler.h"

void Packet39AttachEntity::readPacketData(std::istream &is)
{
	entityId = IOUtil::readInt(is);
	vehicleEntityId = IOUtil::readInt(is);
	attachState = Packet::hasHorseWire() ? IOUtil::readUnsignedByte(is) : 0;
}

void Packet39AttachEntity::writePacketData(std::ostream &os)
{
	IOUtil::writeInt(os, entityId);
	IOUtil::writeInt(os, vehicleEntityId);
	if (Packet::hasHorseWire())
		IOUtil::writeByte(os, attachState);
}

void Packet39AttachEntity::processPacket(NetHandler &nethandler)
{
	nethandler.handleAttachEntity(*this);
}

int_t Packet39AttachEntity::getPacketSize()
{
	return Packet::hasHorseWire() ? 9 : 8;
}
