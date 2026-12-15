#pragma once

#include "Packet.h"

class NetHandler;

// net.minecraft.src.Packet203AutoComplete (Java 1.5.2, protocol 61).
class Packet203AutoComplete : public Packet
{
public:
	Packet203AutoComplete() = default;
	explicit Packet203AutoComplete(const jstring &textIn) : text(textIn) {}

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	jstring text;
};
