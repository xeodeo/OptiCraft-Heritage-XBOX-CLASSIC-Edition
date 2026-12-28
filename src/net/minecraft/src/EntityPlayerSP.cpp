#include "AttributeInstance.h"
#include "EntityPlayerSP.h"
#include "scoreboard/Score.h"
#include "scoreboard/ScoreObjective.h"
#include "scoreboard/ScoreObjectiveCriteria.h"
#include "scoreboard/Scoreboard.h"
#include "BiomeGenBase.h"
#include "EntityMinecartCommandBlock.h"
#include "StatFileWriter.h"
#include <algorithm>
#include "SharedMonsterAttributes.h"
#include "mods/adminmode/AdminHooks.h"

#include "GameSettings.h"
#include "KeyBinding.h"
#include "skin/SkinManager.h"
#include "GuiIngame.h"
#include "Material.h"
#include "MathHelper.h"
#include "Minecraft.h"
#include "MovementInput.h"
#include "PlayerController.h"
#include "Session.h"
#include "SoundManager.h"
#include "StatFileWriter.h"
#include "World.h"
#include "java/String.h"
#include "AchievementList.h"
#include "AxisAlignedBB.h"
#include "EntityPickupFX.h"
#include "EntityCrit2FX.h"
#include "GuiChest.h"
#include "GuiHopper.h"
#include "GuiScreenHorseInventory.h"
#include "TileEntityHopper.h"
#include "EntityMinecartHopper.h"
#include "legacy/LegacyCraftingScreen.h"
#include "legacy/LegacyTradingScreen.h"
#include "platform/PlatformConfig.h"
#include "GuiCrafting.h"
#include "net/minecraft/src/legacy/LegacyCraftingScreen.h"
#include "net/minecraft/src/legacy/XboxCraftingScreen.h"
#include "GuiDispenser.h"
#include "GuiEnchantment.h"
#include "GuiRepair.h"
#include "GuiBeacon.h"
#include "GuiCommandBlock.h"
#include "GuiScreenBook.h"
#include "GuiEditSign.h"
#include "GuiFurnace.h"
#include "GuiBrewingStand.h"
#include "GuiMerchant.h"
#include "TileEntityBeacon.h"
#include "GuiWinGame.h"
#include "InventoryPlayer.h"
#include "Item.h"
#include "ItemStack.h"
#include "Achievement.h"
#include "NetClientHandler.h"
#include "EffectRenderer.h"
#include "DamageSource.h"
#include "GuiAchievement.h"
#include "NBTTagCompound.h"
#include "Potion.h"
#include "PotionEffect.h"
#include "EntityHorse.h"

EntityPlayerSP::EntityPlayerSP(Minecraft *minecraft, World *world, Session *session, int_t i)
	: EntityPlayer(world)
	, movementInput(nullptr)
	, sprintingTicksLeft(0)
	, renderArmYaw(0.0f)
	, renderArmPitch(0.0f)
	, prevRenderArmYaw(0.0f)
	, prevRenderArmPitch(0.0f)
	, mc(minecraft)
	, sprintToggleTimer(0)
{
	ensureEntityInit();
	dimension = i;
	if (session != nullptr)
	{
		if (!session->username.empty())
			skinUrl = "http://s3.amazonaws.com/MinecraftSkins/" + session->username + ".png";
		username = session->username;
	}

	const std::string activeSkin = SkinManager::getActiveSkinTexture();
	if (!activeSkin.empty())
	{
		texture = activeSkin;
		skinUrl = "";
	}
}

EntityPlayerSP::~EntityPlayerSP()
{
	delete movementInput;
}

void EntityPlayerSP::moveEntity(double d, double d1, double d2)
{
	EntityPlayer::moveEntity(d, d1, d2);
}

void EntityPlayerSP::updatePlayerActionState()
{
	EntityPlayer::updatePlayerActionState();
	if (movementInput != nullptr)
	{
		moveStrafing = movementInput->moveStrafe;
		moveForward = movementInput->moveForward;
		isJumping = movementInput->jump;
		prevRenderArmYaw = renderArmYaw;
		prevRenderArmPitch = renderArmPitch;
		renderArmPitch += (rotationPitch - renderArmPitch) * 0.5f;
		renderArmYaw += (rotationYaw - renderArmYaw) * 0.5f;
	}
}

