#pragma once

#include "Packet.h"

class NetHandler;

// net.minecraft.src.Packet62LevelSound (Java 1.5.2, protocol 61).
class Packet62LevelSound : public Packet
{
public:
	Packet62LevelSound() = default;

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	double getEffectX() const { return static_cast<double>(effectX) / 8.0; }
	double getEffectY() const { return static_cast<double>(effectY) / 8.0; }
	double getEffectZ() const { return static_cast<double>(effectZ) / 8.0; }
	float getPitch() const { return static_cast<float>(pitch) / 63.0f; }

	jstring soundName;
	int_t effectX = 0;
	int_t effectY = 0;
	int_t effectZ = 0;
	float volume = 1.0f;
	int_t pitch = 63;
};
