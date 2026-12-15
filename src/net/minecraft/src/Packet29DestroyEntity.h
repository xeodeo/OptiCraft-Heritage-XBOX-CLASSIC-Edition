#pragma once

#include "Packet.h"
#include <vector>

class NetHandler;

// net.minecraft.src.Packet29DestroyEntity (Java 1.5.2, protocol 61).
class Packet29DestroyEntity : public Packet
{
public:
	Packet29DestroyEntity() = default;

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	int_t entityId = 0; // first id (compatibility until Commit c switches handleDestroyEntity)
	std::vector<int_t> entityIds;
};