void EntityPlayerSP::onLivingUpdate()
{
	updateBiomesExplored();
	if (sprintingTicksLeft > 0)
	{
		--sprintingTicksLeft;
		if (sprintingTicksLeft == 0)
			setSprinting(false);
	}
	if (sprintToggleTimer > 0)
		--sprintToggleTimer;

	if (mc->playerController->func_35643_e())
	{
		posX = posZ = 0.5;
		posX = 0.0;
		posZ = 0.0;
		rotationYaw = (float)ticksExisted / 12.0f;
		rotationPitch = 10.0f;
		posY = 68.5;
		return;
	}

	// The "Press E to open your inventory" reminder is a Java Edition prompt;
	// the Legacy UI has its own control prompts on the HUD, so it is not shown
	// there. Earned achievements still pop up as usual.
	// On a Java 1.7.10 server, only to a player with no achievement at all there.
	NetClientHandler *net17 = mc->getJava17Connection();
	if (!mc->gameSettings->legacyUI && (net17 == nullptr || net17->wantsInventoryHint()) &&
	    !mc->statFileWriter->hasAchievementUnlocked(AchievementList::openInventory))
		mc->guiAchievement->queueAchievementInformation(AchievementList::openInventory);

	prevTimeInPortal = timeInPortal;
	if (inPortal)
	{
		if (!worldObj->multiplayerWorld && ridingEntity != nullptr)
			mountEntity(nullptr);
		if (mc->currentScreen != nullptr)
			mc->displayGuiScreen(nullptr);
		if (timeInPortal == 0.0f)
			mc->sndManager->playSoundFX("portal.trigger", 1.0f, rand.nextFloat() * 0.4f + 0.8f);
		timeInPortal += 0.0125f;
		if (timeInPortal >= 1.0f)
		{
			timeInPortal = 1.0f;
			if (!worldObj->multiplayerWorld)
			{
				timeUntilPortal = 10;
				mc->sndManager->playSoundFX("portal.travel", 1.0f, rand.nextFloat() * 0.4f + 0.8f);
				const int_t targetDimension = dimension == -1 ? 0 : -1;
				mc->usePortal(targetDimension);
				triggerAchievement(AchievementList::portal);
			}
		}
		inPortal = false;
	}
	else if (isPotionActive(Potion::confusion) && getActivePotionEffect(Potion::confusion)->getDuration() > 60)
	{
		timeInPortal += (2.0f / 3.0f) * 0.01f;
		if (timeInPortal > 1.0f)
			timeInPortal = 1.0f;
	}
	else
	{
		if (timeInPortal > 0.0f)
			timeInPortal -= 0.05f;
		if (timeInPortal < 0.0f)
			timeInPortal = 0.0f;
	}
	if (timeUntilPortal > 0)
		timeUntilPortal--;

	bool wasJumping = movementInput != nullptr && movementInput->jump;
	const float sprintThreshold = 0.8f;
	bool wasMovingForward = movementInput != nullptr && movementInput->moveForward >= sprintThreshold;
	if (movementInput != nullptr)
		movementInput->updatePlayerMoveState(this);
	if (movementInput != nullptr && AdminHooks::onFor(AdminHooks::AutoWalk, this) &&
		(mc == nullptr || mc->currentScreen == nullptr))
		movementInput->moveForward = 1.0f;
	if (movementInput != nullptr && AdminHooks::onFor(AdminHooks::Miner, this) &&
		(mc == nullptr || mc->currentScreen == nullptr))
		AdminHooks::applyMinerMovement(this, movementInput);
#ifdef PS2_PLATFORM
	// While a screen is open the player must stand still. On PC that happens by
	// itself: movement comes from key events and opening a screen releases them
	// (setIngameNotInFocus -> resetPlayerKeyState). The PS2 analog stick is read
	// straight from the pad snapshot in MovementInputFromOptions, so it never saw
	// that release and kept walking the player around behind the inventory.
	// Clear it here, where the Minecraft pointer is in scope; this also covers the
	// D-Pad, whose synthesized key events still reach handleKeyPress.
	if (movementInput != nullptr && mc != nullptr && mc->currentScreen != nullptr)
	{
		movementInput->moveStrafe  = 0.0f;
		movementInput->moveForward = 0.0f;
		movementInput->jump        = false;
		movementInput->sneak       = false;
	}
#endif
	if (isUsingItem() && movementInput != nullptr && !AdminHooks::onFor(AdminHooks::NoSlowDown, this))
	{
		movementInput->moveStrafe *= 0.2f;
		movementInput->moveForward *= 0.2f;
		sprintToggleTimer = 0;
	}
	if (movementInput != nullptr && movementInput->sneak && ySize < 0.2f)
		ySize = 0.2f;
	pushOutOfBlocks(posX - (double)width * 0.35, boundingBox->minY + 0.5, posZ + (double)width * 0.35);
	pushOutOfBlocks(posX - (double)width * 0.35, boundingBox->minY + 0.5, posZ - (double)width * 0.35);
	pushOutOfBlocks(posX + (double)width * 0.35, boundingBox->minY + 0.5, posZ - (double)width * 0.35);
	pushOutOfBlocks(posX + (double)width * 0.35, boundingBox->minY + 0.5, posZ + (double)width * 0.35);

	const bool hasFoodForSprinting = (float)getFoodStats()->getFoodLevel() > 6.0f;
	if (movementInput != nullptr && onGround && !wasMovingForward && movementInput->moveForward >= sprintThreshold &&
		!isSprinting() && hasFoodForSprinting && !isUsingItem() && !isPotionActive(Potion::blindness))
	{
		if (sprintToggleTimer == 0)
			sprintToggleTimer = 7;
		else
		{
			setSprinting(true);
			sprintToggleTimer = 0;
		}
	}

	if (isSneaking())
		sprintToggleTimer = 0;
	if (movementInput != nullptr && isSprinting() &&
		(movementInput->moveForward < sprintThreshold || isCollidedHorizontally || !hasFoodForSprinting))
	{
		setSprinting(false);
	}

	if (movementInput != nullptr && capabilities.allowFlying && !wasJumping && movementInput->jump)
	{
		if (flyToggleTimer == 0)
			flyToggleTimer = 7;
		else
		{
			capabilities.isFlying = !capabilities.isFlying;
			func_50009_aI();
			flyToggleTimer = 0;
		}
	}

	if (movementInput != nullptr && capabilities.isFlying)
	{
		if (movementInput->sneak)
			motionY -= 0.15;
		if (movementInput->jump)
			motionY += 0.15;
		Minecraft *mc = Minecraft::getMinecraft();
		if (mc != nullptr && mc->gameSettings != nullptr)
		{
			if (mc->gameSettings->keyBindFlyUp != nullptr && mc->gameSettings->keyBindFlyUp->pressed)
				motionY += 0.15;
			if (mc->gameSettings->keyBindFlyDown != nullptr && mc->gameSettings->keyBindFlyDown->pressed)
				motionY -= 0.15;
		}
	}

	// Java 1.6.4 EntityPlayerSP.onLivingUpdate: on a horse, holding jump (A on
	// the pad) charges for 10 ticks to 0.9, then sinks back towards 0.8; letting
	// go jumps with the power reached. After a jump the bar is locked 10 ticks.
	if (isRidingHorse())
	{
		if (horseJumpPowerCounter < 0)
		{
			++horseJumpPowerCounter;
			if (horseJumpPowerCounter == 0)
				horseJumpPower = 0.0f;
		}
		const bool jumpHeld = movementInput != nullptr && movementInput->jump;
		if (wasJumping && !jumpHeld)
		{
			horseJumpPowerCounter = -10;
			func_110318_g();
		}
		else if (!wasJumping && jumpHeld)
		{
			horseJumpPowerCounter = 0;
			horseJumpPower = 0.0f;
		}
		else if (wasJumping)
		{
			++horseJumpPowerCounter;
			if (horseJumpPowerCounter < 10)
				horseJumpPower = static_cast<float>(horseJumpPowerCounter) * 0.1f;
			else
				horseJumpPower = 0.8f + 2.0f / static_cast<float>(horseJumpPowerCounter - 9) * 0.1f;
		}
	}
	else
	{
		horseJumpPower = 0.0f;
	}

	EntityPlayer::onLivingUpdate();
	if (onGround && capabilities.isFlying)
	{
		capabilities.isFlying = false;
		func_50009_aI();
	}
}

