#pragma once

#include "Packet.h"

class NetHandler;
class Entity;

// net.minecraft.src.Packet19EntityAction
class Packet19EntityAction : public Packet
{
public:
	Packet19EntityAction() = default;
	Packet19EntityAction(Entity *entity, int_t state);
	// Java 1.6.4: action 6 = horse jump with (int)(power * 100), 7 = open horse inventory.
	Packet19EntityAction(Entity *entity, int_t state, int_t auxData);

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	int_t entityId = 0;
	int_t state = 0;
	int_t auxData = 0; // protocol 78 only (int after the action byte)
};
