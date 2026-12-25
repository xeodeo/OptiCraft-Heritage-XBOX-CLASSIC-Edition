#pragma once

#include "TileEntity.h"

// Java 1.7.10 TileEntityFlowerPot: the pot keeps the planted item id and its data (any flower of
// the 1.7 set, all six saplings, fern...), which no longer fit in the block metadata.
class TileEntityFlowerPot : public TileEntity
{
public:
	TileEntityFlowerPot() = default;
	TileEntityFlowerPot(int_t itemId, int_t data) : flowerPotItem(itemId), flowerPotData(data), resolved(true) {}

	void writeToNBT(NBTTagCompound *nbttagcompound) override;
	void readFromNBT(NBTTagCompound *nbttagcompound) override;

	void setPlant(int_t itemId, int_t data);
	// Item id 0 = empty pot.
	int_t getFlowerPotItem();
	int_t getFlowerPotData();

	// A pot from a pre-1.7 save (or a client pot a server never described) has no tile entity
	// data: its plant is the old metadata code, as in Java 1.7.10 BlockFlowerPot.createNewTileEntity.
	bool isResolved() const { return resolved; }
	static void plantForLegacyMeta(int_t meta, int_t &itemId, int_t &data);

private:
	void resolveFromWorld();

	int_t flowerPotItem = 0;
	int_t flowerPotData = 0;
	bool resolved = false;
};