bool EntityPlayerSP::isRidingHorse() const
{
	return ridingEntity != nullptr && dynamic_cast<EntityHorse *>(ridingEntity) != nullptr;
}

void EntityPlayerSP::func_110318_g()
{
	// Java 1.6.4 sends (int)(getHorseJumpPower() * 100) to the server, which
	// calls EntityHorse.setJumpPower. In multiplayer protocol 61's Packet19 has
	// no aux data for it (network phase 9), so only single player jumps.
	if (worldObj == nullptr || worldObj->multiplayerWorld)
		return;
	if (EntityHorse *horse = dynamic_cast<EntityHorse *>(ridingEntity))
		horse->setJumpPower(static_cast<int>(horseJumpPower * 100.0f));
}

void EntityPlayerSP::setSprinting(bool value)
{
	EntityPlayer::setSprinting(value);
	sprintingTicksLeft = value ? 600 : 0;
}

float EntityPlayerSP::getFOVMultiplier()
{
	float multiplier = 1.0f;
	if (capabilities.isFlying)
		multiplier *= 1.1f;
	AttributeInstance *speedAttr = getEntityAttribute(SharedMonsterAttributes::movementSpeed);
	const float moveVal = speedAttr != nullptr ? static_cast<float>(speedAttr->getAttributeValue()) : landMovementFactor;
	multiplier *= (moveVal / speedOnGround + 1.0f) / 2.0f;
	if (isUsingItem() && getItemInUse() != nullptr && Item::bow != nullptr && getItemInUse()->itemID == Item::bow->shiftedIndex)
	{
		float use = (float)getItemInUseDuration() / 20.0f;
		if (use > 1.0f)
			use = 1.0f;
		else
			use *= use;
		multiplier *= 1.0f - use * 0.15f;
	}
	return multiplier;
}

