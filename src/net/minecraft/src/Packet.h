#pragma once

#include <map>
#include <typeindex>
#include <set>
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <iostream>
#include "java/Type.h"
#include "java/String.h"
#include "java/IOUtil.h"

class NetHandler;
class PacketCounter;
class ItemStack;
class NBTTagCompound;

// net.minecraft.src.Packet
class Packet
{
public:
	Packet();
	virtual ~Packet() = default;

	virtual void readPacketData(std::istream &is) = 0;
	virtual void writePacketData(std::ostream &os) = 0;
	virtual void processPacket(NetHandler &nethandler) = 0;
	virtual int_t getPacketSize() = 0;

	static void addIdClassMapping(int_t id, bool clientPacket, bool serverPacket, std::function<std::unique_ptr<Packet>()> factory);
	int_t getPacketId() const;
	static std::unique_ptr<Packet> getNewPacket(int_t id);
	static std::unique_ptr<Packet> readPacket(std::istream &is, bool flag);
	static void writePacket(Packet *packet, std::ostream &os);
	static void writeString(const jstring &s, std::ostream &os);
	static jstring readString(std::istream &is, int_t maxLen);
	// Protocol 61 (Java 1.5.2): ItemStack wire format always carries an NBT length
	// prefix (-1 when absent), shared by slots, DataWatcher type 5 and MC|TrList.
	static ItemStack *readItemStack(std::istream &is);
	static void writeItemStack(ItemStack *itemStack, std::ostream &os);
	static NBTTagCompound *readNBTTagCompound(std::istream &is);
	static void writeNBTTagCompound(NBTTagCompound *compound, std::ostream &os);
	static std::vector<byte_t> readBytesFromStream(std::istream &is);
	static void writeByteArray(std::ostream &os, const std::vector<byte_t> &bytes);

	// Wire dialect of the current connection: 78 (Java 1.6.4) or 61 (Java 1.5.2).
	// The 1.6.4 build talks 78 natively to 1.6.4 servers, but 1.5.2 servers and the protocol
	// translators (189/340/PreFlattening 1.9+/ModernJava/Bedrock/PreNetty) still produce and
	// parse 1.5.2 bytes (decodeWire61Packet). The 1.7 half of PreFlattening uses 78, its
	// format is nearly the same (IProtocolAdapter::wireDialect). Only 7 packets differ between
	// 61 and 78, so they switch on this instead of a 61<->78 bridge. NetworkManager sets
	// it once per connection, before its threads start; there is only ever one network
	// connection (split screen is local), so a single value is enough.
	static int_t wireProtocol() { return currentWireProtocol; }
	static void setWireProtocol(int_t proto) { currentWireProtocol = proto; }
	static bool isWire78() { return currentWireProtocol >= 78; }

	// Horses through a translator (encargo 212). Translators keep the 61 dialect (their
	// byte emitters, the 61 metadata remap, short health...), but a 1.8+ server has horses,
	// leads and a horse inventory, which only the 78 fields can carry. A translator that
	// delivers them turns this on: Packet19 then carries the jump power, Packet39 the lead
	// byte, Packet100 type 11 the horse id, horses skip the 61 metadata remap (the
	// translator writes the 1.6.4 layout, there is no 1.5.2 horse) and the client sends
	// Packet27 while riding. The translator emits/parses those bytes itself, so both ends
	// stay in this process; nothing reaches a 61 server.
	// clientDrivesVehicle: 1.9+ servers no longer move a mount ridden by a player (the
	// vanilla client simulates it and sends Vehicle Move), so the client runs the horse and
	// boat physics itself and Packet27 also carries the vehicle position.
	static bool hasHorseWire() { return currentWireProtocol >= 78 || translatorHorses; }
	// Native Java 1.7.10 connection (protocol/java17). The client then sends what that version
	// sends, when it sends it; with any other server it behaves as before. Set per connection,
	// like the dialect: single-player code must also ask for a multiplayer world.
	static bool isJava17() { return java17Connection; }
	static void setJava17(bool on) { java17Connection = on; }
	static bool clientDrivesVehicle() { return translatorHorses && translatorDrivesVehicle; }
	static void setTranslatorHorses(bool horses, bool clientDrives)
	{
		translatorHorses = horses;
		translatorDrivesVehicle = horses && clientDrives;
	}

public:
	bool isChunkDataPacket;
	long_t creationTimeMillis;

private:
	static std::map<int_t, std::function<std::unique_ptr<Packet>()>> packetIdToFactoryMap;
	static std::map<std::type_index, int_t> packetClassToIdMap;
	static std::set<int_t> clientPacketIdList;
	static std::set<int_t> serverPacketIdList;
	static std::map<int_t, std::unique_ptr<PacketCounter>> packetStats;
	static int_t totalPacketsCount;
	static volatile int_t currentWireProtocol;
	static volatile bool java17Connection;
	static volatile bool translatorHorses;
	static volatile bool translatorDrivesVehicle;
};
