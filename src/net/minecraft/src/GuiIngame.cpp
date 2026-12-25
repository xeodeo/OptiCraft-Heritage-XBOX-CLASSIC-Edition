#include "net/minecraft/src/UiStrings.h"
#include "GuiIngame.h"
#include "SharedMonsterAttributes.h"
#include "AttributeInstance.h"
#include "BossStatus.h"
#include "mods/ModManager.h"
#include "platform/PlatformTuning.h"
#include "platform/Profiler.h"
#include "java/String.h"
#include "java/Arithmetic.h"
#include "ScaledResolution.h"
#include "EntityRenderer.h"
#include "EntityPlayerSP.h"
#include "GuiPlayerInfo.h"
#include "NetClientHandler.h"
#if defined(WII_PLATFORM) || defined(PS2_PLATFORM) || defined(XBOX_PLATFORM)
#include "NetworkManager.h"
#endif
#include "EntityClientPlayerMP.h"
#include "InventoryPlayer.h"
#include "GameSettings.h"
#include "KeyBinding.h"
#include "StatCollector.h"
#include "ItemStack.h"
#include "EnumRarity.h"
#include "Block.h"
#include "BlockPortal.h"
#include "RenderEngine.h"
#include "PlayerController.h"
#include "Material.h"
#include "WorldInfo.h"
#include "WorldClient.h"
#include "Potion.h"
#include "FoodStats.h"
#include "RenderHelper.h"
#include "RenderItem.h"
#include "RenderDragon.h"
#include "EntityDragon.h"
#include "FontRenderer.h"
#include "MathHelper.h"
#include "GuiChat.h"
#include "ChatLine.h"
#include "ChatClickData.h"
#include "Tessellator.h"
#include "StringTranslate.h"
#include "Minecraft.h"
#include "HudSafeArea.h"
#include "scoreboard/Score.h"
#include "scoreboard/ScoreObjective.h"
#include "scoreboard/ScorePlayerTeam.h"
#include "scoreboard/Scoreboard.h"
#include "RenderManager.h"
#include "Render.h"
#include "OpenGlHelper.h"
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
#include "platform/Log.h"
#include "platform/PlatformCompat.h"
// RenderAPI_D3D8_XBOX.cpp: whether the lightmap stage is on, and its light.
bool xboxLightmapStageOn();
float xboxLightmapU();
float xboxLightmapV();
#endif
#include "PlayerCapabilities.h"
#include <cmath>
#include "World.h"
#include "java/System.h"
#include "legacy/LegacyControlTooltipHud.h"
#include "legacy/LegacyTipHud.h"
#include "legacy/LegacyHudLayout.h"
#if PLATFORM_PC_LEGACY || defined(PS2_PLATFORM)
#include "pc/render/PcLegacyHudCachePolicy.h"
#endif
#if defined(PS2_PLATFORM)
#include "ps2/render/Ps2Draw2D.h"
#endif
#if PLATFORM_PC_LEGACY
#include "GLAllocation.h"
#include "pc/tuning/PcLegacyTuning.h"
#endif
#include "java/Random.h"
#include "java/System.h"
#include "java/Runtime.h"
#include "platform/RenderAPI.h"
#include "platform/Input.h"
#include <cmath>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include "BiomeGenBase.h"
#include "Chunk.h"
#include "EnumSkyBlock.h"


namespace
{
	void appendTexturedModalRect(Tessellator &tessellator, float_t zLevel,
		int_t x, int_t y, int_t texX, int_t texY, int_t w, int_t h)
	{
		constexpr float_t textureScale = 1.0f / 256.0f;
		tessellator.addVertexWithUV(x, y + h, zLevel,
			static_cast<float_t>(texX) * textureScale,
			static_cast<float_t>(texY + h) * textureScale);
		tessellator.addVertexWithUV(x + w, y + h, zLevel,
			static_cast<float_t>(texX + w) * textureScale,
			static_cast<float_t>(texY + h) * textureScale);
		tessellator.addVertexWithUV(x + w, y, zLevel,
			static_cast<float_t>(texX + w) * textureScale,
			static_cast<float_t>(texY) * textureScale);
		tessellator.addVertexWithUV(x, y, zLevel,
			static_cast<float_t>(texX) * textureScale,
			static_cast<float_t>(texY) * textureScale);
	}

#if PLATFORM_PC_LEGACY || defined(PS2_PLATFORM)
	PcLegacyHudStatusState makeHudStatusState(Minecraft *mc)
	{
		PcLegacyHudStatusState state{};
		state.health = MathHelper::ceiling_float_int(mc->thePlayer->getHealth());
		state.prevHealth = MathHelper::ceiling_float_int(mc->thePlayer->prevHealth);
		state.armor = mc->thePlayer->getPlayerArmorValue();
		FoodStats *foodStats = mc->thePlayer->getFoodStats();
		state.foodLevel = foodStats != nullptr ? foodStats->getFoodLevel() : 20;
		state.saturationPositive = foodStats == nullptr || foodStats->getSaturationLevel() > 0.0f;
		state.air = mc->thePlayer->getAir();
		state.underwater = mc->thePlayer->isInsideOfMaterial(Material::water);
		state.poisoned = mc->thePlayer->isPotionActive(Potion::poison);
		state.hungry = mc->thePlayer->isPotionActive(Potion::hunger);
		state.hardcore = mc->theWorld != nullptr && mc->theWorld->getWorldInfo() != nullptr &&
			mc->theWorld->getWorldInfo()->isHardcoreModeEnabled();
		state.flashHearts = (mc->thePlayer->heartsLife / 3) % 2 == 1 && mc->thePlayer->heartsLife >= 10;
		state.regeneration = mc->thePlayer->isPotionActive(Potion::regeneration);
		// Java 1.6.4: Health Boost / absorption add heart rows and move the armour row; the cache key only
		// knows one row of 20, so draw those live.
		const AttributeInstance *maxHealthAttr = mc->thePlayer->getEntityAttribute(SharedMonsterAttributes::maxHealth);
		state.extraHearts = mc->thePlayer->getAbsorptionAmount() > 0.0f ||
			(maxHealthAttr != nullptr && maxHealthAttr->getAttributeValue() != 20.0);
		state.xpCap = mc->thePlayer->xpBarCap();
		state.xpFilled = state.xpCap > 0 ? static_cast<int_t>(mc->thePlayer->experience * 183.0f) : 0;
		return state;
	}
#endif

	void resetOverlayGLState()
	{
		// The HUD is never lit by the world lightmap. An entity renderer that
		// leaves the unit on (RenderLiving re-enables it when it finishes) made
		// the hotbar take the light of wherever the camera last sampled: dark
		// when looking at the ground in third person (user 10-12-2026).
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
		{
			static long s_lastLogMs = 0;
			const long nowMs = static_cast<long>(PlatformCompat::getMonotonicMicros() / 1000u);
			if (xboxLightmapStageOn() && nowMs - s_lastLogMs > 5000)
			{
				s_lastLogMs = nowMs;
				MC_LOG_WARN("xbox.hud", "lightmap still on at HUD start (light %.0f %.0f)\n",
				            xboxLightmapU(), xboxLightmapV());
			}
		}
#endif
		OpenGlHelper::setActiveTexture(OpenGlHelper::lightmapTexUnit);
		renderDisable(RenderCapability::Texture2D);
		OpenGlHelper::setActiveTexture(OpenGlHelper::defaultTexUnit);
		OpenGlHelper::setLightmapTextureCoords(OpenGlHelper::lightmapTexUnit, 240.0f, 240.0f);

		renderMatrixMode(RenderMatrixMode::Texture);
		renderLoadIdentity();
		renderMatrixMode(RenderMatrixMode::ModelView);

		renderDisable(RenderCapability::Lighting);
		renderDisable(RenderCapability::Fog);
		renderDisable(RenderCapability::CullFace);
		renderDisable(RenderCapability::RescaleNormal);

		renderEnable(RenderCapability::Texture2D);
		renderEnable(RenderCapability::AlphaTest);
		renderEnable(RenderCapability::Blend);
		renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);

		renderEnable(RenderCapability::DepthTest);
		renderDepthFunc(RenderCompare::LessEqual);
		renderDepthMask(true);
		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	}

	void finishOverlayGLState()
	{
#if defined(PS2_PLATFORM)
		ps2_draw_2d_flush_pending();
#endif
		renderMatrixMode(RenderMatrixMode::Texture);
		renderLoadIdentity();
		renderMatrixMode(RenderMatrixMode::ModelView);

		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
		renderEnable(RenderCapability::Texture2D);
		renderEnable(RenderCapability::AlphaTest);
		renderDisable(RenderCapability::Blend);
		renderDepthFunc(RenderCompare::LessEqual);
		renderDepthMask(true);
		renderEnable(RenderCapability::DepthTest);
	}
}

// HSB to RGB helper (Java Color.HSBtoRGB equivalent)
static int_t hsbToRgb(float_t hue, float_t sat, float_t bri)
{
	float_t r = bri, g = bri, b = bri;
	if (sat != 0.0f)
	{
		float_t h = (hue - std::floor(hue)) * 6.0f;
		float_t f = h - std::floor(h);
		float_t p = bri * (1.0f - sat);
		float_t q = bri * (1.0f - sat * f);
		float_t t = bri * (1.0f - (sat * (1.0f - f)));
		switch ((int)h)
		{
		case 0: r = bri; g = t;   b = p;   break;
		case 1: r = q;   g = bri; b = p;   break;
		case 2: r = p;   g = bri; b = t;   break;
		case 3: r = p;   g = q;   b = bri; break;
		case 4: r = t;   g = p;   b = bri; break;
		case 5: r = bri; g = p;   b = q;   break;
		}
	}
	int_t ri = (int_t)(r * 255.0f + 0.5f);
	int_t gi = (int_t)(g * 255.0f + 0.5f);
	int_t bi = (int_t)(b * 255.0f + 0.5f);
	return 0xff000000 | (ri << 16) | (gi << 8) | bi;
}

#ifdef PS2_PLATFORM
struct Ps2HudCache
{
	RenderStaticMesh hotbar;
	RenderStaticMesh crosshair;
	RenderStaticMesh status;
	int_t hotbarWidth = -1;
	int_t hotbarHeight = -1;
	int_t hotbarItem = -1;
	int_t crosshairWidth = -1;
	int_t crosshairHeight = -1;
	int_t statusWidth = -1;
	int_t statusHeight = -1;
	bool hotbarValid = false;
	bool crosshairValid = false;
	bool statusValid = false;
	unsigned long long statusSignature = 0;
};
#endif

RenderItem *GuiIngame::itemRenderer = new RenderItem();

GuiIngame::GuiIngame(Minecraft *minecraft)
	: mc(minecraft)
	, rand(new Random())
	, field_933_a("")
	, updateCounter(0)
	, recordPlaying("")
	, recordPlayingUpFor(0)
	, field_22065_l(false)
	, chatScroll(0)
	, isScrolled(false)
#if PLATFORM_PC_LEGACY
	, pcLegacyHudDisplayLists(0)
	, pcLegacyHudWidth(-1)
	, pcLegacyHudHeight(-1)
	, pcLegacyHotbarItem(-1)
	, pcLegacyHotbarValid(false)
	, pcLegacyCrosshairValid(false)
	, pcLegacyStatusValid(false)
	, pcLegacyStatusSignature(0)
#endif
#ifdef PS2_PLATFORM
	, ps2HudCache(new Ps2HudCache())
#endif
	, damageGuiPartialTime(0.0f)
	, prevVignetteBrightness(1.0f)
{
#ifdef PS2_PLATFORM
	renderStaticMeshCreate(ps2HudCache->hotbar);
	renderStaticMeshCreate(ps2HudCache->crosshair);
	renderStaticMeshCreate(ps2HudCache->status);
#endif
}

