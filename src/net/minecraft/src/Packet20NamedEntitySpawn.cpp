#include "Packet20NamedEntitySpawn.h"
#include "java/Arithmetic.h"

#include "NetHandler.h"
#include "EntityPlayer.h"
#include "MathHelper.h"
#include "InventoryPlayer.h"
#include "ItemStack.h"
#include "DataWatcher.h"
#include "WatchableObject.h"

Packet20NamedEntitySpawn::~Packet20NamedEntitySpawn()
{
	for (WatchableObject *wo : metadataWatchableObjects)
		delete wo;
	metadataWatchableObjects.clear();
}

Packet20NamedEntitySpawn::Packet20NamedEntitySpawn(EntityPlayer *entityplayer)
{
	entityId = entityplayer->entityId;
	name = entityplayer->username;
	xPosition = MathHelper::floor_double(entityplayer->posX * 32.0);
	yPosition = MathHelper::floor_double(entityplayer->posY * 32.0);
	zPosition = MathHelper::floor_double(entityplayer->posZ * 32.0);
	rotation = JavaArithmetic::byteFromBits(static_cast<ubyte_t>(JavaArithmetic::floatToInt((entityplayer->rotationYaw * 256.0f) / 360.0f)));
	pitch = JavaArithmetic::byteFromBits(static_cast<ubyte_t>(JavaArithmetic::floatToInt((entityplayer->rotationPitch * 256.0f) / 360.0f)));
	ItemStack *itemstack = entityplayer->inventory->getCurrentItem();
	currentItem = itemstack != nullptr ? itemstack->itemID : 0;
	metadata = entityplayer->getDataWatcher();
}

void Packet20NamedEntitySpawn::readPacketData(std::istream &is)
{
	for (WatchableObject *wo : metadataWatchableObjects)
		delete wo;
	metadataWatchableObjects.clear();
	entityId = IOUtil::readInt(is);
	name = Packet::readString(is, 16);
	xPosition = IOUtil::readInt(is);
	yPosition = IOUtil::readInt(is);
	zPosition = IOUtil::readInt(is);
	rotation = IOUtil::readByte(is);
	pitch = IOUtil::readByte(is);
	currentItem = IOUtil::readShort(is);
	// Java 1.5.2 (proto 61, Packet20NamedEntitySpawn.java:45): trailing DataWatcher list.
	metadataWatchableObjects = DataWatcher::readWatchableObjects(is);
}

void Packet20NamedEntitySpawn::writePacketData(std::ostream &os)
{
	IOUtil::writeInt(os, entityId);
	Packet::writeString(name, os);
	IOUtil::writeInt(os, xPosition);
	IOUtil::writeInt(os, yPosition);
	IOUtil::writeInt(os, zPosition);
	IOUtil::writeByte(os, rotation);
	IOUtil::writeByte(os, pitch);
	IOUtil::writeShort(os, currentItem);
	if (metadata != nullptr)
		metadata->writeWatchableObjects(os);
	else
		IOUtil::writeByte(os, 127);
}

void Packet20NamedEntitySpawn::processPacket(NetHandler &nethandler)
{
	nethandler.handleNamedEntitySpawn(*this);
}

int_t Packet20NamedEntitySpawn::getPacketSize()
{
	return 28;
}
