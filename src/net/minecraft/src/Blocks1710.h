#pragma once

#include "BlockBreakable.h"
#include "BlockFlower.h"
#include "BlockLeaves.h"
#include "BlockLog.h"
#include "BlockPane.h"
#include "BlockSand.h"
#include "Block164Cube.h"
#include "ItemCloth.h"
#include "ItemMultiTextureTile.h"

// Java 1.7.10 blocks for the 1.7.10 build (buzon-xbox 227, step 3). Every
// texture is a cell of /blocks164.png (Blocks164.h), drawn from the 1.7.10 jar
// by scripts/port1710/build_data_1710.py. The ids are Java's own:
//   95 stained glass (was 1.2-1.6 BlockLockedChest), 160 stained glass pane,
//   161 leaves2, 162 log2, 163/164 acacia/dark oak stairs (plain BlockStairs),
//   174 packed ice, 175 double plant.
// Old blocks with new 1.7.10 metadata (dirt, sand, planks, sapling, red flower,
// wood slabs, logs) keep their classes; see Blocks164::markMetaBlock.

// BlockSand 1.7.10 (net/minecraft/block/BlockSand.java): metadata 1 is red sand.
// A subclass, because gravel and the anvil also derive from our BlockSand.
class BlockSand1710 : public BlockSand
{
public:
	BlockSand1710(int_t id, int_t texture);
	int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
	bool usesBlocks164Meta(int_t metadata) const override { return metadata == 1; }
	void getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;

protected:
	int_t damageDropped(int_t metadata) override { return metadata; }
};

// BlockFlower 1.7.10 type 1 (id 38, "red_flower"): poppy (the old rose cell)
// and the eight new small flowers by metadata (BlockFlower.java:13-25).
class BlockRedFlower1710 : public BlockFlower
{
public:
	BlockRedFlower1710(int_t id, int_t texture);
	int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
	bool usesBlocks164Meta(int_t metadata) const override { return metadata >= 1 && metadata <= 8; }
	void getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;

protected:
	int_t damageDropped(int_t metadata) override { return metadata; }
};

// BlockNewLog (id 162): acacia (0) and dark oak (1), axis in bits 2-3 like log.
class BlockNewLog : public BlockLog
{
public:
	explicit BlockNewLog(int_t id);
	const char *getTextureFile() const override;
	int_t idDropped(int_t metadata, Random &random) override;
	int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
	void getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;
};

// BlockNewLeaf (id 161): acacia (0) and dark oak (1). Biome foliage colour for
// both (1.7.10 BlockLeaves.colorMultiplier; only BlockOldLeaf has the fixed
// spruce/birch colours), saplings 4/5, apples from dark oak only.
class BlockNewLeaf : public BlockLeaves
{
public:
	BlockNewLeaf(int_t id);
	const char *getTextureFile() const override;
	int_t getRenderColor(int_t metadata) override;
	int_t colorMultiplier(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k) override;
	int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
	void getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;

protected:
	int_t damageDropped(int_t metadata) override { return (metadata & 3) + 4; }
	bool dropsApple(int_t metadata) const override { return (metadata & 3) == 1; }
	int_t saplingChance(int_t metadata) const override { (void)metadata; return 20; }
};

// BlockPackedIce (id 174): never melts, slippery as ice, drops nothing
// (BlockPackedIce.java: quantityDropped 0, slipperiness 0.98).
class BlockPackedIce : public Block164Cube
{
public:
	explicit BlockPackedIce(int_t id);
	int_t quantityDropped(Random &random) override { (void)random; return 0; }
};

// BlockStainedGlass (id 95): 16 colours, translucent pass, no drop without
// silk touch; faces against the same block are culled (BlockBreakable false).
class BlockStainedGlass1710 : public BlockBreakable
{
public:
	explicit BlockStainedGlass1710(int_t id);
	const char *getTextureFile() const override;
	int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
	int_t quantityDropped(Random &random) override { (void)random; return 0; }
	int_t getRenderBlockPass() override { return 1; }
	bool renderAsNormalBlock() override { return false; }
	bool func_50074_q() override { return true; }
	void getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;

protected:
	int_t damageDropped(int_t metadata) override { return metadata; }
};

