#pragma once

#include "Packet.h"

class NetHandler;

// net.minecraft.src.Packet63WorldParticles (Java 1.5.2, protocol 61).
class Packet63WorldParticles : public Packet
{
public:
	Packet63WorldParticles() = default;

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	jstring particleName;
	float posX = 0.0f;
	float posY = 0.0f;
	float posZ = 0.0f;
	float offsetX = 0.0f;
	float offsetY = 0.0f;
	float offsetZ = 0.0f;
	float speed = 0.0f;
	int_t quantity = 0;
};
