#include "platform/GameSettingsBackend.h"

#include <algorithm>
#include "lwjgl/Keyboard.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/KeyBinding.h"
#include "platform/PlatformTuning.h"
#include "platform/world/ViewDistancePolicy.h"
#include "ps2/input/Ps2PadKeyCodes.h"

namespace
{
void migrateKey(KeyBinding* binding, int_t fallback)
{
	if (binding->keyCode < lwjgl::Keyboard::KEY_MAX)
		binding->keyCode = fallback;
}
}

void platformGameSettingsApplyLegacyCrafting(GameSettings& settings)
{
	if (settings.xboxStyleCrafting)
	{
		settings.keyBindInventory->keyCode = PS2_KEY_TRIANGLE;
		if (settings.keyBindCrafting != nullptr)
			settings.keyBindCrafting->keyCode = PS2_KEY_SQUARE;
		settings.keyBindDrop->keyCode = PS2_KEY_CIRCLE;
	}
	else
	{
		settings.keyBindInventory->keyCode = PS2_KEY_SQUARE;
		if (settings.keyBindCrafting != nullptr)
			settings.keyBindCrafting->keyCode = 0;
		settings.keyBindDrop->keyCode = PS2_KEY_CIRCLE;
	}
}

void platformGameSettingsInitialize(GameSettings& settings)
{
	settings.keyBindForward->keyCode = PS2_KEY_LSTICK_UP;
	settings.keyBindLeft->keyCode = PS2_KEY_LSTICK_LEFT;
	settings.keyBindBack->keyCode = PS2_KEY_LSTICK_DOWN;
	settings.keyBindRight->keyCode = PS2_KEY_LSTICK_RIGHT;
	settings.keyBindJump->keyCode = PS2_KEY_CROSS;
	settings.keyBindSneak->keyCode = PS2_KEY_L3;
	settings.keyBindAttack->keyCode = PS2_KEY_R2;
	settings.keyBindUseItem->keyCode = PS2_KEY_L2;
	if (settings.keyBindPrevItem != nullptr)
		settings.keyBindPrevItem->keyCode = PS2_KEY_L1;
	if (settings.keyBindNextItem != nullptr)
		settings.keyBindNextItem->keyCode = PS2_KEY_R1;
	if (settings.keyBindTogglePerspective != nullptr)
		settings.keyBindTogglePerspective->keyCode = PS2_KEY_R3;
	if (settings.keyBindFlyUp != nullptr)
		settings.keyBindFlyUp->keyCode = PS2_KEY_DPAD_UP;
	if (settings.keyBindFlyDown != nullptr)
		settings.keyBindFlyDown->keyCode = PS2_KEY_DPAD_DOWN;
	// D-pad left is unused by the PS2 layout; keep 1.16.5's offhand swap on a
	// reachable pad button without displacing hotbar, movement, or crafting.
	if (settings.keyBindSwapHands != nullptr)
		settings.keyBindSwapHands->keyCode = PS2_KEY_DPAD_LEFT;
	if (settings.keyBindChat != nullptr)
		settings.keyBindChat->keyCode = lwjgl::Keyboard::KEY_NONE;
	platformGameSettingsApplyLegacyCrafting(settings);
}

void platformGameSettingsResetControlBindings(GameSettings& settings)
{
	settings.keyBindForward->keyCode = PS2_KEY_LSTICK_UP;
	settings.keyBindLeft->keyCode = PS2_KEY_LSTICK_LEFT;
	settings.keyBindBack->keyCode = PS2_KEY_LSTICK_DOWN;
	settings.keyBindRight->keyCode = PS2_KEY_LSTICK_RIGHT;
	settings.keyBindJump->keyCode = PS2_KEY_CROSS;
	settings.keyBindSneak->keyCode = PS2_KEY_L3;
	settings.keyBindAttack->keyCode = PS2_KEY_R2;
	settings.keyBindUseItem->keyCode = PS2_KEY_L2;
	if (settings.keyBindPrevItem != nullptr)
		settings.keyBindPrevItem->keyCode = PS2_KEY_L1;
	if (settings.keyBindNextItem != nullptr)
		settings.keyBindNextItem->keyCode = PS2_KEY_R1;
	if (settings.keyBindTogglePerspective != nullptr)
		settings.keyBindTogglePerspective->keyCode = PS2_KEY_R3;
	if (settings.keyBindFlyUp != nullptr)
		settings.keyBindFlyUp->keyCode = PS2_KEY_DPAD_UP;
	if (settings.keyBindFlyDown != nullptr)
		settings.keyBindFlyDown->keyCode = PS2_KEY_DPAD_DOWN;
	if (settings.keyBindSwapHands != nullptr)
		settings.keyBindSwapHands->keyCode = PS2_KEY_DPAD_LEFT;
	if (settings.keyBindChat != nullptr)
		settings.keyBindChat->keyCode = lwjgl::Keyboard::KEY_NONE;
	platformGameSettingsApplyLegacyCrafting(settings);
}

