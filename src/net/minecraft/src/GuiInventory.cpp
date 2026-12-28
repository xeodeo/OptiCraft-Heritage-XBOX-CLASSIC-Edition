#include "GuiInventory.h"
#include "Container.h"
#include "Slot.h"
#include "EntityPlayer.h"
#include "EntityPlayerSP.h"
#include "AchievementList.h"
#include "FontRenderer.h"
#include "RenderEngine.h"
#include "RenderHelper.h"
#include "RenderManager.h"
#include "GuiAchievements.h"
#include "GuiStats.h"
#include "GuiButton.h"
#include "StatCollector.h"
#include "PotionEffect.h"
#include "Potion.h"
#include "PlayerController.h"
#include "GuiContainerCreative.h"
#include "Minecraft.h"
#include "GameSettings.h"
#include "KeyBinding.h"
#include "net/minecraft/src/legacy/LegacyCraftingScreen.h"
#include "pc/lwjgl/Keyboard.h"
#include "platform/RenderAPI.h"
#include "NewFeatures.h"
#include "NewFeature1165Items.h"
#include <algorithm>
#include <cmath>


namespace
{
// LCE survival inventory geometry (reference: lce-wiiu-reborn UIScene_InventoryMenu
// + FJ_InventoryMenu::SetClassicCrafting(false) and TU19 xuiscene_inventory.xui).
// Armor (18) + gap (6) + player box (54) = 78 px centred in the 176 px panel;
// offhand (18) sits 6 px to the right of the player at boots height, above col 7.
constexpr int_t LEGACY_PANEL_W = 176;
constexpr int_t LEGACY_PANEL_H = 174;
constexpr int_t LEGACY_ARMOR_X = 49;
constexpr int_t LEGACY_UPPER_Y = 10;
constexpr int_t LEGACY_PLAYER_BOX_X = 73;
constexpr int_t LEGACY_PLAYER_BOX_W = 54;
constexpr int_t LEGACY_PLAYER_BOX_H = 72;
constexpr int_t LEGACY_OFFHAND_X = 133;
constexpr int_t LEGACY_OFFHAND_Y = LEGACY_UPPER_Y + 3 * 18; // aligned with boots
constexpr int_t LEGACY_INV_X = 7;
constexpr int_t LEGACY_INV_Y = 92;
constexpr int_t LEGACY_HOTBAR_Y = 150;
constexpr int_t LEGACY_OFFHAND_COL = 7; // inventory column directly under LEGACY_OFFHAND_X
constexpr int_t HIDDEN_SLOT_POS = -2000;
constexpr int_t INV_POTION_TEX_V = 166; // v offset of potion card/icons in /gui/inventory.png
}

GuiInventory::GuiInventory(EntityPlayer *player)
	: GuiContainer(player->inventorySlots, false, player)
	, inventoryPlayer(player)
	, legacyLayout(false)
	, xSize_lo(0.0f)
	, ySize_lo(0.0f)
{
	field_948_f = true;
	player->addStat(AchievementList::openInventory, 1);
}

bool GuiInventory::isLegacyUi() const
{
	return mc != nullptr && mc->gameSettings != nullptr && mc->gameSettings->legacyUI;
}

bool GuiInventory::hasOffhandSlot() const
{
	return inventorySlots != nullptr && inventorySlots->slots.size() > 45;
}

