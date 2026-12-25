#include "Block.h"
#include "XRayMode.h"
#include "Texture152Atlas.h"

#include "AxisAlignedBB.h"
#include "BlockBed.h"
#include "BlockBookshelf.h"
#include "BlockButton.h"
#include "BlockButtonStone.h"
#include "BlockButtonWood.h"
#include "BlockCactus.h"
#include "BlockCake.h"
#include "BlockCarrot.h"
#include "BlockChest.h"
#include "BlockClay.h"
#include "BlockCloth.h"
#include "BlockCrops.h"
#include "BlockDeadBush.h"
#include "BlockDetectorRail.h"
#include "BlockDirt.h"
#include "BlockDispenser.h"
#include "BlockDoor.h"
#include "BlockFarmland.h"
#include "BlockFence.h"
#include "BlockFenceGate.h"
#include "BlockPane.h"
#include "BlockWood.h"
#include "BlockStoneBrick.h"
#include "BlockEnchantmentTable.h"
#include "BlockEndPortal.h"
#include "BlockCauldron.h"
#include "BlockBrewingStand.h"
#include "BlockEndPortalFrame.h"
#include "BlockDragonEgg.h"
#include "BlockRedstoneLight.h"
#include "BlockFire.h"
#include "BlockFlower.h"
#include "BlockFlowing.h"
#include "BlockFurnace.h"
#include "BlockGlass.h"
#include "BlockGlowStone.h"
#include "BlockGrass.h"
#include "BlockGravel.h"
#include "BlockIce.h"
#include "BlockJukeBox.h"
#include "BlockLadder.h"
#include "BlockLeaves.h"
#include "BlockLever.h"
#include "BlockLockedChest.h"
#include "BlockVine.h"
#include "BlockMycelium.h"
#include "BlockMushroomCap.h"
#include "BlockLilyPad.h"
#include "BlockLog.h"
#include "BlockMobSpawner.h"
#include "BlockMushroom.h"
#include "BlockMelon.h"
#include "BlockStem.h"
#include "BlockNetherStalk.h"
#include "BlockNetherrack.h"
#include "BlockNote.h"
#include "BlockObsidian.h"
#include "BlockOre.h"
#include "BlockOreStorage.h"
#include "BlockPistonBase.h"
#include "BlockPistonExtension.h"
#include "BlockPistonMoving.h"
#include "BlockPortal.h"
#include "BlockPotato.h"
#include "BlockPoweredOre.h"
#include "BlockPressurePlate.h"
#include "BlockPressurePlateWeighted.h"
#include "BlockDaylightDetector.h"
#include "BlockComparator.h"
#include "BlockHopper.h"
#include "BlockDropper.h"
#include "BlockTripWireSource.h"
#include "BlockTripWire.h"
#include "BlockPumpkin.h"
#include "BlockQuartz.h"
#include "BlockHalfSlab.h"
#include "BlockWoodSlab.h"
#include "BlockWall.h"
#include "BlockFlowerPot.h"
#include "BlockCocoa.h"
#include "BlockSkull.h"
#include "BlockAnvil.h"
#include "ItemAnvilBlock.h"
#include "BlockEnderChest.h"
#include "BlockBeacon.h"
#include "BlockCommandBlock.h"
#include "NewFeatures.h"
#include "BlockRail.h"
#include "BlockRailPowered.h"
#include "BlockRedstoneOre.h"
#include "BlockRedstoneRepeater.h"
#include "BlockRedstoneTorch.h"
#include "BlockRedstoneWire.h"
#include "BlockReed.h"
#include "BlockSand.h"
#include "BlockSandStone.h"
#include "BlockSilverfish.h"
#include "BlockSapling.h"
#include "BlockSign.h"
#include "BlockSnow.h"
#include "BlockSnowBlock.h"
#include "BlockSoulSand.h"
#include "BlockSponge.h"
#include "BlockStairs.h"
#include "BlockStationary.h"
#include "BlockStep.h"
#include "BlockStone.h"
#include "BlockTallGrass.h"
#include "BlockTNT.h"
#include "BlockTorch.h"
#include "BlockTrapDoor.h"
#include "BlockWeb.h"
#include "BlockWorkbench.h"
#include "EntityItem.h"
#include "EntityPlayer.h"
#include "EntityXPOrb.h"
#include "EnchantmentHelper.h"
#include "IBlockAccess.h"
#include "Item.h"
#include "ItemBlock.h"
#include "ItemMetadata.h"
#include "ItemMultiTextureTile.h"
#include "ItemLilyPad.h"
#include "ItemColored.h"
#include "ItemCloth.h"
#include "Block164Cube.h"
#include "Blocks164.h"
#include "Blocks1710.h"
#include "ItemLeaves.h"
#include "ItemLog.h"
#include "ItemPiston.h"
#include "ItemSapling.h"
#include "ItemSlab.h"
#include "ItemSnow.h"
#include "ItemStack.h"
#include "Material.h"
#include "MovingObjectPosition.h"
#include "StatCollector.h"
#include "StatList.h"
#include "StepSound.h"
#include "StepSoundSand.h"
#include "StepSoundStone.h"
#include "TileEntitySign.h"
#include "Vec3D.h"
#include "World.h"
#include "GameRules.h"
#include "java/Random.h"
#include <stdexcept>

StepSound *Block::soundPowderFootstep = nullptr;
StepSound *Block::soundWoodFootstep = nullptr;
StepSound *Block::soundGravelFootstep = nullptr;
StepSound *Block::soundGrassFootstep = nullptr;
StepSound *Block::soundStoneFootstep = nullptr;
StepSound *Block::soundMetalFootstep = nullptr;
StepSound *Block::soundGlassFootstep = nullptr;
StepSound *Block::soundClothFootstep = nullptr;
StepSound *Block::soundSandFootstep = nullptr;
StepSound *Block::soundAnvilFootstep = nullptr;

Block *Block::blocksList[Block::BLOCK_REGISTRY_SIZE] = {nullptr};
bool Block::tickOnLoad[Block::BLOCK_REGISTRY_SIZE] = {false};
bool Block::opaqueCubeLookup[Block::BLOCK_REGISTRY_SIZE] = {false};
bool Block::treeReplaceableLookup[Block::BLOCK_REGISTRY_SIZE] = {false};
bool Block::vineAttachableLookup[Block::BLOCK_REGISTRY_SIZE] = {false};
bool Block::staticOpaqueCubeLookupSafe[Block::BLOCK_REGISTRY_SIZE] = {false};
bool Block::usesDefaultFaceCullingLookup[Block::BLOCK_REGISTRY_SIZE] = {false};
bool Block::isBlockContainer[Block::BLOCK_REGISTRY_SIZE] = {false};
int_t Block::lightOpacity[Block::BLOCK_REGISTRY_SIZE] = {0};
bool Block::lightOpacityExplicit[Block::BLOCK_REGISTRY_SIZE] = {false};
bool Block::canBlockGrass[Block::BLOCK_REGISTRY_SIZE] = {false};
int_t Block::lightValue[Block::BLOCK_REGISTRY_SIZE] = {0};
bool Block::requiresSelfNotify[Block::BLOCK_REGISTRY_SIZE] = {false};
bool Block::useNeighborBrightness[Block::BLOCK_REGISTRY_SIZE] = {false};