void EntityPlayerSP::resetPlayerKeyState()
{
	if (movementInput != nullptr)
		movementInput->resetKeyState();
}

void EntityPlayerSP::handleKeyPress(int_t i, bool flag)
{
	if (movementInput != nullptr)
		movementInput->checkKeyForMovementInput(i, flag);
}

void EntityPlayerSP::writeEntityToNBT(NBTTagCompound *nbttagcompound)
{
	EntityPlayer::writeEntityToNBT(nbttagcompound);
	nbttagcompound->setInteger("Score", score);
	if (!biomesExplored.empty())
		nbttagcompound->setIntArray("BiomesExplored1710", biomesExplored);
}

// Java 1.7.10 EntityPlayerMP.func_147098_j (achievement exploreAllBiomes): once a second the biome
// under the player joins the explored set; all of BiomeGenBase.explorationBiomesList (every biome
// below id 128 but Hell, Sky, Frozen Ocean and Extreme Hills Edge) unlocks it. Java keeps the set
// in the stat file as names; the 1.5 stat file holds numbers only, so it lives in the player NBT.
void EntityPlayerSP::updateBiomesExplored()
{
	if (worldObj == nullptr || worldObj->multiplayerWorld || ticksExisted % 20 != 0 || mc == nullptr ||
	    mc->statFileWriter == nullptr || AchievementList::exploreAllBiomes == nullptr)
		return;
	if (mc->statFileWriter->hasAchievementUnlocked(AchievementList::exploreAllBiomes))
		return;
	BiomeGenBase *biome = worldObj->getBiomeGenForCoords(MathHelper::floor_double(posX), MathHelper::floor_double(posZ));
	if (biome == nullptr)
		return;
	if (std::find(biomesExplored.begin(), biomesExplored.end(), biome->biomeID) == biomesExplored.end())
		biomesExplored.push_back(biome->biomeID);
	if (!mc->statFileWriter->canUnlockAchievement(AchievementList::exploreAllBiomes))
		return;
	for (int_t id = 0; id < 128; ++id)
	{
		BiomeGenBase *b = BiomeGenBase::biomeList[id];
		if (b == nullptr || b == BiomeGenBase::hell || b == BiomeGenBase::sky || b == BiomeGenBase::frozenOcean ||
		    b == BiomeGenBase::extremeHillsEdge)
			continue;
		if (std::find(biomesExplored.begin(), biomesExplored.end(), id) == biomesExplored.end())
			return;
	}
	triggerAchievement(AchievementList::exploreAllBiomes);
}

void EntityPlayerSP::readEntityFromNBT(NBTTagCompound *nbttagcompound)
{
	EntityPlayer::readEntityFromNBT(nbttagcompound);
	score = nbttagcompound->getInteger("Score");
	biomesExplored = nbttagcompound->getIntArray("BiomesExplored1710");
}

