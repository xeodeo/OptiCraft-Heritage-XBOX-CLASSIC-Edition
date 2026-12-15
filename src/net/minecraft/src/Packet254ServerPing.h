#pragma once

#include "Packet.h"

class NetHandler;

// net.minecraft.src.Packet254ServerPing (Java 1.5.2, protocol 61: 0xFE 0x01)
class Packet254ServerPing : public Packet
{
public:
	void readPacketData(std::istream &is) override
	{
		readSuccessfully = is.good() ? IOUtil::readByte(is) : 0;
	}
	void writePacketData(std::ostream &os) override
	{
		IOUtil::writeByte(os, 1);
	}
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override { return 1; }

	int_t readSuccessfully = 0;
};
