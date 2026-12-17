#pragma once

#include <vector>

#include "Packet.h"

class NetHandler;
class ItemStack;

// net.minecraft.src.Packet250CustomPayload
class Packet250CustomPayload : public Packet
{
public:
	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	// Exposes the protected item reader to the MC|TrList handler.
	ItemStack *readStackFrom(std::istream &is) { return readItemStack(is); }
	// New packet with this channel and payload (caller sends it).
	static Packet250CustomPayload *make(const jstring &channel, const std::vector<byte_t> &payload);

	jstring channel;
	int_t length = 0;
	std::vector<byte_t> data;
};