// BlockStainedGlassPane (id 160): BlockPane with the colour by metadata.
class BlockStainedGlassPane1710 : public BlockPane
{
public:
	explicit BlockStainedGlassPane1710(int_t id);
	const char *getTextureFile() const override;
	int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
	int_t getSideTextureForMeta(int_t metadata) const override;
	int_t getRenderBlockPass() override { return 1; }
	void getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;

protected:
	int_t damageDropped(int_t metadata) override { return metadata; }
};

// BlockDoublePlant (id 175): two blocks high. The lower half keeps the type in
// bits 0-2, the upper half has bit 3 set and reads the type from below.
class BlockDoublePlant : public BlockFlower
{
public:
	explicit BlockDoublePlant(int_t id);
	const char *getTextureFile() const override;
	int_t getRenderType() override { return 40; }
	void setBlockBoundsBasedOnState(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k) override;
	bool canPlaceBlockAt(World *world, int_t i, int_t j, int_t k) override;
	bool canBlockStay(World *world, int_t i, int_t j, int_t k) override;
	void onNeighborBlockChange(World *world, int_t i, int_t j, int_t k, int_t l) override;
	void updateTick(World *world, int_t i, int_t j, int_t k, Random &random) override;
	int_t idDropped(int_t metadata, Random &random, int_t fortune) override;
	int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
	int_t colorMultiplier(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k) override;
	bool usesDefaultColorMultiplier() const override { return false; }
	void onBlockPlacedBy(World *world, int_t i, int_t j, int_t k, EntityLivingBase *entityliving) override;
	void harvestBlock(World *world, EntityPlayer *player, int_t i, int_t j, int_t k, int_t metadata) override;
	void onBlockHarvested(World *world, int_t x, int_t y, int_t z, int_t metadata, EntityPlayer *player) override;
	void getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;

	static bool isTop(int_t metadata) { return (metadata & 8) != 0; }
	static int_t typeOf(int_t metadata) { return metadata & 7; }
	// Plant type at a position, either half (func_149885_e).
	int_t typeAt(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k);
	// Cell of the top or bottom picture of a type (func_149888_a).
	static int_t halfTexture(bool top, int_t type);

protected:
	int_t damageDropped(int_t metadata) override { return isTop(metadata) ? 0 : (metadata & 7); }

private:
	void checkAndDrop(World *world, int_t i, int_t j, int_t k);
	bool shearGrass(World *world, int_t i, int_t j, int_t k, int_t metadata, EntityPlayer *player);
};

// ItemCloth names (tile.<block>.<dye colour>) with the block's own icon: the
// wool icon ItemCloth draws is wrong for the 2D stained pane item.
class ItemColoured1710 : public ItemCloth
{
public:
	ItemColoured1710(int id, Block *block);
	int getIconFromDamage(int damage) override;

private:
	Block *block1710;
};

// ItemLeaves for leaves2: icon and colour from BlockNewLeaf (ItemLeaves itself
// reads Block::leaves and the spruce/birch colours).
class ItemNewLeaves : public ItemMultiTextureTile
{
public:
	ItemNewLeaves(int id, Block *block, const char *const *names, int count);
	int getMetadata(int damage) override { return damage | 4; }
	int getColorFromDamage(int damage, int renderPass) override;

private:
	Block *leafBlock;
};

// ItemDoublePlant: the sunflower shows its flower head, the rest their top half;
// grass and fern get the fixed grass colour (ItemDoublePlant.java).
class ItemDoublePlant : public ItemMultiTextureTile
{
public:
	ItemDoublePlant(int id, Block *block, const char *const *names, int count);
	int getIconFromDamage(int damage) override;
	int getColorFromDamage(int damage, int renderPass) override;
};