GuiIngame::~GuiIngame()
{
#if PLATFORM_PC_LEGACY
	if (pcLegacyHudDisplayLists != 0)
	{
		GLAllocation::deleteDisplayLists(pcLegacyHudDisplayLists);
		pcLegacyHudDisplayLists = 0;
	}
#endif
#ifdef PS2_PLATFORM
	if (ps2HudCache != nullptr)
	{
		renderStaticMeshDestroy(ps2HudCache->hotbar);
		renderStaticMeshDestroy(ps2HudCache->crosshair);
		renderStaticMeshDestroy(ps2HudCache->status);
		delete ps2HudCache;
		ps2HudCache = nullptr;
	}
#endif
	clearChatMessages();
	delete highlightingItemStack[0];
	delete highlightingItemStack[1];
	highlightingItemStack[0] = nullptr;
	highlightingItemStack[1] = nullptr;
	delete rand;
	rand = nullptr;
}

namespace
{
// Base corner HUD text margin. Wii/PS2 keep their upstream 12 px TV-safe floor;
// Xbox uses the configurable HudSafeArea option (default 4%) on top of 2 px.
#if defined(WII_PLATFORM) || defined(PS2_PLATFORM)
constexpr int_t kHudCornerBaseX = 12;
constexpr int_t kHudCornerBaseY = 12;
#else
constexpr int_t kHudCornerBaseX = 2;
constexpr int_t kHudCornerBaseY = 2;
#endif
}

void GuiIngame::renderFpsOverlay(FontRenderer *fontRenderer, int_t x, int_t y)
{
	if (fontRenderer == nullptr || mc == nullptr)
		return;

	std::string fpsValue = mc->debug;
	const std::size_t comma = fpsValue.find(',');
	if (comma != std::string::npos)
		fpsValue.resize(comma);
	const std::size_t suffix = fpsValue.find(" fps");
	if (suffix != std::string::npos)
		fpsValue.resize(suffix);
	if (fpsValue.empty())
		fpsValue = "0";
	const std::string fpsLine = "FPS: " + fpsValue;

	// erluza 05cd974a: dark box behind the counter so it stays readable over
	// snow, sky or water (user 02-12-2026 wanted it on Xbox and PS2).
	constexpr int_t fontHeight = 9;
	constexpr int_t padX = 3;
	constexpr int_t padY = 2;
	const int_t boxW = fontRenderer->getStringWidth(fpsLine) + padX * 2;
	drawRect(x - padX, y - padY, x - padX + boxW, y - padY + fontHeight + padY * 2, 0x90101010);

#ifdef PS2_PLATFORM
	fontRenderer->drawString(fpsLine, x, y, 0xffffff);
#else
	fontRenderer->drawStringWithShadow(fpsLine, x, y, 0xffffff);
#endif
}

void GuiIngame::renderCoordinatesOverlay(FontRenderer *fontRenderer, int_t x, int_t y)
{
	if (fontRenderer == nullptr || mc == nullptr || mc->thePlayer == nullptr)
		return;
	const EntityPlayer *player = mc->thePlayer;
	// Minecraft facing: 0 = south, 1 = west, 2 = north, 3 = east.
	static const char *const kFacing[4] = {"S", "W", "N", "E"};
	const int_t facing = MathHelper::floor_double(player->rotationYaw * 4.0f / 360.0f + 0.5) & 3;
	char line[96];
	std::snprintf(line, sizeof(line), "X: %d  Y: %d  Z: %d  %s",
	              (int)MathHelper::floor_double(player->posX),
	              (int)MathHelper::floor_double(player->boundingBox->minY),
	              (int)MathHelper::floor_double(player->posZ), kFacing[facing]);
#ifdef PS2_PLATFORM
	fontRenderer->drawString(line, x, y, 0xe0e0e0);
#else
	fontRenderer->drawStringWithShadow(line, x, y, 0xffffff);
#endif
}

void GuiIngame::renderDebugOverlay(FontRenderer *fontRenderer, int_t screenWidth, int_t screenHeight)
{
	renderPushMatrix();
	if (Minecraft::hasPaidCheckTime > 0LL)
		renderTranslate(0.0f, 32.0f, 0.0f);

#ifdef PS2_PLATFORM
	(void)screenWidth;
	(void)screenHeight;
	const int_t color = 0xe0e0e0;
	fontRenderer->beginTextBatch();
	fontRenderer->drawString("OptiCraft (" + mc->debug + ")", 2, 2, color);
	fontRenderer->drawString(mc->getDebugLine1(), 2, 12, color);
	fontRenderer->drawString(mc->getDebugLine2(), 2, 22, color);
	fontRenderer->drawString(mc->getDebugLine3(), 2, 32, color);

	Runtime &runtime = Runtime::getRuntime();
	const long_t maxMemory = runtime.maxMemory();
	const long_t usedMemory = runtime.totalMemory() - runtime.freeMemory();
	char performanceLine[80];
	std::snprintf(performanceLine, sizeof(performanceLine),
		"CPU:%d%% GPU:%d%% MEM:%lld/%lldMB",
		(int_t)(mc->cpuUsagePercent + 0.5f),
		(int_t)(mc->gpuUsagePercent + 0.5f),
		(long long)(usedMemory / 1024LL / 1024LL),
		(long long)(maxMemory / 1024LL / 1024LL));
	fontRenderer->drawString(performanceLine, 2, 42, color);

	char positionLine[80];
	std::snprintf(positionLine, sizeof(positionLine), "XYZ: %d %d %d",
		MathHelper::floor_double(mc->thePlayer->posX),
		MathHelper::floor_double(mc->thePlayer->posY),
		MathHelper::floor_double(mc->thePlayer->posZ));
	fontRenderer->drawString(positionLine, 2, 52, color);
	fontRenderer->endTextBatch();
#else
	// [FIX WII / ISSUE #9] Margen de seguridad contra Overscan en el menú F3.
	// En Wii se mantiene el piso de 12 px; en Xbox/otros se combina con Zona segura.
	const HudSafeInsets debugSafe = computeHudSafeInsets(mc, screenWidth, screenHeight, true);
#if defined(WII_PLATFORM)
	const int_t safeLeft = std::max<int_t>(12, debugSafe.left);
	const int_t safeTop = std::max<int_t>(10, debugSafe.top);
	const int_t safeRightMargin = std::max<int_t>(12, debugSafe.right);
#else
	const int_t safeLeft = std::max<int_t>(2, debugSafe.left);
	const int_t safeTop = std::max<int_t>(2, debugSafe.top);
	const int_t safeRightMargin = std::max<int_t>(2, debugSafe.right);
#endif

	fontRenderer->drawStringWithShadow("OptiCraft (" + mc->debug + ")", safeLeft, safeTop, 0xffffff);
	fontRenderer->drawStringWithShadow(mc->getDebugLine1(), safeLeft, safeTop + 10, 0xffffff);
	fontRenderer->drawStringWithShadow(mc->getDebugLine2(), safeLeft, safeTop + 20, 0xffffff);
	fontRenderer->drawStringWithShadow(mc->getDebugLine3(), safeLeft, safeTop + 30, 0xffffff);
	fontRenderer->drawStringWithShadow(mc->getDebugLine4(), safeLeft, safeTop + 40, 0xffffff);
	std::string cpuGpuLine = uiText("CPU: ") + std::to_string((int_t)(mc->cpuUsagePercent + 0.5f)) + "% GPU: "
	    + std::to_string((int_t)(mc->gpuUsagePercent + 0.5f)) + "%";
	fontRenderer->drawStringWithShadow(cpuGpuLine, safeLeft, safeTop + 50, 0xffffff);
	Runtime &runtime = Runtime::getRuntime();
	long_t maxMemory = runtime.maxMemory();
	long_t totalMemory = runtime.totalMemory();
	long_t freeMemory = runtime.freeMemory();
	long_t usedMemory = totalMemory - freeMemory;
	std::string memoryUsed = uiText("Used memory: ") + std::to_string((usedMemory * 100LL) / maxMemory) + "% ("
	    + std::to_string(usedMemory / 1024LL / 1024LL) + uiText("MB) of ")
	    + std::to_string(maxMemory / 1024LL / 1024LL) + "MB";
	drawString(fontRenderer, memoryUsed, screenWidth - fontRenderer->getStringWidth(memoryUsed) - safeRightMargin, safeTop, 0xe0e0e0);
	std::string memoryAllocated = uiText("Allocated memory: ") + std::to_string((totalMemory * 100LL) / maxMemory) + "% ("
	    + std::to_string(totalMemory / 1024LL / 1024LL) + "MB)";
	drawString(fontRenderer, memoryAllocated, screenWidth - fontRenderer->getStringWidth(memoryAllocated) - safeRightMargin, safeTop + 10, 0xe0e0e0);
	drawString(fontRenderer, "x: " + std::to_string(mc->thePlayer->posX), safeLeft, safeTop + 62, 0xe0e0e0);
	drawString(fontRenderer, "y: " + std::to_string(mc->thePlayer->posY), safeLeft, safeTop + 70, 0xe0e0e0);
	drawString(fontRenderer, "z: " + std::to_string(mc->thePlayer->posZ), safeLeft, safeTop + 78, 0xe0e0e0);
	// Java 1.7.10 GuiIngame.renderGameOverlay F3 block: facing with the direction name and yaw,
	// then light/biome, movement and the active Super Secret Settings shader.
	const int_t facing = MathHelper::floor_double(mc->thePlayer->rotationYaw * 4.0f / 360.0f + 0.5) & 3;
	static const char *const kDirections[4] = {"SOUTH", "WEST", "NORTH", "EAST"};
	char facingLine[64];
	std::snprintf(facingLine, sizeof(facingLine), "f: %d (%s) / %.1f", static_cast<int>(facing), kDirections[facing],
		static_cast<double>(MathHelper::wrapAngleTo180_float(mc->thePlayer->rotationYaw)));
	drawString(fontRenderer, facingLine, safeLeft, safeTop + 86, 0xe0e0e0);
	int_t debugY = safeTop + 94;
	{
		const int_t bx = MathHelper::floor_double(mc->thePlayer->posX);
		const int_t by = MathHelper::floor_double(mc->thePlayer->posY);
		const int_t bz = MathHelper::floor_double(mc->thePlayer->posZ);
		if (mc->theWorld != nullptr && by >= 0 && by < 256 && mc->theWorld->blockExists(bx, by, bz))
		{
			Chunk *chunk = mc->theWorld->getChunkFromBlockCoords(bx, bz);
			BiomeGenBase *biome = mc->theWorld->getBiomeGenForCoords(bx, bz);
			const int_t lx = bx & 15, lz = bz & 15;
			char lightLine[160];
			std::snprintf(lightLine, sizeof(lightLine), "lc: %d b: %s bl: %d sl: %d rl: %d",
				static_cast<int>(chunk->getTopFilledSegment() + 15), biome != nullptr ? biome->biomeName.c_str() : "?",
				static_cast<int>(chunk->getSavedLightValue(EnumSkyBlock::Block, lx, by, lz)),
				static_cast<int>(chunk->getSavedLightValue(EnumSkyBlock::Sky, lx, by, lz)),
				static_cast<int>(chunk->getBlockLightValue(lx, by, lz, 0)));
			drawString(fontRenderer, lightLine, safeLeft, debugY, 0xe0e0e0);
			debugY += 8;
		}
		char moveLine[96];
		std::snprintf(moveLine, sizeof(moveLine), "ws: %.3f, fs: %.3f, g: %s, fl: %d",
			static_cast<double>(mc->thePlayer->capabilities.walkSpeed),
			static_cast<double>(mc->thePlayer->capabilities.flySpeed),
			mc->thePlayer->onGround ? "true" : "false",
			static_cast<int>(mc->theWorld != nullptr ? mc->theWorld->getHeightValue(bx, bz) : 0));
		drawString(fontRenderer, moveLine, safeLeft, debugY, 0xe0e0e0);
		debugY += 8;
		if (mc->entityRenderer != nullptr && mc->entityRenderer->isShaderActive())
		{
			drawString(fontRenderer, "shader: " + mc->entityRenderer->getShaderGroupName(), safeLeft, debugY, 0xe0e0e0);
			debugY += 8;
		}
	}
#if defined(WII_PLATFORM) || defined(PS2_PLATFORM) || defined(XBOX_PLATFORM)
	drawString(fontRenderer, platformInputDebugLine(), safeLeft, debugY, 0xe0e0e0);
	WorldClient *multiplayerWorld = dynamic_cast<WorldClient *>(mc->theWorld);
	if (multiplayerWorld != nullptr)
	{
		char multiplayerLine[160];
		std::snprintf(multiplayerLine, sizeof(multiplayerLine),
			"MP cache:%zu %zuKB ev:%lu pr:%lu pend:%zu E:%zu/%zu/%zu ep:%lu",
			multiplayerWorld->getDeferredChunkCount(),
			multiplayerWorld->getDeferredChunkBytes() / 1024u,
			(unsigned long)multiplayerWorld->getDeferredChunkEvictions(),
			(unsigned long)multiplayerWorld->getDeferredChunkPromotions(),
			multiplayerWorld->getDeferredPromotionPendingCount(),
			multiplayerWorld->getPendingEntitySpawnCount(),
			multiplayerWorld->getKnownEntityCount(),
			multiplayerWorld->getLoadedEntityList().size(),
			(unsigned long)multiplayerWorld->getDeferredEntityChunkPromotions());
		drawString(fontRenderer, multiplayerLine, safeLeft, debugY + 10, 0xe0e0e0);

		EntityClientPlayerMP *multiplayerPlayer = dynamic_cast<EntityClientPlayerMP *>(mc->thePlayer);
		NetClientHandler *handler = multiplayerPlayer != nullptr ? multiplayerPlayer->sendQueue : nullptr;
		NetworkManager *networkManager = handler != nullptr ? handler->getNetworkManager() : nullptr;
		if (handler != nullptr && networkManager != nullptr)
		{
			char packetLine[112];
			std::snprintf(packetLine, sizeof(packetLine),
				"NET 50+:%lu 50-:%lu 51:%lu q:%zu/%zuKB rxE:%u",
				handler->getPreChunkLoadCount(),
				handler->getPreChunkUnloadCount(),
				handler->getMapChunkCount(),
				networkManager->getReadQueuePacketCount(),
				networkManager->getReadQueueByteLength() / 1024u,
				networkManager->getReceivedEntityPacketCount());
			drawString(fontRenderer, packetLine, safeLeft, debugY + 20, 0xe0e0e0);

			char socketLine[112];
			std::snprintf(socketLine, sizeof(socketLine),
				"TCP rx:%zuKB tx:%zuKB rd:%d wr:%d",
				networkManager->getSocketReceivedByteCount() / 1024u,
				networkManager->getSocketSentByteCount() / 1024u,
				networkManager->isReadThreadActive() ? 1 : 0,
				networkManager->isWriteThreadActive() ? 1 : 0);
			drawString(fontRenderer, socketLine, safeLeft, debugY + 30, 0xe0e0e0);
		}
	}
#endif
#endif
	renderPopMatrix();
}

