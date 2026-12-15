#pragma once

#include "Packet.h"

class NetHandler;
class NBTTagCompound;

// net.minecraft.src.Packet132TileEntityData (Java 1.5.2, protocol 61).
class Packet132TileEntityData : public Packet
{
public:
	Packet132TileEntityData();
	~Packet132TileEntityData() override;

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	int_t xPosition = 0;
	int_t yPosition = 0;
	int_t zPosition = 0;
	int_t actionType = 0;
	NBTTagCompound *customParamNbt = nullptr; // Java 1.5.2 NBT payload (spawner/cmdblock/beacon/skull)
	int_t customParam1 = 0;                   // kept for compatibility until Commit (c)
	int_t customParam2 = 0;
	int_t customParam3 = 0;
};