void EntityPlayerSP::closeScreen()
{
#if PLATFORM_XBOX
	// Split screen: player 2's screen lives in its own context; closing it
	// from outside (a container it can no longer use) must not close P1's.
	if (this == mc->thePlayer2 && !mc->inPlayer2Context())
	{
		mc->enterPlayer2Context();
		EntityPlayer::closeScreen();
		mc->displayGuiScreen(nullptr);
		mc->leavePlayer2Context();
		return;
	}
	EntityPlayer::closeScreen();
#else
	EntityPlayer::closeScreen();
	if (mc != nullptr && mc->isSplitScreenActive())
	{
		if (this == mc->thePlayer2)
		{
			mc->closePlayerScreen(1);
			return;
		}
		else if (mc->isPlayerScreenActive(0))
		{
			mc->closePlayerScreen(0);
			return;
		}
	}
#endif
	mc->displayGuiScreen(nullptr);
}

void EntityPlayerSP::displayGUIHopper(TileEntityHopper *tileentityhopper)
{
	if (mc != nullptr && mc->isSplitScreenActive())
	{
		const int pIdx = (this == mc->thePlayer2) ? 1 : 0;
		mc->displayPlayerScreen(pIdx, new GuiHopper(inventory, static_cast<IInventory *>(tileentityhopper), this));
		return;
	}
	mc->displayGuiScreen(new GuiHopper(inventory, static_cast<IInventory *>(tileentityhopper), this));
}

void EntityPlayerSP::displayGUIHopperMinecart(EntityMinecartHopper *entityminecarthopper)
{
	if (mc != nullptr && mc->isSplitScreenActive())
	{
		const int pIdx = (this == mc->thePlayer2) ? 1 : 0;
		mc->displayPlayerScreen(pIdx, new GuiHopper(inventory, static_cast<IInventory *>(entityminecarthopper), this));
		return;
	}
	mc->displayGuiScreen(new GuiHopper(inventory, static_cast<IInventory *>(entityminecarthopper), this));
}

// Java 1.6.4 EntityPlayerSP.displayGUIHorse. The screen (Java or Legacy look)
// does not own the horse inventory: the horse keeps it (Java AnimalChest).
void EntityPlayerSP::displayGUIHorse(Entity *horse, IInventory *horseInventory)
{
	if (horse == nullptr || horseInventory == nullptr)
		return;
	if (mc != nullptr && mc->isSplitScreenActive())
	{
		const int pIdx = (this == mc->thePlayer2) ? 1 : 0;
		mc->displayPlayerScreen(pIdx, new GuiScreenHorseInventory(inventory, horseInventory, horse, this));
		return;
	}
	mc->displayGuiScreen(new GuiScreenHorseInventory(inventory, horseInventory, horse, this));
}

void EntityPlayerSP::displayGUIRepair(int_t x, int_t y, int_t z)
{
    if (mc != nullptr && mc->isSplitScreenActive()) { mc->displayPlayerScreen(this == mc->thePlayer2 ? 1 : 0, new GuiRepair(inventory, worldObj, x,y,z,this)); return; }
    mc->displayGuiScreen(new GuiRepair(inventory, worldObj, x,y,z,this));
}

void EntityPlayerSP::displayGUIBook(ItemStack *book)
{
    bool isUnsigned = book != nullptr && Item::writableBook != nullptr && book->itemID == Item::writableBook->shiftedIndex;
    if (mc != nullptr && mc->isSplitScreenActive())
    {
        mc->displayPlayerScreen(this == mc->thePlayer2 ? 1 : 0, new GuiScreenBook(this, book, isUnsigned));
        return;
    }
    mc->displayGuiScreen(new GuiScreenBook(this, book, isUnsigned));
}

void EntityPlayerSP::displayGUIBeacon(TileEntityBeacon *beacon)
{
    if (mc != nullptr && mc->isSplitScreenActive()) { mc->displayPlayerScreen(this == mc->thePlayer2 ? 1 : 0, new GuiBeacon(inventory, beacon, this)); return; }
    mc->displayGuiScreen(new GuiBeacon(inventory, beacon, this));
}

