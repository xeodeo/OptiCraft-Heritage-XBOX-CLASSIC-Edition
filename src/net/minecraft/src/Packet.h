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
	// The 1.6.4 build talks 78 natively to 1.6.4 servers, but 1.5.2 servers and every
	// protocol translator (189/340/PreFlattening/ModernJava/Bedrock/PreNetty) still
	// produce and parse 1.5.2 bytes (decodeWire61Packet). Only 7 packets differ between
	// 61 and 78, so they switch on this instead of a 61<->78 bridge. NetworkManager sets
	// it once per connection, before its threads start; there is only ever one network
	// connection (split screen is local), so a single value is enough.
	static int_t wireProtocol() { return currentWireProtocol; }
	static void setWireProtocol(int_t proto) { currentWireProtocol = proto; }
	static bool isWire78() { return currentWireProtocol >= 78; }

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
};
