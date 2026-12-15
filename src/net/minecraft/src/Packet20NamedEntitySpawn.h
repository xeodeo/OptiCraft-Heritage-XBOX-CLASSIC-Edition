#pragma once

#include "Packet.h"
#include <vector>

class NetHandler;
class EntityPlayer;
class DataWatcher;
class WatchableObject;

// net.minecraft.src.Packet20NamedEntitySpawn (Java 1.5.2, protocol 61).
class Packet20NamedEntitySpawn : public Packet
{
public:
	Packet20NamedEntitySpawn() = default;
	~Packet20NamedEntitySpawn() override;
	Packet20NamedEntitySpawn(EntityPlayer *entityplayer);

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	const std::vector<WatchableObject *> &getWatchedMetadata() const { return metadataWatchableObjects; }

	int_t entityId = 0;
	jstring name;
	int_t xPosition = 0;
	int_t yPosition = 0;
	int_t zPosition = 0;
	byte_t rotation = 0;
	byte_t pitch = 0;
	int_t currentItem = 0;

private:
	DataWatcher *metadata = nullptr;
	std::vector<WatchableObject *> metadataWatchableObjects;
};
