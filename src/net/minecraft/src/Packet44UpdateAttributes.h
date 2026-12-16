#pragma once

#include <vector>

#include "Packet.h"
#include "AttributeModifier.h"

class NetHandler;

// net.minecraft.src.Packet44UpdateAttributes (Java 1.6.4, protocol 78, server -> client).
// Base value + modifiers of each attribute of a living entity: the player's own walking
// speed (with the sprint modifier), and the horse's speed, jump strength and max health.
class Packet44UpdateAttributes : public Packet
{
public:
	// Packet44UpdateAttributesSnapshot
	struct Snapshot
	{
		std::string name;
		double baseValue = 0.0;
		std::vector<AttributeModifier> modifiers;
	};

	Packet44UpdateAttributes() = default;

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	int_t entityId = 0;
	std::vector<Snapshot> snapshots;
};