void GuiInventory::applySlotLayout()
{
	if (inventorySlots == nullptr)
		return;

	const size_t count = inventorySlots->slots.size();
	if (savedSlotPositions.empty())
	{
		savedSlotPositions.reserve(count);
		for (size_t i = 0; i < count; ++i)
		{
			Slot *slot = inventorySlots->slots[i];
			savedSlotPositions.push_back({ slot != nullptr ? slot->xDisplayPosition : 0,
			                               slot != nullptr ? slot->yDisplayPosition : 0 });
		}
	}

	if (legacyLayout)
	{
		// LCE survival without classic crafting: hide crafting slots 0..4 off-screen
		// without changing container slot indices (keeps shift-click & multiplayer intact).
		for (size_t i = 0; i < count; ++i)
		{
			Slot *slot = inventorySlots->slots[i];
			if (slot == nullptr)
				continue;
			if (i < 5)
			{
				slot->xDisplayPosition = HIDDEN_SLOT_POS;
				slot->yDisplayPosition = HIDDEN_SLOT_POS;
			}
			else if (i < 9)
			{
				slot->xDisplayPosition = LEGACY_ARMOR_X + 1;
				slot->yDisplayPosition = LEGACY_UPPER_Y + 1 + static_cast<int_t>(i - 5) * 18;
			}
			else if (i < 36)
			{
				const int_t invIdx = static_cast<int_t>(i - 9);
				slot->xDisplayPosition = LEGACY_INV_X + 1 + (invIdx % 9) * 18;
				slot->yDisplayPosition = LEGACY_INV_Y + 1 + (invIdx / 9) * 18;
			}
			else if (i < 45)
			{
				slot->xDisplayPosition = LEGACY_INV_X + 1 + static_cast<int_t>(i - 36) * 18;
				slot->yDisplayPosition = LEGACY_HOTBAR_Y + 1;
			}
			else if (i == 45)
			{
				slot->xDisplayPosition = LEGACY_OFFHAND_X + 1;
				slot->yDisplayPosition = LEGACY_OFFHAND_Y + 1;
			}
		}
	}
	else
	{
		// Java layout: restore base 1.5.2 coordinates first, then shift the 2x2
		// crafting grid by (+10, -8) when the 1.16.5 offhand slot is present so
		// it matches Mojang 1.16.5 InventoryMenu (result 154,28; grid 98,18; offhand 77,62).
		const size_t restoreCount = std::min(count, savedSlotPositions.size());
		for (size_t i = 0; i < restoreCount; ++i)
		{
			Slot *slot = inventorySlots->slots[i];
			if (slot != nullptr)
			{
				slot->xDisplayPosition = savedSlotPositions[i].x;
				slot->yDisplayPosition = savedSlotPositions[i].y;
			}
		}
		if (hasOffhandSlot() && count > 45)
		{
			if (inventorySlots->slots[0] != nullptr)
			{
				inventorySlots->slots[0]->xDisplayPosition = 154;
				inventorySlots->slots[0]->yDisplayPosition = 28;
			}
			for (int_t r = 0; r < 2; ++r)
			{
				for (int_t c = 0; c < 2; ++c)
				{
					Slot *s = inventorySlots->slots[1 + c + r * 2];
					if (s != nullptr)
					{
						s->xDisplayPosition = 98 + c * 18;
						s->yDisplayPosition = 18 + r * 18;
					}
				}
			}
			if (inventorySlots->slots[45] != nullptr)
			{
				inventorySlots->slots[45]->xDisplayPosition = 77;
				inventorySlots->slots[45]->yDisplayPosition = 62;
			}
		}
	}
}

void GuiInventory::restoreSlotPositions()
{
	if (inventorySlots != nullptr && !savedSlotPositions.empty())
	{
		const size_t restoreCount = std::min(inventorySlots->slots.size(), savedSlotPositions.size());
		for (size_t i = 0; i < restoreCount; ++i)
		{
			Slot *slot = inventorySlots->slots[i];
			if (slot != nullptr)
			{
				slot->xDisplayPosition = savedSlotPositions[i].x;
				slot->yDisplayPosition = savedSlotPositions[i].y;
			}
		}
	}
	savedSlotPositions.clear();
}

void GuiInventory::initGui()
{
	for (GuiButton *button : controlList)
		delete button;
	controlList.clear();
	EntityPlayer *p = inventoryPlayer ? inventoryPlayer : (mc ? mc->thePlayer : nullptr);
	if (mc->playerController->isInCreativeMode())
	{
		if (mc != nullptr && mc->isSplitScreenActive())
			mc->displayPlayerScreen(getOwnerPlayerIndex(), new GuiContainerCreative(p ? p : mc->thePlayer));
		else
			mc->displayGuiScreen(new GuiContainerCreative(p ? p : mc->thePlayer));
		return;
	}

	legacyLayout = isLegacyUi();
	xSize = LEGACY_PANEL_W;
	ySize = legacyLayout ? LEGACY_PANEL_H : 166;

	GuiContainer::initGui();
	if (p != nullptr && !p->getActivePotionEffects().empty())
		guiLeft = 160 + (width - xSize - 200) / 2;

	applySlotLayout();
}