// Legacy Console Edition save icon: a chest with an arrow dropping into it in
// the top-right corner while the game autosaves. Our autosaves are short, so
// it stays up for a moment afterwards. Nothing is drawn the rest of the time.
void GuiIngame::renderSaveIcon(int_t screenWidth, int_t screenHeight)
{
	constexpr long_t kShowMs = 1600;
	constexpr long_t kDropMs = 800;
	if (World::lastAutosaveMillis <= 0 || mc == nullptr || mc->renderEngine == nullptr)
		return;
	const long_t since = System::currentTimeMillis() - World::lastAutosaveMillis;
	if (since < 0 || since > kShowMs)
		return;

	const HudSafeInsets safe = computeHudSafeInsets(mc, screenWidth, screenHeight, true);
	constexpr int_t size = 24;
	const int_t x = screenWidth - safe.right - size - 4;
	// The arrow drops from above the chest onto its lid, drawn on top of it.
	const int_t chestY = safe.top + 4 + size;
	const int_t arrowY = chestY - size + static_cast<int_t>((since % kDropMs) * (size * 2 / 3) / kDropMs);

	auto drawWhole = [&](int_t qx, int_t qy) {
		Tessellator *tess = &Tessellator::instance;
		tess->startDrawingQuads();
		tess->addVertexWithUV(qx, qy + size, zLevel, 0.0f, 1.0f);
		tess->addVertexWithUV(qx + size, qy + size, zLevel, 1.0f, 1.0f);
		tess->addVertexWithUV(qx + size, qy, zLevel, 1.0f, 0.0f);
		tess->addVertexWithUV(qx, qy, zLevel, 0.0f, 0.0f);
		tess->draw();
	};

	renderEnable(RenderCapability::Blend);
	renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderBindTexture(mc->renderEngine->getTexture("/gui/save_chest.png"));
	drawWhole(x, chestY);
	renderBindTexture(mc->renderEngine->getTexture("/gui/save_arrow.png"));
	drawWhole(x, arrowY);
	renderBindTexture(mc->renderEngine->getTexture("/gui/icons.png"));
}

// Legacy Console Edition "animated character": a small copy of the player in
// the top-left corner while sneaking, sprinting or flying (4J Gui.cpp). It stays
// ~1.5 s after sneaking/sprinting stops and only briefly after flying stops.
// Drawn like the inventory preview; nothing is drawn while it is hidden.
void GuiIngame::renderAnimatedCharacter(int_t screenWidth, int_t screenHeight)
{
	EntityPlayer *player = mc != nullptr ? mc->thePlayer : nullptr;
	if (player == nullptr || RenderManager::instance == nullptr)
		return;

	struct Slot { EntityPlayer *player; long_t visibleUntil; };
	static Slot slots[4] = {};
	Slot *slot = nullptr;
	for (Slot &s : slots)
		if (s.player == player) { slot = &s; break; }
	if (slot == nullptr)
	{
		for (Slot &s : slots)
			if (s.player == nullptr || System::currentTimeMillis() > s.visibleUntil + 60000) { slot = &s; break; }
		if (slot == nullptr)
			slot = &slots[0];
		slot->player = player;
		slot->visibleUntil = 0;
	}

	const long_t now = System::currentTimeMillis();
	const bool flying = player->capabilities.isFlying;
	if (player->isSneaking() || player->isSprinting())
		slot->visibleUntil = now + 1500;
	else if (flying)
		slot->visibleUntil = now + 250;
	if (now > slot->visibleUntil)
		return;

	const HudSafeInsets safe = computeHudSafeInsets(mc, screenWidth, screenHeight, true);
	const float_t baseX = static_cast<float_t>(safe.left + 18);
	const float_t baseY = static_cast<float_t>(safe.top + 32);
	constexpr float_t scale = 12.0f;
	constexpr float_t xd = -40.0f;
	constexpr float_t yd = 10.0f;

	renderClear(RenderClearMask::Depth);
	renderEnable(RenderCapability::DepthTest);
	renderEnable(RenderCapability::RescaleNormal);
	renderEnable(RenderCapability::ColorMaterial);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderPushMatrix();
	renderTranslate(baseX, baseY, 50.0f);
	renderScale(-scale, scale, scale);
	renderRotate(180.0f, 0.0f, 0.0f, 1.0f);

	const float_t savedYawOffset = player->renderYawOffset;
	const float_t savedPrevYawOffset = player->prevRenderYawOffset;
	const float_t savedYaw = player->rotationYaw;
	const float_t savedPrevYaw = player->prevRotationYaw;
	const float_t savedPitch = player->rotationPitch;
	const float_t savedPrevPitch = player->prevRotationPitch;
	const float_t savedYawHead = player->rotationYawHead;
	const float_t savedPrevYawHead = player->prevRotationYawHead;

	renderRotate(135.0f, 0.0f, 1.0f, 0.0f);
	RenderHelper::enableStandardItemLighting();
	renderRotate(-135.0f, 0.0f, 1.0f, 0.0f);
	renderRotate(-static_cast<float_t>(std::atan(yd / 40.0f)) * 20.0f, 1.0f, 0.0f, 0.0f);

	// Fixed three-quarter view with the head held still, as on the consoles.
	const float_t bodyYaw = static_cast<float_t>(std::atan(xd / 40.0f)) * 20.0f;
	player->renderYawOffset = player->prevRenderYawOffset = bodyYaw;
	player->rotationYaw = player->prevRotationYaw = bodyYaw;
	player->rotationYawHead = player->prevRotationYawHead = bodyYaw;
	player->rotationPitch = player->prevRotationPitch = -static_cast<float_t>(std::atan(yd / 40.0f)) * 20.0f;

	renderTranslate(0.0f, player->yOffset, 0.0f);
	const float_t savedViewY = RenderManager::instance->playerViewY;
	RenderManager::instance->playerViewY = 180.0f;
	// This can run before the first world frame has cached the viewer (just after joining), so
	// make sure the name-tag distance check sees the live player and never a stale pointer.
	if (RenderManager::instance->livingPlayer == nullptr)
		RenderManager::instance->livingPlayer = player;
	// Model only: renderEntityWithPosYaw would also draw the ground shadow (and
	// fire) from the player's world position, which landed on the hotbar as a
	// dark, flickering gradient in dark places and while flying low.
	const float_t savedBrightness = player->entityBrightness;
	player->entityBrightness = 1.0f;
	if (Render *render = RenderManager::instance->getEntityRenderObject(player))
		render->doRender(player, 0.0, 0.0, 0.0, 0.0f, 1.0f);
	player->entityBrightness = savedBrightness;
	RenderManager::instance->playerViewY = savedViewY;
	// RenderLiving re-enables the world lightmap unit when it finishes; the
	// hotbar items drawn after us would then be tinted by the light where the
	// player stands (dark in caves, a gradient while flying). The HUD draws with
	// it off.
	OpenGlHelper::setActiveTexture(OpenGlHelper::lightmapTexUnit);
	renderDisable(RenderCapability::Texture2D);
	OpenGlHelper::setActiveTexture(OpenGlHelper::defaultTexUnit);

	player->renderYawOffset = savedYawOffset;
	player->prevRenderYawOffset = savedPrevYawOffset;
	player->rotationYaw = savedYaw;
	player->prevRotationYaw = savedPrevYaw;
	player->rotationPitch = savedPitch;
	player->prevRotationPitch = savedPrevPitch;
	player->rotationYawHead = savedYawHead;
	player->prevRotationYawHead = savedPrevYawHead;

	renderPopMatrix();
	RenderHelper::disableStandardItemLighting();
	renderDisable(RenderCapability::RescaleNormal);
	renderClear(RenderClearMask::Depth);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderBindTexture(mc->renderEngine->getTexture("/gui/icons.png"));
}

void GuiIngame::renderBossHealth()
{
	// Java 1.5.2: the boss renderer (dragon or Wither) refreshes BossStatus every frame it is drawn;
	// the bar fades after 100 HUD frames without a boss.
	if (BossStatus::bossName.empty() || BossStatus::statusBarLength <= 0)
		return;
	--BossStatus::statusBarLength;

	FontRenderer* fontRenderer = mc->fontRenderer;
	ScaledResolution resolution(mc->gameSettings, mc->displayWidth, mc->displayHeight);
	const int_t screenWidth = resolution.getScaledWidth();
	const int_t screenHeight = resolution.getScaledHeight();
	const HudSafeInsets bossSafe = computeHudSafeInsets(mc, screenWidth, screenHeight, true);
	constexpr int_t barWidth = 182;
	const int_t x = screenWidth / 2 - barWidth / 2;
	const int_t filled = static_cast<int_t>(BossStatus::healthScale * static_cast<float>(barWidth + 1));
	const int_t y = 12 + bossSafe.top;

	drawTexturedModalRect(x, y, 0, 74, barWidth, 5);
	if (filled > 0)
		drawTexturedModalRect(x, y, 0, 79, filled, 5);

	const std::string &name = BossStatus::bossName;
	fontRenderer->drawStringWithShadow(name, screenWidth / 2 - fontRenderer->getStringWidth(name) / 2, y - 10, 0xffffff);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderBindTexture(mc->renderEngine->getTexture("/gui/icons.png"));
}

