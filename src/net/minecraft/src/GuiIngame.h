#pragma once

#include "Gui.h"
#include "platform/PlatformConfig.h"
#include <vector>
#include <string>

class Minecraft;
class RenderItem;
class ChatLine;
#include "ChatComponent.h"
class Random;
class FontRenderer;
class ChatClickData;
class Tessellator;
class ScoreObjective;
class ItemStack;
#ifdef PS2_PLATFORM
struct Ps2HudCache;
#endif

// net.minecraft.src.GuiIngame
class GuiIngame : public Gui
{
public:
	GuiIngame(Minecraft *minecraft);
	~GuiIngame();

	void renderGameOverlay(float_t partialTick, bool showDebug, int_t mouseX, int_t mouseY);

private:
	void renderPumpkinBlur(int_t w, int_t h);
	void renderVignette(float_t brightness, int_t w, int_t h);
	void renderPortalOverlay(float_t intensity, int_t w, int_t h);
	void renderInventorySlot(int_t slot, int_t x, int_t y, float_t partialTick);
	void renderDebugOverlay(FontRenderer *fontRenderer, int_t screenWidth, int_t screenHeight);
	void renderFpsOverlay(FontRenderer *fontRenderer, int_t x, int_t y);
	void renderCoordinatesOverlay(FontRenderer *fontRenderer, int_t x, int_t y);
	void renderBossHealth();
	void renderScoreboard(ScoreObjective *objective, int_t sw, int_t sh, int_t safeRight, int_t safeTop, int_t hudHeight, FontRenderer *fr);
	void renderSaveIcon(int_t screenWidth, int_t screenHeight);
	void renderAnimatedCharacter(int_t screenWidth, int_t screenHeight);
	void renderPlayerStatusHudGeometry(int_t sw, int_t sh, Tessellator *captureTessellator);
	void renderPlayerStatusHudUncached(int_t sw, int_t sh);
#if PLATFORM_PC_LEGACY
	void pcLegacyEnsureHudCacheLists(int_t sw, int_t sh);
	void pcLegacyRenderHotbarFrame(int_t sw, int_t sh, int_t currentItem);
	void pcLegacyRenderCrosshair(int_t sw, int_t sh);
	void pcLegacyRenderPlayerStatusHud(int_t sw, int_t sh);
#endif
#ifdef PS2_PLATFORM
	void ps2RenderHotbarFrame(int_t sw, int_t sh, int_t currentItem);
	void ps2RenderCrosshair(int_t sw, int_t sh);
	void ps2RenderPlayerStatusHud(int_t sw, int_t sh);
#endif

public:
	void updateTick();
	void clearChatMessages();
	void addChatMessage(const std::string &msg);
	// Java 1.7.10 GuiNewChat.printChatMessage(IChatComponent): styled text whose click
	// and hover events stay usable on every wrapped line.
	void addChatComponent(const chat::ComponentPtr &component);
	// The event span under the (raw) mouse position in the open chat, or null.
	const chat::Span *getChatSpanAt(int_t rawMouseX, int_t rawMouseY);
	void setRecordPlayingMessage(const std::string &record);
	// Java 1.6.4 GuiIngame.func_110326_a: the line above the hotbar, used for
	// "Now playing" (colour-cycling) and for "mount.onboard" (plain white).
	void setOverlayMessage(const std::string &message, bool animateColor);
	void addChatMessageTranslate(const std::string &key);
	const std::vector<std::string> &getSentMessages() const { return sentMessages; }
	std::vector<std::string> &getSentMessages() { return sentMessages; }
	void resetChatScroll();
	void scrollChat(int_t amount);
	bool isChatOpen() const;
	ChatClickData *getChatClickData(int_t rawMouseX, int_t rawMouseY);

	// MCP 1.2.5 compatibility names.
	const std::vector<std::string> &func_50013_c() const { return getSentMessages(); }
	std::vector<std::string> &func_50013_c() { return getSentMessages(); }
	void func_50014_d() { resetChatScroll(); }
	void func_50011_a(int_t amount) { scrollChat(amount); }
	ChatClickData *func_50012_a(int_t x, int_t y) { return getChatClickData(x, y); }

private:
	void addChatLines(const std::string &msg, const std::vector<chat::Span> &spans);
	static RenderItem *itemRenderer;
	std::vector<ChatLine *> chatMessageList;
	std::vector<std::string> sentMessages;
	Random *rand;
	Minecraft *mc;

public:
	std::string field_933_a;   // tab-completion target

private:
	int_t updateCounter;
	std::string recordPlaying;
	int_t recordPlayingUpFor;
	bool field_22065_l;        // record playing with color effect
	bool wasRiding[2] = {false, false}; // per split-screen player, for mount.onboard
	int_t chatScroll;
	bool isScrolled;
	int_t remainingHighlightTicks[2] = {0, 0};
	ItemStack *highlightingItemStack[2] = {nullptr, nullptr};
#if PLATFORM_PC_LEGACY
	int_t pcLegacyHudDisplayLists;
	int_t pcLegacyHudWidth;
	int_t pcLegacyHudHeight;
	int_t pcLegacyHotbarItem;
	bool pcLegacyHotbarValid;
	bool pcLegacyCrosshairValid;
	bool pcLegacyStatusValid;
	unsigned long long pcLegacyStatusSignature;
#endif
#ifdef PS2_PLATFORM
	Ps2HudCache *ps2HudCache;
#endif

public:
	float_t damageGuiPartialTime;
	float_t prevVignetteBrightness;
};
