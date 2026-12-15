#pragma once

#include "Packet.h"

class NetHandler;

// net.minecraft.src.Packet55BlockDestroy (Java 1.5.2, protocol 61).
class Packet55BlockDestroy : public Packet
{
public:
	Packet55BlockDestroy() = default;

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	int_t entityId = 0;
	int_t posX = 0;
	int_t posY = 0;
	int_t posZ = 0;
	int_t destroyedStage = 0;
};