void GuiIngame::renderPlayerStatusHudGeometry(int_t sw, int_t sh, Tessellator *captureTessellator)
{
	auto emitRect = [&](int_t x, int_t y, int_t texX, int_t texY, int_t w, int_t h)
	{
		if (captureTessellator != nullptr)
		{
			appendTexturedModalRect(*captureTessellator, zLevel, x, y, texX, texY, w, h);
			return;
		}
		drawTexturedModalRect(x, y, texX, texY, w, h);
	};

	bool flashHearts = (mc->thePlayer->heartsLife / 3) % 2 == 1;
	if (mc->thePlayer->heartsLife < 10)
		flashHearts = false;
	const int_t health = MathHelper::ceiling_float_int(mc->thePlayer->getHealth());
	const int_t prevHealth = MathHelper::ceiling_float_int(mc->thePlayer->prevHealth);
	const int_t seed = JavaArithmetic::intFromBits(static_cast<uint_t>(updateCounter) * 0x4c627u);
	rand->setSeed(static_cast<long_t>(seed));
	const int_t left = sw / 2 - 91;
	const int_t right = sw / 2 + 91;
	const int_t xpCap = mc->thePlayer->xpBarCap();
	if (mc->thePlayer->isRidingHorse())
	{
		// Java 1.6.4 GuiIngame "jumpBar": on a horse the XP bar becomes the
		// jump charge (icons.png rows 84/89, added to the 1.6.4 data by
		// scripts/port164/add_horse_assets.py). Same place in the Legacy HUD,
		// as the console editions draw it.
		constexpr int_t JUMP_BAR_WIDTH = 182;
		const int_t filled = static_cast<int_t>(mc->thePlayer->getHorseJumpPower() * static_cast<float_t>(JUMP_BAR_WIDTH + 1));
		const int_t barY = sh - 32 + 3;
		emitRect(left, barY, 0, 84, JUMP_BAR_WIDTH, 5);
		if (filled > 0)
			emitRect(left, barY, 0, 89, filled, 5);
	}
	else if (xpCap > 0)
	{
		constexpr int_t XP_BAR_WIDTH = 182;
		const int_t filled = static_cast<int_t>(mc->thePlayer->experience * static_cast<float_t>(XP_BAR_WIDTH + 1));
		const int_t xpY = sh - 32 + 3;
		emitRect(left, xpY, 0, 64, XP_BAR_WIDTH, 5);
		if (filled > 0)
			emitRect(left, xpY, 0, 69, filled, 5);
	}

	// Java 1.6.4 GuiIngame.func_110327_a: the hearts follow the maxHealth attribute (Health Boost) plus the
	// absorption points, ten per row. Each extra row moves up by 10, 9, 8... down to 3 pixels so they
	// overlap instead of climbing the screen, and the armour row (and the air bubbles) sit above the
	// top one. With 20 max health and no absorption this draws exactly the 1.5.2 single row.
	const int_t healthY = sh - 39;
	const AttributeInstance *maxHealthAttr = mc->thePlayer->getEntityAttribute(SharedMonsterAttributes::maxHealth);
	const float_t maxHealth = maxHealthAttr != nullptr ? static_cast<float_t>(maxHealthAttr->getAttributeValue()) : 20.0f;
	const float_t absorption = mc->thePlayer->getAbsorptionAmount();
	const int_t healthRows = MathHelper::ceiling_float_int((maxHealth + absorption) / 2.0f / 10.0f);
	const int_t rowSpacing = std::max<int_t>(10 - (healthRows - 2), 3);
	const int_t armorY = healthY - (healthRows - 1) * rowSpacing - 10;
	float_t absorptionLeft = absorption;
	const int_t armor = mc->thePlayer->getPlayerArmorValue();
	// The regeneration "wave" runs over ceil(max + 5) frames instead of a fixed 25 (= 20 + 5).
	const int_t regenerationHeart = mc->thePlayer->isPotionActive(Potion::regeneration)
		? updateCounter % MathHelper::ceiling_float_int(maxHealth + 5.0f) : -1;
	const bool hardcore = mc->theWorld != nullptr && mc->theWorld->getWorldInfo() != nullptr
		&& mc->theWorld->getWorldInfo()->isHardcoreModeEnabled();

	for (int_t index = 0; index < 10; ++index)
	{
		if (armor > 0)
		{
			const int_t armorX = left + index * 8;
			if (index * 2 + 1 < armor)  emitRect(armorX, armorY, 34, 9, 9, 9);
			if (index * 2 + 1 == armor) emitRect(armorX, armorY, 25, 9, 9, 9);
			if (index * 2 + 1 > armor)  emitRect(armorX, armorY, 16, 9, 9, 9);
		}
	}

	// Java draws the hearts from the last one down to the first, which also fixes the order of the
	// low-health shake rolls (rand is seeded per frame above).
	for (int_t index = MathHelper::ceiling_float_int((maxHealth + absorption) / 2.0f) - 1; index >= 0; --index)
	{
		int_t heartTextureX = 16;
		if (mc->thePlayer->isPotionActive(Potion::poison))
			heartTextureX += 36;
		else if (mc->thePlayer->isPotionActive(Potion::wither))
			heartTextureX += 72;
		const int_t flash = flashHearts ? 1 : 0;
		const int_t row = MathHelper::ceiling_float_int(static_cast<float_t>(index + 1) / 10.0f) - 1;
		const int_t hx = left + index % 10 * 8;
		int_t hy = healthY - row * rowSpacing;
		if (health <= 4)
			hy += rand->nextInt(2);
		if (index == regenerationHeart)
			hy -= 2;
		const int_t hardcoreRow = hardcore ? 5 : 0;

		emitRect(hx, hy, 16 + flash * 9, 9 * hardcoreRow, 9, 9);
		if (flashHearts)
		{
			if (index * 2 + 1 < prevHealth)  emitRect(hx, hy, heartTextureX + 54, 9 * hardcoreRow, 9, 9);
			if (index * 2 + 1 == prevHealth) emitRect(hx, hy, heartTextureX + 63, 9 * hardcoreRow, 9, 9);
		}

		if (absorptionLeft > 0.0f)
		{
			// Yellow absorption hearts (icons.png u 160/169, from the 1.6.4 sheet; see
			// scripts/port164/add_horse_assets.py). They fill the top slots; an odd amount puts the half
			// heart on the last one. Poison/wither variants land on empty cells, as in Java.
			if (absorptionLeft == absorption && std::fmod(absorption, 2.0f) == 1.0f)
				emitRect(hx, hy, heartTextureX + 153, 9 * hardcoreRow, 9, 9);
			else
				emitRect(hx, hy, heartTextureX + 144, 9 * hardcoreRow, 9, 9);
			absorptionLeft -= 2.0f;
		}
		else
		{
			if (index * 2 + 1 < health)  emitRect(hx, hy, heartTextureX + 36, 9 * hardcoreRow, 9, 9);
			if (index * 2 + 1 == health) emitRect(hx, hy, heartTextureX + 45, 9 * hardcoreRow, 9, 9);
		}
	}

	// Java 1.6.4 GuiIngame.func_110327_a: riding anything hides the food bar;
	// riding something alive (horse, pig...) shows its hearts there instead, in
	// rows of 10, up to 30 hearts (icons.png u=52/88/97, v=9).
	Entity *mount = mc->thePlayer->ridingEntity;
	EntityLivingBase *livingMount = EntityLivingBase::asLivingBase(mount);
	if (livingMount != nullptr)
	{
		const int_t mountHealth = static_cast<int_t>(std::ceil(static_cast<double>(livingMount->getHealth())));
		int_t heartsLeft = static_cast<int_t>(livingMount->getMaxHealth() + 0.5f) / 2;
		if (heartsLeft > 30)
			heartsLeft = 30;
		int_t rowY = healthY;
		for (int_t rowBase = 0; heartsLeft > 0; rowBase += 20)
		{
			const int_t inRow = std::min<int_t>(heartsLeft, 10);
			heartsLeft -= inRow;
			for (int_t index = 0; index < inRow; ++index)
			{
				const int_t mx = right - index * 8 - 9;
				// Java's flash flag here (var6) is always false.
				emitRect(mx, rowY, 52, 9, 9, 9);
				if (index * 2 + 1 + rowBase < mountHealth)  emitRect(mx, rowY, 52 + 36, 9, 9, 9);
				if (index * 2 + 1 + rowBase == mountHealth) emitRect(mx, rowY, 52 + 45, 9, 9, 9);
			}
			rowY -= 10;
		}
	}

	FoodStats *foodStats = mc->thePlayer->getFoodStats();
	const int_t foodLevel = foodStats != nullptr ? foodStats->getFoodLevel() : 20;
	const float_t saturation = foodStats != nullptr ? foodStats->getSaturationLevel() : 5.0f;
	for (int_t index = 0; mount == nullptr && index < 10; ++index)
	{
		int_t fy = healthY;
		int_t foodTextureX = 16;
		int_t backgroundOffset = 0;
		if (mc->thePlayer->isPotionActive(Potion::hunger))
		{
			foodTextureX += 36;
			backgroundOffset = 13;
		}
		if (saturation <= 0.0f && updateCounter % (foodLevel * 3 + 1) == 0)
			fy = healthY + (rand->nextInt(3) - 1);
		const int_t fx = right - index * 8 - 9;
		emitRect(fx, fy, 16 + backgroundOffset * 9, 27, 9, 9);
		if (index * 2 + 1 < foodLevel)  emitRect(fx, fy, foodTextureX + 36, 27, 9, 9);
		if (index * 2 + 1 == foodLevel) emitRect(fx, fy, foodTextureX + 45, 27, 9, 9);
	}

	if (mc->thePlayer->isInsideOfMaterial(Material::water))
	{
		const int_t air = mc->thePlayer->getAir();
		const int_t full = JavaArithmetic::floatToInt(std::ceil((static_cast<float_t>(air - 2) * 10.0f) / 300.0f));
		const int_t empty = JavaArithmetic::floatToInt(std::ceil((static_cast<float_t>(air) * 10.0f) / 300.0f)) - full;
		for (int_t index = 0; index < full + empty; ++index)
		{
			const int_t ax = right - index * 8 - 9;
			if (index < full)
				emitRect(ax, armorY, 16, 18, 9, 9);
			else
				emitRect(ax, armorY, 25, 18, 9, 9);
		}
	}
}

void GuiIngame::renderPlayerStatusHudUncached(int_t sw, int_t sh)
{
#if PLATFORM_XBOX
	// Hearts, armour, food, air and the XP bar share the icons texture and
	// state: one batch instead of one draw per 9x9 icon (40-50 a frame).
	Tessellator &tessellator = Tessellator::instance;
	tessellator.startDrawingQuads();
	renderPlayerStatusHudGeometry(sw, sh, &tessellator);
	tessellator.draw();
#else
	renderPlayerStatusHudGeometry(sw, sh, nullptr);
#endif
}

#if PLATFORM_PC_LEGACY
void GuiIngame::pcLegacyEnsureHudCacheLists(int_t sw, int_t sh)
{
#if PC_LEGACY_HUD_DISPLAY_LIST_CACHE
	if (pcLegacyHudDisplayLists == 0)
		pcLegacyHudDisplayLists = GLAllocation::generateDisplayLists(3);

	if (pcLegacyHudWidth != sw || pcLegacyHudHeight != sh)
	{
		pcLegacyHudWidth = sw;
		pcLegacyHudHeight = sh;
		pcLegacyHotbarValid = false;
		pcLegacyCrosshairValid = false;
		pcLegacyStatusValid = false;
	}
#else
	(void)sw;
	(void)sh;
#endif
}

