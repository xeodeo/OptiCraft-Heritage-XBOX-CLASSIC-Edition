#pragma once

#include "Packet.h"

class NetHandler;

// net.minecraft.src.Packet205ClientCommand (Java 1.5.2, protocol 61).
// forceRespawn == 0 completes login after SharedKey; 1 requests respawn after death.
class Packet205ClientCommand : public Packet
{
public:
	Packet205ClientCommand() = default;
	explicit Packet205ClientCommand(int_t cmd) : forceRespawn(cmd) {}

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	int_t forceRespawn = 0;
};