Block *Block::stone = nullptr;
BlockGrass *Block::grass = nullptr;
Block *Block::dirt = nullptr;
Block *Block::cobblestone = nullptr;
Block *Block::planks = nullptr;
Block *Block::sapling = nullptr;
Block *Block::bedrock = nullptr;
Block *Block::waterMoving = nullptr;
Block *Block::waterStill = nullptr;
Block *Block::lavaMoving = nullptr;
Block *Block::lavaStill = nullptr;
Block *Block::sand = nullptr;
Block *Block::gravel = nullptr;
Block *Block::oreGold = nullptr;
Block *Block::oreIron = nullptr;
Block *Block::oreCoal = nullptr;
Block *Block::wood = nullptr;
BlockLeaves *Block::leaves = nullptr;
Block *Block::sponge = nullptr;
Block *Block::glass = nullptr;
Block *Block::oreLapis = nullptr;
Block *Block::blockLapis = nullptr;
Block *Block::dispenser = nullptr;
Block *Block::sandStone = nullptr;
Block *Block::musicBlock = nullptr;
Block *Block::blockBed = nullptr;
Block *Block::railPowered = nullptr;
Block *Block::railDetector = nullptr;
Block *Block::railActivator = nullptr;
Block *Block::pistonStickyBase = nullptr;
Block *Block::web = nullptr;
BlockTallGrass *Block::tallGrass = nullptr;
BlockDeadBush *Block::deadBush = nullptr;
Block *Block::pistonBase = nullptr;
BlockPistonExtension *Block::pistonExtension = nullptr;
Block *Block::cloth = nullptr;
BlockPistonMoving *Block::pistonMoving = nullptr;
BlockFlower *Block::plantYellow = nullptr;
BlockFlower *Block::plantRed = nullptr;
BlockFlower *Block::mushroomBrown = nullptr;
BlockFlower *Block::mushroomRed = nullptr;
Block *Block::blockGold = nullptr;
Block *Block::blockSteel = nullptr;
Block *Block::stairDouble = nullptr;
Block *Block::stairSingle = nullptr;
Block *Block::brick = nullptr;
Block *Block::tnt = nullptr;
Block *Block::bookShelf = nullptr;
Block *Block::cobblestoneMossy = nullptr;
Block *Block::obsidian = nullptr;
Block *Block::torchWood = nullptr;
BlockFire *Block::fire = nullptr;
Block *Block::mobSpawner = nullptr;
Block *Block::stairCompactPlanks = nullptr;
Block *Block::chest = nullptr;
Block *Block::chestTrapped = nullptr;
Block *Block::redstoneWire = nullptr;
Block *Block::oreDiamond = nullptr;
Block *Block::blockDiamond = nullptr;
Block *Block::workbench = nullptr;
Block *Block::crops = nullptr;
Block *Block::tilledField = nullptr;
Block *Block::stoneOvenIdle = nullptr;
Block *Block::stoneOvenActive = nullptr;
Block *Block::signPost = nullptr;
Block *Block::doorWood = nullptr;
Block *Block::ladder = nullptr;
Block *Block::rail = nullptr;
Block *Block::stairCompactCobblestone = nullptr;
Block *Block::signWall = nullptr;
Block *Block::lever = nullptr;
Block *Block::pressurePlateStone = nullptr;
Block *Block::doorSteel = nullptr;
Block *Block::pressurePlatePlanks = nullptr;
Block *Block::oreRedstone = nullptr;
Block *Block::oreRedstoneGlowing = nullptr;
Block *Block::torchRedstoneIdle = nullptr;
Block *Block::torchRedstoneActive = nullptr;
Block *Block::button = nullptr;
Block *Block::snow = nullptr;
Block *Block::ice = nullptr;
Block *Block::blockSnow = nullptr;
Block *Block::cactus = nullptr;
Block *Block::blockClay = nullptr;
Block *Block::reed = nullptr;
Block *Block::jukebox = nullptr;
Block *Block::fence = nullptr;
Block *Block::pumpkin = nullptr;
Block *Block::netherrack = nullptr;
Block *Block::slowSand = nullptr;
Block *Block::glowStone = nullptr;
BlockPortal *Block::portal = nullptr;
Block *Block::pumpkinLantern = nullptr;
Block *Block::cake = nullptr;
Block *Block::redstoneRepeaterIdle = nullptr;
Block *Block::redstoneRepeaterActive = nullptr;
Block *Block::lockedChest = nullptr;
Block *Block::trapdoor = nullptr;
BlockMushroomCap *Block::mushroomCapBrown = nullptr;
BlockMushroomCap *Block::mushroomCapRed = nullptr;
BlockVine *Block::vine = nullptr;
BlockMycelium *Block::mycelium = nullptr;
BlockLilyPad *Block::waterlily = nullptr;
Block *Block::silverfish = nullptr;
Block *Block::stoneBrick = nullptr;
Block *Block::fenceIron = nullptr;
Block *Block::thinGlass = nullptr;
Block *Block::melon = nullptr;
Block *Block::pumpkinStem = nullptr;
Block *Block::melonStem = nullptr;
Block *Block::fenceGate = nullptr;
Block *Block::stairsBrick = nullptr;
Block *Block::stairsStoneBrickSmooth = nullptr;
Block *Block::netherBrick = nullptr;
Block *Block::netherFence = nullptr;
Block *Block::stairsNetherBrick = nullptr;
Block *Block::netherStalk = nullptr;
Block *Block::enchantmentTable = nullptr;
Block *Block::brewingStand = nullptr;
Block *Block::cauldron = nullptr;
Block *Block::endPortal = nullptr;
Block *Block::endPortalFrame = nullptr;
Block *Block::whiteStone = nullptr;
Block *Block::dragonEgg = nullptr;
Block *Block::redstoneLampIdle = nullptr;
Block *Block::redstoneLampActive = nullptr;
Block *Block::stairsSandStone = nullptr;
Block *Block::oreEmerald = nullptr;
Block *Block::blockEmerald = nullptr;
Block *Block::stairsWoodSpruce = nullptr;
Block *Block::stairsWoodBirch = nullptr;
Block *Block::stairsWoodJungle = nullptr;
Block *Block::stairsCobblestone = nullptr;
Block *Block::stairsWoodOak = nullptr;
Block *Block::stairsStoneBrick = nullptr;
Block *Block::stoneSingleSlab = nullptr;
Block *Block::stoneButton = nullptr;
Block *Block::doorIron = nullptr;
Block *Block::carrot = nullptr;
Block *Block::potato = nullptr;
Block *Block::blockRedstone = nullptr;
Block *Block::oreNetherQuartz = nullptr;
Block *Block::blockNetherQuartz = nullptr;
Block *Block::stairsNetherQuartz = nullptr;
Block *Block::woodDoubleSlab = nullptr;
Block *Block::woodSingleSlab = nullptr;
Block *Block::cocoaPlant = nullptr;
Block *Block::enderChest = nullptr;
Block *Block::beacon = nullptr;
Block *Block::cobblestoneWall = nullptr;
Block *Block::flowerPot = nullptr;
Block *Block::skull = nullptr;
Block *Block::anvil = nullptr;
Block *Block::woodenButton = nullptr;
Block *Block::buttonWood = nullptr;
Block *Block::pressurePlateGold = nullptr;
Block *Block::pressurePlateIron = nullptr;
Block *Block::tripWireSource = nullptr;
Block *Block::tripWire = nullptr;
Block *Block::daylightSensor = nullptr;
Block *Block::daylightDetector = nullptr;
Block *Block::redstoneComparatorIdle = nullptr;
Block *Block::redstoneComparatorActive = nullptr;
Block *Block::hopperBlock = nullptr;
Block *Block::dropper = nullptr;
Block *Block::commandBlock = nullptr;
Block *Block::stainedClay = nullptr;
Block *Block::hay = nullptr;
Block *Block::carpet = nullptr;
Block *Block::hardenedClay = nullptr;
Block *Block::coalBlock = nullptr;
Block *Block::stainedGlass = nullptr;
Block *Block::stainedGlassPane = nullptr;
Block *Block::leaves2 = nullptr;
Block *Block::wood2 = nullptr;
Block *Block::stairsWoodAcacia = nullptr;
Block *Block::stairsWoodDarkOak = nullptr;
Block *Block::icePacked = nullptr;
Block *Block::doublePlant = nullptr;
Block *Block::oreCopper = nullptr;
Block *Block::ancientDebris = nullptr;
Block *Block::netheriteBlock = nullptr;
Block *Block::crimsonNylium = nullptr;
Block *Block::warpedNylium = nullptr;
Block *Block::crimsonFungus = nullptr;
Block *Block::warpedFungus = nullptr;
Block *Block::crimsonRoots = nullptr;
Block *Block::warpedRoots = nullptr;
Block *Block::netherSprouts = nullptr;
Block *Block::weepingVines = nullptr;
Block *Block::twistingVines = nullptr;
Block *Block::weepingVinesPlant = nullptr;
Block *Block::twistingVinesPlant = nullptr;
Block *Block::magmaBlock = nullptr;
Block *Block::cryingObsidian = nullptr;
Block *Block::soulFire = nullptr;
Block *Block::soulTorch = nullptr;
Block *Block::soulLantern = nullptr;
Block *Block::respawnAnchor = nullptr;
Block *Block::soulSoil = nullptr;
Block *Block::blackstone = nullptr;
Block *Block::polishedBlackstone = nullptr;
Block *Block::basalt = nullptr;
Block *Block::crimsonStem = nullptr;
Block *Block::warpedStem = nullptr;
Block *Block::netherWartBlock = nullptr;
Block *Block::warpedWartBlock = nullptr;
Block *Block::shroomlight = nullptr;
Block *Block::netherGoldOre = nullptr;
Block *Block::boneBlock = nullptr;
Block *Block::gildedBlackstone = nullptr;

static TileEntity *createTileEntitySign()
{
	return new TileEntitySign();
}