void GuiIngame::pcLegacyRenderHotbarFrame(int_t sw, int_t sh, int_t currentItem)
{
#if PC_LEGACY_HUD_DISPLAY_LIST_CACHE
	pcLegacyEnsureHudCacheLists(sw, sh);
	if (pcLegacyHudDisplayLists != 0)
	{
		if (!pcLegacyHotbarValid || pcLegacyHotbarItem != currentItem)
		{
			pcLegacyHotbarItem = currentItem;
			renderBeginDisplayList(pcLegacyHudDisplayLists);
			zLevel = -90.0f;
			drawTexturedModalRect(sw / 2 - 91, sh - 22, 0, 0, 182, 22);
			drawTexturedModalRect((sw / 2 - 91 - 1) + currentItem * 20, sh - 23, 0, 22, 24, 22);
			renderEndDisplayList();
			pcLegacyHotbarValid = true;
		}
		renderCallDisplayList(pcLegacyHudDisplayLists);
		return;
	}
#endif
	zLevel = -90.0f;
	drawTexturedModalRect(sw / 2 - 91, sh - 22, 0, 0, 182, 22);
	drawTexturedModalRect((sw / 2 - 91 - 1) + currentItem * 20, sh - 23, 0, 22, 24, 22);
}

void GuiIngame::pcLegacyRenderCrosshair(int_t sw, int_t sh)
{
#if PC_LEGACY_HUD_DISPLAY_LIST_CACHE
	pcLegacyEnsureHudCacheLists(sw, sh);
	if (pcLegacyHudDisplayLists != 0)
	{
		if (!pcLegacyCrosshairValid)
		{
			renderBeginDisplayList(pcLegacyHudDisplayLists + 1);
			drawTexturedModalRect(sw / 2 - 7, sh / 2 - 7, 0, 0, 16, 16);
			renderEndDisplayList();
			pcLegacyCrosshairValid = true;
		}
		renderCallDisplayList(pcLegacyHudDisplayLists + 1);
		return;
	}
#endif
	drawTexturedModalRect(sw / 2 - 7, sh / 2 - 7, 0, 0, 16, 16);
}

void GuiIngame::pcLegacyRenderPlayerStatusHud(int_t sw, int_t sh)
{
#if PC_LEGACY_HUD_DISPLAY_LIST_CACHE
	const PcLegacyHudStatusState state = makeHudStatusState(mc);

	// The cache key does not know mounts (jump bar, mount hearts): draw live
	// while riding.
	if (pcLegacyCanCacheHudStatus(state) && mc->thePlayer->ridingEntity == nullptr)
	{
		pcLegacyEnsureHudCacheLists(sw, sh);
		const unsigned long long signature = static_cast<unsigned long long>(pcLegacyHudStatusSignature(state));
		if (pcLegacyHudDisplayLists != 0)
		{
			if (!pcLegacyStatusValid || pcLegacyStatusSignature != signature)
			{
				pcLegacyStatusSignature = signature;
				renderBeginDisplayList(pcLegacyHudDisplayLists + 2);
				renderPlayerStatusHudUncached(sw, sh);
				renderEndDisplayList();
				pcLegacyStatusValid = true;
			}
			renderCallDisplayList(pcLegacyHudDisplayLists + 2);
			return;
		}
	}
	else
	{
		pcLegacyStatusValid = false;
	}
#endif
	renderPlayerStatusHudUncached(sw, sh);
}
#endif

#ifdef PS2_PLATFORM
void GuiIngame::ps2RenderHotbarFrame(int_t sw, int_t sh, int_t currentItem)
{
	if (mc != nullptr && mc->isSplitScreenActive())
	{
		zLevel = -90.0f;
		drawTexturedModalRect(sw / 2 - 91, sh - 22, 0, 0, 182, 22);
		drawTexturedModalRect((sw / 2 - 91 - 1) + currentItem * 20, sh - 23, 0, 22, 24, 22);
		return;
	}

	Ps2HudCache &cache = *ps2HudCache;
	const bool needsCompile = !cache.hotbarValid || cache.hotbarWidth != sw ||
		cache.hotbarHeight != sh || cache.hotbarItem != currentItem;
	if (needsCompile)
	{
		Tessellator &tessellator = Tessellator::instance;
		zLevel = -90.0f;
		tessellator.startDrawingQuads();
		appendTexturedModalRect(tessellator, zLevel, sw / 2 - 91, sh - 22, 0, 0, 182, 22);
		appendTexturedModalRect(tessellator, zLevel,
			(sw / 2 - 91 - 1) + currentItem * 20, sh - 23, 0, 22, 24, 22);
		cache.hotbarValid = tessellator.finishStaticMesh(cache.hotbar);
		if (cache.hotbarValid)
		{
			cache.hotbarWidth = sw;
			cache.hotbarHeight = sh;
			cache.hotbarItem = currentItem;
		}
	}

	if (cache.hotbarValid && renderStaticMeshDraw(cache.hotbar))
		return;

	cache.hotbarValid = false;
	zLevel = -90.0f;
	drawTexturedModalRect(sw / 2 - 91, sh - 22, 0, 0, 182, 22);
	drawTexturedModalRect((sw / 2 - 91 - 1) + currentItem * 20, sh - 23, 0, 22, 24, 22);
}

void GuiIngame::ps2RenderCrosshair(int_t sw, int_t sh)
{
	if (mc != nullptr && mc->isSplitScreenActive())
	{
		zLevel = -90.0f;
		drawTexturedModalRect(sw / 2 - 7, sh / 2 - 7, 0, 0, 16, 16);
		return;
	}

	Ps2HudCache &cache = *ps2HudCache;
	const bool needsCompile = !cache.crosshairValid || cache.crosshairWidth != sw || cache.crosshairHeight != sh;
	if (needsCompile)
	{
		Tessellator &tessellator = Tessellator::instance;
		zLevel = -90.0f;
		tessellator.startDrawingQuads();
		appendTexturedModalRect(tessellator, zLevel, sw / 2 - 7, sh / 2 - 7, 0, 0, 16, 16);
		cache.crosshairValid = tessellator.finishStaticMesh(cache.crosshair);
		if (cache.crosshairValid)
		{
			cache.crosshairWidth = sw;
			cache.crosshairHeight = sh;
		}
	}

	if (cache.crosshairValid && renderStaticMeshDraw(cache.crosshair))
		return;

	cache.crosshairValid = false;
	zLevel = -90.0f;
	drawTexturedModalRect(sw / 2 - 7, sh / 2 - 7, 0, 0, 16, 16);
}

void GuiIngame::ps2RenderPlayerStatusHud(int_t sw, int_t sh)
{
	if (mc != nullptr && mc->isSplitScreenActive())
	{
		renderPlayerStatusHudUncached(sw, sh);
		return;
	}

	Ps2HudCache &cache = *ps2HudCache;
	const PcLegacyHudStatusState state = makeHudStatusState(mc);
	// The cache key does not know mounts (jump bar, mount hearts).
	if (!pcLegacyCanCacheHudStatus(state) || mc->thePlayer->ridingEntity != nullptr)
	{
		cache.statusValid = false;
		renderPlayerStatusHudUncached(sw, sh);
		return;
	}

	const unsigned long long signature = static_cast<unsigned long long>(pcLegacyHudStatusSignature(state));
	const bool needsCompile = !cache.statusValid || cache.statusWidth != sw || cache.statusHeight != sh ||
		cache.statusSignature != signature;
	if (needsCompile)
	{
		Tessellator &tessellator = Tessellator::instance;
		zLevel = -90.0f;
		tessellator.startDrawingQuads();
		renderPlayerStatusHudGeometry(sw, sh, &tessellator);
		cache.statusValid = tessellator.finishStaticMesh(cache.status);
		if (cache.statusValid)
		{
			cache.statusWidth = sw;
			cache.statusHeight = sh;
			cache.statusSignature = signature;
		}
	}

	if (cache.statusValid && renderStaticMeshDraw(cache.status))
		return;

	cache.statusValid = false;
	renderPlayerStatusHudUncached(sw, sh);
}
#endif

