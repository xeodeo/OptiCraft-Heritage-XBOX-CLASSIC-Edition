#include "GuiFurnace.h"
#include "ContainerFurnace.h"
#include "TileEntityFurnace.h"
#include "InventoryPlayer.h"
#include "FontRenderer.h"
#include "RenderEngine.h"
#include "Minecraft.h"
#include "StatCollector.h"
#include "platform/RenderAPI.h"

GuiFurnace::GuiFurnace(InventoryPlayer *player, TileEntityFurnace *furnace, EntityPlayer *entityPlayer)
	: GuiContainer(new ContainerFurnace(player, furnace), true, (entityPlayer != nullptr) ? entityPlayer : (player != nullptr ? player->player : nullptr))
	, furnaceInventory(furnace)
{
}

void GuiFurnace::drawGuiContainerForegroundLayer()
{
	// Java 1.5.2 GuiFurnace.java:17 - respect custom Anvil name and center title.
	std::string title = (furnaceInventory != nullptr && furnaceInventory->isInvNameLocalized())
		? furnaceInventory->getInvName()
		: StatCollector::translateToLocal(furnaceInventory != nullptr ? furnaceInventory->getInvName() : "container.furnace");
	fontRenderer->drawString(title, xSize / 2 - fontRenderer->getStringWidth(title) / 2, 6, 0x404040);
	fontRenderer->drawString(StatCollector::translateToLocal("container.inventory"),  8, (ySize - 96) + 2, 0x404040);
}

void GuiFurnace::drawGuiContainerBackgroundLayer(float_t partialTick)
{
	int_t tex = mc->renderEngine->getTexture("/gui/furnace.png");
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	mc->renderEngine->bindTexture(tex);
	int_t guiX = (width  - xSize) / 2;
	int_t guiY = (height - ySize) / 2;
	drawTexturedModalRect(guiX, guiY, 0, 0, xSize, ySize);

	if (furnaceInventory->isBurning())
	{
		int_t fireH = furnaceInventory->getBurnTimeRemainingScaled(12);
		drawTexturedModalRect(guiX + 56, (guiY + 36 + 12) - fireH, 176, 12 - fireH, 14, fireH + 2);
	}
	int_t cookW = furnaceInventory->getCookProgressScaled(24);
	drawTexturedModalRect(guiX + 79, guiY + 34, 176, 14, cookW + 1, 16);
}
