#include "Packet132TileEntityData.h"

#include "NBTTagCompound.h"
#include "NetHandler.h"

Packet132TileEntityData::Packet132TileEntityData()
{
	isChunkDataPacket = true;
}

Packet132TileEntityData::~Packet132TileEntityData()
{
	delete customParamNbt;
	customParamNbt = nullptr;
}

void Packet132TileEntityData::readPacketData(std::istream &is)
{
	delete customParamNbt;
	customParamNbt = nullptr;
	xPosition = IOUtil::readInt(is);
	yPosition = IOUtil::readShort(is);
	zPosition = IOUtil::readInt(is);
	actionType = IOUtil::readByte(is);
	// Java 1.5.2 (proto 61, Packet132TileEntityData.java:32): NBT compound replaces 3 legacy ints.
	customParamNbt = readNBTTagCompound(is);
}

void Packet132TileEntityData::writePacketData(std::ostream &os)
{
	IOUtil::writeInt(os, xPosition);
	IOUtil::writeShort(os, yPosition);
	IOUtil::writeInt(os, zPosition);
	IOUtil::writeByte(os, static_cast<byte_t>(actionType));
	writeNBTTagCompound(customParamNbt, os);
}

void Packet132TileEntityData::processPacket(NetHandler &nethandler)
{
	nethandler.handleTileEntityData(*this);
}

int_t Packet132TileEntityData::getPacketSize()
{
	return 25;
}
