#include "net/minecraft/src/UiStrings.h"
#include "GuiAchievements.h"
#include "java/Math.h"
#include "java/Arithmetic.h"
#include "AchievementList.h"
#include "Achievement.h"
#include "NetClientHandler.h"
#include "StatFileWriter.h"
#include "StatCollector.h"
#include "GuiSmallButton.h"
#include "GuiButton.h"
#include "FontRenderer.h"
#include "RenderEngine.h"
#include "RenderItem.h"
#include "RenderHelper.h"
#include "MathHelper.h"
#include "Block.h"
#include "Minecraft.h"
#include "platform/RenderAPI.h"
#include "KeyBinding.h"
#include "pc/lwjgl/Mouse.h"
#include "platform/PlatformConfig.h"
#if PLATFORM_XBOX || PLATFORM_PS2
#include "platform/Input.h"
#endif
#include "java/System.h"
#include "java/Random.h"
#include <cmath>
#include <cstdint>
#include "EntityPlayerSP.h"

// Computed on use: achievements set these bounds after static initialisation.
int_t GuiAchievements::minScrollX() { return AchievementList::minDisplayColumn * 24 - 112; }
int_t GuiAchievements::minScrollY() { return AchievementList::minDisplayRow    * 24 - 112; }
int_t GuiAchievements::maxScrollX() { return AchievementList::maxDisplayColumn * 24 - 77; }
int_t GuiAchievements::maxScrollY() { return AchievementList::maxDisplayRow    * 24 - 77; }

GuiAchievements::GuiAchievements(StatFileWriter *statfilewriter)
	: bgWidth(256)
	, bgHeight(202)
	, lastMouseX(0)
	, lastMouseY(0)
	, lastScrollX(0.0f)
	, lastScrollY(0.0f)
	, scrollX(0.0f)
	, scrollY(0.0f)
	, targetScrollX(0.0f)
	, targetScrollY(0.0f)
	, mouseState(0)
	, statFileWriter(statfilewriter)
{
	int_t c  = 141;  // '\215'
	int_t c1 = 141;
	targetScrollX = scrollX = lastScrollX = static_cast<float_t>(AchievementList::openInventory->displayColumn * 24 - c / 2 - 12);
	targetScrollY = scrollY = lastScrollY = static_cast<float_t>(AchievementList::openInventory->displayRow * 24 - c1 / 2);
}

void GuiAchievements::initGui()
{
	if (NetClientHandler *net = mc->getJava17Connection())
	{
		loading = true;
		net->sendClientStatus(2);
	}
	controlList.clear();
	controlList.push_back(new GuiSmallButton(1, width / 2 + 24, height / 2 + 74, 80, 20, StatCollector::translateToLocal("gui.done")));
}

void GuiAchievements::actionPerformed(GuiButton *guibutton)
{
	if (guibutton->id == 1)
	{
		mc->displayGuiScreen(nullptr);
		mc->setIngameFocus();
	}
	GuiScreen::actionPerformed(guibutton);
}

void GuiAchievements::keyTyped(char_t c, int_t i)
{
	if (i == mc->gameSettings->keyBindInventory->keyCode)
	{
		mc->displayGuiScreen(nullptr);
		mc->setIngameFocus();
	}
	else
	{
		GuiScreen::keyTyped(c, i);
	}
}

void GuiAchievements::updateScreen()
{
	lastScrollX = scrollX;
	lastScrollY = scrollY;
	float_t d  = targetScrollX - scrollX;
	float_t d1 = targetScrollY - scrollY;
	if (d * d + d1 * d1 < 4.0f)
	{
		scrollX += d;
		scrollY += d1;
	}
	else
	{
		scrollX += d * 0.85f;
		scrollY += d1 * 0.85f;
	}
}

