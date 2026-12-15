#pragma once

#include "Packet.h"

class NetHandler;

// net.minecraft.src.Packet208SetDisplayObjective (Java 1.5.2, protocol 61).
class Packet208SetDisplayObjective : public Packet
{
public:
	Packet208SetDisplayObjective() = default;

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	int_t scoreboardPosition = 0; // 0=list, 1=sidebar, 2=belowName
	jstring scoreName;
};
