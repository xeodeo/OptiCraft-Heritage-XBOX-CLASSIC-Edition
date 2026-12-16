#pragma once

#include "Packet.h"

class NetHandler;

// net.minecraft.src.Packet8UpdateHealth
class Packet8UpdateHealth : public Packet
{
public:
	Packet8UpdateHealth() = default;

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	// Java 1.6.4 (protocol 78) sends the health as a float (half hearts are real);
	// protocol 61 sent a short. Kept as float either way.
	float healthMP = 0.0f;
	int_t food = 0;
	float foodSaturation = 0.0f;
	float &health = healthMP;
};
