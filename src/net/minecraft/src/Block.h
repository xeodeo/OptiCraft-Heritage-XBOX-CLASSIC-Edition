#pragma once

#include <vector>

#include "java/Type.h"
#include "java/String.h"

class Random;

class Material;
class IBlockAccess;
class AxisAlignedBB;
class World;
class Vec3D;
class MovingObjectPosition;
class EntityPlayer;
class EntityLivingBase;
class Entity;
class ItemStack;
class StepSound;
class Explosion;
class TileEntity;
class CreativeTabs;

class BlockGrass;
class BlockLeaves;
class BlockTallGrass;
class BlockDeadBush;
class BlockPistonExtension;
class BlockPistonMoving;
class BlockFlower;
class BlockFire;
class BlockPortal;
class BlockVine;
class BlockMushroomCap;
class BlockMycelium;
class BlockLilyPad;

// net.minecraft.src.Block
class Block
{
protected:
	Block(int_t i, Material *material);
	Block(int_t i, int_t j, Material *material);

	virtual Block *setRequiresSelfNotify();

	virtual void initializeBlock();

	virtual Block *setStepSound(StepSound *stepsound);
	virtual Block *setLightOpacity(int_t i);
	virtual Block *setLightValue(float f);
	virtual Block *setResistance(float f);

public:
	static bool isNormalCube(int_t blockId);
	virtual bool renderAsNormalBlock();
	virtual bool getBlocksMovement(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k);
	virtual int_t getRenderType();

protected:
	virtual Block *setHardness(float f);
	virtual Block *setBlockUnbreakable();

public:
	virtual float getHardness();
	bool getTickRandomly() const;
	bool hasTileEntity() const;

protected:
	virtual Block *setTickOnLoad(bool flag);
	virtual Block *setTickRandomly(bool flag);

public:
	virtual void setBlockBounds(float f, float f1, float f2, float f3, float f4, float f5);

	virtual float getBlockBrightness(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k);
	virtual int_t getMixedBrightnessForBlock(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k);
	virtual bool shouldSideBeRendered(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t l);
	// Not in Java: lets RenderBlocks skip the shouldSideBeRendered virtual
	// dispatch (and the isBlockOpaqueCube call inside it) for the common case.
	// True for every block using the base implementation above; the handful of
	// overrides (fluids, ice, leaves, stairs/slabs, snow, portal, breakable,
	// redstone repeater) return false so they keep going through the real
	// virtual call unchanged. See usesDefaultFaceCullingLookup.
	virtual bool usesDefaultFaceCulling() const { return true; }
	virtual bool getIsBlockSolid(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t l);
	virtual bool isBlockSolid(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t l);
	virtual int_t getBlockTexture(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t l);
	// True when the world-aware texture lookup is exactly the base metadata/side path.
	// PC Legacy samples the side/metadata table once and only uses it for blocks
	// that keep this contract. World-dependent overrides return false.
	virtual bool usesDefaultWorldTextureLookup() const { return true; }
	// True when colorMultiplier is exactly the base white multiplier.
	virtual bool usesDefaultColorMultiplier() const { return true; }
	virtual int_t getBlockTextureFromSideAndMetadata(int_t i, int_t j);
	virtual int_t getBlockTextureFromSide(int_t i);

	virtual AxisAlignedBB *getSelectedBoundingBoxFromPool(World *world, int_t i, int_t j, int_t k);
	virtual void getCollidingBoundingBoxes(World *world, int_t i, int_t j, int_t k, AxisAlignedBB *axisalignedbb, std::vector<AxisAlignedBB *> &arraylist);
	virtual AxisAlignedBB *getCollisionBoundingBoxFromPool(World *world, int_t i, int_t j, int_t k);

	virtual bool isOpaqueCube();
	// Not in Java: true when isOpaqueCube() is immutable after block registration.
	// PC Legacy can then use opaqueCubeLookup without a virtual call. Blocks whose
	// opacity changes at runtime (currently leaves) override this to false.
	virtual bool usesStaticOpaqueCubeLookup() const { return true; }
	virtual bool canCollideCheck(int_t i, bool flag);
	virtual bool isCollidable();

