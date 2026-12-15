#pragma once

#include "Packet.h"

class NetHandler;

// net.minecraft.src.Packet206SetObjective (Java 1.5.2, protocol 61).
class Packet206SetObjective : public Packet
{
public:
	Packet206SetObjective() = default;

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	jstring objectiveName;
	jstring objectiveDisplayName;
	int_t change = 0; // 0=create, 1=remove, 2=update display name
};
