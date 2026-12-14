#include "GuiHopper.h"
#include "ContainerHopper.h"
#include "InventoryPlayer.h"
#include "IInventory.h"
#include "FontRenderer.h"
#include "RenderEngine.h"
#include "Minecraft.h"
#include "StatCollector.h"
#include "platform/RenderAPI.h"

GuiHopper::GuiHopper(InventoryPlayer *player, IInventory *hopperInv, EntityPlayer *entityPlayer)
	: GuiContainer(new ContainerHopper(player, hopperInv), true, (entityPlayer != nullptr) ? entityPlayer : (player != nullptr ? player->player : nullptr)),
	  playerInventory(player),
	  hopperInventory(hopperInv)
{
	ySize = 133;
}

void GuiHopper::drawGuiContainerForegroundLayer()
{
	// Java 1.5.2 GuiHopper.java:21 - do not localize Anvil custom names.
	if (hopperInventory != nullptr)
	{
		std::string hopperTitle = hopperInventory->isInvNameLocalized()
			? hopperInventory->getInvName()
			: StatCollector::translateToLocal(hopperInventory->getInvName());
		fontRenderer->drawString(hopperTitle, 8, 6, 0x404040);
	}
	if (playerInventory != nullptr)
	{
		std::string playerTitle = playerInventory->isInvNameLocalized()
			? playerInventory->getInvName()
			: StatCollector::translateToLocal(playerInventory->getInvName());
		fontRenderer->drawString(playerTitle, 8, (ySize - 96) + 2, 0x404040);
	}
}

void GuiHopper::drawGuiContainerBackgroundLayer(float_t partialTick)
{
	(void)partialTick;
	int_t tex = mc->renderEngine->getTexture("/gui/hopper.png");
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	mc->renderEngine->bindTexture(tex);
	int_t guiX = (width - xSize) / 2;
	int_t guiY = (height - ySize) / 2;
	drawTexturedModalRect(guiX, guiY, 0, 0, xSize, ySize);
}
