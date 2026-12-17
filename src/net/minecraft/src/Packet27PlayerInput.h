#pragma once

#include "Packet.h"

class NetHandler;

// net.minecraft.src.Packet27PlayerInput (Java 1.6.4, protocol 78, client -> server).
// Sent every tick while riding instead of position packets: in 1.6.4 the server moves
// the mount (horse, pig, boat, minecart) from these inputs and dismounts on sneak.
// Not the 1.2.5 Packet27Position (same id, different layout), which stays unregistered.
class Packet27PlayerInput : public Packet
{
public:
	Packet27PlayerInput() = default;
	Packet27PlayerInput(float strafe, float forward, bool jump, bool sneak);

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	float strafe = 0.0f;   // field_111017_a
	float forward = 0.0f;  // field_111015_b
	bool jump = false;     // field_111016_c
	bool sneak = false;    // field_111014_d

	// Translator only (never on a 78 wire): with a 1.9+ server the client drives the
	// mount, and the translator turns this into Vehicle Move (see Packet::clientDrivesVehicle).
	bool hasVehiclePos = false;
	double vehicleX = 0.0, vehicleY = 0.0, vehicleZ = 0.0;
	float vehicleYaw = 0.0f, vehiclePitch = 0.0f;
	bool vehicleOnGround = false;
};