void GuiInventory::onGuiClosed()
{
	// ContainerPlayer is shared with the player and GuiContainerCreative: always
	// put its original slot coordinates back before closing.
	restoreSlotPositions();
	GuiContainer::onGuiClosed();
}

Slot *GuiInventory::getControllerNavigationTarget(Slot *selected, int_t dirX, int_t dirY)
{
	if (!legacyLayout || selected == nullptr || inventorySlots == nullptr || inventorySlots->slots.size() < 45)
		return nullptr;

	const bool offhand = hasOffhandSlot();
	const int_t idx = selected->slotNumber;
	const std::vector<Slot *> &slots = inventorySlots->slots;

	// LCE Wii U navigation (UIScene_InventoryMenu::GetSectionAndSlotInDirection,
	// m_classicCrafting = false): crafting slots 0..4 are unreachable; armor <-> shield
	// horizontally; inventory cols 0..4 -> armor, cols 5..8 -> shield.
	if (idx < 5)
		return slots[9];

	if (idx >= 5 && idx < 9)
	{
		const int_t armorRow = idx - 5;
		if (dirY < 0)
			return armorRow > 0 ? slots[idx - 1] : slots[36 + 2];
		if (dirY > 0)
			return armorRow < 3 ? slots[idx + 1] : slots[9 + 2];
		if (dirX != 0)
			return offhand ? slots[45] : selected;
	}
	else if (offhand && idx == 45)
	{
		if (dirX != 0)
			return slots[8]; // boots (armor row 3)
		if (dirY > 0)
			return slots[9 + LEGACY_OFFHAND_COL];
		if (dirY < 0)
			return slots[36 + LEGACY_OFFHAND_COL];
	}
	else if (idx >= 9 && idx < 18 && dirY < 0)
	{
		const int_t col = idx - 9;
		return (offhand && col >= 5) ? slots[45] : slots[8];
	}
	else if (idx >= 36 && idx < 45 && dirY > 0)
	{
		const int_t col = idx - 36;
		return (offhand && col >= 5) ? slots[45] : slots[5];
	}

	return nullptr;
}

void GuiInventory::updateScreen()
{
	if (mc != nullptr && mc->playerController != nullptr && mc->playerController->isInCreativeMode())
	{
		EntityPlayer *p = inventoryPlayer ? inventoryPlayer : (mc ? mc->thePlayer : nullptr);
		if (mc->isSplitScreenActive())
			mc->displayPlayerScreen(getOwnerPlayerIndex(), new GuiContainerCreative(p ? p : mc->thePlayer));
		else
			mc->displayGuiScreen(new GuiContainerCreative(p ? p : mc->thePlayer));
	}
}

void GuiInventory::drawGuiContainerForegroundLayer()
{
	if (!legacyLayout)
	{
		if (hasOffhandSlot())
			fontRenderer->drawString(StatCollector::translateToLocal("container.crafting"), 97, 8, 0x404040);
		else
			fontRenderer->drawString(StatCollector::translateToLocal("container.crafting"), 86, 16, 0x404040);
	}
}

void GuiInventory::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
	GuiContainer::drawScreen(mouseX, mouseY, partialTick);
	xSize_lo = (float_t)mouseX;
	ySize_lo = (float_t)mouseY;
}

void GuiInventory::drawLegacySunkenBox(int_t x, int_t y, int_t w, int_t h, int_t fillColor)
{
	constexpr int_t C_SLOT_DARK = static_cast<int_t>(0xff373737u);
	constexpr int_t C_SLOT = static_cast<int_t>(0xff8b8b8bu);
	constexpr int_t C_WHITE = static_cast<int_t>(0xffffffffu);
	drawRect(x,         y,         x + w - 1, y + 1,     C_SLOT_DARK);
	drawRect(x,         y,         x + 1,     y + h - 1, C_SLOT_DARK);
	drawRect(x + 1,     y + h - 1, x + w,     y + h,     C_WHITE);
	drawRect(x + w - 1, y + 1,     x + w,     y + h,     C_WHITE);
	drawRect(x + w - 1, y,         x + w,     y + 1,     C_SLOT);
	drawRect(x,         y + h - 1, x + 1,     y + h,     C_SLOT);
	drawRect(x + 1,     y + 1,     x + w - 1, y + h - 1, fillColor);
}