void GuiAchievements::drawScreen(int_t i, int_t j, float_t f)
{
	if (loading)
	{
		drawDefaultBackground();
		drawCenteredString(fontRenderer, StatCollector::translateToLocal("multiplayer.downloadingStats"), width / 2, height / 2, 0xffffff);
		GuiScreen::drawScreen(i, j, f); // Done stays usable: a server may never answer
		return;
	}
#if PLATFORM_XBOX || PLATFORM_PS2  // PS2 had no way to scroll the map: the pad never holds a mouse button
	// The right stick drags the map, as holding the mouse button and moving
	// does on PC (the left stick keeps the pointer for the tooltips).
	const PlatformGamepadSnapshot pad = platformGamepadSnapshot(platformMenuPad());
	if (pad.connected && (pad.rightX != 0.0f || pad.rightY != 0.0f))
	{
		const float_t speed = 6.0f;
		targetScrollX += pad.rightX * speed * zoom;
		targetScrollY += pad.rightY * speed * zoom;
		if (targetScrollX < static_cast<float_t>(minScrollX())) targetScrollX = static_cast<float_t>(minScrollX());
		if (targetScrollY < static_cast<float_t>(minScrollY())) targetScrollY = static_cast<float_t>(minScrollY());
		if (targetScrollX >= static_cast<float_t>(maxScrollX())) targetScrollX = static_cast<float_t>(maxScrollX() - 1);
		if (targetScrollY >= static_cast<float_t>(maxScrollY())) targetScrollY = static_cast<float_t>(maxScrollY() - 1);
		scrollX = lastScrollX = targetScrollX;
		scrollY = lastScrollY = targetScrollY;
	}
#endif
	if (lwjgl::Mouse::isButtonDown(0))
	{
		int_t k  = (width  - bgWidth)  / 2;
		int_t l  = (height - bgHeight) / 2;
		int_t i1 = k + 8;
		int_t j1 = l + 17;
		if ((mouseState == 0 || mouseState == 1) && i >= i1 && i < i1 + 224 && j >= j1 && j < j1 + 155)
		{
			if (mouseState == 0)
			{
				mouseState = 1;
			}
			else
			{
				targetScrollX -= static_cast<float_t>(i - lastMouseX) * zoom;
				targetScrollY -= static_cast<float_t>(j - lastMouseY) * zoom;
				scrollX = lastScrollX = targetScrollX;
				scrollY = lastScrollY = targetScrollY;
			}
			lastMouseX = i;
			lastMouseY = j;
		}
		if (targetScrollX < static_cast<float_t>(minScrollX())) targetScrollX = static_cast<float_t>(minScrollX());
		if (targetScrollY < static_cast<float_t>(minScrollY())) targetScrollY = static_cast<float_t>(minScrollY());
		if (targetScrollX >= static_cast<float_t>(maxScrollX())) targetScrollX = static_cast<float_t>(maxScrollX() - 1);
		if (targetScrollY >= static_cast<float_t>(maxScrollY())) targetScrollY = static_cast<float_t>(maxScrollY() - 1);
	}
	else
	{
		mouseState = 0;
	}
	// Java 1.7.10 GuiAchievements.drawScreen:106-125: the wheel zooms out to half size.
	// On the consoles that wheel is the right stick, which already drags the map above: pushing
	// it down zoomed out instead of moving down. There only the shoulder buttons zoom.
	const int_t wheel = lwjgl::Mouse::getDWheel();
#if !(PLATFORM_XBOX || PLATFORM_PS2)
	if (wheel < 0)
		setZoom(zoom + 0.25f);
	else if (wheel > 0)
		setZoom(zoom - 0.25f);
#else
	(void)wheel;
	{
		const PlatformTextInputSnapshot keys = platformTextInputSnapshot(platformMenuPad());
		if ((keys.pressed & PLATFORM_TEXT_TAB_RIGHT) != 0)
			setZoom(zoom + 0.25f);
		else if ((keys.pressed & PLATFORM_TEXT_TAB_LEFT) != 0)
			setZoom(zoom - 0.25f);
	}
#endif
	if (targetScrollX < static_cast<float_t>(minScrollX())) targetScrollX = static_cast<float_t>(minScrollX());
	if (targetScrollY < static_cast<float_t>(minScrollY())) targetScrollY = static_cast<float_t>(minScrollY());
	if (targetScrollX >= static_cast<float_t>(maxScrollX())) targetScrollX = static_cast<float_t>(maxScrollX() - 1);
	if (targetScrollY >= static_cast<float_t>(maxScrollY())) targetScrollY = static_cast<float_t>(maxScrollY() - 1);
	drawDefaultBackground();
	drawAchievementsPanel(i, j, f);
	renderDisable(RenderCapability::Lighting);
	renderDisable(RenderCapability::DepthTest);
	renderDisable(RenderCapability::CullFace);
	drawTitle();
	drawPlatformCursor(i, j, 300.0f);
	renderEnable(RenderCapability::Lighting);
	renderEnable(RenderCapability::DepthTest);
}

