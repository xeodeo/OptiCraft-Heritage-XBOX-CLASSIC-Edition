#pragma once

#include <string>
#include "TileEntity.h"
#include "java/Random.h"

class NBTTagCompound;

// net.minecraft.src.TileEntityEnchantmentTable
class TileEntityEnchantmentTable : public TileEntity
{
public:
	TileEntityEnchantmentTable();
	void writeToNBT(NBTTagCompound *nbttagcompound) override;
	void readFromNBT(NBTTagCompound *nbttagcompound) override;
	void updateEntity() override;

	std::string getCustomName() const { return isCustomNameSet() ? customName : "container.enchant"; }
	bool isCustomNameSet() const { return !customName.empty(); }
	void setCustomName(const std::string &name) { customName = name; }

	int_t tickCount;
	float pageFlip;
	float pageFlipPrev;
	float field_40061_d;
	float field_40062_e;
	float bookSpread;
	float bookSpreadPrev;
	float bookRotation2;
	float bookRotationPrev;
	float bookRotation;

private:
	static Random rand;
	std::string customName;
};