void GuiInventory::drawLegacyBackground(int_t guiX, int_t guiY)
{
	// Panel colours match XboxCraftingScreen and LCE TU19 / Wii U inventory art.
	constexpr int_t C_BLACK = static_cast<int_t>(0xff000000u);
	constexpr int_t C_WHITE = static_cast<int_t>(0xffffffffu);
	constexpr int_t C_BODY = static_cast<int_t>(0xffc6c6c6u);
	constexpr int_t C_SHADOW = static_cast<int_t>(0xff555555u);
	constexpr int_t C_SLOT = static_cast<int_t>(0xff8b8b8bu);

	const int_t x = guiX;
	const int_t y = guiY;
	const int_t w = xSize;
	const int_t h = ySize;

	// Outer 1 px black outline with 2 px rounded corners.
	drawRect(x + 2, y,     x + w - 2, y + h,     C_BLACK);
	drawRect(x + 1, y + 1, x + w - 1, y + h - 1, C_BLACK);
	drawRect(x,     y + 2, x + w,     y + h - 2, C_BLACK);
	// 2 px white top-left highlight.
	drawRect(x + 2, y + 1, x + w - 2, y + 3,     C_WHITE);
	drawRect(x + 1, y + 2, x + 3,     y + h - 2, C_WHITE);
	// 2 px dark bottom-right shadow.
	drawRect(x + 2,     y + h - 3, x + w - 2, y + h - 1, C_SHADOW);
	drawRect(x + w - 3, y + 2,     x + w - 1, y + h - 2, C_SHADOW);
	// Body fill plus crisp inner corners (white TL, shadow BR, neutral TR/BL).
	drawRect(x + 3,     y + 3,     x + w - 3, y + h - 3, C_BODY);
	drawRect(x + 3,     y + 3,     x + 4,     y + 4,     C_WHITE);
	drawRect(x + w - 4, y + h - 4, x + w - 3, y + h - 3, C_SHADOW);
	drawRect(x + w - 3, y + 2,     x + w - 2, y + 3,     C_BODY);
	drawRect(x + 2,     y + h - 3, x + 3,     y + h - 2, C_BODY);

	// Armor column (1x4), player preview box (54x72), optional offhand slot (1x1).
	for (int_t j = 0; j < 4; ++j)
		drawLegacySunkenBox(guiX + LEGACY_ARMOR_X, guiY + LEGACY_UPPER_Y + j * 18, 18, 18, C_SLOT);
	drawLegacySunkenBox(guiX + LEGACY_PLAYER_BOX_X, guiY + LEGACY_UPPER_Y, LEGACY_PLAYER_BOX_W, LEGACY_PLAYER_BOX_H, C_BLACK);
	if (hasOffhandSlot())
		drawLegacySunkenBox(guiX + LEGACY_OFFHAND_X, guiY + LEGACY_OFFHAND_Y, 18, 18, C_SLOT);

	// Main inventory (3x9) and hotbar (1x9).
	for (int_t r = 0; r < 3; ++r)
	{
		for (int_t c = 0; c < 9; ++c)
			drawLegacySunkenBox(guiX + LEGACY_INV_X + c * 18, guiY + LEGACY_INV_Y + r * 18, 18, 18, C_SLOT);
	}
	for (int_t c = 0; c < 9; ++c)
		drawLegacySunkenBox(guiX + LEGACY_INV_X + c * 18, guiY + LEGACY_HOTBAR_Y, 18, 18, C_SLOT);

	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void GuiInventory::drawGuiContainerBackgroundLayer(float_t partialTick)
{
	(void)partialTick;
	int_t guiX = guiLeft;
	int_t guiY = guiTop;
	if (legacyLayout)
	{
		drawLegacyBackground(guiX, guiY);
	}
	else
	{
		int_t tex = mc->renderEngine->getTexture("/gui/inventory.png");
		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		mc->renderEngine->bindTexture(tex);
		drawTexturedModalRect(guiX, guiY, 0, 0, xSize, ySize);
		if (hasOffhandSlot())
		{
			// 1.5.2 inventory.png has a wider player box (26..77) and the 2x2 grid at (87,25),
			// which collided with the 1.16.5 offhand slot at (76,61). Repaint the upper-right
			// area from the same texture to match Mojang 1.16.5 inventory.png pixel-for-pixel:
			// right player-box bevel at x=75, crafting block at (97,17), offhand at (76,61).
			drawRect(guiX + 75, guiY + 7, guiX + 171, guiY + 79, static_cast<int_t>(0xffc6c6c6u));
			drawRect(guiX + 75, guiY + 7, guiX + 76,  guiY + 8,  static_cast<int_t>(0xff8b8b8bu));
			drawRect(guiX + 75, guiY + 8, guiX + 76,  guiY + 79, static_cast<int_t>(0xffffffffu));
			renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
			mc->renderEngine->bindTexture(tex);
			drawTexturedModalRect(guiX + 97, guiY + 17, 87, 25, 74, 36);
			drawTexturedModalRect(guiX + 76, guiY + 61, 7, 83, 18, 18);
		}
	}
	displayDebuffEffects();

	const int_t playerOriginX = guiX + (legacyLayout ? 100 : 51);
	const int_t playerOriginY = guiY + (legacyLayout ? 78 : 75);

	renderEnable(RenderCapability::RescaleNormal);
	renderEnable(RenderCapability::ColorMaterial);
	// The 3D player preview needs depth testing to sort its own limbs. The 2D GUI
	// pass reaches here with GL_DEPTH_TEST disabled (drawDefaultBackground leaves it
	// off), so without this the model draws in submission order -- back limbs paint
	// over the front (the "broken z-buffer" look). Clear the depth in this region
	// and enable the test for the model; the slot/item pass below wants it on too,
	// and GuiContainer disables it again before the 2D foreground text.
	renderClear(RenderClearMask::Depth);
	renderEnable(RenderCapability::DepthTest);
	renderPushMatrix();
	renderTranslate((float_t)playerOriginX, (float_t)playerOriginY, 50.0f);
	float_t scale = 30.0f;
	renderScale(-scale, scale, scale);
	renderRotate(180.0f, 0.0f, 0.0f, 1.0f);

	EntityPlayer *renderPlayer = inventoryPlayer ? inventoryPlayer : mc->thePlayer;
	if (renderPlayer == nullptr)
	{
		renderPopMatrix();
		RenderHelper::disableStandardItemLighting();
		renderDisable(RenderCapability::RescaleNormal);
		return;
	}

	float_t savedYawOffset = renderPlayer->renderYawOffset;
	float_t savedYaw       = renderPlayer->rotationYaw;
	float_t savedPitch     = renderPlayer->rotationPitch;
	float_t f5 = (float_t)playerOriginX - xSize_lo;
	float_t f6 = (float_t)(playerOriginY - 50) - ySize_lo;

	renderRotate(135.0f, 0.0f, 1.0f, 0.0f);
	RenderHelper::enableStandardItemLighting();
	renderRotate(-135.0f, 0.0f, 1.0f, 0.0f);
	renderRotate(-(float_t)std::atan(f6 / 40.0f) * 20.0f, 1.0f, 0.0f, 0.0f);

	renderPlayer->renderYawOffset = (float_t)std::atan(f5 / 40.0f) * 20.0f;
	renderPlayer->rotationYaw     = (float_t)std::atan(f5 / 40.0f) * 40.0f;
	renderPlayer->rotationPitch   = -(float_t)std::atan(f6 / 40.0f) * 20.0f;
	renderPlayer->rotationYawHead = renderPlayer->rotationYaw;
	renderPlayer->entityBrightness = 1.0f;

	renderTranslate(0.0f, renderPlayer->yOffset, 0.0f);
	RenderManager::instance->playerViewY = 180.0f;
	RenderManager::instance->renderEntityWithPosYaw(renderPlayer, 0.0, 0.0, 0.0, 0.0f, 1.0f);

	renderPlayer->entityBrightness = 0.0f;
	renderPlayer->renderYawOffset  = savedYawOffset;
	renderPlayer->rotationYaw      = savedYaw;
	renderPlayer->rotationPitch    = savedPitch;

	renderPopMatrix();
	RenderHelper::disableStandardItemLighting();
	renderDisable(RenderCapability::RescaleNormal);
}

void GuiInventory::displayDebuffEffects()
{
	EntityPlayer *effPlayer = inventoryPlayer ? inventoryPlayer : mc->thePlayer;
	if (effPlayer == nullptr)
		return;
	std::vector<PotionEffect *> effects = effPlayer->getActivePotionEffects();
	if (effects.empty())
		return;

	Potion::initPotions();
	int_t x = guiLeft - 124;
	int_t y = guiTop;
	int_t texture = mc->renderEngine->getTexture("/gui/inventory.png");
	int_t spacing = 33;
	if (effects.size() > 5)
		spacing = 132 / ((int_t)effects.size() - 1);

	for (PotionEffect *effect : effects)
	{
		if (effect == nullptr)
			continue;
		Potion *potion = Potion::getPotion(effect->getPotionID());
		if (potion == nullptr)
			continue;

		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		mc->renderEngine->bindTexture(texture);
		drawTexturedModalRect(x, y, 0, INV_POTION_TEX_V, 140, 32);
		if (potion->hasStatusIcon())
		{
			int_t icon = potion->getStatusIconIndex();
			drawTexturedModalRect(x + 6, y + 7, (icon % 8) * 18, INV_POTION_TEX_V + 32 + (icon / 8) * 18, 18, 18);
		}
		else if (potion == Mojang1165Effects::glowing && NewFeatures::itemTextureId() > 0)
		{
			// Mojang 1.16.5 mob_effect/glowing.png, kept in the NewFeatures item atlas.
			mc->renderEngine->bindTexture(NewFeatures::itemTextureId());
			drawTexturedModalRect(x + 6, y + 7, Mojang1165Effects::GLOWING_ICON_X, Mojang1165Effects::GLOWING_ICON_Y, 18, 18);
		}

		std::string name = StatCollector::translateToLocal(potion->getName());
		if (effect->getAmplifier() == 1)
			name += " II";
		else if (effect->getAmplifier() == 2)
			name += " III";
		else if (effect->getAmplifier() == 3)
			name += " IV";

		fontRenderer->drawStringWithShadow(name, x + 28, y + 6, 0xffffff);
		fontRenderer->drawStringWithShadow(Potion::getDurationString(*effect), x + 28, y + 16, 0x7f7f7f);
		y += spacing;
	}
}

void GuiInventory::actionPerformed(GuiButton *button)
{
	if (button->id == 0)
	{
		mc->displayGuiScreen(new GuiAchievements(mc->getShownStatistics()));
	}
	if (button->id == 1)
	{
		mc->displayGuiScreen(new GuiStats(this, mc->getShownStatistics()));
	}
}

void GuiInventory::keyTyped(char_t c, int_t key)
{
	if (mc != nullptr && mc->gameSettings != nullptr && mc->gameSettings->legacyUI && mc->gameSettings->legacyCrafting && !(PLATFORM_XBOX || PLATFORM_PS2))
	{
		const bool isCraftingKey = (mc->gameSettings->keyBindCrafting != nullptr && key == mc->gameSettings->keyBindCrafting->keyCode) ||
			key == lwjgl::Keyboard::KEY_C;
		if (isCraftingKey)
		{
			EntityPlayer *p = inventoryPlayer ? inventoryPlayer : mc->thePlayer;
			if (p != nullptr)
			{
				if (mc->isSplitScreenActive())
					mc->displayPlayerScreen(getOwnerPlayerIndex(), new LegacyCraftingScreen(p->inventory, p->worldObj, 0, 0, 0, true, p));
				else
					mc->displayGuiScreen(new LegacyCraftingScreen(p->inventory, p->worldObj, 0, 0, 0, true, p));
				return;
			}
		}
	}
	GuiContainer::keyTyped(c, key);
}