Block::Block(int_t i, Material *material) :
	blockID(i),
	blockConstructorCalled(true),
	enableStats(true),
	stepSound(soundPowderFootstep),
	blockParticleGravity(1.0f),
	blockMaterial(material),
	slipperiness(0.6f)
{
	if (i < 0 || i >= BLOCK_REGISTRY_SIZE)
	{
		throw std::runtime_error("Block ID is outside the block registry");
	}
	if (blocksList[i] != nullptr)
	{
		throw std::runtime_error("Block slot is already occupied");
	}
	blocksList[i] = this;
	setBlockBounds(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
	opaqueCubeLookup[i] = isOpaqueCube();
	staticOpaqueCubeLookupSafe[i] = usesStaticOpaqueCubeLookup();
	usesDefaultFaceCullingLookup[i] = usesDefaultFaceCulling();
	lightOpacity[i] = isOpaqueCube() ? 255 : 0;
	canBlockGrass[i] = !material->getCanBlockGrass();
	isBlockContainer[i] = false;
}

Block::Block(int_t i, int_t j, Material *material) :
	Block(i, material)
{
	blockIndexInTexture = j;
}

Block *Block::setRequiresSelfNotify()
{
	requiresSelfNotify[blockID] = true;
	return this;
}

void Block::initializeBlock()
{
}

Block *Block::setStepSound(StepSound *stepsound)
{
	stepSound = stepsound;
	return this;
}

Block *Block::setLightOpacity(int_t i)
{
	lightOpacity[blockID] = i;
	lightOpacityExplicit[blockID] = true;
	return this;
}

Block *Block::setLightValue(float f)
{
	lightValue[blockID] = (int_t)(15.0f * f);
	return this;
}

Block *Block::setResistance(float f)
{
	blockResistance = f * 3.0f;
	return this;
}

bool Block::isNormalCube(int_t blockId)
{
	if (blockId < 0 || blockId >= BLOCK_REGISTRY_SIZE)
		return false;
	Block *block = blocksList[blockId];
	return block != nullptr && block->blockMaterial->isOpaque() && block->renderAsNormalBlock() && !block->canProvidePower();
}

bool Block::renderAsNormalBlock()
{
	return true;
}

bool Block::getBlocksMovement(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k)
{
	return !blockMaterial->blocksMovement();
}

int_t Block::getRenderType()
{
	return 0;
}

Block *Block::setHardness(float f)
{
	blockHardness = f;
	if (blockResistance < f * 5.0f)
	{
		blockResistance = f * 5.0f;
	}
	return this;
}

Block *Block::setBlockUnbreakable()
{
	setHardness(-1.0f);
	return this;
}

float Block::getHardness()
{
	return blockHardness;
}

Block *Block::setTickOnLoad(bool flag)
{
	tickOnLoad[blockID] = flag;
	return this;
}

Block *Block::setTickRandomly(bool flag)
{
	return setTickOnLoad(flag);
}

bool Block::getTickRandomly() const
{
	return blockID >= 0 && blockID < BLOCK_REGISTRY_SIZE && tickOnLoad[blockID];
}

bool Block::hasTileEntity() const
{
	return blockID >= 0 && blockID < BLOCK_REGISTRY_SIZE && isBlockContainer[blockID];
}

void Block::setBlockBounds(float f, float f1, float f2, float f3, float f4, float f5)
{
	minX = f;
	minY = f1;
	minZ = f2;
	maxX = f3;
	maxY = f4;
	maxZ = f5;
}

float Block::getBlockBrightness(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k)
{
	return iblockaccess->getBrightness(i, j, k, lightValue[blockID]);
}

int_t Block::getMixedBrightnessForBlock(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k)
{
	return iblockaccess->getLightBrightnessForSkyBlocks(i, j, k, lightValue[blockID]);
}

bool Block::shouldSideBeRendered(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t l)
{
	if (XRayMode::active() && XRayMode::isVisibleBlock(blockID))
		return !XRayMode::isVisibleBlock(iblockaccess->getBlockId(i, j, k));
	if (l == 0 && minY > 0.0) return true;
	if (l == 1 && maxY < 1.0) return true;
	if (l == 2 && minZ > 0.0) return true;
	if (l == 3 && maxZ < 1.0) return true;
	if (l == 4 && minX > 0.0) return true;
	if (l == 5 && maxX < 1.0) return true;
	return !iblockaccess->isBlockOpaqueCube(i, j, k);
}

bool Block::getIsBlockSolid(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t l)
{
	return iblockaccess->getBlockMaterial(i, j, k)->isSolid();
}

bool Block::isBlockSolid(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t l)
{
	return getIsBlockSolid(iblockaccess, i, j, k, l);
}

int_t Block::getBlockTexture(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t l)
{
	return getBlockTextureFromSideAndMetadata(l, iblockaccess->getBlockMetadata(i, j, k));
}

int_t Block::getBlockTextureFromSideAndMetadata(int_t i, int_t j)
{
	return getBlockTextureFromSide(i);
}

int_t Block::getBlockTextureFromSide(int_t i)
{
	return blockIndexInTexture;
}

AxisAlignedBB *Block::getSelectedBoundingBoxFromPool(World *world, int_t i, int_t j, int_t k)
{
	return AxisAlignedBB::getBoundingBoxFromPool((double)i + minX, (double)j + minY, (double)k + minZ, (double)i + maxX, (double)j + maxY, (double)k + maxZ);
}

void Block::getCollidingBoundingBoxes(World *world, int_t i, int_t j, int_t k, AxisAlignedBB *axisalignedbb, std::vector<AxisAlignedBB *> &arraylist)
{
	AxisAlignedBB *axisalignedbb1 = getCollisionBoundingBoxFromPool(world, i, j, k);
	if (axisalignedbb1 != nullptr && axisalignedbb->intersectsWith(axisalignedbb1))
	{
		arraylist.push_back(axisalignedbb1);
	}
}

AxisAlignedBB *Block::getCollisionBoundingBoxFromPool(World *world, int_t i, int_t j, int_t k)
{
	return AxisAlignedBB::getBoundingBoxFromPool((double)i + minX, (double)j + minY, (double)k + minZ, (double)i + maxX, (double)j + maxY, (double)k + maxZ);
}

bool Block::isOpaqueCube()
{
	return true;
}

bool Block::canCollideCheck(int_t i, bool flag)
{
	return isCollidable();
}

bool Block::isCollidable()
{
	return true;
}

void Block::updateTick(World *world, int_t i, int_t j, int_t k, Random &random) {}
void Block::randomDisplayTick(World *world, int_t i, int_t j, int_t k, Random &random) {}
void Block::onBlockDestroyedByPlayer(World *world, int_t i, int_t j, int_t k, int_t l) {}
void Block::onNeighborBlockChange(World *world, int_t i, int_t j, int_t k, int_t l) {}

int_t Block::tickRate()
{
	return 10;
}

void Block::onBlockAdded(World *world, int_t i, int_t j, int_t k) {}
void Block::onBlockRemoval(World *world, int_t i, int_t j, int_t k) {}

int_t Block::quantityDropped(Random &random)
{
	return 1;
}

int_t Block::quantityDroppedWithBonus(int_t fortune, Random &random)
{
	return quantityDropped(random);
}

int_t Block::idDropped(int_t i, Random &random)
{
	return blockID;
}

int_t Block::idDropped(int_t i, Random &random, int_t fortune)
{
	return idDropped(i, random);
}

float Block::blockStrength(EntityPlayer *entityplayer)
{
	if (blockHardness < 0.0f)
	{
		return 0.0f;
	}
	if (!entityplayer->canHarvestBlock(this))
	{
		return 1.0f / blockHardness / 100.0f;
	}
	else
	{
		return entityplayer->getCurrentPlayerStrVsBlock(this) / blockHardness / 30.0f;
	}
}

void Block::dropBlockAsItem(World *world, int_t i, int_t j, int_t k, int_t l)
{
	dropBlockAsItem(world, i, j, k, l, 0);
}

void Block::dropBlockAsItem(World *world, int_t i, int_t j, int_t k, int_t l, int_t fortune)
{
	dropBlockAsItemWithChance(world, i, j, k, l, 1.0f, fortune);
}

void Block::dropBlockAsItemWithChance(World *world, int_t i, int_t j, int_t k, int_t l, float f)
{
	dropBlockAsItemWithChance(world, i, j, k, l, f, 0);
}

void Block::dropBlockAsItemWithChance(World *world, int_t i, int_t j, int_t k, int_t l, float f, int_t fortune)
{
	if (world->multiplayerWorld)
	{
		return;
	}
	int_t i1 = quantityDroppedWithBonus(fortune, world->rand);
	for (int_t j1 = 0; j1 < i1; j1++)
	{
		if (world->rand.nextFloat() > f)
		{
			continue;
		}
		int_t k1 = idDropped(l, world->rand, fortune);
		if (k1 > 0)
		{
			dropBlockAsItem_do(world, i, j, k, new ItemStack(k1, 1, damageDropped(l)));
		}
	}
}

void Block::dropBlockAsItem_do(World *world, int_t i, int_t j, int_t k, ItemStack *itemstack)
{
	if (world->multiplayerWorld || !world->getGameRules().getGameRuleBooleanValue("doTileDrops"))
	{
		delete itemstack;
		return;
	}
	float f = 0.7f;
	double d = (double)(world->rand.nextFloat() * f) + (double)(1.0f - f) * 0.5;
	double d1 = (double)(world->rand.nextFloat() * f) + (double)(1.0f - f) * 0.5;
	double d2 = (double)(world->rand.nextFloat() * f) + (double)(1.0f - f) * 0.5;
	EntityItem *entityitem = new EntityItem(world, (double)i + d, (double)j + d1, (double)k + d2, itemstack);
	entityitem->delayBeforeCanPickup = 10;
	if (!world->entityJoinedWorld(entityitem))
		delete entityitem;
}

void Block::dropXpOnBlockBreak(World *world, int_t i, int_t j, int_t k, int_t xp)
{
	if (!world->multiplayerWorld)
	{
		while (xp > 0)
		{
			int_t split = EntityXPOrb::getXPSplit(xp);
			xp -= split;
			EntityXPOrb *orb = new EntityXPOrb(world, (double)i + 0.5, (double)j + 0.5, (double)k + 0.5, split);
			if (!world->entityJoinedWorld(orb))
				delete orb;
		}
	}
}

int_t Block::damageDropped(int_t i)
{
	return 0;
}

bool Block::func_50074_q()
{
	return renderAsNormalBlock() && !hasTileEntity();
}

ItemStack *Block::createStackedBlock(int_t metadata)
{
	int_t itemMetadata = 0;
	if (blockID >= 0 && blockID < Item::ITEM_LIST_SIZE && Item::itemsList[blockID] != nullptr &&
		Item::itemsList[blockID]->getHasSubtypes())
		itemMetadata = metadata;
	return new ItemStack(blockID, 1, itemMetadata);
}


float Block::getExplosionResistance(Entity *entity)
{
	return blockResistance / 5.0f;
}

MovingObjectPosition *Block::collisionRayTrace(World *world, int_t i, int_t j, int_t k, Vec3D *vec3d, Vec3D *vec3d1)
{
	setBlockBoundsBasedOnState(world, i, j, k);
	vec3d = vec3d->addVector(-i, -j, -k);
	vec3d1 = vec3d1->addVector(-i, -j, -k);
	Vec3D *vec3d2 = vec3d->getIntermediateWithXValue(vec3d1, minX);
	Vec3D *vec3d3 = vec3d->getIntermediateWithXValue(vec3d1, maxX);
	Vec3D *vec3d4 = vec3d->getIntermediateWithYValue(vec3d1, minY);
	Vec3D *vec3d5 = vec3d->getIntermediateWithYValue(vec3d1, maxY);
	Vec3D *vec3d6 = vec3d->getIntermediateWithZValue(vec3d1, minZ);
	Vec3D *vec3d7 = vec3d->getIntermediateWithZValue(vec3d1, maxZ);
	if (!isVecInsideYZBounds(vec3d2)) vec3d2 = nullptr;
	if (!isVecInsideYZBounds(vec3d3)) vec3d3 = nullptr;
	if (!isVecInsideXZBounds(vec3d4)) vec3d4 = nullptr;
	if (!isVecInsideXZBounds(vec3d5)) vec3d5 = nullptr;
	if (!isVecInsideXYBounds(vec3d6)) vec3d6 = nullptr;
	if (!isVecInsideXYBounds(vec3d7)) vec3d7 = nullptr;
	Vec3D *vec3d8 = nullptr;
	if (vec3d2 != nullptr && (vec3d8 == nullptr || vec3d->distanceTo(vec3d2) < vec3d->distanceTo(vec3d8))) vec3d8 = vec3d2;
	if (vec3d3 != nullptr && (vec3d8 == nullptr || vec3d->distanceTo(vec3d3) < vec3d->distanceTo(vec3d8))) vec3d8 = vec3d3;
	if (vec3d4 != nullptr && (vec3d8 == nullptr || vec3d->distanceTo(vec3d4) < vec3d->distanceTo(vec3d8))) vec3d8 = vec3d4;
	if (vec3d5 != nullptr && (vec3d8 == nullptr || vec3d->distanceTo(vec3d5) < vec3d->distanceTo(vec3d8))) vec3d8 = vec3d5;
	if (vec3d6 != nullptr && (vec3d8 == nullptr || vec3d->distanceTo(vec3d6) < vec3d->distanceTo(vec3d8))) vec3d8 = vec3d6;
	if (vec3d7 != nullptr && (vec3d8 == nullptr || vec3d->distanceTo(vec3d7) < vec3d->distanceTo(vec3d8))) vec3d8 = vec3d7;
	if (vec3d8 == nullptr)
	{
		return nullptr;
	}
	byte_t byte0 = -1;
	if (vec3d8 == vec3d2) byte0 = 4;
	if (vec3d8 == vec3d3) byte0 = 5;
	if (vec3d8 == vec3d4) byte0 = 0;
	if (vec3d8 == vec3d5) byte0 = 1;
	if (vec3d8 == vec3d6) byte0 = 2;
	if (vec3d8 == vec3d7) byte0 = 3;
	return new MovingObjectPosition(i, j, k, byte0, vec3d8->addVector(i, j, k));
}

bool Block::isVecInsideYZBounds(Vec3D *vec3d)
{
	return vec3d != nullptr && vec3d->yCoord >= minY && vec3d->yCoord <= maxY && vec3d->zCoord >= minZ && vec3d->zCoord <= maxZ;
}

bool Block::isVecInsideXZBounds(Vec3D *vec3d)
{
	return vec3d != nullptr && vec3d->xCoord >= minX && vec3d->xCoord <= maxX && vec3d->zCoord >= minZ && vec3d->zCoord <= maxZ;
}

bool Block::isVecInsideXYBounds(Vec3D *vec3d)
{
	return vec3d != nullptr && vec3d->xCoord >= minX && vec3d->xCoord <= maxX && vec3d->yCoord >= minY && vec3d->yCoord <= maxY;
}

void Block::onBlockDestroyedByExplosion(World *world, int_t i, int_t j, int_t k) {}

int_t Block::getRenderBlockPass()
{
	return 0;
}

bool Block::canPlaceBlockOnSide(World *world, int_t i, int_t j, int_t k, int_t l)
{
	return canPlaceBlockAt(world, i, j, k);
}

bool Block::canPlaceBlockAt(World *world, int_t i, int_t j, int_t k)
{
	int_t l = world->getBlockId(i, j, k);
	return l == 0 || blocksList[l]->blockMaterial->getIsGroundCover();
}

bool Block::blockActivated(World *world, int_t i, int_t j, int_t k, EntityPlayer *entityplayer)
{
	return false;
}

void Block::onEntityWalking(World *world, int_t i, int_t j, int_t k, Entity *entity) {}

void Block::onFallenUpon(World *world, int_t i, int_t j, int_t k, Entity *entity, float fallDistance) {}
void Block::onBlockPlaced(World *world, int_t i, int_t j, int_t k, int_t l) {}
void Block::onBlockClicked(World *world, int_t i, int_t j, int_t k, EntityPlayer *entityplayer) {}
void Block::velocityToAddToEntity(World *world, int_t i, int_t j, int_t k, Entity *entity, Vec3D *vec3d) {}
void Block::setBlockBoundsBasedOnState(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k) {}

int_t Block::getBlockColor()
{
	return 0xffffff;
}

int_t Block::getRenderColor(int_t i)
{
	return 0xffffff;
}

int_t Block::colorMultiplier(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k)
{
	return 0xffffff;
}

bool Block::isPoweringTo(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t l)
{
	return false;
}

int_t Block::isProvidingWeakPower(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t l)
{
	return isPoweringTo(iblockaccess, i, j, k, l) ? 15 : 0;
}

int_t Block::isProvidingStrongPower(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k, int_t l)
{
	return isIndirectlyPoweringTo(dynamic_cast<World *>(iblockaccess), i, j, k, l) ? 15 : 0;
}

bool Block::canProvidePower()
{
	return false;
}

void Block::powerBlock(World *world, int_t i, int_t j, int_t k, int_t eventId, int_t eventParam)
{
	playBlock(world, i, j, k, eventId, eventParam);
}

void Block::onEntityCollidedWithBlock(World *world, int_t i, int_t j, int_t k, Entity *entity) {}

bool Block::isIndirectlyPoweringTo(World *world, int_t i, int_t j, int_t k, int_t l)
{
	return false;
}

void Block::setBlockBoundsForItemRender() {}

float Block::getAmbientOcclusionLightValue(IBlockAccess *iblockaccess, int_t i, int_t j, int_t k)
{
	return iblockaccess != nullptr && iblockaccess->isBlockNormalCube(i, j, k) ? 0.2f : 1.0f;
}

void Block::harvestBlock(World *world, EntityPlayer *entityplayer, int_t i, int_t j, int_t k, int_t l)
{
	if (world == nullptr || entityplayer == nullptr)
		return;

	if (blockID >= 0 && blockID < 256 && StatList::mineBlockStatArray[blockID] != nullptr)
		entityplayer->addStat(StatList::mineBlockStatArray[blockID], 1);
	entityplayer->addExhaustion(0.025f);
	if (func_50074_q() && EnchantmentHelper::getSilkTouchModifier(entityplayer->inventory))
	{
		ItemStack *stack = createStackedBlock(l);
		if (stack != nullptr)
			dropBlockAsItem_do(world, i, j, k, stack);
	}
	else
	{
		const int_t fortune = EnchantmentHelper::getFortuneModifier(entityplayer->inventory);
		dropBlockAsItem(world, i, j, k, l, fortune);
	}
}

bool Block::canBlockStay(World *world, int_t i, int_t j, int_t k)
{
	return true;
}

void Block::onBlockPlacedBy(World *world, int_t i, int_t j, int_t k, EntityLivingBase *entityliving) {}

Block *Block::setBlockName(const char *s)
{
	blockName = s;
	return this;
}

jstring Block::translateBlockName()
{
	return StatCollector::translateToLocal(getBlockName() + ".name");
}

jstring Block::getBlockName()
{
	return blockName ? jstring("tile.") + blockName : "";
}

void Block::playBlock(World *world, int_t i, int_t j, int_t k, int_t l, int_t i1) {}

bool Block::getEnableStats()
{
	return enableStats;
}

Block *Block::disableStats()
{
	enableStats = false;
	return this;
}

int_t Block::getMobilityFlag()
{
	return blockMaterial->getMaterialMobility();
}

int_t Block::tickRate(World *world)
{
	(void)world;
	return 10;
}

void Block::onPostBlockPlaced(World *world, int_t x, int_t y, int_t z, int_t metadata)
{
	(void)world;
	(void)x;
	(void)y;
	(void)z;
	(void)metadata;
}

void Block::onBlockHarvested(World *world, int_t x, int_t y, int_t z,
	                            int_t metadata, EntityPlayer *player)
{
	(void)world;
	(void)x;
	(void)y;
	(void)z;
	(void)metadata;
	(void)player;
}

void Block::onSetBlockIDWithMetaData(World *world, int_t x, int_t y, int_t z, int_t metadata)
{
	(void)world;
	(void)x;
	(void)y;
	(void)z;
	(void)metadata;
}

void Block::fillWithRain(World *world, int_t x, int_t y, int_t z)
{
	(void)world;
	(void)x;
	(void)y;
	(void)z;
}

bool Block::isFlowerPot()
{
	return false;
}

bool Block::func_82506_l()
{
	return true;
}

bool Block::canDropFromExplosion(Explosion *explosion)
{
	(void)explosion;
	return true;
}

bool Block::isAssociatedBlockID(int_t blockId)
{
	return this->blockID == blockId;
}

bool Block::hasComparatorInputOverride()
{
	return false;
}

int_t Block::getComparatorInputOverride(World *world, int_t x, int_t y, int_t z, int_t side)
{
	(void)world;
	(void)x;
	(void)y;
	(void)z;
	(void)side;
	return 0;
}

TileEntity *Block::getBlockEntity()
{
	return nullptr;
}

bool Block::isAssociatedBlockID(int_t blockId, int_t otherBlockId)
{
	if (blockId == otherBlockId)
		return true;
	if (blockId <= 0 || blockId >= BLOCK_REGISTRY_SIZE ||
		otherBlockId <= 0 || otherBlockId >= BLOCK_REGISTRY_SIZE ||
		blocksList[blockId] == nullptr || blocksList[otherBlockId] == nullptr)
		return false;
	return blocksList[blockId]->isAssociatedBlockID(otherBlockId);
}

bool Block::isComparatorId(int_t blockId)
{
	return blockId == 149 || blockId == 150;
}

void Block::initialize()
{
	soundPowderFootstep = new StepSound("stone", 1.0f, 1.0f);
	soundWoodFootstep = new StepSound("wood", 1.0f, 1.0f);
	soundGravelFootstep = new StepSound("gravel", 1.0f, 1.0f);
	soundGrassFootstep = new StepSound("grass", 1.0f, 1.0f);
	soundStoneFootstep = new StepSound("stone", 1.0f, 1.0f);
	soundMetalFootstep = new StepSound("stone", 1.0f, 1.5f);
	soundGlassFootstep = new StepSoundStone("stone", 1.0f, 1.0f);
	soundClothFootstep = new StepSound("cloth", 1.0f, 1.0f);
	soundSandFootstep = new StepSoundSand("sand", 1.0f, 1.0f);
	soundAnvilFootstep = new StepSoundAnvil("anvil", 0.3f, 1.0f);

	stone = (new BlockStone(1, 1))->setHardness(1.5f)->setResistance(10.0f)->setStepSound(soundStoneFootstep)->setBlockName("stone");
	grass = static_cast<BlockGrass *>((new BlockGrass(2))->setHardness(0.6f)->setStepSound(soundGrassFootstep)->setBlockName("grass"));
	dirt = (new BlockDirt(3, 2))->setHardness(0.5f)->setStepSound(soundGravelFootstep)->setBlockName("dirt");
	cobblestone = (new Block(4, 16, Material::rock))->setHardness(2.0f)->setResistance(10.0f)->setStepSound(soundStoneFootstep)->setBlockName("stonebrick");
	planks = (new BlockWood(5))->setHardness(2.0f)->setResistance(5.0f)->setStepSound(soundWoodFootstep)->setBlockName("wood")->setRequiresSelfNotify();
	sapling = (new BlockSapling(6, 15))->setHardness(0.0f)->setStepSound(soundGrassFootstep)->setBlockName("sapling")->setRequiresSelfNotify();
	bedrock = (new Block(7, 17, Material::rock))->setBlockUnbreakable()->setResistance(6000000.0f)->setStepSound(soundStoneFootstep)->setBlockName("bedrock")->disableStats();
	waterMoving = (new BlockFlowing(8, Material::water))->setHardness(100.0f)->setLightOpacity(3)->setBlockName("water")->disableStats()->setRequiresSelfNotify();
	waterStill = (new BlockStationary(9, Material::water))->setHardness(100.0f)->setLightOpacity(3)->setBlockName("water")->disableStats()->setRequiresSelfNotify();
	lavaMoving = (new BlockFlowing(10, Material::lava))->setHardness(0.0f)->setLightValue(1.0f)->setLightOpacity(255)->setBlockName("lava")->disableStats()->setRequiresSelfNotify();
	lavaStill = (new BlockStationary(11, Material::lava))->setHardness(100.0f)->setLightValue(1.0f)->setLightOpacity(255)->setBlockName("lava")->disableStats()->setRequiresSelfNotify();
	sand = (new BlockSand1710(12, 18))->setHardness(0.5f)->setStepSound(soundSandFootstep)->setBlockName("sand");
	gravel = (new BlockGravel(13, 19))->setHardness(0.6f)->setStepSound(soundGravelFootstep)->setBlockName("gravel");
	oreGold = (new BlockOre(14, 32))->setHardness(3.0f)->setResistance(5.0f)->setStepSound(soundStoneFootstep)->setBlockName("oreGold");
	oreIron = (new BlockOre(15, 33))->setHardness(3.0f)->setResistance(5.0f)->setStepSound(soundStoneFootstep)->setBlockName("oreIron");
	oreCoal = (new BlockOre(16, 34))->setHardness(3.0f)->setResistance(5.0f)->setStepSound(soundStoneFootstep)->setBlockName("oreCoal");
	wood = (new BlockLog(17))->setHardness(2.0f)->setStepSound(soundWoodFootstep)->setBlockName("log")->setRequiresSelfNotify();
	leaves = static_cast<BlockLeaves *>((new BlockLeaves(18, 52))->setHardness(0.2f)->setLightOpacity(1)->setStepSound(soundGrassFootstep)->setBlockName("leaves")->setRequiresSelfNotify());
	sponge = (new BlockSponge(19))->setHardness(0.6f)->setStepSound(soundGrassFootstep)->setBlockName("sponge");
	glass = (new BlockGlass(20, 49, Material::glass, false))->setHardness(0.3f)->setStepSound(soundGlassFootstep)->setBlockName("glass");
	oreLapis = (new BlockOre(21, 160))->setHardness(3.0f)->setResistance(5.0f)->setStepSound(soundStoneFootstep)->setBlockName("oreLapis");
	blockLapis = (new Block(22, 144, Material::rock))->setHardness(3.0f)->setResistance(5.0f)->setStepSound(soundStoneFootstep)->setBlockName("blockLapis");
	dispenser = (new BlockDispenser(23))->setHardness(3.5f)->setStepSound(soundStoneFootstep)->setBlockName("dispenser")->setRequiresSelfNotify();
	sandStone = (new BlockSandStone(24))->setStepSound(soundStoneFootstep)->setHardness(0.8f)->setBlockName("sandStone")->setRequiresSelfNotify();
	musicBlock = (new BlockNote(25))->setHardness(0.8f)->setBlockName("musicBlock")->setRequiresSelfNotify();
	blockBed = (new BlockBed(26))->setHardness(0.2f)->setBlockName("bed")->disableStats()->setRequiresSelfNotify();
	railPowered = (new BlockRailPowered(27))->setHardness(0.7f)->setStepSound(soundMetalFootstep)->setBlockName("goldenRail")->setRequiresSelfNotify();
	railDetector = (new BlockDetectorRail(28, 195))->setHardness(0.7f)->setStepSound(soundMetalFootstep)->setBlockName("detectorRail")->setRequiresSelfNotify();
	pistonStickyBase = (new BlockPistonBase(29, 106, true))->setBlockName("pistonStickyBase")->setRequiresSelfNotify();
	web = (new BlockWeb(30, 11))->setLightOpacity(1)->setHardness(4.0f)->setBlockName("web");
	tallGrass = static_cast<BlockTallGrass *>((new BlockTallGrass(31, 39))->setHardness(0.0f)->setStepSound(soundGrassFootstep)->setBlockName("tallgrass"));
	deadBush = static_cast<BlockDeadBush *>((new BlockDeadBush(32, 55))->setHardness(0.0f)->setStepSound(soundGrassFootstep)->setBlockName("deadbush"));
	pistonBase = (new BlockPistonBase(33, 107, false))->setBlockName("pistonBase")->setRequiresSelfNotify();
	pistonExtension = static_cast<BlockPistonExtension *>((new BlockPistonExtension(34, 107))->setRequiresSelfNotify());
	cloth = (new BlockCloth())->setHardness(0.8f)->setStepSound(soundClothFootstep)->setBlockName("cloth")->setRequiresSelfNotify();
	pistonMoving = new BlockPistonMoving(36);
	plantYellow = static_cast<BlockFlower *>((new BlockFlower(37, 13))->setHardness(0.0f)->setStepSound(soundGrassFootstep)->setBlockName("flower1"));
	plantRed = static_cast<BlockFlower *>((new BlockRedFlower1710(38, 12))->setHardness(0.0f)->setStepSound(soundGrassFootstep)->setBlockName("flower2"));
	mushroomBrown = static_cast<BlockFlower *>((new BlockMushroom(39, 29))->setHardness(0.0f)->setStepSound(soundGrassFootstep)->setLightValue(0.125f)->setBlockName("mushroom"));
	mushroomRed = static_cast<BlockFlower *>((new BlockMushroom(40, 28))->setHardness(0.0f)->setStepSound(soundGrassFootstep)->setBlockName("mushroom"));
	blockGold = (new BlockOreStorage(41, 23))->setHardness(3.0f)->setResistance(10.0f)->setStepSound(soundMetalFootstep)->setBlockName("blockGold");
	blockSteel = (new BlockOreStorage(42, 22))->setHardness(5.0f)->setResistance(10.0f)->setStepSound(soundMetalFootstep)->setBlockName("blockIron");
	stairDouble = (new BlockStep(43, true))->setHardness(2.0f)->setResistance(10.0f)->setStepSound(soundStoneFootstep)->setBlockName("stoneSlab");
	stairSingle = (new BlockStep(44, false))->setHardness(2.0f)->setResistance(10.0f)->setStepSound(soundStoneFootstep)->setBlockName("stoneSlab");
	brick = (new Block(45, 7, Material::rock))->setHardness(2.0f)->setResistance(10.0f)->setStepSound(soundStoneFootstep)->setBlockName("brick");
	tnt = (new BlockTNT(46, 8))->setHardness(0.0f)->setStepSound(soundGrassFootstep)->setBlockName("tnt");
	bookShelf = (new BlockBookshelf(47, 35))->setHardness(1.5f)->setStepSound(soundWoodFootstep)->setBlockName("bookshelf");
	cobblestoneMossy = (new Block(48, 36, Material::rock))->setHardness(2.0f)->setResistance(10.0f)->setStepSound(soundStoneFootstep)->setBlockName("stoneMoss");
	obsidian = (new BlockObsidian(49, 37))->setHardness(50.0f)->setResistance(2000.0f)->setStepSound(soundStoneFootstep)->setBlockName("obsidian");
	torchWood = (new BlockTorch(50, 80))->setHardness(0.0f)->setLightValue(0.9375f)->setStepSound(soundWoodFootstep)->setBlockName("torch")->setRequiresSelfNotify();
	fire = static_cast<BlockFire *>((new BlockFire(51, 31))->setHardness(0.0f)->setLightValue(1.0f)->setStepSound(soundWoodFootstep)->setBlockName("fire")->disableStats());
	mobSpawner = (new BlockMobSpawner(52, 65))->setHardness(5.0f)->setStepSound(soundMetalFootstep)->setBlockName("mobSpawner")->disableStats();
	stairCompactPlanks = (new BlockStairs(53, planks))->setBlockName("stairsWood")->setRequiresSelfNotify();
	chest = (new BlockChest(54))->setHardness(2.5f)->setStepSound(soundWoodFootstep)->setBlockName("chest")->setRequiresSelfNotify();
	redstoneWire = (new BlockRedstoneWire(55, 164))->setHardness(0.0f)->setStepSound(soundPowderFootstep)->setBlockName("redstoneDust")->disableStats()->setRequiresSelfNotify();
	oreDiamond = (new BlockOre(56, 50))->setHardness(3.0f)->setResistance(5.0f)->setStepSound(soundStoneFootstep)->setBlockName("oreDiamond");
	blockDiamond = (new BlockOreStorage(57, 24))->setHardness(5.0f)->setResistance(10.0f)->setStepSound(soundMetalFootstep)->setBlockName("blockDiamond");
	workbench = (new BlockWorkbench(58))->setHardness(2.5f)->setStepSound(soundWoodFootstep)->setBlockName("workbench");
	crops = (new BlockCrops(59, 88))->setHardness(0.0f)->setStepSound(soundGrassFootstep)->setBlockName("crops")->disableStats()->setRequiresSelfNotify();
	tilledField = (new BlockFarmland(60))->setHardness(0.6f)->setStepSound(soundGravelFootstep)->setBlockName("farmland")->setRequiresSelfNotify();
	stoneOvenIdle = (new BlockFurnace(61, false))->setHardness(3.5f)->setStepSound(soundStoneFootstep)->setBlockName("furnace")->setRequiresSelfNotify();
	stoneOvenActive = (new BlockFurnace(62, true))->setHardness(3.5f)->setStepSound(soundStoneFootstep)->setLightValue(0.875f)->setBlockName("furnace")->setRequiresSelfNotify();
	signPost = (new BlockSign(63, createTileEntitySign, true))->setHardness(1.0f)->setStepSound(soundWoodFootstep)->setBlockName("sign")->disableStats()->setRequiresSelfNotify();
	doorWood = (new BlockDoor(64, Material::wood))->setHardness(3.0f)->setStepSound(soundWoodFootstep)->setBlockName("doorWood")->disableStats()->setRequiresSelfNotify();
	ladder = (new BlockLadder(65, 83))->setHardness(0.4f)->setStepSound(soundWoodFootstep)->setBlockName("ladder")->setRequiresSelfNotify();
	rail = (new BlockRail(66, 128, false))->setHardness(0.7f)->setStepSound(soundMetalFootstep)->setBlockName("rail")->setRequiresSelfNotify();
	railActivator = (new BlockRailPowered(157, true))->setHardness(0.7f)->setStepSound(soundMetalFootstep)->setBlockName("activatorRail")->setRequiresSelfNotify();
	stairCompactCobblestone = (new BlockStairs(67, cobblestone))->setBlockName("stairsStone")->setRequiresSelfNotify();
	signWall = (new BlockSign(68, createTileEntitySign, false))->setHardness(1.0f)->setStepSound(soundWoodFootstep)->setBlockName("sign")->disableStats()->setRequiresSelfNotify();
	lever = (new BlockLever(69, 96))->setHardness(0.5f)->setStepSound(soundWoodFootstep)->setBlockName("lever")->setRequiresSelfNotify();
	pressurePlateStone = (new BlockPressurePlate(70, stone->blockIndexInTexture, EnumMobType::mobs, Material::rock))->setHardness(0.5f)->setStepSound(soundStoneFootstep)->setBlockName("pressurePlate")->setRequiresSelfNotify();
	doorSteel = (new BlockDoor(71, Material::iron))->setHardness(5.0f)->setStepSound(soundMetalFootstep)->setBlockName("doorIron")->disableStats()->setRequiresSelfNotify();
	pressurePlatePlanks = (new BlockPressurePlate(72, planks->blockIndexInTexture, EnumMobType::everything, Material::wood))->setHardness(0.5f)->setStepSound(soundWoodFootstep)->setBlockName("pressurePlate")->setRequiresSelfNotify();
	oreRedstone = (new BlockRedstoneOre(73, 51, false))->setHardness(3.0f)->setResistance(5.0f)->setStepSound(soundStoneFootstep)->setBlockName("oreRedstone")->setRequiresSelfNotify();
	oreRedstoneGlowing = (new BlockRedstoneOre(74, 51, true))->setLightValue(0.625f)->setHardness(3.0f)->setResistance(5.0f)->setStepSound(soundStoneFootstep)->setBlockName("oreRedstone")->setRequiresSelfNotify();
	torchRedstoneIdle = (new BlockRedstoneTorch(75, 115, false))->setHardness(0.0f)->setStepSound(soundWoodFootstep)->setBlockName("notGate")->setRequiresSelfNotify();
	torchRedstoneActive = (new BlockRedstoneTorch(76, 99, true))->setHardness(0.0f)->setLightValue(0.5f)->setStepSound(soundWoodFootstep)->setBlockName("notGate")->setRequiresSelfNotify();
	button = (new BlockButtonStone(77))->setHardness(0.5f)->setStepSound(soundStoneFootstep)->setBlockName("button")->setRequiresSelfNotify();
	snow = (new BlockSnow(78, 66))->setHardness(0.1f)->setStepSound(soundClothFootstep)->setBlockName("snow")->setLightOpacity(0);
	ice = (new BlockIce(79, 67))->setHardness(0.5f)->setLightOpacity(3)->setStepSound(soundGlassFootstep)->setBlockName("ice");
	blockSnow = (new BlockSnowBlock(80, 66))->setHardness(0.2f)->setStepSound(soundClothFootstep)->setBlockName("snow");
	cactus = (new BlockCactus(81, 70))->setHardness(0.4f)->setStepSound(soundClothFootstep)->setBlockName("cactus");
	blockClay = (new BlockClay(82, 72))->setHardness(0.6f)->setStepSound(soundGravelFootstep)->setBlockName("clay");
	reed = (new BlockReed(83, 73))->setHardness(0.0f)->setStepSound(soundGrassFootstep)->setBlockName("reeds")->disableStats();
	jukebox = (new BlockJukeBox(84, 74))->setHardness(2.0f)->setResistance(10.0f)->setStepSound(soundStoneFootstep)->setBlockName("jukebox")->setRequiresSelfNotify();
	fence = (new BlockFence(85, 4))->setHardness(2.0f)->setResistance(5.0f)->setStepSound(soundWoodFootstep)->setBlockName("fence");
	pumpkin = (new BlockPumpkin(86, 102, false))->setHardness(1.0f)->setStepSound(soundWoodFootstep)->setBlockName("pumpkin")->setRequiresSelfNotify();
	netherrack = (new BlockNetherrack(87, 103))->setHardness(0.4f)->setStepSound(soundStoneFootstep)->setBlockName("hellrock");
	slowSand = (new BlockSoulSand(88, 104))->setHardness(0.5f)->setStepSound(soundSandFootstep)->setBlockName("hellsand");
	glowStone = (new BlockGlowStone(89, 105, Material::glass))->setHardness(0.3f)->setStepSound(soundGlassFootstep)->setLightValue(1.0f)->setBlockName("lightgem");
	portal = static_cast<BlockPortal *>((new BlockPortal(90, 14))->setHardness(-1.0f)->setStepSound(soundGlassFootstep)->setLightValue(0.75f)->setBlockName("portal"));
	pumpkinLantern = (new BlockPumpkin(91, 102, true))->setHardness(1.0f)->setStepSound(soundWoodFootstep)->setLightValue(1.0f)->setBlockName("litpumpkin")->setRequiresSelfNotify();
	cake = (new BlockCake(92, 121))->setHardness(0.5f)->setStepSound(soundClothFootstep)->setBlockName("cake")->disableStats()->setRequiresSelfNotify();
	redstoneRepeaterIdle = (new BlockRedstoneRepeater(93, false))->setHardness(0.0f)->setStepSound(soundWoodFootstep)->setBlockName("diode")->disableStats()->setRequiresSelfNotify();
	redstoneRepeaterActive = (new BlockRedstoneRepeater(94, true))->setHardness(0.0f)->setLightValue(0.625f)->setStepSound(soundWoodFootstep)->setBlockName("diode")->disableStats()->setRequiresSelfNotify();
	// Java 1.7.10 gave id 95 to stained glass (the 1.2-1.6 locked chest is gone;
	// a saved one loads as white stained glass, as in Java).
	stainedGlass = (new BlockStainedGlass1710(95))->setHardness(0.3f)->setStepSound(soundGlassFootstep)->setBlockName("stainedGlass")->setRequiresSelfNotify();
	trapdoor = (new BlockTrapDoor(96, Material::wood))->setHardness(3.0f)->setStepSound(soundWoodFootstep)->setBlockName("trapdoor")->disableStats()->setRequiresSelfNotify();
	silverfish = (new BlockSilverfish(97))->setHardness(12.0f / 16.0f)->setBlockName("monsterStoneEgg");
	stoneBrick = (new BlockStoneBrick(98))->setHardness(1.5f)->setResistance(10.0f)->setStepSound(soundStoneFootstep)->setBlockName("stonebricksmooth");
	mushroomCapBrown = static_cast<BlockMushroomCap *>((new BlockMushroomCap(99, Material::wood, 142, 0))->setHardness(0.2f)->setStepSound(soundWoodFootstep)->setBlockName("mushroom")->setRequiresSelfNotify());
	mushroomCapRed = static_cast<BlockMushroomCap *>((new BlockMushroomCap(100, Material::wood, 142, 1))->setHardness(0.2f)->setStepSound(soundWoodFootstep)->setBlockName("mushroom")->setRequiresSelfNotify());
	fenceIron = (new BlockPane(101, 85, 85, Material::iron, true))->setHardness(5.0f)->setResistance(10.0f)->setStepSound(soundMetalFootstep)->setBlockName("fenceIron");
	thinGlass = (new BlockPane(102, 49, 148, Material::glass, false))->setHardness(0.3f)->setStepSound(soundGlassFootstep)->setBlockName("thinGlass");
	melon = (new BlockMelon(103))->setHardness(1.0f)->setStepSound(soundWoodFootstep)->setBlockName("melon");
	pumpkinStem = (new BlockStem(104, pumpkin))->setHardness(0.0f)->setStepSound(soundWoodFootstep)->setBlockName("pumpkinStem")->setRequiresSelfNotify();
	melonStem = (new BlockStem(105, melon))->setHardness(0.0f)->setStepSound(soundWoodFootstep)->setBlockName("pumpkinStem")->setRequiresSelfNotify();
	vine = static_cast<BlockVine *>((new BlockVine(106))->setHardness(0.2f)->setStepSound(soundGrassFootstep)->setBlockName("vine")->setRequiresSelfNotify());
	fenceGate = (new BlockFenceGate(107, 4))->setHardness(2.0f)->setResistance(5.0f)->setStepSound(soundWoodFootstep)->setBlockName("fenceGate")->setRequiresSelfNotify();
	stairsBrick = (new BlockStairs(108, brick))->setBlockName("stairsBrick")->setRequiresSelfNotify();
	stairsStoneBrickSmooth = (new BlockStairs(109, stoneBrick))->setBlockName("stairsStoneBrickSmooth")->setRequiresSelfNotify();
	mycelium = static_cast<BlockMycelium *>((new BlockMycelium(110))->setHardness(0.6f)->setStepSound(soundGrassFootstep)->setBlockName("mycel"));
	waterlily = static_cast<BlockLilyPad *>((new BlockLilyPad(111, 76))->setHardness(0.0f)->setStepSound(soundGrassFootstep)->setBlockName("waterlily"));
	netherBrick = (new Block(112, 224, Material::rock))->setHardness(2.0f)->setResistance(10.0f)->setStepSound(soundStoneFootstep)->setBlockName("netherBrick");
	netherFence = (new BlockFence(113, 224, Material::rock))->setHardness(2.0f)->setResistance(10.0f)->setStepSound(soundStoneFootstep)->setBlockName("netherFence");
	stairsNetherBrick = (new BlockStairs(114, netherBrick))->setBlockName("stairsNetherBrick")->setRequiresSelfNotify();
	netherStalk = (new BlockNetherStalk(115))->setBlockName("netherStalk")->setRequiresSelfNotify();
	enchantmentTable = (new BlockEnchantmentTable(116))->setHardness(5.0f)->setResistance(2000.0f)->setBlockName("enchantmentTable");
	brewingStand = (new BlockBrewingStand(117))->setHardness(0.5f)->setLightValue(2.0f / 16.0f)->setBlockName("brewingStand")->setRequiresSelfNotify();
	cauldron = (new BlockCauldron(118))->setHardness(2.0f)->setBlockName("cauldron")->setRequiresSelfNotify();
	endPortal = (new BlockEndPortal(119, Material::portal))->setHardness(-1.0f)->setBlockName("endPortal")->setResistance(6000000.0f);
	endPortalFrame = (new BlockEndPortalFrame(120))->setStepSound(soundGlassFootstep)->setLightValue(2.0f / 16.0f)->setHardness(-1.0f)->setBlockName("endPortalFrame")->setRequiresSelfNotify()->setResistance(6000000.0f);
	whiteStone = (new Block(121, 175, Material::rock))->setHardness(3.0f)->setResistance(15.0f)->setStepSound(soundStoneFootstep)->setBlockName("whiteStone");
	dragonEgg = (new BlockDragonEgg(122, 167))->setHardness(3.0f)->setResistance(15.0f)->setStepSound(soundStoneFootstep)->setLightValue(2.0f / 16.0f)->setBlockName("dragonEgg");
	redstoneLampIdle = (new BlockRedstoneLight(123, false))->setHardness(0.3f)->setStepSound(soundGlassFootstep)->setBlockName("redstoneLight");
	redstoneLampActive = (new BlockRedstoneLight(124, true))->setHardness(0.3f)->setStepSound(soundGlassFootstep)->setBlockName("redstoneLight");
	stairsSandStone = (new BlockStairs(128, sandStone, 0))->setBlockName("stairsSandStone")->setRequiresSelfNotify();
	oreEmerald = (new BlockOre(129, TEX152_BLOCK_ICON("oreEmerald.png")))->setHardness(3.0f)->setResistance(5.0f)->setStepSound(soundStoneFootstep)->setBlockName("oreEmerald"); // 1.5.2 icon: oreEmerald.png
	blockEmerald = (new BlockOreStorage(133, TEX152_BLOCK_ICON("blockEmerald.png")))->setHardness(5.0f)->setResistance(10.0f)->setStepSound(soundMetalFootstep)->setBlockName("blockEmerald"); // 1.5.2 icon: blockEmerald.png
	stairsWoodSpruce = (new BlockStairs(134, planks, 1))->setBlockName("stairsWoodSpruce")->setRequiresSelfNotify();
	stairsWoodBirch = (new BlockStairs(135, planks, 2))->setBlockName("stairsWoodBirch")->setRequiresSelfNotify();
	stairsWoodJungle = (new BlockStairs(136, planks, 3))->setBlockName("stairsWoodJungle")->setRequiresSelfNotify();
	carrot = (new BlockCarrot(141))->setBlockName("carrots")->disableStats()->setRequiresSelfNotify();
	potato = (new BlockPotato(142))->setBlockName("potatoes")->disableStats()->setRequiresSelfNotify();
	blockRedstone = (new BlockPoweredOre(152, TEX152_BLOCK_ICON("blockRedstone.png")))->setHardness(5.0f)->setResistance(10.0f)->setStepSound(soundMetalFootstep)->setBlockName("blockRedstone"); // 1.5.2 icon: blockRedstone.png
	oreNetherQuartz = (new BlockOre(153, TEX152_BLOCK_ICON("netherquartz.png")))->setHardness(3.0f)->setResistance(5.0f)->setStepSound(soundStoneFootstep)->setBlockName("netherquartz"); // 1.5.2 icon: netherquartz.png
	blockNetherQuartz = (new BlockQuartz(155))->setStepSound(soundStoneFootstep)->setHardness(0.8f)->setBlockName("quartzBlock")->setRequiresSelfNotify();
	stairsNetherQuartz = (new BlockStairs(156, blockNetherQuartz, 0))->setBlockName("stairsQuartz")->setRequiresSelfNotify();
	woodDoubleSlab = (new BlockWoodSlab(125, true))->setHardness(2.0f)->setResistance(5.0f)->setStepSound(soundWoodFootstep)->setBlockName("woodSlab")->setRequiresSelfNotify();
	woodSingleSlab = (new BlockWoodSlab(126, false))->setHardness(2.0f)->setResistance(5.0f)->setStepSound(soundWoodFootstep)->setBlockName("woodSlab")->setRequiresSelfNotify();
	cocoaPlant = (new BlockCocoa(127))->setHardness(0.2f)->setResistance(5.0f)->setStepSound(soundWoodFootstep)->setBlockName("cocoa")->setRequiresSelfNotify();
	enderChest = (new BlockEnderChest(130))->setHardness(22.5f)->setResistance(1000.0f)->setStepSound(soundStoneFootstep)->setBlockName("enderChest")->setLightValue(0.5f)->setRequiresSelfNotify();
	commandBlock = (new BlockCommandBlock(137))->setBlockUnbreakable()->setResistance(6000000.0f)->setBlockName("commandBlock")->setRequiresSelfNotify();
	beacon = (new BlockBeacon(138))->setBlockName("beacon")->setLightValue(1.0f)->setRequiresSelfNotify();
	cobblestoneWall = (new BlockWall(139, cobblestone))->setBlockName("cobbleWall")->setRequiresSelfNotify();
	flowerPot = (new BlockFlowerPot(140))->setHardness(0.0f)->setStepSound(soundPowderFootstep)->setBlockName("flowerPot")->setRequiresSelfNotify();
	skull = (new BlockSkull(144))->setHardness(1.0f)->setStepSound(soundStoneFootstep)->setBlockName("skull")->setRequiresSelfNotify();
	anvil = (new BlockAnvil(145))->setHardness(5.0f)->setStepSound(soundAnvilFootstep)->setResistance(2000.0f)->setBlockName("anvil")->setRequiresSelfNotify();
	tripWireSource = (new BlockTripWireSource(131))->setBlockName("tripWireSource")->setRequiresSelfNotify();
	tripWire = (new BlockTripWire(132))->setBlockName("tripWire")->setRequiresSelfNotify();
	woodenButton = (new BlockButtonWood(143))->setHardness(0.5f)->setStepSound(soundWoodFootstep)->setBlockName("button")->setRequiresSelfNotify();
	buttonWood = woodenButton;
	chestTrapped = (new BlockChest(146, 1))->setHardness(2.5f)->setStepSound(soundWoodFootstep)->setBlockName("chestTrap")->setRequiresSelfNotify();
	pressurePlateGold = (new BlockPressurePlateWeighted(147, blockGold->blockIndexInTexture, Material::iron, 64))->setHardness(0.5f)->setStepSound(soundMetalFootstep)->setBlockName("weightedPlate_light")->setRequiresSelfNotify();
	pressurePlateIron = (new BlockPressurePlateWeighted(148, blockSteel->blockIndexInTexture, Material::iron, 640))->setHardness(0.5f)->setStepSound(soundMetalFootstep)->setBlockName("weightedPlate_heavy")->setRequiresSelfNotify();
	daylightSensor = (new BlockDaylightDetector(151))->setHardness(0.2f)->setStepSound(soundWoodFootstep)->setBlockName("daylightDetector")->setRequiresSelfNotify();
	daylightDetector = daylightSensor;
	redstoneComparatorIdle = (new BlockComparator(149, false))->setHardness(0.0f)->setStepSound(soundWoodFootstep)->setBlockName("comparator")->disableStats()->setRequiresSelfNotify();
	redstoneComparatorActive = (new BlockComparator(150, true))->setHardness(0.0f)->setLightValue(0.625f)->setStepSound(soundWoodFootstep)->setBlockName("comparator")->disableStats()->setRequiresSelfNotify();
	hopperBlock = (new BlockHopper(154))->setHardness(3.0f)->setResistance(8.0f)->setStepSound(soundWoodFootstep)->setBlockName("hopper")->setRequiresSelfNotify();
	dropper = (new BlockDropper(158))->setHardness(3.5f)->setStepSound(soundStoneFootstep)->setBlockName("dropper")->setRequiresSelfNotify();
	// Java 1.6.4 Block.java, same ids, hardness, resistance, sounds and names, so
	// 1.6.4 worlds and servers line up. Registered before the ItemBlock loop below:
	// that loop runs BlockFire::initializeBlock, which sets the hay/coal burn rates.
	// The NewFeatures hay_block/coal_block/terracotta (ids 781/803/714..730) are
	// no longer registered in this build: they are converted to these on chunk
	// load, item NBT and server tables (NewFeatures::java164Replacement, buzon 203).
	stainedClay = (new BlockStainedClay(159))->setHardness(1.25f)->setResistance(7.0f)->setStepSound(soundStoneFootstep)->setBlockName("clayHardenedStained")->setRequiresSelfNotify();
	hay = (new BlockHay(170))->setHardness(0.5f)->setStepSound(soundGrassFootstep)->setBlockName("hayBlock")->setRequiresSelfNotify();
	carpet = (new BlockCarpet(171))->setHardness(0.1f)->setStepSound(soundClothFootstep)->setBlockName("woolCarpet")->setLightOpacity(0)->setRequiresSelfNotify();
	hardenedClay = (new Block164Cube(172, Blocks164::CELL_HARDENED_CLAY, Material::rock))->setHardness(1.25f)->setResistance(7.0f)->setStepSound(soundStoneFootstep)->setBlockName("clayHardened");
	coalBlock = (new Block164Cube(173, Blocks164::CELL_COAL_BLOCK, Material::rock))->setHardness(5.0f)->setResistance(10.0f)->setStepSound(soundStoneFootstep)->setBlockName("blockCoal");
	// Java 1.7.10 Block.registerBlocks (Block.java 1.7.10): hardness, sounds and names as there.
	stainedGlassPane = (new BlockStainedGlassPane1710(160))->setHardness(0.3f)->setStepSound(soundGlassFootstep)->setBlockName("thinStainedGlass")->setRequiresSelfNotify();
	leaves2 = (new BlockNewLeaf(161))->setHardness(0.2f)->setLightOpacity(1)->setStepSound(soundGrassFootstep)->setBlockName("leaves")->setRequiresSelfNotify();
	wood2 = (new BlockNewLog(162))->setHardness(2.0f)->setStepSound(soundWoodFootstep)->setBlockName("log")->setRequiresSelfNotify();
	stairsWoodAcacia = (new BlockStairs(163, planks, 4))->setBlockName("stairsWoodAcacia")->setRequiresSelfNotify();
	stairsWoodDarkOak = (new BlockStairs(164, planks, 5))->setBlockName("stairsWoodDarkOak")->setRequiresSelfNotify();
	icePacked = (new BlockPackedIce(174))->setHardness(0.5f)->setStepSound(soundGlassFootstep)->setBlockName("icePacked");
	doublePlant = (new BlockDoublePlant(175))->setHardness(0.0f)->setStepSound(soundGrassFootstep)->setBlockName("doublePlant")->setRequiresSelfNotify();
	// Old blocks with 1.7.10 metadata on /blocks164.png (Blocks164::markMetaBlock).
	Block *const metaBlocks[] = { dirt, sand, planks, sapling, wood, plantRed, woodSingleSlab, woodDoubleSlab, stairsWoodAcacia, stairsWoodDarkOak };
	for (Block *metaBlock : metaBlocks)
		Blocks164::markMetaBlock(metaBlock->blockID);

	Item::itemsList[cloth->blockID] = (new ItemCloth(cloth->blockID - 256))->setItemName("cloth");
	// Java 1.6.4 Block static {}: stained clay and carpet use ItemCloth (metadata = colour,
	// name tile.<block>.<colour>).
	Item::itemsList[stainedClay->blockID] = (new ItemCloth(stainedClay->blockID - 256))->setItemName("clayHardenedStained");
	Item::itemsList[carpet->blockID] = (new ItemCloth(carpet->blockID - 256))->setItemName("woolCarpet");
	// As Java 1.5.2: each variant has its own name key (tile.log.oak, tile.monsterStoneEgg.stone...).
	static const char *const s_woodTypes[4] = { "oak", "spruce", "birch", "jungle" };
	static const char *const s_silverfishTypes[3] = { "stone", "cobble", "brick" };
	static const char *const s_stoneBrickTypes[4] = { "default", "mossy", "cracked", "chiseled" };
	static const char *const s_sandStoneTypes[3] = { "default", "chiseled", "smooth" };
	Item::itemsList[wood->blockID] = (new ItemMultiTextureTile(wood->blockID - 256, wood, s_woodTypes, 4))->setItemName("log");
	// Java 1.7.10 item names (ItemMultiTexture with each block's name table).
	static const char *const s_plankTypes[6] = { "oak", "spruce", "birch", "jungle", "acacia", "big_oak" };
	static const char *const s_saplingTypes[6] = { "oak", "spruce", "birch", "jungle", "acacia", "roofed_oak" };
	static const char *const s_dirtTypes[3] = { "default", "default", "podzol" };
	static const char *const s_sandTypes[2] = { "default", "red" };
	static const char *const s_redFlowerTypes[9] = { "poppy", "blueOrchid", "allium", "houstonia", "tulipRed", "tulipOrange", "tulipWhite", "tulipPink", "oxeyeDaisy" };
	static const char *const s_newWoodTypes[2] = { "acacia", "big_oak" };
	static const char *const s_doublePlantTypes[6] = { "sunflower", "syringa", "grass", "fern", "rose", "paeonia" };
	Item::itemsList[planks->blockID] = (new ItemMultiTextureTile(planks->blockID - 256, planks, s_plankTypes, 6))->setItemName("wood");
	Item::itemsList[dirt->blockID] = (new ItemMultiTextureTile(dirt->blockID - 256, dirt, s_dirtTypes, 3))->setItemName("dirt");
	Item::itemsList[sand->blockID] = (new ItemMultiTextureTile(sand->blockID - 256, sand, s_sandTypes, 2))->setItemName("sand");
	// Item names come from the block name (ItemBlock::getItemName), so both flowers carry the
	// 1.7.10 block names: tile.flower1.dandelion / tile.flower2.<type> (Blocks.java 1.7.10:52-53,
	// ItemMultiTexture in Item.java :245-246). With the old "flower"/"rose" names the tooltip
	// showed the raw key tile.rose.oxeyeDaisy.name.
	static const char *const s_yellowFlowerTypes[1] = { "dandelion" };
	Item::itemsList[plantYellow->blockID] = (new ItemMultiTextureTile(plantYellow->blockID - 256, plantYellow, s_yellowFlowerTypes, 1))->setItemName("flower1");
	Item::itemsList[plantRed->blockID] = (new ItemMultiTextureTile(plantRed->blockID - 256, plantRed, s_redFlowerTypes, 9))->setItemName("flower2");
	Item::itemsList[wood2->blockID] = (new ItemMultiTextureTile(wood2->blockID - 256, wood2, s_newWoodTypes, 2))->setItemName("log");
	Item::itemsList[leaves2->blockID] = (new ItemNewLeaves(leaves2->blockID - 256, leaves2, s_newWoodTypes, 2))->setItemName("leaves");
	Item::itemsList[stainedGlass->blockID] = (new ItemColoured1710(stainedGlass->blockID - 256, stainedGlass))->setItemName("stainedGlass");
	Item::itemsList[stainedGlassPane->blockID] = (new ItemColoured1710(stainedGlassPane->blockID - 256, stainedGlassPane))->setItemName("thinStainedGlass");
	Item::itemsList[doublePlant->blockID] = (new ItemDoublePlant(doublePlant->blockID - 256, doublePlant, s_doublePlantTypes, 6))->setItemName("doublePlant");
	Item::itemsList[silverfish->blockID] = (new ItemMultiTextureTile(silverfish->blockID - 256, silverfish, s_silverfishTypes, 3))->setItemName("monsterStoneEgg");
	Item::itemsList[stoneBrick->blockID] = (new ItemMultiTextureTile(stoneBrick->blockID - 256, stoneBrick, s_stoneBrickTypes, 4))->setItemName("stonebricksmooth");
	Item::itemsList[sandStone->blockID] = (new ItemMultiTextureTile(sandStone->blockID - 256, sandStone, s_sandStoneTypes, 3))->setItemName("sandStone");
	Item::itemsList[stairSingle->blockID] = (new ItemSlab(stairSingle->blockID - 256, static_cast<BlockHalfSlab *>(stairSingle), static_cast<BlockHalfSlab *>(stairDouble), false))->setItemName("stoneSlab");
	Item::itemsList[stairDouble->blockID] = (new ItemSlab(stairDouble->blockID - 256, static_cast<BlockHalfSlab *>(stairSingle), static_cast<BlockHalfSlab *>(stairDouble), true))->setItemName("stoneSlab");
	Item::itemsList[woodSingleSlab->blockID] = (new ItemSlab(woodSingleSlab->blockID - 256, static_cast<BlockHalfSlab *>(woodSingleSlab), static_cast<BlockHalfSlab *>(woodDoubleSlab), false))->setItemName("woodSlab");
	Item::itemsList[woodDoubleSlab->blockID] = (new ItemSlab(woodDoubleSlab->blockID - 256, static_cast<BlockHalfSlab *>(woodSingleSlab), static_cast<BlockHalfSlab *>(woodDoubleSlab), true))->setItemName("woodSlab");
	Item::itemsList[cobblestoneWall->blockID] = (new ItemMultiTextureTile(cobblestoneWall->blockID - 256, cobblestoneWall, BlockWall::types, 2))->setItemName("cobbleWall");
	Item::itemsList[anvil->blockID] = (new ItemAnvilBlock(anvil))->setItemName("anvil");
	Item::itemsList[sapling->blockID] = (new ItemMultiTextureTile(sapling->blockID - 256, sapling, s_saplingTypes, 6))->setItemName("sapling");
	Item::itemsList[leaves->blockID] = (new ItemLeaves(leaves->blockID - 256))->setItemName("leaves");
	Item::itemsList[vine->blockID] = new ItemColored(vine->blockID - 256, false);
	Item::itemsList[tallGrass->blockID] = (new ItemColored(tallGrass->blockID - 256, true))->setBlockNames({"shrub", "grass", "fern"});
	Item::itemsList[waterlily->blockID] = new ItemLilyPad(waterlily->blockID - 256);
	Item::itemsList[pistonBase->blockID] = new ItemPiston(pistonBase->blockID - 256);
	Item::itemsList[pistonStickyBase->blockID] = new ItemPiston(pistonStickyBase->blockID - 256);
	Item::itemsList[snow->blockID] = new ItemSnow(snow->blockID - 256, snow);
	Item::itemsList[blockNetherQuartz->blockID] = (new ItemMultiTextureTile(blockNetherQuartz->blockID - 256, blockNetherQuartz, BlockQuartz::quartzBlockTypes, 3))->setItemName("quartzBlock");
	for (int_t i = 0; i < 256; i++)
	{
		if (blocksList[i] != nullptr && Item::itemsList[i] == nullptr)
		{
			Item::itemsList[i] = new ItemBlock(i - 256);
			blocksList[i]->initializeBlock();
		}
	}

	NewFeatures::registerBlocks();

	// The Block base ctor sets opaqueCubeLookup/lightOpacity from the virtual isOpaqueCube(), but in
	// C++ a virtual call from a base ctor dispatches to Block::isOpaqueCube() (always true), never the
	// subclass override (e.g. plants/flowers/torches return false) — same pitfall as Entity::entityInit.
	// Java's in-ctor virtual dispatch gets this right; C++ does not. Recompute here, now that each block
	// is fully constructed so the override resolves correctly. Preserve any explicit setLightOpacity().
	// The face-culling and static-opacity contracts have the same ctor-dispatch pitfall, so recompute them too.
	for (int_t i = 0; i < BLOCK_REGISTRY_SIZE; i++)
	{
		if (blocksList[i] != nullptr)
		{
			opaqueCubeLookup[i] = blocksList[i]->isOpaqueCube();
			staticOpaqueCubeLookupSafe[i] = blocksList[i]->usesStaticOpaqueCubeLookup();
			usesDefaultFaceCullingLookup[i] = blocksList[i]->usesDefaultFaceCulling();
			vineAttachableLookup[i] = blocksList[i]->blockMaterial != nullptr &&
				blocksList[i]->renderAsNormalBlock() && blocksList[i]->blockMaterial->getIsSolid();
			if (!lightOpacityExplicit[i])
				lightOpacity[i] = blocksList[i]->isOpaqueCube() ? 255 : 0;

			bool neighborBrightness = blocksList[i]->getRenderType() == 10;
			if (dynamic_cast<BlockHalfSlab *>(blocksList[i]) != nullptr ||
				i == tilledField->blockID || canBlockGrass[i])
				neighborBrightness = true;
			useNeighborBrightness[i] = neighborBrightness;
		}
	}

	treeReplaceableLookup[0] = true;
	if (leaves != nullptr)
		treeReplaceableLookup[leaves->blockID] = true;

	canBlockGrass[0] = true;
	stairsCobblestone = stairCompactCobblestone;
	stairsWoodOak = stairCompactPlanks;
	stairsStoneBrick = stairsStoneBrickSmooth;
	stoneSingleSlab = stairSingle;
	stoneButton = button;
	doorIron = doorSteel;
	StatList::initBlockStats(); // func_25154_a (also triggers StatList::initStats internally)
}


void Block::cleanup()
{
	// StepSounds
	delete soundPowderFootstep; soundPowderFootstep = nullptr;
	delete soundWoodFootstep; soundWoodFootstep = nullptr;
	delete soundGravelFootstep; soundGravelFootstep = nullptr;
	delete soundGrassFootstep; soundGrassFootstep = nullptr;
	delete soundStoneFootstep; soundStoneFootstep = nullptr;
	delete soundMetalFootstep; soundMetalFootstep = nullptr;
	delete soundGlassFootstep; soundGlassFootstep = nullptr;
	delete soundClothFootstep; soundClothFootstep = nullptr;
	delete soundSandFootstep; soundSandFootstep = nullptr;
	delete soundAnvilFootstep; soundAnvilFootstep = nullptr;

	// Blocks (via blocksList to avoid double-free)
	for (int i = 0; i < BLOCK_REGISTRY_SIZE; i++)
	{
		if (blocksList[i] != nullptr)
		{
			delete blocksList[i];
			blocksList[i] = nullptr;
		}
	}

	// Clear static pointers (they point into blocksList, already freed)
	stone = nullptr;
	grass = nullptr;
	dirt = nullptr;
	cobblestone = nullptr;
	planks = nullptr;
	sapling = nullptr;
	bedrock = nullptr;
	waterMoving = nullptr;
	waterStill = nullptr;
	lavaMoving = nullptr;
	lavaStill = nullptr;
	sand = nullptr;
	gravel = nullptr;
	oreGold = nullptr;
	oreIron = nullptr;
	oreCoal = nullptr;
	wood = nullptr;
	leaves = nullptr;
	sponge = nullptr;
	glass = nullptr;
	oreLapis = nullptr;
	blockLapis = nullptr;
	dispenser = nullptr;
	sandStone = nullptr;
	musicBlock = nullptr;
	blockBed = nullptr;
	railPowered = nullptr;
	railDetector = nullptr;
	railActivator = nullptr;
	pistonStickyBase = nullptr;
	web = nullptr;
	tallGrass = nullptr;
	deadBush = nullptr;
	pistonBase = nullptr;
	pistonExtension = nullptr;
	cloth = nullptr;
	pistonMoving = nullptr;
	plantYellow = nullptr;
	plantRed = nullptr;
	mushroomBrown = nullptr;
	mushroomRed = nullptr;
	blockGold = nullptr;
	blockSteel = nullptr;
	stairDouble = nullptr;
	stairSingle = nullptr;
	brick = nullptr;
	tnt = nullptr;
	bookShelf = nullptr;
	cobblestoneMossy = nullptr;
	obsidian = nullptr;
	torchWood = nullptr;
	fire = nullptr;
	mobSpawner = nullptr;
	stairCompactPlanks = nullptr;
	chest = nullptr;
	chestTrapped = nullptr;
	redstoneWire = nullptr;
	oreDiamond = nullptr;
	blockDiamond = nullptr;
	workbench = nullptr;
	crops = nullptr;
	tilledField = nullptr;
	stoneOvenIdle = nullptr;
	stoneOvenActive = nullptr;
	signPost = nullptr;
	doorWood = nullptr;
	ladder = nullptr;
	rail = nullptr;
	stairCompactCobblestone = nullptr;
	signWall = nullptr;
	lever = nullptr;
	pressurePlateStone = nullptr;
	doorSteel = nullptr;
	pressurePlatePlanks = nullptr;
	oreRedstone = nullptr;
	oreRedstoneGlowing = nullptr;
	torchRedstoneIdle = nullptr;
	torchRedstoneActive = nullptr;
	button = nullptr;
	snow = nullptr;
	ice = nullptr;
	blockSnow = nullptr;
	cactus = nullptr;
	blockClay = nullptr;
	reed = nullptr;
	jukebox = nullptr;
	fence = nullptr;
	pumpkin = nullptr;
	netherrack = nullptr;
	slowSand = nullptr;
	glowStone = nullptr;
	portal = nullptr;
	pumpkinLantern = nullptr;
	cake = nullptr;
	redstoneRepeaterIdle = nullptr;
	redstoneRepeaterActive = nullptr;
	lockedChest = nullptr;
	trapdoor = nullptr;
	mushroomCapBrown = nullptr;
	mushroomCapRed = nullptr;
	vine = nullptr;
	mycelium = nullptr;
	waterlily = nullptr;
	silverfish = nullptr;
	stoneBrick = nullptr;
	fenceIron = nullptr;
	thinGlass = nullptr;
	melon = nullptr;
	pumpkinStem = nullptr;
	melonStem = nullptr;
	fenceGate = nullptr;
	stairsBrick = nullptr;
	stairsStoneBrickSmooth = nullptr;
	netherBrick = nullptr;
	netherFence = nullptr;
	stairsNetherBrick = nullptr;
	netherStalk = nullptr;
	enchantmentTable = nullptr;
	brewingStand = nullptr;
	cauldron = nullptr;
	endPortal = nullptr;
	endPortalFrame = nullptr;
	whiteStone = nullptr;
	dragonEgg = nullptr;
	redstoneLampIdle = nullptr;
	redstoneLampActive = nullptr;
	stairsSandStone = nullptr;
	oreEmerald = nullptr;
	blockEmerald = nullptr;
	stairsWoodSpruce = nullptr;
	stairsWoodBirch = nullptr;
	stairsWoodJungle = nullptr;
	carrot = nullptr;
	potato = nullptr;
	blockRedstone = nullptr;
	oreNetherQuartz = nullptr;
	blockNetherQuartz = nullptr;
	stairsNetherQuartz = nullptr;
	woodDoubleSlab = nullptr;
	woodSingleSlab = nullptr;
	cocoaPlant = nullptr;
	enderChest = nullptr;
	beacon = nullptr;
	cobblestoneWall = nullptr;
	flowerPot = nullptr;
	skull = nullptr;
	anvil = nullptr;
	woodenButton = nullptr;
	buttonWood = nullptr;
	pressurePlateGold = nullptr;
	pressurePlateIron = nullptr;
	tripWireSource = nullptr;
	tripWire = nullptr;
	daylightSensor = nullptr;
	daylightDetector = nullptr;
	redstoneComparatorIdle = nullptr;
	redstoneComparatorActive = nullptr;
	hopperBlock = nullptr;
	dropper = nullptr;
	commandBlock = nullptr;
	stainedClay = nullptr;
	hay = nullptr;
	carpet = nullptr;
	hardenedClay = nullptr;
	coalBlock = nullptr;
	stainedGlass = nullptr;
	stainedGlassPane = nullptr;
	leaves2 = nullptr;
	wood2 = nullptr;
	stairsWoodAcacia = nullptr;
	stairsWoodDarkOak = nullptr;
	icePacked = nullptr;
	doublePlant = nullptr;
	oreCopper = nullptr;
	ancientDebris = nullptr;
	netheriteBlock = nullptr;
	crimsonNylium = nullptr;
	warpedNylium = nullptr;
	crimsonFungus = nullptr;
	warpedFungus = nullptr;
	crimsonRoots = nullptr;
	warpedRoots = nullptr;
	netherSprouts = nullptr;
	weepingVines = nullptr;
	twistingVines = nullptr;
	weepingVinesPlant = nullptr;
	twistingVinesPlant = nullptr;
	magmaBlock = nullptr;
	cryingObsidian = nullptr;
	soulFire = nullptr;
	soulTorch = nullptr;
	soulLantern = nullptr;
	respawnAnchor = nullptr;
	soulSoil = nullptr;
	blackstone = nullptr;
	polishedBlackstone = nullptr;
	basalt = nullptr;
	crimsonStem = nullptr;
	warpedStem = nullptr;
	netherWartBlock = nullptr;
	warpedWartBlock = nullptr;
	shroomlight = nullptr;
	netherGoldOre = nullptr;
	boneBlock = nullptr;
	gildedBlackstone = nullptr;
	stairsCobblestone = nullptr;
	stairsWoodOak = nullptr;
	stairsStoneBrick = nullptr;
	stoneSingleSlab = nullptr;
	stoneButton = nullptr;
	doorIron = nullptr;
}

Block *Block::setCreativeTab(CreativeTabs *tab)
{
	displayOnCreativeTab = tab;
	return this;
}

CreativeTabs *Block::getCreativeTabToDisplayOn() const
{
	return displayOnCreativeTab;
}

void Block::getSubBlocks(int_t id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
	(void)tab;
	list.push_back(new ItemStack(id, 1, 0));
}