namespace
{
// From erluza 574be913: bridge the six PS2 view-distance rungs (16..96 blocks)
// onto the four vanilla renderDistance tiers (3=Tiny, 2=Short, 1=Normal).
constexpr int_t PS2_MIRROR_TINY = 3;
constexpr int_t PS2_MIRROR_SHORT = 2;
constexpr int_t PS2_MIRROR_NORMAL = 1;

int_t ps2FineForMirror(int_t renderDistance)
{
	if (renderDistance < PS2_MIRROR_NORMAL)
		renderDistance = PS2_MIRROR_NORMAL;
	if (renderDistance > PS2_MIRROR_TINY)
		renderDistance = PS2_MIRROR_TINY;
	return platformViewDistanceClampFine(32 << (3 - renderDistance));
}

int_t ps2MirrorForFine(int_t fineBlocks)
{
	const int_t fine = platformViewDistanceClampFine(fineBlocks);
	if (fine <= 32)
		return PS2_MIRROR_TINY;
	if (fine <= 64)
		return PS2_MIRROR_SHORT;
	return PS2_MIRROR_NORMAL;
}
}

int_t platformGameSettingsDefaultChunkUpdates() { return (int_t)PLATFORM_MAX_RENDERER_UPDATES_PER_FRAME; }
int_t platformGameSettingsDefaultConnectedTextures() { return 3; }
int_t platformGameSettingsCycleRenderDistance(int_t current, int_t delta)
{
	const int_t step = platformViewDistanceFineStepBlocks();
	const int_t fine = ps2FineForMirror(current);
	return ps2MirrorForFine(fine - delta * step);
}
int_t platformGameSettingsClampRenderDistance(int_t value)
{
	return ps2MirrorForFine(ps2FineForMirror(value));
}
int_t platformGameSettingsClampFineRenderDistance(int_t value)
{
	return platformViewDistanceClampFine(value);
}
void platformGameSettingsUpdateRenderDistanceFromFine(int_t fineDistance, int_t& renderDistance)
{
	renderDistance = ps2MirrorForFine(fineDistance);
}
bool platformGameSettingsAnaglyphValue(bool, bool requested) { return requested; }
bool platformGameSettingsLoadOption(GameSettings&, const std::string&, const std::string&) { return false; }

void platformGameSettingsFinalizeLoad(GameSettings& settings)
{
	settings.ofChunkUpdates = std::max(settings.ofChunkUpdates, (int_t)PLATFORM_MAX_RENDERER_UPDATES_PER_FRAME);
	// Saves from before the D-pad split walked with the D-pad (or a keyboard
	// code): move them to the stick so the stick walks again.
	if (settings.keyBindForward->keyCode == PS2_KEY_DPAD_UP || settings.keyBindForward->keyCode == 17) settings.keyBindForward->keyCode = PS2_KEY_LSTICK_UP;
	if (settings.keyBindLeft->keyCode == PS2_KEY_DPAD_LEFT || settings.keyBindLeft->keyCode == 30) settings.keyBindLeft->keyCode = PS2_KEY_LSTICK_LEFT;
	if (settings.keyBindBack->keyCode == PS2_KEY_DPAD_DOWN || settings.keyBindBack->keyCode == 31) settings.keyBindBack->keyCode = PS2_KEY_LSTICK_DOWN;
	if (settings.keyBindRight->keyCode == PS2_KEY_DPAD_RIGHT || settings.keyBindRight->keyCode == 32) settings.keyBindRight->keyCode = PS2_KEY_LSTICK_RIGHT;
	migrateKey(settings.keyBindJump, PS2_KEY_CROSS);
	migrateKey(settings.keyBindInventory, PS2_KEY_TRIANGLE);
	migrateKey(settings.keyBindDrop, PS2_KEY_CIRCLE);
	migrateKey(settings.keyBindSneak, PS2_KEY_L3);
	migrateKey(settings.keyBindAttack, PS2_KEY_R2);
	migrateKey(settings.keyBindUseItem, PS2_KEY_L2);
	migrateKey(settings.keyBindPrevItem, PS2_KEY_L1);
	migrateKey(settings.keyBindNextItem, PS2_KEY_R1);
	migrateKey(settings.keyBindTogglePerspective, PS2_KEY_R3);
	migrateKey(settings.keyBindFlyUp, PS2_KEY_DPAD_UP);
	migrateKey(settings.keyBindFlyDown, PS2_KEY_DPAD_DOWN);
	if (settings.keyBindSwapHands != nullptr)
		migrateKey(settings.keyBindSwapHands, PS2_KEY_DPAD_LEFT);
	if (settings.keyBindChat != nullptr && settings.keyBindChat->keyCode < lwjgl::Keyboard::KEY_MAX)
		settings.keyBindChat->keyCode = lwjgl::Keyboard::KEY_NONE;
}

void platformGameSettingsSyncControllerBindings(const GameSettings&) {}
void platformGameSettingsAddKnownKeys(std::unordered_set<std::string>&) {}
void platformGameSettingsWriteOptions(const GameSettings&, std::ostream&) {}