	virtual void updateTick(World *world, int_t i, int_t j, int_t k, Random &random);
	virtual void randomDisplayTick(World *world, int_t i, int_t j, int_t k, Random &random);
	virtual void onBlockDestroyedByPlayer(World *world, int_t i, int_t j, int_t k, int_t l);
	virtual void onNeighborBlockChange(World *world, int_t i, int_t j, int_t k, int_t l);
	virtual int_t tickRate();
	virtual void onBlockAdded(World *world, int_t i, int_t j, int_t k);
	virtual void onBlockRemoval(World *world, int_t i, int_t j, int_t k);
	virtual int_t quantityDropped(Random &random);
	virtual int_t quantityDroppedWithBonus(int_t fortune, Random &random);
	virtual int_t idDropped(int_t i, Random &random);
	virtual int_t idDropped(int_t i, Random &random, int_t fortune);

	virtual float blockStrength(EntityPlayer *entityplayer);

	void dropBlockAsItem(World *world, int_t i, int_t j, int_t k, int_t l);
	void dropBlockAsItem(World *world, int_t i, int_t j, int_t k, int_t l, int_t fortune);
	virtual void dropBlockAsItemWithChance(World *world, int_t i, int_t j, int_t k, int_t l, float f);
	virtual void dropBlockAsItemWithChance(World *world, int_t i, int_t j, int_t k, int_t l, float f, int_t fortune);

protected:
	virtual void dropBlockAsItem_do(World *world, int_t i, int_t j, int_t k, ItemStack *itemstack);
	void dropXpOnBlockBreak(World *world, int_t i, int_t j, int_t k, int_t xp);
	virtual int_t damageDropped(int_t i);
	virtual bool func_50074_q();
	virtual ItemStack *createStackedBlock(int_t metadata);

public:
	virtual float getExplosionResistance(Entity *entity);
	virtual MovingObjectPosition *collisionRayTrace(World *world, int_t i, int_t j, int_t k, Vec3D *vec3d, Vec3D *vec3d1);

private:
	bool isVecInsideYZBounds(Vec3D *vec3d);
	bool isVecInsideXZBounds(Vec3D *vec3d);
	bool isVecInsideXYBounds(Vec3D *vec3d);

public:
	virtual void onBlockDestroyedByExplosion(World *world, int_t i, int_t j, int_t k);
	virtual int_t getRenderBlockPass();
	virtual bool canPlaceBlockOnSide(World *world, int_t i, int_t j, int_t k, int_t l);
	virtual bool canPlaceBlockAt(World *world, int_t i, int_t j, int_t k);
	virtual bool blockActivated(World *world, int_t i, int_t j, int_t k, EntityPlayer *entityplayer);
	virtual void onEntityWalking(World *world, int_t i, int_t j, int_t k, Entity *entity);
	virtual void onFallenUpon(World *world, int_t i, int_t j, int_t k, Entity *entity, float fallDistance);
	virtual void onBlockPlaced(World *world, int_t i, int_t j, int_t k, int_t l);
	virtual void onBlockClicked(World *world, int_t i, int_t j, int_t k, EntityPlayer *entityplayer);
	virtual void velocityToAddToEntity(World *world, int_t i, int_t j, int_t k, Entity *entity, Vec3D *vec3d);
	virtual void setBlockBoundsBasedOnState(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k);
	virtual int_t getBlockColor();
	virtual int_t getRenderColor(int_t i);
	virtual int_t colorMultiplier(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k);
	virtual bool isPoweringTo(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t l);
	virtual int_t isProvidingWeakPower(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t l);
	virtual int_t isProvidingStrongPower(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t l);
	virtual bool canProvidePower();
	virtual void powerBlock(World *world, int_t i, int_t j, int_t k, int_t eventId, int_t eventParam);
	virtual void onEntityCollidedWithBlock(World *world, int_t i, int_t j, int_t k, Entity *entity);
	virtual bool isIndirectlyPoweringTo(World *world, int_t i, int_t j, int_t k, int_t l);
	virtual void setBlockBoundsForItemRender();
	virtual float getAmbientOcclusionLightValue(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k);
	virtual void harvestBlock(World *world, EntityPlayer *entityplayer, int_t i, int_t j, int_t k, int_t l);
	virtual bool canBlockStay(World *world, int_t i, int_t j, int_t k);
	virtual void onBlockPlacedBy(World *world, int_t i, int_t j, int_t k, EntityLivingBase *entityliving);
	virtual Block *setBlockName(const char *s);
	virtual jstring translateBlockName();
	virtual jstring getBlockName();
	virtual void playBlock(World *world, int_t i, int_t j, int_t k, int_t l, int_t i1);
	virtual bool getEnableStats();

protected:
	virtual Block *disableStats();

public:
	virtual int_t getMobilityFlag();

