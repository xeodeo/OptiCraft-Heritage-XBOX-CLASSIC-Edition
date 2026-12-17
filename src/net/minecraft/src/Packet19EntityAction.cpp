#include "Packet19EntityAction.h"

#include "NetHandler.h"
#include "Entity.h"

Packet19EntityAction::Packet19EntityAction(Entity *entity, int_t state) :
	entityId(entity->entityId),
	state(state)
{
}

Packet19EntityAction::Packet19EntityAction(Entity *entity, int_t state, int_t auxData) :
	entityId(entity->entityId),
	state(state),
	auxData(auxData)
{
}

void Packet19EntityAction::readPacketData(std::istream &is)
{
	entityId = IOUtil::readInt(is);
	state = IOUtil::readByte(is);
	if (Packet::hasHorseWire())
		auxData = IOUtil::readInt(is);
}

void Packet19EntityAction::writePacketData(std::ostream &os)
{
	IOUtil::writeInt(os, entityId);
	IOUtil::writeByte(os, state);
	if (Packet::hasHorseWire())
		IOUtil::writeInt(os, auxData);
}

void Packet19EntityAction::processPacket(NetHandler &nethandler)
{
	nethandler.handleEntityAction(*this);
}

int_t Packet19EntityAction::getPacketSize()
{
	return Packet::hasHorseWire() ? 9 : 5;
}