void GuiIngame::renderGameOverlay(float_t partialTick, bool showDebug, int_t mouseX, int_t mouseY)
{
	ScaledResolution sr(mc->gameSettings, mc->displayWidth, mc->displayHeight);
	int_t sw = sr.getScaledWidth();
	int_t sh = sr.getScaledHeight();
	FontRenderer *fr = mc->fontRenderer;

	mc->entityRenderer->setupOverlayRendering();
	resetOverlayGLState();

	// Legacy Look has no vignette, as on the console editions (and it saves a
	// blended full-screen quad every frame).
	// OptiFine 1.7.10 Config.isVignetteEnabled: Default follows Fancy graphics, Fast never, Fancy always.
	const int_t vignette = mc->gameSettings->ofVignette;
	if ((vignette == 0 ? Minecraft::isFancyGraphicsEnabled() : vignette == 2)
#if PLATFORM_XBOX || PLATFORM_PS2
		&& !mc->gameSettings->legacyLook
#endif
		)
		renderVignette(mc->thePlayer->getEntityBrightness(partialTick), sw, sh);

	ItemStack *helmet = mc->thePlayer->inventory->armorItemInSlot(3);
	if (!mc->gameSettings->thirdPersonView && helmet != nullptr && helmet->itemID == Block::pumpkin->blockID)
	{
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
		// 10-12: "super lag" with a pumpkin on the head, nothing clear in the
		// log. Every 5 s with the overlay up, say what it costs on the CPU;
		// next to xbox.perf present= (GPU wait) that tells CPU from fill rate.
		static long_t s_pumpkinLogNs = 0;
		const long_t pumpkinT0 = System::nanoTime();
		renderPumpkinBlur(sw, sh);
		const long_t pumpkinNow = System::nanoTime();
		if (pumpkinNow - s_pumpkinLogNs > 5000000000LL)
		{
			s_pumpkinLogNs = pumpkinNow;
			MC_LOG_INFO("xbox.hud", "pumpkin overlay %.2fms cpu (%dx%d)\n",
			            static_cast<double>(pumpkinNow - pumpkinT0) / 1.0e6, static_cast<int>(sw), static_cast<int>(sh));
		}
#else
		renderPumpkinBlur(sw, sh);
#endif
	}

	float_t portalIntensity = mc->thePlayer->prevTimeInPortal
	    + (mc->thePlayer->timeInPortal - mc->thePlayer->prevTimeInPortal) * partialTick;
	if (!mc->thePlayer->isPotionActive(Potion::confusion) && portalIntensity > 0.0f)
		renderPortalOverlay(portalIntensity, sw, sh);

	// Las entidades pueden dejar GL_BLEND, GL_COLOR, matriz de textura o blend func
	// en un estado no apto para 2D. Reiniciar aca evita hotbar verde/transparente.
	resetOverlayGLState();

#if PLATFORM_XBOX || PLATFORM_PS2
	// Menus (pause, death, inventory, crafting...) sit over the hotbar,
	// hearts and food, and only their dimmed edges showed around them. Like
	// the console editions, the HUD is hidden while a menu is open; chat is
	// the exception, it is typed over the game.
	if (mc->currentScreen != nullptr && dynamic_cast<GuiChat *>(mc->currentScreen) == nullptr)
	{
		// Leave the GL state as the normal end of the overlay does. Returning
		// without it on PS2 left texturing off and the 2D queue unflushed, so
		// the inventory drew as plain white panels (user 02-12-2026).
		finishOverlayGLState();
		return;
	}
#endif

	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderBindTexture(mc->renderEngine->getTexture("/gui/gui.png"));
	InventoryPlayer *inv = mc->thePlayer->inventory;
	const bool isSplit = mc->isSplitScreenActive();
	const HudSafeInsets hudSafe = computeHudSafeInsets(mc, sw, sh, true);
	const int_t hudBottomInset = mc->gameSettings->legacyUI ? legacyHudBottomInset(isSplit) : 0;
	const int_t hudHeight = sh - hudSafe.bottom - hudBottomInset;
#if PLATFORM_PC_LEGACY
	pcLegacyRenderHotbarFrame(sw, hudHeight, inv->currentItem);
#elif defined(PS2_PLATFORM)
	ps2RenderHotbarFrame(sw, hudHeight, inv->currentItem);
#else
	zLevel = -90.0f;
	drawTexturedModalRect(sw / 2 - 91, hudHeight - 22, 0,  0, 182, 22);
	drawTexturedModalRect((sw / 2 - 91 - 1) + inv->currentItem * 20, hudHeight - 22 - 1, 0, 22, 24, 22);
#endif
	// 1.16.5 IngameGui.renderHotbar: offhand frame left of the hotbar, only
	// while it holds something. 1.5.2 gui.png has no offhand frame, so build
	// one from the hotbar's first cell and its right border column.
	if (inv->offhandInventory != nullptr)
	{
		zLevel = -90.0f;
		drawTexturedModalRect(sw / 2 - 91 - 29, hudHeight - 22, 0, 0, 21, 22);
		drawTexturedModalRect(sw / 2 - 91 - 29 + 21, hudHeight - 22, 181, 0, 1, 22);
	}

	if (!showDebug)
	{
		renderBindTexture(mc->renderEngine->getTexture("/gui/icons.png"));
		renderEnable(RenderCapability::Blend);
		renderBlendFunc(RenderBlendFactor::OneMinusDstColor, RenderBlendFactor::OneMinusSrcColor);
#if PLATFORM_PC_LEGACY
		pcLegacyRenderCrosshair(sw, sh);
#elif defined(PS2_PLATFORM)
		ps2RenderCrosshair(sw, sh);
#else
		drawTexturedModalRect(sw / 2 - 7, sh / 2 - 7, 0, 0, 16, 16);
#endif
		renderDisable(RenderCapability::Blend);
		renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	}

	renderBossHealth();
	renderSaveIcon(sw, sh);
	// Opcion "Muneco animado" (LCE paper doll). Se corta aqui para evitar el
	// setup de slot y guardado de rotaciones cuando esta apagado.
	if (mc->gameSettings->animatedCharacter)
		renderAnimatedCharacter(sw, sh);

	// [FIX DEFENSIVO] Verificación contra nullptr en mc->playerController antes de consultar shouldDrawHUD()
	if (mc->playerController != nullptr && mc->playerController->shouldDrawHUD())
	{
#if PLATFORM_PC_LEGACY
		pcLegacyRenderPlayerStatusHud(sw, hudHeight);
#elif defined(PS2_PLATFORM)
		ps2RenderPlayerStatusHud(sw, hudHeight);
#else
		renderPlayerStatusHudUncached(sw, hudHeight);
#endif
	}

	renderDisable(RenderCapability::Blend);
	renderEnable(RenderCapability::RescaleNormal);
#if PLATFORM_PROFILE_RENDER_PHASES
	const std::uint32_t cycHudItems = platformProfileRenderPhaseBegin();
#endif
	RenderHelper::enableGUIStandardItemLighting();
	for (int_t l1 = 0; l1 < 9; l1++)
	{
		int_t ix = (sw / 2 - 90) + l1 * 20 + 2;
		int_t iy = hudHeight - 16 - 3;
		renderInventorySlot(l1, ix, iy, partialTick);
	}
	if (inv->offhandInventory != nullptr)
	{
		const int_t ox = sw / 2 - 91 - 26;
		const int_t oy = hudHeight - 16 - 3;
		itemRenderer->renderItemIntoGUI(mc->fontRenderer, mc->renderEngine, inv->offhandInventory, ox, oy);
		itemRenderer->renderItemOverlayIntoGUI(mc->fontRenderer, mc->renderEngine, inv->offhandInventory, ox, oy);
		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
	}
	RenderHelper::disableStandardItemLighting();
#if PLATFORM_PROFILE_RENDER_PHASES
	platformProfileRenderPhaseEnd(cycHudItems, PlatformRenderPhase::HudItems);
#endif
	renderDisable(RenderCapability::RescaleNormal);

	if (mc->thePlayer->getSleepTimer() > 0)
	{
		renderDisable(RenderCapability::DepthTest);
		renderDisable(RenderCapability::AlphaTest);
		int_t sleepT = mc->thePlayer->getSleepTimer();
		float_t f3 = (float_t)sleepT / 100.0f;
		if (f3 > 1.0f) f3 = 1.0f - (float_t)(sleepT - 100) / 10.0f;
		int_t sleepColor = JavaArithmetic::intShl((int_t)(220.0f * f3), 24) | 0x101020;
		drawRect(0, 0, sw, sh, sleepColor);
		renderEnable(RenderCapability::AlphaTest);
		renderEnable(RenderCapability::DepthTest);
	}

	// [FIX DEFENSIVO] Verificación contra nullptr en mc->playerController
	// Java 1.6.4: no level number while the jump bar is up (riding a horse).
	if (mc->playerController != nullptr && mc->playerController->func_35642_f() && mc->thePlayer->experienceLevel > 0 &&
	    !mc->thePlayer->isRidingHorse())
	{
		const std::string level = std::to_string(mc->thePlayer->experienceLevel);
		const int_t color = 0x80ff20;
		const int_t x = (sw - fr->getStringWidth(level)) / 2;
		const int_t y = hudHeight - 35;
		fr->drawString(level, x + 1, y, 0);
		fr->drawString(level, x - 1, y, 0);
		fr->drawString(level, x, y + 1, 0);
		fr->drawString(level, x, y - 1, 0);
		fr->drawString(level, x, y, color);
	}

	const int_t cornerX = std::max<int_t>(kHudCornerBaseX, hudSafe.left);
	const int_t cornerY = std::max<int_t>(kHudCornerBaseY, hudSafe.top);
	if (mc->gameSettings->showFps && !mc->gameSettings->showDebugInfo)
		renderFpsOverlay(fr, cornerX, cornerY);
	if (mc->gameSettings->showCoordinates && !mc->gameSettings->showDebugInfo)
		renderCoordinatesOverlay(fr, cornerX, mc->gameSettings->showFps ? cornerY + 10 : cornerY);
	if (mc->gameSettings->showDebugInfo)
		renderDebugOverlay(fr, sw, sh);

	if (recordPlayingUpFor > 0)
	{
		float_t f2 = (float_t)recordPlayingUpFor - partialTick;
		// Java 1.6.4: fade over 255 (not 256) and stop drawing below alpha 8
		// (the font treats a near-zero alpha as opaque), 68 px above the bottom
		// instead of 48 so it clears the jump bar, the mount's hearts and the
		// item name.
		int_t alpha = (int_t)((f2 * 255.0f) / 20.0f);
		if (alpha > 255) alpha = 255;
		if (alpha > 8)
		{
			renderPushMatrix();
			renderTranslate((float_t)(sw / 2), (float_t)(hudHeight - 68), 0.0f);
			renderEnable(RenderCapability::Blend);
			renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
			int_t color = 0xffffff;
			if (field_22065_l)
				color = hsbToRgb(f2 / 50.0f, 0.7f, 0.6f) & 0xffffff;
			fr->drawString(recordPlaying, -fr->getStringWidth(recordPlaying) / 2, -4, JavaArithmetic::intAdd(color, JavaArithmetic::intShl(alpha, 24) & static_cast<int_t>(0xff000000u)));
			renderDisable(RenderCapability::Blend);
			renderPopMatrix();
		}
	}

	const int highlightPlayerIdx = (mc->inPlayer2Context()) ? 1 : 0;
	if (mc->gameSettings != nullptr && mc->gameSettings->heldItemTooltips)
	{
		if (remainingHighlightTicks[highlightPlayerIdx] > 0 && highlightingItemStack[highlightPlayerIdx] != nullptr)
		{
			std::string name = highlightingItemStack[highlightPlayerIdx]->getDisplayName();
			int_t alpha = static_cast<int_t>(static_cast<float>(remainingHighlightTicks[highlightPlayerIdx]) * 256.0f / 10.0f);
			if (alpha > 255)
				alpha = 255;
			if (alpha > 0)
			{
				int_t y = hudHeight - 59;
				if (mc->playerController != nullptr && !mc->playerController->shouldDrawHUD())
					y += 14;
				renderPushMatrix();
				renderEnable(RenderCapability::Blend);
				renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
				int_t color = 0xffffff;
				const int_t rarityColor = highlightingItemStack[highlightPlayerIdx]->getRarity().nameColor & 15;
				if (rarityColor == 14) color = 0xffff55;
				else if (rarityColor == 11) color = 0x55ffff;
				else if (rarityColor == 13) color = 0xff55ff;
				if (highlightingItemStack[highlightPlayerIdx]->hasDisplayName())
					name = std::string("\xc2\xa7o") + name + "\xc2\xa7r";
				fr->drawStringWithShadow(name, (sw - fr->getStringWidth(name)) / 2, y, JavaArithmetic::intAdd(color, JavaArithmetic::intShl(alpha, 24)));
				renderDisable(RenderCapability::Blend);
				renderPopMatrix();
			}
		}
	}

	if (mc->theWorld != nullptr && mc->theWorld->getScoreboard() != nullptr)
	{
		ScoreObjective *sidebarObj = mc->theWorld->getScoreboard()->getObjectiveInDisplaySlot(Scoreboard::DISPLAY_SLOT_SIDEBAR);
		if (sidebarObj != nullptr)
			renderScoreboard(sidebarObj, sw, sh, hudSafe.right, hudSafe.top, hudHeight, fr);
	}

	int_t chatLines = 10;
	bool chatOpen = false;
	if (dynamic_cast<GuiChat *>(mc->currentScreen) != nullptr)
	{
		chatLines = 20;
		chatOpen = true;
	}

#if PLATFORM_PROFILE_RENDER_PHASES
	const std::uint32_t cycHudText = platformProfileRenderPhaseBegin();
#endif
	renderEnable(RenderCapability::Blend);
	renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
	renderDisable(RenderCapability::AlphaTest);
	renderPushMatrix();
	// Anchored to hudHeight, not sh: the Legacy HUD lifts the hotbar and the
	// status bars by legacyHudBottomInset(), and the chat has to keep sitting
	// above them rather than on top of the hearts.
	renderTranslate(0.0f, (float_t)(hudHeight - 48), 0.0f);
	for (int_t i5 = 0; i5 + chatScroll < (int_t)chatMessageList.size() && i5 < chatLines; i5++)
	{
		ChatLine *line = chatMessageList[i5 + chatScroll];
		if (line->updateCounter >= 200 && !chatOpen) continue;
		float d = static_cast<float>(line->updateCounter) / 200.0f;
		d = 1.0f - d;
		d *= 10.0f;
		if (d < 0.0f) d = 0.0f;
		if (d > 1.0f) d = 1.0f;
		d *= d;
		int_t msgAlpha = static_cast<int_t>(255.0f * d);
		if (chatOpen) msgAlpha = 255;
		if (msgAlpha > 0)
		{
			int_t cx = std::max<int_t>(2, hudSafe.left);
			int_t chatW = std::min<int_t>(320, std::max<int_t>(60, sw - cx - hudSafe.right));
			int_t cy = -i5 * 9;
			drawRect(cx, cy - 1, cx + chatW, cy + 8, JavaArithmetic::intShl(msgAlpha / 2, 24));
			renderEnable(RenderCapability::Blend);
			fr->drawStringWithShadow(line->message, cx, cy, JavaArithmetic::intAdd(0xffffff, JavaArithmetic::intShl(msgAlpha, 24)));
		}
	}
	renderPopMatrix();

	Scoreboard *hudBoard = (mc->theWorld != nullptr) ? mc->theWorld->getScoreboard() : nullptr;
	ScoreObjective *listObj = (hudBoard != nullptr) ? hudBoard->getObjectiveInDisplaySlot(Scoreboard::DISPLAY_SLOT_LIST) : nullptr;
	EntityClientPlayerMP *clientPlayer = dynamic_cast<EntityClientPlayerMP *>(mc->thePlayer);
	if (clientPlayer != nullptr && mc->gameSettings->keyBindPlayerList != nullptr &&
	    mc->gameSettings->keyBindPlayerList->pressed && clientPlayer->sendQueue != nullptr)
	{
		NetClientHandler *handler = clientPlayer->sendQueue;
		const std::vector<GuiPlayerInfo *> &players = handler->getPlayerNames();
		const int_t maxPlayers = std::max(1, handler->currentServerMaxPlayers);
		int_t columns = 1;
		int_t rows = maxPlayers;
		while (rows > 20)
		{
			++columns;
			rows = (maxPlayers + columns - 1) / columns;
		}

		int_t columnWidth = 300 / columns;
		if (columnWidth > 150)
			columnWidth = 150;
		const int_t left = (sw - columns * columnWidth) / 2;
		const int_t top = 10 + hudSafe.top;
		drawRect(left - 1, top - 1, left + columnWidth * columns, top + 9 * rows, 0x80000000);

		for (int_t index = 0; index < maxPlayers; ++index)
		{
			const int_t x = left + (index % columns) * columnWidth;
			const int_t y = top + (index / columns) * 9;
			drawRect(x, y, x + columnWidth - 1, y + 8, 0x20ffffff);
			renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
			renderEnable(RenderCapability::AlphaTest);

			if (index < (int_t)players.size() && players[index] != nullptr)
			{
				GuiPlayerInfo *info = players[index];
				ScorePlayerTeam *team = (hudBoard != nullptr) ? hudBoard->getPlayersTeam(info->name) : nullptr;
				const std::string displayName = ScorePlayerTeam::formatPlayerName(team, info->name);
				fr->drawStringWithShadow(displayName, x, y, 0xffffff);
				if (listObj != nullptr && hudBoard != nullptr)
				{
					const int_t scoreMinX = x + fr->getStringWidth(displayName) + 5;
					const int_t scoreMaxX = x + columnWidth - 12 - 5;
					if (scoreMaxX - scoreMinX > 5)
					{
						Score *sc = hudBoard->getValueFromObjective(info->name, listObj);
						const std::string scoreStr = std::string("\xc2\xa7" "e") + std::to_string(sc->getScorePoints());
						fr->drawStringWithShadow(scoreStr, scoreMaxX - fr->getStringWidth(scoreStr), y, 0xffffff);
					}
				}
				renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
				renderBindTexture(mc->renderEngine->getTexture("/gui/icons.png"));
				int_t pingIcon = 0;
				if (info->responseTime < 0) pingIcon = 5;
				else if (info->responseTime < 150) pingIcon = 0;
				else if (info->responseTime < 300) pingIcon = 1;
				else if (info->responseTime < 600) pingIcon = 2;
				else if (info->responseTime < 1000) pingIcon = 3;
				else pingIcon = 4;

				zLevel += 100.0f;
				drawTexturedModalRect(x + columnWidth - 12, y, 0, 176 + pingIcon * 8, 10, 8);
				zLevel -= 100.0f;
			}
		}
	}
	else if (clientPlayer == nullptr && mc->gameSettings->keyBindPlayerList != nullptr &&
	         mc->gameSettings->keyBindPlayerList->pressed && mc->theWorld != nullptr &&
	         (mc->isSplitScreenActive() || listObj != nullptr))
	{
		const auto &localPlayers = mc->theWorld->playerEntities;
		const int_t count = std::max<int_t>(1, static_cast<int_t>(localPlayers.size()));
		const int_t columnWidth = std::min<int_t>(150, sw - hudSafe.left - hudSafe.right - 8);
		const int_t left = (sw - columnWidth) / 2;
		const int_t top = 10 + hudSafe.top;
		drawRect(left - 1, top - 1, left + columnWidth, top + 9 * count, 0x80000000);
		for (int_t idx = 0; idx < static_cast<int_t>(localPlayers.size()); ++idx)
		{
			EntityPlayer *p = localPlayers[static_cast<std::size_t>(idx)];
			if (p == nullptr)
				continue;
			const int_t y = top + idx * 9;
			drawRect(left, y, left + columnWidth - 1, y + 8, 0x20ffffff);
			renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
			renderEnable(RenderCapability::AlphaTest);
			ScorePlayerTeam *team = (hudBoard != nullptr) ? hudBoard->getPlayersTeam(p->username) : nullptr;
			const std::string displayName = ScorePlayerTeam::formatPlayerName(team, p->username);
			fr->drawStringWithShadow(displayName, left + 2, y, 0xffffff);
			if (listObj != nullptr && hudBoard != nullptr)
			{
				Score *sc = hudBoard->getValueFromObjective(p->username, listObj);
				const std::string scoreStr = std::string("\xc2\xa7" "e") + std::to_string(sc->getScorePoints());
				fr->drawStringWithShadow(scoreStr, left + columnWidth - 4 - fr->getStringWidth(scoreStr), y, 0xffffff);
			}
		}
	}

#if PLATFORM_PROFILE_RENDER_PHASES
	platformProfileRenderPhaseEnd(cycHudText, PlatformRenderPhase::HudText);
	const std::uint32_t cycHudHints = platformProfileRenderPhaseBegin();
#endif
	LegacyControlTooltipHud::render(mc, sw, sh);
	if (!mc->isSplitScreenActive())
		LegacyTipHud::render(mc, sw, sh);
#if PLATFORM_PROFILE_RENDER_PHASES
	platformProfileRenderPhaseEnd(cycHudHints, PlatformRenderPhase::HudHints);
#endif
	ModManager::getInstance().onRenderGameOverlay(this, sw, sh, partialTick);
	finishOverlayGLState();
}