void GuiAchievements::setZoom(float_t newZoom)
{
	newZoom = newZoom < 1.0f ? 1.0f : (newZoom > 2.0f ? 2.0f : newZoom);
	if (newZoom == zoom)
		return;
	// Keep the centre of the map still while zooming (drawScreen:117-124).
	targetScrollX -= (newZoom - zoom) * static_cast<float_t>(bgWidth) * 0.5f;
	targetScrollY -= (newZoom - zoom) * static_cast<float_t>(bgHeight) * 0.5f;
	scrollX = lastScrollX = targetScrollX;
	scrollY = lastScrollY = targetScrollY;
	zoom = newZoom;
}

void GuiAchievements::drawTitle()
{
	int_t i = (width  - bgWidth)  / 2;
	int_t j = (height - bgHeight) / 2;
	// Java 1.7.10 drawTitle: I18n "gui.achievements" (translated in every language).
	fontRenderer->drawString(StatCollector::translateToLocal("gui.achievements"), i + 15, j + 5, 0x404040);
}

// Java 1.7.10 StatFileWriter.func_150874_c: how many locked ancestors stand between this
// achievement and an unlocked one (0 = unlocked or next in line).
static int_t achievementDepth(StatFileWriter *stats, Achievement *a)
{
	if (stats->hasAchievementUnlocked(a))
		return 0;
	int_t depth = 0;
	for (Achievement *p = a->parentAchievement; p != nullptr && !stats->hasAchievementUnlocked(p); p = p->parentAchievement)
		++depth;
	return depth;
}

// Java String.hashCode, for the background seed (Java seeds with the player's id).
static int_t javaStringHash(const std::string &s)
{
	uint32_t h = 0;
	for (unsigned char c : s)
		h = 31u * h + c;
	return static_cast<int_t>(h);
}

