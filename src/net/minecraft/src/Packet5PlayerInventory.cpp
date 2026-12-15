#include "Packet5PlayerInventory.h"

#include "ItemStack.h"
#include "NetHandler.h"

Packet5PlayerInventory::~Packet5PlayerInventory()
{
	delete itemSlot;
	itemSlot = nullptr;
}

ItemStack *Packet5PlayerInventory::releaseItemSlot()
{
	ItemStack *out = itemSlot;
	itemSlot = nullptr;
	return out;
}

void Packet5PlayerInventory::readPacketData(std::istream &is)
{
	// Java 1.5.2 (proto 61, Packet5PlayerInventory.java:21-25): carries a full ItemStack with NBT.
	delete itemSlot;
	itemSlot = nullptr;
	entityID = IOUtil::readInt(is);
	slot = IOUtil::readShort(is);
	itemSlot = readItemStack(is);
	if (itemSlot != nullptr)
	{
		itemID = itemSlot->itemID;
		itemDamage = itemSlot->getItemDamage();
	}
	else
	{
		itemID = -1;
		itemDamage = 0;
	}
}

void Packet5PlayerInventory::writePacketData(std::ostream &os)
{
	IOUtil::writeInt(os, entityID);
	IOUtil::writeShort(os, slot);
	writeItemStack(itemSlot, os);
}

void Packet5PlayerInventory::processPacket(NetHandler &nethandler)
{
	nethandler.handlePlayerInventory(*this);
}

int_t Packet5PlayerInventory::getPacketSize()
{
	return 8;
}