void GuiIngame::renderScoreboard(ScoreObjective *objective, int_t sw, int_t sh, int_t safeRight, int_t safeTop, int_t hudHeight, FontRenderer *fr)
{
	if (objective == nullptr || fr == nullptr)
		return;
	Scoreboard *board = objective->getScoreboard();
	if (board == nullptr)
		return;

	std::vector<Score *> scores = board->getSortedScores(objective);
	if (scores.empty())
		return;
	if (scores.size() > 15)
		scores.erase(scores.begin(), scores.begin() + static_cast<std::ptrdiff_t>(scores.size() - 15));

	const int_t fontH = 9;
	int_t maxWidth = fr->getStringWidth(objective->getDisplayName());
	for (Score *sc : scores)
	{
		if (sc == nullptr)
			continue;
		ScorePlayerTeam *team = board->getPlayersTeam(sc->getPlayerName());
		const std::string namePart = ScorePlayerTeam::formatPlayerName(team, sc->getPlayerName());
		const std::string valPart = std::string("\xc2\xa7" "c") + std::to_string(sc->getScorePoints());
		maxWidth = std::max<int_t>(maxWidth, fr->getStringWidth(namePart) + fr->getStringWidth(valPart) + 10);
	}

	const int_t maxAllowedWidth = std::max<int_t>(60, sw / 2 - safeRight - 6);
	if (maxWidth > maxAllowedWidth)
		maxWidth = maxAllowedWidth;

	const int_t totalRowsH = static_cast<int_t>(scores.size()) * fontH;
	int_t bottomY = sh / 2 + totalRowsH / 3;
	const int_t minTopY = safeTop + fontH + 4;
	const int_t maxBottomY = std::max<int_t>(minTopY + totalRowsH, hudHeight - 28);
	if (bottomY > maxBottomY)
		bottomY = maxBottomY;
	if (bottomY - totalRowsH < minTopY)
		bottomY = minTopY + totalRowsH;

	const int_t rightMargin = std::max<int_t>(3, safeRight);
	const int_t leftX = sw - maxWidth - rightMargin;
	const int_t rightX = sw - rightMargin + 2;

	renderEnable(RenderCapability::Blend);
	renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);

	int_t rowIndex = 0;
	for (Score *sc : scores)
	{
		if (sc == nullptr)
			continue;
		++rowIndex;
		ScorePlayerTeam *team = board->getPlayersTeam(sc->getPlayerName());
		std::string nameStr = ScorePlayerTeam::formatPlayerName(team, sc->getPlayerName());
		const std::string valStr = std::string("\xc2\xa7" "c") + std::to_string(sc->getScorePoints());
		const int_t valW = fr->getStringWidth(valStr);
		const int_t maxNameW = std::max<int_t>(16, maxWidth - valW - 6);
		if (fr->getStringWidth(nameStr) > maxNameW)
			nameStr = fr->trimStringToWidth(nameStr, maxNameW);

		const int_t rowY = bottomY - rowIndex * fontH;
		drawRect(leftX - 2, rowY, rightX, rowY + fontH, 0x50000000);
		renderEnable(RenderCapability::Blend);
		fr->drawString(nameStr, leftX, rowY, 0xffe0e0e0);
		fr->drawString(valStr, rightX - valW - 1, rowY, 0xffe0e0e0);

		if (rowIndex == static_cast<int_t>(scores.size()))
		{
			std::string titleStr = objective->getDisplayName();
			if (fr->getStringWidth(titleStr) > maxWidth)
				titleStr = fr->trimStringToWidth(titleStr, maxWidth);
			drawRect(leftX - 2, rowY - fontH - 1, rightX, rowY - 1, 0x60000000);
			drawRect(leftX - 2, rowY - 1, rightX, rowY, 0x50000000);
			renderEnable(RenderCapability::Blend);
			fr->drawString(titleStr, leftX + maxWidth / 2 - fr->getStringWidth(titleStr) / 2, rowY - fontH, 0xffffffff);
		}
	}
}

