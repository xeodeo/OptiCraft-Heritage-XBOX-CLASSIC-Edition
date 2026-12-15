#pragma once

#include "Packet.h"

class NetHandler;

// net.minecraft.src.Packet207SetScore (Java 1.5.2, protocol 61).
class Packet207SetScore : public Packet
{
public:
	Packet207SetScore() = default;

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	jstring itemName;
	jstring scoreName;
	int_t value = 0;
	int_t updateOrRemove = 0; // 0=update, 1=remove
};