void EntityPlayerSP::displayGUICommandBlock(TileEntityCommandBlock *tile)
{
    if (mc != nullptr && mc->isSplitScreenActive())
    {
        mc->displayPlayerScreen(this == mc->thePlayer2 ? 1 : 0, new GuiCommandBlock(tile));
        return;
    }
    mc->displayGuiScreen(new GuiCommandBlock(tile));
}

void EntityPlayerSP::displayGUICommandBlockMinecart(EntityMinecartCommandBlock *cart)
{
    if (mc != nullptr && mc->isSplitScreenActive())
    {
        mc->displayPlayerScreen(this == mc->thePlayer2 ? 1 : 0, new GuiCommandBlock(cart));
        return;
    }
    mc->displayGuiScreen(new GuiCommandBlock(cart));
}

void EntityPlayerSP::displayGUIEditSign(TileEntitySign *tileentitysign)
{
	mc->displayGuiScreen(new GuiEditSign(tileentitysign));
}

void EntityPlayerSP::displayGUIChest(IInventory *iinventory)
{
	if (mc != nullptr && mc->isSplitScreenActive())
	{
		const int pIdx = (this == mc->thePlayer2) ? 1 : 0;
		mc->displayPlayerScreen(pIdx, new GuiChest(inventory, iinventory, this));
		return;
	}
	mc->displayGuiScreen(new GuiChest(inventory, iinventory, this));
}

void EntityPlayerSP::displayGUIMerchant(IMerchant *merchant, const std::string &title)
{
	if (!mc) return;
	GuiScreen *screen = nullptr;
	if (mc->gameSettings != nullptr && mc->gameSettings->legacyUI)
		screen = new LegacyTradingScreen(inventory, merchant, worldObj, title, this);
	else
		screen = new GuiMerchant(inventory, merchant, worldObj, title, this);
	if (mc->isSplitScreenActive())
	{
		const int pIdx = (this == mc->thePlayer2) ? 1 : 0;
		mc->displayPlayerScreen(pIdx, screen);
	}
	else
	{
		mc->displayGuiScreen(screen);
	}
}

void EntityPlayerSP::displayGUIMerchant(IMerchant *merchant, MerchantRecipeList *)
{
	displayGUIMerchant(merchant, "");
}

void EntityPlayerSP::displayWorkbenchGUI(int_t i, int_t j, int_t k)
{
		if (mc != nullptr && mc->gameSettings != nullptr && mc->gameSettings->xboxStyleCrafting)
	{
		if (mc->isSplitScreenActive())
		{
			const int pIdx = (this == mc->thePlayer2) ? 1 : 0;
#if PLATFORM_XBOX || PLATFORM_PS2
			mc->displayPlayerScreen(pIdx, new XboxCraftingScreen(this, worldObj, i, j, k));
			return;
		}
		mc->displayGuiScreen(new XboxCraftingScreen(this, worldObj, i, j, k));
#else
			mc->displayPlayerScreen(pIdx, new LegacyCraftingScreen(inventory, worldObj, i, j, k, false, this));
			return;
		}
		mc->displayGuiScreen(new LegacyCraftingScreen(inventory, worldObj, i, j, k, false, this));
#endif
		return;
	}
	if (mc != nullptr && mc->isSplitScreenActive())
	{
		const int pIdx = (this == mc->thePlayer2) ? 1 : 0;
		mc->displayPlayerScreen(pIdx, new GuiCrafting(inventory, worldObj, i, j, k, this));
		return;
	}
	mc->displayGuiScreen(new GuiCrafting(inventory, worldObj, i, j, k, this));
}

void EntityPlayerSP::displayGUIFurnace(TileEntityFurnace *tileentityfurnace)
{
	if (mc != nullptr && mc->isSplitScreenActive())
	{
		const int pIdx = (this == mc->thePlayer2) ? 1 : 0;
		mc->displayPlayerScreen(pIdx, new GuiFurnace(inventory, tileentityfurnace, this));
		return;
	}
	mc->displayGuiScreen(new GuiFurnace(inventory, tileentityfurnace, this));
}

void EntityPlayerSP::displayGUIDispenser(TileEntityDispenser *tileentitydispenser)
{
	if (mc != nullptr && mc->isSplitScreenActive())
	{
		const int pIdx = (this == mc->thePlayer2) ? 1 : 0;
		mc->displayPlayerScreen(pIdx, new GuiDispenser(inventory, tileentitydispenser, this));
		return;
	}
	mc->displayGuiScreen(new GuiDispenser(inventory, tileentitydispenser, this));
}