void GuiIngame::renderPumpkinBlur(int_t w, int_t h)
{
	renderDisable(RenderCapability::DepthTest);
	renderDepthMask(false);
	renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderDisable(RenderCapability::AlphaTest);
	renderBindTexture(mc->renderEngine->getTexture("%blur%/misc/pumpkinblur.png"));
	Tessellator *tess = &Tessellator::instance;
	tess->startDrawingQuads();
	tess->addVertexWithUV(0, h, -90.0f, 0.0f, 1.0f);
	tess->addVertexWithUV(w, h, -90.0f, 1.0f, 1.0f);
	tess->addVertexWithUV(w, 0, -90.0f, 1.0f, 0.0f);
	tess->addVertexWithUV(0, 0, -90.0f, 0.0f, 0.0f);
	tess->draw();
	renderDepthMask(true);
	renderEnable(RenderCapability::DepthTest);
	renderEnable(RenderCapability::AlphaTest);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void GuiIngame::renderVignette(float_t brightness, int_t w, int_t h)
{
	float_t f = 1.0f - brightness;
	if (f < 0.0f) f = 0.0f;
	if (f > 1.0f) f = 1.0f;
	prevVignetteBrightness += (f - prevVignetteBrightness) * 0.01f;
	renderDisable(RenderCapability::DepthTest);
	renderDepthMask(false);
	renderBlendFunc(RenderBlendFactor::Zero, RenderBlendFactor::OneMinusSrcColor);
	renderColor4f(prevVignetteBrightness, prevVignetteBrightness, prevVignetteBrightness, 1.0f);
	renderBindTexture(mc->renderEngine->getTexture("%blur%/misc/vignette.png"));
	Tessellator *tess = &Tessellator::instance;
	tess->startDrawingQuads();
	tess->addVertexWithUV(0, h, -90.0f, 0.0f, 1.0f);
	tess->addVertexWithUV(w, h, -90.0f, 1.0f, 1.0f);
	tess->addVertexWithUV(w, 0, -90.0f, 1.0f, 0.0f);
	tess->addVertexWithUV(0, 0, -90.0f, 0.0f, 0.0f);
	tess->draw();
	renderDepthMask(true);
	renderEnable(RenderCapability::DepthTest);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
}

void GuiIngame::renderPortalOverlay(float_t intensity, int_t w, int_t h)
{
	if (intensity < 1.0f)
	{
		intensity *= intensity;
		intensity *= intensity;
		intensity = intensity * 0.8f + 0.2f;
	}
	renderDisable(RenderCapability::AlphaTest);
	renderDisable(RenderCapability::DepthTest);
	renderDepthMask(false);
	renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
	renderColor4f(1.0f, 1.0f, 1.0f, intensity);
	renderBindTexture(mc->renderEngine->getTexture("/terrain.png"));
	float_t u1 = (float_t)(Block::portal->blockIndexInTexture % 16)       / 16.0f;
	float_t v1 = (float_t)(Block::portal->blockIndexInTexture / 16)       / 16.0f;
	float_t u2 = (float_t)(Block::portal->blockIndexInTexture % 16 + 1)   / 16.0f;
	float_t v2 = (float_t)(Block::portal->blockIndexInTexture / 16 + 1)   / 16.0f;
	Tessellator *tess = &Tessellator::instance;
	tess->startDrawingQuads();
	tess->addVertexWithUV(0, h, -90.0f, u1, v2);
	tess->addVertexWithUV(w, h, -90.0f, u2, v2);
	tess->addVertexWithUV(w, 0, -90.0f, u2, v1);
	tess->addVertexWithUV(0, 0, -90.0f, u1, v1);
	tess->draw();
	renderDepthMask(true);
	renderEnable(RenderCapability::DepthTest);
	renderEnable(RenderCapability::AlphaTest);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void GuiIngame::renderInventorySlot(int_t slot, int_t x, int_t y, float_t partialTick)
{
	ItemStack *stack = mc->thePlayer->inventory->mainInventory[slot];
	if (stack == nullptr) return;

	float_t animF = (float_t)stack->animationsToGo - partialTick;
	if (animF > 0.0f)
	{
		renderPushMatrix();
		float_t scale = 1.0f + animF / 5.0f;
		renderTranslate((float_t)(x + 8), (float_t)(y + 12), 0.0f);
		renderScale(1.0f / scale, (scale + 1.0f) / 2.0f, 1.0f);
		renderTranslate(-(float_t)(x + 8), -(float_t)(y + 12), 0.0f);
	}
	itemRenderer->renderItemIntoGUI(mc->fontRenderer, mc->renderEngine, stack, x, y);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
	if (animF > 0.0f) renderPopMatrix();
	itemRenderer->renderItemOverlayIntoGUI(mc->fontRenderer, mc->renderEngine, stack, x, y);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
}

void GuiIngame::updateTick()
{
	// Tips only age while they can be seen, so one queued behind a loading or
	// pause screen is not spent before the player is back in the world.
	if (mc->currentScreen == nullptr)
		LegacyTipHud::tick();
	if (recordPlayingUpFor > 0) recordPlayingUpFor--;
	updateCounter++;
	EntityPlayer *players[2] = { mc != nullptr ? mc->thePlayer : nullptr, mc != nullptr ? mc->thePlayer2 : nullptr };
	for (int pIdx = 0; pIdx < 2; ++pIdx)
	{
		EntityPlayer *p = players[pIdx];
		if (p != nullptr && p->inventory != nullptr)
		{
			ItemStack *current = p->inventory->getCurrentItem();
			if (current == nullptr)
			{
				remainingHighlightTicks[pIdx] = 0;
			}
			else if (highlightingItemStack[pIdx] != nullptr &&
			         current->itemID == highlightingItemStack[pIdx]->itemID &&
			         ItemStack::areItemStackTagsEqual(current, highlightingItemStack[pIdx]) &&
			         (current->isItemStackDamageable() || current->getItemDamage() == highlightingItemStack[pIdx]->getItemDamage()))
			{
				if (remainingHighlightTicks[pIdx] > 0)
					--remainingHighlightTicks[pIdx];
			}
			else
			{
				remainingHighlightTicks[pIdx] = 40;
			}
			delete highlightingItemStack[pIdx];
			highlightingItemStack[pIdx] = current != nullptr ? current->copy() : nullptr;

			// Java 1.6.4 NetClientHandler.handleAttachEntity shows "mount.onboard"
			// when the player goes from riding nothing to riding something.
			// Single player here has no attach packet, so the same edge is
			// watched on the player itself; it covers SP and MP alike.
			const bool riding = p->ridingEntity != nullptr;
			if (riding && !wasRiding[pIdx] && mc->gameSettings != nullptr && mc->gameSettings->keyBindSneak != nullptr)
			{
				std::string key = GameSettings::getKeyDisplayString(mc->gameSettings->keyBindSneak->keyCode);
				// Pad names: the Xbox reports the stick clicks as "Left/Right
				// Stick"; the console editions write them LS/RS.
				if (key == "Left Stick") key = "LS";
				else if (key == "Right Stick") key = "RS";
				setOverlayMessage(StatCollector::translateToLocalFormatted("mount.onboard", key), false);
			}
			wasRiding[pIdx] = riding;
		}
		else
		{
			wasRiding[pIdx] = false;
			remainingHighlightTicks[pIdx] = 0;
			delete highlightingItemStack[pIdx];
			highlightingItemStack[pIdx] = nullptr;
		}
	}
	for (int_t i = 0; i < (int_t)chatMessageList.size(); i++)
		chatMessageList[i]->updateCounter++;
}

void GuiIngame::clearChatMessages()
{
	for (ChatLine *line : chatMessageList)
		delete line;
	chatMessageList.clear();
	sentMessages.clear();
	chatScroll = 0;
	isScrolled = false;
}

void GuiIngame::addChatMessage(const std::string &msg)
{
	addChatLines(msg, {});
}

void GuiIngame::addChatComponent(const chat::ComponentPtr &component)
{
	std::vector<chat::Span> spans;
	const std::string text = chat::formattedTextWithSpans(component, spans);
	addChatLines(text, spans);
}

namespace
{
// Java 1.7.10 FontRenderer.getFormatFromString: the colour and style codes still active at
// the end of `s`, so a wrapped chat line continues in the same colour. The 1.6.4 wrapper
// restarted every continuation line in white.
std::string activeChatFormat(const std::string &s)
{
	std::string format;
	for (size_t i = 0; i < s.size(); ++i)
	{
		if (static_cast<unsigned char>(s[i]) == 0xC2 && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0xA7)
		{
			const char c = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i + 2])));
			if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))
				format = std::string("\xc2\xa7") + c;
			else if (c == 'r')
				format.clear();
			else if (c >= 'k' && c <= 'o')
				format += std::string("\xc2\xa7") + c;
			i += 2;
		}
	}
	return format;
}
} // namespace

void GuiIngame::addChatLines(const std::string &msg, const std::vector<chat::Span> &spans)
{
	const bool chatOpen = isChatOpen();
	jstring remaining(msg);
	size_t consumed = 0;  // bytes of msg already placed on earlier lines
	bool firstLine = true;
	std::string carry;  // formatting carried into the next line
	auto pushLine = [&](const jstring &body, size_t bodyBytes) {
		std::string prefix = firstLine ? std::string() : " " + carry;
		ChatLine *line = new ChatLine(prefix + body);
		for (const chat::Span &s : spans)
		{
			const int lineStart = static_cast<int>(consumed);
			const int lineEnd = static_cast<int>(consumed + bodyBytes);
			if (s.end <= lineStart || s.start >= lineEnd) continue;
			chat::Span shifted = s;
			shifted.start = std::max(s.start, lineStart) - lineStart + static_cast<int>(prefix.size());
			shifted.end = std::min(s.end, lineEnd) - lineStart + static_cast<int>(prefix.size());
			line->spans.push_back(shifted);
		}
		if (chatOpen && chatScroll > 0)
		{
			isScrolled = true;
			scrollChat(1);
		}
		chatMessageList.insert(chatMessageList.begin(), line);
		carry = activeChatFormat(carry + std::string(body));
		consumed += bodyBytes;
		firstLine = false;
	};
	while (mc->fontRenderer->getStringWidth(remaining) > 320)
	{
		int_t split = 1;
		const int_t length = String::utf16Length(remaining);
		while (split < length &&
		       mc->fontRenderer->getStringWidth(String::substringUtf16(remaining, 0, split + 1)) <= 320)
			++split;

		jstring line = String::substringUtf16(remaining, 0, split);
		const size_t lineBytes = line.size();
		pushLine(line, lineBytes);
		remaining = String::substringUtf16(remaining, split, length);
	}
	pushLine(remaining, remaining.size());
	while ((int_t)chatMessageList.size() > 100)
	{
		delete chatMessageList.back();
		chatMessageList.pop_back();
	}
}

void GuiIngame::resetChatScroll()
{
	chatScroll = 0;
	isScrolled = false;
}

void GuiIngame::scrollChat(int_t amount)
{
	chatScroll += amount;
	int_t maxScroll = std::max(0, (int_t)chatMessageList.size() - 20);
	if (chatScroll > maxScroll)
		chatScroll = maxScroll;
	if (chatScroll <= 0)
	{
		chatScroll = 0;
		isScrolled = false;
	}
}

bool GuiIngame::isChatOpen() const
{
	return dynamic_cast<GuiChat *>(mc->currentScreen) != nullptr;
}

ChatClickData *GuiIngame::getChatClickData(int_t rawMouseX, int_t rawMouseY)
{
	if (!isChatOpen())
		return nullptr;
	ScaledResolution scaled(mc->gameSettings, mc->displayWidth, mc->displayHeight);
	const double guiScale = scaled.getScaleFactorExact();
	int_t mouseY = static_cast<int_t>(rawMouseY / guiScale) - 40;
	int_t mouseX = static_cast<int_t>(rawMouseX / guiScale) - 3;
	if (mouseX < 0 || mouseY < 0)
		return nullptr;
	int_t visible = std::min(20, (int_t)chatMessageList.size());
	if (mouseX > 320 || mouseY >= 9 * visible)
		return nullptr;
	int_t lineIndex = mouseY / 9 + chatScroll;
	if (lineIndex < 0 || lineIndex >= (int_t)chatMessageList.size())
		return nullptr;
	return new ChatClickData(mc->fontRenderer, chatMessageList[lineIndex], mouseX, mouseY - (lineIndex - chatScroll) * 8 + lineIndex);
}

const chat::Span *GuiIngame::getChatSpanAt(int_t rawMouseX, int_t rawMouseY)
{
	if (!isChatOpen())
		return nullptr;
	ScaledResolution scaled(mc->gameSettings, mc->displayWidth, mc->displayHeight);
	const double guiScale = scaled.getScaleFactorExact();
	const int_t mouseY = static_cast<int_t>(rawMouseY / guiScale) - 40;
	const int_t mouseX = static_cast<int_t>(rawMouseX / guiScale) - 3;
	if (mouseX < 0 || mouseY < 0 || mouseX > 320)
		return nullptr;
	const int_t visible = std::min(20, (int_t)chatMessageList.size());
	if (mouseY >= 9 * visible)
		return nullptr;
	const int_t lineIndex = mouseY / 9 + chatScroll;
	if (lineIndex < 0 || lineIndex >= (int_t)chatMessageList.size())
		return nullptr;
	ChatLine *line = chatMessageList[lineIndex];
	if (line->spans.empty())
		return nullptr;
	// Java 1.7.10 GuiNewChat.func_146236_a: walk the line until the text is wider than
	// the mouse x. trimStringToWidth keeps whole characters and skips § codes.
	const std::string prefix = mc->fontRenderer->trimStringToWidth(line->message, mouseX);
	if (prefix.size() >= line->message.size())
		return nullptr;
	return line->spanAt(prefix.size());
}

void GuiIngame::setRecordPlayingMessage(const std::string &record)
{
	setOverlayMessage(uiText("Now playing: ") + record, true);
}

void GuiIngame::setOverlayMessage(const std::string &message, bool animateColor)
{
	recordPlaying = message;
	recordPlayingUpFor = 60;
	field_22065_l = animateColor;
}

void GuiIngame::addChatMessageTranslate(const std::string &key)
{
	StringTranslate *tr = StringTranslate::getInstance();
	addChatMessage(tr->translateKey(key));
}
