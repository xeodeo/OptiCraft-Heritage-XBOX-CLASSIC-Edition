#pragma once

#include "Packet.h"
#include <vector>

class NetHandler;

// net.minecraft.src.Packet209SetPlayerTeam (Java 1.5.2, protocol 61).
class Packet209SetPlayerTeam : public Packet
{
public:
	Packet209SetPlayerTeam() = default;

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	jstring teamName;
	jstring teamDisplayName;
	jstring teamPrefix;
	jstring teamSuffix;
	std::vector<jstring> playerNames;
	int_t mode = 0; // 0=create, 1=remove, 2=update info, 3=add players, 4=remove players
	int_t friendlyFire = 0;
};