void EntityPlayerSP::displayGUIEnchantment(int_t i, int_t j, int_t k)
{
	if (mc != nullptr && mc->isSplitScreenActive())
	{
		const int pIdx = (this == mc->thePlayer2) ? 1 : 0;
		mc->displayPlayerScreen(pIdx, new GuiEnchantment(inventory, worldObj, i, j, k, this));
		return;
	}
	mc->displayGuiScreen(new GuiEnchantment(inventory, worldObj, i, j, k, this));
}

void EntityPlayerSP::displayGUIBrewingStand(TileEntityBrewingStand *tileentitybrewingstand)
{
	if (mc != nullptr && mc->isSplitScreenActive())
	{
		const int pIdx = (this == mc->thePlayer2) ? 1 : 0;
		mc->displayPlayerScreen(pIdx, new GuiBrewingStand(inventory, tileentitybrewingstand, this));
		return;
	}
	mc->displayGuiScreen(new GuiBrewingStand(inventory, tileentitybrewingstand, this));
}

void EntityPlayerSP::onCriticalHit(Entity *entity)
{
	if (entity != nullptr && mc != nullptr && mc->effectRenderer != nullptr)
		mc->effectRenderer->addEffect(new EntityCrit2FX(mc->theWorld, entity));
}

void EntityPlayerSP::onEnchantmentCritical(Entity *entity)
{
	if (entity != nullptr && mc != nullptr && mc->effectRenderer != nullptr)
		mc->effectRenderer->addEffect(new EntityCrit2FX(mc->theWorld, entity, "magicCrit"));
}

void EntityPlayerSP::onItemPickup(Entity *entity, int_t i)
{
	(void)i;
	if (mc != nullptr && mc->effectRenderer != nullptr && mc->theWorld != nullptr && entity != nullptr)
		mc->effectRenderer->addEffect(new EntityPickupFX(mc->theWorld, entity, this, -0.5f));
}

int_t EntityPlayerSP::getPlayerArmorValue()
{
	return inventory->getTotalArmorValue();
}

void EntityPlayerSP::sendChatMessage(const std::string &message)
{
	// Single player has no server to echo the line back: show it as the 1.5.2
	// integrated server does ("<name> message"). Commands are not ported yet.
	if (mc != nullptr && mc->ingameGUI != nullptr)
		mc->ingameGUI->addChatMessage("<" + static_cast<const std::string &>(username) + "> " + message);
}

// Java 1.5.2 EntityPlayer.updateRidden(): holding sneak gets you off any mount.
// The 1.2.5 base only dismounted by using the mount again, and the strider
// (buzon 178) mounts only when empty, so on it there was no way off. Reads the
// sneak button itself, not isSneaking(): the admin "Sneak" toggle forces that
// on and would throw you off the moment you mounted.
void EntityPlayerSP::updateRidden()
{
	if (!worldObj->multiplayerWorld && ridingEntity != nullptr && movementInput != nullptr
	    && movementInput->sneak && !sleeping)
	{
		mountEntity(nullptr);
		return;
	}
	EntityPlayer::updateRidden();
}

bool EntityPlayerSP::isSneaking()
{
	if (AdminHooks::onFor(AdminHooks::Sneak, this) && !sleeping)
		return true;
	return movementInput != nullptr && movementInput->sneak && !sleeping;
}

void EntityPlayerSP::setPlayerSPHealth(float hp)
{
	const float delta = getHealth() - hp;
	if (delta <= 0.0f)
	{
		EntityLivingBase::setHealth(hp);
		if (delta < 0.0f)
			heartsLife = heartsHalvesLife / 2;
	}
	else
	{
		field_9346_af = delta;
		prevHealth = getHealth();
		heartsLife = heartsHalvesLife;
		damageEntity(DamageSource::generic, delta);
		hurtTime = maxHurtTime = 10;
	}
}

void EntityPlayerSP::respawnPlayer()
{
	mc->respawn(false, 0, false);
}

