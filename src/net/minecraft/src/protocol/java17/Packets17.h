#pragma once

// Packets that only Java 1.7.10 has, or that carry more there than the older classes can hold.
//
// They wait in NetworkManager's queue like any other Packet, so nothing of theirs may live in
// the OCPROTO section, which is unloaded outside multiplayer (platform/NetCodeSection.h): this
// file and Packets17.cpp stay in .text, and constructors and destructors are out of line so
// that the vtables are only emitted there.
//
// Their ids start at 300: one byte on the older wires, so no server can ask for them.

#include "Packet.h"
#include "Packet20NamedEntitySpawn.h"

#include <string>
#include <utility>
#include <vector>

namespace protocol
{
namespace java17
{

// S37PacketStatistics: the server's own counters by name ("achievement.mineWood").
class PacketStatistics17 final : public Packet
{
public:
	PacketStatistics17();
	~PacketStatistics17() override;
	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &handler) override;
	int_t getPacketSize() override;

	std::vector<std::pair<std::string, int_t>> values;
};

// S2BPacketChangeGameState 7 and 8: rain and thunder strength, decided by the server.
class PacketWeatherStrength17 final : public Packet
{
public:
	PacketWeatherStrength17();
	~PacketWeatherStrength17() override;
	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &handler) override;
	int_t getPacketSize() override;

	bool thunder = false;
	float strength = 0.0f;
};

// S3APacketTabComplete: one string per match.
class PacketTabComplete17 final : public Packet
{
public:
	PacketTabComplete17();
	~PacketTabComplete17() override;
	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &handler) override;
	int_t getPacketSize() override;

	std::vector<std::string> matches;
};

// S0CPacketSpawnPlayer: the older spawn plus the game profile. Handled as the older one, which
// asks it for the skin.
class PacketSpawnPlayer17 final : public Packet20NamedEntitySpawn
{
public:
	PacketSpawnPlayer17();
	~PacketSpawnPlayer17() override;
	int_t getPacketSize() override;

	// Address of the skin image in the profile, empty when it has none (offline servers).
	std::string skinUrl() const;

	std::string uuid;
	std::string textures; // the "textures" property: JSON in base64
};

} // namespace java17
} // namespace protocol
