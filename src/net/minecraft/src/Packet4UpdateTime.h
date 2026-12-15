#pragma once

#include "Packet.h"

class NetHandler;

// net.minecraft.src.Packet4UpdateTime
class Packet4UpdateTime : public Packet
{
public:
	Packet4UpdateTime() = default;

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	long_t worldAge = 0; // total world ticks in Java 1.5.2 (proto 61)
	long_t time = 0;
};