void EntityPlayerSP::travelToTheEnd(int_t targetDimension)
{
	if (worldObj == nullptr || worldObj->multiplayerWorld)
		return;

	if (dimension == 1 && targetDimension == 1)
	{
		if (AchievementList::theEnd2 != nullptr)
			triggerAchievement(AchievementList::theEnd2);
		mc->displayGuiScreen(new GuiWinGame());
	}
	else
	{
		if (AchievementList::theEnd != nullptr)
			triggerAchievement(AchievementList::theEnd);
		mc->sndManager->playSoundFX("portal.travel", 1.0f, rand.nextFloat() * 0.4f + 0.8f);
		mc->usePortal(1);
	}
}

void EntityPlayerSP::handleItemUseFinish()
{
	EntityPlayer::handleItemUseFinish();
}

void EntityPlayerSP::addChatMessage(const std::string &s)
{
	mc->ingameGUI->addChatMessageTranslate(s);
}


void EntityPlayerSP::addStat(StatBase *statbase, int_t i)
{
	if (statbase == nullptr)
		return;
	// Java 1.7.10 EntityPlayerMP.addStat:703: every objective whose criteria is this stat gets +1
	// (one per call, whatever the amount). Only in single player, where this world is the server.
	if (ScoreObjectiveCriteria::statCriteriaCount > 0 && worldObj != nullptr && !worldObj->multiplayerWorld &&
		worldObj->getScoreboard() != nullptr)
	{
		if (ScoreObjectiveCriteria *criteria = ScoreObjectiveCriteria::findExisting(statbase->criteriaName()))
		{
			Scoreboard *scoreboard = worldObj->getScoreboard();
			for (ScoreObjective *objective : scoreboard->getObjectivesByCriteria(criteria))
				scoreboard->getValueFromObjective(username, objective)->incrementScore();
		}
	}
	if (statbase->isAchievement())
	{
		Achievement *achievement = static_cast<Achievement *>(statbase);
		if (achievement->parentAchievement == nullptr || mc->statFileWriter->hasAchievementUnlocked(achievement->parentAchievement))
		{
			// A Java 1.7.10 server gives them itself (handleStatistics17): one notice, not two.
			if (!mc->statFileWriter->hasAchievementUnlocked(achievement) && mc->getJava17Connection() == nullptr)
				mc->guiAchievement->queueTakenAchievement(achievement);
			mc->statFileWriter->readStat(statbase, i);
		}
	}
	else
	{
		mc->statFileWriter->readStat(statbase, i);
	}
}

bool EntityPlayerSP::isClientWorld() const
{
	return true;
}

bool EntityPlayerSP::isBlockTranslucent(int_t i, int_t j, int_t k)
{
	return worldObj->isBlockNormalCube(i, j, k);
}

bool EntityPlayerSP::pushOutOfBlocks(double d, double d1, double d2)
{
	if (noClip) // admin mode Freecam flies through blocks
		return false;
	int_t i = MathHelper::floor_double(d);
	int_t j = MathHelper::floor_double(d1);
	int_t k = MathHelper::floor_double(d2);
	double d3 = d - (double)i;
	double d4 = d2 - (double)k;
	if (isBlockTranslucent(i, j, k) || isBlockTranslucent(i, j + 1, k))
	{
		bool flag = !isBlockTranslucent(i - 1, j, k) && !isBlockTranslucent(i - 1, j + 1, k);
		bool flag1 = !isBlockTranslucent(i + 1, j, k) && !isBlockTranslucent(i + 1, j + 1, k);
		bool flag2 = !isBlockTranslucent(i, j, k - 1) && !isBlockTranslucent(i, j + 1, k - 1);
		bool flag3 = !isBlockTranslucent(i, j, k + 1) && !isBlockTranslucent(i, j + 1, k + 1);
		byte_t byte0 = -1;
		double d5 = 9999.0;
		if (flag && d3 < d5) { d5 = d3; byte0 = 0; }
		if (flag1 && 1.0 - d3 < d5) { d5 = 1.0 - d3; byte0 = 1; }
		if (flag2 && d4 < d5) { d5 = d4; byte0 = 4; }
		if (flag3 && 1.0 - d4 < d5) { byte0 = 5; }
		float f = 0.1f;
		if (byte0 == 0) motionX = -f;
		if (byte0 == 1) motionX = f;
		if (byte0 == 4) motionZ = -f;
		if (byte0 == 5) motionZ = f;
	}
	return false;
}

void EntityPlayerSP::setXPStats(float progress, int_t total, int_t level)
{
	experience = progress;
	experienceTotal = total;
	experienceLevel = level;
}