	virtual ~Block() = default;

	// 1.5.2 hooks. Keep these after the legacy virtuals so their addition does
	// not renumber existing Block vtable entries on the console platforms.
	virtual int_t tickRate(World *world);
	virtual void onPostBlockPlaced(World *world, int_t x, int_t y, int_t z, int_t metadata);
	virtual void onBlockHarvested(World *world, int_t x, int_t y, int_t z, int_t metadata, EntityPlayer *player);
	virtual void onSetBlockIDWithMetaData(World *world, int_t x, int_t y, int_t z, int_t metadata);
	virtual void fillWithRain(World *world, int_t x, int_t y, int_t z);
	virtual bool isFlowerPot();
	virtual bool func_82506_l();
	virtual bool canDropFromExplosion(Explosion *explosion);
	virtual bool isAssociatedBlockID(int_t blockId);
	virtual bool hasComparatorInputOverride();
	virtual int_t getComparatorInputOverride(World *world, int_t x, int_t y, int_t z, int_t side);
	virtual const char *getItemIconName() const { return nullptr; }
	virtual const char *getTextureFile() const { return "/terrain.png"; }
	// Java 1.7.10: true when this metadata draws from /blocks164.png although
	// the block's other metadata use getTextureFile(). Only asked for blocks
	// registered with Blocks164::markMetaBlock.
	virtual bool usesBlocks164Meta(int_t metadata) const { (void)metadata; return false; }
	virtual TileEntity *getBlockEntity();

	static bool isAssociatedBlockID(int_t blockId, int_t otherBlockId);
	// Returns false until the comparator block is ported and registered.
	static bool isComparatorId(int_t blockId);

	static StepSound *soundPowderFootstep;
	static StepSound *soundWoodFootstep;
	static StepSound *soundGravelFootstep;
	static StepSound *soundGrassFootstep;
	static StepSound *soundStoneFootstep;
	static StepSound *soundMetalFootstep;
	static StepSound *soundGlassFootstep;
	static StepSound *soundClothFootstep;
	static StepSound *soundSandFootstep;
	static StepSound *soundAnvilFootstep;

#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(XBOX_PLATFORM)
	// Raised from 256 to 1024 to fit optional 26.3 NewFeatures blocks (512..875)
	// using 1.5.2 Anvil blockMSBArray while keeping 0..255 reserved for vanilla 1.5.2..1.12.2.
	static constexpr int_t BLOCK_REGISTRY_SIZE = 1024;
#else
	static constexpr int_t BLOCK_REGISTRY_SIZE = 4096;
#endif
	static Block *blocksList[BLOCK_REGISTRY_SIZE];
	static bool tickOnLoad[BLOCK_REGISTRY_SIZE];
	static bool opaqueCubeLookup[BLOCK_REGISTRY_SIZE];
	static bool treeReplaceableLookup[BLOCK_REGISTRY_SIZE];
	static bool vineAttachableLookup[BLOCK_REGISTRY_SIZE];
	static bool staticOpaqueCubeLookupSafe[BLOCK_REGISTRY_SIZE];
	static bool usesDefaultFaceCullingLookup[BLOCK_REGISTRY_SIZE];
	static bool isBlockContainer[BLOCK_REGISTRY_SIZE];
	static int_t lightOpacity[BLOCK_REGISTRY_SIZE];
	static bool lightOpacityExplicit[BLOCK_REGISTRY_SIZE]; // not in Java: marks blocks whose setLightOpacity() was called, so the post-init fixup won't clobber them
	static bool canBlockGrass[BLOCK_REGISTRY_SIZE];
	static int_t lightValue[BLOCK_REGISTRY_SIZE];
	static bool requiresSelfNotify[BLOCK_REGISTRY_SIZE];
	static bool useNeighborBrightness[BLOCK_REGISTRY_SIZE];

