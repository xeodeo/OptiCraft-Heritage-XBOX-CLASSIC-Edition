#pragma once

#include "Packet.h"

class NetHandler;
class ItemStack;

// net.minecraft.src.Packet5PlayerInventory (Java 1.5.2, protocol 61).
class Packet5PlayerInventory : public Packet
{
public:
	Packet5PlayerInventory() = default;
	~Packet5PlayerInventory() override;

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	ItemStack *getItemSlot() const { return itemSlot; }
	ItemStack *releaseItemSlot();

	int_t entityID = 0;
	int_t slot = 0;
	ItemStack *itemSlot = nullptr;
	int_t itemID = -1;     // kept in sync for callers until handlePlayerInventory migrates to ItemStack
	int_t itemDamage = 0;
};
