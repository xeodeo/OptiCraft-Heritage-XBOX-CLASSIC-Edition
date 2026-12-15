#include "Packet29DestroyEntity.h"

#include "NetHandler.h"

void Packet29DestroyEntity::readPacketData(std::istream &is)
{
	// Java 1.5.2 (proto 61, Packet29DestroyEntity.java:17-22): byte count + count*int.
	const int_t count = IOUtil::readUnsignedByte(is);
	entityIds.resize(static_cast<std::size_t>(count));
	for (int_t i = 0; i < count; ++i)
		entityIds[static_cast<std::size_t>(i)] = IOUtil::readInt(is);
	entityId = entityIds.empty() ? 0 : entityIds[0];
}

void Packet29DestroyEntity::writePacketData(std::ostream &os)
{
	if (entityIds.empty() && entityId != 0)
	{
		IOUtil::writeByte(os, 1);
		IOUtil::writeInt(os, entityId);
		return;
	}
	const std::size_t count = entityIds.size() > 127 ? 127 : entityIds.size();
	IOUtil::writeByte(os, static_cast<byte_t>(count));
	for (std::size_t i = 0; i < count; ++i)
		IOUtil::writeInt(os, entityIds[i]);
}

void Packet29DestroyEntity::processPacket(NetHandler &nethandler)
{
	nethandler.handleDestroyEntity(*this);
}

int_t Packet29DestroyEntity::getPacketSize()
{
	return 1 + 4 * static_cast<int_t>(entityIds.size());
}
