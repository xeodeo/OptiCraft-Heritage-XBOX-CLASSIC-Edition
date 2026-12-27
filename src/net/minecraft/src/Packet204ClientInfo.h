#pragma once

#include "Packet.h"

class NetHandler;

// net.minecraft.src.Packet204ClientInfo (Java 1.5.2, protocol 61).
class Packet204ClientInfo : public Packet
{
public:
	Packet204ClientInfo() = default;
	Packet204ClientInfo(const jstring &lang, int_t renderDist, int_t chatVis,
	                    bool chatCol, int_t diff, bool cape);

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	jstring language = "en_US";
	int_t renderDistance = 0;
	int_t chatVisible = 0;
	bool chatColours = true;
	int_t gameDifficulty = 1;
	bool showCape = true;
	// Java 1.7.10 only (java17/PlayOut17): the view distance in chunks. Not in the older bytes.
	int_t renderDistanceChunks = 0;
};
