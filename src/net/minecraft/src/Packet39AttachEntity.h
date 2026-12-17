#pragma once

#include "Packet.h"

class NetHandler;

// net.minecraft.src.Packet39AttachEntity
class Packet39AttachEntity : public Packet
{
public:
	Packet39AttachEntity() = default;

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	int_t entityId = 0;
	int_t vehicleEntityId = 0;
	// Java 1.6.4 (protocol 78) attachState: 0 = ride, 1 = lead. Protocol 61 has no byte
	// and only means riding; translators with horses add it (Packet::hasHorseWire).
	int_t attachState = 0;
};