// Java 1.7.10 GuiAchievements.drawAchievementScreen:183-428.
void GuiAchievements::drawAchievementsPanel(int_t i, int_t j, float_t f)
{
	int_t k = MathHelper::floor_float(lastScrollX + (scrollX - lastScrollX) * f);
	int_t l = MathHelper::floor_float(lastScrollY + (scrollY - lastScrollY) * f);
	if (k < minScrollX()) k = minScrollX();
	if (l < minScrollY()) l = minScrollY();
	if (k >= maxScrollX()) k = maxScrollX() - 1;
	if (l >= maxScrollY()) l = maxScrollY() - 1;

	int_t terrainTex  = mc->renderEngine->getTexture("/terrain.png");
	int_t achieveBgTex = mc->renderEngine->getTexture("/achievement/bg.png");
	int_t k1 = (width  - bgWidth)  / 2;
	int_t l1 = (height - bgHeight) / 2;
	int_t i2 = k1 + 16;
	int_t j2 = l1 + 17;
	// Java hides what spills out of the map with a depth-buffer trick that D3D8 does not reproduce:
	// clip to the map area instead (pixels of the back buffer).
	const float_t pxX = width  > 0 ? static_cast<float_t>(mc->displayWidth)  / static_cast<float_t>(width)  : 1.0f;
	const float_t pxY = height > 0 ? static_cast<float_t>(mc->displayHeight) / static_cast<float_t>(height) : 1.0f;
	renderScissorPixels(true, static_cast<int>(i2 * pxX), static_cast<int>(j2 * pxY),
	                    static_cast<int>(224 * pxX), static_cast<int>(155 * pxY));
	zLevel = 0.0f;
	renderDepthFunc(RenderCompare::GreaterEqual);  // Java: glDepthFunc(518 / GL_GEQUAL) — draws the map "behind" the bg.png window
	renderPushMatrix();
	// Map space: origin at the map corner, scaled down by the zoom (Java scales z by 0; 1 here
	// so the D3D8 depth range stays valid).
	renderTranslate(static_cast<float_t>(i2), static_cast<float_t>(j2), -200.0f);
	renderScale(1.0f / zoom, 1.0f / zoom, 1.0f);
	renderEnable(RenderCapability::Texture2D);
	renderDisable(RenderCapability::Lighting);
	renderEnable(RenderCapability::RescaleNormal);
	renderEnable(RenderCapability::ColorMaterial);
	mc->renderEngine->bindTexture(terrainTex);

	int_t k2 = (k + 288) >> 4;
	int_t i3 = (l + 288) >> 4;
	int_t j3 = (k + 288) % 16;
	int_t i4 = (l + 288) % 16;
	const int_t seedBase = mc->thePlayer != nullptr ? javaStringHash(mc->thePlayer->username) : 0;
	const float_t tile = 16.0f / zoom;
	Random random;
	for (int_t l7 = 0; static_cast<float_t>(l7) * tile - static_cast<float_t>(i4) < 155.0f; l7++)
	{
		float_t f5 = 0.6f - ((float_t)(i3 + l7) / 25.0f) * 0.3f;
		renderColor4f(f5, f5, f5, 1.0f);
		for (int_t i8 = 0; static_cast<float_t>(i8) * tile - static_cast<float_t>(j3) < 224.0f; i8++)
		{
			random.setSeed(static_cast<long_t>(seedBase + k2 + i8 + (i3 + l7) * 16));
			int_t j8 = random.nextInt(1 + i3 + l7) + (i3 + l7) / 2;
			int_t k8 = Block::sand->blockIndexInTexture;
			if (j8 > 37 || i3 + l7 == 35)
			{
				k8 = Block::bedrock->blockIndexInTexture;
			}
			else if (j8 == 22)
			{
				if (random.nextInt(2) == 0) k8 = Block::oreDiamond->blockIndexInTexture;
				else                        k8 = Block::oreRedstone->blockIndexInTexture;
			}
			else if (j8 == 10) k8 = Block::oreIron->blockIndexInTexture;
			else if (j8 == 8)  k8 = Block::oreCoal->blockIndexInTexture;
			else if (j8 > 4)   k8 = Block::stone->blockIndexInTexture;
			else if (j8 > 0)   k8 = Block::dirt->blockIndexInTexture;
			drawTexturedModalRect(i8 * 16 - j3, l7 * 16 - i4, (k8 % 16) << 4, (k8 >> 4) << 4, 16, 16);
		}
	}

	renderEnable(RenderCapability::DepthTest);
	renderDepthFunc(RenderCompare::LessEqual);  // Java: glDepthFunc(515 / GL_LEQUAL)

	// Lines to the parent, only up to 4 hidden levels, with the arrow heads of bg.png (1.7).
	for (int_t l2 = 0; l2 < (int_t)AchievementList::achievementList.size(); l2++)
	{
		Achievement *achievement1 = AchievementList::achievementList[l2];
		if (achievement1->parentAchievement == nullptr) continue;
		if (achievementDepth(statFileWriter, achievement1) > 4) continue;
		int_t k3 = (achievement1->displayColumn * 24 - k) + 11;
		int_t j4 = (achievement1->displayRow    * 24 - l) + 11;
		int_t k4 = (achievement1->parentAchievement->displayColumn * 24 - k) + 11;
		int_t i5 = (achievement1->parentAchievement->displayRow    * 24 - l) + 11;
		int_t l5;
		if (statFileWriter->hasAchievementUnlocked(achievement1))       l5 = static_cast<int_t>(0xffa0a0a0);
		else if (statFileWriter->canUnlockAchievement(achievement1))    l5 = static_cast<int_t>(0xff00ff00);
		else                                                            l5 = static_cast<int_t>(0xff000000);
		renderDisable(RenderCapability::Texture2D);
		drawHorizontalLine(k3, k4, j4, l5);
		drawVerticalLine(k4, j4, i5, l5);
		renderEnable(RenderCapability::Texture2D);
		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		mc->renderEngine->bindTexture(achieveBgTex);
		if (k3 > k4)      drawTexturedModalRect(k3 - 11 - 7, j4 - 5, 114, 234, 7, 11);
		else if (k3 < k4) drawTexturedModalRect(k3 + 11, j4 - 5, 107, 234, 7, 11);
		else if (j4 > i5) drawTexturedModalRect(k3 - 5, j4 - 11 - 7, 96, 234, 11, 7);
		else if (j4 < i5) drawTexturedModalRect(k3 - 5, j4 + 11, 96, 241, 11, 7);
	}

	Achievement *hoveredAchievement = nullptr;
	RenderItem renderitem;
	const float_t mapMouseX = static_cast<float_t>(i - i2) * zoom;
	const float_t mapMouseY = static_cast<float_t>(j - j2) * zoom;
	const bool mouseInMap = i >= i2 && j >= j2 && i < i2 + 224 && j < j2 + 155;
	renderPushMatrix();
	renderRotate(180.0f, 1.0f, 0.0f, 0.0f);
	RenderHelper::enableStandardItemLighting();
	renderPopMatrix();
	renderDisable(RenderCapability::Lighting);
	renderEnable(RenderCapability::RescaleNormal);
	renderEnable(RenderCapability::ColorMaterial);

	for (int_t l3 = 0; l3 < (int_t)AchievementList::achievementList.size(); l3++)
	{
		Achievement *achievement3 = AchievementList::achievementList[l3];
		int_t l4 = achievement3->displayColumn * 24 - k;
		int_t j5 = achievement3->displayRow    * 24 - l;
		if (l4 < -24 || j5 < -24 || static_cast<float_t>(l4) > 224.0f * zoom || static_cast<float_t>(j5) > 155.0f * zoom)
			continue;

		// 1.7: unlocked 0.75, next 1.0, then darker with each hidden level; >4 is not drawn.
		const int_t depth = achievementDepth(statFileWriter, achievement3);
		float_t shade;
		if (statFileWriter->hasAchievementUnlocked(achievement3))      shade = 0.75f;
		else if (statFileWriter->canUnlockAchievement(achievement3))   shade = 1.0f;
		else if (depth < 3)                                            shade = 0.3f;
		else if (depth == 3)                                           shade = 0.2f;
		else if (depth == 4)                                           shade = 0.1f;
		else                                                           continue;
		renderColor4f(shade, shade, shade, 1.0f);
		mc->renderEngine->bindTexture(achieveBgTex);
		if (achievement3->getSpecial())
			drawTexturedModalRect(l4 - 2, j5 - 2, 26, 202, 26, 26);
		else
			drawTexturedModalRect(l4 - 2, j5 - 2,  0, 202, 26, 26);

		if (!statFileWriter->canUnlockAchievement(achievement3))
		{
			float_t f4 = 0.1f;
			renderColor4f(f4, f4, f4, 1.0f);
			renderitem.field_27004_a = false;
		}
		renderEnable(RenderCapability::Lighting);
		renderEnable(RenderCapability::CullFace);
		renderitem.renderItemIntoGUI(mc->fontRenderer, mc->renderEngine, achievement3->theItemStack, l4 + 3, j5 + 3);
		renderDisable(RenderCapability::Lighting);
		if (!statFileWriter->canUnlockAchievement(achievement3))
		{
			renderitem.field_27004_a = true;
		}
		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		if (mouseInMap && mapMouseX >= static_cast<float_t>(l4) && mapMouseX <= static_cast<float_t>(l4 + 22) &&
		    mapMouseY >= static_cast<float_t>(j5) && mapMouseY <= static_cast<float_t>(j5 + 22))
		{
			hoveredAchievement = achievement3;
		}
	}
	renderPopMatrix();

	renderScissorPixels(false, 0, 0, 0, 0);
	renderDisable(RenderCapability::CullFace);
	renderDisable(RenderCapability::DepthTest);
	renderEnable(RenderCapability::Blend);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	mc->renderEngine->bindTexture(achieveBgTex);
	drawTexturedModalRect(k1, l1, 0, 0, bgWidth, bgHeight);
	zLevel = 0.0f;
	renderDepthFunc(RenderCompare::LessEqual);  // Java: glDepthFunc(515 / GL_LEQUAL)
	renderDisable(RenderCapability::DepthTest);
	renderEnable(RenderCapability::Texture2D);
	drawScreenControls(i, j);

	if (hoveredAchievement != nullptr)
	{
		Achievement *achievement2 = hoveredAchievement;
		std::string s  = achievement2->statName;
		std::string s1 = achievement2->getDescription();
		int_t k5 = i + 12;
		int_t j6 = j - 4;
		const int_t depth = achievementDepth(statFileWriter, achievement2);
		bool drawName = true;
		if (statFileWriter->canUnlockAchievement(achievement2))
		{
			int_t l6 = std::max(fontRenderer->getStringWidth(s), 120);
			int_t j7 = fontRenderer->splitStringWidth(s1, l6);
			if (statFileWriter->hasAchievementUnlocked(achievement2)) j7 += 12;
			drawGradientRect(k5 - 3, j6 - 3, k5 + l6 + 3, j6 + j7 + 3 + 12, 0xc0000000, 0xc0000000);
			fontRenderer->drawSplitString(s1, k5, j6 + 12, l6, 0xffa0a0a0);
			if (statFileWriter->hasAchievementUnlocked(achievement2))
				fontRenderer->drawStringWithShadow(StatCollector::translateToLocal("achievement.taken"), k5, j6 + j7 + 4, 0xff9090ff);
		}
		else if (depth <= 3)
		{
			// Three levels away the name is hidden ("achievement.unknown"); deeper ones show nothing.
			if (depth == 3)
				s = StatCollector::translateToLocal("achievement.unknown");
			int_t i7 = std::max(fontRenderer->getStringWidth(s), 120);
			std::string s2 = StatCollector::translateToLocalFormatted("achievement.requires", achievement2->parentAchievement->statName.c_str());
			int_t k7 = fontRenderer->splitStringWidth(s2, i7);
			drawGradientRect(k5 - 3, j6 - 3, k5 + i7 + 3, j6 + k7 + 12 + 3, 0xc0000000, 0xc0000000);
			fontRenderer->drawSplitString(s2, k5, j6 + 12, i7, 0xff705050);
		}
		else
		{
			drawName = false;
		}
		if (drawName)
		{
			int_t textColor = statFileWriter->canUnlockAchievement(achievement2)
				? (achievement2->getSpecial() ? -128 : -1)
				: (achievement2->getSpecial() ? 0xff808040 : 0xff808080);
			fontRenderer->drawStringWithShadow(s, k5, j6, textColor);
		}
	}
	renderEnable(RenderCapability::DepthTest);
	renderEnable(RenderCapability::Lighting);
	RenderHelper::disableStandardItemLighting();
}

bool GuiAchievements::doesGuiPauseGame()
{
	return true;
}