	static Block *stone;
	static BlockGrass *grass;
	static Block *dirt;
	static Block *cobblestone;
	static Block *planks;
	static Block *sapling;
	static Block *bedrock;
	static Block *waterMoving;
	static Block *waterStill;
	static Block *lavaMoving;
	static Block *lavaStill;
	static Block *sand;
	static Block *gravel;
	static Block *oreGold;
	static Block *oreIron;
	static Block *oreCoal;
	static Block *wood;
	static BlockLeaves *leaves;
	static Block *sponge;
	static Block *glass;
	static Block *oreLapis;
	static Block *blockLapis;
	static Block *dispenser;
	static Block *sandStone;
	static Block *musicBlock;
	static Block *blockBed;
	static Block *railPowered;
	static Block *railDetector;
	static Block *railActivator;
	static Block *pistonStickyBase;
	static Block *web;
	static BlockTallGrass *tallGrass;
	static BlockDeadBush *deadBush;
	static Block *pistonBase;
	static BlockPistonExtension *pistonExtension;
	static Block *cloth;
	static BlockPistonMoving *pistonMoving;
	static BlockFlower *plantYellow;
	static BlockFlower *plantRed;
	static BlockFlower *mushroomBrown;
	static BlockFlower *mushroomRed;
	static Block *blockGold;
	static Block *blockSteel;
	static Block *stairDouble;
	static Block *stairSingle;
	static Block *brick;
	static Block *tnt;
	static Block *bookShelf;
	static Block *cobblestoneMossy;
	static Block *obsidian;
	static Block *torchWood;
	static BlockFire *fire;
	static Block *mobSpawner;
	static Block *stairCompactPlanks;
	static Block *chest;
	static Block *chestTrapped;
	static Block *redstoneWire;
	static Block *oreDiamond;
	static Block *blockDiamond;
	static Block *workbench;
	static Block *crops;
	static Block *tilledField;
	static Block *stoneOvenIdle;
	static Block *stoneOvenActive;
	static Block *signPost;
	static Block *doorWood;
	static Block *ladder;
	static Block *rail;
	static Block *stairCompactCobblestone;
	static Block *signWall;
	static Block *lever;
	static Block *pressurePlateStone;
	static Block *doorSteel;
	static Block *pressurePlatePlanks;
	static Block *oreRedstone;
	static Block *oreRedstoneGlowing;
	static Block *torchRedstoneIdle;
	static Block *torchRedstoneActive;
	static Block *button;
	static Block *snow;
	static Block *ice;
	static Block *blockSnow;
	static Block *cactus;
	static Block *blockClay;
	static Block *reed;
	static Block *jukebox;
	static Block *fence;
	static Block *pumpkin;
	static Block *netherrack;
	static Block *slowSand;
	static Block *glowStone;
	static BlockPortal *portal;
	static Block *pumpkinLantern;
	static Block *cake;
	static Block *redstoneRepeaterIdle;
	static Block *redstoneRepeaterActive;
	static Block *lockedChest;
	static Block *trapdoor;
	static BlockMushroomCap *mushroomCapBrown;
	static BlockMushroomCap *mushroomCapRed;
	static BlockVine *vine;
	static BlockMycelium *mycelium;
	static BlockLilyPad *waterlily;
	static Block *silverfish;
	static Block *stoneBrick;
	static Block *fenceIron;
	static Block *thinGlass;
	static Block *melon;
	static Block *pumpkinStem;
	static Block *melonStem;
	static Block *fenceGate;
	static Block *stairsBrick;
	static Block *stairsStoneBrickSmooth;
	static Block *netherBrick;
	static Block *netherFence;
	static Block *stairsNetherBrick;
	static Block *netherStalk;
	static Block *enchantmentTable;
	static Block *brewingStand;
	static Block *cauldron;
	static Block *endPortal;
	static Block *endPortalFrame;
	static Block *whiteStone;
	static Block *dragonEgg;
	static Block *redstoneLampIdle;
	static Block *redstoneLampActive;
	static Block *stairsSandStone;
	static Block *oreEmerald;
	static Block *blockEmerald;
	static Block *stairsWoodSpruce;
	static Block *stairsWoodBirch;
	static Block *stairsWoodJungle;
	static Block *stairsCobblestone;
	static Block *stairsWoodOak;
	static Block *stairsStoneBrick;
	static Block *stoneSingleSlab;
	static Block *stoneButton;
	static Block *doorIron;
	static Block *carrot;
	static Block *potato;
	static Block *blockRedstone;
	static Block *oreNetherQuartz;
	static Block *blockNetherQuartz;
	static Block *stairsNetherQuartz;
	static Block *woodDoubleSlab;
	static Block *woodSingleSlab;
	static Block *cocoaPlant;
	static Block *enderChest;
	static Block *beacon;
	static Block *cobblestoneWall;
	static Block *flowerPot;
	static Block *skull;
	static Block *anvil;
	static Block *woodenButton;
	static Block *buttonWood;
	static Block *pressurePlateGold;
	static Block *pressurePlateIron;
	static Block *tripWireSource;
	static Block *tripWire;
	static Block *daylightSensor;
	static Block *daylightDetector;
	static Block *redstoneComparatorIdle;
	static Block *redstoneComparatorActive;
	static Block *hopperBlock;
	static Block *dropper;
	static Block *commandBlock;
	// Java 1.6.4 blocks with their Java ids (buzon-xbox 201, Blocks164.h).
	static Block *stainedClay;   // 159
	static Block *hay;           // 170
	static Block *carpet;        // 171
	static Block *hardenedClay;  // 172
	static Block *coalBlock;     // 173
	// Java 1.7.10 (Blocks1710.h); 95 replaces the 1.2-1.6 locked chest.
	static Block *stainedGlass; // 95
	static Block *stainedGlassPane; // 160
	static Block *leaves2; // 161
	static Block *wood2; // 162
	static Block *stairsWoodAcacia; // 163
	static Block *stairsWoodDarkOak; // 164
	static Block *icePacked; // 174
	static Block *doublePlant; // 175
	// From erluza 997144c6: optional 26.3 NewFeatures ore/netherite blocks.
	static Block *oreCopper;
	static Block *ancientDebris;
	static Block *netheriteBlock;
	// From erluza 8087fd86: 26.3 Nether blocks (NewFeatures worlds only). Point at
	// NewFeatures defs, nullptr until NewFeatures::registerBlocks() runs.
	static Block *crimsonNylium;
	static Block *warpedNylium;
	static Block *crimsonFungus;
	static Block *warpedFungus;
	static Block *crimsonRoots;
	static Block *warpedRoots;
	static Block *netherSprouts;
	static Block *weepingVines;
	static Block *twistingVines;
	static Block *weepingVinesPlant;  // Mojang 1.16.5 vine body blocks
	static Block *twistingVinesPlant;
	static Block *magmaBlock;
	static Block *cryingObsidian;
	static Block *soulFire;
	static Block *soulTorch;
	static Block *soulLantern;
	static Block *respawnAnchor;
	static Block *soulSoil;
	static Block *blackstone;
	static Block *polishedBlackstone;
	static Block *basalt;
	static Block *crimsonStem;
	static Block *warpedStem;
	static Block *netherWartBlock;
	static Block *warpedWartBlock;
	static Block *shroomlight;
	static Block *netherGoldOre;
	static Block *boneBlock;
	static Block *gildedBlackstone;

	int_t blockIndexInTexture = 0;
	const int_t blockID;

	// Java keeps these `protected` but every Block subclass reads them via
	// `block.blockHardness` / `block.blockResistance` (package-level access),
	// which is effectively public from the call sites. Expose them as public
	// here so the 1:1 ports compile.
	float blockHardness = 0.0f;
	float blockResistance = 0.0f;

protected:
	bool blockConstructorCalled;
	bool enableStats;

public:
	double minX = 0.0;
	double minY = 0.0;
	double minZ = 0.0;
	double maxX = 0.0;
	double maxY = 0.0;
	double maxZ = 0.0;
	StepSound *stepSound;
	float blockParticleGravity;
	Material *const blockMaterial;
	float slipperiness;

	CreativeTabs *displayOnCreativeTab = nullptr;
	Block *setCreativeTab(CreativeTabs *tab);
	CreativeTabs *getCreativeTabToDisplayOn() const;
	virtual void getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list);

private:
	const char *blockName = nullptr;

public:
	// Constructs the static Block registry. Must be called once at startup,
	// after Material::initialize(). Java does this in a static {} block; C++ has
	// no defined cross-translation-unit static init order, so it is explicit.
	static void initialize();
	static void cleanup();
};
