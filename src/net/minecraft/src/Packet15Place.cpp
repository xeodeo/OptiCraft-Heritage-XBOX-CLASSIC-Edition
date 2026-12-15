#include "Packet15Place.h"

#include "NetHandler.h"
#include "ItemStack.h"

Packet15Place::Packet15Place(int_t x, int_t y, int_t z, int_t direction, ItemStack *itemstack,
                             float hitX, float hitY, float hitZ) :
	xPosition(x),
	yPosition(y),
	zPosition(z),
	direction(direction),
	itemStack(itemstack != nullptr ? itemstack->copy() : nullptr),
	ownsItemStack(itemstack != nullptr),
	xOffset(hitX),
	yOffset(hitY),
	zOffset(hitZ)
{
}

Packet15Place::~Packet15Place()
{
	if (ownsItemStack) delete itemStack;
}

void Packet15Place::readPacketData(std::istream &is)
{
	if (ownsItemStack) delete itemStack;
	itemStack = nullptr;
	ownsItemStack = false;
	xPosition = IOUtil::readInt(is);
	yPosition = IOUtil::readUnsignedByte(is);
	zPosition = IOUtil::readInt(is);
	direction = IOUtil::readUnsignedByte(is);
	itemStack = readItemStack(is);
	ownsItemStack = itemStack != nullptr;
	// Java 1.5.2 (proto 61, Packet15Place.java:37-39): cursor hit offsets (0..16).
	xOffset = static_cast<float>(IOUtil::readUnsignedByte(is)) / 16.0f;
	yOffset = static_cast<float>(IOUtil::readUnsignedByte(is)) / 16.0f;
	zOffset = static_cast<float>(IOUtil::readUnsignedByte(is)) / 16.0f;
}

void Packet15Place::writePacketData(std::ostream &os)
{
	IOUtil::writeInt(os, xPosition);
	IOUtil::writeByte(os, yPosition);
	IOUtil::writeInt(os, zPosition);
	IOUtil::writeByte(os, direction);
	writeItemStack(itemStack, os);
	IOUtil::writeByte(os, static_cast<byte_t>(static_cast<int_t>(xOffset * 16.0f)));
	IOUtil::writeByte(os, static_cast<byte_t>(static_cast<int_t>(yOffset * 16.0f)));
	IOUtil::writeByte(os, static_cast<byte_t>(static_cast<int_t>(zOffset * 16.0f)));
}

void Packet15Place::processPacket(NetHandler &nethandler)
{
	nethandler.handlePlace(*this);
}

int_t Packet15Place::getPacketSize()
{
	return 19;
}
