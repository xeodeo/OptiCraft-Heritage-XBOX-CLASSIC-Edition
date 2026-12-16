#pragma once

#include "Packet.h"

class NetHandler;

// net.minecraft.src.Packet133TileEditorOpen (Java 1.6.4, protocol 78, server -> client).
// A 1.6.4 server no longer lets the client open the sign editor on its own: after the
// sign is placed it sends this (type 0 = sign) with the block position.
class Packet133TileEditorOpen : public Packet
{
public:
	Packet133TileEditorOpen() = default;

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	int_t tileType = 0; // field_142037_a
	int_t xPosition = 0;
	int_t yPosition = 0;
	int_t zPosition = 0;
};
